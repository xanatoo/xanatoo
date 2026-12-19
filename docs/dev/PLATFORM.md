# Platforms, ports and versioning

Developer notes split out of `AGENTS.md`: versioning, Windows / Emscripten
ports, the SDL3 transition and Android.

## Versioning

- gamepkgstd `VERSIONING.md` (`~/projects/gamepkgstd`): the top-level
  `VERSION` file is the only place the version is written; on master it
  always ends in `-dev`. Nix builds report `<VERSION>.<revCount>+g<rev>`
  through `-DPROJECT_VERSION_FULL`. CMake writes that into
  `generated/xanatoo/build_version.hpp`, which only `version.cpp`
  includes, so a new string rebuilds that file (`--version`,
  `about:`, Android `versionName`). The Android APK build writes the
  same header in `mk/android/scripts/build-apk.sh` (ndk-build has no
  CMake `configure_file`) and adds `generated/` to the include path. The dev shell exports that same
  string as `XANATOO_VERSION`; `xanatoo-configure` passes it and
  `xanatoo-build` reconfigures when the CMake cache disagrees, so
  `nix develop -c xanatoo-run` matches a package build of that tree.
  It is fixed when the shell starts. A dirty tree has no
  `self.revCount` (the flake writes `.0+`); the shell fills the count
  with `git rev-list --count HEAD`. The flake also passes
  `self.lastModified` as `-DXANATOO_REVISION_DATE` (`YYYY-MM-DD`, UTC),
  shown next to the version on `about:`. Never hard-code a version elsewhere.

## Ports and SDL3

- Windows and Emscripten default to `XANATOO_MINIMAL_PORT=ON` (no FontConfig
  or thumtoo). On Windows that is all it removes: SQLite and every network
  service stay, over Winsock (`socket.hpp`) and Mbed TLS with the Windows
  root store plus the bundled `certs/ca-bundle.crt`; `nix/windows.nix` brings
  SQLite, Mbed TLS and libsecp256k1. Emscripten also loses SQLite and the TLS
  clients; the flake's WebAssembly build gets SQLite, thumtoo and the
  CORS-capable services back through `XANATOO_WASM_DEPS_ROOT` /
  `XANATOO_WASM_CRYPTO_ROOT`.
  The web main loop uses `emscripten_set_main_loop_arg` and preloaded `/data`.
  Video and the audio types without a built-in decoder play in an HTML
  `<video>` element over the canvas (`src/html_video.cpp`); MP3, FLAC, Ogg
  Vorbis and WAV stay on the built-in player.
  Windows paths come from SDL. Maintain the feature guards and bundled font
  fallback. The authoritative cross-target packages are in `flake.nix` with
  `nix/windows.nix` and `nix/wasm.nix`. GitHub must build these exact flake
  outputs, never an independent CMake recipe. Build and limitations:
  `docs/PORTS.md`.
- SDL3 is the window, input and renderer backend on Linux, Windows,
  WebAssembly, Android and R36S, with the first-party single-window ImGui
  platform/renderer adapter (`src/imgui_sdl3.cpp`). Render, window,
  surface, time, mouse, input events, gamepads, cursor and SDL diagnostic
  operations go through `xanatoo/sdl.hpp`; `checks.sdl3-api` compiles this
  bridge with real SDL3 headers.
- `packages.x86_64-linux.xanatoo-aarch64-linux` (and `-unwrapped`) is
  `packages.aarch64-linux.default` cross-compiled, so it skips qemu:
  `nix build .#xanatoo-aarch64-linux`. `mkXanatoo` / `mkWrapped` in
  `flake.nix` are shared with the native build (its derivations stay
  byte-identical). Only the compiler is cross — pkgsCross GCC re-wrapped
  around the native aarch64 glibc — while every library, libstdc++ and the
  wrapper's bash / font / pandoc come from the native aarch64 package set.
  The closure is the native one from the binary cache; plain `pkgsCross`
  would rebuild ~400 dependencies. Uncached aarch64 inputs (the pinned
  MuPDF) still build natively, once. No tests (cross); left out of
  `nix flake check`.
- The R36S app uses `arkos-cross-gcc` from `nix/r36s.nix`. GCC
  and its target runtimes are built against the arm64 eoan sysroot so the
  app can use current C++ headers while keeping glibc 2.30 as the dynamic
  baseline. The driver links libstdc++ and libgcc statically.
  SDL3 is built for KMS/DRM with X11 disabled, and the app disables the
  optional X11 drag-and-drop integration. The packages are `xanatoo-r36s`,
  `xanatoo-r36s-portmaster` and `xanatoo-r36s-portmaster-zip`. `sdl3-r36s`
  is the cross-built SDL3 library shipped in the port folder.
