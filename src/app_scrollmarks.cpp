// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// Scrollbar markers: sections, bookmarks, notes, new items, find hits, the
// caret and a reply target, each a small triangle in the strip beside the
// scrollbar that points at the track. The track itself keeps only the
// reading trail and the thumb. Hovering a triangle names it (tooltip, Help
// panel), clicking it goes there. Drawing, hover and click share
// scroll_markers + scroll_marker_at.

#include "xanatoo/app.hpp"
#include "xanatoo/editor.hpp"
#include "xanatoo/scrollbar_geometry.hpp"
#include "xanatoo/theme.hpp"
#include "xanatoo/util.hpp"

#include <algorithm>
#include <span>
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
    case ScrollMarkKind::Caret: return {40, 140, 70};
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

// A filled triangle whose tip is at (tip_x, y), `w` wide, pointing right
// (towards a scrollbar on the right) or left; `edge` outlines it.
void triangle(SDL_Renderer* r, int tip_x, int y, int w, int half, bool right,
              xanatoo::theme::Rgb fill,
              std::optional<xanatoo::theme::Rgb> edge = std::nullopt) {
  for (int c = 0; c < w; ++c) {
    const int x = right ? tip_x - c : tip_x + c;
    const int hh = w > 1 ? (half * c + (w - 1) / 2) / (w - 1) : half;
    const bool base = edge && c == w - 1;
    const xanatoo::theme::Rgb col = base ? *edge : fill;
    SDL_SetRenderDrawColor(r, col.r, col.g, col.b, 255);
    xanatoo::sdl::draw_line(r, x, y - hh, x, y + hh);
    if (edge) {
      SDL_SetRenderDrawColor(r, edge->r, edge->g, edge->b, 255);
      xanatoo::sdl::draw_point(r, x, y - hh);
      xanatoo::sdl::draw_point(r, x, y + hh);
    }
  }
}

}  // namespace

int scroll_marker_strip_x(const Pane& p) {
  return p.sb_left ? sb_x(p) + kSbW : sb_x(p) - kSbMarkW;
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
  if (annotation_marks_fresh(pane))
    for (size_t k = 0; k < pane.annotation_marks.items.size(); ++k) {
      const float y =
          mark_doc_y(app, pane, pane.annotation_marks.items[k].range.anchor);
      if (y >= 0.f) out.push_back({ScrollMarkKind::Annotation, y, {}, k});
    }
  const bool focused = &pane == &app.panes[app.focus];
  // Find hits (while the find bar is open).
  if (focused && prompt_is_search(app) && !app.prompt.text.empty()) {
    const auto& hits = find_hits(app, pane);
    const float lh =
        static_cast<float>(layout_fonts(app, pane.layout).regular.line_height());
    const size_t shown = std::min(hits.size(), kMaxSearchMarks);
    for (size_t k = 0; k < shown; ++k) {
      const auto cp = xanatoo::caret_screen_pos(pane.layout, hits[k].anchor,
                                                0.f, lh);
      if (cp.valid) out.push_back({ScrollMarkKind::Search, cp.y, {}, k});
    }
  }
  if (focused) {
    const float lh =
        static_cast<float>(layout_fonts(app, pane.layout).regular.line_height());
    const auto cp = xanatoo::caret_screen_pos(pane.layout, pane.sel.focus,
                                              0.f, lh);
    if (cp.valid) out.push_back({ScrollMarkKind::Caret, cp.y, {}, 0});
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
  return out;
}

std::optional<ScrollMarker> scroll_marker_at(App& app, int pi, int x, int y) {
  if (!has_markers(app, pi)) return std::nullopt;
  Pane& p = app.panes[pi];
  const int sx = scroll_marker_strip_x(p);
  if (x < sx - 1 || x > sx + kSbMarkW || y < p.y || y >= p.y + p.h)
    return std::nullopt;
  const std::vector<ScrollMarker> marks = scroll_markers(app, pi);
  std::vector<int> rows;
  rows.reserve(marks.size());
  for (const ScrollMarker& m : marks) rows.push_back(marker_row(app, p, m.y));
  const int k = xanatoo::nearest_scroll_mark(rows, y, kSbMarkW / 2 + 2);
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
    case ScrollMarkKind::Caret: tip = "Caret"; break;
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
    case ScrollMarkKind::Caret:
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
  const bool right = !p.sb_left;
  const int sx = scroll_marker_strip_x(p);
  const int tip_x = right ? sx + kSbMarkW - 1 : sx;
  const int w = kSbMarkW;
  const int half = std::max(2, (kSbMarkW + 1) / 2);
  SDL_SetRenderDrawBlendMode(app.sdl, SDL_BLENDMODE_NONE);
  for (const ScrollMarker& m : marks) {
    const int y = marker_row(app, p, m.y);
    const xanatoo::theme::Rgb c = marker_color(app, m.kind);
    if (m.kind == ScrollMarkKind::Subsection) {
      // Smaller, set back from the track: chapters stand out.
      const int sw = std::max(3, w * 2 / 3);
      triangle(app.sdl, tip_x, y, sw, std::max(1, half * 2 / 3), right, c);
    } else {
      triangle(app.sdl, tip_x, y, w, half, right, c);
    }
  }
  // The hovered one: a line across the track ties it to its place, and it
  // is drawn again on top.
  if (app.hover.scroll_marker_pane == pi) {
    const ScrollMarker& m = app.hover.scroll_marker;
    const int y = marker_row(app, p, m.y);
    const xanatoo::theme::Rgb c = marker_color(app, m.kind);
    const xanatoo::theme::Rgb e = darker(c);
    SDL_SetRenderDrawColor(app.sdl, e.r, e.g, e.b, 255);
    const SDL_Rect line{sb_x(p) + 1, y - 1, kSbW - 2, 2};
    xanatoo::sdl::fill_rect(app.sdl, &line);
    triangle(app.sdl, tip_x + (right ? 1 : -1), y, w + 1, half + 1, right, c, e);
  }
}

}  // namespace xanatoo::app
