// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

// Sound player (App::audio, docs/dev/CONTENT.md "Audio"). A link to an
// audio file loads it on a worker (local read or http(s) download, then
// open_audio, which scans the file for its length / seek table); the
// decoder then feeds SDL's audio callback (sdl::AudioOut) under a mutex. The
// controls are the Media panel (WindowRole::Media): title and format, a
// seek bar (click or drag), times, back / play-pause / forward / stop, A–B
// markers and loop, and a volume slider. media_layout places them for drawing, clicks and hover.
// The Text to Speech panel shares the transport and draws the current
// sentence in a reading card (speech_layout), unless Show Spoken Text is off.
// Video and the formats only a backend decodes (media.hpp) go through a
// MediaPlayback instead: its worker decodes ahead, the same callback pulls
// the sound, and update_audio shows the picture due at the sound's clock
// (the wall clock without sound) in a texture above the controls.
// WebAssembly plays those files in an HTML <video> element over the canvas
// (html_video.hpp); the panel still draws the controls.

#include <algorithm>
#include <atomic>
#include <cctype>
#include <chrono>
#include <cmath>
#include <fstream>
#include <functional>
#include <iostream>
#include <mutex>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <utility>
#include <vector>

#include "speech_synthesis.hpp"
#include "xanatoo/speech_cast.hpp"
#include "xanatoo/app.hpp"
#ifdef __EMSCRIPTEN__
#include "xanatoo/html_video.hpp"
#endif
#include "xanatoo/audio.hpp"
#include "xanatoo/file_url.hpp"
#include "xanatoo/paths.hpp"
#include "xanatoo/time_stretch.hpp"
#include "xanatoo/platform.hpp"
#include "xanatoo/theme.hpp"
#include "xanatoo/util.hpp"
#include "xanatoo/version.hpp"
#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
#include "xanatoo/http_url.hpp"
#include "xanatoo/https.hpp"
#endif

