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
#include "xanatoo/gallery.hpp"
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
constexpr Uint32 kHintMs = 30000;  // a caret / pointer moved this recently is a hint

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
    it->second.media_saved = it->second.info.media_pos;
  }
  return it->second;
}

// The reading units of a buffer; null while its document is still being
// edited (rebuilt once it rested kSettleMs, or at once with `force`). A
// first document is built at once.
// Unit costs from the reading speed settings.
xanatoo::ReadingCosts reading_costs(const App& app) {
  xanatoo::ReadingCosts c;
  c.chars_per_second =
      static_cast<float>(std::clamp(app.view_settings.reading_wpm, 50, 2000)) / 10.f;
  c.page = static_cast<float>(std::clamp(app.view_settings.reading_page_s, 1, 600));
  return c;
}

// After a reading speed change the entries still hold the old costs: give
// them the units' (credit stays seconds spent, so the read share follows).
void sync_costs(App& app, ReadingDoc& d, const xanatoo::ReadingUnits& u) {
  if (d.costs_gen == app.reading.costs_gen) return;
  d.costs_gen = app.reading.costs_gen;
  for (const xanatoo::ReadingUnit& unit : u.units)
    if (auto it = d.trail.find(unit.key); it != d.trail.end())
      it->second.cost = unit.cost;
  ++d.version;
}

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
  c.units = xanatoo::reading_units(b->doc, reading_costs(app));
  c.doc_gen = b->doc_gen;
  c.valid = true;
  return &c.units;
}

// The units on screen in view `p` with their visible parts; `screen_cost`
// gets the cost of what is visible. A paged view cuts blocks at page
// breaks: their pieces are put together again.
std::vector<xanatoo::ReadingVisible> visible_units(
    App& app, const Pane& p, const xanatoo::ReadingUnits& u,
    float& screen_cost) {
  std::vector<xanatoo::ReadingBox> boxes;
  boxes.reserve(p.layout.boxes.size());
  for (const xanatoo::LayoutBox& b : p.layout.boxes)
    boxes.push_back({b.node, b.y, b.height});
  return xanatoo::reading_visible(u, boxes, p.scroll_y,
                                  p.scroll_y + static_cast<float>(p.h),
                                  pane_paged(app, p), screen_cost);
}

// The single image of a `|gallery|item:N` view, as a visible unit: the
// page's unit for that picture when it has one, else its own key.
std::optional<xanatoo::ReadingVisible> gallery_unit(
    const Pane& p, const xanatoo::ReadingUnits& u) {
  const xanatoo::GalleryItem& item =
      p.gallery.items[static_cast<size_t>(p.gallery.index)];
  const std::string& src = item.thumb.empty() ? item.src : item.thumb;
  if (src.empty()) return std::nullopt;
  const uint64_t key = xanatoo::reading_hash("image:" + src);
  for (const xanatoo::ReadingUnit& unit : u.units)
    if (unit.key == key) return xanatoo::ReadingVisible{key, unit.cost, 0.f, 1.f};
  return xanatoo::ReadingVisible{key, xanatoo::ReadingCosts{}.image, 0.f, 1.f};
}

// Text to speech is reading view `pi` aloud right now (not away, not
// detached, playing).
bool speech_reading_view(const App& app, int pi) {
  const SpeechReader& s = app.speech;
  return s.playing && !s.away && !s.detached && s.view == pi &&
         app.panes[pi].buf == s.buffer;
}

// Views that are on screen: the centre panes and unshaded windows.
bool view_shown(App& app, int pi) {
  if (pi < kCentreViews) return true;
  for (const FloatWindow& w : app.soft_wins)
    if (w.view == pi) return !float_shaded(w);
  return false;
}

// Codepoint offset of `c` in its node's text as a fraction of it.
float caret_fraction(const xanatoo::Document& doc, const xanatoo::Caret& c);

