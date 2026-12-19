// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

// Android pause (app switch, notification shade) unbinds the EGL context and
// often resizes the window surface. GLES render-target textures keep their
// names, but their contents become undefined. The pane raster is one of
// those textures: the page turns into noise until a scroll redraws it.
// Chrome is painted every frame, so it stays intact.
//
// SDL does not queue the enter-background / enter-foreground events. It only
// calls event watchers, and it does that on the SDL thread around the
// context unbind and restore. A poll loop never sees them.

#include <SDL3/SDL_events.h>

namespace xanatoo {

struct AndroidSurfaceNote {
  bool enter_background = false;
  bool leave_background = false;
  bool drop_rasters = false;
};

inline AndroidSurfaceNote android_surface_note(Uint32 type) {
  AndroidSurfaceNote note;
  switch (type) {
    case SDL_EVENT_DID_ENTER_BACKGROUND:
      note.enter_background = true;
      break;
    case SDL_EVENT_DID_ENTER_FOREGROUND:
      // Context is current again. The cached page is not.
      note.leave_background = true;
      note.drop_rasters = true;
      break;
    case SDL_EVENT_WINDOW_RESIZED:
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
    case SDL_EVENT_RENDER_TARGETS_RESET:
    case SDL_EVENT_RENDER_DEVICE_RESET:
      // A surface resize can discard render targets even when the context
      // survives. Same-size resizes are not delivered.
      note.drop_rasters = true;
      break;
    default:
      break;
  }
  return note;
}

}  // namespace xanatoo
