// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/android_surface.hpp"

#include <cstdio>
#include <initializer_list>

namespace {

#define CHECK(cond)                                              \
  do {                                                           \
    if (cond) {                                                  \
      ++passed;                                                  \
    } else {                                                     \
      ++failed;                                                  \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
    }                                                            \
  } while (0)

}  // namespace

void test_android_surface(int& passed, int& failed) {
  using xanatoo::android_surface_note;

  const auto background = android_surface_note(SDL_EVENT_DID_ENTER_BACKGROUND);
  CHECK(background.enter_background);
  CHECK(!background.leave_background);
  CHECK(!background.drop_rasters);

  const auto foreground = android_surface_note(SDL_EVENT_DID_ENTER_FOREGROUND);
  CHECK(!foreground.enter_background);
  CHECK(foreground.leave_background);
  CHECK(foreground.drop_rasters);

  for (Uint32 type : {SDL_EVENT_WINDOW_RESIZED,
                      SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED,
                      SDL_EVENT_RENDER_TARGETS_RESET,
                      SDL_EVENT_RENDER_DEVICE_RESET}) {
    const auto note = android_surface_note(type);
    CHECK(!note.enter_background);
    CHECK(!note.leave_background);
    CHECK(note.drop_rasters);
  }

  // Focus and expose stay quiet: the shade and an app switch already pause,
  // and expose is not a lost render target.
  for (Uint32 type : {SDL_EVENT_WINDOW_FOCUS_GAINED, SDL_EVENT_WINDOW_FOCUS_LOST,
                      SDL_EVENT_WINDOW_EXPOSED, SDL_EVENT_WINDOW_RESTORED,
                      SDL_EVENT_MOUSE_MOTION}) {
    const auto note = android_surface_note(type);
    CHECK(!note.enter_background);
    CHECK(!note.leave_background);
    CHECK(!note.drop_rasters);
  }
}