// Units [first, end) of each outline row: its heading's units up to the
// next row at its level or above (its whole section, nested rows
// included); the preamble row everything before the first heading. Rows
// without units get an empty range.
std::vector<std::pair<size_t, size_t>> outline_ranges(const App& app,
                                                      const xanatoo::ReadingUnits& u) {
  const size_t n = app.outline.size();
  std::vector<size_t> start(n, SIZE_MAX);
  for (size_t i = 0; i < n; ++i) {
    const OutlineEntry& e = app.outline[i];
    if (e.preamble) {
      start[i] = 0;
      continue;
    }
    for (xanatoo::NodeId id : {e.node, e.section})
      if (auto it = u.by_node.find(id); it != u.by_node.end()) {
        start[i] = it->second.first;
        break;
      }
  }
  std::vector<std::pair<size_t, size_t>> out(n, {0, 0});
  for (size_t i = 0; i < n; ++i) {
    if (start[i] == SIZE_MAX) continue;
    size_t end = u.units.size();
    for (size_t j = i + 1; j < n; ++j) {
      if (start[j] == SIZE_MAX) continue;
      if (app.outline[i].preamble || app.outline[j].level <= app.outline[i].level) {
        end = start[j];
        break;
      }
    }
    out[i] = {start[i], end};
  }
  return out;
}

// The unit of `u` at fraction `f` of `node`'s text, if any.
std::optional<uint64_t> unit_at(const xanatoo::ReadingUnits& u, xanatoo::NodeId node,
                                float f) {
  auto it = u.by_node.find(node);
  if (it == u.by_node.end()) return std::nullopt;
  const auto [first, last] = it->second;
  for (uint32_t i = first; i < last; ++i)
    if (f < u.units[i].end || i + 1 == last) return u.units[i].key;
  return std::nullopt;
}

// Units in view `pi` the reader is likely on: the caret's (and the
// selection's other end) while it moved within kHintMs, and the one under a
// pointer that moved within kHintMs and is over the view's text.
std::vector<uint64_t> hinted_units(App& app, int pi, const xanatoo::ReadingUnits& u,
                                   Uint32 now) {
  std::vector<uint64_t> keys;
  Pane& p = app.panes[pi];
  ReadingView& rv = p.reading;
  const xanatoo::Document& doc = doc_of(app, p);
  if (rv.hint_sel.anchor != p.sel.anchor || rv.hint_sel.focus != p.sel.focus) {
    // The first look at a page only learns where its caret starts.
    rv.hint_sel_at = rv.hint_sel.focus.node == xanatoo::INVALID_NODE &&
                             rv.hint_sel.anchor.node == xanatoo::INVALID_NODE
                         ? 0
                         : now;
    rv.hint_sel = p.sel;
  }
  if (rv.hint_sel_at != 0 && now - rv.hint_sel_at < kHintMs) {
    for (const xanatoo::Caret* c : {&p.sel.focus, &p.sel.anchor})
      if (auto k = unit_at(u, c->node, caret_fraction(doc, *c))) keys.push_back(*k);
  }
  if (!app.pointer_away && now - app.reading.pointer_moved < kHintMs &&
      pane_at(app, app.mouse_x, app.mouse_y) == pi && app.mouse_x >= p.x &&
      app.mouse_x < p.x + p.w && app.mouse_y >= p.y && app.mouse_y < p.y + p.h) {
    if (FloatWindow* w = float_at(app, static_cast<int>(app.mouse_x),
                                  static_cast<int>(app.mouse_y));
        !w || w->view == pi) {
      if (auto hit = xanatoo::hit_test(p.layout, local_x(app, app.mouse_x, pi),
                                       content_y(app, app.mouse_y, pi), p.scroll_y))
        if (auto k = unit_at(u, hit->node, caret_fraction(doc, *hit))) keys.push_back(*k);
    }
  }
  return keys;
}

