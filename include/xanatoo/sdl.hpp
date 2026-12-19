// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// SDL's 2D rendering uses floating-point rectangles. Keep document and
// layout geometry in integer pixels, and convert at this boundary.

#pragma once

#include <SDL3/SDL.h>
#include <SDL3/SDL_misc.h>
// The command tables spell modifiers and the grave accent as KMOD_CTRL
// and SDLK_BACKQUOTE. SDL3 names those SDL_KMOD_CTRL and SDLK_GRAVE.
#undef KMOD_CTRL
#undef KMOD_SHIFT
#undef KMOD_ALT
#define KMOD_CTRL SDL_KMOD_CTRL
#define KMOD_SHIFT SDL_KMOD_SHIFT
#define KMOD_ALT SDL_KMOD_ALT
#undef SDLK_BACKQUOTE
#define SDLK_BACKQUOTE SDLK_GRAVE
// Letter keys in those tables are lowercase. SDL3 spells the same
// keycodes in uppercase.
#undef SDLK_a
#undef SDLK_b
#undef SDLK_c
#undef SDLK_d
#undef SDLK_e
#undef SDLK_f
#undef SDLK_g
#undef SDLK_h
#undef SDLK_i
#undef SDLK_j
#undef SDLK_k
#undef SDLK_l
#undef SDLK_m
#undef SDLK_n
#undef SDLK_o
#undef SDLK_p
#undef SDLK_q
#undef SDLK_r
#undef SDLK_s
#undef SDLK_t
#undef SDLK_u
#undef SDLK_v
#undef SDLK_w
#undef SDLK_x
#undef SDLK_y
#undef SDLK_z
#define SDLK_a SDLK_A
#define SDLK_b SDLK_B
#define SDLK_c SDLK_C
#define SDLK_d SDLK_D
#define SDLK_e SDLK_E
#define SDLK_f SDLK_F
#define SDLK_g SDLK_G
#define SDLK_h SDLK_H
#define SDLK_i SDLK_I
#define SDLK_j SDLK_J
#define SDLK_k SDLK_K
#define SDLK_l SDLK_L
#define SDLK_m SDLK_M
#define SDLK_n SDLK_N
#define SDLK_o SDLK_O
#define SDLK_p SDLK_P
#define SDLK_q SDLK_Q
#define SDLK_r SDLK_R
#define SDLK_s SDLK_S
#define SDLK_t SDLK_T
#define SDLK_u SDLK_U
#define SDLK_v SDLK_V
#define SDLK_w SDLK_W
#define SDLK_x SDLK_X
#define SDLK_y SDLK_Y
#define SDLK_z SDLK_Z

#include <string>
#include <utility>

