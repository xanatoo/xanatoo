// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

// The page viewer (docs/FIXED_LAYOUT.md "Page viewer"): a document of
// fixed-layout pages (PDF, DjVu, comic archives) is laid out as sheets on a
// desk (sheets.hpp) instead of running text: scrolled, one page or a
// two-page spread per screen, or an overview grid, at a fitted or free
// zoom, with a page strip on top (Ui::sheet_bars → sheet_command). The
// pages are drawn from thumtoo tiles (app_pagetiles.cpp).

#include "xanatoo/app.hpp"

#include "xanatoo/locator.hpp"
#include "xanatoo/paths.hpp"
#include "xanatoo/sdl.hpp"
#include "xanatoo/service_bar.hpp"
#include "xanatoo/theme.hpp"
#include "xanatoo/util.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>

namespace xanatoo::app {

namespace {

using xanatoo::SheetFit;
using xanatoo::SheetMode;

constexpr float kMinZoom = 0.05f;
constexpr float kMaxZoom = 16.f;
constexpr float kMinThumb = 60.f;
constexpr float kMaxThumb = 800.f;
constexpr float kZoomStep = 1.25f;
constexpr float kScrollStep = 48.f;

float view_w(const Pane& p) {
  return static_cast<float>(std::max(1, p.w - sb_reserve(p)));
}
float view_h(const Pane& p) { return static_cast<float>(std::max(1, p.h)); }

xanatoo::SheetGeometry geometry(const App& app, const SheetView& sv) {
  xanatoo::SheetGeometry g;
  if (sv.settings.mode == SheetMode::Grid)
    g.label_h = static_cast<float>(app.ui_font.line_height()) + 8.f;
  return g;
}

SheetFit default_fit(SheetMode m) {
  return m == SheetMode::Scroll ? SheetFit::Width : SheetFit::Page;
}

const xanatoo::PositionedImage* page_image(const Pane& p, int page) {
  const SheetView& sv = p.sheets;
  if (page < 0 || static_cast<size_t>(page) >= sv.geom.image_of.size())
    return nullptr;
  const int k = sv.geom.image_of[static_cast<size_t>(page)];
  if (k < 0 || static_cast<size_t>(k) >= p.layout.images.size()) return nullptr;
  return &p.layout.images[static_cast<size_t>(k)];
}

void clamp_scroll(App& app, Pane& p) {
  SheetView& sv = p.sheets;
  p.scroll_y = std::clamp(p.scroll_y, 0.f, pane_max_scroll(app, p));
  sv.scroll_x = std::clamp(sv.scroll_x, 0.f,
                           std::max(0.f, sv.geom.width - view_w(p)));
}

// Hold view point (ax, ay) on the spot of the page under it across the
// next layout.
void hold_point(Pane& p, float ax, float ay) {
  SheetView& sv = p.sheets;
  if (!sv.on) return;
  const float cx = sv.scroll_x + ax, cy = p.scroll_y + ay;
  int page = xanatoo::sheet_page_at(sv.geom, cx, cy);
  if (page < 0) page = xanatoo::sheet_current_page(sv.geom, p.scroll_y, view_h(p));
  const xanatoo::PositionedImage* im = page_image(p, page);
  if (!im || im->width <= 0.f || im->height <= 0.f) return;
  sv.anchor = page;
  sv.u = (cx - im->x) / im->width;
  sv.v = (cy - im->y) / im->height;
  sv.ax = ax;
  sv.ay = ay;
}

// Show `page` from its top (its slot in the reader modes), centred across.
void show_page(App& app, Pane& p, int page) {
  SheetView& sv = p.sheets;
  if (sv.pages.empty()) return;
  page = std::clamp(page, 0, static_cast<int>(sv.pages.size()) - 1);
  p.scroll_y = xanatoo::sheet_page_scroll(sv.geom, page, geometry(app, sv).margin);
  if (const xanatoo::PositionedImage* im = page_image(p, page))
    sv.scroll_x = im->x + im->width * 0.5f - view_w(p) * 0.5f;
  clamp_scroll(app, p);
}

// After a relayout: the asked-for page, else the held point.
void restore_place(App& app, Pane& p) {
  SheetView& sv = p.sheets;
  if (sv.pending_page >= 0) {
    show_page(app, p, sv.pending_page);
  } else if (const xanatoo::PositionedImage* im = page_image(p, sv.anchor)) {
    p.scroll_y = im->y + sv.v * im->height - sv.ay;
    sv.scroll_x = im->x + sv.u * im->width - sv.ax;
    clamp_scroll(app, p);
    // Reader modes: a slot that fits stays square on the screen.
    if (sv.settings.mode == SheetMode::Single ||
        sv.settings.mode == SheetMode::Spread) {
      const int s = sv.geom.slot_of[static_cast<size_t>(sv.anchor)];
      const xanatoo::SheetSlot& slot = sv.geom.slots[static_cast<size_t>(s)];
      if (slot.h <= view_h(p) + 0.5f) p.scroll_y = slot.y;
    }
  }
  sv.pending_page = -1;
  sv.anchor = -1;
  clamp_scroll(app, p);
}

void relayout(App& app) { app.needs_layout = true; }

// A new mode shows the page the view stands on (in the overview: the one
// marked). Back from the overview to the mode it came from keeps that
// mode's zoom, other modes start at their usual fit.
void set_mode(App& app, Pane& p, SheetMode m) {
  SheetView& sv = p.sheets;
  if (m == sv.settings.mode) return;
  const int cur = sheet_current(app, p);
  if (m == SheetMode::Grid) {
    sv.back = sv.settings.mode;
    sv.back_fit = sv.settings.fit;
    sv.back_zoom = sv.settings.zoom;
    sv.mark = cur;
  } else if (sv.settings.mode == SheetMode::Grid && m == sv.back) {
    sv.settings.fit = sv.back_fit;
    sv.settings.zoom = sv.back_zoom;
  } else {
    sv.settings.fit = default_fit(m);
  }
  sv.settings.mode = m;
  sv.pending_page = cur;
  relayout(app);
}

// Leave the overview for `page` in the mode it was opened from.
void open_from_grid(App& app, Pane& p, int page) {
  SheetView& sv = p.sheets;
  sv.mark = page;
  set_mode(app, p, sv.back == SheetMode::Grid ? SheetMode::Single : sv.back);
}

// A page turn in reading order (+1 next, -1 previous).
void turn(App& app, Pane& p, int dir) {
  SheetView& sv = p.sheets;
  if (!sv.on || sv.pages.empty()) return;
  const int n = static_cast<int>(sv.pages.size());
  if (sv.settings.mode == SheetMode::Grid) {
    sv.mark = std::clamp(sheet_current(app, p) + dir, 0, n - 1);
    const xanatoo::SheetSlot& slot =
        sv.geom.slots[static_cast<size_t>(sv.geom.slot_of[static_cast<size_t>(sv.mark)])];
    if (slot.y < p.scroll_y) p.scroll_y = slot.y;
    if (slot.y + slot.h > p.scroll_y + view_h(p))
      p.scroll_y = slot.y + slot.h - view_h(p);
    clamp_scroll(app, p);
    return;
  }
  const int cur = std::max(0, sheet_current(app, p));
  if (sv.settings.mode == SheetMode::Scroll) {
    show_page(app, p, cur + dir);
    return;
  }
  const int s = sv.geom.slot_of[static_cast<size_t>(cur)];
  const int to = std::clamp(s + dir, 0, static_cast<int>(sv.geom.slots.size()) - 1);
  show_page(app, p, sv.geom.slots[static_cast<size_t>(to)].first);
}

// Reader modes: a wheel notch / arrow scrolls inside a slot taller than the
// view and turns the page at its edge.
void scroll_or_turn(App& app, Pane& p, float dy, bool throttle) {
  SheetView& sv = p.sheets;
  const bool reader = sv.settings.mode == SheetMode::Single ||
                      sv.settings.mode == SheetMode::Spread;
  if (!reader) {
    p.scroll_y += dy;
    clamp_scroll(app, p);
    return;
  }
  const int s = xanatoo::sheet_slot_at(sv.geom, p.scroll_y + 0.5f);
  if (s < 0) return;
  const xanatoo::SheetSlot& slot = sv.geom.slots[static_cast<size_t>(s)];
  const float top = slot.y;
  const float bottom = std::max(top, slot.y + slot.h - view_h(p));
  const bool at_edge = dy > 0.f ? p.scroll_y >= bottom - 0.5f
                                : p.scroll_y <= top + 0.5f;
  if (!at_edge) {
    p.scroll_y = std::clamp(p.scroll_y + dy, top, bottom);
    return;
  }
  const Uint32 now = xanatoo::sdl::ticks();
  if (throttle && now - app.page_turn_at <= 140) return;
  app.page_turn_at = now;
  const int to = s + (dy > 0.f ? 1 : -1);
  if (to < 0 || static_cast<size_t>(to) >= sv.geom.slots.size()) return;
  const xanatoo::SheetSlot& next = sv.geom.slots[static_cast<size_t>(to)];
  // Going back into a tall slot lands on its bottom.
  p.scroll_y = dy > 0.f ? next.y : std::max(next.y, next.y + next.h - view_h(p));
  clamp_scroll(app, p);
}

int parse_int(std::string_view s, int fallback) {
  int v = fallback;
  std::from_chars(s.data(), s.data() + s.size(), v);
  return v;
}

SDL_Rect content_rect(const Pane& p) {
  return SDL_Rect{p.x, p.y, static_cast<int>(view_w(p)), static_cast<int>(view_h(p))};
}

bool inside(const SDL_Rect& r, int x, int y) {
  return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
}

void fill_rgba(App& app, const SDL_Rect& r, xanatoo::Rgba c) {
  xanatoo::theme::fill(app.sdl, r, xanatoo::theme::rgb(c.r, c.g, c.b), c.a);
}

}  // namespace

namespace {

std::string pages_conf_path() {
  const std::string dir = xanatoo::state_dir();
  if (dir.empty()) return {};
  return (std::filesystem::path(dir) / "pages.conf").string();
}

xanatoo::SheetMemories read_pages_conf() {
  const std::string path = pages_conf_path();
  if (path.empty()) return {};
  std::ifstream in(path, std::ios::binary);
  if (!in) return {};
  const std::string text((std::istreambuf_iterator<char>(in)),
                         std::istreambuf_iterator<char>());
  return xanatoo::parse_sheet_memories(text);
}

xanatoo::SheetMemories& sheet_memories(App& app) {
  if (!app.sheet_memories_loaded) {
    app.sheet_memories = read_pages_conf();
    app.sheet_memories_loaded = true;
  }
  return app.sheet_memories;
}

// What the view would be opened with again: its settings (the overview
// saves the mode it returns to) and the current page.
xanatoo::SheetMemory current_memory(const App& app, const Pane& p) {
  const SheetView& sv = p.sheets;
  xanatoo::SheetMemory m;
  m.settings = sv.settings;
  if (m.settings.mode == SheetMode::Grid) {
    m.settings.mode = sv.back;
    m.settings.fit = sv.back_fit;
    m.settings.zoom = sv.back_zoom;
  }
  m.page = std::max(0, sheet_current(app, p));
  return m;
}

// Settings for a page document just opened in the view: remembered ones,
// else the defaults; the remembered page is scrolled to on first layout.
void open_settings(App& app, Pane& p) {
  SheetView& sv = p.sheets;
  sv.settings = xanatoo::default_sheet_settings(
      xanatoo::sheet_pages_comic(sv.pages));
  sv.address = xanatoo::parse_locator(pane_address(app, p)).base;
  sv.remembered = {sv.settings, 0};
  if (const xanatoo::SheetMemory* m =
          xanatoo::find_sheet_memory(sheet_memories(app), sv.address)) {
    sv.settings = m->settings;
    sv.remembered = *m;
    if (m->page > 0 && m->page < static_cast<int>(sv.pages.size()))
      sv.pending_page = m->page;
  }
}

// Notes a changed place / setting of the view for pages.conf.
void note_memory(App& app, Pane& p) {
  SheetView& sv = p.sheets;
  if (!sv.on || sv.address.empty() || sv.pending_page >= 0 || sv.drag) return;
  const xanatoo::SheetMemory m = current_memory(app, p);
  if (m == sv.remembered) return;
  sv.remembered = m;
  xanatoo::remember_sheet(sheet_memories(app), sv.address, m);
  if (std::find(app.sheet_memories_dirty.begin(),
                app.sheet_memories_dirty.end(),
                sv.address) == app.sheet_memories_dirty.end())
    app.sheet_memories_dirty.push_back(sv.address);
  app.sheet_memories_changed_at = xanatoo::sdl::ticks();
}

}  // namespace

void flush_sheet_memories(App& app, bool now) {
  if (app.sheet_memories_dirty.empty()) return;
  if (!now && xanatoo::sdl::ticks() - app.sheet_memories_changed_at < 2000)
    return;
  std::vector<std::string> dirty;
  dirty.swap(app.sheet_memories_dirty);
  if (xanatoo::no_save()) return;
  const std::string path = pages_conf_path();
  if (path.empty() || !xanatoo::ensure_dir(xanatoo::state_dir())) return;
  // Other processes write the file too: start from what is there now and
  // put in only the documents changed here.
  xanatoo::SheetMemories merged = read_pages_conf();
  for (const std::string& address : dirty)
    if (const xanatoo::SheetMemory* m =
            xanatoo::find_sheet_memory(app.sheet_memories, address))
      xanatoo::remember_sheet(merged, address, *m);
  if (!xanatoo::write_file_atomic(path, xanatoo::format_sheet_memories(merged)))
    std::cerr << "Could not write " << path << "\n";
  app.sheet_memories = std::move(merged);
}

bool pane_sheet_doc(App& app, Pane& p) {
  SheetView& sv = p.sheets;
  const DocBuffer* b = find_buf(app, p.buf);
  if (!b || b->placeholder) {
    sv.doc = false;
    return false;
  }
  if (sv.buf != p.buf) {  // another document: its own settings
    sv = SheetView{};
    sv.buf = p.buf;
  }
  // A loaded document can replace the first one without a new doc_gen
  // (load_into_buffer): its size tells them apart too.
  if (sv.doc_gen != b->doc_gen || sv.doc_nodes != b->doc.next_id) {
    const bool had = !sv.pages.empty();
    sv.pages = xanatoo::sheet_pages(b->doc);
    sv.doc_gen = b->doc_gen;
    sv.doc_nodes = b->doc.next_id;
    if (!had && !sv.pages.empty()) open_settings(app, p);
    if (sv.mark >= static_cast<int>(sv.pages.size())) sv.mark = -1;
  }
  // Pipes and the gallery show something else made from the document.
  sv.doc = !sv.pages.empty() && !p.source_doc && !pane_gallery(p) &&
           !pane_image_view(p);
  if (sv.doc) note_memory(app, p);
  return sv.doc;
}

int sheet_bar_h(const App& app, const Pane& p) {
  const int width = p.w + (p.sb_left ? kSbW : 0);
  if (!p.sheets.doc || width <= 0 || app.chrome_hidden || media_fullscreen(app))
    return 0;
  return static_cast<int>(std::lround(xanatoo::service_bar_row_h(app.ui_scale) +
                                      2.f * xanatoo::kServiceBarPadY));
}

bool layout_sheet_pane(App& app, Pane& p) {
  SheetView& sv = p.sheets;
  const bool was_on = sv.on && p.layout_buf == p.buf;
  sv.on = false;
  if (!sv.doc || sv.buf != p.buf) return false;
  const float vw = view_w(p), vh = view_h(p);
  const int iw = static_cast<int>(vw), ih = static_cast<int>(vh);
  if (was_on && sv.anchor < 0 && sv.pending_page < 0 &&
      (sv.laid != sv.settings || sv.laid_w != iw || sv.laid_h != ih)) {
    // A new size or setting: keep the middle of the view where it is.
    sv.on = true;
    hold_point(p, vw * 0.5f, sv.settings.mode == SheetMode::Scroll ? vh * 0.5f : 0.f);
    sv.on = false;
  }
  p.pages.on = false;
  const xanatoo::Document& doc = doc_of(app, p);
  sv.geom = xanatoo::layout_sheets(doc, sv.pages, sv.settings, vw, vh,
                                   geometry(app, sv));
  p.layout = sv.geom.layout;
  p.layout_buf = p.buf;
  p.chrome_parts = 0;
  p.nav_parts = 0;
  p.has_headings = xanatoo::document_has_headings(doc);
  p.has_images = pane_gallery(p) != nullptr ||
      xanatoo::document_has_images(doc, pane_cut(app, p));
  p.materialised_top = 0.f;
  p.materialised_bottom = p.layout.content_height;
  sv.on = true;
  sv.laid = sv.settings;
  sv.laid_w = iw;
  sv.laid_h = ih;
  if (!was_on && sv.pending_page < 0 && sv.anchor < 0) {
    // First layout of this document in the view: from the top, centred.
    sv.scroll_x = std::max(0.f, (sv.geom.width - vw) * 0.5f);
    clamp_scroll(app, p);
    return true;
  }
  restore_place(app, p);
  return true;
}

int sheet_current(const App& app, const Pane& p) {
  (void)app;
  const SheetView& sv = p.sheets;
  if (!sv.on || sv.pages.empty()) return -1;
  if (sv.settings.mode == SheetMode::Grid && sv.mark >= 0)
    return std::min(sv.mark, static_cast<int>(sv.pages.size()) - 1);
  return xanatoo::sheet_current_page(sv.geom, p.scroll_y, view_h(p));
}

void sheet_zoom(App& app, Pane& p, int steps, float x, float y) {
  SheetView& sv = p.sheets;
  if (!sv.on) return;
  hold_point(p, x - static_cast<float>(p.x), y - static_cast<float>(p.y));
  if (sv.settings.mode == SheetMode::Grid) {
    sv.settings.thumb =
        steps == 0 ? xanatoo::SheetSettings{}.thumb
                   : std::clamp(sv.settings.thumb *
                                    std::pow(kZoomStep, static_cast<float>(steps)),
                                kMinThumb, kMaxThumb);
  } else if (steps == 0) {
    sv.settings.fit = default_fit(sv.settings.mode);
  } else {
    // From the scale the page under the view shows at now.
    const xanatoo::PositionedImage* im = page_image(p, sheet_current(app, p));
    const float now = im && im->page_w > 0
                          ? im->width / static_cast<float>(im->page_w)
                          : sv.settings.zoom;
    sv.settings.zoom = std::clamp(
        now * std::pow(kZoomStep, static_cast<float>(steps)), kMinZoom, kMaxZoom);
    // Snap near 100 %.
    if (std::abs(sv.settings.zoom - 1.f) < 0.04f) sv.settings.zoom = 1.f;
    sv.settings.fit = SheetFit::Zoom;
  }
  relayout(app);
}

bool sheet_touch_pan(App& app, int pi, float dx, float dy) {
  if (pi < 0 || !view_live(app, pi)) return false;
  Pane& p = app.panes[pi];
  SheetView& sv = p.sheets;
  if (!sv.on) return false;
  const float x0 = sv.scroll_x;
  sv.scroll_x -= dx;
  clamp_scroll(app, p);
  sv.over_x += dx + (sv.scroll_x - x0);  // what the pages did not follow
  const bool reader = sv.settings.mode == SheetMode::Single ||
                      sv.settings.mode == SheetMode::Spread;
  if (!reader) return false;
  // Inside the slot the view stands on; past its edge only counts.
  const int s = xanatoo::sheet_slot_at(sv.geom, p.scroll_y + 0.5f);
  const float y0 = p.scroll_y;
  if (s >= 0) {
    const xanatoo::SheetSlot& slot = sv.geom.slots[static_cast<size_t>(s)];
    const float bottom = std::max(slot.y, slot.y + slot.h - view_h(p));
    p.scroll_y = std::clamp(p.scroll_y - dy, slot.y, bottom);
  }
  sv.over_y += dy + (p.scroll_y - y0);
  return true;
}

void sheet_touch_end(App& app, int pi) {
  if (pi < 0 || !view_live(app, pi)) return;
  Pane& p = app.panes[pi];
  SheetView& sv = p.sheets;
  const float ox = sv.over_x, oy = sv.over_y;
  sv.over_x = sv.over_y = 0.f;
  if (!sv.on || (sv.settings.mode != SheetMode::Single &&
                 sv.settings.mode != SheetMode::Spread))
    return;
  const float need = 48.f * app.ui_scale;
  if (std::abs(ox) >= std::abs(oy) && std::abs(ox) >= need) {
    const int dir = ox < 0.f ? 1 : -1;  // pulled left: the next page
    turn(app, p, sv.settings.rtl ? -dir : dir);
  } else if (std::abs(oy) > std::abs(ox) && std::abs(oy) >= need) {
    // Pulled up past the bottom: the next page, from its top; down past
    // the top: the previous one, from its bottom.
    scroll_or_turn(app, p, oy < 0.f ? 1.f : -1.f, false);
  }
}

bool sheet_pinch_begin(App& app, int pi, float x, float y) {
  if (pi < 0 || !view_live(app, pi)) return false;
  Pane& p = app.panes[pi];
  SheetView& sv = p.sheets;
  if (!sv.on) return false;
  sv.over_x = sv.over_y = 0.f;
  hold_point(p, x - static_cast<float>(p.x), y - static_cast<float>(p.y));
  sv.pinch_page = sv.anchor;
  sv.pinch_u = sv.u;
  sv.pinch_v = sv.v;
  sv.anchor = -1;
  if (sv.settings.mode == SheetMode::Grid) {
    sv.pinch_base = sv.settings.thumb;
  } else {
    const xanatoo::PositionedImage* im = page_image(p, sv.pinch_page);
    sv.pinch_base = im && im->page_w > 0
                        ? im->width / static_cast<float>(im->page_w)
                        : sv.settings.zoom;
  }
  return true;
}

void sheet_pinch(App& app, int pi, float factor, float x, float y) {
  if (pi < 0 || !view_live(app, pi)) return;
  Pane& p = app.panes[pi];
  SheetView& sv = p.sheets;
  if (!sv.on || sv.pinch_page < 0 || !(factor > 0.f)) return;
  if (sv.settings.mode == SheetMode::Grid) {
    sv.settings.thumb = std::clamp(sv.pinch_base * factor, kMinThumb, kMaxThumb);
  } else {
    sv.settings.zoom = std::clamp(sv.pinch_base * factor, kMinZoom, kMaxZoom);
    sv.settings.fit = SheetFit::Zoom;
  }
  // The held point goes under the midpoint on the next layout.
  sv.anchor = sv.pinch_page;
  sv.u = sv.pinch_u;
  sv.v = sv.pinch_v;
  sv.ax = x - static_cast<float>(p.x);
  sv.ay = y - static_cast<float>(p.y);
  relayout(app);
}

void sheet_command(App& app, Pane& p, std::string_view arg) {
  SheetView& sv = p.sheets;
  if (!sv.doc) return;
  const int n = static_cast<int>(sv.pages.size());
  const float cx = static_cast<float>(p.x) + view_w(p) * 0.5f;
  const float cy = static_cast<float>(p.y) + view_h(p) * 0.5f;
  const bool grid = sv.settings.mode == SheetMode::Grid;
  if (xanatoo::starts_with(arg, "mode:")) {
    SheetMode m = sv.settings.mode;
    if (xanatoo::parse_sheet_mode(arg.substr(5), m)) set_mode(app, p, m);
  } else if (arg == "grid") {
    if (grid)
      open_from_grid(app, p, std::max(0, sheet_current(app, p)));
    else
      set_mode(app, p, SheetMode::Grid);
  } else if (arg == "fit:width" || arg == "fit:page") {
    if (grid) open_from_grid(app, p, std::max(0, sheet_current(app, p)));
    if (sv.settings.mode == SheetMode::Grid) return;
    sv.settings.fit = arg == "fit:width" ? SheetFit::Width : SheetFit::Page;
    sv.pending_page = sheet_current(app, p);
    relayout(app);
  } else if (arg == "zoom:in" || arg == "zoom:out" || arg == "zoom:reset") {
    sheet_zoom(app, p, arg == "zoom:in" ? 1 : arg == "zoom:out" ? -1 : 0, cx, cy);
  } else if (xanatoo::starts_with(arg, "zoom:")) {
    const int pct = parse_int(arg.substr(5), 0);
    if (pct <= 0) return;
    if (grid) {
      open_from_grid(app, p, std::max(0, sheet_current(app, p)));
    } else {
      hold_point(p, view_w(p) * 0.5f, view_h(p) * 0.5f);
    }
    sv.settings.zoom = std::clamp(static_cast<float>(pct) / 100.f, kMinZoom, kMaxZoom);
    sv.settings.fit = SheetFit::Zoom;
    relayout(app);
  } else if (xanatoo::starts_with(arg, "page:")) {
    if (n == 0) return;
    const int page = std::clamp(parse_int(arg.substr(5), 1), 1, n) - 1;
    if (grid) {
      sv.mark = page;
      turn(app, p, 0);
    } else {
      show_page(app, p, page);
    }
  } else if (arg == "next" || arg == "prev") {
    turn(app, p, arg == "next" ? 1 : -1);
  } else if (arg == "first" || arg == "last") {
    if (n == 0) return;
    const int page = arg == "first" ? 0 : n - 1;
    if (grid) {
      sv.mark = page;
      turn(app, p, 0);
    } else {
      show_page(app, p, page);
    }
  } else if (arg == "cover" || arg == "rtl") {
    bool& flag = arg == "cover" ? sv.settings.cover_alone : sv.settings.rtl;
    flag = !flag;
    sv.pending_page = sheet_current(app, p);
    relayout(app);
  }
}

void draw_sheet_view(App& app, int pi) {
  namespace th = xanatoo::theme;
  Pane& p = app.panes[pi];
  SheetView& sv = p.sheets;
  const SDL_Rect clip = content_rect(p);
  xanatoo::sdl::set_clip_rect(app.sdl, &clip);
  const xanatoo::BlockStyle& desk = app.style[xanatoo::BlockRole::Gallery];
  const xanatoo::BlockStyle& sheet = app.style[xanatoo::BlockRole::Page];
  fill_rgba(app, clip, desk.background.visible() ? desk.background
                                                 : xanatoo::Rgba{64, 64, 64, 255});
  const float sy = std::round(p.scroll_y);
  const float sx = std::round(sv.scroll_x);
  const float ox = static_cast<float>(p.x) - sx;
  const float oy = static_cast<float>(p.y) - sy;
  const bool grid = sv.settings.mode == SheetMode::Grid;
  const int mark = grid ? sheet_current(app, p) : -1;
  const th::Palette& pal = th::palette();
  for (size_t i = 0; i < sv.geom.image_of.size(); ++i) {
    const xanatoo::PositionedImage* im = page_image(p, static_cast<int>(i));
    if (!im) continue;
    const SDL_Rect r{static_cast<int>(std::lround(ox + im->x)),
                     static_cast<int>(std::lround(oy + im->y)),
                     std::max(1, static_cast<int>(std::lround(im->width))),
                     std::max(1, static_cast<int>(std::lround(im->height)))};
    const float label_h = grid ? geometry(app, sv).label_h : 0.f;
    if (r.y > clip.y + clip.h || r.y + r.h + static_cast<int>(label_h) < clip.y ||
        r.x > clip.x + clip.w || r.x + r.w < clip.x)
      continue;
    if (static_cast<int>(i) == mark) {
      const int m = std::max(2, static_cast<int>(std::lround(3.f * app.ui_scale)));
      th::fill(app.sdl, SDL_Rect{r.x - m, r.y - m, r.w + 2 * m, r.h + 2 * m},
               pal.accent);
    } else if (sheet.border.visible()) {
      fill_rgba(app, SDL_Rect{r.x - 1, r.y - 1, r.w + 2, r.h + 2}, sheet.border);
    }
    fill_rgba(app, r, sheet.background.visible() ? sheet.background
                                                 : xanatoo::Rgba{255, 255, 255, 255});
    if (grid) {
      const xanatoo::Rgba c = desk.color.visible() ? desk.color
                                                   : xanatoo::Rgba{220, 220, 220, 255};
      const xanatoo::SheetPage& pg = sv.pages[i];
      const int cell_w = static_cast<int>(std::round(sv.settings.thumb * 0.78f));
      const std::string text = fit_text(app.ui_font, pg.label, std::max(8, cell_w));
      const float tw = static_cast<float>(app.ui_font.measure(text));
      const float cx = static_cast<float>(r.x) + static_cast<float>(r.w) * 0.5f;
      app.renderer.draw_text(app.ui_font, std::round(cx - tw * 0.5f),
                             static_cast<float>(r.y + r.h + 4 + app.ui_font.ascender()),
                             text, c.r, c.g, c.b);
    }
  }
  draw_page_tiles(app, pi, clip, sy - static_cast<float>(p.y), sx);
  // Across: a thin thumb along the bottom when the canvas is wider.
  if (sv.geom.width > view_w(p) + 0.5f) {
    const int bar = std::max(3, static_cast<int>(std::lround(5.f * app.ui_scale)));
    const float frac = view_w(p) / sv.geom.width;
    const int tw = std::max(16, static_cast<int>(std::lround(frac * view_w(p))));
    const float room = view_w(p) - static_cast<float>(tw);
    const float pos = sv.scroll_x / std::max(1.f, sv.geom.width - view_w(p));
    th::fill(app.sdl,
             SDL_Rect{clip.x + static_cast<int>(std::lround(room * pos)),
                      clip.y + clip.h - bar - 2, tw, bar},
             pal.text_dim, 170);
  }
}

namespace {

// What a click at (x, y) in a sheet view does: the overview page it opens,
// or the turn (-1 / +1, already in reading direction) of an outer quarter.
// Shared by the click and the pointer cursor.
struct SheetClick {
  int page = -1;
  int turn = 0;
};

SheetClick sheet_click_at(const Pane& p, int x, int y) {
  const SheetView& sv = p.sheets;
  SheetClick c;
  if (!sv.on || !inside(content_rect(p), x, y)) return c;
  switch (sv.settings.mode) {
    case SheetMode::Grid:
      c.page = xanatoo::sheet_page_at(sv.geom,
                                      sv.scroll_x + static_cast<float>(x - p.x),
                                      p.scroll_y + static_cast<float>(y - p.y));
      break;
    case SheetMode::Single:
    case SheetMode::Spread: {
      // The outer quarters turn the page (the way they point).
      const float fx = static_cast<float>(x - p.x) / view_w(p);
      const int dir = fx < 0.25f ? -1 : fx > 0.75f ? 1 : 0;
      c.turn = sv.settings.rtl ? -dir : dir;
      break;
    }
    case SheetMode::Scroll:
      break;
  }
  return c;
}

}  // namespace

SDL_Cursor* sheet_cursor_at(App& app, int x, int y) {
  for (int pi : live_views(app)) {
    const Pane& p = app.panes[pi];
    if (p.sheets.drag && p.sheets.dragged) return app.cursor_sizeall;
  }
  const int pi = pane_at(app, static_cast<float>(x), static_cast<float>(y));
  if (pi < 0) return nullptr;
  const SheetClick c = sheet_click_at(app.panes[pi], x, y);
  return c.page >= 0 || c.turn != 0 ? app.cursor_hand : nullptr;
}

bool sheet_pointer_down(App& app, int pi, int x, int y) {
  if (pi < 0 || !view_live(app, pi)) return false;
  Pane& p = app.panes[pi];
  SheetView& sv = p.sheets;
  if (!sv.on || !inside(content_rect(p), x, y)) return false;
  focus_view(app, pi);
  app.key_focus = KeyFocus::Document;
  sv.drag = true;
  sv.dragged = false;
  sv.drag_x = sv.press_x = x;
  sv.drag_y = sv.press_y = y;
  return true;
}

bool sheet_pointer_motion(App& app, int x, int y) {
  for (int pi : live_views(app)) {
    Pane& p = app.panes[pi];
    SheetView& sv = p.sheets;
    if (!sv.drag) continue;
    if (!sv.on) {
      sv.drag = false;
      continue;
    }
    if (std::abs(x - sv.press_x) > 4 || std::abs(y - sv.press_y) > 4)
      sv.dragged = true;
    if (sv.dragged) {
      p.scroll_y -= static_cast<float>(y - sv.drag_y);
      sv.scroll_x -= static_cast<float>(x - sv.drag_x);
      clamp_scroll(app, p);
    }
    sv.drag_x = x;
    sv.drag_y = y;
    return true;
  }
  return false;
}

bool sheet_pointer_up(App& app, int x, int y) {
  for (int pi : live_views(app)) {
    Pane& p = app.panes[pi];
    SheetView& sv = p.sheets;
    if (!sv.drag) continue;
    sv.drag = false;
    if (sv.dragged || !sv.on) return true;
    const SheetClick c = sheet_click_at(p, x, y);
    if (c.page >= 0)
      open_from_grid(app, p, c.page);
    else if (c.turn != 0)
      turn(app, p, c.turn);
    return true;
  }
  return false;
}

bool sheet_wheel(App& app, int pi, float dx, float dy, bool ctrl, bool shift,
                 int mx, int my) {
  if (pi < 0 || !view_live(app, pi)) return false;
  Pane& p = app.panes[pi];
  SheetView& sv = p.sheets;
  if (!sv.on) return false;
  if (ctrl) {
    if (dy != 0.f)
      sheet_zoom(app, p, dy > 0.f ? 1 : -1, static_cast<float>(mx),
                 static_cast<float>(my));
    return true;
  }
  if (shift && dx == 0.f) std::swap(dx, dy);
  if (dx != 0.f) {
    sv.scroll_x += dx * kScrollStep;
    clamp_scroll(app, p);
  }
  if (dy != 0.f) scroll_or_turn(app, p, -dy * kScrollStep, true);
  return true;
}

bool sheet_key(App& app, SDL_Keycode key, bool ctrl, bool alt, bool shift) {
  if (alt) return false;
  Pane& p = app.panes[app.focus];
  SheetView& sv = p.sheets;
  if (!sv.on) return false;
  const bool grid = sv.settings.mode == SheetMode::Grid;
  const bool reader = sv.settings.mode == SheetMode::Single ||
                      sv.settings.mode == SheetMode::Spread;
  const bool wide = sv.geom.width > view_w(p) + 0.5f;
  const int ahead = sv.settings.rtl && reader ? -1 : 1;
  if (ctrl) {
    if (key == SDLK_HOME || key == SDLK_END) {
      sheet_command(app, p, key == SDLK_HOME ? "first" : "last");
      return true;
    }
    return false;
  }
  switch (key) {
    case SDLK_PAGEDOWN:
    case SDLK_PAGEUP:
      if (!reader) return false;  // a screen of scroll, as everywhere
      turn(app, p, key == SDLK_PAGEDOWN ? 1 : -1);
      return true;
    case SDLK_SPACE:
      if (!reader) return false;
      scroll_or_turn(app, p, (shift ? -1.f : 1.f) * view_h(p) * 0.9f, false);
      return true;
    case SDLK_RIGHT:
    case SDLK_LEFT: {
      const int dir = key == SDLK_RIGHT ? 1 : -1;
      if (grid) {
        turn(app, p, dir);
      } else if (wide && !reader) {
        sv.scroll_x += static_cast<float>(dir) * kScrollStep;
        clamp_scroll(app, p);
      } else {
        turn(app, p, dir * ahead);
      }
      return true;
    }
    case SDLK_DOWN:
    case SDLK_UP: {
      const int dir = key == SDLK_DOWN ? 1 : -1;
      if (grid)
        turn(app, p, dir * sv.geom.columns);
      else
        scroll_or_turn(app, p, static_cast<float>(dir) * kScrollStep, false);
      return true;
    }
    case SDLK_HOME:
    case SDLK_END:
      sheet_command(app, p, key == SDLK_HOME ? "first" : "last");
      return true;
    case SDLK_g:
      if (shift) return false;
      sheet_command(app, p, "grid");
      return true;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
      if (!grid) return false;
      open_from_grid(app, p, std::max(0, sheet_current(app, p)));
      return true;
    case SDLK_ESCAPE:
      if (!grid) return false;
      open_from_grid(app, p, std::max(0, sheet_current(app, p)));
      return true;
    default:
      return false;
  }
}

}  // namespace xanatoo::app
