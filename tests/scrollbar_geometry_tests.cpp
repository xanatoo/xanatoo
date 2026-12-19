// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#include "xanatoo/scrollbar_geometry.hpp"

#include <cassert>
#include <cmath>
#include <vector>

int main() {
  using xanatoo::scrollbar_geometry;
  auto close = [](float a, float b) { return std::fabs(a - b) < 0.001f; };

  // The thumb covers the entire track at zero scroll range; no arrow gaps.
  const auto idle = scrollbar_geometry(200.f, 180.f, 0.f, 0.f);
  assert(close(idle.thumb_height, 200.f));
  assert(close(idle.thumb_top, 0.f));
  assert(close(idle.travel, 0.f));

  const auto top = scrollbar_geometry(200.f, 1000.f, 0.f, 800.f);
  const auto mid = scrollbar_geometry(200.f, 1000.f, 400.f, 800.f);
  const auto bottom = scrollbar_geometry(200.f, 1000.f, 800.f, 800.f);
  assert(close(top.thumb_height, 40.f));
  assert(close(top.thumb_top, 0.f));
  assert(close(mid.thumb_top, 80.f));
  assert(close(bottom.thumb_top + bottom.thumb_height, 200.f));
  assert(close(top.scroll_for_thumb(80.f, 800.f), 400.f));
  assert(close(top.scroll_for_click(20.f, 800.f), 0.f));
  assert(close(top.scroll_for_click(180.f, 800.f), 800.f));
  assert(close(top.scroll_for_thumb(999.f, 800.f), 800.f));

  // An otherwise fitting document can still scroll into the 40px reading
  // pad. That range must leave space for a draggable thumb.
  const auto padded = scrollbar_geometry(200.f, 240.f, 0.f, 40.f);
  assert(padded.thumb_height < padded.height);
  assert(close(padded.scroll_for_thumb(padded.travel, 40.f), 40.f));

  // Extremely short tracks remain well-defined and draggable without
  // overlapping up/down button hit regions.
  const auto tiny = scrollbar_geometry(8.f, 10000.f, 100.f, 9992.f);
  assert(close(tiny.thumb_height, 8.f));
  assert(close(tiny.scroll_for_thumb(5.f, 9992.f), 0.f));

  // Marker rows: proportional, kept off the bevelled track ends.
  using xanatoo::scroll_mark_row;
  assert(scroll_mark_row(0.f, 1000.f, 201.f) == 1);
  assert(scroll_mark_row(500.f, 1000.f, 201.f) == 100);
  assert(scroll_mark_row(5000.f, 1000.f, 201.f) == 199);
  assert(scroll_mark_row(10.f, 0.f, 201.f) == 1);
  assert(scroll_mark_row(10.f, 100.f, 1.f) == 0);

  // Nearest marker within reach; the later one wins a tie.
  using xanatoo::nearest_scroll_mark;
  const std::vector<int> rows{10, 20, 20, 40};
  assert(nearest_scroll_mark(rows, 12, 5) == 0);
  assert(nearest_scroll_mark(rows, 19, 5) == 2);
  assert(nearest_scroll_mark(rows, 30, 5) == -1);
  assert(nearest_scroll_mark(rows, 37, 5) == 3);
  assert(nearest_scroll_mark(std::vector<int>{}, 0, 5) == -1);

  // Overscroll lifts the last line by two thirds of the view (place 1/3).
  // The small pad stays when nothing asks for more room.
  using xanatoo::scroll_lift;
  using xanatoo::scroll_tail;
  assert(close(scroll_tail(900.f, 0.f), 40.f));
  assert(close(scroll_tail(900.f, 1.f), 40.f));
  assert(close(scroll_tail(900.f, 1.f / 3.f), 600.f));
  assert(close(scroll_tail(30.f, 1.f / 3.f), 40.f));
  assert(close(scroll_tail(-5.f, 0.5f), 40.f));
  assert(close(scroll_lift(0.f, 0.f), 0.f));
  assert(close(scroll_lift(1.f / 3.f, 0.f), 1.f / 3.f));
  assert(close(scroll_lift(0.f, 0.25f), 0.25f));
  assert(close(scroll_lift(0.5f, 0.2f), 0.2f));
  assert(close(scroll_lift(1.f, 0.4f), 0.4f));
}
