# Portable desktop and web builds

The Windows and WebAssembly packages use a reduced feature set. They run
the same document model, SDL3 rendering, FreeType typography, editor, and
hypertext navigation as the Linux application. Windows has the native
network clients and SQLite storage; the browser build brings what its fetch
and IndexedDB allow.

| | Windows (32/64-bit) | WebAssembly (flake build) |
|---|---|---|
| Network | every native service over Winsock + Mbed TLS ("Network on Windows") | browser fetch + WebSocket, CORS-open services and Nostr ("Network in the browser") |
| Storage | SQLite (revisions, history, bookmarks, cookies, Nostr) | SQLite in IndexedDB ("Storage") |
| PDF / DjVu / comics | no | page viewer through thumtoo |
| Remote images, downloads | native HTTP client | not yet |
| Pandoc, subprocesses, FontConfig | no | no |

`XANATOO_MINIMAL_PORT` defaults to **ON** for Windows (32- and 64-bit) and
Emscripten, and **OFF** elsewhere. On Windows it disables only FontConfig
and thumtoo/libvips. Elsewhere (Emscripten, or a minimal build on a Unix
host) it disables:

- FontConfig, SQLite and thumtoo/libvips (the WebAssembly build brings thumtoo
  and SQLite back, see below);
- the native TLS/HTTP clients (Gemini, Hacker News, Reddit, Lemmy, Nostr,
  feeds, Wikipedia, web pages, and remote ebooks; the WebAssembly build turns
  the CORS-capable ones back on over the browser's fetch);
- on Emscripten also the plain-TCP clients (Gopher, Finger, Spartan, Nex,
  NNTP). A minimal build on a Unix host keeps them.

A minimal Unix build needs only SDL and FreeType. Fonts
are loaded from `share/xanatoo/fonts/` (bundled DejaVu faces, Latin Modern
Math for TeX formulas); images fall
back to the built-in stb_image decoders. Local Markdown, Org, structured
documents, simplified HTML, direct EPUB import, editing, links, and the
document UI remain available. An external `http(s)` link can still open in
the system browser via SDL3. Pandoc subprocess imports are unavailable on
both ports.

### Network on Windows

All socket code goes through `xanatoo/socket.hpp` (`src/socket.cpp`): BSD
sockets on Unix, Winsock 2 on Windows, with a socket kept as an `int`
everywhere. TLS is Mbed TLS (`XANATOO_TLS` defaults to `mbedtls` on WIN32;
nixpkgs' OpenSSL does not cross-build for MinGW). Certificates are verified
against the Windows `ROOT` store plus the Mozilla bundle shipped as
`share/xanatoo/certs/ca-bundle.crt`. Nostr signing takes its randomness from
`BCryptGenRandom`. The HTTP cookie jar relies on the per-user AppData ACL
(the POSIX owner / 0600 check does not apply). Still off on Windows: thumtoo,
FontConfig, the pandoc import, speech-dispatcher text to speech (a Unix
socket), and the `headless:` bot-wall and LSP subprocesses.

## Canonical Nix builds and CI

The **flake is authoritative**. On an x86_64 Linux build host:

```sh
nix build -L .#xanatoo-win32-zip
nix build -L .#xanatoo-win64-zip
nix build -L .#xanatoo-wasm
nix run .#xanatoo-wasm  # serve the site at localhost:8765
nix flake check -L      # includes the platform packages and native tests
```

The Windows folder outputs are `.#xanatoo-win32` and `.#xanatoo-win64`;
the `-zip` outputs contain those folders. `.#sdl3-wasm` and
`.#freetype-wasm` expose the individual WebAssembly libraries for debugging.
`nix/wasm.nix` compiles SDL3 and FreeType from nixpkgs sources, offline. The
`XANATOO_WASM_*_ROOT` CMake options select these libraries without triggering
Emscripten port downloads.

`.github/workflows/check.yml` executes `nix flake check`;
`.github/workflows/artifacts.yml` builds the Android, R36S, Windows and web
flake outputs as independent jobs (`.#release-<target>`, `nix/site.nix`). On
master each successful job replaces its own assets on the rolling `continuous`
release and triggers the website deploy; a failed target keeps its previous
release assets and download (`docs/dev/PLATFORM.md`). There is no separate, drifting CI build recipe. The standalone commands below remain useful for development outside
Nix, but are not the source of truth for releases.

## Windows (MinGW-w64)

The flake cross-compiles both `x86_64` and `i686` with MinGW-w64 and links
directly to SDL3. All regular builds use the SDL3 application backend and the
small single-window ImGui adapter (`src/imgui_sdl3.cpp`). The shared
`xanatoo/sdl.hpp` boundary handles window startup, text input, timer/mouse
differences, surfaces, drawing, gamepads, keyboard/events, touch, cursors,
path ownership, and platform reporting. The SDL2 backend remains available
only by explicitly configuring `-DXANATOO_SDL3=OFF`.

```sh
nix build -L .#xanatoo-sdl3-native
# Or, without Nix, with SDL3 and FreeType development packages installed:
cmake -S . -B build/sdl3 -G Ninja -DXANATOO_SDL3=ON \
  -DXANATOO_MINIMAL_PORT=ON
cmake --build build/sdl3
```

`nix flake check -L` includes the native SDL3 package and the `sdl3-api`
compile-only bridge check. ImGui gamepad navigation and secondary viewports
are not supported by the minimal backend.

R36S/ArkOS uses the eoan arm64 sysroot with glibc 2.30. The cross toolchain
builds libstdc++ and libgcc against that sysroot and links them statically
into xanatoo. The PortMaster package bundles SDL3 with KMS/DRM support,
following the recipe from `Grumbel/sdl-jstest`.

```sh
nix build -L .#arkos-cross-gcc              # cross toolchain only
nix build -L .#sdl3-r36s                    # SDL3 library for ArkOS
nix build -L .#xanatoo-r36s                 # application
nix build -L .#xanatoo-r36s-portmaster-zip
```

The PortMaster bundle ships `libSDL3.so.0` and uses the regular launcher
without SDL2 preloading. The old SDL2 ABI package remains available under
the `xanatoo-r36s-sdl2*` names as a rollback option. R36S starts at 75% of
the regular toolbar/chrome scale to fit its 640×480 screen; Edit → Preferences
can change the saved UI scale.

For an alternative local MINGW64 (or MINGW32) shell, install the corresponding
`mingw-w64-...-gcc`, `cmake`, `ninja`, `pkgconf`, `SDL3`, `freetype`,
`sqlite3`, `mbedtls` and `libsecp256k1` packages and run:

```sh
cmake -S . -B build/windows -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/windows --parallel
cmake --install build/windows --prefix dist/windows
python mk/windows/collect_dlls.py dist/windows/bin/xanatoo.exe /mingw64/bin
```

Use `/mingw32/bin` when compiling for 32-bit Windows. The DLL collection
helper walks PE imports and copies all required **non-system** MinGW DLLs
beside `xanatoo.exe`. The distributable is `dist/windows/` in its entirety,
including `share/xanatoo` and `share/icons`, not just the executable. The
Windows state/config/cache directories use SDL's per-user preferences path;
`--portable` and individual directory overrides are still supported.

To run directly from the build tree, use `build/windows/xanatoo.exe`.

## WebAssembly (Emscripten)

Install the Emscripten SDK and Ninja, then build a static SDL3 library for
Emscripten using `mk/wasm/scripts/build-sdl3.sh`. Point CMake at that install:

```sh
SDL_SRC=/path/to/SDL PREFIX=/tmp/sdl3-wasm \
  bash mk/wasm/scripts/build-sdl3.sh
emcmake cmake -S . -B build/wasm -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DXANATOO_SDL3=ON -DXANATOO_WASM_SDL3_ROOT=/tmp/sdl3-wasm
cmake --build build/wasm --parallel
cmake --install build/wasm --prefix dist/web
python3 mk/wasm/scripts/serve.py dist/web 8000
```

Open `http://localhost:8000/`. The deployment includes `index.html`,
`xanatoo.js`, `xanatoo.wasm`, and `xanatoo.data`; serve all four from the
same directory. The last file preloads the welcome document, styles,
icons, and fallback fonts into `/data` in Emscripten's virtual filesystem.
It also includes every example document and its relative images, plus
`FORMAT.md`. The browser drives `run_frame()` via Emscripten's main loop, not
a blocking native SDL loop.

**Fixed-layout documents (PDF, DjVu, CBZ/CBR) in the browser.** With
`-DXANATOO_WASM_DEPS_ROOT=<prefix>` (the flake sets it; the prefix is
`.#imagelibs-wasm`, built by `mk/wasm/scripts/build-imagelibs.sh`) the Wasm
build keeps thumtoo: libvips, glib, libarchive, SQLite, MuPDF 1.28.5,
DjVuLibre and libunarr as static wasm32 libraries. They need **pthreads**
(thumtoo's tile workers, the page reader), so the page must be cross-origin
isolated: serve it with `Cross-Origin-Opener-Policy: same-origin` and
`Cross-Origin-Embedder-Policy: require-corp` (`mk/wasm/scripts/serve.py` and
`nix run .#xanatoo-wasm` do). Hosts that cannot send headers (GitHub Pages)
get them from `mk/wasm/coi-sw.js`, installed next to `index.html`: when the
page is not isolated, `shell.html` registers that service worker and reloads
once. The worker re-serves same-origin responses with COOP / COEP / CORP and
leaves cross-origin CORS fetches alone. The Emscripten `{{{ SCRIPT }}}` sits
in a `<template>` and is only inserted once `crossOriginIsolated` holds, so
the threaded runtime never starts (and fails) before the reload. No service
worker (private windows, plain `http://` off localhost) → a status message.
Test headless: nixpkgs `chromium --headless=new --enable-logging=stderr`
prints the console (unset `LD_LIBRARY_PATH` first if the shell leaks one).
While `xanatoo.js`, `xanatoo.wasm` and `xanatoo.data` download and the
runtime starts, `shell.html` covers the page with a loading screen. Its
bar follows Emscripten's `setStatus` byte counts and sweeps when a phase
has none. It goes away in `onRuntimeInitialized`.
`?url=ADDRESS` on the page address (`wasm/?url=hn:`) opens that address
instead of the welcome page, a second `url=` beside it: `shell.html` passes
them as the command-line paths (`Module.arguments`, after `--`). Any
address works that the command line takes; the service worker's reload
keeps the query. A relative path is relative to `/`, not `/data`.
The "Open file…" button and drops on
the canvas copy a file into `/upload` of the virtual filesystem and open it
(`xanatoo_web_open`, `main.cpp`); nothing is uploaded anywhere. Glib is
patched for Emscripten's libc (stubs for `pthread_getname_np`,
`pthread_getaffinity_np`, `posix_spawnp`, `res_query`).

**Storage.** The config, state and user-data directories are
`/persist/{config,state,data}` (`platform_init`, `platform.cpp`), an
Emscripten IDBFS mount set up by `mk/wasm/persist.js` (`--pre-js`,
`-lidbfs.js`). It is loaded from IndexedDB before `main()` runs (a run
dependency), so SQLite (`XANATOO_SQLITE`, from the deps prefix) finds its
stores. It is written back every 5 s and when the page is hidden.
IDBFS copies whole files whose mtime changed, so a busy `nostr.sqlite` is
rewritten on each pass. Nothing is written back if loading failed, because
a write back mirrors the mount and would delete the stored copy. That is
also why it does not use IDBFS `autoPersist`. Kept: settings, bookmarks,
history, revisions, drafts, the side store, Nostr accounts and cache. The
cache directory is `/cache` in memory. Each page load starts a new session
(`--new-session`), so the address decides what opens. Two tabs of the same
site each load their own copy and the last one to write back wins. Files
opened with "Open file…" stay in `/upload` in memory: a save goes there
and is lost on reload, and there is no export yet. Video and audio the built-in decoders lack
(MP4, WebM, M4A, …) play in one HTML `<video>` element laid over the
canvas on the Media panel's picture (`src/html_video.cpp`). A remote file
plays only when the browser will load that URL; a file opened from disk
is read from the virtual filesystem into a blob URL. HLS and DASH are
not played in the page. Native file dialogs,
host-file imports and subprocesses are not available.

## Network in the browser

With `XANATOO_WASM_DEPS_ROOT` (the pthreads build above) the Wasm build turns
on the web reader, Wikipedia, Hacker News, feeds, Lemmy, Matrix (the
Client-Server API requires CORS), the video sites, the forums and Nostr.
Mastodon, GitHub / GitLab and the Internet Archive need only `https.hpp`,
so they are always included. Measured CORS per service:
`docs/SERVICE_STATUS.md`.
`src/https_wasm.cpp` replaces the socket / TLS client behind `https.hpp` with
`emscripten_fetch` (`-sFETCH=1`, synchronous, so every request runs on a
worker thread: `app_fetch.cpp` spawns threads when pthreads exist).

The browser's rules apply:

- **CORS.** A site is readable only if it sends `Access-Control-Allow-Origin`.
  Measured: Wikipedia REST, HN (Firebase + Algolia) and the
  `archive.org/wayback/available` lookup are open; ordinary web pages and
  `web.archive.org` snapshots are not. A refused request shows "request failed
  or blocked by the browser" (the browser does not say why).
- No `User-Agent` / `Host` control; redirects are followed by the browser
  (`final_url` = requested URL); only CORS-safelisted response headers are seen.
- No raw sockets: Gemini stays off, and so do Reddit and YouTube (no
  CORS). Ebooks are on (native EPUB reader, no pandoc), but only work for
  hosts that send CORS headers.
- Nostr uses the browser's WebSocket (`emscripten/websocket.h`,
  `-lwebsocket.js`; the WASM half of `ws_connect` in `nostr.cpp`).
  WebSockets have no CORS check, so every relay is reachable. The calls are
  proxied to the main thread and the callbacks run there. They fill a
  queue that the fetch worker waits on (8 s to connect, 5 s per message,
  like the native socket timeouts). With
  `-DXANATOO_WASM_CRYPTO_ROOT` (the flake passes `.#crypto-wasm`: Mbed
  TLS 3.6 and libsecp256k1 built with `-pthread`) signatures are checked
  and accounts can sign and post as on the desktop. Key generation reads
  `getentropy` (`crypto.getRandomValues`). Without that prefix Nostr is
  read-only and only event id hashes are checked. Test the crypto in Node:
  compile `tests/nostr_verify_tests.cpp` with `em++ -pthread
  -sPROXY_TO_PTHREAD -sALLOW_MEMORY_GROWTH` (NIP-49 scrypt needs more than
  16 MB) against the prefix.
- Forums: Stack Exchange and Bluesky send CORS headers. Discourse and
  Flarum depend on the instance. Lobsters, Digg, LessWrong and 4chan refuse.
- Remote images and downloads still do not work (`app_images.cpp`,
  `download.cpp` assume files and a worker pool).
- Cross-origin isolation (COEP `require-corp`) is compatible with CORS fetches.

Next: an opt-in CORS proxy prefix for sites without CORS.

## Verification and further work

Run the minimal profile on Linux to exercise most shared code without either
cross-compiler:

```sh
cmake -S . -B build/minimal -G Ninja -DXANATOO_MINIMAL_PORT=ON \
  -DCMAKE_BUILD_TYPE=Release
cmake --build build/minimal --parallel
ctest --test-dir build/minimal --output-on-failure
./build/minimal/xanatoo --new-session --no-save
```

Cross-build verification still requires those toolchains; native Linux checks do not prove
the Windows or WebAssembly binaries will run.

Next steps: run each artifact on its actual platform, fix any platform-specific
compiler/runtime issues; implement browser file export, remote images and
downloads in the browser; try the Windows network services on real Windows
(so far checked under Wine: HTTPS with verification, a refused self-signed
host, Gopher). Do not
disable `XANATOO_MINIMAL_PORT` on these targets unless their dependencies and
platform implementations have been validated.
