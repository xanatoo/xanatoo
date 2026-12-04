// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// Reading trail (docs/READING.md): samples what each view shows a few
// times a second, credits the time to the reading units on screen while
// the reader seems to read (window focused, not flinging, not idle), keeps
// the trails per page address in the side store and paints the scrollbar
// after-image.

#include "xanatoo/app.hpp"
#include "xanatoo/editor.hpp"
#include "xanatoo/locator.hpp"
#include "xanatoo/reading.hpp"
#include "xanatoo/sidestore.hpp"
#include "xanatoo/theme.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>
#include <unordered_set>

namespace xanatoo::app {
namespace {

constexpr Uint32 kSampleMs = 250;   // how often attention is credited
constexpr Uint32 kSaveMs = 15000;   // how often trails are written
constexpr Uint32 kSettleMs = 1000;  // edits: units are rebuilt after a pause
constexpr Uint32 kStripMs = 1000;   // a growing trail repaints at most this often
constexpr int kShades = 8;
constexpr float kOtherViewWeight = 0.25f;  // views without the focus

int64_t wall_ms() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             std::chrono::system_clock::now().time_since_epoch())
      .count();
}

bool window_active(App& app) {
  if (!app.window) return false;
  const auto flags = SDL_GetWindowFlags(app.window);
  return (flags & SDL_WINDOW_INPUT_FOCUS) &&
         !(flags & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_HIDDEN));
}

// The page address the trail of view `p` belongs to; empty when the view
// is not tracked (no page yet, loading, a source or gallery projection).
std::string trail_key(App& app, Pane& p) {
  if (p.buf == kNoBuffer) return {};
  const DocBuffer* b = find_buf(app, p.buf);
  if (!b || b->placeholder || b->blank_tab) return {};
  if (p.source_doc && p.source_buf == p.buf) return {};
  return page_address(pane_page(app, p));
}

ReadingDoc& trail_doc(App& app, const std::string& key) {
  auto [it, fresh] = app.reading.docs.try_emplace(key);
  if (fresh) {
    it->second.trail = xanatoo::load_reading_trail(key);
    if (auto info = xanatoo::load_reading_doc(key)) it->second.info = *info;
  }
  return it->second;
}

// The reading units of a buffer; null while its document is still being
// edited (rebuilt once it rested kSettleMs, or at once with `force`). A
// first document is built at once.
const xanatoo::ReadingUnits* units_of(App& app, BufferId id, Uint32 now,
                                      bool force = false) {
  const DocBuffer* b = find_buf(app, id);
  if (!b) return nullptr;
  ReadingUnitsCache& c = app.reading.units[id];
  if (c.valid && c.doc_gen == b->doc_gen) return &c.units;
  if (c.seen_gen != b->doc_gen || c.seen_at == 0) {
    c.seen_gen = b->doc_gen;
    c.seen_at = now ? now : 1;
  }
  if (c.valid && !force && now - c.seen_at < kSettleMs) return nullptr;
  c.units = xanatoo::reading_units(b->doc);
  c.doc_gen = b->doc_gen;
  c.valid = true;
  return &c.units;
}

// The units on screen in view `p` with their visible parts; `screen_cost`
// gets the cost of what is visible.
std::vector<xanatoo::ReadingVisible> visible_units(
    const Pane& p, const xanatoo::ReadingUnits& u, float& screen_cost) {
  std::vector<xanatoo::ReadingVisible> vis;
  screen_cost = 0.f;
  const float top = p.scroll_y;
  const float bottom = p.scroll_y + static_cast<float>(p.h);
  std::unordered_set<xanatoo::NodeId> done;
  for (const xanatoo::LayoutBox& b : p.layout.boxes) {
    if (b.height <= 0.f || b.y >= bottom || b.y + b.height <= top) continue;
    auto it = u.by_node.find(b.node);
    if (it == u.by_node.end() || !done.insert(b.node).second) continue;
    for (uint32_t i = it->second.first; i < it->second.second; ++i) {
      const xanatoo::ReadingUnit& unit = u.units[i];
      const float y0 = b.y + b.height * unit.begin;
      const float y1 = b.y + b.height * unit.end;
      const float h = y1 - y0;
      const float v0 = std::max(y0, top), v1 = std::min(y1, bottom);
      if (h <= 0.f || v1 <= v0) continue;
      const float a = (v0 - y0) / h, z = (v1 - y0) / h;
      vis.push_back({unit.key, unit.cost, a, z});
      screen_cost += unit.cost * (z - a);
    }
  }
  return vis;
}

