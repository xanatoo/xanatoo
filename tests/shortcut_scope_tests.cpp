// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/shortcut_scope.hpp"

#include <cstdio>

#define CHECK(cond)                                              \
  do {                                                           \
    if (cond) {                                                  \
      ++passed;                                                  \
    } else {                                                     \
      ++failed;                                                  \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
    }                                                            \
  } while (0)

void test_shortcut_scope(int& passed, int& failed) {
  using xanatoo::field_passes_shortcut;
  using xanatoo::global_shortcut;
  const auto ctrl = [](SDL_Keycode k, bool shift = false) {
    return field_passes_shortcut(k, true, false, shift, false, false);
  };
  // The application's, also while typing in a field.
  for (SDL_Keycode k : {SDLK_w, SDLK_s, SDLK_f, SDLK_n, SDLK_o, SDLK_r, SDLK_q,
                        SDLK_TAB, SDLK_PLUS, SDLK_MINUS, SDLK_PAGEUP})
    CHECK(ctrl(k));
  CHECK(ctrl(SDLK_o, true) && ctrl(SDLK_h, true));
  CHECK(field_passes_shortcut(SDLK_F3, false, false, false, false, false));
  // The field's own editing keys, and plain typing.
  for (SDL_Keycode k : {SDLK_a, SDLK_c, SDLK_v, SDLK_x, SDLK_y, SDLK_z,
                        SDLK_LEFT, SDLK_RIGHT, SDLK_HOME, SDLK_END,
                        SDLK_BACKSPACE, SDLK_DELETE, SDLK_RETURN})
    CHECK(!ctrl(k));
  for (SDL_Keycode k : {SDLK_w, SDLK_SPACE, SDLK_TAB, SDLK_RETURN, SDLK_ESCAPE,
                        SDLK_LEFT, SDLK_PAGEDOWN})
    CHECK(!field_passes_shortcut(k, false, false, false, false, false));
  // AltGr types a character.
  CHECK(field_passes_shortcut(SDLK_m, true, true, false, false, false));
  CHECK(!field_passes_shortcut(SDLK_m, true, true, false, true, false));
  // From a panel nothing edits the page behind it.
  CHECK(!global_shortcut(SDLK_RETURN, false, true, false, false));
  CHECK(!global_shortcut(SDLK_UP, false, true, false, false));
  CHECK(!global_shortcut(SDLK_DOWN, false, true, false, true));
  CHECK(!global_shortcut(SDLK_b, true, false, false, false));
  CHECK(!global_shortcut(SDLK_q, true, false, true, false));
  CHECK(global_shortcut(SDLK_UP, false, true, false, true));  // go up
  CHECK(global_shortcut(SDLK_LEFT, false, true, false, false));
  CHECK(global_shortcut(SDLK_c, true, false, false, false));
}