void credit_views(App& app, const std::vector<int>& views, float dt,
                  Uint32 now) {
  const double t = now / 1000.0;
  const int64_t wall = wall_ms();
  for (int pi : views) {
    Pane& p = app.panes[pi];
    if (p.h <= 0 || !view_shown(app, pi) || p.layout_buf != p.buf) continue;
    // Speech credits what it reads itself (note_speech_heard).
    if (speech_reading_view(app, pi)) {
      p.reading.dwell = 0.f;
      continue;
    }
    // A gallery's single image is credited to its page.
    const std::string key =
        pane_image_view(p) ? page_address(pane_page(app, p)) : trail_key(app, p);
    if (key.empty()) continue;
    const xanatoo::ReadingUnits* u = units_of(app, p.buf, now);
    if (!u) continue;
    float screen_cost = 0.f;
    std::vector<xanatoo::ReadingVisible> vis;
    if (pane_image_view(p)) {
      if (auto g = gallery_unit(p, *u)) {
        vis.push_back(*g);
        screen_cost = g->cost;
      }
    } else {
      vis = visible_units(app, p, *u, screen_cost);
      for (uint64_t k : hinted_units(app, pi, *u, now))
        for (xanatoo::ReadingVisible& v : vis)
          if (v.key == k) v.weight = xanatoo::kReadingHintWeight;
    }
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
    sync_costs(app, d, *u);
    const float w = pi == app.focus ? 1.f : kOtherViewWeight;
    float fresh = 0.f;
    if (pi == app.focus) p.reading.pace_spent += dt;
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
      p.reading.pace_fresh += fresh;
      p.reading.dwell += fresh;
      if (p.reading.dwell >= xanatoo::kReadingPositionDwell)
        d.info.position = vis.front().key;
    }
    if (d.info.title.empty()) d.info.title = buffer_tab_label(app, p.buf);
  }
}

void load_pace(App& app) {
  ReadingState& rs = app.reading;
  if (rs.pace_loaded) return;
  rs.pace_loaded = true;
  if (auto p = xanatoo::load_reading_pace("text")) rs.pace_text = *p;
  if (auto p = xanatoo::load_reading_pace("page")) rs.pace_page = *p;
}

// A pace sample of the focused view: when it moved on by half a screen
// (not more than a screen and a half: a jump) after attention that went
// mostly to text not read before, the text that left the screen and that
// attention are a sample. Back, a jump or another page starts over.
void sample_pace(App& app, int pi, Uint32 now) {
  Pane& p = app.panes[pi];
  ReadingView& rv = p.reading;
  const float h = static_cast<float>(p.h);
  auto restart = [&] {
    rv.pace_y = p.scroll_y;
    rv.pace_spent = rv.pace_fresh = 0.f;
  };
  if (h <= 0.f || p.layout_buf != p.buf || pane_image_view(p) ||
      speech_reading_view(app, pi) || rv.pace_y < 0.f) {
    restart();
    return;
  }
  const float moved = p.scroll_y - rv.pace_y;
  if (moved < -0.1f * h || moved > 1.5f * h) {
    restart();
    return;
  }
  if (moved < 0.5f * h) return;
  const float spent = rv.pace_spent, fresh = rv.pace_fresh;
  const float from = rv.pace_y;
  restart();
  // Mostly re-reading, or barely looked: no sample. A reader slower than
  // assumed has the screen full early, so a third fresh is enough.
  if (spent < 2.f || fresh < spent / 3.f) return;
  const xanatoo::ReadingUnits* u = units_of(app, p.buf, now);
  if (!u) return;
  std::vector<xanatoo::ReadingBox> boxes;
  boxes.reserve(p.layout.boxes.size());
  for (const xanatoo::LayoutBox& b : p.layout.boxes)
    boxes.push_back({b.node, b.y, b.height});
  float gone_cost = 0.f;
  const std::vector<xanatoo::ReadingVisible> gone = xanatoo::reading_visible(
      *u, boxes, from, p.scroll_y, pane_paged(app, p), gone_cost);
  // Text in characters at the speed the costs assume; pages counted.
  const xanatoo::ReadingCosts costs = reading_costs(app);
  double chars = 0.0, pages = 0.0, text_cost = 0.0, page_cost = 0.0;
  for (const xanatoo::ReadingVisible& v : gone) {
    const double part = std::clamp(v.bottom, 0.f, 1.f) - std::clamp(v.top, 0.f, 1.f);
    if (part <= 0.0) continue;
    if (v.kind == xanatoo::ReadingKind::Page) {
      pages += part;
      page_cost += v.cost * part;
    } else if (v.kind == xanatoo::ReadingKind::Text) {
      chars += v.cost * part * costs.chars_per_second;
      text_cost += v.cost * part;
    }
  }
  // The attention went to both in proportion to their cost.
  const double total = text_cost + page_cost;
  if (total <= 0.0) return;
  ReadingState& rs = app.reading;
  load_pace(app);
  bool changed = false;
  if (chars > 0.0)
    changed |= xanatoo::reading_pace_add(rs.pace_text, spent * text_cost / total, chars,
                                         costs.chars_per_second);
  if (pages > 0.0)
    changed |= xanatoo::reading_pace_add(rs.pace_page, spent * page_cost / total, pages,
                                         1.0 / costs.page);
  if (!changed) return;
  xanatoo::save_reading_pace("text", rs.pace_text);
  xanatoo::save_reading_pace("page", rs.pace_page);
  if (app.view_settings.reading_learn) apply_reading_pace(app);
}