// Views that are on screen: the centre panes and unshaded windows.
bool view_shown(App& app, int pi) {
  if (pi < kCentreViews) return true;
  for (const FloatWindow& w : app.soft_wins)
    if (w.view == pi) return !float_shaded(w);
  return false;
}

void credit_views(App& app, const std::vector<int>& views, float dt,
                  Uint32 now) {
  const double t = now / 1000.0;
  const int64_t wall = wall_ms();
  for (int pi : views) {
    Pane& p = app.panes[pi];
    if (p.h <= 0 || !view_shown(app, pi) || pane_paged(app, p) ||
        p.layout_buf != p.buf)
      continue;
    const std::string key = trail_key(app, p);
    if (key.empty()) continue;
    const xanatoo::ReadingUnits* u = units_of(app, p.buf, now);
    if (!u) continue;
    float screen_cost = 0.f;
    const auto vis = visible_units(p, *u, screen_cost);
    if (vis.empty()) continue;
    if (xanatoo::reading_moving_fast(
            std::vector<xanatoo::ReadingScrollSample>(p.reading.samples.begin(),
                                                      p.reading.samples.end()),
            t, static_cast<float>(p.h))) {
      p.reading.dwell = 0.f;
      continue;
    }
    if (xanatoo::reading_idle(t, app.reading.last_input / 1000.0, screen_cost))
      continue;
    ReadingDoc& d = trail_doc(app, key);
    const float w = pi == app.focus ? 1.f : kOtherViewWeight;
    float fresh = 0.f;
    if (xanatoo::reading_credit(d.trail, vis, dt * w, wall, &fresh) > 0.f) {
      ++d.version;
      d.info.read_cost =
          xanatoo::reading_read_cost(*u, d.trail, 0, u->units.size());
      d.info.total_cost = u->total_cost;
      if (d.info.total_cost > 0.f)
        app.reading.progress[key] =
            std::min(1.f, d.info.read_cost / d.info.total_cost);
    }
    // Resting here: the top unit on screen is where reading continues.
    if (pi == app.focus) {
      p.reading.dwell += fresh;
      if (p.reading.dwell >= xanatoo::kReadingPositionDwell)
        d.info.position = vis.front().key;
    }
    if (d.info.title.empty()) d.info.title = buffer_tab_label(app, p.buf);
  }
}

// Opening a page that was read before, at its top: say where reading
// stopped (once per page and view).
void offer_continue(App& app, int pi, Uint32 now) {
  Pane& p = app.panes[pi];
  if (pi != app.focus || p.layout_buf != p.buf) return;
  const std::string key = trail_key(app, p);
  if (key.empty() || key == p.reading.offered) return;
  p.reading.offered = key;
  if (p.scroll_y > 1.f || pane_paged(app, p)) return;
  ReadingDoc& d = trail_doc(app, key);
  if (d.trail.empty()) return;
  const xanatoo::ReadingUnits* u = units_of(app, p.buf, now);
  if (!u || !xanatoo::reading_continue(*u, d.trail, d.info.position)) return;
  const float read = xanatoo::reading_read_cost(*u, d.trail, 0, u->units.size());
  const int pct = u->total_cost > 0.f
                      ? static_cast<int>(std::lround(100.f * std::min(1.f, read / u->total_cost)))
                      : 0;
  flash_status(app, "Read before (" + std::to_string(pct) +
                        " %) \xE2\x80\x94 Go \xE2\x86\x92 Continue Reading");
}

}  // namespace

void note_reading_input(App& app, const SDL_Event& ev) {
  using K = xanatoo::sdl::EventKind;
  switch (xanatoo::sdl::event_kind(ev)) {
    case K::MouseWheel:
    case K::MouseButtonDown:
    case K::MouseButtonUp:
    case K::MouseMotion:
    case K::TextInput:
    case K::FingerDown:
    case K::FingerMotion:
    case K::FingerUp:
    case K::GamepadButtonDown:
    case K::GamepadButtonUp:
    case K::KeyDown:
    case K::KeyUp:
      app.reading.last_input = SDL_GetTicks();
      break;
    default:
      break;
  }
}