- X11 (Linux, SDL3): `platform_window_ready` installs an Xlib error handler,
  resolved with `dlopen(RTLD_NOLOAD)` from SDL's libX11 (no X11 headers or
  link), that drops XInput `BadDevice` errors. SDL 3.4 queries a device after
  its hierarchy event; when it is already gone (USB hub power cycling) Xlib's
  default handler would exit. All other errors chain to the previous handler.
  Upstream report: `docs/bugreports/sdl3-x11-xi-baddevice.md`.
- X11 startup: create the SDL window hidden and show it immediately before
  presenting the first frame. This keeps the unpainted client area offscreen
  during initialization and first-frame layout.
- HiDPI (SDL3, not Emscripten): the window has `SDL_WINDOW_HIGH_PIXEL_DENSITY`
  and the app works in drawable pixels. `win_w` / `win_h` come from
  `sdl::window_pixel_size`, `run_frame` scales mouse / wheel / drop events
  with `sdl::event_to_pixels` (fingers stay normalized), `mouse_position`
  scales too, and ImGui gets the pixel size with framebuffer scale 1. The
  desktop default `ui_scale` is `SDL_GetWindowDisplayScale`. Without this a
  Wayland output at a fractional scale (sway `scale 1.5` on the iRULU
  tablet) got a buffer at the logical size, stretched by the compositor.
  Not followed yet: moving the window to a display with another scale.

## Android

- In the gallery grid and single-image view, Android Back walks the view's
  navigation history. The gallery's Up control goes to the containing page.
- On Linux, `nix develop .#android` provides incremental configure, build
  and install commands over the live checkout. Staging and the NDK object
  tree persist in `XANATOO_ANDROID_BUILD_DIR` (default
  `/tmp/xanatoo-android-build`). Packaged builds share the recipe in
  `nix/android.nix` and `mk/android/`. Append an ABI suffix to
  `.#xanatoo-android` or `.#xanatoo-android-install` to build and package
  only that ABI. See `docs/ANDROID.md`.
- Built with `XANATOO_FONTCONFIG=0`, SQLite (amalgamation) and the network
  clients on Mbed TLS; keep code compiling with `-DXANATOO_FONTCONFIG=OFF`
  and `-DXANATOO_TLS=mbedtls` (desktop CMake accepts both). New `src/*.cpp`
  files are picked up by `mk/android/app/jni/Android.mk` automatically;
  OpenSSL-only files must be excluded in `build-apk.sh` like
  `tls_openssl.cpp`.
- Images: thumtoo is an ndk-build module (`mk/android/thumtoo/Android.mk`,
  sources from `external/thumtoo`, no MuPDF / DjVu / unarr / curl) over
  prebuilt C libraries (libvips, glib, libarchive, codecs) that
  `nix/android-imagelibs.nix` cross-builds per ABI with nixpkgs' Android
  set (NDK 27, plain C, so they link into the NDK 29 build) and merges into
  one `libimagedeps.a`; `nix build .#imagedeps-android`.
- Video: `media_android.cpp` (AMediaExtractor + AMediaCodec, `-lmediandk`
  in `Android.mk`); the decoder's picture layout is logged
  ("video decoder output: …") for devices that show garbled colours.
  `AMediaExtractor_setDataSource(url)` goes through Java: the worker
  thread attaches via `SDL_AndroidGetJNIEnv()` first (Android 5 crashes
  on a NULL JNIEnv instead of failing). HLS (`.m3u8`) uses the shared
  FFmpeg backend in the Media panel. `nix/android-ffmpeg.nix` builds the
  static HLS libraries per ABI with the same NDK as the app. The APK's
  existing Mbed TLS module and bundled CA roots handle HTTPS.
- Text to speech uses the installed system speech engine and lets users
  choose from the engine's voices and adjust its speech rate. The Java bridge
  calls `TextToSpeech.synthesizeToFile` (API 21) for each sentence, waits for
  `UtteranceProgressListener`, and returns the
  private-cache WAV to the same player used on Linux. A missing or
  unusable engine is reported in the Text to Speech panel. Android 5.1
  gets sentence highlighting from the clip boundaries.
- Background playback: Android disables SDL's pause-time event and audio
  suspension. The player still advances, drains due video frames and checks
  for the end of playback while the window is hidden. It retains the latest
  picture and uploads it after SDL restores the rendering context.
  The activity requests a media playback foreground service while an item
  loads or plays. It stops the service on pause, completion, error or Stop.
  The Android task owns the player and its service.
- Resume: SDL keeps the EGL context across pause (no
  `RENDER_DEVICE_RESET`), but the pane rasters are render targets and
  their contents do not survive the unbind or a surface resize. The page
  is then noise until a scroll redraws it; chrome is painted every frame.
  SDL does not queue `DID_ENTER_BACKGROUND` / `DID_ENTER_FOREGROUND` (event
  watchers only, on the SDL thread, around the unbind and restore).
  `android_lifecycle_watch` records them. The next foreground frame drops
  the rasters and redraws. A queued resize or render reset does the same.
  While paused, `run_frame` does not draw: a draw with the context unbound
  would recreate the raster and mark it valid without storing the page.
  Paused, ended or stopped sound closes the SDL audio device (an open
  AAudio stream plays silence and keeps the device awake), and the screen
  stays on only during video, so the phone can sleep after playback.