namespace xanatoo::app {

// Lives behind a shared_ptr in App::audio; SDL's callback holds its address.
struct AudioShared {
  std::mutex m;  // decoder and pos; held briefly by the callback and seeks
  xanatoo::AudioDecoderPtr dec;
  int channels = 0;
  int rate = 0;
  uint64_t frames = 0;
  // Source frames the sound handed to the device stands for (fractional
  // while the speed is not 1).
  std::atomic<double> pos{0};
  std::atomic<bool> ended{false};
  std::atomic<float> gain{1.f};  // from the volume slider
  // Playback speed (AudioPlayer::speed; 1 for speech, which has its own) and
  // the built-in decoder's stretcher (under m; the pipe has its own).
  std::atomic<double> tempo{1.0};
  xanatoo::TimeStretch stretch;
  std::shared_ptr<xanatoo::MediaPlayback> media;  // set: sound from the pipe
  xanatoo::sdl::AudioOut out;
  ~AudioShared() { xanatoo::sdl::close_audio_out(out); }  // before `dec`
};

struct AudioLoad {
  std::atomic<bool> done{false};
  std::atomic<bool> cancel{false};
  std::atomic<int64_t> got{0};     // bytes so far (downloads)
  std::atomic<int64_t> total{-1};  // expected bytes, -1 unknown
  xanatoo::AudioDecoderPtr dec;    // set when done and it opened
  std::string error;
};

namespace {

// Larger files are refused (they are decoded from memory).
constexpr int64_t kMaxAudioBytes = int64_t(512) << 20;

void fill(void* user, float* out, int frames) {
  auto* s = static_cast<AudioShared*>(user);
  const size_t want = static_cast<size_t>(frames);
  size_t got = 0;
  {
    std::lock_guard lock(s->m);
    if (s->media) {
      got = xanatoo::media_pull_audio(*s->media, out, want);
    } else if (s->dec && !s->ended.load(std::memory_order_relaxed)) {
      s->stretch.set_tempo(s->tempo.load(std::memory_order_relaxed));
      got = s->stretch.process(out, want, [&](float* dst, size_t n) {
        return xanatoo::audio_read(*s->dec, dst, n);
      });
      s->pos.store(s->pos.load(std::memory_order_relaxed) + s->stretch.take_advance(),
                   std::memory_order_relaxed);
      if (got < want) s->ended.store(true, std::memory_order_release);
    }
  }
  const float g = s->gain.load(std::memory_order_relaxed);
  if (g != 1.f)
    for (size_t i = 0; i < got * s->channels; ++i) out[i] *= g;
  std::fill(out + got * s->channels, out + want * s->channels, 0.f);
}

// Slider position → gain: squared, so the slider's middle sounds like half.
float gain_of(float volume) { return volume * volume; }

std::vector<uint8_t> read_local(const std::string& path, std::string& error) {
  std::ifstream in(path, std::ios::binary);
  if (!in) {
    error = "cannot open " + path;
    return {};
  }
  in.seekg(0, std::ios::end);
  const std::streamoff size = in.tellg();
  in.seekg(0, std::ios::beg);
  if (size < 0 || size > kMaxAudioBytes) {
    error = "file too large to play";
    return {};
  }
  std::vector<uint8_t> bytes(static_cast<size_t>(size));
  if (!in.read(reinterpret_cast<char*>(bytes.data()), size)) {
    error = "cannot read " + path;
    return {};
  }
  return bytes;
}

bool remote(const std::string& url) {
  return xanatoo::starts_with_ci(url, "http://") ||
         xanatoo::starts_with_ci(url, "https://");
}

// An http(s) file in chunks to `chunk` (false: stop), its announced size to
// `size` (-1 unknown) first. "" when all of it came, else why not ("" too
// when `cancel` stopped it).
std::string fetch_chunks(const std::string& url, const std::atomic<bool>& cancel,
                         const std::function<void(int64_t)>& size,
                         const std::function<bool(std::string_view)>& chunk) {
#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
  std::string err;
  int status = 0;
  bool too_large = false;
  int64_t got = 0;
  const bool ok = xanatoo::https_get_follow_stream(
      url, xanatoo::user_agent("audio"),
      [&](const xanatoo::HttpStreamHeaders& h) {
        status = h.status;
        if (h.status < 200 || h.status >= 300) return false;
        if (h.content_length > kMaxAudioBytes) return !(too_large = true);
        size(h.content_length);
        return true;
      },
      [&](std::string_view bytes) {
        if (cancel.load(std::memory_order_relaxed)) return false;
        if ((got += static_cast<int64_t>(bytes.size())) > kMaxAudioBytes)
          return !(too_large = true);
        return chunk(bytes);
      },
      &err);
  if (ok || cancel.load()) return {};
  if (too_large) return "file too large to play";
  if (status != 0 && (status < 200 || status >= 300)) return "HTTP " + std::to_string(status);
  return err.empty() ? std::string("download failed") : err;
#else
  (void)url, (void)cancel, (void)size, (void)chunk;
  return "this build has no HTTP client";
#endif
}

// An http(s) file into memory, with progress in `load`; errors in load.error.
std::vector<uint8_t> download(const std::string& url, AudioLoad& load) {
  std::vector<uint8_t> bytes;
  load.error = fetch_chunks(
      url, load.cancel,
      [&](int64_t total) {
        load.total.store(total);
        if (total > 0) bytes.reserve(static_cast<size_t>(total));
      },
      [&](std::string_view chunk) {
        bytes.insert(bytes.end(), chunk.begin(), chunk.end());
        load.got.store(static_cast<int64_t>(bytes.size()), std::memory_order_relaxed);
        return true;
      });
  return bytes;
}

// The download behind a streamed file, on its own thread: into `feed`
// until done, failed or given up (feed->cancel). Asks for byte ranges, so a
// seek far ahead does not wait for the bytes before it (feed_download).
void download_feed(const std::string& url, const std::shared_ptr<xanatoo::ByteFeed>& feed) {
#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
  xanatoo::feed_download(*feed, [&](int64_t from, const auto& head, const auto& body) {
    std::string err;
    int status = 0;
    bool stopped = false;
    const bool ok = xanatoo::https_get_follow_stream(
        url, xanatoo::user_agent("audio"),
        [&](const xanatoo::HttpStreamHeaders& h) {
          status = h.status;
          if (h.status < 200 || h.status >= 300) return false;
          xanatoo::FeedHead fh;
          fh.total = h.content_length;
          if (h.status == 206) {
            const auto r = xanatoo::parse_content_range(h.content_range);
            if (!r || r->first != from) return false;
            fh.start = r->first;
            fh.total = r->total;
            fh.ranged = true;
          }
          fh.content_type = h.content_type;
          fh.etag = h.etag;
          fh.last_modified = h.last_modified;
          return head(fh) || !(stopped = true);
        },
        [&](std::string_view bytes) { return body(bytes) || !(stopped = true); }, &err,
        nullptr, "Range: bytes=" + std::to_string(from) + "-\r\n");
    if (ok || stopped || feed->cancel.load()) return std::string();
    if (status != 0 && (status < 200 || status >= 300)) return "HTTP " + std::to_string(status);
    if (status == 206) return std::string("bad Content-Range");
    return err.empty() ? std::string("download failed") : err;
  });
#else
  (void)url;
  xanatoo::feed_end(*feed, "this build has no HTTP client");
#endif
}

#if !defined(__EMSCRIPTEN__) || defined(__EMSCRIPTEN_PTHREADS__)
// The media cache (cache_dir()/media/): this much in all, half of it for
// one file.
constexpr int64_t kMediaCacheBytes = int64_t(2) << 30;

// A feed of a remote file with its download started: in the media cache,
// else (no cache directory, or the file busy) in memory when `memory`.
std::shared_ptr<xanatoo::ByteFeed> start_feed(const std::string& url, bool memory) {
  std::shared_ptr<xanatoo::ByteFeed> feed;
  if (const std::string cache = xanatoo::cache_dir(); !cache.empty())
    feed = xanatoo::feed_open_cached(cache + "/media", url, kMediaCacheBytes);
  if (feed) {
    feed->limit = kMediaCacheBytes / 2;
  } else if (memory) {
    feed = std::make_shared<xanatoo::ByteFeed>();
    feed->limit = kMaxAudioBytes;
  } else {
    return nullptr;
  }
  std::thread([url, feed] { download_feed(url, feed); }).detach();
  return feed;
}
#endif

void run_load(const std::string& url, AudioLoad& load) {
  std::vector<uint8_t> bytes =
      remote(url) ? download(url, load) : read_local(url, load.error);
  if (!load.error.empty() || load.cancel.load()) return;
  load.dec = xanatoo::open_audio(std::move(bytes), &load.error);
}

// Monotonic seconds, for the clock of video without sound.
double now_s() {
  using namespace std::chrono;
  return duration<double>(steady_clock::now().time_since_epoch()).count();
}

void close_player(AudioPlayer& a) {
  if (a.visit) xanatoo::store_visit_leave(a.visit, xanatoo::now_epoch_ms());
  a.visit = 0;
  if (a.load) a.load->cancel.store(true);
  a.load.reset();
  if (a.feed) a.feed->cancel.store(true);  // its download stops
  a.feed.reset();
  a.play.reset();  // closes the device (the callback has stopped) first
  if (a.media) xanatoo::media_stop(*a.media);  // its worker leaves on its own
  a.media.reset();
  if (a.video_tex) SDL_DestroyTexture(a.video_tex);
  a.video_tex = nullptr;
  a.tex_w = a.tex_h = 0;
#ifdef __EMSCRIPTEN__
  if (a.html) xanatoo::html_video_close();
  a.html = false;
#endif
}

// The download a streamed built-in file plays from (null when there is
// none, or the backend took the address over).
xanatoo::ByteFeed* live_feed(const AudioPlayer& a) {
  return a.feed && !a.feed->cancel.load(std::memory_order_relaxed) ? a.feed.get() : nullptr;
}

// How much of a download is here (0..1); -1 unknown.
double loaded_fraction(int64_t got, int64_t total) {
  return total > 0 ? std::clamp(static_cast<double>(got) / total, 0.0, 1.0) : -1;
}

// Something is open: sound, pictures or both.
bool have_media(const AudioPlayer& a) {
  if (a.html && a.state != AudioState::Loading && a.state != AudioState::Failed &&
      a.state != AudioState::Idle)
    return true;
  return a.play || (a.media && a.media->opened.load() && a.state != AudioState::Loading &&
                    a.state != AudioState::Failed);
}

// Room for a video's picture at its size (up to 800 pixels wide), when the
// panel floats free.
void fit_panel_to_video(App& app);

// The backend's file is open: open the sound device, start the clock.
void start_media(App& app) {
  AudioPlayer& a = app.audio;
  xanatoo::MediaPlayback& m = *a.media;
  {
    std::lock_guard lock(m.m);
    if (m.failed) {
      if (a.feed) a.feed->cancel.store(true);  // no use downloading on
      a.state = AudioState::Failed;
      a.error = m.error;
      flash_status(app, "Cannot play " + a.title + ": " + a.error);
      return;
    }
  }
  const xanatoo::MediaInfo& info = m.info;
  if (!info.title.empty()) a.title = info.title;
  a.duration = info.duration;
  a.format = info.format;
  xanatoo::media_set_tempo(m, a.speed / 100.0, now_s());
  if (info.has_audio) {
    auto s = std::make_shared<AudioShared>();
    s->media = a.media;
    s->channels = info.channels;
    s->rate = info.rate;
    s->gain.store(gain_of(a.volume));
    if (!xanatoo::sdl::open_audio_out(s->out, s->rate, s->channels, fill, s.get())) {
      a.state = AudioState::Failed;
      a.error = std::string("no sound device: ") + SDL_GetError();
      flash_status(app, "Cannot play " + a.title + ": " + a.error);
      return;
    }
    a.play = std::move(s);
    if (!xanatoo::sdl::pause_audio_out(a.play->out, false)) {
      a.state = AudioState::Failed;
      a.error = std::string("no sound device: ") + SDL_GetError();
      flash_status(app, "Cannot play " + a.title + ": " + a.error);
      return;
    }
  }
  if (info.has_video) {
    a.video_w = info.width;
    a.video_h = info.height;
    if (info.frame_rate > 0) a.frame_dt = 1.0 / info.frame_rate;
    fit_panel_to_video(app);
  }
  xanatoo::media_set_paused(m, false, now_s());
  a.state = AudioState::Playing;
  if (a.start_at > 0) audio_seek(app, a.start_at);
  a.start_at = -1;
  std::cerr << "media: " << a.url << " (" << info.format << ", "
            << xanatoo::format_audio_time(a.duration) << ", "
            << (info.builtin ? std::string("built-in") : xanatoo::media_backend_name())
            << (!live_feed(a)                       ? ""
                : !info.builtin                     ? ", through the media cache"
                : xanatoo::feed_complete(*a.feed) ? ", from the media cache"
                                                    : ", streaming")
            << ")\n";
}

// The picture due now into the texture.
void show_frame(App& app, bool visible) {
  AudioPlayer& a = app.audio;
  xanatoo::media_take_frame(*a.media, xanatoo::media_clock(*a.media, now_s()),
                           a.pending_video_frame);
  if (!visible || a.pending_video_frame.w <= 0 || a.pending_video_frame.h <= 0)
    return;
  auto f = std::exchange(a.pending_video_frame, {});
  // Pictures one after the other give the rate when the file did not.
  if (const double d = f.pts - a.frame_pts; a.frame_pts >= 0 && d > 0.001 && d < 0.5 &&
                                            a.media->info.frame_rate <= 0)
    a.frame_dt = a.frame_dt > 0 ? std::min(a.frame_dt, d) : d;
  a.frame_pts = f.pts;
  a.step_to = -1;
  if (!a.video_tex || a.tex_w != f.w || a.tex_h != f.h) {
    if (a.video_tex) SDL_DestroyTexture(a.video_tex);
    a.video_tex = SDL_CreateTexture(app.sdl, SDL_PIXELFORMAT_IYUV, SDL_TEXTUREACCESS_STREAMING,
                                    f.w, f.h);
    a.tex_w = a.video_tex ? f.w : 0;
    a.tex_h = a.video_tex ? f.h : 0;
    if (!a.video_tex) {
      std::cerr << "media: no video texture: " << SDL_GetError() << "\n";
      return;
    }
  }
  SDL_UpdateYUVTexture(a.video_tex, nullptr, f.y(), f.w, f.u(), f.cw(), f.v(), f.cw());
}

void start_playing(App& app) {
  AudioPlayer& a = app.audio;
  auto s = std::make_shared<AudioShared>();
  s->dec = std::move(a.load->dec);
  a.load.reset();
  s->channels = xanatoo::audio_channels(*s->dec);
  s->rate = xanatoo::audio_rate(*s->dec);
  s->frames = xanatoo::audio_frames(*s->dec);
  const std::string t = xanatoo::audio_title(*s->dec);
  if (!t.empty()) a.title = t;
  a.duration = s->rate > 0 ? static_cast<double>(s->frames) / s->rate : 0.0;
  a.format = xanatoo::audio_describe(*s->dec);
  const bool speech = !app.speech.sentences.empty();
  s->gain.store(gain_of(speech ? app.speech_volume : a.volume));
  s->stretch.setup(s->rate, s->channels);
  s->tempo.store(speech ? 1.0 : a.speed / 100.0);
  if (!xanatoo::sdl::open_audio_out(s->out, s->rate, s->channels, fill, s.get())) {
    a.state = AudioState::Failed;
    a.error = std::string("no sound device: ") + SDL_GetError();
    flash_status(app, "Cannot play " + a.title + ": " + a.error);
    return;
  }
  a.play = std::move(s);
  if (speech) audio_seek(app, speech_clip_time(app, app.speech.fraction));
  else if (a.start_at > 0) audio_seek(app, a.start_at);
  a.start_at = -1;
  audio_pause(app, speech && !app.speech.playing);
  if (speech) return;
  std::cerr << "audio: " << a.url << " ("
            << xanatoo::audio_format_name(xanatoo::audio_format(*a.play->dec)) << ", "
            << a.play->rate << " Hz, " << a.play->channels << " ch, "
            << xanatoo::format_audio_time(a.duration) << ")\n";
}

// The panel's parts, placed in its client rect (shared by draw, click and
// hover: the same hit-test as the action).
enum class MediaPart : uint8_t {
  None, Video, Back, Toggle, Forward, Stop, AB, Loop, Seek, Volume, FileMark, MarkA, MarkB,
  Fullscreen, Speed, Quality, SpeechRate, SpeechVoice, SpeechFollow
};

// Fullscreen: the controls hide this long after the pointer last moved.
constexpr double kControlsLinger = 1.0;

// The shortest A–B section (seconds).
constexpr double kMinSection = 0.2;
// The section the A–B button sets around the current position (seconds).
constexpr double kNewSection = 10;

struct MediaLayout {
  bool speech = false;
  SDL_Rect client{};
  SDL_Rect video{};  // the picture's area above the controls (w = 0: none)
  int controls_h = 0;
  int pad = 0;
  int title_y = 0, info_y = 0, times_y = 0;  // text baselines
  // Fullscreen: the strip of controls over the picture's bottom (w = 0: the
  // panel, where they are under it).
  SDL_Rect controls{};
  SDL_Rect seek{}, back{}, toggle{}, forward{}, stop{}, ab{}, loop{}, speed{}, quality{}, volume{};
  SDL_Rect speech_rate{}, speech_voice{}, speech_follow{};
  // Reading card for the current sentence (h = 0: the sentence is the title line).
  SDL_Rect speech_well{};
  int speech_well_lines = 0;
  SDL_Rect full{};  // the fullscreen button, right end of the row (w = 0: no video)
  SDL_Rect file_mark{};  // ribbon right of the title while bookmarked (w = 0: none)
  // Tabs under the seek bar to drag the A / B markers by (w = 0: none).
  SDL_Rect mark_a{}, mark_b{};
  int volume_label_x = 0, buttons_y = 0;
};

// Text to Speech. The sentence card grows to three lines, and Speed / Voice
// move onto their own row, once that still fits in the client. A short panel
// keeps one line and leaves the selectors beside volume. Show Spoken Text
// off skips the card and that one-line title.
MediaLayout speech_layout(const App& app) {
  int cx = 0, cy = 0, cw = 1, ch = 1;
  std::tie(cx, cy, cw, ch) = float_client_rect(const_cast<App&>(app), app.speech_win);
  cw = std::max(1, cw);
  ch = std::max(1, ch);
  xanatoo::Font& font = const_cast<App&>(app).ui_font;
  const int lh = std::max(1, font.line_height());
  const int pad = std::max(8, lh / 2);
  const int bar_h = std::max(10, lh * 2 / 3);
  const int b = lh + 14;
  const int status_h = lh + 4;
  const int speaker = std::max(12, lh);

  // Tight vertical rhythm: a one-line card still fits the previous default
  // height. Extra client height is spent on lines, then the settings row.
  const int top = 6, bottom = 4, after_well = 4, after_status = 4;
  const int after_seek = 2, after_times = 4, before_settings = 6;
  const int well_extra = 8;
  const std::string voice_name = app.view_settings.speech_voice.empty()
                                     ? "Default"
                                     : app.view_settings.speech_voice;
  const int voice_pref = font.measure("Voice " + voice_name) + 28;
  const bool copy = app.view_settings.speech_text;

  auto place = [&](int lines, bool settings) {
    MediaLayout M;
    M.speech = true;
    M.client = {cx, cy, cw, ch};
    M.pad = pad;
    int y = cy + top;
    if (copy && lines > 0) {
      M.speech_well_lines = lines;
      M.speech_well = {cx + pad, y, std::max(10, cw - 2 * pad), lines * lh + well_extra};
      y += M.speech_well.h + after_well;
    } else if (copy) {
      M.title_y = y + font.ascender();
      y += lh + 2;
    }
    const int follow_w =
        std::min(std::max(0, cw - 2 * pad), font.measure("Follow") + 16);
    M.speech_follow = {cx + cw - pad - follow_w, y, follow_w, status_h};
    M.info_y = y + (status_h - lh) / 2 + font.ascender();
    y += status_h + after_status;
    M.seek = {cx + pad, y, std::max(10, cw - 2 * pad), bar_h};
    y += bar_h + after_seek;
    M.times_y = y + font.ascender();
    y += lh + after_times;

    M.buttons_y = y;
    int x = cx + pad;
    const int transport_w = settings ? b : std::min(b, std::max(20, cw / 15));
    const int gap = !settings && transport_w < b ? 4 : 6;
    for (SDL_Rect* r : {&M.back, &M.toggle, &M.forward, &M.stop}) {
      *r = {x, y, r == &M.toggle ? transport_w + transport_w / 2 : transport_w, b};
      x += r->w + gap;
    }
    M.stop.x += 6;
    const int row_end = cx + cw - pad;
    if (settings) {
      const int vw =
          std::clamp(row_end - (M.stop.x + M.stop.w + 2 * pad + speaker), 0, 180);
      M.volume = {row_end - vw, y + (b - bar_h) / 2, vw, bar_h};
      M.volume_label_x = M.volume.x - speaker;
      y += b + before_settings;
      const int inner = std::max(0, cw - 2 * pad);
      const int rate_pref = font.measure("Speed 250%") + 22;
      // Content width. A long voice name shares the row instead of stretching
      // an empty button across it.
      int rate_w = std::min(rate_pref, std::max(0, inner));
      int voice_w = std::min(voice_pref, std::max(0, inner - rate_w - 6));
      if (voice_pref > voice_w && inner > 6) {
        const int budget = inner - 6;
        const int denom = std::max(1, rate_pref + voice_pref);
        rate_w = std::min(budget, std::max(speaker * 2, budget * rate_pref / denom));
        voice_w = budget - rate_w;
      }
      M.speech_rate = {cx + pad, y, rate_w, b};
      M.speech_voice = {cx + pad + rate_w + 6, y, voice_w, b};
      y += b;
    } else {
      M.volume_label_x = M.stop.x + M.stop.w + 2 * pad;
      const int space = std::max(0, row_end - M.volume_label_x - speaker - 12);
      const int preferred_rate = font.measure("Speed 250%") + 22;
      const int preferred_voice = voice_pref;
      const int sum = std::max(1, preferred_rate + preferred_voice);
      const int selectors = std::max(
          0, std::min(preferred_rate + preferred_voice, space - std::min(48, space / 3)));
      const int rate_w = selectors * preferred_rate / sum;
      const int voice_w = selectors - rate_w;
      const int vw = std::min(160, std::max(0, space - selectors));
      M.volume = {M.volume_label_x + speaker, y + (b - bar_h) / 2, vw, bar_h};
      const int rate_x = M.volume.x + vw + 6;
      M.speech_rate = {rate_x, y, rate_w, b};
      M.speech_voice = {rate_x + rate_w + 6, y, voice_w, b};
      y += b;  // the transport row; settings mode already advanced past it
    }
    M.controls_h = y + bottom - cy;
    return M;
  };

  MediaLayout best = place(0, false);
  auto consider = [&](int lines, bool settings) {
    MediaLayout next = place(lines, settings);
    if (next.controls_h <= ch) best = std::move(next);
  };
  if (copy) {
    for (const int lines : {1, 2, 3}) consider(lines, false);
    for (const int lines : {1, 2, 3}) consider(lines, true);
  } else {
    consider(0, true);
  }
  // Leftover height opens a little air under the card. The controls stay put
  // relative to each other, so a drag does not restack them.
  if (best.speech_well.h > 0) {
    const int slack = ch - best.controls_h;
    const int dy = std::min(std::max(0, slack), 14);
    if (dy > 0) {
      const int y0 = best.speech_well.y + best.speech_well.h;
      auto shift = [&](SDL_Rect& r) {
        if (r.h > 0 && r.y >= y0) r.y += dy;
      };
      shift(best.speech_follow);
      shift(best.seek);
      shift(best.back);
      shift(best.toggle);
      shift(best.forward);
      shift(best.stop);
      shift(best.volume);
      shift(best.speech_rate);
      shift(best.speech_voice);
      if (best.info_y >= y0) best.info_y += dy;
      if (best.times_y >= y0) best.times_y += dy;
      if (best.buttons_y >= y0) best.buttons_y += dy;
      best.controls_h += dy;
    }
  }
  return best;
}

MediaLayout media_layout(const App& app, bool speech = false) {
  if (speech) return speech_layout(app);
  MediaLayout L;
  L.speech = speech;
  const bool fs = !speech && app.media_full.on;
  const bool media = !speech && app.speech.sentences.empty();
  int cx = 0, cy = 0, cw = std::max(1, app.win_w), ch = std::max(1, app.win_h);
  if (!fs) {
    const auto& window = speech ? app.speech_win : app.media_win;
    std::tie(cx, cy, cw, ch) = float_client_rect(const_cast<App&>(app), window);
  }
  L.client = {cx, cy, cw, ch};
  const xanatoo::Font& f = app.ui_font;
  const int lh = f.line_height();
  L.pad = std::max(8, lh / 2);
  int y = cy + L.pad;
  L.title_y = y + f.ascender();
  y += lh + 2;
  L.info_y = y + f.ascender();
  y += lh + L.pad;
  const int bar_h = std::max(10, lh * 2 / 3);
  L.seek = {cx + L.pad, y, std::max(10, cw - 2 * L.pad), bar_h};
  y += bar_h + 4;
  // While the A–B markers are on, their tabs get a row under the bar.
  const AudioPlayer& a = app.audio;
  const bool tabs = media && a.ab && a.duration > 0 && a.state != AudioState::Idle &&
                    a.state != AudioState::Loading && a.state != AudioState::Failed;
  const int tab_w = std::max(12, lh), tab_h = std::max(12, lh);
  if (tabs) y += tab_h;
  L.times_y = y + f.ascender();
  y += lh + L.pad;
  const int b = lh + 14;
  L.buttons_y = y;
  int x = cx + L.pad;
  const int gap = 6;
  for (SDL_Rect* r : {&L.back, &L.toggle, &L.forward, &L.stop}) {
    *r = {x, y, r == &L.toggle ? b + b / 2 : b, b};
    x += r->w + gap;
  }
  L.stop.x += 6;  // a little apart from the transport buttons
  L.ab = {L.stop.x + L.stop.w + 12, y,
          std::max(b, const_cast<App&>(app).ui_font.measure("A-B") + 12), b};
  L.loop = {L.ab.x + L.ab.w + 6, y, b, b};
  // Speed: a menu button wide enough for "1.75×" and its mark.
  L.speed = {L.loop.x + L.loop.w + 6, y,
             const_cast<App&>(app).ui_font.measure(xanatoo::media_speed_label(175)) + 26, b};
  // Quality: only when this video has more than one picture file.
  if (media && app.audio.sources.size() > 1) {
    L.quality = {L.speed.x + L.speed.w + 6, y,
                 const_cast<App&>(app).ui_font.measure("1080p MP4") + 26, b};
  }
  const int vx = (L.quality.w > 0 ? L.quality.x + L.quality.w : L.speed.x + L.speed.w) + 2 * L.pad;
  L.volume_label_x = vx;
  const int label_w = lh * 2;
  int row_end = cx + cw - L.pad;
  if (media && app.audio.video_w > 0) {
    L.full = {row_end - b, y, b, b};
    row_end = L.full.x - L.pad;
  }
  const int vw = std::min(160, row_end - (vx + label_w));
  L.volume = {vx + label_w, y + (b - bar_h) / 2, std::max(0, vw), bar_h};
  L.controls_h = y + b + L.pad - cy;
  if (tabs) {
    auto tab = [&](double t) {
      const int x = L.seek.x + static_cast<int>(std::lround(
                                   L.seek.w * std::clamp(t / a.duration, 0.0, 1.0)));
      return SDL_Rect{x - tab_w / 2, L.seek.y + L.seek.h + 4, tab_w, tab_h - 2};
    };
    L.mark_a = tab(a.ab_a);
    L.mark_b = tab(a.ab_b);
  }
  if (media && !app.audio.file_mark.empty() && app.audio.state != AudioState::Idle) {
    const int rw = std::max(8, lh / 2), rh = std::max(12, lh * 4 / 5);
    L.file_mark = {cx + cw - L.pad - rw, L.title_y - f.ascender() + (lh - rh) / 2, rw, rh};
  }
  // A video takes the room above the controls, which move down; fullscreen
  // it takes the whole window and the controls lie over its bottom.
  if ((media && app.audio.video_w > 0) || fs) {
    const int vh = std::max(0, ch - L.controls_h);
    L.video = {cx, cy, cw, fs ? ch : vh};
    if (fs) L.controls = {cx, cy + vh, cw, ch - vh};
    for (SDL_Rect* r :
         {&L.seek, &L.back, &L.toggle, &L.forward, &L.stop, &L.ab, &L.loop, &L.speed, &L.quality, &L.volume,
          &L.full, &L.file_mark, &L.mark_a, &L.mark_b})
      r->y += vh;
    L.title_y += vh;
    L.info_y += vh;
    L.times_y += vh;
    L.buttons_y += vh;
  }
  // Controls hidden: the picture takes the whole panel, nothing else is there.
  if (media && media_bare(app)) {
    MediaLayout bare;
    bare.client = L.client;
    bare.video = L.client;
    bare.pad = L.pad;
    return bare;
  }
  return L;
}

bool inside(const SDL_Rect& r, int x, int y) {
  return r.w > 0 && x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

// Fullscreen: whether the controls are showing (pointer moved lately, not
// playing, a drag, or the pointer on them).
bool controls_shown(const App& app, const MediaLayout& L) {
  if (!app.media_full.on) return true;
  const AudioPlayer& a = app.audio;
  return a.state != AudioState::Playing || a.drag != AudioPlayer::Drag::None ||
         now_s() - app.media_full.moved_at < kControlsLinger ||
         inside(L.controls, static_cast<int>(app.mouse_x), static_cast<int>(app.mouse_y));
}

MediaPart media_part_at(const App& app, const MediaLayout& L, int x, int y) {
  const bool fs = !L.speech && app.media_full.on;
  const auto& window = L.speech ? app.speech_win : app.media_win;
  const bool open = L.speech ? app.speech_panel_open : app.media_panel_open;
  if (!inside(L.client, x, y) || (!fs && (!open || float_shaded(window))))
    return MediaPart::None;
  if (!L.speech && ((fs && !controls_shown(app, L)) || media_bare(app)))
    return MediaPart::Video;
  // Bars take a few pixels more height: they are thin.
  auto grow = [](SDL_Rect r) { return SDL_Rect{r.x - 2, r.y - 6, r.w + 4, r.h + 12}; };
  if (inside(L.speech_follow, x, y)) return MediaPart::SpeechFollow;
  if (inside(L.speech_rate, x, y)) return MediaPart::SpeechRate;
  if (inside(L.speech_voice, x, y)) return MediaPart::SpeechVoice;
  if (inside(L.full, x, y)) return MediaPart::Fullscreen;
  if (inside(L.back, x, y)) return MediaPart::Back;
  if (inside(L.toggle, x, y)) return MediaPart::Toggle;
  if (inside(L.forward, x, y)) return MediaPart::Forward;
  if (inside(L.stop, x, y)) return MediaPart::Stop;
  if (inside(L.ab, x, y)) return MediaPart::AB;
  if (inside(L.loop, x, y)) return MediaPart::Loop;
  if (inside(L.speed, x, y)) return MediaPart::Speed;
  if (inside(L.quality, x, y)) return MediaPart::Quality;
  if (inside(L.file_mark, x, y)) return MediaPart::FileMark;
  // The marker tabs before the bar (its grown rect reaches them); when they
  // overlap, the one whose centre is nearer.
  {
    const bool in_a = inside(L.mark_a, x, y), in_b = inside(L.mark_b, x, y);
    if (in_a && in_b)
      return std::abs(x - (L.mark_a.x + L.mark_a.w / 2)) <
                     std::abs(x - (L.mark_b.x + L.mark_b.w / 2))
                 ? MediaPart::MarkA
                 : MediaPart::MarkB;
    if (in_a) return MediaPart::MarkA;
    if (in_b) return MediaPart::MarkB;
  }
  if (inside(grow(L.seek), x, y)) return MediaPart::Seek;
  if (L.volume.w > 0 && inside(grow(L.volume), x, y)) return MediaPart::Volume;
  if (inside(L.video, x, y) && !inside(L.controls, x, y)) return MediaPart::Video;
  return MediaPart::None;
}

double frac_in(const SDL_Rect& r, int x) {
  return std::clamp(static_cast<double>(x - r.x) / std::max(1, r.w), 0.0, 1.0);
}

// Bookmarks are shown and placed only once the length is known.
bool seekable(const AudioPlayer& a) {
  return a.duration > 0 && a.state != AudioState::Loading && a.state != AudioState::Failed &&
         a.state != AudioState::Idle;
}

// x of position `t` on the seek bar.
int seek_x(const SDL_Rect& bar, double t, double duration) {
  return bar.x + static_cast<int>(std::lround(bar.w * std::clamp(t / duration, 0.0, 1.0)));
}

// The position bookmark drawn nearest to x, within a few pixels.
const AudioPlayer::Mark* mark_near(const AudioPlayer& a, const SDL_Rect& bar, int x) {
  if (!seekable(a)) return nullptr;
  const AudioPlayer::Mark* best = nullptr;
  int best_d = 5;
  for (const AudioPlayer::Mark& m : a.marks)
    if (const int d = std::abs(seek_x(bar, m.t, a.duration) - x); d < best_d) {
      best_d = d;
      best = &m;
    }
  return best;
}

// The shortest bookmarked section (`#t=a,b`) over x on the seek bar.
const AudioPlayer::Mark* section_at(const AudioPlayer& a, const SDL_Rect& bar, int x) {
  if (!seekable(a)) return nullptr;
  const AudioPlayer::Mark* best = nullptr;
  for (const AudioPlayer::Mark& m : a.marks)
    if (m.end > m.t && x >= seek_x(bar, m.t, a.duration) - 2 &&
        x <= seek_x(bar, m.end, a.duration) + 2 && (!best || m.end - m.t < best->end - best->t))
      best = &m;
  return best;
}

// Sets the A–B markers to a section (on).
void set_section(AudioPlayer& a, double from, double to) {
  if (a.duration > 0) to = std::min(to, a.duration);
  from = std::max(0.0, from);
  if (to - from < kMinSection) to = from + kMinSection;
  a.ab = true;
  a.ab_a = from;
  a.ab_b = to;
  a.at_b = false;
}

// "0:10–0:20".
std::string section_text(double from, double to) {
  return xanatoo::format_audio_time(from) + "\xE2\x80\x93" + xanatoo::format_audio_time(to);
}

// A bookmark ribbon (as in the document margin): body, notch at the foot.
void ribbon(App& app, const SDL_Rect& r, xanatoo::Rgba c, Uint8 alpha) {
  SDL_SetRenderDrawBlendMode(app.sdl, SDL_BLENDMODE_BLEND);
  SDL_SetRenderDrawColor(app.sdl, c.r, c.g, c.b, alpha);
  const int notch = std::max(3, r.w / 2);
  const SDL_Rect body{r.x, r.y, r.w, r.h - notch};
  xanatoo::sdl::fill_rect(app.sdl, &body);
  for (int k = 0; k < notch; ++k) {
    const int yy = r.y + r.h - notch + k;
    const int leg = std::max(1, r.w / 2 - k);
    xanatoo::sdl::draw_line(app.sdl, r.x, yy, r.x + leg - 1, yy);
    xanatoo::sdl::draw_line(app.sdl, r.x + r.w - leg, yy, r.x + r.w - 1, yy);
  }
}

// Finds this file's bookmarks again when they or the file change.
void update_media_marks(App& app) {
  AudioPlayer& a = app.audio;
  if (a.marks_valid && a.marks_gen == app.bookmarks_gen && a.marks_url == a.url) return;
  a.marks_valid = true;
  a.marks_gen = app.bookmarks_gen;
  a.marks_url = a.url;
  a.marks.clear();
  a.file_mark.clear();
  if (a.url.empty()) return;
  const std::string self = canonical_address(a.url);
  for (const xanatoo::Bookmark& b : app.bookmarks) {
    const xanatoo::MediaAddress m = xanatoo::split_media_address(b.address);
    if (!xanatoo::is_playable_url(m.base) || canonical_address(m.base) != self) continue;
    if (m.start)
      a.marks.push_back({*m.start, m.end ? *m.end : -1.0, b.address});
    else if (a.file_mark.empty())
      a.file_mark = b.address;
  }
  std::sort(a.marks.begin(), a.marks.end(),
            [](const AudioPlayer::Mark& x, const AudioPlayer::Mark& y) { return x.t < y.t; });
}

void draw_speech_button(App& app, const SDL_Rect& r, std::string_view text, bool hot,
                        bool pressed = false, bool menu = false) {
  namespace th = xanatoo::theme;
  if (r.w <= 0) return;
  const auto& p = th::palette();
  th::fill(app.sdl, r, pressed ? p.accent_soft : hot ? p.face_light : p.face);
  th::bevel(app.sdl, r, pressed ? th::Bevel::Sunken : th::Bevel::Raised);
  auto& font = app.ui_font;
  const int right = menu ? 16 : 6;
  const auto label = fit_text(font, std::string(text), std::max(0, r.w - 6 - right));
  const int lw = font.measure(label);
  const int tx = menu ? r.x + 6 : r.x + std::max(6, (r.w - lw) / 2);
  app.renderer.draw_text(font, static_cast<float>(tx),
                         static_cast<float>(r.y + (r.h - font.line_height()) / 2 +
                                            font.ascender()),
                         label, p.text.r, p.text.g, p.text.b);
  // A downward mark so Speed and Voice read as menus.
  if (menu && r.w >= 22) {
    const int s = std::max(6, std::min(9, r.h / 3));
    const int h = std::max(3, s / 2);
    const int x0 = r.x + r.w - 6 - s;
    const int y0 = r.y + (r.h - h) / 2;
    for (int i = 0; i < h; ++i) {
      const int inset = h > 1 ? i * (s / 2) / (h - 1) : 0;
      th::hline(app.sdl, x0 + inset, x0 + s - inset, y0 + i, p.text);
    }
  }
}

// A triangle pointing right (dir = 1) or left (-1), `s` high, from x0.
void triangle(App& app, int x0, int y0, int s, int dir, xanatoo::theme::Rgb ink) {
  const int len = s * 9 / 10;
  for (int y = 0; y < s; ++y) {
    const int half = std::min(y, s - 1 - y);
    const int w = std::max(1, half * 2 * len / s);
    if (dir > 0)
      xanatoo::theme::hline(app.sdl, x0, x0 + w, y0 + y, ink);
    else
      xanatoo::theme::hline(app.sdl, x0 + len - w, x0 + len, y0 + y, ink);
  }
}

// `playing`: the toggle shows pause; A–B and Loop are pressed in (on); the
// fullscreen button shows corners pointing in (back to the panel).
void draw_button(App& app, const SDL_Rect& r, MediaPart part, bool hot, bool enabled,
                 bool playing) {
  namespace th = xanatoo::theme;
  const th::Palette& p = th::palette();
  const bool down = playing && (part == MediaPart::AB || part == MediaPart::Loop);
  th::fill(app.sdl, r, down ? p.accent_soft : hot && enabled ? p.face_light : p.face);
  th::bevel(app.sdl, r, down ? th::Bevel::Sunken : th::Bevel::Raised);
  const th::Rgb ink = enabled ? p.text : p.text_dim;
  const int s = std::max(6, r.h * 2 / 5);
  const int cx = r.x + r.w / 2, y0 = r.y + (r.h - s) / 2;
  switch (part) {
    case MediaPart::Stop:
      th::fill(app.sdl, {cx - s / 2, y0, s, s}, ink);
      break;
    case MediaPart::Toggle:
      if (playing) {
        const int bw = std::max(2, s / 3);
        th::fill(app.sdl, {cx - s / 2, y0, bw, s}, ink);
        th::fill(app.sdl, {cx + s / 2 - bw, y0, bw, s}, ink);
      } else {
        triangle(app, cx - s * 2 / 5, y0, s, 1, ink);
      }
      break;
    case MediaPart::Back:
      triangle(app, cx - s * 9 / 10, y0, s, -1, ink);
      triangle(app, cx, y0, s, -1, ink);
      break;
    case MediaPart::Forward:
      triangle(app, cx - s * 9 / 10, y0, s, 1, ink);
      triangle(app, cx, y0, s, 1, ink);
      break;
    case MediaPart::AB: {
      xanatoo::Font& f = app.ui_font;
      const std::string label = "A-B";
      app.renderer.draw_text(f, static_cast<float>(cx - f.measure(label) / 2),
                             static_cast<float>(r.y + (r.h - f.line_height()) / 2 + f.ascender()),
                             label, ink.r, ink.g, ink.b);
      break;
    }
    case MediaPart::Loop: {
      // A closed loop of two strokes with a gap top right, an arrow into it.
      const int lw = s * 2, lh = s, t = std::max(2, s / 6);
      const int x0 = cx - lw / 2, y1 = y0, x1 = x0 + lw, y2 = y1 + lh;
      const int gap = x0 + lw / 2;
      th::fill(app.sdl, {x0, y1, gap - x0, t}, ink);
      th::fill(app.sdl, {x1 - t, y1 + t + 1, t, y2 - y1 - t - 1}, ink);
      th::fill(app.sdl, {x0, y2 - t, lw, t}, ink);
      th::fill(app.sdl, {x0, y1, t, lh}, ink);
      const int ah = std::max(7, s * 2 / 3);
      triangle(app, gap, y1 + t / 2 - ah / 2, ah, 1, ink);
      break;
    }
    case MediaPart::Fullscreen: {
      // Four corners of a frame, pointing out (enter) or in (leave).
      // Pointing in, the arms are shorter: the corners keep apart.
      const int fw = s * 3 / 2, fh = s, t = std::max(2, s / 6);
      const int arm = playing ? std::max(3, fh * 3 / 8) : std::max(3, s / 2);
      const int x0 = cx - fw / 2, x1 = x0 + fw;
      for (int corner = 0; corner < 4; ++corner) {
        const bool right = corner & 1, bottom = corner & 2;
        // Out: the corner at the frame's corner, arms along its edges. In:
        // the corner pulled to the middle, arms reaching back outwards.
        int px = right ? x1 - t : x0, py = bottom ? y0 + fh - t : y0;
        int hx = right ? x1 - arm : x0, vy = bottom ? y0 + fh - arm : y0;
        if (playing) {
          px = right ? x1 - arm : x0 + arm - t;
          py = bottom ? y0 + fh - arm : y0 + arm - t;
          hx = right ? px : x0;
          vy = bottom ? py : y0;
        }
        th::fill(app.sdl, {hx, py, arm, t}, ink);
        th::fill(app.sdl, {px, vy, t, arm}, ink);
      }
      break;
    }
    default: break;
  }
}

// A marker's tab under the seek bar: a raised flag with its letter.
void draw_marker_tab(App& app, const SDL_Rect& r, const char* letter, bool hot) {
  namespace th = xanatoo::theme;
  const th::Palette& p = th::palette();
  th::fill(app.sdl, r, hot ? p.accent_soft : p.face_light);
  th::bevel(app.sdl, r, th::Bevel::Raised);
  xanatoo::Font& f = app.ui_font_bold;
  app.renderer.draw_text(f, static_cast<float>(r.x + (r.w - f.measure(letter)) / 2 + 1),
                         static_cast<float>(r.y + (r.h - f.line_height()) / 2 + f.ascender()),
                         letter, p.text.r, p.text.g, p.text.b);
}

// The raised knob of a bar at `frac`.
void draw_knob(App& app, const SDL_Rect& r, double frac) {
  namespace th = xanatoo::theme;
  const int w = static_cast<int>(std::lround(r.w * std::clamp(frac, 0.0, 1.0)));
  const int kw = std::max(6, r.h * 2 / 3);
  const SDL_Rect k{std::clamp(r.x + w - kw / 2, r.x - kw / 2, r.x + r.w - kw / 2), r.y - 3, kw,
                   r.h + 6};
  th::fill(app.sdl, k, th::palette().face_light);
  th::bevel(app.sdl, k, th::Bevel::Raised);
}

// A sunken trough filled to `frac`, with a knob at the end when `knob`.
// `loaded` (0..1): how much of the file is here, shaded behind the fill.
void draw_bar(App& app, const SDL_Rect& r, double frac, xanatoo::theme::Rgb fillc, bool knob,
              double loaded = 0) {
  namespace th = xanatoo::theme;
  const th::Palette& p = th::palette();
  th::fill(app.sdl, r, p.field);
  if (const int lw = static_cast<int>(std::lround(r.w * std::clamp(loaded, 0.0, 1.0))); lw > 0)
    th::fill(app.sdl, {r.x, r.y, lw, r.h}, p.face_dark);
  const int w = static_cast<int>(std::lround(r.w * std::clamp(frac, 0.0, 1.0)));
  if (w > 0) th::fill(app.sdl, {r.x, r.y, w, r.h}, fillc);
  th::bevel(app.sdl, r, th::Bevel::Sunken);
  if (knob) draw_knob(app, r, frac);
}

void apply_drag(App& app, int x) {
  AudioPlayer& a = app.audio;
  const MediaLayout L = media_layout(app);
  if (a.drag == AudioPlayer::Drag::Seek && a.duration > 0)
    audio_seek(app, frac_in(L.seek, x) * a.duration);
  else if (a.drag == AudioPlayer::Drag::Volume)
    audio_set_volume(app, static_cast<float>(frac_in(L.volume, x)));
  else if (a.drag == AudioPlayer::Drag::MarkA && a.ab && a.duration > 0)
    a.ab_a = std::clamp(frac_in(L.seek, x) * a.duration, 0.0, std::max(0.0, a.ab_b - kMinSection));
  else if (a.drag == AudioPlayer::Drag::MarkB && a.ab && a.duration > 0) {
    a.ab_b = std::clamp(frac_in(L.seek, x) * a.duration, a.ab_a + kMinSection,
                        std::max(a.ab_a + kMinSection, a.duration));
    // Moved behind the playing position: the section ends there now.
    if (audio_position(app) > a.ab_b) a.last_pos = a.ab_b - 0.001;
  }
  a.drag_x = x;
}

size_t utf8_len(unsigned char c) {
  if (c >= 0xf0) return 4;
  if (c >= 0xe0) return 3;
  if (c >= 0xc0) return 2;
  return 1;
}

size_t utf8_chars(std::string_view text) {
  size_t n = 0;
  for (size_t i = 0; i < text.size(); ++n) {
    i += std::min(utf8_len(static_cast<unsigned char>(text[i])), text.size() - i);
  }
  return n;
}

size_t utf8_prefix_bytes(std::string_view text, size_t chars) {
  size_t i = 0;
  while (chars > 0 && i < text.size()) {
    i += std::min(utf8_len(static_cast<unsigned char>(text[i])), text.size() - i);
    --chars;
  }
  return i;
}

// Washes behind one row of the reading card: the still-to-be-read part in
// the sentence colour, the spoken prefix in a deeper shade. `take` is how
// many code points of `text` the clip has already passed.
void draw_speech_mark(App& app, xanatoo::Font& font, int x, int baseline,
                      std::string_view text, size_t take) {
  namespace th = xanatoo::theme;
  if (text.empty()) return;
  const int top = baseline - font.ascender();
  const int h = std::max(1, font.line_height());
  const auto pending = app.style.find_current;
  const auto read = speech_read_color(pending);
  const size_t n = utf8_chars(text);
  take = std::min(take, n);
  const int prefix = take == 0 ? 0
                               : font.measure(std::string(text.substr(0, utf8_prefix_bytes(text, take))));
  const int full = font.measure(std::string(text));
  if (take < n && full > prefix) {
    th::fill(app.sdl, {x + prefix, top, full - prefix, h},
             th::rgb(pending.r, pending.g, pending.b), pending.a);
  }
  if (prefix > 0) {
    th::fill(app.sdl, {x, top, prefix, h}, th::rgb(read.r, read.g, read.b), read.a);
  }
}

std::string collapse_ws(std::string_view in) {
  std::string out;
  bool space = false;
  for (size_t i = 0; i < in.size();) {
    size_t len = utf8_len(static_cast<unsigned char>(in[i]));
    if (i + len > in.size()) len = 1;
    const std::string_view cp = in.substr(i, len);
    const bool ws = cp == " " || cp == "\t" || cp == "\n" || cp == "\r" || cp == "\u00a0";
    if (ws) {
      space = !out.empty();
    } else {
      if (space) out.push_back(' ');
      out.append(cp);
      space = false;
    }
    i += len;
  }
  return out;
}

// At most `lines` rows that fit `max_w`. The last row is ellipsized.
std::vector<std::string> wrap_lines(xanatoo::Font& font, const std::string& text, int max_w,
                                    int lines) {
  std::vector<std::string> out;
  if (lines < 1 || max_w <= 0) return out;
  std::string rest = collapse_ws(text);
  for (int n = 0; n < lines && !rest.empty(); ++n) {
    if (n + 1 == lines || font.measure(rest) <= max_w) {
      out.push_back(fit_text(font, rest, max_w));
      break;
    }
    int used = 0;
    int last_space = -1;
    int width = 0;
    for (size_t i = 0; i < rest.size();) {
      const size_t len = std::min(utf8_len(static_cast<unsigned char>(rest[i])), rest.size() - i);
      const int cw = font.measure(rest.substr(i, len));
      if (width + cw > max_w) break;
      if (rest[i] == ' ') last_space = static_cast<int>(i);
      width += cw;
      used = static_cast<int>(i + len);
      i += len;
    }
    const int cut = last_space > 0 ? last_space : used;
    if (cut <= 0) {
      out.push_back(fit_text(font, rest, max_w));
      break;
    }
    std::string line = rest.substr(0, static_cast<size_t>(cut));
    while (!line.empty() && line.back() == ' ') line.pop_back();
    out.push_back(std::move(line));
    size_t next = static_cast<size_t>(cut);
    while (next < rest.size() && rest[next] == ' ') ++next;
    rest.erase(0, next);
  }
  return out;
}

// Sunken reading card. `marked` paints the speech-highlight stripe; an idle
// card uses the dim ink so it does not look like a sentence is selected.
void draw_speech_well(App& app, const SDL_Rect& r, int lines, const std::string& primary,
                      const std::string& secondary, bool marked, double spoken) {
  namespace th = xanatoo::theme;
  if (r.h <= 0 || r.w <= 0) return;
  const auto& p = th::palette();
  th::fill(app.sdl, r, p.field);
  th::bevel(app.sdl, r, th::Bevel::Sunken);
  const int inset = 3;
  const auto& mark = app.style.find_current;
  const th::Rgb stripe = marked ? th::rgb(mark.r, mark.g, mark.b) : p.text_dim;
  th::fill(app.sdl, {r.x + inset, r.y + inset, 3, std::max(1, r.h - 2 * inset)}, stripe);
  const int tx = r.x + inset + 9;
  const int tw = std::max(0, r.x + r.w - inset - 4 - tx);
  auto& font = app.ui_font;
  const int lh = std::max(1, font.line_height());
  const int n = std::max(1, lines);
  struct Row {
    std::string text;
    th::Rgb ink;
  };
  std::vector<Row> rows;
  if (secondary.empty()) {
    for (auto& line : wrap_lines(font, primary, tw, n))
      rows.push_back({std::move(line), p.text});
  } else {
    rows.push_back({fit_text(font, primary, tw), p.text});
    for (auto& line : wrap_lines(font, secondary, tw, std::max(1, n - 1)))
      rows.push_back({std::move(line), p.text_dim});
    if (static_cast<int>(rows.size()) > n) rows.resize(static_cast<size_t>(n));
  }
  const int block = static_cast<int>(rows.size()) * lh;
  int baseline = r.y + std::max(2, (r.h - block) / 2) + font.ascender();
  size_t budget = 0;
  if (marked && spoken > 0) {
    size_t total = 0;
    for (const Row& row : rows) total += utf8_chars(row.text);
    budget = spoken >= 1 ? total : static_cast<size_t>(spoken * static_cast<double>(total));
  }
  for (const Row& row : rows) {
    const size_t n = utf8_chars(row.text);
    const size_t take = std::min(budget, n);
    budget -= take;
    if (marked && spoken > 0)
      draw_speech_mark(app, font, tx, baseline, row.text, take);
    app.renderer.draw_text(font, static_cast<float>(tx), static_cast<float>(baseline), row.text,
                           row.ink.r, row.ink.g, row.ink.b);
    baseline += lh;
  }
}

// Body, a cone opening to the right, and one sound arc. The transport
// triangles point the other way, so this must not read as another Play.
void draw_speaker(App& app, const SDL_Rect& slot, xanatoo::theme::Rgb ink) {
  namespace th = xanatoo::theme;
  if (slot.w < 8 || slot.h < 8) return;
  const int s = std::min(slot.w, slot.h);
  const int x = slot.x + (slot.w - s) / 2;
  const int y = slot.y + (slot.h - s) / 2;
  const int body_w = std::max(2, s / 5);
  const int body_h = std::max(4, s * 2 / 5);
  const int body_x = x + std::max(1, s / 8);
  th::fill(app.sdl, {body_x, y + (s - body_h) / 2, body_w, body_h}, ink);
  const int cone_w = std::max(3, s * 5 / 16);
  const int mouth = std::min(s - 2, std::max(body_h + 2, s * 7 / 10));
  const int cone_x = body_x + body_w;
  for (int i = 0; i < cone_w; ++i) {
    const int h = body_h + (mouth - body_h) * (i + 1) / cone_w;
    th::fill(app.sdl, {cone_x + i, y + (s - h) / 2, 1, std::max(1, h)}, ink);
  }
  const int ax = cone_x + cone_w + std::max(1, s / 10);
  const int arc_h = std::max(3, mouth * 2 / 3);
  if (ax >= x + s) return;
  const int top = y + (s - arc_h) / 2;
  for (int i = 0; i < arc_h; ++i) {
    const int dist = std::abs(i - arc_h / 2);
    const int inset = arc_h > 1 ? dist * 2 / arc_h : 0;
    const int px = ax + std::max(0, 1 - inset);
    if (px < x + s) th::fill(app.sdl, {px, top + i, 1, 1}, ink);
  }
}

// "▶ Play (1080p MP4)" → "1080p MP4".
std::string source_label(std::string_view text) {
  while (!text.empty() && (text.front() == ' ' || text.front() == '\t')) text.remove_prefix(1);
  if (xanatoo::starts_with(text, "\xE2\x96\xB6")) {
    text.remove_prefix(3);
    while (!text.empty() && text.front() == ' ') text.remove_prefix(1);
  }
  if (xanatoo::starts_with(text, "Play")) {
    text.remove_prefix(4);
    while (!text.empty() && text.front() == ' ') text.remove_prefix(1);
    if (!text.empty() && text.front() == '(' && text.back() == ')') {
      text.remove_prefix(1);
      text.remove_suffix(1);
    }
  }
  while (!text.empty() && text.front() == ' ') text.remove_prefix(1);
  return text.empty() ? std::string("Video") : std::string(text);
}

int label_height(std::string_view text) {
  for (size_t i = 0; i < text.size(); ++i) {
    if (!std::isdigit(static_cast<unsigned char>(text[i]))) continue;
    size_t j = i;
    while (j < text.size() && std::isdigit(static_cast<unsigned char>(text[j]))) ++j;
    if (j < text.size() && text[j] == 'p' && j - i >= 3 && j - i <= 4)
      return std::atoi(std::string(text.substr(i, j - i)).c_str());
    i = j;
  }
  return 0;
}

// Other picture links in the same paragraph as `url` (a video page that
// lists several resolutions). Fewer than two: the player has nothing to pick.
std::vector<AudioPlayer::Source> gather_sources(App& app, const std::string& url) {
  std::vector<AudioPlayer::Source> found;
  auto take = [&](const xanatoo::Document& doc) {
    for (const xanatoo::Node& node : doc.nodes) {
      bool hit = false;
      for (const xanatoo::InlineSpan& sp : node.spans)
        if (xanatoo::split_media_address(sp.href).base == url) hit = true;
      if (!hit) continue;
      for (const xanatoo::InlineSpan& sp : node.spans) {
        const std::string base = xanatoo::split_media_address(sp.href).base;
        if (!xanatoo::is_video_url(base) && !xanatoo::is_stream_playlist_url(base)) continue;
        if (!xanatoo::is_playable_url(base)) continue;
        bool dup = false;
        for (const AudioPlayer::Source& s : found)
          if (s.url == base) dup = true;
        if (dup) continue;
        AudioPlayer::Source s;
        s.url = base;
        s.label = source_label(sp.text);
        s.height = label_height(s.label);
        if (s.height <= 0) s.height = label_height(sp.text);
        found.push_back(std::move(s));
      }
      return true;
    }
    return false;
  };
  for (Pane& p : app.panes) {
    if (p.buf == kNoBuffer) continue;
    if (take(doc_of(app, p))) break;
  }
  if (found.size() < 2) found.clear();
  return found;
}

}  // namespace

bool play_audio(App& app, const std::string& address, std::string_view mime,
                std::string_view name) {
  // `#t=30` (Media Fragments): where to start; the rest is the file.
  const xanatoo::MediaAddress split = xanatoo::split_media_address(address);
  const std::string& url_in = split.base;
  std::string url = url_in;
  if (xanatoo::is_file_url(url)) {
    url = xanatoo::file_url_path(url);
    if (url.empty()) {
      flash_status(app, "Not a local file URL: " + url_in);
      return false;
    }
  }
  if (xanatoo::is_data_address(url)) {
    url = xanatoo::data_address_path(url);
    if (url.empty()) {
      flash_status(app, "Bundled media unavailable: " + url_in);
      return false;
    }
  }
  AudioPlayer& a = app.audio;
  std::vector<AudioPlayer::Source> kept_sources = a.sources;
  int kept_index = a.source_index;
  const bool kept_auto = a.auto_quality;
  uint32_t kept_seen = a.sources_seen;
  bool same_set = false;
  for (int i = 0; i < static_cast<int>(kept_sources.size()); ++i) {
    if (kept_sources[i].url == url) {
      same_set = true;
      kept_index = i;
      break;
    }
  }
  double resume = -1;
  if (same_set && !split.start && have_media(a) && a.state != AudioState::Failed &&
      a.state != AudioState::Loading)
    resume = audio_position(app);
  // The file in the player already: only go to the position (no reload).
  if (split.start && a.url == url && have_media(a) && a.state != AudioState::Failed) {
    if (a.visit) xanatoo::store_visit_leave(a.visit, xanatoo::now_epoch_ms());
    a.visit = 0;
    if (split.end) set_section(a, *split.start, *split.end);
    audio_seek(app, *split.start);
    if (a.state != AudioState::Playing) audio_toggle(app);
    app.media_panel_open = true;
    flash_status(app, a.title + " at " + xanatoo::format_audio_time(*split.start));
    return true;
  }
  if (split.start && a.url == url && a.state == AudioState::Loading) {
    a.start_at = *split.start;  // still opening: start there
    if (split.end) set_section(a, *split.start, *split.end);
    return true;
  }
  audio_stop(app);
  a.url = url;
  a.mime = mime;
  if (split.start) a.start_at = *split.start;
  // `#t=a,b`: a section, played from A to B (Media Fragments).
  if (split.end) set_section(a, *split.start, *split.end);
  a.title = name.empty() ? xanatoo::audio_name_of(url) : std::string(name);
  // No start given: where the reading trail says it stopped last time.
  if (!split.start && app.speech.sentences.empty())
    if (const std::optional<double> at = reading_resume_at(app, url)) {
      a.start_at = *at;
      flash_status(app, "Resuming " + a.title + " at " + xanatoo::format_audio_time(*at));
    }
  if (same_set) {
    a.sources = std::move(kept_sources);
    a.source_index = kept_index;
    a.auto_quality = kept_auto;
    a.sources_seen = kept_seen | (kept_index < 32 ? (1u << kept_index) : 0);
    if (resume > 0.5) a.start_at = resume;
  } else {
    a.sources = gather_sources(app, url);
    a.source_index = 0;
    for (int i = 0; i < static_cast<int>(a.sources.size()); ++i)
      if (a.sources[i].url == url) a.source_index = i;
    a.sources_seen = a.source_index < 32 ? (1u << a.source_index) : 0;
  }
  a.quality_pos = -1;
  a.quality_stall = -1;
  a.state = AudioState::Loading;
  const bool backend = xanatoo::media_backend_available();
  if (backend && (xanatoo::is_hls_url(url) ||
                  (mime.empty() ? xanatoo::needs_media_backend(url)
                                : xanatoo::type_needs_media_backend(mime)))) {
#ifdef __EMSCRIPTEN__
    std::string err;
    if (!xanatoo::html_video_open(url, &err)) {
      a.state = AudioState::Failed;
      a.error = err;
      app.media_panel_open = true;
      flash_status(app, "Cannot play " + a.title + ": " + a.error);
      return true;
    }
    a.html = true;
    a.format = "browser";
    xanatoo::html_video_set_volume(a.volume);
    xanatoo::html_video_set_rate(a.speed / 100.0);
    xanatoo::html_video_set_loop(a.loop && !a.ab);
    app.media_panel_open = true;
    flash_status(app, "Opening " + a.title);
    std::cerr << "media: " << a.url << " (HTML video)\n";
    return true;
#else
    xanatoo::MediaOptions options;
    options.hls = xanatoo::is_hls_type(mime);
    options.user_agent = xanatoo::user_agent("video");
#if !defined(__EMSCRIPTEN__)
    // Through the media cache, so what arrived stays (seeks back, replays).
    if (remote(url) && !options.hls && !xanatoo::is_hls_url(url) &&
        xanatoo::media_backend_reads_feeds())
      a.feed = options.feed = start_feed(url, false);
#endif
    a.media = xanatoo::media_start(url, std::move(options));
    app.media_panel_open = true;
    flash_status(app, "Opening " + a.title);
    return true;
#endif
  }
#if !defined(__EMSCRIPTEN__) || defined(__EMSCRIPTEN_PTHREADS__)
  // A remote file of a built-in format plays while it downloads: the
  // download fills a feed, the pipe's worker decodes from it.
  if (remote(url)) {
    auto feed = start_feed(url, true);
    xanatoo::MediaOptions options;
    options.user_agent = xanatoo::user_agent("audio");
    options.open = [url, feed, backend](const xanatoo::MediaOptions& o, std::string* error) {
      // What only a backend streams (Ogg Vorbis / Opus, or the type said
      // MP3 and it is not) goes there, from the address itself.
      xanatoo::FeedWait wait;
      wait.cancel = o.cancel;
      const xanatoo::AudioFormat f = xanatoo::feed_sniff(*feed, wait);
      if (backend && !xanatoo::audio_streamable(f) && !o.cancel->load()) {
        xanatoo::MediaOptions through = o;
        if (xanatoo::media_backend_reads_feeds())
          through.feed = feed;  // on with what arrived
        else
          feed->cancel.store(true);
        return xanatoo::open_media(url, through, error);
      }
      return xanatoo::open_audio_stream(feed, o, error);
    };
    a.feed = feed;
    a.media = xanatoo::media_start(url, std::move(options));
    app.media_panel_open = true;
    flash_status(app, "Opening " + a.title);
    return true;
  }
#endif
  a.load = std::make_shared<AudioLoad>();
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
  run_load(url, *a.load);  // no threads in this build
  a.load->done.store(true, std::memory_order_release);
#else
  // Detached like page fetches: stopping only drops our reference.
  std::thread(
      [url](std::shared_ptr<AudioLoad> load) {
        run_load(url, *load);
        load->done.store(true, std::memory_order_release);
      },
      a.load)
      .detach();
#endif
  app.media_panel_open = true;  // the controls
  flash_status(app, (remote(url) ? "Downloading " : "Playing ") + a.title);
  return true;
}

void audio_pause(App& app, bool paused) {
  AudioPlayer& a = app.audio;
  if (a.play && !xanatoo::sdl::pause_audio_out(a.play->out, paused)) {
    flash_status(app, std::string("No sound device: ") + SDL_GetError());
    paused = true;
    app.speech.playing = false;
  }
  if (a.media) xanatoo::media_set_paused(*a.media, paused, now_s());
#ifdef __EMSCRIPTEN__
  if (a.html) {
    if (paused) xanatoo::html_video_pause();
    else xanatoo::html_video_play();
  }
#endif
  a.state = paused ? AudioState::Paused : AudioState::Playing;
}

void audio_toggle(App& app) {
  AudioPlayer& a = app.audio;
  if (a.state == AudioState::Failed && !a.url.empty()) {
    const int64_t visit = std::exchange(a.visit, 0);  // the same visit
    const std::string mime = a.mime;
    play_audio(app, a.url, mime);  // try again
    app.audio.visit = visit;
    return;
  }
  if (!have_media(a)) return;
  switch (a.state) {
    case AudioState::Playing:
      audio_pause(app, true);
      break;
    case AudioState::Ended:
      audio_seek(app, a.ab ? a.ab_a : 0);
      audio_pause(app, false);
      break;
    case AudioState::Paused:
      if (a.at_b && a.ab) audio_seek(app, a.ab_a);  // the section again
      audio_pause(app, false);
      break;
    default: break;
  }
}

void clear_audio_clip(App& app) {
  close_player(app.audio);
  const float volume = app.audio.volume;
  const bool loop = app.audio.loop;
  const int speed = app.audio.speed;
  const bool auto_quality = app.audio.auto_quality;
  app.audio = {};
  app.audio.volume = volume;
  app.audio.loop = loop;
  app.audio.speed = speed;
  app.audio.auto_quality = auto_quality;
}

void audio_stop(App& app) {
  if (app.speech.prefetched) app.speech.prefetched->cancel.store(true);
  app.speech = {};
  if (app.media_menu.speech_voices) app.media_menu.speech_voices->cancel.store(true);
  app.media_menu = {};
  clear_audio_clip(app);
}

namespace {
// The engine's voices, sorted, without names a menu or setting cannot hold.
std::shared_ptr<SpeechVoiceLoad> start_voice_list() {
  auto load = std::make_shared<SpeechVoiceLoad>();
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
  load->error = "Text to speech is available on Linux and Android";
  load->done.store(true, std::memory_order_release);
#else
  std::thread([load] {
    auto voices = xanatoo::list_speech_voices(load->cancel, load->error,
                                              &load->default_voice);
    std::erase_if(voices, [](const auto& voice) {
      return voice.empty() || voice.find_first_of("\r\n") != std::string::npos;
    });
    std::sort(voices.begin(), voices.end());
    voices.erase(std::unique(voices.begin(), voices.end()), voices.end());
    load->voices = std::move(voices);
    load->done.store(true, std::memory_order_release);
  }).detach();
#endif
  return load;
}

// The voice for sentence `index`: per author from the cast, else (and while
// the voice list is loading) the chosen voice.
bool wants_cast(const App& app, size_t index) {
  const int speaker = app.speech.sentences[index].speaker;
  return sentence_cue(app, index).other_voice ||
         (app.view_settings.speech_author_voices && speaker > 0);
}

std::string sentence_voice(const App& app, size_t index) {
  const auto& settings = app.view_settings;
  const auto& s = app.speech;
  const int speaker = s.sentences[index].speaker;
  const bool heading = sentence_cue(app, index).other_voice;
  const auto& load = app.speech_cast_voices;
  if (!wants_cast(app, index) || !load || !load->done.load(std::memory_order_acquire))
    return settings.speech_voice;
  // With no voice chosen the engine's default stands in for it (its
  // language, never cast to another author), unless the page names a
  // language that voice does not speak.
  std::string chosen = settings.speech_voice;
  if (chosen.empty() && (s.lang.empty() || xanatoo::voice_language(load->default_voice) ==
                                               xanatoo::voice_language(s.lang)))
    chosen = load->default_voice;
  const auto cast = xanatoo::speech_cast(load->voices, chosen, s.lang);
  // Headings take the last voice of the cast, the one authors reach last.
  if (heading) return cast.empty() ? settings.speech_voice : cast.back();
  return xanatoo::cast_voice(speaker, chosen, cast);
}

std::shared_ptr<AudioLoad> begin_speech_load(const std::string& text,
                                             const std::string& voice, int rate,
                                             xanatoo::SpeechCueSound cue) {
  auto load = std::make_shared<AudioLoad>();
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
  (void)text;
  (void)voice;
  (void)rate;
  (void)cue;
  load->error = "Text to speech is available on Linux and Android";
  load->done.store(true, std::memory_order_release);
#else
  std::thread([text, load, voice, rate, cue = std::move(cue)] {
    // The cue's tempo is relative to the reading rate.
    const int speed = std::clamp(rate * cue.rate / 100, 25, 400);
    auto wav = xanatoo::synthesize_speech(text, voice, speed, load->cancel, load->error);
    if (!wav.empty() && !load->cancel.load()) {
      xanatoo::splice_speech_cue(wav, cue);
      load->dec = xanatoo::open_audio(std::move(wav), &load->error);
      if (load->dec && xanatoo::audio_frames(*load->dec) == 0) {
        load->dec.reset();
        load->error = "Speech engine returned an empty clip";
      }
    }
    load->done.store(true, std::memory_order_release);
  }).detach();
#endif
  return load;
}
}  // namespace

void load_speech_clip(App& app) {
  auto& s = app.speech;
  const auto drag = app.audio.drag;
  const int drag_x = app.audio.drag_x;
  clear_audio_clip(app);
  auto& a = app.audio;
  a.drag = drag;
  a.drag_x = drag_x;
  a.state = AudioState::Loading;
  a.title = "Text to Speech";
  s.awaiting_cast = false;
  if (s.prefetched && s.prefetched_index == s.current) {
    a.load = std::move(s.prefetched);
  } else {
    if (s.prefetched) s.prefetched->cancel.store(true);
    s.prefetched.reset();
    // Synthesized now, the first sentence of a reading would take the
    // chosen voice in place of its author's.
    if (speech_cast_pending(app, s.current)) {
      s.awaiting_cast = true;
      return;
    }
    a.load = begin_speech_load(s.sentences[s.current].text, sentence_voice(app, s.current),
                               app.view_settings.speech_rate, sentence_cue(app, s.current));
  }
}

void cancel_speech_load(const std::shared_ptr<AudioLoad>& load) {
  if (load) load->cancel.store(true);
}

void prefetch_speech_clip(App& app) {
  auto& s = app.speech;
  if (s.prefetched || s.current + 1 >= s.sentences.size() ||
      speech_cast_pending(app, s.current + 1))
    return;
  s.prefetched_index = s.current + 1;
  s.prefetched = begin_speech_load(s.sentences[s.prefetched_index].text,
                                  sentence_voice(app, s.prefetched_index),
                                  app.view_settings.speech_rate,
                                  sentence_cue(app, s.prefetched_index));
}

bool speech_cast_pending(const App& app, size_t index) {
  const auto& load = app.speech_cast_voices;
  return index < app.speech.sentences.size() && load &&
         !load->done.load(std::memory_order_acquire) && wants_cast(app, index);
}

void preload_speech_cast(App& app) {
  auto& load = app.speech_cast_voices;
  const auto& settings = app.view_settings;
  const bool authors = settings.speech_author_voices && app.speech.speakers.size() >= 2;
  const bool headings = settings.speech_cues && settings.speech_heading_voice &&
      std::any_of(app.speech.sentences.begin(), app.speech.sentences.end(), [](const auto& s) {
        return s.cue.role == xanatoo::SpeechRole::Heading;
      });
  if (!authors && !headings) return;
  // A failed listing (engine not running yet) is tried again.
  if (load && (!load->done.load(std::memory_order_acquire) || load->error.empty())) return;
  load = start_voice_list();
}

namespace {

void set_speech_volume(App& app, float volume) {
  app.speech_volume = std::clamp(volume, 0.f, 1.f);
  if (!app.speech.sentences.empty() && app.audio.play)
    app.audio.play->gain.store(gain_of(app.speech_volume));
}

}  // namespace

void release_speech_seek(App& app, int x) {
  const bool volume = std::exchange(app.speech_volume_drag, false);
  if (!app.speech_panel_open || float_shaded(app.speech_win)) return;
  const auto layout = media_layout(app, true);
  if (volume) set_speech_volume(app, static_cast<float>(frac_in(layout.volume, x)));
  auto& a = app.audio;
  if (a.drag != AudioPlayer::Drag::Seek || app.speech.sentences.empty()) return;
  a.drag = AudioPlayer::Drag::None;
  speech_seek(app, frac_in(layout.seek, x) * speech_duration(app));
}

void audio_toggle_ab(App& app) {
  AudioPlayer& a = app.audio;
  if (!app.speech.sentences.empty()) return;
  if (a.ab) {
    a.ab = false;
    a.at_b = false;
#ifdef __EMSCRIPTEN__
    if (a.html) xanatoo::html_video_set_loop(a.loop);
#endif
    return;
  }
  if (!seekable(a)) {
    flash_status(app, "A-B markers need a file of known length");
    return;
  }
  const double pos = audio_position(app);
  const double span = std::min(kNewSection, a.duration);
  double from = pos, to = pos + span;
  if (to > a.duration) {
    to = a.duration;
    from = std::max(0.0, to - span);
  }
  set_section(a, from, to);
#ifdef __EMSCRIPTEN__
  if (a.html) xanatoo::html_video_set_loop(false);
#endif
  a.last_pos = pos;
  flash_status(app, "A-B " + section_text(a.ab_a, a.ab_b) + ": drag A and B on the seek bar");
}

void audio_toggle_loop(App& app) {
  if (!app.speech.sentences.empty()) return;
  AudioPlayer& a = app.audio;
  a.loop = !a.loop;
#ifdef __EMSCRIPTEN__
  if (a.html) xanatoo::html_video_set_loop(a.loop && !a.ab);
#endif
  flash_status(app, !a.loop ? std::string("Loop off")
                    : a.ab  ? "Looping the section " + section_text(a.ab_a, a.ab_b)
                            : std::string("Looping the whole file"));
}

void audio_set_volume(App& app, float volume) {
  app.audio.volume = std::clamp(volume, 0.f, 1.f);
  if (app.speech.sentences.empty() && app.audio.play)
    app.audio.play->gain.store(gain_of(app.audio.volume));
#ifdef __EMSCRIPTEN__
  if (app.audio.html) xanatoo::html_video_set_volume(app.audio.volume);
#endif
}

static int next_auto_source(const AudioPlayer& a) {
  if (a.sources.size() < 2 || a.source_index < 0 ||
      a.source_index >= static_cast<int>(a.sources.size()))
    return -1;
  const int cur_h = a.sources[a.source_index].height;
  int same = -1, lower = -1;
  const int n = std::min(static_cast<int>(a.sources.size()), 32);
  for (int i = 0; i < n; ++i) {
    if (a.sources_seen & (1u << i)) continue;
    const int h = a.sources[i].height;
    if (h <= 0) continue;
    if (h == cur_h) {
      if (same < 0) same = i;
    } else if (cur_h <= 0 || h < cur_h) {
      if (lower < 0 || h > a.sources[lower].height) lower = i;
    }
  }
  return same >= 0 ? same : lower;
}

static void play_kept_source(App& app, int index) {
  AudioPlayer& a = app.audio;
  if (index < 0 || index >= static_cast<int>(a.sources.size())) return;
  if (index < 32) a.sources_seen |= 1u << index;
  const std::string url = a.sources[index].url;
  const std::string label = a.sources[index].label.empty() ? url : a.sources[index].label;
  if (a.url == url && have_media(a) && a.state != AudioState::Failed) {
    a.source_index = index;
    flash_status(app, "Quality " + label);
    return;
  }
  play_audio(app, url);
  flash_status(app, "Quality " + label);
}

// Auto: a file that will not open, or five seconds of Playing with the
// position stuck, steps to another file of the same height (the other
// container) and then to the next smaller picture.
static void consider_quality(App& app) {
  AudioPlayer& a = app.audio;
  if (!a.auto_quality || a.sources.size() < 2) return;
  if (a.drag != AudioPlayer::Drag::None) return;
  const int next = next_auto_source(a);
  if (next < 0) return;
  if (a.state == AudioState::Failed) {
    play_kept_source(app, next);
    return;
  }
  if (a.state != AudioState::Playing) {
    a.quality_stall = -1;
    return;
  }
  const double pos = audio_position(app);
  const double now = now_s();
  if (a.quality_pos < 0 || std::abs(pos - a.quality_pos) > 0.3) {
    a.quality_pos = pos;
    a.quality_stall = now;
    return;
  }
  if (a.quality_stall < 0) a.quality_stall = now;
  if (now - a.quality_stall < 5.0) return;
  play_kept_source(app, next);
}

void audio_choose_quality(App& app, std::string_view choice) {
  AudioPlayer& a = app.audio;
  if (a.sources.size() < 2) return;
  if (choice == "auto") {
    a.auto_quality = true;
    int best = 0;
    for (int i = 1; i < static_cast<int>(a.sources.size()); ++i)
      if (a.sources[i].height > a.sources[best].height) best = i;
    a.sources_seen = 0;
    play_kept_source(app, best);
    return;
  }
  int index = 0;
  if (choice.empty()) return;
  for (char c : choice) {
    if (c < '0' || c > '9') return;
    index = index * 10 + (c - '0');
  }
  if (index >= static_cast<int>(a.sources.size())) return;
  a.auto_quality = false;
  play_kept_source(app, index);
}

void audio_set_speed(App& app, int percent) {
  AudioPlayer& a = app.audio;
  a.speed = std::clamp(percent, 25, 400);
  const double tempo = a.speed / 100.0;
  if (a.media) xanatoo::media_set_tempo(*a.media, tempo, now_s());
  if (a.play && app.speech.sentences.empty()) a.play->tempo.store(tempo);
#ifdef __EMSCRIPTEN__
  if (a.html) xanatoo::html_video_set_rate(tempo);
#endif
  flash_status(app, "Speed " + xanatoo::media_speed_label(a.speed) +
                        (a.speed == 100 ? "" : " (same pitch)"));
}

void audio_seek(App& app, double seconds) {
  AudioPlayer& a = app.audio;
  a.at_b = false;
  a.last_pos = seconds;  // a jump past B is not B reached
  a.step_to = -1;
#ifdef __EMSCRIPTEN__
  if (a.html && have_media(a)) {
    xanatoo::html_video_seek(std::max(0.0, seconds));
    if (a.state == AudioState::Ended) a.state = AudioState::Paused;
    return;
  }
#endif
  if (a.media && have_media(a)) {
    xanatoo::media_seek(*a.media, seconds, now_s());
    if (a.play) xanatoo::sdl::flush_audio_out(a.play->out);
    if (a.state == AudioState::Ended) a.state = AudioState::Paused;
    return;
  }
  if (!a.play) return;
  AudioShared& s = *a.play;
  uint64_t frame = static_cast<uint64_t>(std::max(0.0, seconds) * s.rate);
  if (s.frames > 0) frame = std::min(frame, s.frames);
  {
    std::lock_guard lock(s.m);
    if (!xanatoo::audio_seek(*s.dec, frame)) return;
    s.stretch.reset();
    s.pos.store(static_cast<double>(frame));
    s.ended.store(s.frames > 0 && frame >= s.frames);
  }
  xanatoo::sdl::flush_audio_out(s.out);
  if (a.state == AudioState::Ended && !s.ended.load()) a.state = AudioState::Paused;
}

void audio_skip(App& app, double delta) {
  if (have_media(app.audio)) audio_seek(app, audio_position(app) + delta);
}

void audio_step_frame(App& app, int dir) {
  AudioPlayer& a = app.audio;
#ifdef __EMSCRIPTEN__
  if (a.html) {
    if (!have_media(a) || a.video_w <= 0 || !seekable(a)) return;
    if (a.state == AudioState::Playing) audio_toggle(app);
    const double dt = 1.0 / 25;
    const double at = a.step_to >= 0 ? a.step_to : audio_position(app);
    const double want = std::max(0.0, at + (dir > 0 ? dt : -dt));
    if (want >= a.duration) return;
    audio_seek(app, want);
    a.step_to = want;
    return;
  }
#endif
  if (!a.media || !have_media(a) || a.video_w <= 0 || !seekable(a)) return;
  if (a.state == AudioState::Playing) audio_toggle(app);  // pause
  const double dt = a.frame_dt > 0 ? a.frame_dt : 1.0 / 25;
  const double at = a.step_to >= 0 ? a.step_to : a.frame_pts >= 0 ? a.frame_pts : audio_position(app);
  // A seek shows the first picture at or after its target: aim a quarter
  // picture before the one wanted (the worker drops those before it).
  const double want = std::max(0.0, at + (dir > 0 ? dt : -dt));
  if (a.duration > 0 && want >= a.duration) return;
  audio_seek(app, std::max(0.0, want - dt / 4));
  a.step_to = want;
}

double audio_position(const App& app) {
  const AudioPlayer& a = app.audio;
#ifdef __EMSCRIPTEN__
  if (a.html) {
    if (a.state == AudioState::Loading || a.state == AudioState::Failed) return 0;
    const double t = xanatoo::html_video_position();
    return a.duration > 0 ? std::min(t, a.duration) : t;
  }
#endif
  if (a.media) {
    if (!have_media(a)) return 0;
    const double t = xanatoo::media_clock(*a.media, now_s());
    return a.duration > 0 ? std::min(t, a.duration) : t;
  }
  const AudioShared* s = app.audio.play.get();
  if (!s || s->rate <= 0) return 0;
  return s->pos.load(std::memory_order_relaxed) / s->rate;
}

namespace {
// While the A–B markers are on: playing across B goes back to A (loop) or
// pauses there. Only a crossing counts, so a seek past B plays on.
void follow_section(App& app) {
  AudioPlayer& a = app.audio;
  if (a.state != AudioState::Playing) return;
  const double pos = audio_position(app);
  const double last = std::exchange(a.last_pos, pos);
  if (!a.ab || a.drag == AudioPlayer::Drag::Seek || last < 0 || last >= a.ab_b ||
      pos < a.ab_b)
    return;
  if (a.loop) {
    audio_seek(app, a.ab_a);
  } else {
    audio_toggle(app);  // pause
    a.at_b = true;
  }
}
}  // namespace

#ifdef __EMSCRIPTEN__
void place_html_video(App& app, bool visible) {
  AudioPlayer& a = app.audio;
  const bool show = visible && a.video_w > 0 && a.state != AudioState::Failed &&
                    (app.media_full.on ||
                     (app.media_panel_open && !float_shaded(app.media_win)));
  if (!show) {
    xanatoo::html_video_hide();
    return;
  }
  const MediaLayout L = media_layout(app);
  int clip = 0;
  if (app.media_full.on && controls_shown(app, L) && L.controls.h > 0)
    clip = L.controls.h;
  xanatoo::html_video_place(L.video.x, L.video.y, L.video.w, L.video.h, clip);
}

void update_html_video(App& app, bool visible) {
  AudioPlayer& a = app.audio;
  const xanatoo::HtmlVideoStatus st = xanatoo::html_video_status();
  if (st.ready < 0) {
    if (a.state != AudioState::Failed) {
      a.state = AudioState::Failed;
      a.error = st.error.empty() ? "the browser cannot play this file" : st.error;
      flash_status(app, "Cannot play " + a.title + ": " + a.error);
    }
    xanatoo::html_video_hide();
    return;
  }
  a.html_buffered = st.buffered;
  if (a.state == AudioState::Loading && st.ready > 0) {
    a.duration = st.duration;
    a.video_w = st.w;
    a.video_h = st.h;
    if (st.w > 0 && st.h > 0) {
      a.format = "HTML video " + std::to_string(st.w) + "\xC3\x97" + std::to_string(st.h);
      fit_panel_to_video(app);
    } else {
      a.format = "HTML audio";
    }
    if (a.start_at > 0) xanatoo::html_video_seek(a.start_at);
    a.start_at = -1;
    xanatoo::html_video_set_volume(a.volume);
    xanatoo::html_video_set_rate(a.speed / 100.0);
    xanatoo::html_video_set_loop(a.loop && !a.ab);
    xanatoo::html_video_play();
    a.state = AudioState::Playing;
    std::cerr << "media: " << a.url << " (" << a.format << ", "
              << xanatoo::format_audio_time(a.duration) << ", HTML video)\n";
  } else if (st.duration > 0) {
    a.duration = st.duration;
  }
  if (a.state == AudioState::Playing && st.ended) {
    if (a.loop && !a.ab) {
      audio_seek(app, 0);
      xanatoo::html_video_play();
    } else {
      a.state = AudioState::Ended;
    }
  }
  if (have_media(a)) follow_section(app);
  place_html_video(app, visible);
}
#endif

void update_audio(App& app, bool visible) {
  AudioPlayer& a = app.audio;
  // Fullscreen ends with the video: stopped, the panel closed, or a file
  // without pictures in the player (a new one may still be opening).
  if (visible && app.media_full.on &&
      (!app.media_panel_open || a.state == AudioState::Idle ||
       (a.video_w <= 0 && a.state != AudioState::Loading)))
    toggle_media_fullscreen(app);
  if (visible) update_media_marks(app);
  else a.drag = AudioPlayer::Drag::None;
  // Speech scrubs the preview during the drag and starts synthesis on release.
  if (app.speech_volume_drag) {
    if (!visible || app.pointer_away || !app.speech_panel_open || float_shaded(app.speech_win))
      app.speech_volume_drag = false;
    else if (xanatoo::sdl::left_button_down())
      set_speech_volume(app, static_cast<float>(
          frac_in(media_layout(app, true).volume, static_cast<int>(app.mouse_x))));
  }
  if (a.drag == AudioPlayer::Drag::Seek && !app.speech.sentences.empty()) {
    if (app.pointer_away || !app.speech_panel_open || float_shaded(app.speech_win))
      a.drag = AudioPlayer::Drag::None;
    else
      a.drag_x = static_cast<int>(app.mouse_x);
  } else if (a.drag != AudioPlayer::Drag::None) {
    if (!xanatoo::sdl::left_button_down() || (!app.media_panel_open && !app.media_full.on)) {
      a.drag = AudioPlayer::Drag::None;
    } else if (const int x = static_cast<int>(app.mouse_x); x != a.drag_x) {
      apply_drag(app, x);
    }
  }
#ifdef __EMSCRIPTEN__
  if (a.html) {
    update_html_video(app, visible);
    if (visible && app.media_full.on && a.video_w <= 0 && a.state != AudioState::Loading)
      toggle_media_fullscreen(app);
    consider_quality(app);
    return;
  }
#endif
  if (a.load && a.load->done.load(std::memory_order_acquire)) {
    if (a.load->dec) {
      start_playing(app);
    } else {
      a.state = AudioState::Failed;
      a.error = a.load->error;
      a.load.reset();
      flash_status(app, "Cannot play " + a.title + ": " + a.error);
    }
  }
  if (a.media) {
    if (a.state == AudioState::Loading && a.media->opened.load(std::memory_order_acquire))
      start_media(app);
    if (have_media(a)) {
      {
        std::lock_guard lock(a.media->m);  // exact once a stream has all of it
        if (a.media->info.duration > 0) a.duration = a.media->info.duration;
      }
      if (a.video_w > 0) show_frame(app, visible);
      if (a.state == AudioState::Playing && xanatoo::media_finished(*a.media)) {
        bool failed;
        {
          std::lock_guard lock(a.media->m);
          failed = a.media->failed;
        }
        if (!failed && a.loop) {
          audio_seek(app, a.ab ? a.ab_a : 0);  // round again, still playing
        } else {
          if (a.play) xanatoo::sdl::pause_audio_out(a.play->out, true);
          xanatoo::media_set_paused(*a.media, true, now_s());
          std::lock_guard lock(a.media->m);
          if (a.media->failed) {
            if (a.feed) a.feed->cancel.store(true);
            a.state = AudioState::Failed;
            a.error = a.media->error;
          } else {
            a.state = AudioState::Ended;
          }
        }
      }
      follow_section(app);
    }
    consider_quality(app);
    return;
  }
  if (a.play && a.state == AudioState::Playing &&
      a.play->ended.load(std::memory_order_acquire)) {
    if (a.loop && app.speech.sentences.empty()) {
      audio_seek(app, a.ab ? a.ab_a : 0);  // the device keeps running
    } else {
      xanatoo::sdl::pause_audio_out(a.play->out, true);
      a.state = AudioState::Ended;
    }
  }
  if (a.play) follow_section(app);
}

void shutdown_audio(App& app) {
#if defined(__ANDROID__)
  if (app.android_media_active) xanatoo::platform_media_active(false);
  if (!app.android_background && app.media_full.on) toggle_media_fullscreen(app);
#else
  if (app.media_full.on) toggle_media_fullscreen(app);
#endif
  audio_stop(app);
}

void toggle_media_panel(App& app) {
  if (app.media_panel_open) {
    close_media_panel(app);
    return;
  }
  app.media_panel_open = true;
  focus_panel(app, WindowRole::Media);
}

void close_media_panel(App& app) {
  if (float_active(app, app.media_win)) app.key_focus = KeyFocus::Document;
  app.media_panel_open = false;
  if (app.speech.sentences.empty()) audio_stop(app);
}

void toggle_speech_panel(App& app) {
  if (app.speech_panel_open) {
    close_speech_panel(app);
    return;
  }
  app.speech_panel_open = true;
  focus_panel(app, WindowRole::Speech);
}

void close_speech_panel(App& app) {
  if (float_active(app, app.speech_win)) app.key_focus = KeyFocus::Document;
  app.speech_panel_open = false;
  app.speech_volume_drag = false;
  if (app.media_menu.speech_voices) app.media_menu.speech_voices->cancel.store(true);
  if (app.media_menu.speech != MediaMenu::Speech::None) app.media_menu = {};
  if (!app.speech.sentences.empty()) audio_stop(app);
}

void stop_speech(App& app) {
  auto& speech = app.speech;
  if (speech.sentences.empty()) return;
  if (speech.prefetched) speech.prefetched->cancel.store(true);
  speech.prefetched.reset();
  speech.playing = false;
  speech.finished = false;
  speech.fraction = 0;
  clear_audio_clip(app);
}

namespace {
void fit_panel_to_video(App& app) {
  FloatWindow& w = app.media_win;
  const AudioPlayer& a = app.audio;
  if (w.dock != Dock::None || a.video_w <= 0 || a.video_h <= 0 || app.media_full.on) return;
  const MediaLayout L = media_layout(app);
  const int extra_w = w.w - L.client.w, extra_h = w.h - L.client.h;
  // Up to 800 pixels wide, and no lower than the window minus room for the
  // status line: a smaller picture rather than buttons out of reach.
  int vw = std::clamp(a.video_w, 320, 800);
  vw = std::min(vw, app.win_w - extra_w - 40);
  const int room_h = app.win_h - w.y - 48 - L.controls_h - extra_h;
  vw = std::max(160, std::min(vw, room_h * a.video_w / a.video_h));
  const int vh = vw * a.video_h / a.video_w;
  w.w = std::max(w.w, vw + extra_w);
  w.h = vh + L.controls_h + extra_h;
  w.x = std::clamp(w.x, 0, std::max(0, app.win_w - w.w));
  w.y = std::clamp(w.y, 0, std::max(0, app.win_h - 48 - w.h));
}
}  // namespace

namespace {

void open_speech_settings(App& app, MediaMenu::Speech kind, const SDL_Rect& button) {
  auto& menu = app.media_menu;
  if (menu.speech_voices) menu.speech_voices->cancel.store(true);
  menu = {};
  menu.speech = kind;
  if (kind == MediaMenu::Speech::Voice) {
    menu.speech_voices = start_voice_list();
  }
  app.ui.open_media_menu(static_cast<float>(button.x),
                         static_cast<float>(button.y + button.h));
}

void apply_speech_setting(App& app, const MediaMenu& menu, const std::string& action) {
  auto& s = app.speech;
  auto& settings = app.view_settings;
  if (menu.speech == MediaMenu::Speech::Rate) {
    const auto& rates = ViewSettings::kSpeechRates;
    const auto rate = std::find_if(std::begin(rates), std::end(rates),
        [&](int value) { return action == std::to_string(value); });
    if (rate == std::end(rates) || settings.speech_rate == *rate) return;
    settings.speech_rate = *rate;
  } else if (action == "\nauthor_voices") {
    settings.speech_author_voices = !settings.speech_author_voices;
    preload_speech_cast(app);
  } else if (action == "\ncues") {
    settings.speech_cues = !settings.speech_cues;
    retime_speech(app);
    preload_speech_cast(app);
  } else if (action == "\nheading_voice") {
    settings.speech_heading_voice = !settings.speech_heading_voice;
    preload_speech_cast(app);
  } else {
    if (settings.speech_voice == action) return;
    const auto& result = menu.speech_voices;
    if (!action.empty() &&
        (!result || !result->done.load(std::memory_order_acquire) ||
         !std::binary_search(result->voices.begin(), result->voices.end(), action)))
      return;
    settings.speech_voice = action;
  }
  xanatoo::save_view_settings(settings);

  if (s.sentences.empty()) return;

  // The current WAV and the prefetched one were made with the old options.
  if (app.audio.play && app.audio.duration > 0) {
    s.fraction = std::min(0.999, speech_clip_fraction(app, audio_position(app)));
  }
  if (s.prefetched) s.prefetched->cancel.store(true);
  s.prefetched.reset();
  if (s.playing) load_speech_clip(app);
  else clear_audio_clip(app);
}

}  // namespace

void click_media_panel(App& app, int mx, int my) {
  AudioPlayer& a = app.audio;
  const MediaLayout L = media_layout(app);
  const auto part = media_part_at(app, L, mx, my);
  if (!app.speech.sentences.empty() && part != MediaPart::Volume) return;
  switch (part) {
    case MediaPart::None: break;
    case MediaPart::Back: audio_skip(app, -10); break;
    case MediaPart::Forward: audio_skip(app, 30); break;
    case MediaPart::Video: {
      // A double click goes fullscreen / back (and undoes the first
      // click's play / pause).
      const Uint32 now = xanatoo::sdl::ticks();
      Uint32& last = app.media_full.last_video_click;
      audio_toggle(app);
      if (last != 0 && now - last < 400) {
        last = 0;
        toggle_media_fullscreen(app);
      } else {
        last = now;
      }
      break;
    }
    case MediaPart::Toggle: audio_toggle(app); break;
    case MediaPart::Fullscreen: toggle_media_fullscreen(app); break;
    case MediaPart::Stop: audio_stop(app); break;
    case MediaPart::AB: audio_toggle_ab(app); break;
    case MediaPart::Loop: audio_toggle_loop(app); break;
    case MediaPart::Speed:
      app.media_menu = {};
      app.media_menu.speed = true;
      app.ui.open_media_menu(static_cast<float>(L.speed.x),
                             static_cast<float>(L.speed.y + L.speed.h));
      break;
    case MediaPart::Quality:
      app.media_menu = {};
      app.media_menu.quality = true;
      app.ui.open_media_menu(static_cast<float>(L.quality.x),
                             static_cast<float>(L.quality.y + L.quality.h));
      break;
    case MediaPart::MarkA:
    case MediaPart::MarkB:
      a.drag = media_part_at(app, L, mx, my) == MediaPart::MarkA ? AudioPlayer::Drag::MarkA
                                                                 : AudioPlayer::Drag::MarkB;
      a.drag_x = mx;  // moves only once the pointer does
      break;
    case MediaPart::Seek:
      if (have_media(a) && a.duration > 0) {
        a.drag = AudioPlayer::Drag::Seek;
        // A press on a bookmark's line goes to exactly its position; a
        // section's also sets the A–B markers to it.
        if (const AudioPlayer::Mark* m = mark_near(a, L.seek, mx)) {
          if (m->end > m->t) set_section(a, m->t, m->end);
          audio_seek(app, m->t);
          a.drag_x = mx;
        } else {
          apply_drag(app, mx);
        }
      }
      break;
    case MediaPart::Volume:
      a.drag = AudioPlayer::Drag::Volume;
      apply_drag(app, mx);
      break;
    case MediaPart::SpeechRate:
    case MediaPart::SpeechVoice:
    case MediaPart::SpeechFollow:
    case MediaPart::FileMark: break;
  }
}

void click_speech_panel(App& app, int mx, int my) {
  const auto L = media_layout(app, true);
  const bool placed = !app.speech.sentences.empty();
  switch (media_part_at(app, L, mx, my)) {
    case MediaPart::Back:
      if (placed) speech_seek(app, speech_position(app) - 10);
      break;
    case MediaPart::Forward:
      if (placed) speech_seek(app, speech_position(app) + 30);
      break;
    case MediaPart::Toggle: speech_toggle(app); break;
    case MediaPart::SpeechFollow: toggle_speech_follow(app); break;
    case MediaPart::Stop: stop_speech(app); break;
    case MediaPart::Seek:
      if (placed) {
        app.audio.drag = AudioPlayer::Drag::Seek;
        app.audio.drag_x = mx;
      }
      break;
    case MediaPart::Volume:
      app.speech_volume_drag = true;
      set_speech_volume(app, static_cast<float>(frac_in(L.volume, mx)));
      break;
    case MediaPart::SpeechRate:
      open_speech_settings(app, MediaMenu::Speech::Rate, L.speech_rate);
      break;
    case MediaPart::SpeechVoice:
      open_speech_settings(app, MediaMenu::Speech::Voice, L.speech_voice);
      break;
    default: break;
  }
}

bool right_click_media_panel(App& app, int mx, int my) {
  if (!app.media_full.on && (!app.media_panel_open || float_shaded(app.media_win)))
    return false;
  const MediaLayout L = media_layout(app);
  if (!inside(L.client, mx, my)) return false;
  AudioPlayer& a = app.audio;
  if (a.state == AudioState::Idle || a.url.empty()) return true;
  update_media_marks(app);
  MediaMenu& menu = app.media_menu;
  menu = {};
  menu.open = true;
  menu.t = audio_position(app);
  if (media_part_at(app, L, mx, my) == MediaPart::Seek && seekable(a)) {
    if (const AudioPlayer::Mark* m = mark_near(a, L.seek, mx)) {
      menu.t = m->t;
      menu.mark = m->address;
    } else {
      menu.t = frac_in(L.seek, mx) * a.duration;
    }
  }
  // A bookmark at the same tenth of a second is the same bookmark.
  if (menu.mark.empty()) {
    const std::string at = xanatoo::media_time_address("", menu.t);
    for (const AudioPlayer::Mark& m : a.marks)
      if (m.end < 0 && xanatoo::media_time_address("", m.t) == at) menu.mark = m.address;
  }
  // The section: a bookmarked one under the pointer, else the markers.
  const MediaPart part = media_part_at(app, L, mx, my);
  const AudioPlayer::Mark* sec = part == MediaPart::Seek ? section_at(a, L.seek, mx) : nullptr;
  if (sec) {
    menu.sec_a = sec->t;
    menu.sec_b = sec->end;
    menu.sec_mark = sec->address;
  } else if (a.ab && seekable(a)) {
    menu.sec_a = a.ab_a;
    menu.sec_b = a.ab_b;
    const std::string at = xanatoo::media_range_address("", a.ab_a, a.ab_b);
    for (const AudioPlayer::Mark& m : a.marks)
      if (m.end > m.t && xanatoo::media_range_address("", m.t, m.end) == at)
        menu.sec_mark = m.address;
  }
  app.ui.open_media_menu(static_cast<float>(mx), static_cast<float>(my));
  return true;
}

std::string canonical_media_address(std::string_view address) {
  const xanatoo::MediaAddress m = xanatoo::split_media_address(address);
  const std::string base = canonical_address(m.base);
  if (m.start && m.end) return xanatoo::media_range_address(base, *m.start, *m.end);
  return m.start ? xanatoo::media_time_address(base, *m.start) : base;
}

void media_action(App& app, const std::string& action) {
  MediaMenu menu = std::exchange(app.media_menu, {});
  if (menu.speech != MediaMenu::Speech::None) {
    apply_speech_setting(app, menu, action);
    if (menu.speech_voices) menu.speech_voices->cancel.store(true);
    return;
  }
  AudioPlayer& a = app.audio;
  if (!menu.open || a.url.empty()) return;
  const std::string file = canonical_address(a.url);
  const std::string at = xanatoo::media_time_address(file, menu.t);
  const std::string when = xanatoo::format_audio_time(menu.t);
  if (action == "bookmark-time") {
    xanatoo::Bookmark b;
    b.address = at;
    b.title = a.title + " at " + when;
    b.created = today();
    add_bookmark(app, std::move(b));
  } else if (action == "unbookmark-time") {
    remove_bookmark(app, menu.mark.empty() ? at : menu.mark);
  } else if (action == "bookmark-file") {
    xanatoo::Bookmark b;
    b.address = file;
    b.title = a.title;
    b.created = today();
    add_bookmark(app, std::move(b));
  } else if (action == "unbookmark-file") {
    update_media_marks(app);
    remove_bookmark(app, a.file_mark.empty() ? file : a.file_mark);
  } else if (action == "seek") {
    if (seekable(a)) audio_seek(app, menu.t);
  } else if (action == "copy-time") {
    SDL_SetClipboardText(at.c_str());
    flash_status(app, "Copied " + at);
  } else if (action == "set-a" || action == "set-b") {
    if (!seekable(a)) return;
    const double t = std::clamp(menu.t, 0.0, a.duration);
    if (action == "set-a")
      set_section(a, t, a.ab && a.ab_b > t + kMinSection ? a.ab_b : t + kNewSection);
    else
      set_section(a, a.ab && a.ab_a < t - kMinSection ? a.ab_a : std::max(0.0, t - kNewSection), t);
    if (audio_position(app) > a.ab_b) a.last_pos = a.ab_b - 0.001;  // ends there now
  } else if (menu.sec_b > menu.sec_a) {
    const std::string sec = xanatoo::media_range_address(file, menu.sec_a, menu.sec_b);
    if (action == "bookmark-section") {
      xanatoo::Bookmark b;
      b.address = sec;
      b.title = a.title + " " + section_text(menu.sec_a, menu.sec_b);
      b.created = today();
      add_bookmark(app, std::move(b));
    } else if (action == "unbookmark-section") {
      remove_bookmark(app, menu.sec_mark.empty() ? sec : menu.sec_mark);
    } else if (action == "copy-section") {
      SDL_SetClipboardText(sec.c_str());
      flash_status(app, "Copied " + sec);
    } else if (action == "use-section" && seekable(a)) {
      set_section(a, menu.sec_a, menu.sec_b);
      audio_seek(app, a.ab_a);
    }
  }
}

namespace {

const AudioPlayer& panel_audio(const App& app, bool speech) {
  static const AudioPlayer idle;
  const bool owner_is_speech = !app.speech.sentences.empty();
  return speech == owner_is_speech ? app.audio : idle;
}

}  // namespace

std::string media_panel_hover(App& app, int mx, int my) {
  const auto* window = app.media_full.on ? &app.media_win : float_at(app, mx, my);
  if (!window || (window->role != WindowRole::Media && window->role != WindowRole::Speech))
    return {};
  const bool speech = window->role == WindowRole::Speech;
  const AudioPlayer& a = panel_audio(app, speech);
  const MediaLayout L = media_layout(app, speech);
  switch (media_part_at(app, L, mx, my)) {
    case MediaPart::None: return {};
    case MediaPart::SpeechFollow:
      if (app.speech.reopening) return "Waiting for the page (click: stop waiting)";
      if (app.speech.detached)
        return "Show the page again (reopened if closed) and keep the spoken text "
               "in the upper third";
      return speech_following(app) ? "Stop keeping the spoken text in the upper third"
                                   : "Keep the spoken text in the upper third";
    case MediaPart::SpeechRate: return "Change speech speed";
    case MediaPart::SpeechVoice: return "Choose a speech voice";
    case MediaPart::Back: return "Back 10 seconds";
    case MediaPart::Forward: return "Forward 30 seconds";
    case MediaPart::Video:
      return std::string(a.state == AudioState::Playing ? "Click to pause" : "Click to play") +
             (app.media_full.on ? ", double-click to leave fullscreen"
                                : ", double-click for fullscreen") +
             (media_bare(app) ? " (H: show the controls)" : "");
    case MediaPart::Fullscreen:
      return app.media_full.on ? "Leave fullscreen (Esc)" : "Fullscreen (F)";
    case MediaPart::Toggle:
      return a.state == AudioState::Playing || (speech && app.speech.playing) ? "Pause"
             : a.state == AudioState::Failed ? "Try again"
                                              : "Play";
    case MediaPart::Stop: return "Stop";
    case MediaPart::AB:
      return a.ab ? "A-B markers on, " + section_text(a.ab_a, a.ab_b) + " (click: off)"
                  : std::string("A-B markers: mark a section to loop, bookmark or copy");
    case MediaPart::Loop:
      return std::string(a.loop ? "Loop on: " : "Loop: ") +
             (a.ab ? "the section " + section_text(a.ab_a, a.ab_b) : std::string("the whole file")) +
             (a.loop ? " (click: off)" : "");
    case MediaPart::MarkA:
      return "A at " + xanatoo::format_audio_time(a.ab_a) + " (drag to move)";
    case MediaPart::MarkB:
      return "B at " + xanatoo::format_audio_time(a.ab_b) + " (drag to move)";
    case MediaPart::Seek:
      if (speech && !app.speech.sentences.empty())
        return "Go to about " + xanatoo::format_audio_time(frac_in(L.seek, mx) *
                                                           speech_duration(app));
      if (const AudioPlayer::Mark* m = mark_near(a, L.seek, mx))
        return (m->end > m->t ? "Bookmarked section " + section_text(m->t, m->end)
                              : "Bookmark at " + xanatoo::format_audio_time(m->t)) +
               " (right-click: bookmark menu)";
      if (have_media(a) && a.duration > 0)
        return "Go to " + xanatoo::format_audio_time(frac_in(L.seek, mx) * a.duration) +
               " (right-click: bookmark menu)";
      return {};
    case MediaPart::FileMark: return "This file is bookmarked";
    case MediaPart::Speed:
      return "Playback speed " + xanatoo::media_speed_label(a.speed) +
             ", same pitch (] faster, [ slower, Backspace normal)";
    case MediaPart::Quality: {
      const std::string now = a.auto_quality ? std::string("Auto")
          : (a.source_index >= 0 && a.source_index < static_cast<int>(a.sources.size())
                 ? a.sources[a.source_index].label : std::string("Auto"));
      return "Picture quality " + now +
             (a.auto_quality ? " (steps down when playback stalls)" : "");
    }
    case MediaPart::Volume:
      return "Volume " + std::to_string(static_cast<int>(
          std::lround((speech ? app.speech_volume : app.audio.volume) * 100))) + "%";
  }
  return {};
}

namespace {

// The picture, letterboxed in black at its display aspect.
void draw_media_video(App& app, const MediaLayout& L) {
  namespace th = xanatoo::theme;
  const AudioPlayer& a = app.audio;
  if (L.video.w <= 0 || L.video.h <= 0) return;
  th::fill(app.sdl, L.video, th::rgb(0, 0, 0));
  if (a.video_tex && a.video_w > 0 && a.video_h > 0) {
    const double s = std::min(double(L.video.w) / a.video_w, double(L.video.h) / a.video_h);
    const int w = std::max(1, int(a.video_w * s)), h = std::max(1, int(a.video_h * s));
    const SDL_Rect dst{L.video.x + (L.video.w - w) / 2, L.video.y + (L.video.h - h) / 2, w, h};
    xanatoo::sdl::copy(app.sdl, a.video_tex, nullptr, &dst);
  }
}

// Title, info line, seek bar, times, buttons and volume.
void draw_media_controls(App& app, const MediaLayout& L) {
  namespace th = xanatoo::theme;
  const th::Palette& p = th::palette();
  const AudioPlayer& a = panel_audio(app, L.speech);
  const SDL_Rect& c = L.client;
  const int text_w = std::max(0, c.w - 2 * L.pad);
  const float tx = static_cast<float>(c.x + L.pad);

  // Title and what it is (or why not).
  std::string title = a.title, info;
  th::Rgb info_ink = p.text_dim;
  switch (a.state) {
    case AudioState::Idle:
      title = "Nothing playing";
      if (L.speech) {
        title = "Read the document aloud";
        info = "Play from the caret, or right-click a sentence: Read Aloud from Here.";
        break;
      }
      info = xanatoo::media_backend_available()
                 ? "Open a link to a sound or video file."
                 : "Open a link to an MP3, FLAC, Ogg Vorbis or WAV file.";
      break;
    case AudioState::Loading: {
      const xanatoo::ByteFeed* feed = live_feed(a);
      const int64_t got = a.load ? a.load->got.load() : feed ? feed->got.load() : 0;
      const int64_t total = a.load ? a.load->total.load() : feed ? feed->total.load() : -1;
      info = total > 0 ? "Downloading " + std::to_string(got * 100 / total) + "%"
             : got > 0 ? "Downloading " + std::to_string(got >> 10) + " KiB"
             : a.media || a.html ? std::string("Opening\xE2\x80\xA6")
                                 : std::string("Loading\xE2\x80\xA6");
      break;
    }
    case AudioState::Failed:
      info = a.error;
      info_ink = th::rgb(0x9A, 0x55, 0x10);
      break;
    default:
      info = a.format;
      // Playing, but the stream has not kept up (or a seek waits for it).
      if (a.state == AudioState::Playing && a.media && xanatoo::media_buffering(*a.media)) {
        info = "Buffering\xE2\x80\xA6";
        if (const xanatoo::ByteFeed* feed = live_feed(a)) {
          const double f = loaded_fraction(feed->got.load(), feed->total.load());
          if (f >= 0) info += " " + std::to_string(static_cast<int>(f * 100)) + "% loaded";
        }
      }
      break;
  }
  const auto& speech = app.speech;
  const bool reading = L.speech && !speech.sentences.empty();
  if (reading) {
    title = speech.sentences[speech.current].text;
    if (a.state == AudioState::Loading) info = speech.playing ? "Preparing speech…" : "Paused";
    else if (a.state != AudioState::Failed)
      info = "Sentence " + std::to_string(speech.current + 1) + " of " +
             std::to_string(speech.sentences.size());
    if (a.state != AudioState::Failed && speech.reopening)
      info += " \xE2\x80\x94 opening the page\xE2\x80\xA6";
    else if (a.state != AudioState::Failed && speech.detached)
      info += " \xE2\x80\x94 page not shown";
  }
  // Fullscreen has no status line: what the pointer is on shows here.
  if (app.media_full.on) {
    std::string over = media_panel_hover(app, static_cast<int>(app.mouse_x),
                                         static_cast<int>(app.mouse_y));
    if (!over.empty() && a.state != AudioState::Failed) {
      info = std::move(over);
      info_ink = p.text_dim;
    }
  }
  const double spoken = reading ? speech_sentence_fraction(app) : 0;
  if (L.speech_well.h > 0) {
    std::string secondary;
    if (!reading && a.state == AudioState::Idle && L.speech_well_lines > 1) {
      secondary = info;
      info.clear();
    }
    draw_speech_well(app, L.speech_well, L.speech_well_lines, title, secondary, reading, spoken);
  } else if (!L.speech || app.view_settings.speech_text) {
    const int title_w = L.file_mark.w > 0 ? std::max(0, L.file_mark.x - 6 - (c.x + L.pad)) : text_w;
    const std::string shown = fit_text(app.ui_font_bold, title, title_w);
    if (reading && spoken > 0) {
      const size_t total = utf8_chars(shown);
      const size_t take = spoken >= 1 ? total
                                      : static_cast<size_t>(spoken * static_cast<double>(total));
      draw_speech_mark(app, app.ui_font_bold, static_cast<int>(tx), L.title_y, shown, take);
    }
    app.renderer.draw_text(app.ui_font_bold, tx, static_cast<float>(L.title_y), shown, p.text.r,
                           p.text.g, p.text.b);
    if (L.file_mark.w > 0) ribbon(app, L.file_mark, app.style.bookmark, 230);
  }
  const int info_w = L.speech && L.speech_follow.w > 0
                         ? std::max(0, L.speech_follow.x - 8 - (c.x + L.pad))
                         : text_w;
  app.renderer.draw_text(app.ui_font, tx, static_cast<float>(L.info_y),
                         fit_text(app.ui_font, info, info_w), info_ink.r, info_ink.g,
                         info_ink.b);

  // Seek bar: played part (downloaded part while loading) and times.
  const double pos = reading ? speech_position(app) : audio_position(app);
  const double duration = reading ? speech_duration(app) : a.duration;
  double frac = 0;
  if (reading) {
    frac = a.drag == AudioPlayer::Drag::Seek ? frac_in(L.seek, a.drag_x) : pos / duration;
  } else if (a.load) {
    const int64_t got = a.load->got.load(), total = a.load->total.load();
    if (total > 0) frac = static_cast<double>(got) / total;
  } else if (have_media(a) && a.duration > 0) {
    frac = pos / a.duration;
  }
  double loaded = 0;  // a stream: how far it has been read ahead
  if (a.media && have_media(a) && a.duration > 0) {
    std::lock_guard lock(a.media->m);
    loaded = a.media->buffered / a.duration;
  } else if (a.html && a.html_buffered >= 0 && a.duration > 0) {
    loaded = a.html_buffered / a.duration;
  }
  th::Rgb fillc = a.load && !reading ? p.face_dark : p.accent;
  if (reading) {
    const auto& mark = app.style.find_current;
    fillc = th::rgb(mark.r, mark.g, mark.b);
  }
  draw_bar(app, L.seek, frac, fillc, false, loaded);
  if (!reading && seekable(a)) draw_media_trail(app, L.seek);
  // Sentence boundaries on the estimated timeline. The current one sticks up.
  if (reading && speech.sentences.size() > 1 && speech.sentences.size() <= 48 && duration > 0) {
    SDL_SetRenderDrawBlendMode(app.sdl, SDL_BLENDMODE_BLEND);
    for (size_t i = 1; i < speech.sentences.size(); ++i) {
      const int x = std::clamp(seek_x(L.seek, speech.sentences[i].start, duration),
                               L.seek.x + 1, L.seek.x + L.seek.w - 2);
      const bool here = i == speech.current;
      SDL_SetRenderDrawColor(app.sdl, p.dark.r, p.dark.g, p.dark.b, here ? 210 : 80);
      xanatoo::sdl::draw_line(app.sdl, x, here ? L.seek.y - 2 : L.seek.y + 1, x,
                              L.seek.y + L.seek.h - 2);
    }
  }
  // Bookmarked positions: a short green line across the bar each.
  if (seekable(a)) {
    const xanatoo::Rgba& bc = app.style.bookmark;
    SDL_SetRenderDrawBlendMode(app.sdl, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(app.sdl, bc.r, bc.g, bc.b, 255);
    for (const AudioPlayer::Mark& m : a.marks) {
      const int x = std::min(seek_x(L.seek, m.t, a.duration), L.seek.x + L.seek.w - 2);
      const SDL_Rect line{x - 1, L.seek.y - 2, 2, L.seek.h + 4};
      xanatoo::sdl::fill_rect(app.sdl, &line);
      if (m.end > m.t) {  // a section: a strip along the top of the bar
        const int x2 = seek_x(L.seek, m.end, a.duration);
        const SDL_Rect strip{x, L.seek.y - 2, std::max(1, x2 - x), 3};
        xanatoo::sdl::fill_rect(app.sdl, &strip);
      }
    }
  }
  // The A–B section: shaded on the bar, a line at each end.
  if (L.mark_a.w > 0) {
    const int xa = seek_x(L.seek, a.ab_a, a.duration), xb = seek_x(L.seek, a.ab_b, a.duration);
    SDL_SetRenderDrawBlendMode(app.sdl, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(app.sdl, p.accent.r, p.accent.g, p.accent.b, 80);
    const SDL_Rect span{xa, L.seek.y, std::max(1, xb - xa), L.seek.h};
    xanatoo::sdl::fill_rect(app.sdl, &span);
    // A bracket under the bar from A to B, down into the tabs.
    const int by = L.seek.y + L.seek.h + 1;
    th::fill(app.sdl, {xa, by, std::max(1, xb - xa), 2}, p.text);
    for (const int x : {xa, xb})
      th::fill(app.sdl, {std::min(x, L.seek.x + L.seek.w - 2) - 1, L.seek.y - 2, 2,
                         L.mark_a.y - L.seek.y + 2},
               p.text);
  }
  if ((reading || have_media(a)) && duration > 0) draw_knob(app, L.seek, frac);
  if (reading || have_media(a)) {
    const std::string left = xanatoo::format_audio_time(reading ? frac * duration : pos);
    const std::string right = duration <= 0 ? "" : reading
        ? "Estimated " + xanatoo::format_audio_time(duration)
        : xanatoo::format_audio_time(duration);
    app.renderer.draw_text(app.ui_font, tx, static_cast<float>(L.times_y), left,
                           p.text_dim.r, p.text_dim.g, p.text_dim.b);
    app.renderer.draw_text(app.ui_font,
                           static_cast<float>(L.seek.x + L.seek.w - app.ui_font.measure(right)),
                           static_cast<float>(L.times_y), right, p.text_dim.r,
                           p.text_dim.g, p.text_dim.b);
  }
  // Marker tabs over the times (B first: A stays on top when they meet).
  const MediaPart hot = media_part_at(app, L, static_cast<int>(app.mouse_x),
                                      static_cast<int>(app.mouse_y));
  if (L.mark_a.w > 0) {
    draw_marker_tab(app, L.mark_b, "B",
                    hot == MediaPart::MarkB || a.drag == AudioPlayer::Drag::MarkB);
    draw_marker_tab(app, L.mark_a, "A",
                    hot == MediaPart::MarkA || a.drag == AudioPlayer::Drag::MarkA);
  }

  // Buttons and volume.
  const bool have = reading || have_media(a);
  draw_button(app, L.back, MediaPart::Back, hot == MediaPart::Back, have, false);
  draw_button(app, L.toggle, MediaPart::Toggle, hot == MediaPart::Toggle,
              L.speech || have || a.state == AudioState::Failed,
              L.speech ? speech.playing : a.state == AudioState::Playing);
  draw_button(app, L.forward, MediaPart::Forward, hot == MediaPart::Forward, have, false);
  draw_button(app, L.stop, MediaPart::Stop, hot == MediaPart::Stop,
              a.state != AudioState::Idle, false);
  if (L.speech) {
    const auto& settings = app.view_settings;
    draw_speech_button(app, L.speech_follow, "Follow", hot == MediaPart::SpeechFollow,
                       speech_following(app) || speech.reopening);
    const std::string rate = std::to_string(settings.speech_rate) + "%";
    const std::string speed = "Speed " + rate;
    draw_speech_button(app, L.speech_rate,
                       app.ui_font.measure(speed) + 22 <= L.speech_rate.w ? speed : rate,
                       hot == MediaPart::SpeechRate, false, true);
    draw_speech_button(app, L.speech_voice,
                       "Voice " + (settings.speech_voice.empty() ? std::string("Default")
                                                                 : settings.speech_voice),
                       hot == MediaPart::SpeechVoice, false, true);
  } else {
    draw_button(app, L.ab, MediaPart::AB, hot == MediaPart::AB, seekable(a), a.ab);
    draw_button(app, L.loop, MediaPart::Loop, hot == MediaPart::Loop, true, a.loop);
    draw_speech_button(app, L.speed, xanatoo::media_speed_label(a.speed),
                       hot == MediaPart::Speed, a.speed != 100, true);
    if (L.quality.w > 0) {
      const std::string q = a.auto_quality ? std::string("Auto")
          : (a.source_index >= 0 && a.source_index < static_cast<int>(a.sources.size())
                 ? a.sources[a.source_index].label : std::string("Auto"));
      draw_speech_button(app, L.quality, q, hot == MediaPart::Quality, !a.auto_quality, true);
    }
  }
  if (L.full.w > 0)
    draw_button(app, L.full, MediaPart::Fullscreen, hot == MediaPart::Fullscreen, true,
                app.media_full.on);
  if (L.volume.w > 0) {
    if (L.speech) {
      const int slot_w = std::max(0, L.volume.x - L.volume_label_x);
      const int s = std::min(slot_w, std::max(8, L.back.h - 8));
      const SDL_Rect slot{L.volume_label_x + std::max(0, (slot_w - s) / 2),
                          L.buttons_y + (L.back.h - s) / 2, s, s};
      draw_speaker(app, slot, p.text_dim);
    } else {
      const int ty = L.buttons_y + (L.back.h - app.ui_font.line_height()) / 2 +
                     app.ui_font.ascender();
      app.renderer.draw_text(app.ui_font, static_cast<float>(L.volume_label_x),
                             static_cast<float>(ty), "Vol", p.text_dim.r, p.text_dim.g,
                             p.text_dim.b);
    }
    draw_bar(app, L.volume, L.speech ? app.speech_volume : app.audio.volume,
             p.accent_soft, true);
  }
}

}  // namespace

void draw_media_panel(App& app) {
  if (!app.media_panel_open) return;
  FloatWindow& w = app.media_win;
  w.scroll = 0;
  if (!draw_floating_frame(app, w, "Media", float_active(app, w))) return;
  if (app.media_full.on) return;  // the picture is on the whole window
  const MediaLayout L = media_layout(app);
  xanatoo::sdl::set_clip_rect(app.sdl, &L.client);
  draw_media_video(app, L);
  if (!media_bare(app)) draw_media_controls(app, L);
  xanatoo::sdl::set_clip_rect(app.sdl, nullptr);
}

void draw_speech_panel(App& app) {
  if (!app.speech_panel_open) return;
  auto& w = app.speech_win;
  // The page read, once there is one: its title, else its address.
  const auto& s = app.speech;
  std::string title = "Text to Speech";
  if (!s.sentences.empty()) {
    const std::string& page = s.title.empty() ? s.address : s.title;
    if (!page.empty()) title += " \xE2\x80\x94 " + page;
  }
  if (!draw_floating_frame(app, w, title, float_active(app, w))) return;
  const auto L = media_layout(app, true);
  xanatoo::sdl::set_clip_rect(app.sdl, &L.client);
  draw_media_controls(app, L);
  xanatoo::sdl::set_clip_rect(app.sdl, nullptr);
}

void draw_media_fullscreen(App& app) {
  namespace th = xanatoo::theme;
  if (!app.media_full.on) return;
  const MediaLayout L = media_layout(app);
  xanatoo::sdl::set_clip_rect(app.sdl, &L.client);
  SDL_SetRenderDrawBlendMode(app.sdl, SDL_BLENDMODE_NONE);
  th::fill(app.sdl, L.client, th::rgb(0, 0, 0));
  draw_media_video(app, L);
  const bool shown = controls_shown(app, L);
  if (shown) {
    // The panel's face, a little see-through, under the controls.
    const th::Rgb face = th::palette().face;
    SDL_SetRenderDrawBlendMode(app.sdl, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(app.sdl, face.r, face.g, face.b, 225);
    xanatoo::sdl::fill_rect(app.sdl, &L.controls);
    draw_media_controls(app, L);
  }
  xanatoo::sdl::set_clip_rect(app.sdl, nullptr);
  // The pointer hides with the controls (shown again on leaving).
  if (app.media_full.cursor_hidden == shown) {
    app.media_full.cursor_hidden = !shown;
    xanatoo::sdl::show_cursor(shown);
  }
}

void toggle_media_fullscreen(App& app) {
  MediaFullscreen& f = app.media_full;
  if (f.on) {
    f.on = false;
    if (!f.window_was_fullscreen && !app.chrome_hidden && !app.opt.fullscreen)
      xanatoo::sdl::set_fullscreen(app.window, false);
    if (f.cursor_hidden) xanatoo::sdl::show_cursor(true);
    f.cursor_hidden = false;
    app.audio.drag = AudioPlayer::Drag::None;
    return;
  }
  if (app.audio.video_w <= 0) {
    flash_status(app, "No video playing");
    return;
  }
  f.on = true;
  f.window_was_fullscreen = xanatoo::sdl::fullscreen(app.window);
  if (!f.window_was_fullscreen) xanatoo::sdl::set_fullscreen(app.window, true);
  f.moved_at = now_s();
  f.last_video_click = 0;
  app.audio.drag = AudioPlayer::Drag::None;
  app.media_panel_open = true;
}

bool media_bare(const App& app) {
  return app.media_controls_hidden && !app.media_full.on && app.audio.video_w > 0;
}

void toggle_media_controls(App& app) {
  if (!app.media_controls_hidden && app.audio.video_w <= 0) {
    flash_status(app, "No video playing");
    return;
  }
  app.media_controls_hidden = !app.media_controls_hidden;
  app.audio.drag = AudioPlayer::Drag::None;
  if (app.media_controls_hidden) flash_status(app, "Controls hidden (H or right-click to show)");
}

namespace {

// The player's keys, fullscreen and in the focused panel: F (and fullscreen
// Esc / F11) in / out of fullscreen, Space / K / P play-pause, Left / Right
// (J / L) 10 s (Shift: 60 s), ',' / '.' a picture back / on, '[' / ']'
// (Shift+',' / '.', '<' / '>') slower / faster and Backspace the normal
// speed, Home / End, Up / Down and M the volume. False for any other key, or with Ctrl / Alt.
bool player_key(App& app, SDL_Keycode key, SDL_Keymod mod) {
  if (mod & (KMOD_CTRL | KMOD_ALT)) return false;
  const double step = (mod & KMOD_SHIFT) ? 60 : 10;
  AudioPlayer& a = app.audio;
  switch (key) {
    case SDLK_ESCAPE:
    case SDLK_F11:
      if (!app.media_full.on) return false;
      toggle_media_fullscreen(app);
      return true;
    case SDLK_f:
      toggle_media_fullscreen(app);
      return true;
    case SDLK_h:
      if (app.media_full.on) return false;
      toggle_media_controls(app);
      return true;
    case SDLK_SPACE:
    case SDLK_k:
    case SDLK_p:
      audio_toggle(app);
      return true;
    case SDLK_LEFT:
    case SDLK_j:
      audio_skip(app, -step);
      return true;
    case SDLK_RIGHT:
    case SDLK_l:
      audio_skip(app, step);
      return true;
    // Shift+',' / '.' ('<' / '>' on US keys) step the speed, as '[' / ']'.
    case SDLK_COMMA:
      if (mod & KMOD_SHIFT) audio_set_speed(app, xanatoo::media_speed_step(a.speed, -1));
      else audio_step_frame(app, -1);
      return true;
    case SDLK_PERIOD:
      if (mod & KMOD_SHIFT) audio_set_speed(app, xanatoo::media_speed_step(a.speed, 1));
      else audio_step_frame(app, 1);
      return true;
    case SDLK_LEFTBRACKET:
      audio_set_speed(app, xanatoo::media_speed_step(a.speed, -1));
      return true;
    case SDLK_RIGHTBRACKET:
      audio_set_speed(app, xanatoo::media_speed_step(a.speed, 1));
      return true;
    case SDLK_LESS:  // its own key on European layouts; with Shift '>'
      audio_set_speed(app, xanatoo::media_speed_step(a.speed, (mod & KMOD_SHIFT) ? 1 : -1));
      return true;
    case SDLK_BACKSPACE:
      audio_set_speed(app, 100);
      return true;
    case SDLK_HOME:
      if (have_media(a)) audio_seek(app, 0);
      return true;
    case SDLK_END:
      if (have_media(a) && a.duration > 0) audio_seek(app, std::max(0.0, a.duration - 1));
      return true;
    case SDLK_UP:
      audio_set_volume(app, a.volume + 0.1f);
      return true;
    case SDLK_DOWN:
      audio_set_volume(app, a.volume - 0.1f);
      return true;
    case SDLK_m:
      audio_set_volume(app, a.volume > 0 ? 0.f : 1.f);
      return true;
    default:
      return false;
  }
}

// Fullscreen: the player's keys, and all other plain keys are taken too
// (the hidden page gets none). With Ctrl / Alt (Ctrl+Q, …) they go on.
bool fullscreen_key(App& app, const SDL_Event& ev) {
  const SDL_Keymod mod = xanatoo::sdl::keymod(ev);
  if (mod & (KMOD_CTRL | KMOD_ALT)) return false;
  player_key(app, xanatoo::sdl::keycode(ev), mod);
  app.media_full.moved_at = now_s();  // show where it went
  return true;
}

}  // namespace

bool media_panel_key(App& app, const SDL_Event& ev) {
  if (app.media_full.on || app.key_focus != KeyFocus::Panel) return false;
  const auto key = xanatoo::sdl::keycode(ev);
  const auto mod = xanatoo::sdl::keymod(ev);
  if (app.panel_focus == WindowRole::Speech) {
    if (!app.speech_panel_open || float_shaded(app.speech_win) ||
        (mod & (KMOD_CTRL | KMOD_ALT))) return false;
    const double step = (mod & KMOD_SHIFT) ? 60 : 10;
    const float volume = app.speech_volume;
    switch (key) {
      case SDLK_SPACE: case SDLK_k: case SDLK_p: speech_toggle(app); break;
      case SDLK_LEFT: case SDLK_j: speech_seek(app, speech_position(app) - step); break;
      case SDLK_RIGHT: case SDLK_l: speech_seek(app, speech_position(app) + step); break;
      case SDLK_HOME: speech_seek(app, 0); break;
      case SDLK_END: speech_seek(app, speech_duration(app)); break;
      case SDLK_UP: set_speech_volume(app, volume + 0.1f); break;
      case SDLK_DOWN: set_speech_volume(app, volume - 0.1f); break;
      case SDLK_m: set_speech_volume(app, volume > 0 ? 0.f : 1.f); break;
      default: return false;
    }
  } else {
    if (app.panel_focus != WindowRole::Media || !app.media_panel_open ||
        float_shaded(app.media_win) || !app.speech.sentences.empty()) return false;
    if (!player_key(app, key, mod)) return false;
  }
  app.eat_text_input = true;  // Space / ',' / '.' type nothing
  return true;
}

bool media_fullscreen_event(App& app, const SDL_Event& ev) {
  if (!app.media_full.on) return false;
  MediaFullscreen& f = app.media_full;
  using K = xanatoo::sdl::EventKind;
  switch (xanatoo::sdl::event_kind(ev)) {
    case K::MouseMotion:
      app.mouse_x = static_cast<float>(ev.motion.x);
      app.mouse_y = static_cast<float>(ev.motion.y);
      f.moved_at = now_s();
      return true;
    case K::MouseButtonDown: {
      const int x = static_cast<int>(ev.button.x), y = static_cast<int>(ev.button.y);
      app.mouse_x = static_cast<float>(x);
      app.mouse_y = static_cast<float>(y);
      // A press while the controls are hidden only shows them.
      const MediaLayout L = media_layout(app);
      const bool shown = controls_shown(app, L) || !inside(L.controls, x, y);
      f.moved_at = now_s();
      if (ev.button.button == SDL_BUTTON_LEFT && shown)
        click_media_panel(app, x, y);
      else if (ev.button.button == SDL_BUTTON_RIGHT)
        right_click_media_panel(app, x, y);
      return true;
    }
    case K::MouseWheel:
      if (ev.wheel.y != 0)
        audio_set_volume(app, app.audio.volume + (ev.wheel.y > 0 ? 0.05f : -0.05f));
      f.moved_at = now_s();
      return true;
    case K::KeyDown:
      return fullscreen_key(app, ev);
    case K::MouseButtonUp:
    case K::KeyUp:
    case K::TextInput:
    case K::FingerDown:
    case K::FingerMotion:
    case K::FingerUp:
      return true;
    default:
      return false;
  }
}

}  // namespace xanatoo::app