// Opening a page that was read before, at its top: say where reading
// stopped (once per page and view).
// The file in the Media panel (not speech, which plays its own clips):
// its trail key, else "".
std::string media_key(const App& app) {
  const AudioPlayer& a = app.audio;
  if (a.url.empty() || !app.speech.sentences.empty()) return {};
  return canonical_media_address(a.url);
}

// Audio / video: the buckets played since the last sample, and the play
// position to resume at. Not gated on the window: listening goes on behind
// other windows.
void credit_media(App& app, float dt) {
  ReadingState& rs = app.reading;
  const AudioPlayer& a = app.audio;
  const std::string key = a.duration > 0 ? media_key(app) : std::string{};
  if (key != rs.media_key) {
    rs.media_key = key;
    rs.media_last = -1;
  }
  if (key.empty()) return;
  const bool playing = a.state == AudioState::Playing;
  if (!playing && a.state != AudioState::Paused && a.state != AudioState::Ended) {
    rs.media_last = -1;
    return;
  }
  ReadingDoc& d = trail_doc(app, key);
  const double pos = audio_position(app);
  const int64_t wall = wall_ms();
  if (playing && rs.media_last >= 0 &&
      xanatoo::reading_play(d.trail, rs.media_last, pos, dt, a.speed / 100.0,
                            a.duration, wall) > 0.f) {
    ++d.version;
    d.info.read_cost = xanatoo::reading_media_read(d.trail, a.duration);
    d.info.total_cost = static_cast<float>(a.duration);
    rs.progress[key] = std::min(1.f, d.info.read_cost / d.info.total_cost);
  }
  rs.media_last = playing ? pos : -1;
  // Played to the end: the next time starts from the beginning.
  d.info.media_pos = a.state == AudioState::Ended ? 0.0 : pos;
  if (!a.title.empty()) d.info.title = a.title;
}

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
  if (!u) return;
  sync_costs(app, d, *u);
  if (!xanatoo::reading_continue(*u, d.trail, d.info.position)) return;
  const float read = xanatoo::reading_read_cost(*u, d.trail, 0, u->units.size());
  const int pct = u->total_cost > 0.f
                      ? static_cast<int>(std::lround(100.f * std::min(1.f, read / u->total_cost)))
                      : 0;
  flash_status(app, "Read before (" + std::to_string(pct) +
                        " %) \xE2\x80\x94 Go \xE2\x86\x92 Continue Reading");
}

// Codepoint offset of `c` in its node's text as a fraction of it.
float caret_fraction(const xanatoo::Document& doc, const xanatoo::Caret& c) {
  if (c.node == xanatoo::INVALID_NODE || c.node >= doc.next_id) return 0.f;
  const xanatoo::Node& n = doc.get(c.node);
  size_t before = 0, total = 0;
  for (size_t i = 0; i < n.spans.size(); ++i) {
    size_t chars = 0;
    for (unsigned char ch : n.spans[i].text)
      if ((ch & 0xC0) != 0x80) ++chars;
    if (i < c.span_index) before += chars;
    else if (i == c.span_index) before += std::min(c.char_index, chars);
    total += chars;
  }
  return total ? std::clamp(static_cast<float>(before) / total, 0.f, 1.f) : 1.f;
}

}  // namespace

