// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

// Mouse cursors for dragging a link or page address (docs/dev/APP.md "Drag
// and drop"): an arrow carrying a small link card, with a badge that says
// whether the place below takes the drop. Drawn in code (no platform cursor
// theme has these on every system), as plain pixels so tests need no SDL.

#include <cstdint>
#include <vector>

namespace xanatoo {

enum class DragCursor {
  Carry,   // dragging; the place below has not answered yet
  Accept,  // a drop here opens / hands over the link (green plus)
  Refuse,  // nothing here takes it (red no-entry sign)
};

struct CursorImage {
  int size = 0;                 // square, in pixels
  int hot_x = 0, hot_y = 0;     // the arrow's tip
  std::vector<uint32_t> argb;   // size * size, 0xAARRGGBB, not premultiplied
};

// `scale` follows the UI scale (1 = 32 px).
CursorImage drag_cursor_image(DragCursor kind, float scale);

}  // namespace xanatoo
