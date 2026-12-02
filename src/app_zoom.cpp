// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

// Text zoom (docs/ZOOM.md): every view and document panel is laid out at
// the shared base size plus its own steps. The steps of a page come from
// ViewSettings::zoom_scope — none (the base moves), its site (zoom.conf)
// or its tab; the Context and Help panels keep theirs in view.conf.

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>

#include "xanatoo/app.hpp"
#include "xanatoo/paths.hpp"
#include "xanatoo/style.hpp"
#include "xanatoo/util.hpp"

namespace xanatoo::app {

namespace {

xanatoo::ZoomSizes base_sizes(const App& app) {
  return {app.body_px, app.heading_px};
}

// Body / heading px handed to the faces: the zoomed size through the
// style sheet's scales (as apply_font_sizes does for the base).
std::pair<int, int> styled_sizes(const App& app, xanatoo::ZoomSizes s) {
  const int body = std::max(
      8, static_cast<int>(std::lround(s.body * app.style.body_scale)));
  const int heading =
      app.style.heading_scale > 0.f
          ? static_cast<int>(std::lround(body * app.style.heading_scale))
          : static_cast<int>(std::lround(s.heading * app.style.body_scale));
  return {body, heading};
}

std::string zoom_conf_path() {
  const std::string dir = xanatoo::config_dir();
  if (dir.empty()) return {};
  return (std::filesystem::path(dir) / "zoom.conf").string();
}

void save_site_zooms(const App& app) {
  if (xanatoo::no_save()) return;
  const std::string path = zoom_conf_path();
  if (path.empty() || !xanatoo::ensure_dir(xanatoo::config_dir())) return;
  if (!xanatoo::write_file_atomic(path,
                                  xanatoo::format_site_zooms(app.site_zooms)))
    std::cerr << "Could not write " << path << "\n";
}

ZoomScope scope_of(const App& app) {
  return xanatoo::zoom_scope_from(app.view_settings.zoom_scope);
}

int body_of(App& app, int steps) {
  return xanatoo::zoom_sizes(base_sizes(app), steps).body;
}

// Body px of every live view, to see which ones a change touched.
std::vector<std::pair<int, int>> view_bodies(App& app) {
  std::vector<std::pair<int, int>> out;
  for (int pi : live_views(app))
    out.emplace_back(pi, body_of(app, view_zoom(app, app.panes[pi])));
  return out;
}

// Relayout the views whose size changed, holding their reading position;
// scaled height hints stand in until the blocks are measured again.
void relayout_changed(App& app, const std::vector<std::pair<int, int>>& before) {
  for (const auto& [pi, old_body] : before) {
    Pane& p = app.panes[pi];
    const int body = body_of(app, view_zoom(app, p));
    if (body == old_body) continue;
    keep_view(app, p);
    const float scale = static_cast<float>(body) / static_cast<float>(old_body);
    for (auto& [node, h] : p.height_cache) h *= scale;
    app.needs_layout = true;
  }
}

int& panel_steps(App& app, ZoomTarget t) {
  return t == ZoomTarget::Context ? app.view_settings.context_zoom
                                  : app.view_settings.help_zoom;
}

void show_zoom(App& app, ZoomTarget t, int pi) {
  flash_status(app, "Zoom " + std::to_string(zoom_percent_of(app, t, pi)) +
                        " % \xC2\xB7 " + zoom_owner_label(app, t, pi));
}

int target_view(const App& app, int pi) {
  return pi >= 0 && pi < kMaxViews ? pi : app.focus;
}

}  // namespace

std::string zoom_site_key(App& app, Pane& p) {
  if (!find_buf(app, p.buf)) return "local";
  const auto keys = xanatoo::style_pin_keys(path_of(app, p));
  return keys.empty() ? std::string("local") : keys.front();
}

int view_zoom(App& app, Pane& p) {
  switch (scope_of(app)) {
    case ZoomScope::Site: {
      const auto it = app.site_zooms.find(zoom_site_key(app, p));
      return it == app.site_zooms.end() ? 0 : it->second;
    }
    case ZoomScope::Tab:
      if (const DocBuffer* b = find_buf(app, p.buf)) return b->zoom;
      return 0;
    case ZoomScope::Shared:
      break;
  }
  return 0;
}

int panel_zoom(const App& app, ZoomTarget t) {
  switch (t) {
    case ZoomTarget::Context: return app.view_settings.context_zoom;
    case ZoomTarget::Help: return app.view_settings.help_zoom;
    case ZoomTarget::View: break;
  }
  return 0;
}

int target_zoom(App& app, ZoomTarget t, int pi) {
  if (t != ZoomTarget::View) return panel_zoom(app, t);
  return view_zoom(app, app.panes[target_view(app, pi)]);
}

xanatoo::FontSet& zoom_fonts(App& app, int steps) {
  const xanatoo::ZoomSizes base = base_sizes(app);
  const xanatoo::ZoomSizes sizes = xanatoo::zoom_sizes(base, steps);
  if (sizes == base) return app.fonts;
  if (auto it = app.zoom_font_pool.find(sizes); it != app.zoom_font_pool.end())
    return *it->second;
  auto fonts = std::make_unique<xanatoo::FontSet>();
  if (!fonts->load(app.sdl, body_font_path(app), sizes.body, sizes.heading,
                   app.style.fonts))
    return app.fonts;
  const auto [body, heading] = styled_sizes(app, sizes);
  fonts->set_sizes(body, heading);
  return *app.zoom_font_pool.emplace(sizes, std::move(fonts)).first->second;
}

xanatoo::FontSet& view_fonts(App& app, Pane& p) {
  return zoom_fonts(app, view_zoom(app, p));
}

xanatoo::FontSet& panel_fonts(App& app, ZoomTarget t) {
  return zoom_fonts(app, panel_zoom(app, t));
}

ZoomTarget zoom_key_target(const App& app) {
  if (panel_has_keys(app, KeyFocus::Context)) return ZoomTarget::Context;
  if (app.key_focus == KeyFocus::Panel &&
      ((app.help_mode && app.panel_focus == WindowRole::Help) ||
       (app.hover_help.open && app.panel_focus == WindowRole::HoverHelp)))
    return ZoomTarget::Help;
  return ZoomTarget::View;
}

void zoom_in_target(App& app, ZoomTarget t, int pi, int steps) {
  if (steps == 0) return;
  if (t != ZoomTarget::View) {
    int& s = panel_steps(app, t);
    const int next = xanatoo::clamp_zoom_steps(app.body_px, s + steps);
    if (next == s) return;
    s = next;
    invalidate_side_layouts(app);
    xanatoo::save_view_settings(app.view_settings);
    show_zoom(app, t, pi);
    return;
  }
  pi = target_view(app, pi);
  Pane& p = app.panes[pi];
  switch (scope_of(app)) {
    case ZoomScope::Shared:
      zoom_by(app, steps);
      break;
    case ZoomScope::Site: {
      const auto before = view_bodies(app);
      const std::string key = zoom_site_key(app, p);
      const int cur = view_zoom(app, p);
      const int next = xanatoo::clamp_zoom_steps(app.body_px, cur + steps);
      if (next == cur) return;
      if (next == 0)
        app.site_zooms.erase(key);
      else
        app.site_zooms[key] = next;
      save_site_zooms(app);
      relayout_changed(app, before);
      break;
    }
    case ZoomScope::Tab: {
      DocBuffer* b = find_buf(app, p.buf);
      if (!b) return;
      const auto before = view_bodies(app);
      const int next = xanatoo::clamp_zoom_steps(app.body_px, b->zoom + steps);
      if (next == b->zoom) return;
      b->zoom = next;
      relayout_changed(app, before);
      break;
    }
  }
  show_zoom(app, t, pi);
}

void reset_zoom(App& app, ZoomTarget t, int pi) {
  if (t != ZoomTarget::View) {
    zoom_in_target(app, t, pi, -panel_zoom(app, t));
    show_zoom(app, t, pi);
    return;
  }
  pi = target_view(app, pi);
  // The page's own steps first; at 0 the shared base size.
  if (scope_of(app) == ZoomScope::Shared ||
      view_zoom(app, app.panes[pi]) == 0) {
    zoom_by(app, app.default_body_px - app.body_px);
  } else {
    zoom_in_target(app, t, pi, -view_zoom(app, app.panes[pi]));
  }
  show_zoom(app, t, pi);
}

void set_zoom_scope(App& app, xanatoo::ZoomScope scope) {
  if (scope_of(app) == scope) return;
  const auto before = view_bodies(app);
  app.view_settings.zoom_scope = xanatoo::zoom_scope_name(scope);
  xanatoo::save_view_settings(app.view_settings);
  relayout_changed(app, before);
  show_zoom(app, ZoomTarget::View, -1);
}

int zoom_percent_of(App& app, ZoomTarget t, int pi) {
  return xanatoo::zoom_percent(body_of(app, target_zoom(app, t, pi)),
                               app.default_body_px);
}

std::string zoom_owner_label(App& app, ZoomTarget t, int pi) {
  switch (t) {
    case ZoomTarget::Context: return "Context panel";
    case ZoomTarget::Help: return "Help";
    case ZoomTarget::View: break;
  }
  switch (scope_of(app)) {
    case ZoomScope::Site:
      return xanatoo::zoom_key_label(
          zoom_site_key(app, app.panes[target_view(app, pi)]));
    case ZoomScope::Tab: return "this tab";
    case ZoomScope::Shared: break;
  }
  return "all pages";
}

void refresh_zoom_fonts(App& app, bool reload) {
  for (auto& [sizes, fonts] : app.zoom_font_pool) {
    if (reload &&
        !fonts->load(app.sdl, body_font_path(app), sizes.body, sizes.heading,
                     app.style.fonts))
      fonts->load(app.sdl, body_font_path(app), sizes.body, sizes.heading);
    const auto [body, heading] = styled_sizes(app, sizes);
    fonts->set_sizes(body, heading);
  }
}

void load_site_zooms(App& app) {
  app.site_zooms.clear();
  const std::string path = zoom_conf_path();
  if (path.empty()) return;
  std::ifstream in(path, std::ios::binary);
  if (!in) return;
  const std::string text((std::istreambuf_iterator<char>(in)),
                         std::istreambuf_iterator<char>());
  app.site_zooms = xanatoo::parse_site_zooms(text);
}

FontScope::FontScope(App& a, xanatoo::FontSet& fonts) : app(a) {
  app.layout_engine.set_fonts(fonts);
}

FontScope::~FontScope() { app.layout_engine.set_fonts(app.fonts); }

}  // namespace xanatoo::app
