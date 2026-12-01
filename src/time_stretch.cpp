// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/time_stretch.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace xanatoo {

namespace {
// Window length and search radius in seconds.
constexpr double kWindow = 0.030;
constexpr double kSearch = 0.010;
// The coarse search looks at every kCoarse-th offset and sample, then the
// best one is refined at full resolution.
constexpr int kCoarse = 3;
constexpr double kPi = 3.14159265358979323846;
}  // namespace

void TimeStretch::setup(int rate, int channels) {
  rate_ = std::max(1, rate);
  channels_ = std::max(1, channels);
  hop_ = std::max(16, static_cast<int>(std::lround(rate_ * kWindow / 2)));
  win_ = 2 * hop_;
  search_ = std::max(8, static_cast<int>(std::lround(rate_ * kSearch)));
  // Periodic Hann: two halves a hop apart add up to 1.
  hann_.resize(size_t(win_));
  for (int i = 0; i < win_; ++i)
    hann_[size_t(i)] = static_cast<float>(0.5 - 0.5 * std::cos(2 * kPi * i / win_));
  reset();
}

void TimeStretch::reset() {
  in_.clear();
  in_base_ = 0;
  active_ = false;
  nominal_ = 0;
  prev_ = 0;
  tail_.clear();
  ready_.clear();
  ready_at_ = 0;
  ready_tempo_ = 1.0;
  advance_ = 0;
}

void TimeStretch::set_tempo(double tempo) {
  if (!(tempo > 0)) tempo = 1.0;
  tempo_ = std::clamp(tempo, 0.25, 4.0);
}

size_t TimeStretch::take_ready(float* out, size_t frames) {
  const size_t ch = size_t(std::max(1, channels_));
  const size_t have = ready_.size() / ch - ready_at_;
  const size_t n = std::min(frames, have);
  if (n == 0) return 0;
  std::copy_n(ready_.data() + ready_at_ * ch, n * ch, out);
  ready_at_ += n;
  advance_ += double(n) * ready_tempo_;
  if (ready_at_ * ch >= ready_.size()) {
    ready_.clear();
    ready_at_ = 0;
  }
  return n;
}

void TimeStretch::drop_before(int64_t frame) {
  frame = std::min(frame, in_end());
  if (frame <= in_base_) return;
  in_.erase(in_.begin(), in_.begin() + std::ptrdiff_t(size_t(frame - in_base_) * size_t(channels_)));
  in_base_ = frame;
}

int64_t TimeStretch::needed() const {
  if (!active_) return tempo_ == 1.0 ? in_end() : in_base_ + hop_;
  if (tempo_ == 1.0) return in_end();
  const int64_t n = int64_t(std::llround(nominal_));
  // The candidates' windows, and the natural continuation of the previous
  // window (its second half).
  return std::max(n + search_ + win_, prev_ + win_);
}

// The window start in [lo, hi] whose first half is most like the natural
// continuation at `natural` (normalised cross-correlation over a mono mix).
int64_t TimeStretch::best_offset(int64_t lo, int64_t hi, int64_t natural) {
  if (hi <= lo) return lo;
  const size_t ch = size_t(channels_);
  const size_t span = size_t(hi - lo) + size_t(hop_);
  mono_a_.resize(span);
  for (size_t i = 0; i < span; ++i) {
    const float* f = at(lo + int64_t(i));
    float v = 0;
    for (size_t c = 0; c < ch; ++c) v += f[c];
    mono_a_[i] = v;
  }
  mono_b_.resize(size_t(hop_));
  for (size_t i = 0; i < size_t(hop_); ++i) {
    const float* f = at(natural + int64_t(i));
    float v = 0;
    for (size_t c = 0; c < ch; ++c) v += f[c];
    mono_b_[i] = v;
  }
  auto score = [&](size_t off, size_t stride) {
    double c = 0, e = 0;
    for (size_t i = 0; i < size_t(hop_); i += stride) {
      const double x = mono_a_[off + i];
      c += x * mono_b_[i];
      e += x * x;
    }
    return e > 1e-12 ? c / std::sqrt(e) : 0.0;
  };
  // The tempo's own place first: it wins ties (silence, noise).
  const int64_t nominal = std::clamp<int64_t>(std::llround(nominal_), lo, hi);
  size_t best = size_t(nominal - lo);
  double best_score = score(best, kCoarse);
  for (size_t off = 0; off <= size_t(hi - lo); off += kCoarse) {
    const double s = score(off, kCoarse);
    if (s > best_score) {
      best_score = s;
      best = off;
    }
  }
  const size_t from = best >= size_t(kCoarse) ? best - size_t(kCoarse) + 1 : 0;
  const size_t to = std::min(size_t(hi - lo), best + size_t(kCoarse) - 1);
  double fine_score = -std::numeric_limits<double>::infinity();
  size_t fine = best;
  for (size_t off = from; off <= to; ++off) {
    const double s = score(off, 1);
    if (s > fine_score) {
      fine_score = s;
      fine = off;
    }
  }
  return lo + int64_t(fine);
}

void TimeStretch::step() {
  const size_t ch = size_t(channels_);
  const size_t hop = size_t(hop_);
  if (!active_) {
    if (tempo_ == 1.0) {
      // Input held from stretching passes on as it is.
      ready_.assign(in_.begin(), in_.end());
      ready_at_ = 0;
      ready_tempo_ = 1.0;
      in_base_ = in_end();
      in_.clear();
      return;
    }
    // Start as if a window had ended here at its natural place: the first
    // output is the source unchanged.
    tail_.resize(hop * ch);
    for (size_t i = 0; i < hop; ++i)
      for (size_t c = 0; c < ch; ++c)
        tail_[i * ch + c] = at(in_base_ + int64_t(i))[c] * hann_[hop + i];
    prev_ = in_base_ - hop_;
    nominal_ = double(in_base_);
    active_ = true;
    return;
  }
  const int64_t natural = prev_ + hop_;
  if (tempo_ == 1.0) {
    // The held half window plus the next one at its natural place is the
    // source itself: go on with the source from there.
    drop_before(natural);
    active_ = false;
    tail_.clear();
    return;
  }
  const int64_t n = int64_t(std::llround(nominal_));
  const int64_t lo = std::max(in_base_, n - search_);
  const int64_t hi = std::max(lo, n + search_);
  const int64_t s = best_offset(lo, hi, natural);
  ready_.resize(hop * ch);
  for (size_t i = 0; i < hop; ++i) {
    const float* a = at(s + int64_t(i));
    const float* b = at(s + int64_t(hop + i));
    for (size_t c = 0; c < ch; ++c) {
      ready_[i * ch + c] = tail_[i * ch + c] + a[c] * hann_[i];
      tail_[i * ch + c] = b[c] * hann_[hop + i];
    }
  }
  ready_at_ = 0;
  ready_tempo_ = tempo_;
  prev_ = s;
  nominal_ += double(hop_) * tempo_;
  drop_before(std::min<int64_t>(std::llround(nominal_) - search_, prev_ + hop_));
}

}  // namespace xanatoo