namespace xanatoo::sdl {

// Navigation talks to a gamepad through these names. SDL addresses the
// device by its instance id.
using Gamepad = SDL_Gamepad;
using GamepadAxis = SDL_GamepadAxis;
inline constexpr GamepadAxis AxisLeftY = SDL_GAMEPAD_AXIS_LEFTY;
inline constexpr GamepadAxis AxisRightX = SDL_GAMEPAD_AXIS_RIGHTX;
inline constexpr GamepadAxis AxisRightY = SDL_GAMEPAD_AXIS_RIGHTY;
inline constexpr GamepadAxis AxisLeftTrigger = SDL_GAMEPAD_AXIS_LEFT_TRIGGER;
inline constexpr GamepadAxis AxisRightTrigger = SDL_GAMEPAD_AXIS_RIGHT_TRIGGER;
namespace button {
inline constexpr Uint8 A = SDL_GAMEPAD_BUTTON_SOUTH;
inline constexpr Uint8 B = SDL_GAMEPAD_BUTTON_EAST;
inline constexpr Uint8 X = SDL_GAMEPAD_BUTTON_WEST;
inline constexpr Uint8 Y = SDL_GAMEPAD_BUTTON_NORTH;
inline constexpr Uint8 Back = SDL_GAMEPAD_BUTTON_BACK;
inline constexpr Uint8 Guide = SDL_GAMEPAD_BUTTON_GUIDE;
inline constexpr Uint8 Start = SDL_GAMEPAD_BUTTON_START;
inline constexpr Uint8 LeftStick = SDL_GAMEPAD_BUTTON_LEFT_STICK;
inline constexpr Uint8 RightStick = SDL_GAMEPAD_BUTTON_RIGHT_STICK;
inline constexpr Uint8 LeftShoulder = SDL_GAMEPAD_BUTTON_LEFT_SHOULDER;
inline constexpr Uint8 RightShoulder = SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER;
inline constexpr Uint8 DpadUp = SDL_GAMEPAD_BUTTON_DPAD_UP;
inline constexpr Uint8 DpadDown = SDL_GAMEPAD_BUTTON_DPAD_DOWN;
inline constexpr Uint8 DpadLeft = SDL_GAMEPAD_BUTTON_DPAD_LEFT;
inline constexpr Uint8 DpadRight = SDL_GAMEPAD_BUTTON_DPAD_RIGHT;
}

// X11 / Wayland primary selection: what is selected is pasted by a middle
// click elsewhere. Other platforms paste the clipboard instead.
inline constexpr bool kMiddleClickPastesPrimary =
#if defined(__linux__) && !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
    true;
#else
    false;
#endif

inline void set_primary_selection(const std::string& text) {
  SDL_SetPrimarySelectionText(text.c_str());
}

inline std::string primary_selection() {
  std::string out;
  if (char* s = SDL_GetPrimarySelectionText()) {
    out = s;
    SDL_free(s);
  }
  return out;
}

inline std::string clipboard() {
  std::string out;
  if (char* s = SDL_GetClipboardText()) {
    out = s;
    SDL_free(s);
  }
  return out;
}

inline Gamepad* open_first_gamepad() {
  int count = 0;
  SDL_JoystickID* ids = SDL_GetGamepads(&count);
  if (!ids) return nullptr;
  Gamepad* gamepad = nullptr;
  for (int i = 0; i < count && !gamepad; ++i)
    gamepad = SDL_OpenGamepad(ids[i]);
  SDL_free(ids);
  return gamepad;
}

inline const char* gamepad_name(Gamepad* gamepad) {
  return SDL_GetGamepadName(gamepad);
}

inline void close_gamepad(Gamepad* gamepad) {
  SDL_CloseGamepad(gamepad);
}

inline SDL_JoystickID gamepad_id(Gamepad* gamepad) {
  return SDL_GetGamepadID(gamepad);
}

inline Sint16 gamepad_axis(Gamepad* gamepad, GamepadAxis axis) {
  return SDL_GetGamepadAxis(gamepad, axis);
}

inline bool gamepad_button(Gamepad* gamepad, Uint8 button_id) {
  return SDL_GetGamepadButton(gamepad, static_cast<SDL_GamepadButton>(button_id));
}

// SDL3 flattened SDL_KeyboardEvent.keysym. Keep the reader's key logic
// independent of the SDL event ABI.
inline SDL_Keycode keycode(const SDL_Event& event) {
  return event.key.key;
}

inline void set_keycode(SDL_Event& event, SDL_Keycode code) {
  event.key.key = code;
}

inline SDL_Keymod keymod(const SDL_Event& event) {
  return static_cast<SDL_Keymod>(event.key.mod);
}

inline SDL_Scancode scancode(const SDL_Event& event) {
  return event.key.scancode;
}

// Gamepad A/B emit real SDL mouse events so the document and ImGui receive
// identical clicks. SDL3 uses floating-point positions and a `down` flag.
inline void push_mouse_button(SDL_Window* window, Uint8 button_id, bool down,
                              int x, int y) {
  SDL_Event event{};
  event.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
  event.button.down = down;
  event.button.x = static_cast<float>(x);
  event.button.y = static_cast<float>(y);
  event.button.button = button_id;
  event.button.clicks = 1;
  event.button.windowID = SDL_GetWindowID(window);
  SDL_PushEvent(&event);
}

inline void push_mouse_motion(SDL_Window* window, int x, int y,
                              bool left_down, bool right_down) {
  SDL_Event event{};
  event.type = SDL_EVENT_MOUSE_MOTION;
  event.motion.x = static_cast<float>(x);
  event.motion.y = static_cast<float>(y);
  event.motion.xrel = 0;
  event.motion.yrel = 0;
  event.motion.windowID = SDL_GetWindowID(window);
  event.motion.state = 0;
  if (left_down) event.motion.state |= SDL_BUTTON_LMASK;
  if (right_down) event.motion.state |= SDL_BUTTON_RMASK;
  SDL_PushEvent(&event);
}

enum class EventKind {
  Other,
  Quit,
  WindowResized,
  DropFile,
  DropText,
  MouseWheel,
  MouseButtonDown,
  MouseButtonUp,
  MouseMotion,
  TextInput,
  FingerDown,
  FingerMotion,
  FingerUp,
  GamepadAdded,
  GamepadRemoved,
  GamepadButtonDown,
  GamepadButtonUp,
  KeyDown,
  KeyUp,
  RenderReset,
};

// Corner resize cursors name the corner being dragged: some cursor themes
// draw the double-arrow diagonals as a single corner, so ResizeSE asks for the
// bottom-right one explicitly.
enum class SystemCursor {
  Arrow, Hand, ResizeEW, ResizeNS, ResizeNW, ResizeNE, ResizeSW, ResizeSE, Move
};

inline SDL_Cursor* create_system_cursor(SystemCursor kind) {
  switch (kind) {
    case SystemCursor::Arrow: return SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_DEFAULT);
    case SystemCursor::Hand: return SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_POINTER);
    case SystemCursor::ResizeEW: return SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_EW_RESIZE);
    case SystemCursor::ResizeNS: return SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NS_RESIZE);
    case SystemCursor::ResizeNW: return SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NW_RESIZE);
    case SystemCursor::ResizeNE: return SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_NE_RESIZE);
    case SystemCursor::ResizeSW: return SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_SW_RESIZE);
    case SystemCursor::ResizeSE: return SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_SE_RESIZE);
    case SystemCursor::Move: return SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_MOVE);
  }
  return nullptr;
}