void note_speech_heard(App& app, size_t sentence) {
  const SpeechReader& s = app.speech;
  if (!app.view_settings.track_reading || s.detached ||
      sentence >= s.sentences.size())
    return;
  const DocBuffer* b = find_buf(app, s.buffer);
  if (!b || b->doc_gen != s.doc_gen) return;  // node ids no longer hold
  const std::string key = page_address(xanatoo::parse_locator(s.address).base);
  if (key.empty()) return;
  const xanatoo::ReadingUnits* u = units_of(app, s.buffer, SDL_GetTicks(), true);
  if (!u) return;
  const xanatoo::Selection& r = s.sentences[sentence].range;
  xanatoo::Caret from = r.anchor, to = r.focus;
  if (to.node == from.node && (to.span_index < from.span_index ||
                               (to.span_index == from.span_index &&
                                to.char_index < from.char_index)))
    std::swap(from, to);
  ReadingDoc& d = trail_doc(app, key);
  sync_costs(app, d, *u);
  const int64_t wall = wall_ms();
  float got = 0.f;
  if (from.node == to.node) {
    got += xanatoo::reading_hear(d.trail, *u, from.node,
                                 caret_fraction(b->doc, from),
                                 caret_fraction(b->doc, to), wall);
  } else {
    got += xanatoo::reading_hear(d.trail, *u, from.node,
                                 caret_fraction(b->doc, from), 1.f, wall);
    got += xanatoo::reading_hear(d.trail, *u, to.node, 0.f,
                                 caret_fraction(b->doc, to), wall);
  }
  // Listening on: where speech is is where reading continues.
  if (auto it = u->by_node.find(from.node); it != u->by_node.end())
    d.info.position = u->units[it->second.first].key;
  if (got > 0.f) {
    ++d.version;
    d.info.read_cost = xanatoo::reading_read_cost(*u, d.trail, 0, u->units.size());
    d.info.total_cost = u->total_cost;
    if (d.info.total_cost > 0.f)
      app.reading.progress[key] =
          std::min(1.f, d.info.read_cost / d.info.total_cost);
  }
  if (d.info.title.empty()) d.info.title = s.title;
}

