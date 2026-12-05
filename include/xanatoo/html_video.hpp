// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

// WebAssembly only: one HTML <video> element over the SDL canvas, placed on
// the Media panel's picture (or the fullscreen picture). The panel still
// draws the controls; the element has no pointer events, so clicks reach
// the canvas. See docs/dev/CONTENT.md "Video".

#pragma once

#include <string>

namespace xanatoo {

struct HtmlVideoStatus {
  int ready = 0;  // 1 metadata, 0 waiting, -1 error
  int ended = 0;
  int w = 0, h = 0;  // videoWidth / videoHeight; 0 for sound only
  double position = 0;
  double duration = 0;   // 0 when unknown
  double buffered = -1;  // seconds buffered, -1 unknown
  std::string error;
};

// `url` is an http(s) address or a path in the virtual filesystem (read
// into a blob URL). False sets `error`.
bool html_video_open(const std::string& url, std::string* error);
void html_video_close();
// Canvas pixels. `clip_bottom` hides that many pixels at the bottom so
// fullscreen controls drawn on the canvas show through.
void html_video_place(int x, int y, int w, int h, int clip_bottom);
void html_video_hide();
void html_video_play();
void html_video_pause();
void html_video_seek(double seconds);
void html_video_set_volume(float volume);
void html_video_set_rate(double rate);
void html_video_set_loop(bool loop);
double html_video_position();
HtmlVideoStatus html_video_status();

}  // namespace xanatoo
