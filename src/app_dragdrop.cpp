// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// Dragging links and the page address: to another view, another xanatoo or
// any other program (drag_drop.hpp does the platform part).

#include "xanatoo/app.hpp"
#include "xanatoo/drag_cursor.hpp"
#include "xanatoo/drag_drop.hpp"
#include "xanatoo/util.hpp"

#include <cmath>
#include <utility>

namespace xanatoo::app {

namespace {

// The text of the link at `hit`: its span and the neighbours with the same
// target (marks split one link into several spans).
std::string link_text(App& app, Pane& p, const xanatoo::LinkHit& hit) {
  xanatoo::Document& doc = doc_of(app, p);
  if (hit.node == xanatoo::INVALID_NODE || hit.node > doc.nodes.size())
    return {};
  const auto& spans = doc.get(hit.node).spans;
  if (hit.span_index >= spans.size()) return {};
  size_t first = hit.span_index, last = hit.span_index;
  while (first > 0 && spans[first - 1].href == hit.href) --first;
  while (last + 1 < spans.size() && spans[last + 1].href == hit.href) ++last;
  std::string text;
  for (size_t i = first; i <= last; ++i) text += spans[i].text;
  std::string_view view = text;
  xanatoo::trim_ascii(view);
  return std::string(view);
}

// What a drag of the link `hit` in view `pi` carries; no address when the
// link goes nowhere.
xanatoo::DragPayload link_payload(App& app, int pi,
                                  const xanatoo::LinkHit& hit) {
  Pane& p = app.panes[pi];
  const LinkTarget t = resolve_link(app, pi, hit.href, hit.rel);
  std::string address, url;
  switch (t.kind) {
    case LinkKind::Anchor: {
      if (hit.href.empty() || hit.href[0] != '#') return {};
      address = page_address(pane_page(app, p));
      if (address.empty()) return {};
      address += hit.href;
      if (std::string web = pane_browser_url(app, p); !web.empty())
        url = web.substr(0, web.find('#')) + hit.href;
      break;
    }
    case LinkKind::Doc:
      address = t.url + t.fragment;
      break;
    case LinkKind::Remote:
    case LinkKind::External:
      address = t.url;
      break;
    default:
      return {};
  }
  return xanatoo::make_drag_payload(std::move(address), link_text(app, p, hit),
                                    std::move(url));
}

void start_drag(App& app) {
  LinkDrag& d = app.link_drag;
  d.phase = LinkDrag::Phase::Dragging;
  d.outside = false;
  app.hover = Hover{};
  xanatoo::dnd::begin(d.payload);
}

}  // namespace

void press_link(App& app, int view, int x, int y, xanatoo::LinkHit hit) {
  LinkDrag& d = app.link_drag;
  d = LinkDrag{};
  d.phase = LinkDrag::Phase::Pressed;
  d.x = x;
  d.y = y;
  d.view = view;
  d.hit = std::move(hit);
}

void begin_page_drag(App& app) {
  if (!view_live(app, app.focus)) return;
  Pane& p = app.panes[app.focus];
  std::string address = pane_address(app, p);
  if (address.empty()) return;
  LinkDrag& d = app.link_drag;
  d = LinkDrag{};
  d.view = app.focus;
  d.page = true;
  d.x = static_cast<int>(app.mouse_x);
  d.y = static_cast<int>(app.mouse_y);
  d.payload = xanatoo::make_drag_payload(std::move(address),
                                         buffer_tab_label(app, p.buf),
                                         pane_browser_url(app, p));
  start_drag(app);
}

bool link_dragging(const App& app) {
  return app.link_drag.phase == LinkDrag::Phase::Dragging;
}

bool drag_motion(App& app, int x, int y) {
  LinkDrag& d = app.link_drag;
  if (d.phase == LinkDrag::Phase::None) return false;
  if (d.phase == LinkDrag::Phase::Pressed) {
    const float slop = 6.f * std::max(1.f, app.ui_scale);
    if (std::hypot(static_cast<float>(x - d.x), static_cast<float>(y - d.y)) <
        slop)
      return true;  // still a click
    if (!view_live(app, d.view)) {
      d = LinkDrag{};
      return false;
    }
    d.payload = link_payload(app, d.view, d.hit);
    if (d.payload.address.empty()) {
      d = LinkDrag{};  // a link to nowhere: neither click nor drag
      return true;
    }
    start_drag(app);
  }
  const xanatoo::dnd::Over over = xanatoo::dnd::motion();
  d.outside = over == xanatoo::dnd::Over::Other;
  // Our own views take it unless it would change nothing (the page dropped
  // back on its own view) or the spot has no view (a utility panel).
  if (over == xanatoo::dnd::Over::Self) {
    const int view = drop_view_at(app, x, y);
    d.takes = view >= 0 && !(d.page && view == d.view);
  } else {
    d.takes = false;  // Other: the program's answer, read in drag_cursor
  }
  return true;
}

SDL_Cursor* drag_cursor(App& app) {
  const LinkDrag& d = app.link_drag;
  xanatoo::DragCursor kind = d.takes ? xanatoo::DragCursor::Accept
                                     : xanatoo::DragCursor::Refuse;
  if (d.outside) {
    switch (xanatoo::dnd::target_accepts()) {
      case xanatoo::dnd::Accept::Yes: kind = xanatoo::DragCursor::Accept; break;
      case xanatoo::dnd::Accept::No: kind = xanatoo::DragCursor::Refuse; break;
      case xanatoo::dnd::Accept::Unknown:
        kind = xanatoo::DragCursor::Carry;
        break;
    }
  }
  const float scale = std::max(1.f, app.ui_scale);
  if (scale != app.cursor_drag_scale) {
    destroy_drag_cursors(app);
    app.cursor_drag_scale = scale;
  }
  SDL_Cursor*& slot = app.cursor_drag[static_cast<int>(kind)];
  if (!slot) {
    const xanatoo::CursorImage img = xanatoo::drag_cursor_image(kind, scale);
    slot = xanatoo::sdl::create_color_cursor(img.argb.data(), img.size,
                                             img.size, img.hot_x, img.hot_y);
  }
  return slot ? slot : app.cursor_hand;
}

void destroy_drag_cursors(App& app) {
  for (SDL_Cursor*& c : app.cursor_drag) {
    if (c) xanatoo::sdl::destroy_cursor(c);
    c = nullptr;
  }
  app.cursor_drag_scale = 0.f;
}

void finish_drag(App& app, int x, int y) {
  LinkDrag d = std::exchange(app.link_drag, LinkDrag{});
  if (d.phase != LinkDrag::Phase::Dragging) return;
  switch (xanatoo::dnd::release()) {
    case xanatoo::dnd::Over::Other:
      flash_status(app, "Dropped " + d.payload.url);
      break;
    case xanatoo::dnd::Over::Self: {
      // The page dropped on its own view: nothing to do.
      if (d.page && drop_view_at(app, x, y) == d.view) break;
      open_dropped_at(app, x, y, d.payload.address);
      break;
    }
    case xanatoo::dnd::Over::Nowhere:
      break;
  }
}

void cancel_drag(App& app) {
  if (link_dragging(app)) xanatoo::dnd::cancel();
  app.link_drag = LinkDrag{};
}

void poll_address_drops(App& app) {
  for (const auto& drop : xanatoo::dnd::take_address_drops())
    open_dropped_at(app, static_cast<int>(drop.x), static_cast<int>(drop.y),
                    drop.address);
}

int drop_view_at(App& app, int mx, int my) {
  if (mx < 0 || my < 0 || mx >= app.win_w || my >= app.win_h) return -1;
  // Never navigate a hidden page through a utility panel. Document windows
  // accept drops anywhere within their frame, including the title bar.
  if (const FloatWindow* w = float_at(app, mx, my))
    return w->role == WindowRole::Document ? w->view : -1;
  // Within the document area, choose the tile under the drop, not the
  // previously focused tile and not the right-hand Trail destination.
  if (static_cast<float>(my) >= app.ui_top && my < app.win_h - status_bar_h)
    return pane_at(app, static_cast<float>(mx), static_cast<float>(my));
  // Drops on a toolbar/tab strip go to the currently focused view.
  return view_live(app, app.focus) ? app.focus : app.centre_focus;
}

void open_dropped_at(App& app, int x, int y, const std::string& target) {
  const int pane = drop_view_at(app, x, y);
  if (pane < 0) return;
  focus_view(app, pane);
  // Unlike clicking a hyperlink in Trail mode, a drop explicitly names its
  // destination view. Use pane-local navigation without trail redirection.
  if (!navigate_pane(app, pane, target, /*record_history=*/true))
    flash_status(app, "Could not open dropped URL: " + target);
}

}  // namespace xanatoo::app