// A cursor from 0xAARRGGBB pixels (straight alpha); null when unsupported.
inline SDL_Cursor* create_color_cursor(const uint32_t* argb, int w, int h,
                                       int hot_x, int hot_y) {
  SDL_Surface* surface = SDL_CreateSurfaceFrom(
      w, h, SDL_PIXELFORMAT_ARGB8888, const_cast<uint32_t*>(argb), w * 4);
  if (!surface) return nullptr;
  SDL_Cursor* cursor = SDL_CreateColorCursor(surface, hot_x, hot_y);
  SDL_DestroySurface(surface);
  return cursor;
}

inline void destroy_cursor(SDL_Cursor* cursor) {
  SDL_DestroyCursor(cursor);
}

inline std::string base_path() {
  // SDL3 caches the path internally and retains ownership.
  const char* path = SDL_GetBasePath();
  return path ? path : "";
}

inline bool open_url(const char* url) {
  return SDL_OpenURL(url);
}

inline std::string runtime_version() {
  const int version = SDL_GetVersion();
  return std::to_string(SDL_VERSIONNUM_MAJOR(version)) + "." +
         std::to_string(SDL_VERSIONNUM_MINOR(version)) + "." +
         std::to_string(SDL_VERSIONNUM_MICRO(version));
}

inline const char* renderer_name(SDL_Renderer* renderer) {
  return SDL_GetRendererName(renderer);
}

inline int touch_device_count() {
  int count = 0;
  SDL_TouchID* devices = SDL_GetTouchDevices(&count);
  SDL_free(devices);
  return count;
}

inline EventKind event_kind(const SDL_Event& event) {
  switch (event.type) {
    case SDL_EVENT_QUIT:
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED: return EventKind::Quit;
    case SDL_EVENT_WINDOW_RESIZED: return EventKind::WindowResized;
    case SDL_EVENT_DROP_FILE: return EventKind::DropFile;
    case SDL_EVENT_DROP_TEXT: return EventKind::DropText;
    case SDL_EVENT_MOUSE_WHEEL: return EventKind::MouseWheel;
    case SDL_EVENT_MOUSE_BUTTON_DOWN: return EventKind::MouseButtonDown;
    case SDL_EVENT_MOUSE_BUTTON_UP: return EventKind::MouseButtonUp;
    case SDL_EVENT_MOUSE_MOTION: return EventKind::MouseMotion;
    case SDL_EVENT_TEXT_INPUT: return EventKind::TextInput;
    case SDL_EVENT_FINGER_DOWN: return EventKind::FingerDown;
    case SDL_EVENT_FINGER_MOTION: return EventKind::FingerMotion;
    case SDL_EVENT_FINGER_UP: return EventKind::FingerUp;
    case SDL_EVENT_GAMEPAD_ADDED: return EventKind::GamepadAdded;
    case SDL_EVENT_GAMEPAD_REMOVED: return EventKind::GamepadRemoved;
    case SDL_EVENT_GAMEPAD_BUTTON_DOWN: return EventKind::GamepadButtonDown;
    case SDL_EVENT_GAMEPAD_BUTTON_UP: return EventKind::GamepadButtonUp;
    case SDL_EVENT_KEY_DOWN: return EventKind::KeyDown;
    case SDL_EVENT_KEY_UP: return EventKind::KeyUp;
    case SDL_EVENT_RENDER_TARGETS_RESET:
    case SDL_EVENT_RENDER_DEVICE_RESET: return EventKind::RenderReset;
    default: return EventKind::Other;
  }
}