void update_reading(App& app) {
  ReadingState& rs = app.reading;
  const Uint32 now = SDL_GetTicks();
  const double t = now / 1000.0;
  const std::vector<int> views = live_views(app);
  for (int pi : views) {
    ReadingView& rv = app.panes[pi].reading;
    if (rv.buf != app.panes[pi].buf) {
      rv.samples.clear();
      rv.dwell = 0.f;
      rv.buf = app.panes[pi].buf;
    }
    rv.samples.push_back({t, app.panes[pi].scroll_y});
    while (rv.samples.size() > 2 && rv.samples.front().t < t - 1.0)
      rv.samples.pop_front();
  }
  if (rs.last_sample == 0) rs.last_sample = now;
  if (const Uint32 elapsed = now - rs.last_sample; elapsed >= kSampleMs) {
    rs.last_sample = now;
    // A stalled frame (dialog, suspend) is not reading time.
    const float dt = static_cast<float>(std::min<Uint32>(elapsed, 1000)) / 1000.f;
    if (app.view_settings.track_reading && window_active(app) &&
        !media_fullscreen(app))
      credit_views(app, views, dt, now);
    offer_continue(app, app.focus, now);
  }
  if (rs.save_due == 0) rs.save_due = now + kSaveMs;
  if (static_cast<int32_t>(now - rs.save_due) >= 0) {
    save_reading(app);
    rs.save_due = now + kSaveMs;
    // Unit tables of closed buffers.
    for (auto it = rs.units.begin(); it != rs.units.end();)
      it = find_buf(app, it->first) ? std::next(it) : rs.units.erase(it);
  }
}

void save_reading(App& app) {
  const int64_t wall = wall_ms();
  for (auto& [key, d] : app.reading.docs)
    xanatoo::save_reading_trail(key, d.info, d.trail, wall);
}

float reading_progress(App& app, std::string_view address) {
  const std::string key = xanatoo::parse_locator(address).base;
  if (key.empty()) return -1.f;
  auto [it, fresh] = app.reading.progress.try_emplace(key, -1.f);
  if (fresh)
    if (auto info = xanatoo::load_reading_doc(key); info && info->total_cost > 0.f)
      it->second = std::min(1.f, info->read_cost / info->total_cost);
  return it->second;
}

const std::vector<float>& reading_outline(App& app) {
  ReadingState& rs = app.reading;
  Pane& p = focused_pane(app);
  const Uint32 now = SDL_GetTicks();
  const std::string key = trail_key(app, p);
  const DocBuffer* b = find_buf(app, p.buf);
  if (key.empty() || !b) {
    rs.outline.assign(app.outline.size(), -1.f);
    return rs.outline;
  }
  const ReadingDoc& d = trail_doc(app, key);
  const bool same = rs.outline_buf == p.buf && rs.outline_gen == b->doc_gen &&
                    rs.outline_rows == app.outline.size() &&
                    rs.outline.size() == app.outline.size();
  if (same && (rs.outline_version == d.version || now - rs.outline_built < kStripMs))
    return rs.outline;
  const xanatoo::ReadingUnits* u = units_of(app, p.buf, now);
  if (!u) {
    if (rs.outline.size() != app.outline.size())
      rs.outline.assign(app.outline.size(), -1.f);
    return rs.outline;
  }
  rs.outline_buf = p.buf;
  rs.outline_gen = b->doc_gen;
  rs.outline_rows = app.outline.size();
  rs.outline_version = d.version;
  rs.outline_built = now;
  // A row covers its heading's units up to the next row at its level or
  // above (its whole section, nested rows included). The preamble row:
  // everything before the first heading.
  const size_t n = app.outline.size();
  std::vector<size_t> start(n, SIZE_MAX);
  for (size_t i = 0; i < n; ++i) {
    const OutlineEntry& e = app.outline[i];
    if (e.preamble) {
      start[i] = 0;
      continue;
    }
    for (xanatoo::NodeId id : {e.node, e.section})
      if (auto it = u->by_node.find(id); it != u->by_node.end()) {
        start[i] = it->second.first;
        break;
      }
  }
  rs.outline.assign(n, -1.f);
  for (size_t i = 0; i < n; ++i) {
    if (start[i] == SIZE_MAX) continue;
    size_t end = u->units.size();
    for (size_t j = i + 1; j < n; ++j) {
      if (start[j] == SIZE_MAX) continue;
      if (app.outline[i].preamble || app.outline[j].level <= app.outline[i].level) {
        end = start[j];
        break;
      }
    }
    if (end <= start[i]) continue;
    float total = 0.f;
    for (size_t k = start[i]; k < end; ++k) total += u->units[k].cost;
    if (total <= 0.f) continue;
    rs.outline[i] = std::min(
        1.f, xanatoo::reading_read_cost(*u, d.trail, start[i], end) / total);
  }
  return rs.outline;
}

