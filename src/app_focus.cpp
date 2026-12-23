// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

// Keyboard focus. `App::key_window` names the one window whose title is lit
// and that gets the keys; ImGui's own focus follows it (sync_focus), and an
// ImGui text field that becomes active pulls it along. docs/dev/APP.md.

#include "xanatoo/app.hpp"

namespace xanatoo::app {

FloatWindow* open_panel(App& app, WindowRole role) {
  const auto when = [](bool open, FloatWindow& w) { return open ? &w : nullptr; };
  switch (role) {
    case WindowRole::Outline: return when(app.outline_mode, app.ol);
    case WindowRole::Backlinks: return when(app.backlinks_mode, app.bl);
    case WindowRole::Sitemap: return when(app.sitemap.shown, app.sm);
    case WindowRole::Page: return when(app.page.shown, app.pg);
    case WindowRole::VerticalTabs:
      return when(app.vertical_tabs_open, app.vertical_tabs_win);
    case WindowRole::History:
      return when(app.history_panel_open, app.history_win);
    case WindowRole::Annotations:
      return when(app.annotation_panel_open, app.annotation_win);
    case WindowRole::Revisions:
      return when(app.revision_panel_open, app.revision_win);
    case WindowRole::NostrExplorer:
      return when(app.nostr_explorer_open, app.nostr_explorer_win);
    case WindowRole::LemmyExplorer:
      return when(app.lemmy_explorer_open, app.lemmy_explorer_win);
    case WindowRole::MatrixExplorer:
      return when(app.matrix_explorer_open, app.matrix_explorer_win);
    case WindowRole::Cookies: return when(app.cookies_open, app.cookies_win);
    case WindowRole::Certificates: return when(app.certs.open, app.certs_win);
    case WindowRole::Identities:
      return when(app.identities.open, app.identities_win);
    case WindowRole::RelatedSites:
      return when(app.related.open, app.related_win);
    case WindowRole::Menu: return when(!app.menu_panel.empty(), app.menu_win);
    case WindowRole::Styles: return when(app.styles_panel_open, app.styles_win);
    case WindowRole::StyleManager:
      return when(app.styles_manager_panel_open, app.styles_manager_win);
    case WindowRole::Bookmarks:
      return when(app.bookmarks_panel_open, app.bookmarks_win);
    case WindowRole::Context:
      return when(app.context_panel_open, app.context_win);
    case WindowRole::Subscriptions:
      return when(app.subscriptions_panel_open, app.subscriptions_win);
    case WindowRole::Help: return when(app.help_mode, app.help);
    case WindowRole::HoverHelp:
      return when(app.hover_help.open, app.hover_help_win);
    case WindowRole::Downloads:
      return when(app.downloads_panel_open, app.downloads_win);
    case WindowRole::Media: return when(app.media_panel_open, app.media_win);
    case WindowRole::Speech: return when(app.speech_panel_open, app.speech_win);
    case WindowRole::Reply: return when(app.reply.open, app.reply_win);
    case WindowRole::Document: return nullptr;  // several: App::soft_wins
  }
  return nullptr;
}

bool panel_has_keys(const App& app, WindowRole role) {
  if (app.key_window != role || role == WindowRole::Document) return false;
  const FloatWindow* w = open_panel(const_cast<App&>(app), role);
  return w && !float_shaded(*w) && !dock_hidden(app, w->dock);
}

bool document_has_keys(const App& app) {
  return !panel_has_keys(app, app.key_window);
}

void focus_document(App& app) { app.key_window = WindowRole::Document; }

void focus_panel(App& app, WindowRole role) {
  app.key_window = role;
  if (FloatWindow* w = open_panel(app, role)) raise_float(app, *w);
}

void focus_float(App& app, const FloatWindow& w) {
  if (w.role == WindowRole::Document) {
    focus_document(app);
    if (!float_shaded(w)) focus_view(app, w.view);
    else if (app.focus == w.view) focus_view(app, app.centre_focus);
  } else if (float_shaded(w)) {
    focus_document(app);  // nothing to type into
  } else {
    focus_panel(app, w.role);
  }
}

bool float_active(const App& app, const FloatWindow& w) {
  return w.role == WindowRole::Document
             ? document_has_keys(app) && app.focus == w.view
             : panel_has_keys(app, w.role);
}

KeyOwner key_owner(const App& app) {
  if (app.ui.popup_open()) return KeyOwner::Ui;
  if (prompt_has_keys(app)) return KeyOwner::Prompt;
  if (app.ui.want_capture_keyboard()) return KeyOwner::Ui;
  return document_has_keys(app) ? KeyOwner::Document : KeyOwner::Panel;
}

bool panel_is_imgui(const App& app, WindowRole role) {
  if (role == WindowRole::Context) return !app.context_has_doc;
  return embedded_panel_layer(role) != UiPanelLayer::Chrome;
}

bool focus_at(App& app, int x, int y) {
  const float fx = static_cast<float>(x), fy = static_cast<float>(y);
  if (!app.ui.captures_point(fx, fy, float_layer_at(app, x, y))) {
    // Native frame or page: a text field left active would keep the keys
    // until ImGui's next frame noticed the click.
    app.ui.release_input_capture();
    return false;
  }
  const auto layer = app.ui.panel_at(fx, fy);
  if (!layer) return true;  // menus, toolbars, dialogs
  if (FloatWindow* w = float_at(app, x, y);
      w && float_ui_layer(app, *w) == *layer) {
    focus_float(app, *w);
    if (w->role == WindowRole::Document)
      raise_soft(app, static_cast<size_t>(w - app.soft_wins.data()));
  } else {
    focus_document(app);
  }
  if (*layer == UiPanelLayer::FindBar || *layer == UiPanelLayer::EditBar)
    app.prompt.pending = false;  // ImGui gives the keys to what was hit
  return true;
}

// The window an active text field in `layer` belongs to.
static WindowRole field_window(UiPanelLayer layer) {
  for (int r = 0; r < static_cast<int>(WindowRole::Document); ++r)
    if (const auto role = static_cast<WindowRole>(r);
        layer != UiPanelLayer::Chrome && embedded_panel_layer(role) == layer)
      return role;
  return WindowRole::Document;  // toolbars, dialogs, find and edit bars
}

void sync_focus(App& app) {
  // Forget a closed panel, and one the user left for the address or search
  // field: focusing its ImGui window below would undo that request.
  if (document_has_keys(app) || app.ui.toolbar_field_requested())
    focus_document(app);
  const UiTextField field = app.ui.text_field();
  if (field.id != 0 && field.id != app.key_field) {
    // A click, Tab or a request made it active: its window comes along.
    const WindowRole owner = field_window(field.layer);
    if (owner == WindowRole::Document) focus_document(app);
    else if (app.key_window != owner) focus_panel(app, owner);
  } else if (field.id != 0 && field_window(field.layer) != app.key_window &&
             !app.ui.toolbar_field_requested()) {
    // The focus went elsewhere. A requested toolbar field ends this one
    // itself; releasing here would cancel the request.
    app.ui.release_input_capture();
  }
  app.key_field = app.ui.text_field().id;
  if (app.key_window != WindowRole::Document &&
      panel_is_imgui(app, app.key_window))
    app.ui.focus_panel_window(embedded_panel_layer(app.key_window));
  else
    app.ui.hide_nav_cursor();
}

}  // namespace xanatoo::app
