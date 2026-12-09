// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

// Dragging links and page addresses out of the window (docs/dev/APP.md
// "Drag and drop"). SDL only receives drops; leaving the window needs the
// platform's own protocol. X11 (XDND) is implemented; elsewhere a drag still
// reaches xanatoo's own views. Another xanatoo receiving a drag reads the
// application/x-xanatoo-address type it offers (take_address_drops).

#include "xanatoo/drag_payload.hpp"
#include "xanatoo/sdl.hpp"

#include <string>
#include <vector>

namespace xanatoo::dnd {

// Once the window exists: hooks the X11 events on X11, nothing elsewhere.
void init(SDL_Window* window);
// Drags can reach other programs.
bool can_leave_window();

enum class Over { Self, Other, Nowhere };

// Start offering `payload`; the pointer button is held.
void begin(DragPayload payload);
// The pointer moved: tell the window below about the drag.
Over motion();
// The button came up. Other: handed to that program (it fetches the data
// from us later); Self: drop it on our own views; Nowhere: no taker.
Over release();
// Whether the program below (Over::Other) said it takes the drop. Its
// answer comes back a little after each move: Unknown until then.
enum class Accept { Unknown, Yes, No };
Accept target_accepts();
// Escape: the window below hears the drag leave.
void cancel();

// Drops from another xanatoo that carried its address type, in window
// coordinates (like SDL's drop position).
struct AddressDrop {
  std::string address;
  float x = 0.f, y = 0.f;
};
std::vector<AddressDrop> take_address_drops();

}  // namespace xanatoo::dnd