void continue_reading(App& app, int pi) {
  if (pi < 0 || pi >= kMaxViews) return;
  Pane& p = app.panes[pi];
  const std::string key = trail_key(app, p);
  if (key.empty()) {
    flash_status(app, "No reading trail here");
    return;
  }
  ReadingDoc& d = trail_doc(app, key);
  const xanatoo::ReadingUnits* u = units_of(app, p.buf, SDL_GetTicks(), true);
  const auto at =
      u ? xanatoo::reading_continue(*u, d.trail, d.info.position) : std::nullopt;
  if (!at) {
    flash_status(app, d.trail.empty() ? "Nothing read on this page yet"
                                      : "Everything on this page is read");
    return;
  }
  const xanatoo::ReadingUnit unit = u->units[*at];
  xanatoo::Document& doc = doc_of(app, p);
  if (p.section_focus) set_pane_cut(app, p, xanatoo::enclosing_section(doc, unit.node));
  expand_ancestors_for_node(app, unit.node);
  reveal_hit(app, p, unit.node);
  if (app.needs_layout) layout_panes(app);
  p.sel = {};
  p.sel.focus = {unit.node, 0, 0};
  if (xanatoo::is_text_node_kind(doc.get(unit.node).kind))
    xanatoo::ensure_valid_caret(doc, p.sel.focus);
  p.sel.anchor = p.sel.focus;
  scroll_caret_to_top(app, p);
  // A chunk deep in a long block: its own part of the block.
  if (unit.begin > 0.f && !pane_paged(app, p))
    for (const xanatoo::LayoutBox& b : p.layout.boxes)
      if (b.node == unit.node) {
        const float y = b.y + b.height * unit.begin - 24.f;
        p.scroll_y = std::clamp(y, 0.f, std::max(0.f, pane_max_scroll(app, p)));
        app.needs_layout = true;
        ensure_virtual_layout(app, p);
        break;
      }
  reset_blink(app);
  flash_status(app, "Continue reading");
}

const ReadingDoc* reading_doc_of(App& app, int pi) {
  if (pi < 0 || pi >= kMaxViews) return nullptr;
  const std::string key = trail_key(app, app.panes[pi]);
  if (key.empty()) return nullptr;
  return &trail_doc(app, key);
}

bool reading_trail_shown(App& app, int pi) {
  const ReadingDoc* d = reading_doc_of(app, pi);
  return d && !d->trail.empty();
}

void clear_reading(App& app, int pi, bool all) {
  if (all) {
    xanatoo::clear_reading_trail({});
    app.reading.progress.clear();
    for (auto& [key, d] : app.reading.docs) {
      d.trail.clear();
      d.info = {};
      ++d.version;
    }
    return;
  }
  if (pi < 0 || pi >= kMaxViews) return;
  const std::string key = trail_key(app, app.panes[pi]);
  if (key.empty()) return;
  xanatoo::clear_reading_trail(key);
  app.reading.progress.erase(key);
  ReadingDoc& d = trail_doc(app, key);
  d.info = {};
  d.trail.clear();
  ++d.version;
}