- Downloads: a finished file is copied out of private storage into the
  public Downloads collection. Android 5.1–9 register it with
  `DownloadManager` (system notification, Downloads app,
  `WRITE_EXTERNAL_STORAGE` up to API 28). Android 10+ inserts it through
  `MediaStore.Downloads` and posts a notification on the Downloads channel.
  Progress uses a low-importance notification while the transfer runs.
  The panel Open action loads that file in xanatoo, including a PDF saved
  before viewing. See `docs/DOWNLOADS.md`.
- Updates: Help → Check for Updates and the optional daily startup check
  share `AndroidUpdater`. It streams the APK into a PackageInstaller session
  and waits for the activity to resume before opening Settings or Android's
  installation confirmation.
- Soft keyboard: `platform_request_keyboard` (SDL_StartTextInput) when an
  ImGui text field gains focus (`Ui::prepare_render`) **or** a focused one
  is tapped again — the user may have hidden the keyboard while the field
  kept focus. Caret placement in an editable document requests it too.
  SDL 3.4 can cache the keyboard as shown based on the input connection
  accepting text. After SDL's request, the activity checks actual IME
  visibility on API 30+ and can request the keyboard again through SDL's
  existing editor. Older Android versions retry through the input method
  manager. To check recovery on a device, dismiss the keyboard and
  tap the same field again, then repeat after backgrounding and resuming
  the app. Verify that typing still reaches the focused field.
  The SDL3 ImGui backend takes the pointer position from touch button
  presses, including repeated taps at a position where SDL omits motion.
- Test on the device: `adb logcat -s xanatoo` shows std::cout / std::cerr.

## Website and downloads

The website <https://xanatoo.github.io/> is built from `website/`
(`index.html`, `images/`, scripts) by `nix/site.nix`; the
`xanatoo/xanatoo.github.io` repository only holds the deploy workflow.

- `.#release-<target>` (android, r36s, win64, win32, wasm): the exact
  release asset plus `<target>.json` (version, rev, revCount, lastModified
  from the flake's `self`, and `file`, the asset's name). Names carry the
  version (`+` → `-`) and platform: `xanatoo-<v>-android-universal.apk`,
  `-windows-x86_64.zip`, `-windows-i686.zip`, `-wasm32.tar.gz`; only R36S
  stays `xanatoo.zip` (the name PortMaster's `port.json` gives). The site
  serves `downloads/<file>` and links them through `@file-<target>@`;
  Android also publishes standalone APKs with the suffixes `-arm64-v8a`,
  `-armeabi-v7a`, and `-x86_64` before `.apk`. Its release metadata lists
  these under `additionalFiles` and uses the universal APK for `file`.
  `publish-build.sh` deletes superseded assets once the new json is up;
  `fetch-builds.sh` still reads older records (no `file`: the old fixed
  names). `website/404.html` (Pages serves it for missing paths) sends old
  or outdated `downloads/*.apk|zip` links to `/#download`.
- The browser edition on Pages relies on `wasm/coi-sw.js` for cross-origin
  isolation (`docs/PORTS.md`); `assemble.sh` fails if the page registers it
  but the build lacks the file.
- CI (`artifacts.yml`) builds each target as its own matrix job. On master a
  success runs `nix run .#publish-build -- continuous <target> dist`, which
  swaps that target's assets on the `continuous` prerelease (temporary
  upload, then delete + rename; skips if the release already holds a newer
  revCount). Release asset lookup consumes the full API output so the
  producer can finish even when the match appears early. The workflow
  then triggers the site's `pages.yml` with the secret
  `SITE_DISPATCH_TOKEN` (fine-grained, xanatoo.github.io, Actions read and
  write). A failed target keeps its previous assets and download.
- `pages.yml` runs `nix run github:xanatoo/xanatoo#site-from-release -- site`:
  `website/fetch-builds.sh` takes each target from the release, or from the
  live site when the release lacks it, then `website/assemble.sh` fills in
  the page. Page-only pushes (`website/**`) skip check / artifacts and only
  trigger a deploy (`website.yml`); the site also redeploys nightly.
- The updater reads `downloads/versions/android.json` for the APK filename
  and commit timestamp (the APK's versionCode). The site also derives
  `android-update.json` from that record for older app builds.
- Local: `nix build .#site` builds every target from this tree (slow, all
  cross builds); `nix run .#site-from-release -- out && nix run .#site-serve -- out`
  previews page edits against the published builds.
- Page text: feature claims follow `README.md` and `TODO.md`; do not
  describe planned passage or revision features as available. The page's
  development note describes certificate checking (`docs/TLS.md`) and
  links `docs/SERVICE_STATUS.md`; keep the Windows / browser claims in
  line with `docs/PORTS.md`.
