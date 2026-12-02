// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

// The page viewer's layout (pure, sheets.hpp, docs/FIXED_LAYOUT.md).

#include "xanatoo/sheets.hpp"

#include "xanatoo/util.hpp"

#include <algorithm>
#include <cmath>

namespace xanatoo {

SheetSettings default_sheet_settings(bool comic) {
  SheetSettings s;
  if (comic) {
    s.mode = SheetMode::Single;
    s.fit = SheetFit::Page;
  }
  return s;
}

std::string_view sheet_mode_name(SheetMode m) {
  switch (m) {
    case SheetMode::Scroll: return "scroll";
    case SheetMode::Single: return "single";
    case SheetMode::Spread: return "spread";
    case SheetMode::Grid: return "grid";
  }
  return "scroll";
}

bool parse_sheet_mode(std::string_view s, SheetMode& out) {
  for (SheetMode m : {SheetMode::Scroll, SheetMode::Single, SheetMode::Spread,
                      SheetMode::Grid})
    if (s == sheet_mode_name(m)) {
      out = m;
      return true;
    }
  return false;
}

std::vector<SheetPage> sheet_pages(const Document& doc) {
  std::vector<SheetPage> pages;
  if (doc.root == INVALID_NODE) return pages;
  std::vector<NodeId> stack{doc.root};
  while (!stack.empty()) {
    const NodeId id = stack.back();
    stack.pop_back();
    if (id == INVALID_NODE || id >= doc.next_id) continue;
    const Node& n = doc.get(id);
    switch (n.kind) {
      case NodeKind::Document:
      case NodeKind::Section:
        stack.insert(stack.end(), n.children.rbegin(), n.children.rend());
        break;
      case NodeKind::Header:
        break;
      case NodeKind::Paragraph: {
        // The notice of an unreadable page, or the empty paragraph a
        // loaded buffer gets for its caret.
        bool empty = true;
        for (const auto& span : n.spans) empty &= span.text.empty();
        if (!empty && !starts_with(n.label, "page-")) return {};
        break;
      }
      case NodeKind::Page:
        if (n.width <= 0 || n.height <= 0) return {};
        pages.push_back({id, n.width, n.height, n.src, n.alt});
        break;
      default:
        return {};
    }
  }
  return pages;
}

bool sheet_pages_comic(const std::vector<SheetPage>& pages) {
  return !pages.empty() &&
         pages.front().src.find("//archive:") != std::string::npos;
}

namespace {

bool wide(const SheetPage& p) { return p.w > p.h; }

}  // namespace

std::vector<SheetGroup> sheet_groups(const std::vector<SheetPage>& pages,
                                     const SheetSettings& s) {
  std::vector<SheetGroup> out;
  const int n = static_cast<int>(pages.size());
  if (s.mode != SheetMode::Spread) {
    for (int i = 0; i < n; ++i) out.push_back({i, 1});
    return out;
  }
  int i = 0;
  if (s.cover_alone && n > 0) out.push_back({i++, 1});
  while (i < n) {
    if (!wide(pages[static_cast<size_t>(i)]) && i + 1 < n &&
        !wide(pages[static_cast<size_t>(i + 1)])) {
      out.push_back({i, 2});
      i += 2;
    } else {
      out.push_back({i++, 1});
    }
  }
  return out;
}

namespace {

void add_page(SheetLayout& out, const SheetPage& p, int index, float x,
              float y, float w, float h) {
  PositionedImage im{p.node, x, y, w, h, p.src, {}};
  im.page_w = p.w;
  im.page_h = p.h;
  out.image_of[static_cast<size_t>(index)] =
      static_cast<int>(out.layout.images.size());
  out.layout.images.push_back(std::move(im));
  out.layout.boxes.push_back({p.node, x, y, w, h});
}

// Scale of a group's native size (pages brought to the first page's
// height) on screen.
float group_scale(const SheetSettings& s, float native_w, float native_h,
                  float room_w, float room_h) {
  const float by_w = room_w / std::max(1.f, native_w);
  switch (s.fit) {
    case SheetFit::Width: return by_w;
    case SheetFit::Page: return std::min(by_w, room_h / std::max(1.f, native_h));
    case SheetFit::Zoom: return s.zoom;
  }
  return by_w;
}

void layout_grid(SheetLayout& out, const std::vector<SheetPage>& pages,
                 const SheetSettings& s, float view_w, const SheetGeometry& g) {
  const float cell_h = std::max(24.f, s.thumb);
  const float cell_w = std::round(cell_h * 0.78f);
  const float room = std::max(cell_w, view_w - 2.f * g.margin);
  const int cols =
      std::max(1, static_cast<int>((room + g.gap) / (cell_w + g.gap)));
  out.columns = cols;
  const float used = static_cast<float>(cols) * cell_w +
                     static_cast<float>(cols - 1) * g.gap;
  const float x0 = std::max(g.margin, std::floor((view_w - used) * 0.5f));
  out.width = std::max(view_w, used + 2.f * g.margin);
  const int n = static_cast<int>(pages.size());
  float y = g.margin;
  for (int first = 0; first < n; first += cols) {
    const int count = std::min(cols, n - first);
    const float row_h = cell_h + g.label_h;
    for (int k = 0; k < count; ++k) {
      const SheetPage& p = pages[static_cast<size_t>(first + k)];
      const float sc = std::min(cell_w / static_cast<float>(p.w),
                                cell_h / static_cast<float>(p.h));
      const float w = std::max(1.f, std::round(static_cast<float>(p.w) * sc));
      const float h = std::max(1.f, std::round(static_cast<float>(p.h) * sc));
      const float cx = x0 + static_cast<float>(k) * (cell_w + g.gap);
      // Bottom-aligned in the cell, so the labels share a line.
      add_page(out, p, first + k, cx + std::round((cell_w - w) * 0.5f),
               y + cell_h - h, w, h);
      out.slot_of[static_cast<size_t>(first + k)] =
          static_cast<int>(out.slots.size());
    }
    out.slots.push_back({first, count, y - g.gap * 0.5f, row_h + g.gap});
    y += row_h + g.gap;
  }
  out.layout.content_height = y - g.gap + g.margin;
}

}  // namespace

SheetLayout layout_sheets(const Document& doc,
                          const std::vector<SheetPage>& pages,
                          const SheetSettings& s, float view_w, float view_h,
                          const SheetGeometry& g) {
  static uint64_t next_generation = 0;
  SheetLayout out;
  // Apart from the text layouts' numbers (LayoutEngine::layout).
  out.layout.generation = (uint64_t{1} << 63) | ++next_generation;
  out.width = view_w;
  out.slot_of.assign(pages.size(), 0);
  out.image_of.assign(pages.size(), -1);
  view_w = std::max(1.f, view_w);
  view_h = std::max(1.f, view_h);
  const float room_w = std::max(1.f, view_w - 2.f * g.margin);
  const float room_h = std::max(1.f, view_h - 2.f * g.margin);

  if (s.mode == SheetMode::Grid) {
    layout_grid(out, pages, s, view_w, g);
  } else {
    // First the groups' sizes, then their places (centred in the canvas,
    // which is as wide as the widest group).
    struct Placed {
      SheetGroup grp;
      float w = 0.f, h = 0.f;
      std::vector<float> widths;  // per page, in reading order
    };
    std::vector<Placed> placed;
    float widest = 0.f;
    for (const SheetGroup& grp : sheet_groups(pages, s)) {
      Placed p{grp, 0.f, 0.f, {}};
      const SheetPage& a = pages[static_cast<size_t>(grp.first)];
      float native_w = 0.f;
      std::vector<float> native;
      for (int k = 0; k < grp.count; ++k) {
        const SheetPage& b = pages[static_cast<size_t>(grp.first + k)];
        const float w = static_cast<float>(b.w) * static_cast<float>(a.h) /
                        static_cast<float>(b.h);
        native.push_back(w);
        native_w += w;
      }
      const float sc =
          group_scale(s, native_w, static_cast<float>(a.h), room_w, room_h);
      for (float w : native) {
        p.widths.push_back(std::max(1.f, std::round(w * sc)));
        p.w += p.widths.back();
      }
      p.h = std::max(1.f, std::round(static_cast<float>(a.h) * sc));
      widest = std::max(widest, p.w);
      placed.push_back(std::move(p));
    }
    out.width = std::max(view_w, widest + 2.f * g.margin);
    const bool scroll = s.mode == SheetMode::Scroll;
    float y = g.margin;
    for (const Placed& p : placed) {
      const float slot_h = scroll ? p.h : std::max(view_h, p.h + 2.f * g.margin);
      const float slot_y = scroll ? y : y - g.margin;
      const float top = scroll ? y : slot_y + std::max(g.margin, std::round((slot_h - p.h) * 0.5f));
      float x = std::round((out.width - p.w) * 0.5f);
      std::vector<int> order;
      for (int k = 0; k < p.grp.count; ++k) order.push_back(k);
      if (s.rtl) std::reverse(order.begin(), order.end());
      for (int k : order) {
        const int index = p.grp.first + k;
        add_page(out, pages[static_cast<size_t>(index)], index, x, top,
                 p.widths[static_cast<size_t>(k)], p.h);
        out.slot_of[static_cast<size_t>(index)] = static_cast<int>(out.slots.size());
        x += p.widths[static_cast<size_t>(k)];
      }
      out.slots.push_back({p.grp.first, p.grp.count, slot_y, slot_h});
      y = scroll ? y + p.h + g.gap : slot_y + slot_h + g.margin;
    }
    out.layout.content_height =
        placed.empty() ? 0.f : scroll ? y - g.gap + g.margin : y - g.margin;
  }

  // Outline sections and their headings stand at their first page, so
  // outline jumps and the current section work on the canvas.
  std::vector<NodeId> waiting;
  std::vector<NodeId> stack{doc.root};
  while (!stack.empty()) {
    const NodeId id = stack.back();
    stack.pop_back();
    if (id == INVALID_NODE || id >= doc.next_id) continue;
    const Node& n = doc.get(id);
    if (n.kind == NodeKind::Section || n.kind == NodeKind::Header) {
      waiting.push_back(id);
    } else if (n.kind == NodeKind::Page) {
      for (const SheetPage& p : pages) {
        if (p.node != id) continue;
        const int index = static_cast<int>(&p - pages.data());
        const SheetSlot& slot =
            out.slots[static_cast<size_t>(out.slot_of[static_cast<size_t>(index)])];
        for (NodeId w : waiting)
          out.layout.boxes.push_back({w, 0.f, slot.y, out.width, 0.f});
        waiting.clear();
        break;
      }
    }
    if (n.kind == NodeKind::Document || n.kind == NodeKind::Section)
      stack.insert(stack.end(), n.children.rbegin(), n.children.rend());
  }
  for (NodeId w : waiting)
    out.layout.boxes.push_back(
        {w, 0.f, out.layout.content_height, out.width, 0.f});
  out.layout.materialised_top = 0.f;
  out.layout.materialised_bottom = out.layout.content_height;
  return out;
}

int sheet_slot_at(const SheetLayout& l, float y) {
  if (l.slots.empty()) return -1;
  const auto it = std::upper_bound(
      l.slots.begin(), l.slots.end(), y,
      [](float v, const SheetSlot& s) { return v < s.y; });
  if (it == l.slots.begin()) return 0;
  return static_cast<int>(it - l.slots.begin()) - 1;
}

int sheet_current_page(const SheetLayout& l, float scroll_y, float view_h) {
  if (l.image_of.empty()) return -1;
  const float line = scroll_y + view_h / 3.f;
  int best = -1;
  for (size_t i = 0; i < l.image_of.size(); ++i) {
    const int k = l.image_of[i];
    if (k < 0) continue;
    const PositionedImage& im = l.layout.images[static_cast<size_t>(k)];
    best = static_cast<int>(i);
    if (im.y + im.height > line) break;
  }
  if (best < 0) return -1;
  // A spread / overview row: its first page.
  const SheetSlot& s = l.slots[static_cast<size_t>(l.slot_of[static_cast<size_t>(best)])];
  return l.columns > 1 ? best : s.first;
}

float sheet_page_scroll(const SheetLayout& l, int page, float margin) {
  if (page < 0 || static_cast<size_t>(page) >= l.slot_of.size()) return 0.f;
  const SheetSlot& s = l.slots[static_cast<size_t>(l.slot_of[static_cast<size_t>(page)])];
  const int k = l.image_of[static_cast<size_t>(page)];
  if (k >= 0 && s.h <= l.layout.images[static_cast<size_t>(k)].height + 0.5f)
    return std::max(0.f, l.layout.images[static_cast<size_t>(k)].y - margin);
  return std::max(0.f, s.y);
}

int sheet_page_at(const SheetLayout& l, float x, float y) {
  for (size_t i = 0; i < l.image_of.size(); ++i) {
    const int k = l.image_of[i];
    if (k < 0) continue;
    const PositionedImage& im = l.layout.images[static_cast<size_t>(k)];
    if (x >= im.x && x < im.x + im.width && y >= im.y && y < im.y + im.height)
      return static_cast<int>(i);
  }
  return -1;
}

}  // namespace xanatoo