inline Uint8 gamepad_event_button(const SDL_Event& event) {
  return event.gbutton.button;
}

inline SDL_JoystickID gamepad_event_id(const SDL_Event& event) {
  return event.gdevice.which;
}

inline std::string take_drop_data(SDL_Event& event) {
  // SDL3 owns the data for file and text drops, and frees it after the event.
  return event.drop.data ? event.drop.data : "";
}

inline std::string take_drop_filename(SDL_Event& event) {
  return take_drop_data(event);
}

// Window coordinates of a file or text drop.
inline std::pair<int, int> drop_position(const SDL_Event& event) {
  return {static_cast<int>(event.drop.x), static_cast<int>(event.drop.y)};
}

inline SDL_TouchID touch_id(const SDL_TouchFingerEvent& finger) {
  return finger.touchID;
}

inline SDL_FingerID finger_id(const SDL_TouchFingerEvent& finger) {
  return finger.fingerID;
}

// Milliseconds on the SDL_GetTicks clock. SDL3 stores the touch time in
// nanoseconds; the fling estimate needs the event's time, not the time the
// sample is later handled.
inline Uint32 finger_ticks(const SDL_TouchFingerEvent& finger) {
  return static_cast<Uint32>(finger.timestamp / 1000000ull);
}

inline bool init_video_and_gamepads() {
  return SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_GAMEPAD);
}

inline void enable_gamepad_events() {
  SDL_SetGamepadEventsEnabled(true);
}

inline SDL_Window* create_window(const char* title, int w, int h,
                                 bool fullscreen, bool hidden = false) {
  SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE;
#ifndef __EMSCRIPTEN__
  // Draw at the output's real resolution: without it a scaled Wayland
  // output (sway at 1.5) gets a buffer at the logical size that the
  // compositor stretches, blurring all text. The app then works in pixels
  // (window_pixel_size, events_to_pixels) and takes the scale as ui_scale.
  flags |= SDL_WINDOW_HIGH_PIXEL_DENSITY;
#endif
  if (fullscreen) flags |= SDL_WINDOW_FULLSCREEN;
  if (hidden) flags |= SDL_WINDOW_HIDDEN;
  SDL_Window* window = SDL_CreateWindow(title, w, h, flags);
  if (window && !fullscreen)
    SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);
  return window;
}

inline bool show_window(SDL_Window* window) {
  return SDL_ShowWindow(window);
}

// The window's drawable size in pixels: the app's coordinate space.
inline void window_pixel_size(SDL_Window* window, int* w, int* h) {
  SDL_GetWindowSizeInPixels(window, w, h);
}

// Pixels per window coordinate (1 unless the window has a high pixel
// density backbuffer on a scaled output).
inline float window_pixel_density(SDL_Window* window) {
  const float d = window ? SDL_GetWindowPixelDensity(window) : 1.f;
  return d > 0.f ? d : 1.f;
}

// Mouse, wheel and drop positions arrive in window coordinates; convert
// them to pixels in place. Finger positions stay normalized (0..1).
inline void event_to_pixels(SDL_Window* window, SDL_Event& ev) {
  const float d = window_pixel_density(window);
  if (d == 1.f) return;
  switch (ev.type) {
    case SDL_EVENT_MOUSE_MOTION:
      ev.motion.x *= d;
      ev.motion.y *= d;
      ev.motion.xrel *= d;
      ev.motion.yrel *= d;
      break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
    case SDL_EVENT_MOUSE_BUTTON_UP:
      ev.button.x *= d;
      ev.button.y *= d;
      break;
    case SDL_EVENT_MOUSE_WHEEL:
      ev.wheel.mouse_x *= d;
      ev.wheel.mouse_y *= d;
      break;
    case SDL_EVENT_DROP_BEGIN:
    case SDL_EVENT_DROP_FILE:
    case SDL_EVENT_DROP_TEXT:
    case SDL_EVENT_DROP_COMPLETE:
    case SDL_EVENT_DROP_POSITION:
      ev.drop.x *= d;
      ev.drop.y *= d;
      break;
    default: break;
  }
}

inline SDL_Renderer* create_renderer(SDL_Window* window) {
  SDL_Renderer* renderer = SDL_CreateRenderer(window, nullptr);
  if (renderer) SDL_SetRenderVSync(renderer, 1);
  return renderer;
}

