// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/drag_cursor.hpp"

#include <algorithm>
#include <cmath>

namespace xanatoo {

namespace {

struct Pt {
  float x, y;
};

// The design lives on a 32 x 32 grid; one subsample finds its topmost shape.
constexpr Pt kArrow[] = {{1.f, 1.f},    {1.f, 20.f},    {5.5f, 15.8f},
                         {8.8f, 23.2f}, {11.6f, 22.f},  {8.4f, 14.8f},
                         {14.2f, 14.8f}};

float segment_distance(Pt p, Pt a, Pt b) {
  const float dx = b.x - a.x, dy = b.y - a.y;
  const float len2 = dx * dx + dy * dy;
  float t = len2 > 0.f ? ((p.x - a.x) * dx + (p.y - a.y) * dy) / len2 : 0.f;
  t = std::clamp(t, 0.f, 1.f);
  return std::hypot(p.x - (a.x + t * dx), p.y - (a.y + t * dy));
}

bool in_polygon(Pt p, const Pt* poly, int n) {
  bool inside = false;
  for (int i = 0, j = n - 1; i < n; j = i++) {
    const Pt a = poly[i], b = poly[j];
    if ((a.y > p.y) != (b.y > p.y) &&
        p.x < (b.x - a.x) * (p.y - a.y) / (b.y - a.y) + a.x)
      inside = !inside;
  }
  return inside;
}

float polygon_edge_distance(Pt p, const Pt* poly, int n) {
  float d = 1e9f;
  for (int i = 0, j = n - 1; i < n; j = i++)
    d = std::min(d, segment_distance(p, poly[j], poly[i]));
  return d;
}

// Signed distance to a rounded rectangle (negative inside).
float rounded_rect(Pt p, float x0, float y0, float x1, float y1, float r) {
  const float cx = (x0 + x1) * 0.5f, cy = (y0 + y1) * 0.5f;
  const float hx = (x1 - x0) * 0.5f - r, hy = (y1 - y0) * 0.5f - r;
  const float qx = std::abs(p.x - cx) - hx, qy = std::abs(p.y - cy) - hy;
  const float outside =
      std::hypot(std::max(qx, 0.f), std::max(qy, 0.f));
  return outside + std::min(std::max(qx, qy), 0.f) - r;
}

bool in_box(Pt p, float x0, float y0, float x1, float y1) {
  return p.x >= x0 && p.x <= x1 && p.y >= y0 && p.y <= y1;
}

constexpr uint32_t kNone = 0;
constexpr uint32_t kBlack = 0xff101418, kWhite = 0xffffffff,
                   kCardEdge = 0xff56606c, kLink = 0xff2a63c6,
                   kGreen = 0xff2e9e44, kRed = 0xffd33a2c;

uint32_t sample(DragCursor kind, Pt p) {
  // The arrow, on top: black outline around a white body.
  const int n = static_cast<int>(std::size(kArrow));
  const bool in_arrow = in_polygon(p, kArrow, n);
  const float edge = polygon_edge_distance(p, kArrow, n);
  if (edge <= 0.75f) return kBlack;
  if (in_arrow) return kWhite;
  // The badge, over the card's corner.
  const Pt c{25.5f, 25.5f};
  const float r = std::hypot(p.x - c.x, p.y - c.y);
  if (kind != DragCursor::Carry && r <= 6.5f) {
    if (r > 5.6f) return kWhite;  // a light rim parts it from the card
    const float dx = p.x - c.x, dy = p.y - c.y;
    if (kind == DragCursor::Accept) {
      if ((std::abs(dx) <= 0.95f && std::abs(dy) <= 3.4f) ||
          (std::abs(dy) <= 0.95f && std::abs(dx) <= 3.4f))
        return kWhite;
      return kGreen;
    }
    // Refuse: a red ring with a slash, white inside.
    if (r > 3.9f) return kRed;
    if (segment_distance(p, {c.x - 3.f, c.y - 3.f}, {c.x + 3.f, c.y + 3.f}) <=
        0.95f)
      return kRed;
    return kWhite;
  }
  // The link card: a page with two underlined link lines.
  const float card = rounded_rect(p, 10.f, 12.5f, 29.f, 27.5f, 2.5f);
  if (card <= 0.f) {
    if (card > -1.f) return kCardEdge;
    if (in_box(p, 14.f, 17.f, 26.f, 18.6f)) return kLink;
    if (in_box(p, 14.f, 21.f, 22.5f, 22.6f)) return kLink;
    return kWhite;
  }
  return kNone;
}

}  // namespace

CursorImage drag_cursor_image(DragCursor kind, float scale) {
  scale = std::clamp(scale, 0.5f, 8.f);
  CursorImage img;
  img.size = std::max(8, static_cast<int>(std::lround(32.f * scale)));
  img.hot_x = img.hot_y = static_cast<int>(std::lround(scale));
  img.argb.assign(static_cast<size_t>(img.size) * img.size, 0);
  constexpr int kSub = 4;
  const float unit = 32.f / static_cast<float>(img.size);
  for (int y = 0; y < img.size; ++y)
    for (int x = 0; x < img.size; ++x) {
      int hits = 0;
      uint32_t r = 0, g = 0, b = 0;
      for (int sy = 0; sy < kSub; ++sy)
        for (int sx = 0; sx < kSub; ++sx) {
          const Pt p{(x + (sx + 0.5f) / kSub) * unit,
                     (y + (sy + 0.5f) / kSub) * unit};
          const uint32_t c = sample(kind, p);
          if (!c) continue;
          ++hits;
          r += (c >> 16) & 0xff;
          g += (c >> 8) & 0xff;
          b += c & 0xff;
        }
      if (!hits) continue;
      const uint32_t a = static_cast<uint32_t>(hits * 255 / (kSub * kSub));
      img.argb[static_cast<size_t>(y) * img.size + x] =
          (a << 24) | ((r / hits) << 16) | ((g / hits) << 8) | (b / hits);
    }
  return img;
}

}  // namespace xanatoo
