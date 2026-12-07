// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// Scrollbar markers share placement between drawing and pointer interaction.
// Point markers use symbols and text ranges use vertical lines.

#include "xanatoo/app.hpp"
#include "xanatoo/editor.hpp"
#include "xanatoo/scrollbar_geometry.hpp"
#include "xanatoo/theme.hpp"
#include "xanatoo/util.hpp"

#include <algorithm>
#include <array>
#include <string>

namespace xanatoo::app {
namespace {

constexpr size_t kMaxSearchMarks = 48;

// The position of `caret` in document space: the laid-out line, else the
// estimated top of its (or an enclosing) block; < 0 when unknown.
float mark_doc_y(App& app, Pane& p, const xanatoo::Caret& caret) {
  const float lh =
      static_cast<float>(layout_fonts(app, p.layout).regular.line_height());
  const auto cp = xanatoo::caret_screen_pos(p.layout, caret, 0.f, lh);
  if (cp.valid) return cp.y;
  const auto& block_y = scroll_block_y(app, p);
  const xanatoo::Document& d = doc_of(app, p);
  for (xanatoo::NodeId n = caret.node;
       n != xanatoo::INVALID_NODE && n < d.next_id; n = d.get(n).parent)
    if (auto it = block_y.find(n); it != block_y.end()) return it->second;
  return -1.f;
}

// One line of text, whitespace collapsed, cut at about `max` bytes on a
// UTF-8 boundary.
std::string excerpt(std::string_view s, size_t max = 64) {
  std::string out;
  bool space = false;
  for (char c : s) {
    if (c == ' ' || c == '\n' || c == '\t' || c == '\r') {
      space = !out.empty();
      continue;
    }
    if (space) out += ' ';
    space = false;
    out += c;
  }
  if (out.size() <= max) return out;
  size_t cut = max;
  while (cut > 0 && (static_cast<unsigned char>(out[cut]) & 0xC0) == 0x80)
    --cut;
  out.resize(cut);
  return out + "\xE2\x80\xA6";
}

// The title of a section (its heading child) or of a heading.
std::string heading_text(const xanatoo::Document& d, xanatoo::NodeId id) {
  if (id == xanatoo::INVALID_NODE || id >= d.next_id || d.get(id).id != id)
    return {};
  const xanatoo::Node& n = d.get(id);
  if (n.kind == xanatoo::NodeKind::Section ||
      n.kind == xanatoo::NodeKind::Article) {
    for (xanatoo::NodeId c : n.children)
      if (c < d.next_id && (d.get(c).kind == xanatoo::NodeKind::Header ||
                            d.get(c).kind == xanatoo::NodeKind::Heading))
        return excerpt(xanatoo::plain_text(d, c));
    return {};
  }
  return excerpt(xanatoo::plain_text(d, id));
}

xanatoo::theme::Rgb marker_color(App& app, ScrollMarkKind k) {
  const auto rgb = [](const xanatoo::Rgba& c) {
    return xanatoo::theme::Rgb{c.r, c.g, c.b};
  };
  switch (k) {
    case ScrollMarkKind::Section: return {25, 90, 170};
    case ScrollMarkKind::Subsection: return {140, 160, 190};
    case ScrollMarkKind::Fresh: return rgb(app.style.fresh_mark);
    case ScrollMarkKind::Bookmark:
    case ScrollMarkKind::Annotation: return rgb(app.style.bookmark);
    case ScrollMarkKind::Search: return {200, 120, 40};
    case ScrollMarkKind::Selection: return rgb(app.renderer.selection_color());
    case ScrollMarkKind::Reply: return {204, 94, 12};
  }
  return {0, 0, 0};
}

xanatoo::theme::Rgb darker(xanatoo::theme::Rgb c) {
  return {static_cast<uint8_t>(c.r * 3 / 5), static_cast<uint8_t>(c.g * 3 / 5),
          static_cast<uint8_t>(c.b * 3 / 5)};
}

// Whether view `pi` draws a document scrollbar with markers at all.
bool has_markers(App& app, int pi) {
  if (pi < 0 || pi >= kMaxViews) return false;
  const Pane& p = app.panes[pi];
  return !p.pages.on && !pane_image_view(p) && p.h > 0;
}

// Window y of a marker at document y on view `p`'s track.
int marker_row(App& app, Pane& p, float y) {
  return p.y + xanatoo::scroll_mark_row(y, scroll_track_content_h(app, p),
                                        static_cast<float>(p.h));
}

int range_width() {
  return std::max(1, kSbMarkW / 7);
}

// Leave room for the selection alongside overlapping highlights.
SDL_Rect range_rect(App& app, Pane& p, const ScrollMarker& m) {
  const int width = range_width();
  const int offset = m.kind == ScrollMarkKind::Selection
                         ? 0 : std::min(width, kSbMarkW - width);
  const int x = scroll_marker_strip_x(p) +
                (p.sb_left ? offset : kSbMarkW - width - offset);
  const int top = marker_row(app, p, m.y);
  const int bottom = marker_row(app, p, *m.end_y);
  const int height = std::min(p.y + p.h - top, std::max(2, bottom - top + 1));
  return SDL_Rect{x, top, width, height};
}

// Each cap flares toward the document, with its flat edge on the
// endpoint row. Extend away from the range so short selections show both.
int selection_cap_depth(const Pane& p, const SDL_Rect& r, int x) {
  const int column = p.sb_left ? x - (r.x + r.w) : r.x - 1 - x;
  const int width = kSbMarkW - r.w;
  return column >= 0 && column < width ? width - 1 - column : -1;
}

void draw_selection_caps(App& app, const Pane& p, const SDL_Rect& r,
                         xanatoo::theme::Rgb color) {
  const int sx = scroll_marker_strip_x(p);
  const int bottom = r.y + r.h - 1;
  for (int x = sx; x < sx + kSbMarkW; ++x) {
    const int depth = selection_cap_depth(p, r, x);
    if (depth < 0) continue;
    xanatoo::theme::vline(app.sdl, x, std::max(p.y, r.y - depth), r.y, color);
    xanatoo::theme::vline(app.sdl, x, bottom,
                         std::min(p.y + p.h - 1, bottom + depth), color);
  }
}

// Keep point symbols on the document side of both range lanes.
SDL_Rect point_rect(const Pane& p, int y) {
  const int width = std::max(1, kSbMarkW - 2 * range_width() - 1);
  const int sx = scroll_marker_strip_x(p);
  return {p.sb_left ? sx + kSbMarkW - width : sx, y - width / 2, width, width};
}

using PointSymbol = std::array<std::string_view, 7>;

PointSymbol point_symbol(ScrollMarkKind kind) {
  switch (kind) {
    // Chapter and subsection rules use two weights and lengths.
    case ScrollMarkKind::Section:
      return {".......", ".......", "#######", "#######",
              "#######", ".......", "......."};
    case ScrollMarkKind::Subsection:
      return {".......", ".......", ".......", ".#####.",
              ".......", ".......", "......."};
    case ScrollMarkKind::Fresh:  // Spark
      return {"...#...", "...#...", "..###..", "#######",
              "..###..", "...#...", "...#..."};
    case ScrollMarkKind::Bookmark:  // Ribbon with a notched bottom
      return {".#####.", ".#####.", ".#####.", ".#####.",
              ".##.##.", ".#...#.", "......."};
    case ScrollMarkKind::Annotation:  // Note bubble
      return {".#####.", "##...##", "#.....#", "##...##",
              ".#####.", "..##...", "..#...."};
    case ScrollMarkKind::Reply:  // Bent reply arrow
      return {"..#....", ".##....", "####...", ".##.##.",
              "..#..#.", ".....#.", "......."};
    case ScrollMarkKind::Search:
    case ScrollMarkKind::Selection:
      return {};
  }
  return {};
}

void draw_point_marker(App& app, const Pane& p, ScrollMarkKind kind, int y,
                       xanatoo::theme::Rgb color) {
  const SDL_Rect r = point_rect(p, y);
  const PointSymbol symbol = point_symbol(kind);
  constexpr int grid = 7;
  for (int row = 0; row < grid; ++row) {
    const int top = std::max(p.y, r.y + (row * r.h + grid / 2) / grid);
    const int bottom = std::min(p.y + p.h,
        r.y + ((row + 1) * r.h + grid / 2) / grid);
    if (bottom <= top) continue;
    const auto pixels = symbol[row];
    size_t start = pixels.find('#');
    while (start != std::string_view::npos) {
      size_t end = pixels.find('.', start);
      if (end == std::string_view::npos) end = pixels.size();
      const int left = (static_cast<int>(start) * r.w + grid / 2) / grid;
      const int right = (static_cast<int>(end) * r.w + grid / 2) / grid;
      if (right > left)
        xanatoo::theme::fill(app.sdl, {r.x + left, top, right - left,
                                      bottom - top}, color);
      start = pixels.find('#', end);
    }
  }
}

}  // namespace

int scroll_marker_strip_x(const Pane& p) {
  return p.sb_left ? sb_x(p) + kSbW + kSbMarkGap
                   : sb_x(p) - kSbMarkGap - kSbMarkW;
}

std::vector<ScrollMarker> scroll_markers(App& app, int pi) {
  std::vector<ScrollMarker> out;
  if (!has_markers(app, pi)) return out;
  Pane& pane = app.panes[pi];
  // Chapter / section breaks, from this pane's own document and layout.
  if (app.view_settings.heading_ticks)
    for (const SectionMark& m : scroll_section_marks(app, pane))
      out.push_back({m.level <= 1 ? ScrollMarkKind::Section
                                  : ScrollMarkKind::Subsection,
                     m.y, m.node, 0});
  // Items new since the page was last seen (a box-less item: its first
  // block).
  if (const DocBuffer* fb = find_buf(app, pane.buf);
      fb && !fb->observed.fresh_items.empty()) {
    const auto& block_y = scroll_block_y(app, pane);
    const xanatoo::Document& fd = doc_of(app, pane);
    for (xanatoo::NodeId item : fb->observed.fresh_items) {
      xanatoo::NodeId n = item;
      for (int depth = 0; depth < 4 && n != xanatoo::INVALID_NODE &&
                          n < fd.next_id && fd.get(n).id == n;
           ++depth) {
        if (auto it = block_y.find(n); it != block_y.end()) {
          out.push_back({ScrollMarkKind::Fresh, it->second, item, 0});
          break;
        }
        const auto& kids = fd.get(n).children;
        n = kids.empty() ? xanatoo::INVALID_NODE : kids.front();
      }
    }
  }
  // Bookmarks and notes inside the page: from the layout where it holds
  // the text, else from the estimated position of the block.
  if (bookmark_marks_fresh(pane))
    for (size_t k = 0; k < pane.bookmark_marks.items.size(); ++k) {
      const float y =
          mark_doc_y(app, pane, pane.bookmark_marks.items[k].range.anchor);
      if (y >= 0.f) out.push_back({ScrollMarkKind::Bookmark, y, {}, k});
    }
  // The comment a reply is written to; the block map approximates its
  // position outside the virtualised layout band.
  if (is_reply_target(app, pane)) {
    float y = app.reply.anchor_y;
    if (const auto* box = reply_card_box(app, pane))
      y = app.reply.anchor_y = box->y;
    if (y < 0.f) {
      const auto& block_y = scroll_block_y(app, pane);
      if (auto it = block_y.find(app.reply.node); it != block_y.end())
        y = it->second;
    }
    if (y >= 0.f)
      out.push_back({ScrollMarkKind::Reply, y, app.reply.node, 0});
  }
  const auto add_range = [&](ScrollMarkKind kind,
                             const xanatoo::Selection& range, size_t item) {
    const float a = mark_doc_y(app, pane, range.anchor);
    const float b = range.empty() ? a : mark_doc_y(app, pane, range.focus);
    if (a < 0.f && b < 0.f) return;
    if (range.empty()) {
      out.push_back({kind, a, {}, item});
    } else {
      const float start = a < 0.f ? b : a;
      const float end = b < 0.f ? a : b;
      const auto [top, bottom] = std::minmax(start, end);
      out.push_back({kind, top, {}, item, bottom});
    }
  };
  if (annotation_marks_fresh(pane))
    for (size_t k = 0; k < pane.annotation_marks.items.size(); ++k)
      add_range(ScrollMarkKind::Annotation, pane.annotation_marks.items[k].range,
                k);
  if (pi == app.focus && prompt_is_search(app) && !app.prompt.text.empty()) {
    const auto& hits = find_hits(app, pane);
    const size_t shown = std::min(hits.size(), kMaxSearchMarks);
    for (size_t k = 0; k < shown; ++k)
      add_range(ScrollMarkKind::Search, hits[k], k);
  }
  if (!pane.sel.empty())
    add_range(ScrollMarkKind::Selection, pane.sel, 0);
  return out;
}

std::optional<ScrollMarker> scroll_marker_at(App& app, int pi, int x, int y) {
  if (!has_markers(app, pi)) return std::nullopt;
  Pane& p = app.panes[pi];
  const int sx = scroll_marker_strip_x(p);
  if (x < sx || x >= sx + kSbMarkW || y < p.y || y >= p.y + p.h)
    return std::nullopt;
  const std::vector<ScrollMarker> marks = scroll_markers(app, pi);
  const int reach = point_rect(p, y).h / 2 + 2;
  std::vector<int> rows;
  rows.reserve(marks.size());
  for (const ScrollMarker& m : marks) {
    if (m.end_y) {
      const SDL_Rect r = range_rect(app, p, m);
      const int bottom = r.y + r.h - 1;
      int row = p.y - reach - 1;
      if (x >= r.x && x < r.x + r.w) {
        row = std::clamp(y, r.y, bottom);
      } else if (m.kind == ScrollMarkKind::Selection) {
        const int depth = selection_cap_depth(p, r, x);
        if (depth >= 0 && ((y >= r.y - depth && y <= r.y) ||
                           (y >= bottom && y <= bottom + depth)))
          row = y;
      }
      rows.push_back(row);
    } else {
      const int row = marker_row(app, p, m.y);
      const SDL_Rect r = point_rect(p, row);
      rows.push_back(x >= r.x && x < r.x + r.w ? row : p.y - reach - 1);
    }
  }
  const int k = xanatoo::nearest_scroll_mark(rows, y, reach);
  if (k < 0) return std::nullopt;
  return marks[static_cast<size_t>(k)];
}

std::string scroll_marker_tip(App& app, int pi, const ScrollMarker& m) {
  Pane& p = app.panes[pi];
  const xanatoo::Document& d = doc_of(app, p);
  std::string tip;
  switch (m.kind) {
    case ScrollMarkKind::Section:
    case ScrollMarkKind::Subsection: {
      const std::string title = heading_text(d, m.node);
      tip = title.empty() ? "Section" : "Section: " + title;
      break;
    }
    case ScrollMarkKind::Fresh: {
      const std::string text =
          m.node < d.next_id ? excerpt(xanatoo::plain_text(d, m.node)) : "";
      tip = "New since your last visit";
      if (!text.empty()) tip += ": " + text;
      break;
    }
    case ScrollMarkKind::Bookmark:
      if (m.item < p.bookmark_marks.items.size()) {
        const std::string& address = p.bookmark_marks.items[m.item].address;
        const xanatoo::Bookmark* b = find_bookmark(app, address);
        tip = "Bookmark: " + excerpt(b ? xanatoo::bookmark_label(*b) : address);
      }
      break;
    case ScrollMarkKind::Annotation:
      if (m.item < p.annotation_marks.items.size()) {
        const AnnotationMark& a = p.annotation_marks.items[m.item];
        if (a.kind == "highlight")
          tip = "Highlight";
        else
          tip = a.kind.empty() ? "Note" : "Note (" + a.kind + ")";
        if (!a.body.empty()) tip += ": " + excerpt(a.body);
      }
      break;
    case ScrollMarkKind::Search: {
      const size_t n = find_hits(app, p).size();
      tip = "Find: match " + std::to_string(m.item + 1) + " of " +
            std::to_string(n);
      if (!app.prompt.text.empty())
        tip += " for \xE2\x80\x9C" + excerpt(app.prompt.text, 40) +
               "\xE2\x80\x9D";
      break;
    }
    case ScrollMarkKind::Selection: tip = "Selection"; break;
    case ScrollMarkKind::Reply:
      tip = app.reply.author.empty() ? "Replying to this comment"
                                     : "Replying to " + app.reply.author;
      break;
  }
  if (tip.empty()) return {};
  return tip + "\nClick to go there";
}

void jump_to_scroll_marker(App& app, int pi, const ScrollMarker& m) {
  focus_view(app, pi);
  Pane& p = app.panes[pi];
  switch (m.kind) {
    case ScrollMarkKind::Bookmark:
      if (m.item < p.bookmark_marks.items.size())
        select_bookmark(app, pi, p.bookmark_marks.items[m.item].address);
      return;
    case ScrollMarkKind::Annotation:
      if (m.item < p.annotation_marks.items.size())
        select_annotation(app, pi,
                          p.annotation_marks.items[m.item].annotation_id);
      return;
    case ScrollMarkKind::Search: {
      const auto& hits = find_hits(app, p);
      if (m.item >= hits.size()) return;
      p.sel = hits[m.item];
      scroll_caret_into_view(app, p);
      reset_blink(app);
      return;
    }
    case ScrollMarkKind::Selection:
      scroll_caret_into_view(app, p);
      return;
    case ScrollMarkKind::Section:
    case ScrollMarkKind::Subsection:
    case ScrollMarkKind::Fresh:
    case ScrollMarkKind::Reply:
      break;
  }
  // A block: the caret at its first text, the block at the top of the view.
  if (m.node == xanatoo::INVALID_NODE || !jump_to_node(app, pi, m.node)) {
    const float max_s = pane_max_scroll(app, p);
    p.scroll_y = std::clamp(m.y, 0.f, max_s);
    ensure_virtual_layout(app, p);
  }
}

void draw_scroll_markers(App& app, int pi) {
  const std::vector<ScrollMarker> marks = scroll_markers(app, pi);
  if (marks.empty()) return;
  Pane& p = app.panes[pi];
  SDL_SetRenderDrawBlendMode(app.sdl, SDL_BLENDMODE_NONE);
  const ScrollMarker* hovered = app.hover.scroll_marker_pane == pi
                                    ? &app.hover.scroll_marker : nullptr;
  if (hovered && !hovered->end_y) {
    const int y = marker_row(app, p, hovered->y);
    const SDL_Rect line{sb_x(p) + 1, y - 1, kSbW - 2, 2};
    xanatoo::theme::fill(app.sdl, line, darker(marker_color(app, hovered->kind)));
  }
  for (const ScrollMarker& m : marks) {
    const xanatoo::theme::Rgb c = marker_color(app, m.kind);
    const bool hot = hovered && hovered->kind == m.kind &&
                     hovered->node == m.node && hovered->item == m.item;
    const xanatoo::theme::Rgb ink = hot ? darker(c) : c;
    if (m.end_y) {
      const SDL_Rect r = range_rect(app, p, m);
      xanatoo::theme::fill(app.sdl, r, ink);
      if (m.kind == ScrollMarkKind::Selection)
        draw_selection_caps(app, p, r, darker(ink));
    } else {
      draw_point_marker(app, p, m.kind, marker_row(app, p, m.y), ink);
    }
  }
}

}  // namespace xanatoo::app