inline SDL_FRect float_rect(const SDL_Rect& r) {
  return {static_cast<float>(r.x), static_cast<float>(r.y),
          static_cast<float>(r.w), static_cast<float>(r.h)};
}

inline void fill_rect(SDL_Renderer* renderer, const SDL_Rect* rect) {
  const SDL_FRect r = rect ? float_rect(*rect) : SDL_FRect{};
  SDL_RenderFillRect(renderer, rect ? &r : nullptr);
}

inline void draw_rect(SDL_Renderer* renderer, const SDL_Rect* rect) {
  const SDL_FRect r = rect ? float_rect(*rect) : SDL_FRect{};
  SDL_RenderRect(renderer, rect ? &r : nullptr);
}

inline void draw_line(SDL_Renderer* renderer, int x1, int y1, int x2, int y2) {
  SDL_RenderLine(renderer, static_cast<float>(x1), static_cast<float>(y1),
                 static_cast<float>(x2), static_cast<float>(y2));
}

inline void draw_point(SDL_Renderer* renderer, int x, int y) {
  SDL_RenderPoint(renderer, static_cast<float>(x), static_cast<float>(y));
}

inline void copy(SDL_Renderer* renderer, SDL_Texture* texture,
                 const SDL_Rect* src, const SDL_Rect* dst) {
  const SDL_FRect s = src ? float_rect(*src) : SDL_FRect{};
  const SDL_FRect d = dst ? float_rect(*dst) : SDL_FRect{};
  SDL_RenderTexture(renderer, texture, src ? &s : nullptr, dst ? &d : nullptr);
}

// Document glyphs and the pane scroll-blit cache are 1:1 pixel textures.
// SDL's default scale mode is LINEAR; on GLES (Android) that re-filters
// every texture→texture copy and softens text after a few scrolls.
inline void set_nearest(SDL_Texture* texture) {
  if (!texture) return;
  SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_NEAREST);
}

inline void set_clip_rect(SDL_Renderer* renderer, const SDL_Rect* rect) {
  SDL_SetRenderClipRect(renderer, rect);
}

inline void get_clip_rect(SDL_Renderer* renderer, SDL_Rect* rect) {
  SDL_GetRenderClipRect(renderer, rect);
}

inline bool clip_enabled(SDL_Renderer* renderer) {
  return SDL_RenderClipEnabled(renderer);
}

inline bool target_supported(SDL_Renderer* renderer) {
  // SDL3 removed the capability query. Try creating the target texture;
  // a failure there is already handled by the caller.
  (void)renderer;
  return true;
}

inline bool intersect_rect(const SDL_Rect* a, const SDL_Rect* b,
                           SDL_Rect* result) {
  return SDL_GetRectIntersection(a, b, result);
}

inline SDL_Surface* rgba_surface_from(void* pixels, int w, int h, int pitch) {
  return SDL_CreateSurfaceFrom(w, h, SDL_PIXELFORMAT_RGBA32, pixels, pitch);
}

inline void destroy_surface(SDL_Surface* surface) {
  SDL_DestroySurface(surface);
}

inline bool save_bmp(SDL_Surface* surface, const char* filename) {
  return SDL_SaveBMP(surface, filename);
}

// SDL3 reports mouse position in floating-point window coordinates. The
// current hit-testing code still uses integer window coordinates.
inline void mouse_position(int* x, int* y) {
  float fx = 0.f, fy = 0.f;
  SDL_GetMouseState(&fx, &fy);
  const float d = window_pixel_density(SDL_GetMouseFocus());
  if (x) *x = static_cast<int>(fx * d);
  if (y) *y = static_cast<int>(fy * d);
}

// The left mouse button is held (drags that outlive their press event).
inline bool left_button_down() {
  return (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON_LMASK) != 0;
}

// Keep existing 32-bit timing fields. SDL_GetTicks() returns 64 bits;
// narrowing preserves the wrap-safe deadline test.
inline Uint32 ticks() { return static_cast<Uint32>(SDL_GetTicks()); }

inline int cpu_count() {
  return SDL_GetNumLogicalCPUCores();
}

inline bool ticks_passed(Uint32 now, Uint32 deadline) {
  return static_cast<Sint32>(deadline - now) <= 0;
}

inline void renderer_output_size(SDL_Renderer* renderer, int* w, int* h) {
  SDL_GetCurrentRenderOutputSize(renderer, w, h);
}

