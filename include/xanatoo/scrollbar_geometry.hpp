// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

#include <algorithm>

namespace xanatoo {

// Blank space after the last line, in px. `lift` is how far down the view
// that line may sit (0 at the top). 0 keeps the small pad that holds the
// last line off the pane edge. A lift of one third lets the line move
// about two thirds of the way up.
inline float scroll_tail(float view_h, float lift) {
  constexpr float kEdgePad = 40.f;
  if (!(lift > 0.f && lift < 1.f)) return kEdgePad;
  return std::max(kEdgePad, std::max(0.f, view_h) * (1.f - lift));
}

// Which lift a view uses. Each argument is a place down the view, or 0
// when that mode is off. The smaller place asks for more room.
inline float scroll_lift(float overscroll_place, float speech_place) {
  auto place = [](float p) { return p > 0.f && p < 1.f ? p : 0.f; };
  const float over = place(overscroll_place);
  const float speech = place(speech_place);
  if (over == 0.f) return speech;
  if (speech == 0.f) return over;
  return std::min(over, speech);
}

// Geometry shared by scrollbar painting and pointer interaction. The full
// height is the track: there are no arrow-button reservations at either end.
struct ScrollbarGeometry {
  float height = 1.f;
  float thumb_height = 1.f;
  float travel = 0.f;
  float thumb_top = 0.f;

  [[nodiscard]] float scroll_for_thumb(float top, float max_scroll) const {
    if (travel <= 0.f || max_scroll <= 0.f) return 0.f;
    return std::clamp(top / travel, 0.f, 1.f) * max_scroll;
  }

  [[nodiscard]] float scroll_for_click(float y, float max_scroll) const {
    return scroll_for_thumb(y - thumb_height * 0.5f, max_scroll);
  }
};

inline ScrollbarGeometry scrollbar_geometry(float view_height,
                                            float content_height,
                                            float scroll,
                                            float max_scroll) {
  ScrollbarGeometry g;
  g.height = std::max(1.f, view_height);
  g.thumb_height = std::clamp(
      std::max(20.f, g.height * (g.height / std::max(g.height, content_height))),
      1.f, g.height);
  g.travel = std::max(0.f, g.height - g.thumb_height);
  g.thumb_top = g.travel *
      (max_scroll > 0.f ? std::clamp(scroll / max_scroll, 0.f, 1.f) : 0.f);
  return g;
}

// Track row (0 … height-1, kept off the bevelled ends) of a document
// position on a full-height track standing for `content_h`.
inline int scroll_mark_row(float doc_y, float content_h, float height) {
  const int h = std::max(1, static_cast<int>(height));
  if (content_h < 1.f) return std::min(1, h - 1);
  const float frac = std::clamp(doc_y / content_h, 0.f, 1.f);
  const int row = static_cast<int>(frac * std::max(0.f, height - 1.f));
  return std::clamp(row, std::min(1, h - 1), std::max(1, h - 2));
}

// Index of the mark row nearest `y`, at most `reach` away; on a tie the
// later one (drawn on top). -1 when none is in reach.
template <typename Rows>
int nearest_scroll_mark(const Rows& rows, int y, int reach) {
  int best = -1;
  int best_d = reach + 1;
  int i = 0;
  for (int row : rows) {
    const int d = row > y ? row - y : y - row;
    if (d <= best_d) {
      best = i;
      best_d = d;
    }
    ++i;
  }
  return best_d <= reach ? best : -1;
}

}  // namespace xanatoo
