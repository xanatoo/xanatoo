// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

// Which key combinations are the application's wherever the keys go: in a
// page, a panel or a text field. Everything else belongs to what has focus.
#pragma once

#include "xanatoo/sdl.hpp"

namespace xanatoo {

// Keys that only look around: usable in a read-only page.
inline bool navigation_key(SDL_Keycode k, bool ctrl, bool shift) {
  return k == SDLK_ESCAPE || k == SDLK_F1 || k == SDLK_F2 || k == SDLK_F3 ||
         k == SDLK_F5 ||
         k == SDLK_F8 || k == SDLK_F9 || k == SDLK_F11 || k == SDLK_LEFT ||
         k == SDLK_RIGHT || k == SDLK_UP || k == SDLK_DOWN || k == SDLK_PAGEUP ||
         k == SDLK_PAGEDOWN || k == SDLK_HOME || k == SDLK_END ||
         k == SDLK_TAB || k == SDLK_RETURN || k == SDLK_KP_ENTER ||
         k == SDLK_SPACE || k == SDLK_LEFTBRACKET || k == SDLK_RIGHTBRACKET ||
         // Ctrl+C / A / S: copy, select, save an editable Markdown copy.
         // Ctrl+W closes the tab, Ctrl+N opens a new document, Ctrl+R reloads.
         (ctrl && (k == SDLK_q || k == SDLK_o || k == SDLK_f || k == SDLK_g ||
                   k == SDLK_c || k == SDLK_a || k == SDLK_s || k == SDLK_r ||
                   k == SDLK_w || k == SDLK_n ||
                   k == SDLK_BACKSLASH || k == SDLK_l ||
                   k == SDLK_EQUALS || k == SDLK_MINUS || k == SDLK_PLUS ||
                   k == SDLK_KP_PLUS || k == SDLK_KP_MINUS)) ||
         (ctrl && shift &&
          (k == SDLK_o || k == SDLK_l || k == SDLK_d || k == SDLK_f ||
           k == SDLK_LEFTBRACKET || k == SDLK_RIGHTBRACKET));
}

// Shortcuts that work whatever window is active: function keys, and Ctrl /
// Alt combinations that neither edit the page nor move its caret.
// `read_only`: the page is; Alt+Up then goes up instead of moving a block.
inline bool global_shortcut(SDL_Keycode k, bool ctrl, bool alt, bool shift,
                            bool read_only) {
  if (k >= SDLK_F1 && k <= SDLK_F12) return true;
  if (ctrl && alt)  // panel and view toggles; not the section / task edits
    return k == SDLK_b || k == SDLK_f || k == SDLK_i || k == SDLK_o ||
           k == SDLK_m || k == SDLK_p;
  if (alt)
    return k == SDLK_LEFT || k == SDLK_RIGHT || k == SDLK_HOME ||
           k == SDLK_PAGEUP || k == SDLK_PAGEDOWN ||
           (k == SDLK_UP && read_only && !shift);
  if (!ctrl) return false;
  switch (k) {
    case SDLK_LEFT: case SDLK_RIGHT: case SDLK_UP: case SDLK_DOWN:
    case SDLK_HOME: case SDLK_END: case SDLK_RETURN: case SDLK_KP_ENTER:
    case SDLK_SPACE: case SDLK_ESCAPE:
      return false;  // the caret's
    case SDLK_h: case SDLK_p: case SDLK_b:
      return shift;  // History, tab <-> window, bookmark the page
    case SDLK_MINUS: case SDLK_KP_MINUS:
      return !shift;  // Ctrl+Shift+minus inserts a rule
    case SDLK_q: case SDLK_c:
      return !shift;  // with Shift: block quote, citation
    case SDLK_a:
      return false;
    default:
      return navigation_key(k, ctrl, shift);
  }
}

// The same while a text field is active: Ctrl+C is the field's, and so is
// AltGr, which some layouts report as Ctrl+Alt to type a character.
inline bool field_passes_shortcut(SDL_Keycode k, bool ctrl, bool alt,
                                  bool shift, bool altgr, bool read_only) {
  if (altgr || (ctrl && k == SDLK_c)) return false;
  return global_shortcut(k, ctrl, alt, shift, read_only);
}

}  // namespace xanatoo
