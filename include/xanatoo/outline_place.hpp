// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

// Where the focused view's scroll sits in the Heading Outline. Each stop is
// one visible outline row and the document y where that heading starts.
// A section runs until the next stop (or `doc_end` for the last) and that
// span maps evenly onto the outline rows between them, so the marker moves
// continuously and a long section crosses its row more slowly than a short
// one.

#include <algorithm>
#include <cstddef>
#include <optional>
#include <span>

namespace xanatoo {

struct OutlineStop {
  int row = 0;    // index in the visible outline
  float y = 0.f;  // document y of that heading
};

// Row units: 0 is the top of outline row 0, 1 the top of row 1. The last
// section ends at `doc_end`, which maps to the bottom of its row. Empty
// stops, or a position above the first heading, sit on that first row.
inline std::optional<float> outline_row_at(std::span<const OutlineStop> stops,
                                           float at, float doc_end) {
  if (stops.empty()) return std::nullopt;
  if (at <= stops.front().y) return static_cast<float>(stops.front().row);
  size_t i = 0;
  for (size_t k = 1; k < stops.size(); ++k) {
    if (stops[k].y <= at) i = k;
    else break;
  }
  const float y0 = stops[i].y;
  const float row0 = static_cast<float>(stops[i].row);
  float y1 = doc_end;
  float row1 = row0 + 1.f;
  if (i + 1 < stops.size()) {
    y1 = stops[i + 1].y;
    row1 = static_cast<float>(stops[i + 1].row);
  }
  if (y1 < y0 + 1.f) return row0;
  const float t = std::clamp((at - y0) / (y1 - y0), 0.f, 1.f);
  return row0 + t * (row1 - row0);
}

}  // namespace xanatoo
