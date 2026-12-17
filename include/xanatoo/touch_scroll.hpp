// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

// Touch pan / fling. The speed estimate reads the touch event's own
// timestamp: a relayout handles several queued motions in one burst, and
// the gaps between handling them are not the gaps between the samples.
// A relayout while the finger or the fling still owns the scroll adds only
// the anchored caret's document shift, and keeps the gesture's own delta.

#include <algorithm>

namespace xanatoo {

// Samples closer than this share one speed estimate. Short enough that a
// steady 120 Hz stream (8 ms) still updates every sample, long enough that
// a same-timestamp burst cannot divide by the 1 ms floor.
constexpr int kFlingMinSampleMs = 4;

// Fold finger `dy` (px, positive down) into `velocity` (px/s, positive
// increases scroll_y: the finger moved up). `window_ms` is how long the
// pending motion has been accumulating, measured on the event clock from
// the previous committed sample. A shorter window stays in `pending_dy`
// and leaves `velocity` alone. Returns true when `velocity` was updated;
// `pending_dy` is then 0 and the caller advances its commit time.
inline bool fling_fold_sample(float& velocity, float& pending_dy, float dy,
                              int window_ms) {
  pending_dy += dy;
  if (window_ms < kFlingMinSampleMs) return false;
  const float dt = static_cast<float>(window_ms) / 1000.f;
  velocity = 0.8f * (-pending_dy / dt) + 0.2f * velocity;
  pending_dy = 0.f;
  return true;
}

// The finger has lifted. Commit whatever is still pending. The window is
// only the span of those samples, not the rest before the lift; a short
// rest must not be scored as zero speed. A span under `kFlingMinSampleMs`
// is divided by that minimum so the tail cannot explode.
inline void fling_commit_pending(float& velocity, float& pending_dy,
                                 int window_ms) {
  if (pending_dy == 0.f) return;
  const int dt_ms = std::max(window_ms, kFlingMinSampleMs);
  const float dt = static_cast<float>(dt_ms) / 1000.f;
  velocity = 0.8f * (-pending_dy / dt) + 0.2f * velocity;
  pending_dy = 0.f;
}

// Scroll after a relayout that moved the anchored caret from `doc_y` to
// `new_doc_y`. `view_y` is the caret's screen offset when the anchor was
// taken (document y − scroll). A gesture keeps the scroll applied since
// then and adds only the caret's shift. Otherwise the caret goes back to
// that screen offset.
inline float scroll_with_anchor(float scroll_y, float new_doc_y, float doc_y,
                                float view_y, bool gesture, float max_scroll) {
  const float next = gesture ? scroll_y + (new_doc_y - doc_y)
                             : new_doc_y - view_y;
  return std::clamp(next, 0.f, std::max(0.f, max_scroll));
}

}  // namespace xanatoo
