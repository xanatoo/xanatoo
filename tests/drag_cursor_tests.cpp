// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/drag_cursor.hpp"

#include <cstdio>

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

uint32_t at(const xanatoo::CursorImage& img, float ux, float uy) {
  const float k = static_cast<float>(img.size) / 32.f;
  return img.argb[static_cast<size_t>(uy * k) * img.size +
                  static_cast<size_t>(ux * k)];
}
int alpha(uint32_t c) { return static_cast<int>(c >> 24); }
int red(uint32_t c) { return static_cast<int>((c >> 16) & 0xff); }
int green(uint32_t c) { return static_cast<int>((c >> 8) & 0xff); }

}  // namespace

void test_drag_cursor(int& passed, int& failed) {
  using xanatoo::DragCursor;
  const auto carry = xanatoo::drag_cursor_image(DragCursor::Carry, 1.f);
  CHECK(carry.size == 32);
  CHECK(carry.argb.size() == 32u * 32u);
  CHECK(carry.hot_x == 1 && carry.hot_y == 1);
  CHECK(alpha(at(carry, 1.2f, 1.5f)) > 128);    // the arrow's tip
  CHECK(alpha(at(carry, 30.5f, 2.f)) == 0);     // empty corner
  CHECK(alpha(at(carry, 20.f, 25.f)) == 255);   // the card
  // Carry has no badge: the card's corner is not green or red.
  const uint32_t carry_badge = at(carry, 25.5f, 23.f);
  CHECK(red(carry_badge) == green(carry_badge));

  const auto accept = xanatoo::drag_cursor_image(DragCursor::Accept, 1.f);
  const uint32_t a = at(accept, 23.f, 23.f);  // badge, off the plus
  CHECK(green(a) > red(a) + 60);
  const auto refuse = xanatoo::drag_cursor_image(DragCursor::Refuse, 1.f);
  const uint32_t ring = at(refuse, 25.5f, 21.f);  // top of the ring
  CHECK(red(ring) > green(ring) + 60);

  const auto big = xanatoo::drag_cursor_image(DragCursor::Accept, 2.f);
  CHECK(big.size == 64);
  CHECK(big.hot_x == 2 && big.hot_y == 2);
}
