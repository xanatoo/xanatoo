// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// Offline tests for time_stretch.hpp: pass-through at tempo 1, length,
// pitch, level and smoothness of a stretched sine, tempo changes while
// playing, and a source that gives out for a while. Part of xanatoo_tests.

#include "xanatoo/time_stretch.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <vector>

namespace {
int g_passed = 0;
int g_failed = 0;
void expect(bool cond, const char* expr, const char* file, int line) {
  if (cond) {
    ++g_passed;
    return;
  }
  ++g_failed;
  std::fprintf(stderr, "FAIL %s:%d: %s\n", file, line, expr);
}
#define EXPECT(c) expect(!!(c), #c, __FILE__, __LINE__)
#define EXPECT_EQ(a, b) expect((a) == (b), #a " == " #b, __FILE__, __LINE__)
#define EXPECT_NEAR(a, b, e) expect(std::fabs((a) - (b)) <= (e), #a " ~ " #b, __FILE__, __LINE__)

constexpr int kRate = 44100;
constexpr double kPi = 3.14159265358979323846;

// Stereo sine, `seconds` long: left at `hz`, right the same at half level.
std::vector<float> sine(double hz, double seconds) {
  const size_t n = size_t(seconds * kRate);
  std::vector<float> v(n * 2);
  for (size_t i = 0; i < n; ++i) {
    const float x = 0.5f * float(std::sin(2 * kPi * hz * double(i) / kRate));
    v[2 * i] = x;
    v[2 * i + 1] = 0.5f * x;
  }
  return v;
}

// A source over `src` (stereo); `limit` caps how far it gives for now.
struct Source {
  const std::vector<float>& src;
  size_t at = 0;
  size_t limit = SIZE_MAX;
  size_t operator()(float* out, size_t frames) {
    const size_t end = std::min(src.size() / 2, limit);
    const size_t n = std::min(frames, end > at ? end - at : 0);
    std::copy_n(src.data() + at * 2, n * 2, out);
    at += n;
    return n;
  }
};

// Everything out, in blocks as a sound device asks; tempo changes at the
// given output frames.
std::vector<float> run(xanatoo::TimeStretch& ts, Source& src,
                       std::vector<std::pair<size_t, double>> changes = {}) {
  std::vector<float> out;
  std::vector<float> block(512 * 2);
  for (;;) {
    for (const auto& [at, tempo] : changes)
      if (out.size() / 2 >= at && ts.tempo() != tempo && out.size() / 2 < at + 512)
        ts.set_tempo(tempo);
    const size_t n = ts.process(block.data(), 512, src);
    out.insert(out.end(), block.begin(), block.begin() + std::ptrdiff_t(n * 2));
    if (n < 512) break;
  }
  return out;
}

// Rising zero crossings of the left channel per second, over [from, to).
double crossings_per_s(const std::vector<float>& v, size_t from, size_t to) {
  int count = 0;
  for (size_t i = from + 1; i < to; ++i)
    if (v[2 * (i - 1)] < 0 && v[2 * i] >= 0) ++count;
  return count * double(kRate) / double(to - from);
}

double rms_left(const std::vector<float>& v, size_t from, size_t to) {
  double e = 0;
  for (size_t i = from; i < to; ++i) e += double(v[2 * i]) * v[2 * i];
  return std::sqrt(e / double(to - from));
}

// The largest step between neighbouring samples (a click shows as a jump).
float max_step(const std::vector<float>& v) {
  float m = 0;
  for (size_t i = 1; i < v.size() / 2; ++i) m = std::max(m, std::fabs(v[2 * i] - v[2 * (i - 1)]));
  return m;
}
}  // namespace

void test_time_stretch(int& passed, int& failed) {
  using xanatoo::TimeStretch;
  const std::vector<float> src = sine(440, 3.0);
  const size_t frames = src.size() / 2;
  // The sine's own largest step, 2π·440/44100·0.5 ≈ 0.031.
  const float slope = float(2 * kPi * 440 / kRate * 0.5);

  // Tempo 1: the samples unchanged, every frame counted.
  {
    TimeStretch ts;
    ts.setup(kRate, 2);
    Source s{src};
    const auto out = run(ts, s);
    EXPECT(out == src);
    EXPECT_NEAR(ts.take_advance(), double(frames), 1e-6);
  }

  for (const double tempo : {0.5, 0.75, 1.5, 2.0, 3.0}) {
    TimeStretch ts;
    ts.setup(kRate, 2);
    ts.set_tempo(tempo);
    Source s{src};
    const auto out = run(ts, s);
    const size_t n = out.size() / 2;
    // Length: the source at that tempo, less what the last window and its
    // search range held (~40 ms of source).
    EXPECT_NEAR(double(n) * tempo, double(frames), 0.05 * kRate);
    // The output stands for as much of the source as its length says.
    EXPECT_NEAR(ts.take_advance(), double(n) * tempo, 1e-3);
    // Same pitch, same level, no clicks.
    const size_t a = n / 10, b = n - n / 10;
    EXPECT_NEAR(crossings_per_s(out, a, b), 440.0, 4.0);
    EXPECT_NEAR(rms_left(out, a, b), 0.5 / std::sqrt(2.0), 0.03);
    EXPECT(max_step(out) < 1.5f * slope);
  }

  // Changes while playing: 1 → 2 → 1 → 0.5 stays smooth, and the stretched
  // stretch ends up at the source's own samples again at tempo 1.
  {
    TimeStretch ts;
    ts.setup(kRate, 2);
    Source s{src};
    const auto out =
        run(ts, s, {{0, 1.0}, {10000, 2.0}, {30000, 1.0}, {50000, 0.5}, {70000, 1.0}});
    EXPECT(max_step(out) < 1.5f * slope);
    EXPECT_NEAR(crossings_per_s(out, 0, out.size() / 2), 440.0, 4.0);
  }
  {
    TimeStretch ts;
    ts.setup(kRate, 2);
    Source s{src};
    std::vector<float> out(4096 * 2);
    ts.set_tempo(1.5);
    EXPECT_EQ(ts.process(out.data(), 4096, s), 4096u);
    ts.set_tempo(1.0);
    EXPECT_EQ(ts.process(out.data(), 4096, s), 4096u);
    EXPECT_EQ(ts.process(out.data(), 4096, s), 4096u);
    // Pass-through now: the next output is the source's next frames.
    const size_t at = s.at;
    EXPECT_EQ(ts.process(out.data(), 100, s), 100u);
    EXPECT(std::equal(out.begin(), out.begin() + 200, src.begin() + std::ptrdiff_t(at * 2)));
  }

  // A source that stalls: fewer frames now, the rest when it goes on.
  {
    TimeStretch ts;
    ts.setup(kRate, 2);
    ts.set_tempo(2.0);
    Source s{src};
    s.limit = 5000;
    std::vector<float> out(8000 * 2);
    const size_t first = ts.process(out.data(), 8000, s);
    EXPECT(first > 1000 && first < 2500);
    EXPECT_EQ(ts.process(out.data(), 8000, s), 0u);
    s.limit = SIZE_MAX;
    EXPECT_EQ(ts.process(out.data(), 8000, s), 8000u);
    // A reset drops what was held; tempo and format stay.
    ts.reset();
    ts.take_advance();
    EXPECT_NEAR(ts.tempo(), 2.0, 1e-12);
    EXPECT_EQ(ts.channels(), 2);
    EXPECT_EQ(ts.process(out.data(), 100, s), 100u);
    EXPECT_NEAR(ts.take_advance(), 200.0, 1e-9);
  }

  passed += g_passed;
  failed += g_failed;
}
