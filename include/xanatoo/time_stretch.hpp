// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

// Playback speed without a pitch change: WSOLA (waveform-similarity
// overlap-add). Hann windows of ~30 ms overlap by half in the output; each
// next window is read from the source near where the tempo puts it, shifted
// by up to ~10 ms to the place most like the natural continuation of the
// previous one, so the waves line up. At tempo 1 the samples pass through
// untouched. Pure (no SDL); the sound callbacks (media_pull_audio and the
// built-in player's fill in app_audio.cpp) run one. docs/dev/CONTENT.md
// "Playback speed".

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace xanatoo {

class TimeStretch {
public:
  // A new stream: the format, and everything buffered dropped.
  void setup(int rate, int channels);
  // Drops what is buffered (after a seek); keeps the format.
  void reset();
  int rate() const { return rate_; }
  int channels() const { return channels_; }

  // Source seconds per output second (0.25 .. 4); takes effect with the
  // next window.
  void set_tempo(double tempo);
  double tempo() const { return tempo_; }

  // Up to `frames` output frames into `out` (interleaved); `pull(float*,
  // size_t n)` gives up to n source frames and returns how many. Fewer
  // output frames when the source gave out (it may give more later). The
  // source frames the output stands for are added to advance().
  template <class Pull>
  size_t process(float* out, size_t frames, Pull&& pull) {
    size_t done = 0;
    while (done < frames) {
      if (const size_t n = take_ready(out + done * size_t(channels_), frames - done)) {
        done += n;
        continue;
      }
      if (!active_ && tempo_ == 1.0 && in_frames() == 0) {
        // Plain pass-through.
        const size_t got = pull(out + done * size_t(channels_), frames - done);
        advance_ += double(got);
        done += got;
        break;
      }
      const int64_t need = needed();
      if (in_end() < need) {
        const size_t want = size_t(need - in_end());
        const size_t old = in_.size();
        in_.resize(old + want * size_t(channels_));
        const size_t got = pull(in_.data() + old, want);
        in_.resize(old + got * size_t(channels_));
        if (got < want) break;  // the source has nothing more for now
      }
      step();
    }
    return done;
  }

  // Source frames the output given so far stands for (fractional), and
  // returns it zeroed.
  double take_advance() {
    const double a = advance_;
    advance_ = 0;
    return a;
  }

private:
  int64_t in_end() const { return in_base_ + int64_t(in_frames()); }
  size_t in_frames() const { return channels_ > 0 ? in_.size() / size_t(channels_) : 0; }
  const float* at(int64_t frame) const {
    return in_.data() + size_t(frame - in_base_) * size_t(channels_);
  }
  // Source frames (absolute end) the next step needs.
  int64_t needed() const;
  // One step: start / end stretching, a window, or pass buffered input on.
  void step();
  size_t take_ready(float* out, size_t frames);
  void drop_before(int64_t frame);
  int64_t best_offset(int64_t lo, int64_t hi, int64_t natural);

  int rate_ = 0, channels_ = 0;
  int win_ = 0, hop_ = 0, search_ = 0;  // window, output hop (= win / 2), ± search
  double tempo_ = 1.0;
  std::vector<float> hann_;
  std::vector<float> in_;  // source frames from in_base_ on
  int64_t in_base_ = 0;
  bool active_ = false;    // stretching (else passing input through)
  double nominal_ = 0;     // where the tempo puts the next window
  int64_t prev_ = 0;       // where the previous window was read
  std::vector<float> tail_;   // its second half, windowed (hop frames)
  std::vector<float> ready_;  // finished output
  size_t ready_at_ = 0;       // frames of it already given
  double ready_tempo_ = 1.0;  // source frames per frame of ready_
  double advance_ = 0;
  std::vector<float> mono_a_, mono_b_;  // search scratch
};

}  // namespace xanatoo