void note_reading_input(App& app, const SDL_Event& ev) {
  using K = xanatoo::sdl::EventKind;
  switch (xanatoo::sdl::event_kind(ev)) {
    case K::MouseMotion:
      app.reading.last_input = app.reading.pointer_moved = SDL_GetTicks();
      break;
    case K::MouseWheel:
    case K::MouseButtonDown:
    case K::MouseButtonUp:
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
      rv.pace_y = -1.f;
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
    if (app.view_settings.track_reading) credit_media(app, dt);
    if (app.view_settings.track_reading) sample_pace(app, app.focus, now);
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
  for (auto& [key, d] : app.reading.docs) {
    // The play position only when it moved.
    xanatoo::ReadingDocInfo info = d.info;
    if (info.media_pos == d.media_saved) info.media_pos = -1.0;
    if (xanatoo::save_reading_trail(key, info, d.trail, wall) && info.media_pos >= 0.0)
      d.media_saved = info.media_pos;
  }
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
  ReadingDoc& d = trail_doc(app, key);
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
  sync_costs(app, d, *u);
  rs.outline_buf = p.buf;
  rs.outline_gen = b->doc_gen;
  rs.outline_rows = app.outline.size();
  rs.outline_version = d.version;
  rs.outline_built = now;
  const std::vector<std::pair<size_t, size_t>> ranges = outline_ranges(app, *u);
  rs.outline.assign(ranges.size(), -1.f);
  for (size_t i = 0; i < ranges.size(); ++i) {
    const auto [first, end] = ranges[i];
    if (end <= first) continue;
    float total = 0.f;
    for (size_t k = first; k < end; ++k) total += u->units[k].cost;
    if (total <= 0.f) continue;
    rs.outline[i] =
        std::min(1.f, xanatoo::reading_read_cost(*u, d.trail, first, end) / total);
  }
  return rs.outline;
}

bool mark_outline_section(App& app, size_t row, bool read) {
  Pane& p = focused_pane(app);
  const std::string key = trail_key(app, p);
  if (key.empty() || row >= app.outline.size()) return false;
  const xanatoo::ReadingUnits* u = units_of(app, p.buf, SDL_GetTicks(), true);
  if (!u) return false;
  const auto [first, end] = outline_ranges(app, *u)[row];
  if (end <= first) return false;
  ReadingDoc& d = trail_doc(app, key);
  sync_costs(app, d, *u);
  std::vector<uint64_t> gone;
  if (read)
    xanatoo::reading_mark_read(d.trail, *u, first, end, wall_ms());
  else
    gone = xanatoo::reading_mark_unread(d.trail, *u, first, end);
  ++d.version;
  d.info.read_cost = xanatoo::reading_read_cost(*u, d.trail, 0, u->units.size());
  d.info.total_cost = u->total_cost;
  if (d.info.total_cost > 0.f)
    app.reading.progress[key] = std::min(1.f, d.info.read_cost / d.info.total_cost);
  // Written at once: the store only adds, so the dropped rows (and the
  // lower progress) must not wait for the next save.
  if (read)
    save_reading(app);
  else
    xanatoo::forget_reading_units(key, gone, d.info.read_cost);
  return true;
}

void apply_reading_pace(App& app) {
  load_pace(app);
  ViewSettings& vs = app.view_settings;
  bool changed = false;
  auto take = [&](std::optional<int> learned, int& setting) {
    if (!learned) return;
    if (std::abs(*learned - setting) * 20 <= setting) return;  // within 5 %
    setting = *learned;
    changed = true;
  };
  take(xanatoo::reading_pace_wpm(app.reading.pace_text), vs.reading_wpm);
  take(xanatoo::reading_pace_page_s(app.reading.pace_page), vs.reading_page_s);
  if (!changed) return;
  xanatoo::save_view_settings(vs);
  reading_costs_changed(app);
}

void reading_costs_changed(App& app) {
  ++app.reading.costs_gen;
  app.reading.units.clear();
  app.reading.progress.clear();
}

bool reading_menu_at(App& app, int pi, int x, int y) {
  if (pi < 0 || pi >= kMaxViews) return false;
  const Pane& p = app.panes[pi];
  if (sb_reserve(p) > 0 && x >= sb_x(p) && x < sb_x(p) + kSbW && y >= p.y &&
      y < p.y + p.h)
    return true;
  const char* k = page_help_key(app, pi, x, y);
  return k && std::string_view(k) == "@page-bar";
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
  if (u) sync_costs(app, d, *u);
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
      d.media_saved = 0;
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
  d.media_saved = 0;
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
  ReadingDoc& d = trail_doc(app, key);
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
      sync_costs(app, d, *u);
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
      // The track stands for the document plus any overscroll pad. A block
      // stops at the page, so its trail does not run into that pad.
      const float limit =
          app.view_settings.overscroll
              ? std::min(content_h, std::max(1.f, p.layout.content_height))
              : content_h;
      for (size_t i = 0; i < nodes.size(); ++i) {
        const auto bh = box_h.find(u->units[nodes[i].first].node);
        float end = limit;
        for (size_t j = i + 1; j < nodes.size(); ++j)
          if (nodes[j].y0 > nodes[i].y0) {
            end = nodes[j].y0;
            break;
          }
        const float y1 = bh != box_h.end() ? nodes[i].y0 + bh->second : end;
        nodes[i].y1 = std::min(y1, limit);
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

void draw_reading_pages(App& app, int pi, const SDL_Rect& trough) {
  if (!app.view_settings.reading_trail || trough.w <= 2) return;
  Pane& p = app.panes[pi];
  if (!pane_paged(app, p) || p.layout_buf != p.buf) return;
  const std::string key = trail_key(app, p);
  if (key.empty()) return;
  ReadingDoc& d = trail_doc(app, key);
  ReadingView& rv = p.reading;
  const float stride = std::max(1.f, p.pages.stride);
  const size_t spreads = std::max<size_t>(1, p.pages.map.spread_count());
  const Uint32 now = SDL_GetTicks();
  const bool moved = rv.pages_layout != p.layout.generation ||
                     rv.pages.size() != spreads;
  const bool grew = rv.pages_version != d.version &&
                    now - rv.pages_built >= kStripMs;
  if (moved || grew) {
    if (const xanatoo::ReadingUnits* u = units_of(app, p.buf, now)) {
      sync_costs(app, d, *u);
      rv.pages_layout = p.layout.generation;
      rv.pages_version = d.version;
      rv.pages_built = now;
      // Each block's pieces in order are consecutive slices of it: the
      // part of every unit on each spread.
      std::unordered_map<xanatoo::NodeId, float> total;
      for (const xanatoo::LayoutBox& b : p.layout.boxes)
        if (b.height > 0.f && u->by_node.count(b.node)) total[b.node] += b.height;
      std::unordered_map<xanatoo::NodeId, float> done;
      std::vector<float> read(spreads, 0.f), all(spreads, 0.f);
      for (const xanatoo::LayoutBox& b : p.layout.boxes) {
        auto t = total.find(b.node);
        if (b.height <= 0.f || t == total.end() || t->second <= 0.f) continue;
        float& at = done[b.node];
        const float f0 = at / t->second, f1 = (at + b.height) / t->second;
        at += b.height;
        const size_t s = std::min(
            spreads - 1, static_cast<size_t>(std::max(0.f, b.y) / stride));
        const auto [first, last] = u->by_node.at(b.node);
        for (uint32_t i = first; i < last; ++i) {
          const xanatoo::ReadingUnit& unit = u->units[i];
          const float h = unit.end - unit.begin;
          const float o = std::min(unit.end, f1) - std::max(unit.begin, f0);
          if (h <= 0.f || o <= 0.f) continue;
          const float c = unit.cost * o / h;
          all[s] += c;
          if (auto e = d.trail.find(unit.key); e != d.trail.end())
            read[s] += c * xanatoo::reading_fraction(e->second);
        }
      }
      rv.pages.assign(spreads, 0);
      for (size_t s = 0; s < spreads; ++s)
        if (all[s] > 0.f)
          rv.pages[s] = static_cast<uint8_t>(
              std::lround(read[s] / all[s] * kShades));
    }
  }
  if (rv.pages.empty()) return;
  SDL_BlendMode old = SDL_BLENDMODE_NONE;
  SDL_GetRenderDrawBlendMode(app.sdl, &old);
  SDL_SetRenderDrawBlendMode(app.sdl, SDL_BLENDMODE_BLEND);
  const xanatoo::theme::Rgb c = xanatoo::theme::palette().scroll_read;
  const size_t n = rv.pages.size();
  for (size_t s = 0; s < n; ++s) {
    const int shade = rv.pages[s];
    if (shade <= 0) continue;
    const int x0 = trough.x + static_cast<int>(s * trough.w / n);
    const int x1 = trough.x + static_cast<int>((s + 1) * trough.w / n);
    const int alpha = 60 + (180 * shade) / kShades;
    SDL_SetRenderDrawColor(app.sdl, c.r, c.g, c.b, static_cast<Uint8>(alpha));
    SDL_Rect r{x0, trough.y + trough.h + 1, std::max(1, x1 - x0), 3};
    xanatoo::sdl::fill_rect(app.sdl, &r);
  }
  SDL_SetRenderDrawBlendMode(app.sdl, old);
}

void draw_reading_margin(App& app, int pi) {
  if (!app.view_settings.reading_margin || !app.view_settings.reading_trail) return;
  Pane& p = app.panes[pi];
  if (p.layout_buf != p.buf || pane_image_view(p)) return;
  const ReadingDoc* d = reading_doc_of(app, pi);
  if (!d || d->trail.empty()) return;
  const xanatoo::ReadingUnits* u = units_of(app, p.buf, SDL_GetTicks());
  if (!u) return;
  // Each block's extent among the boxes on screen.
  struct Extent {
    float x, top, bottom;
  };
  std::unordered_map<xanatoo::NodeId, Extent> blocks;
  const float top = p.scroll_y, bottom = p.scroll_y + static_cast<float>(p.h);
  for (const xanatoo::LayoutBox& b : p.layout.boxes) {
    if (b.height <= 0.f || b.y + b.height < top || b.y > bottom) continue;
    if (!u->by_node.contains(b.node)) continue;
    auto [it, added] = blocks.try_emplace(b.node, Extent{b.x, b.y, b.y + b.height});
    if (!added) {
      it->second.x = std::min(it->second.x, b.x);
      it->second.top = std::min(it->second.top, b.y);
      it->second.bottom = std::max(it->second.bottom, b.y + b.height);
    }
  }
  const xanatoo::Rgba& c = app.style.read_mark;
  SDL_SetRenderDrawBlendMode(app.sdl, SDL_BLENDMODE_BLEND);
  const float ox = static_cast<float>(p.x), oy = static_cast<float>(p.y) - p.scroll_y;
  for (const auto& [node, e] : blocks) {
    const auto [first, last] = u->by_node.at(node);
    const float hgt = e.bottom - e.top;
    for (uint32_t i = first; i < last; ++i) {
      const xanatoo::ReadingUnit& unit = u->units[i];
      auto it = d->trail.find(unit.key);
      if (it == d->trail.end()) continue;
      const float f = xanatoo::reading_fraction(it->second);
      if (f < 0.05f) continue;
      const int y0 = static_cast<int>(e.top + unit.begin * hgt + oy);
      const int y1 = static_cast<int>(e.top + unit.end * hgt + oy);
      SDL_Rect r{std::max(static_cast<int>(e.x + ox) - 12, p.x + 1), y0, 3,
                 std::max(1, y1 - y0 - 1)};
      SDL_SetRenderDrawColor(app.sdl, c.r, c.g, c.b,
                             static_cast<Uint8>(std::lround(c.a * std::min(f, 1.f))));
      xanatoo::sdl::fill_rect(app.sdl, &r);
    }
  }
  SDL_SetRenderDrawBlendMode(app.sdl, SDL_BLENDMODE_NONE);
}

std::optional<double> reading_resume_at(App& app, const std::string& url) {
  if (!app.view_settings.track_reading || url.empty()) return std::nullopt;
  const std::string key = canonical_media_address(url);
  if (key.empty()) return std::nullopt;
  const ReadingDoc& d = trail_doc(app, key);
  return xanatoo::reading_media_resume(d.info.media_pos, 0.0);
}

void draw_media_trail(App& app, const SDL_Rect& bar) {
  if (!app.view_settings.reading_trail || bar.w <= 2) return;
  const AudioPlayer& a = app.audio;
  const std::string key = a.duration > 0 ? media_key(app) : std::string{};
  if (key.empty()) return;
  ReadingDoc& d = trail_doc(app, key);
  if (d.trail.empty()) return;
  ReadingState& rs = app.reading;
  const Uint32 now = SDL_GetTicks();
  if (rs.media_strip_key != key || rs.media_strip_duration != a.duration ||
      (rs.media_strip_version != d.version && now - rs.media_strip_built >= kStripMs)) {
    rs.media_strip_key = key;
    rs.media_strip_duration = a.duration;
    rs.media_strip_version = d.version;
    rs.media_strip_built = now;
    rs.media_strip = xanatoo::reading_media_fractions(d.trail, a.duration);
  }
  if (rs.media_strip.empty()) return;
  SDL_BlendMode old = SDL_BLENDMODE_NONE;
  SDL_GetRenderDrawBlendMode(app.sdl, &old);
  SDL_SetRenderDrawBlendMode(app.sdl, SDL_BLENDMODE_BLEND);
  const xanatoo::theme::Rgb c = xanatoo::theme::palette().scroll_read;
  // Along the bottom of the bar, inside its bevel; a bucket is
  // kReadingBucket seconds, the last one shorter.
  const int y = bar.y + bar.h - 4;
  for (size_t b = 0; b < rs.media_strip.size(); ++b) {
    const float f = rs.media_strip[b];
    if (f <= 0.f) continue;
    const double t0 = static_cast<double>(b) * xanatoo::kReadingBucket;
    const double t1 = std::min(a.duration, t0 + xanatoo::kReadingBucket);
    const int x0 = bar.x + 1 + static_cast<int>((bar.w - 2) * t0 / a.duration);
    const int x1 = bar.x + 1 + static_cast<int>((bar.w - 2) * t1 / a.duration);
    const int alpha = 80 + static_cast<int>(170.f * std::min(f, 1.f));
    SDL_SetRenderDrawColor(app.sdl, c.r, c.g, c.b, static_cast<Uint8>(alpha));
    SDL_Rect r{x0, y, std::max(1, x1 - x0), 3};
    xanatoo::sdl::fill_rect(app.sdl, &r);
  }
  SDL_SetRenderDrawBlendMode(app.sdl, old);
}

}  // namespace xanatoo::app