inline bool fullscreen(SDL_Window* window) {
  return (SDL_GetWindowFlags(window) & SDL_WINDOW_FULLSCREEN) != 0;
}

inline void set_fullscreen(SDL_Window* window, bool enabled) {
  SDL_SetWindowFullscreen(window, enabled);
}

inline void show_cursor(bool shown) {
  if (shown)
    SDL_ShowCursor();
  else
    SDL_HideCursor();
}

inline void start_text_input(SDL_Window* window) {
  SDL_StartTextInput(window);
}

inline void stop_text_input(SDL_Window* window) {
  SDL_StopTextInput(window);
}

// Sound output (app_audio.cpp): a float32 stream at the source's rate and
// channel count; SDL converts to the device. `fill` runs on SDL's audio
// thread and must write `frames` × channels floats. The AudioOut must stay
// where it is while open (SDL holds its address).
//
// A paused AudioOut holds no sound device. SDL keeps a device running (and
// feeding silence) for as long as it is open, even with every stream on it
// paused, and on Android a running output keeps the phone awake. So pausing
// closes the device and resuming opens it again; SDL3 keeps the queued data
// in the stream in between.
using AudioFill = void (*)(void* user, float* out, int frames);
struct AudioOut {
  SDL_AudioStream* stream = nullptr;
  SDL_AudioDeviceID dev = 0;  // while playing
  float* scratch = nullptr;  // SDL3 asks for bytes, we hand it floats
  int scratch_frames = 0;
  AudioFill fill = nullptr;
  void* user = nullptr;
  int rate = 0;
  int channels = 0;
};

inline bool audio_out_open(const AudioOut& out) {
  return out.stream != nullptr;
}

inline void audio_out_callback(void* user, SDL_AudioStream* stream,
                               int additional, int /*total*/) {
  auto* out = static_cast<AudioOut*>(user);
  const int frame_bytes = static_cast<int>(sizeof(float)) * out->channels;
  int frames = additional / frame_bytes;
  while (frames > 0) {
    const int n = frames < out->scratch_frames ? frames : out->scratch_frames;
    out->fill(out->user, out->scratch, n);
    SDL_PutAudioStreamData(stream, out->scratch, n * frame_bytes);
    frames -= n;
  }
}

// Prepares playback, paused (no device held yet). False with SDL_GetError()
// set when the stream cannot be created.
inline bool open_audio_out(AudioOut& out, int rate, int channels,
                           AudioFill fill, void* user) {
  out.fill = fill;
  out.user = user;
  out.rate = rate;
  out.channels = channels;
  if (!SDL_WasInit(SDL_INIT_AUDIO) && !SDL_InitSubSystem(SDL_INIT_AUDIO))
    return false;
  const SDL_AudioSpec spec{SDL_AUDIO_F32, channels, rate};
  out.stream = SDL_CreateAudioStream(&spec, nullptr);
  if (!out.stream) return false;
  if (!SDL_SetAudioStreamGetCallback(out.stream, audio_out_callback, &out)) {
    SDL_DestroyAudioStream(out.stream);
    out.stream = nullptr;
    return false;
  }
  out.scratch_frames = 2048;
  out.scratch = new float[static_cast<size_t>(out.scratch_frames) * channels];
  return true;
}

// Starts (opens the device) or stops (closes it; the callback is not
// running when this returns). False when no device would open.
inline bool pause_audio_out(AudioOut& out, bool pause) {
  if (!out.stream) return false;
  if (pause) {
    if (out.dev) {
      SDL_UnbindAudioStream(out.stream);
      SDL_CloseAudioDevice(out.dev);
      out.dev = 0;
    }
    return true;
  }
  if (out.dev) return true;
  const SDL_AudioSpec spec{SDL_AUDIO_F32, out.channels, out.rate};
  out.dev = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec);
  if (!out.dev) return false;
  if (!SDL_BindAudioStream(out.dev, out.stream)) {
    SDL_CloseAudioDevice(out.dev);
    out.dev = 0;
    return false;
  }
  return true;
}

// Drops what the device still holds (after a seek); the callback refills it.
inline void flush_audio_out(AudioOut& out) {
  if (out.stream) SDL_ClearAudioStream(out.stream);
}

// Stops the callback (it is not running when this returns) and closes.
inline void close_audio_out(AudioOut& out) {
  pause_audio_out(out, true);
  if (out.stream) SDL_DestroyAudioStream(out.stream);
  out.stream = nullptr;
  delete[] out.scratch;
  out.scratch = nullptr;
}

}  // namespace xanatoo::sdl
