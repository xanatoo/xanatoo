// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

#include <string>

struct SDL_Window;

// Platform glue that has no desktop equivalent. Everything is a no-op off
// Android; see docs/ANDROID.md.

namespace xanatoo {

// Before SDL_Init: hints (trap the Back key). After: on Android set the
// user directories (paths.hpp) to internal storage, point HOME / TMPDIR
// there, and unpack the APK's data files (examples, help, style sheets,
// icons) into <internal>/assets, the data directory, when their stamp
// changed.
void platform_pre_init();
void platform_init();

// Once the window exists: on X11 ignore XInput BadDevice errors. SDL queries
// a newly added input device (XIQueryDevice) after the hierarchy event; a
// device that vanished meanwhile (USB hub power cycling) makes Xlib's
// default error handler exit the process. Every other X error still goes
// to the previous handler. A no-op on other platforms and video drivers.
void platform_window_ready(SDL_Window* window);

// Enable or disable Android update checks; a no-op on other platforms.
void platform_auto_updates(bool enabled);
void platform_check_for_update();
#ifdef __ANDROID__
void platform_media_active(bool active);
#endif

// The document took a tap / an ImGui text field gained focus: bring up the
// on-screen keyboard (Android); desktop keeps text input on permanently.
void platform_request_keyboard(SDL_Window* window);
// Text entry finished (URL committed): hide the on-screen keyboard (Android).
void platform_release_keyboard(SDL_Window* window);

// Desktop starts text input once at launch; Android waits for a tap so the
// on-screen keyboard does not cover the page on start.
bool platform_text_input_at_start();

// Chrome / default zoom base when --ui-scale is not given: Android uses the
// display density (dpi / 160, quarter steps, at least 1); desktop 1; R36S .75.
float platform_default_ui_scale(SDL_Window* window);

// Android copies a finished download into the public Downloads collection
// and posts the system download notification. Other platforms already save
// in the user-visible downloads directory, so this is a no-op there.
bool platform_publishes_downloads();

enum class DownloadStorageAccess { Ready, Ask, Denied };

// Ready: a publish can write the public Downloads collection. Ask: the
// user has not answered the storage permission yet. Denied: they refused,
// so the private file stays the one xanatoo opens.
DownloadStorageAccess platform_download_storage();
void platform_request_download_storage();

struct PublishedDownload {
  bool ok = false;
  std::string path;   // empty: published, but keep the staging path to open
  std::string error;  // set when ok is false
};

// Blocking copy into Downloads. Call it off the UI thread. `name` is the
// display name, `mime` may be empty, `url` is the source address.
PublishedDownload platform_publish_download(const std::string& path,
                                           const std::string& name,
                                           const std::string& mime,
                                           const std::string& url);

// One ongoing notification for the transfer in progress. `per_mille` is
// 0..1000, or -1 when the length is unknown. No-op off Android.
void platform_show_download_progress(const std::string& name,
                                    const std::string& detail, int per_mille);
void platform_hide_download_progress();

}  // namespace xanatoo
