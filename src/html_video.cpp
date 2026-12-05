// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/html_video.hpp"

#ifdef __EMSCRIPTEN__

#include <emscripten.h>

namespace xanatoo {
namespace {

EM_JS(void, html_video_ensure, (), {
  if (document.getElementById('xanatoo-video')) return;
  var v = document.createElement('video');
  v.id = 'xanatoo-video';
  v.playsInline = true;
  v.setAttribute('playsinline', '');
  v.preload = 'auto';
  v.style.position = 'fixed';
  v.style.display = 'none';
  v.style.zIndex = '4';
  v.style.pointerEvents = 'none';
  v.style.background = '#000';
  v.style.objectFit = 'contain';
  document.body.appendChild(v);
});

EM_JS(int, html_video_open_js, (const char* url, char* err, int err_n), {
  var src = UTF8ToString(url);
  var v = document.getElementById('xanatoo-video');
  if (!v) {
    stringToUTF8('no video element', err, err_n);
    return 0;
  }
  if (v._blob) {
    URL.revokeObjectURL(v._blob);
    v._blob = '';
  }
  v._fail = '';
  // COEP require-corp blocks a no-cors media response. anonymous makes the
  // load a CORS request, which the page accepts when the host allows it.
  v.crossOrigin = 'anonymous';
  var playSrc = src;
  // cdn.media.ccc.de answers 302 to a mirror. Most mirrors send no
  // Access-Control-Allow-Origin, and a cross-origin-isolated page (COEP)
  // then rejects the file as media error 4. ffmuc keeps the same path and
  // reflects Origin, which a CORS media load can use.
  // No backslashes here: emcc strips them out of EM_JS before parsing.
  var ccc = '://cdn.media.ccc.de/';
  var at = playSrc.toLowerCase().indexOf(ccc);
  if (at >= 0)
    playSrc = playSrc.slice(0, at) + '://ffmuc.media.ccc.de/' +
              playSrc.slice(at + ccc.length);
  if (playSrc.indexOf('http:') != 0 && playSrc.indexOf('https:') != 0) {
    try {
      var bytes = FS.readFile(src);
      var blob = new Blob([bytes]);
      playSrc = URL.createObjectURL(blob);
      v._blob = playSrc;
    } catch (e) {
      stringToUTF8(String(e && e.message ? e.message : e), err, err_n);
      return 0;
    }
  }
  v.src = playSrc;
  if ('preservesPitch' in v) v.preservesPitch = true;
  v.load();
  // During the click that opened the file, so autoplay policy allows it.
  var play = v.play();
  if (play && play.catch) play.catch(function(e) {
    v._fail = (e && e.message) ? String(e.message) : 'playback was blocked';
  });
  return 1;
});

EM_JS(void, html_video_close_js, (), {
  var v = document.getElementById('xanatoo-video');
  if (!v) return;
  v.pause();
  v.removeAttribute('src');
  v.load();
  if (v._blob) {
    URL.revokeObjectURL(v._blob);
    v._blob = '';
  }
  v.style.display = 'none';
  v.style.clipPath = 'none';
});

EM_JS(void, html_video_place_js, (int x, int y, int w, int h, int clip), {
  var v = document.getElementById('xanatoo-video');
  var c = Module.canvas;
  if (!v || !c || w <= 0 || h <= 0) {
    if (v) v.style.display = 'none';
    return;
  }
  var r = c.getBoundingClientRect();
  var sx = c.width ? r.width / c.width : 1;
  var sy = c.height ? r.height / c.height : 1;
  v.style.display = 'block';
  v.style.left = (r.left + x * sx) + 'px';
  v.style.top = (r.top + y * sy) + 'px';
  v.style.width = (w * sx) + 'px';
  v.style.height = (h * sy) + 'px';
  var bottom = Math.max(0, clip) * sy;
  v.style.clipPath = bottom > 0.5 ? ('inset(0 0 ' + bottom + 'px 0)') : 'none';
});

EM_JS(void, html_video_hide_js, (), {
  var v = document.getElementById('xanatoo-video');
  if (v) v.style.display = 'none';
});

EM_JS(void, html_video_play_js, (), {
  var v = document.getElementById('xanatoo-video');
  if (!v) return;
  v._fail = '';
  var play = v.play();
  if (play && play.catch) play.catch(function(e) {
    v._fail = (e && e.message) ? String(e.message) : 'playback was blocked';
  });
});

EM_JS(void, html_video_pause_js, (), {
  var v = document.getElementById('xanatoo-video');
  if (v) v.pause();
});

EM_JS(void, html_video_seek_js, (double seconds), {
  var v = document.getElementById('xanatoo-video');
  if (!v) return;
  try { v.currentTime = seconds; } catch (e) {}
});

EM_JS(void, html_video_volume_js, (float volume), {
  var v = document.getElementById('xanatoo-video');
  if (v) v.volume = volume;
});

EM_JS(void, html_video_rate_js, (double rate), {
  var v = document.getElementById('xanatoo-video');
  if (!v) return;
  try { v.playbackRate = rate; } catch (e) {}
});

EM_JS(void, html_video_loop_js, (int loop), {
  var v = document.getElementById('xanatoo-video');
  if (v) v.loop = !!loop;
});

EM_JS(double, html_video_position_js, (), {
  var v = document.getElementById('xanatoo-video');
  return v && isFinite(v.currentTime) ? v.currentTime : 0;
});

EM_JS(void, html_video_status_js,
      (int* ready, int* ended, int* w, int* h, double* pos, double* dur, double* buf,
       char* err, int err_n), {
        var v = document.getElementById('xanatoo-video');
        var R = 0, E = 0, W = 0, H = 0, P = 0, D = 0, B = -1;
        var msg = '';
        if (!v) {
          R = -1;
          msg = 'no video element';
        } else if (v.error) {
          R = -1;
          var code = v.error.code;
          var why = '';
          if (code == 1) why = 'loading was aborted';
          else if (code == 2) why = 'the download failed';
          else if (code == 3) why = 'the browser cannot decode this file';
          else if (code == 4)
            why = 'the browser refused the source, usually because the host sent no Access-Control-Allow-Origin header';
          else if (v.error.message) why = v.error.message;
          else if (v._fail) why = v._fail;
          var host = '';
          try { host = new URL(v.currentSrc || v.src).host; } catch (e) {}
          msg = code ? 'media error ' + code : 'playback failed';
          if (host) msg += ' from ' + host;
          if (why) msg += ': ' + why;
        } else {
          if (v.readyState >= 1) R = 1;
          E = v.ended ? 1 : 0;
          W = v.videoWidth | 0;
          H = v.videoHeight | 0;
          P = isFinite(v.currentTime) ? v.currentTime : 0;
          D = isFinite(v.duration) ? v.duration : 0;
          try {
            if (v.buffered && v.buffered.length)
              B = v.buffered.end(v.buffered.length - 1);
          } catch (e) {}
        }
        setValue(ready, R, 'i32');
        setValue(ended, E, 'i32');
        setValue(w, W, 'i32');
        setValue(h, H, 'i32');
        setValue(pos, P, 'double');
        setValue(dur, D, 'double');
        setValue(buf, B, 'double');
        stringToUTF8(msg, err, err_n);
      });

}  // namespace

bool html_video_open(const std::string& url, std::string* error) {
  html_video_ensure();
  char err[256];
  err[0] = 0;
  if (!html_video_open_js(url.c_str(), err, static_cast<int>(sizeof err))) {
    if (error) *error = err[0] ? err : "cannot open";
    return false;
  }
  return true;
}

void html_video_close() { html_video_close_js(); }

void html_video_place(int x, int y, int w, int h, int clip_bottom) {
  html_video_place_js(x, y, w, h, clip_bottom);
}

void html_video_hide() { html_video_hide_js(); }
void html_video_play() { html_video_play_js(); }
void html_video_pause() { html_video_pause_js(); }
void html_video_seek(double seconds) { html_video_seek_js(seconds); }
void html_video_set_volume(float volume) { html_video_volume_js(volume); }
void html_video_set_rate(double rate) { html_video_rate_js(rate); }
void html_video_set_loop(bool loop) { html_video_loop_js(loop ? 1 : 0); }
double html_video_position() { return html_video_position_js(); }

HtmlVideoStatus html_video_status() {
  HtmlVideoStatus s;
  char err[256];
  err[0] = 0;
  html_video_status_js(&s.ready, &s.ended, &s.w, &s.h, &s.position, &s.duration, &s.buffered,
                       err, static_cast<int>(sizeof err));
  if (err[0]) s.error = err;
  return s;
}

}  // namespace xanatoo

#endif