void draw_reading_strip(App& app, int pi, int x, int top, int w, int h,
                        float content_h) {
  if (!app.view_settings.reading_trail || h <= 1 || w <= 0 ||
      content_h < 1.f)
    return;
  Pane& p = app.panes[pi];
  if (pane_paged(app, p) || p.layout_buf != p.buf) return;
  const std::string key = trail_key(app, p);
  if (key.empty()) return;
  const ReadingDoc& d = trail_doc(app, key);
  ReadingView& rv = p.reading;
  if (d.trail.empty()) {
    rv.strip.clear();
    rv.strip_version = d.version;
    return;
  }
  const Uint32 now = SDL_GetTicks();
  const bool moved = rv.strip_layout != p.layout.generation ||
                     rv.strip_track_h != h || rv.strip_content_h != content_h;
  const bool grew = rv.strip_version != d.version &&
                    now - rv.strip_built >= kStripMs;
  if (moved || grew) {
    // While the document is being edited the old strip stays.
    if (const xanatoo::ReadingUnits* u = units_of(app, p.buf, now)) {
      rv.strip_layout = p.layout.generation;
      rv.strip_track_h = h;
      rv.strip_content_h = content_h;
      rv.strip_version = d.version;
      rv.strip_built = now;
      rv.strip.clear();
      // Block tops (estimated off the materialised band), and real heights
      // where the layout has the box; otherwise up to the next block.
      const auto& block_y = scroll_block_y(app, p);
      std::unordered_map<xanatoo::NodeId, float> box_h;
      for (const xanatoo::LayoutBox& b : p.layout.boxes)
        if (b.height > 0.f && u->by_node.count(b.node)) box_h.emplace(b.node, b.height);
      struct Span {
        float y0, y1;
        size_t first, last;
      };
      std::vector<Span> nodes;
      for (const auto& unit : u->units) {
        if (!nodes.empty() && u->units[nodes.back().first].node == unit.node) {
          nodes.back().last++;
          continue;
        }
        auto it = block_y.find(unit.node);
        if (it == block_y.end()) continue;
        const size_t i = static_cast<size_t>(&unit - u->units.data());
        nodes.push_back({it->second, -1.f, i, i + 1});
      }
      for (size_t i = 0; i < nodes.size(); ++i) {
        const auto bh = box_h.find(u->units[nodes[i].first].node);
        float end = content_h;
        for (size_t j = i + 1; j < nodes.size(); ++j)
          if (nodes[j].y0 > nodes[i].y0) {
            end = nodes[j].y0;
            break;
          }
        nodes[i].y1 = bh != box_h.end() ? nodes[i].y0 + bh->second : end;
      }
      const float scale = static_cast<float>(h - 1) / content_h;
      std::vector<float> read(static_cast<size_t>(h), 0.f);
      std::vector<float> total(static_cast<size_t>(h), 0.f);
      for (const Span& s : nodes) {
        for (size_t i = s.first; i < s.last; ++i) {
          const auto& unit = u->units[i];
          const float y0 = s.y0 + (s.y1 - s.y0) * unit.begin;
          const float y1 = s.y0 + (s.y1 - s.y0) * unit.end;
          const int r0 = std::clamp(static_cast<int>(y0 * scale), 0, h - 1);
          const int r1 = std::clamp(static_cast<int>(y1 * scale), r0, h - 1);
          float frac = 0.f;
          if (auto e = d.trail.find(unit.key); e != d.trail.end())
            frac = xanatoo::reading_fraction(e->second);
          const float per = unit.cost / static_cast<float>(r1 - r0 + 1);
          for (int r = r0; r <= r1; ++r) {
            total[static_cast<size_t>(r)] += per;
            read[static_cast<size_t>(r)] += per * frac;
          }
        }
      }
      for (int r = 0; r < h; ++r) {
        const float tot = total[static_cast<size_t>(r)];
        const int shade =
            tot > 0.f ? static_cast<int>(std::lround(
                            read[static_cast<size_t>(r)] / tot * kShades))
                      : 0;
        if (shade <= 0) continue;
        if (!rv.strip.empty() && rv.strip.back().shade == shade &&
            rv.strip.back().y + rv.strip.back().h == r)
          rv.strip.back().h++;
        else
          rv.strip.push_back({r, 1, static_cast<uint8_t>(shade)});
      }
    }
  }
  if (rv.strip.empty()) return;
  SDL_BlendMode old = SDL_BLENDMODE_NONE;
  SDL_GetRenderDrawBlendMode(app.sdl, &old);
  SDL_SetRenderDrawBlendMode(app.sdl, SDL_BLENDMODE_BLEND);
  const xanatoo::theme::Rgb c = xanatoo::theme::palette().scroll_read;
  for (const ReadingStrip& s : rv.strip) {
    const int alpha = 40 + (150 * s.shade) / kShades;
    SDL_SetRenderDrawColor(app.sdl, c.r, c.g, c.b, static_cast<Uint8>(alpha));
    SDL_Rect r{x, top + s.y, w, s.h};
    xanatoo::sdl::fill_rect(app.sdl, &r);
  }
  SDL_SetRenderDrawBlendMode(app.sdl, old);
}

}  // namespace xanatoo::app
