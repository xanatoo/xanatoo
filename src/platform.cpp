// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/platform.hpp"
#include "xanatoo/paths.hpp"

#include "xanatoo/sdl.hpp"

#include <cmath>
#include <optional>
#include <filesystem>
#include <thread>

#ifdef __ANDROID__
#include <android/log.h>
#include <jni.h>
#include <unistd.h>

#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <streambuf>
#include <string>
#endif

#if defined(__linux__) && !defined(__ANDROID__) && defined(XANATOO_SDL3) && XANATOO_SDL3
#define XANATOO_X11_GUARD 1
#include <dlfcn.h>
#include <cstdio>
#include <cstring>
#endif

namespace xanatoo {

#ifdef __ANDROID__

namespace {

namespace fs = std::filesystem;

std::thread::id g_ui_thread;

// JNI for one call. A worker thread is attached by SDL and detached here;
// the UI thread stays attached because SDL keeps using it.
struct AndroidCall {
  JNIEnv* env = nullptr;
  jobject activity = nullptr;
  bool frame = false;
  bool detach = false;
  JavaVM* vm = nullptr;

  AndroidCall() {
    const bool worker = std::this_thread::get_id() != g_ui_thread;
#if defined(XANATOO_SDL3) && XANATOO_SDL3
    env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
#else
    env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
#endif
    if (!env) return;
    if (worker && env->GetJavaVM(&vm) == JNI_OK && vm) detach = true;
    if (env->PushLocalFrame(16) < 0) {
      if (env->ExceptionCheck()) env->ExceptionClear();
      return;
    }
    frame = true;
#if defined(XANATOO_SDL3) && XANATOO_SDL3
    activity = static_cast<jobject>(SDL_GetAndroidActivity());
#else
    activity = static_cast<jobject>(SDL_AndroidGetActivity());
#endif
  }

  ~AndroidCall() {
    if (!env) return;
    if (env->ExceptionCheck()) env->ExceptionClear();
    if (frame) env->PopLocalFrame(nullptr);
    if (detach && vm) vm->DetachCurrentThread();
  }

  explicit operator bool() const { return env && activity && frame; }

  jbyteArray bytes(const std::string& s) const {
    const auto n = static_cast<jsize>(s.size());
    jbyteArray array = env->NewByteArray(n);
    if (array && n > 0)
      env->SetByteArrayRegion(array, 0, n, reinterpret_cast<const jbyte*>(s.data()));
    return array;
  }

  std::string utf(jstring str) const {
    if (!str) return {};
    const char* chars = env->GetStringUTFChars(str, nullptr);
    std::string out = chars ? chars : "";
    if (chars) env->ReleaseStringUTFChars(str, chars);
    return out;
  }

  jmethodID method(const char* name, const char* signature) const {
    jclass cls = env->GetObjectClass(activity);
    return cls ? env->GetMethodID(cls, name, signature) : nullptr;
  }
};

// std::cout / std::cerr → logcat (tag "xanatoo"), one entry per line.
class LogcatBuf : public std::streambuf {
 public:
  explicit LogcatBuf(int prio) : prio_(prio) {}

 protected:
  int overflow(int c) override {
    if (c == EOF) return 0;
    if (c == '\n') {
      flush_line();
    } else {
      line_.push_back(static_cast<char>(c));
    }
    return c;
  }
  // std::cerr is unit-buffered (flush after every <<): keep collecting until
  // the newline so one message stays one logcat entry.
  int sync() override { return 0; }

 private:
  void flush_line() {
    __android_log_write(prio_, "xanatoo", line_.c_str());
    line_.clear();
  }
  int prio_;
  std::string line_;
};

// Whole asset (or any SDL_RWops path) as a string; empty when missing.
std::string read_asset(const std::string& path) {
#if defined(XANATOO_SDL3) && XANATOO_SDL3
  SDL_IOStream* rw = SDL_IOFromFile(path.c_str(), "rb");
#else
  SDL_RWops* rw = SDL_RWFromFile(path.c_str(), "rb");
#endif
  if (!rw) return {};
  std::string data;
  char buf[16384];
#if defined(XANATOO_SDL3) && XANATOO_SDL3
  size_t n;
  while ((n = SDL_ReadIO(rw, buf, sizeof(buf))) > 0) data.append(buf, n);
  SDL_CloseIO(rw);
#else
  size_t n;
  while ((n = SDL_RWread(rw, buf, 1, sizeof(buf))) > 0) data.append(buf, n);
  SDL_RWclose(rw);
#endif
  return data;
}

std::string read_file(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  std::ostringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

// assets/xanatoo/MANIFEST: first line a stamp (version + content hash),
// then one relative path per line. Copy everything when the stamp differs
// from the last unpacked one (user edits to shipped files are overwritten
// on upgrade; their own files are left alone).
void unpack_assets(const fs::path& dest) {
  const std::string manifest = read_asset("xanatoo/MANIFEST");
  if (manifest.empty()) {
    SDL_Log("xanatoo: no assets/xanatoo/MANIFEST in the APK");
    return;
  }
  const fs::path stamp_file = dest / "MANIFEST";
  if (read_file(stamp_file) == manifest) return;
  std::istringstream lines(manifest);
  std::string rel;
  std::getline(lines, rel);  // stamp
  int count = 0;
  while (std::getline(lines, rel)) {
    if (rel.empty()) continue;
    const std::string data = read_asset("xanatoo/" + rel);
    const fs::path out = dest / rel;
    std::error_code ec;
    fs::create_directories(out.parent_path(), ec);
    std::ofstream f(out, std::ios::binary | std::ios::trunc);
    f.write(data.data(), static_cast<std::streamsize>(data.size()));
    if (f) ++count;
  }
  std::ofstream(stamp_file, std::ios::binary | std::ios::trunc) << manifest;
  SDL_Log("xanatoo: unpacked %d data files to %s", count, dest.c_str());
}

// Context.getCacheDir() (gamepkgstd DIR-5); SDL2 has no wrapper for it.
std::string android_cache_dir() {
#if defined(XANATOO_SDL3) && XANATOO_SDL3
  auto* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
  auto activity = static_cast<jobject>(SDL_GetAndroidActivity());
#else
  auto* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
  auto activity = static_cast<jobject>(SDL_AndroidGetActivity());
#endif
  if (!env || !activity) return {};
  std::string out;
  jclass cls = env->GetObjectClass(activity);
  jmethodID get_cache =
      env->GetMethodID(cls, "getCacheDir", "()Ljava/io/File;");
  jobject file = get_cache ? env->CallObjectMethod(activity, get_cache) : nullptr;
  if (file) {
    jclass file_cls = env->GetObjectClass(file);
    jmethodID abs =
        env->GetMethodID(file_cls, "getAbsolutePath", "()Ljava/lang/String;");
    auto str = abs ? static_cast<jstring>(env->CallObjectMethod(file, abs))
                   : nullptr;
    if (str) {
      const char* chars = env->GetStringUTFChars(str, nullptr);
      if (chars) out = chars;
      env->ReleaseStringUTFChars(str, chars);
      env->DeleteLocalRef(str);
    }
    env->DeleteLocalRef(file_cls);
    env->DeleteLocalRef(file);
  }
  if (env->ExceptionCheck()) env->ExceptionClear();
  env->DeleteLocalRef(cls);
  env->DeleteLocalRef(activity);
  return out;
}

}  // namespace

void platform_pre_init() {
  g_ui_thread = std::this_thread::get_id();
  // Back arrives as SDLK_AC_BACK instead of finishing the activity (which
  // would drop unsaved edits); handle_event treats it like Escape, and like
  // history Back where Escape has nothing to close.
  SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");
#if defined(XANATOO_SDL3) && XANATOO_SDL3
  // SDL otherwise suspends both the event pump and the audio devices.
  SDL_SetHint(SDL_HINT_ANDROID_BLOCK_ON_PAUSE, "0");
#endif
}

void platform_init() {
  g_ui_thread = std::this_thread::get_id();
  static LogcatBuf out_buf(ANDROID_LOG_INFO), err_buf(ANDROID_LOG_WARN);
  std::cout.rdbuf(&out_buf);
  std::cerr.rdbuf(&err_buf);

  // User directories in the app's private storage (gamepkgstd DIR-5):
  // <internal>/{config,state,data}, the cache in Context.getCacheDir().
#if defined(XANATOO_SDL3) && XANATOO_SDL3
  const char* internal = SDL_GetAndroidInternalStoragePath();
#else
  const char* internal = SDL_AndroidGetInternalStoragePath();
#endif
  if (!internal) return;
  const fs::path home = internal;
  set_platform_dir(DirKind::Config, (home / "config").string());
  set_platform_dir(DirKind::State, (home / "state").string());
  set_platform_dir(DirKind::UserData, (home / "data").string());
  const std::string cache = android_cache_dir();
  set_platform_dir(DirKind::Cache,
                   cache.empty() ? (home / "cache").string() : cache);
  // No HOME / writable /tmp on Android otherwise (~ expansion, temp files).
  setenv("HOME", home.c_str(), 1);
  std::error_code ec;
  fs::create_directories(home / "tmp", ec);
  setenv("TMPDIR", (home / "tmp").c_str(), 1);

  // The APK's data files are the installed data directory.
  const fs::path assets = home / "assets";
  fs::create_directories(assets, ec);
  unpack_assets(assets);
  set_data_dir(assets.string(), "platform");
  // Documents saved under a relative name land in the user data directory.
  const std::string user = user_data_dir();
  if (ensure_dir(user) && chdir(user.c_str()) != 0)
    SDL_Log("xanatoo: chdir %s failed", user.c_str());
}

static void call_activity(const char* name, std::optional<bool> argument = {}) {
#if defined(XANATOO_SDL3) && XANATOO_SDL3
  auto* env = static_cast<JNIEnv*>(SDL_GetAndroidJNIEnv());
  auto activity = static_cast<jobject>(SDL_GetAndroidActivity());
#else
  auto* env = static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
  auto activity = static_cast<jobject>(SDL_AndroidGetActivity());
#endif
  if (!env || !activity) return;
  jclass cls = env->GetObjectClass(activity);
  jmethodID method = env->GetMethodID(cls, name, argument ? "(Z)V" : "()V");
  if (method) {
    if (argument) env->CallVoidMethod(activity, method, *argument ? JNI_TRUE : JNI_FALSE);
    else env->CallVoidMethod(activity, method);
  }
  if (env->ExceptionCheck()) {
    SDL_Log("xanatoo: Android activity call failed: %s", name);
    env->ExceptionClear();
  }
  env->DeleteLocalRef(cls);
  env->DeleteLocalRef(activity);
}

void platform_auto_updates(bool enabled) {
  call_activity("setAutoUpdates", enabled);
}

void platform_check_for_update() {
  call_activity("checkForUpdate");
}

void platform_media_active(bool active) {
  call_activity("setMediaActive", active);
}

void platform_request_keyboard(SDL_Window* window) {
  sdl::start_text_input(window);
#if defined(XANATOO_SDL3) && XANATOO_SDL3
  // Follow up on the UI thread after any editor setup SDL queued.
  call_activity("retrySoftKeyboard");
#endif
}
void platform_release_keyboard(SDL_Window* window) {
  sdl::stop_text_input(window);
}

bool platform_text_input_at_start() { return false; }

float platform_default_ui_scale(SDL_Window*) {
#if defined(XANATOO_SDL3) && XANATOO_SDL3
  const float scale = SDL_GetDisplayContentScale(SDL_GetPrimaryDisplay());
  return scale > 0.f ? scale : 1.f;
#else
  float ddpi = 0.f;
  if (SDL_GetDisplayDPI(0, &ddpi, nullptr, nullptr) != 0 || ddpi <= 0.f)
    return 1.f;
  const float s = std::round(ddpi / 160.f * 4.f) / 4.f;
  return s < 1.f ? 1.f : s;
#endif
}

bool platform_publishes_downloads() { return true; }

DownloadStorageAccess platform_download_storage() {
  AndroidCall jni;
  if (!jni) return DownloadStorageAccess::Denied;
  jmethodID method = jni.method("downloadStorageAccess", "()Ljava/lang/String;");
  if (!method) return DownloadStorageAccess::Denied;
  auto result = static_cast<jstring>(jni.env->CallObjectMethod(jni.activity, method));
  if (jni.env->ExceptionCheck()) {
    jni.env->ExceptionClear();
    return DownloadStorageAccess::Denied;
  }
  const std::string access = jni.utf(result);
  if (access == "ready") return DownloadStorageAccess::Ready;
  if (access == "ask") return DownloadStorageAccess::Ask;
  return DownloadStorageAccess::Denied;
}

void platform_request_download_storage() {
  AndroidCall jni;
  if (!jni) return;
  jmethodID method = jni.method("requestDownloadStorage", "()V");
  if (!method) return;
  jni.env->CallVoidMethod(jni.activity, method);
  if (jni.env->ExceptionCheck()) jni.env->ExceptionClear();
}

PublishedDownload platform_publish_download(const std::string& path,
                                           const std::string& name,
                                           const std::string& mime,
                                           const std::string& url) {
  PublishedDownload out;
  AndroidCall jni;
  if (!jni) {
    out.error = "Android is not available";
    return out;
  }
  jmethodID method = jni.method("publishDownload", "([B[B[B[B)Ljava/lang/String;");
  if (!method) {
    out.error = "publishDownload is missing";
    return out;
  }
  auto result = static_cast<jstring>(jni.env->CallObjectMethod(
      jni.activity, method, jni.bytes(path), jni.bytes(name), jni.bytes(mime),
      jni.bytes(url)));
  if (jni.env->ExceptionCheck()) {
    jni.env->ExceptionClear();
    out.error = "could not publish the download";
    return out;
  }
  const std::string reply = jni.utf(result);
  if (reply.rfind("path:", 0) == 0) {
    out.ok = true;
    out.path = reply.substr(5);
  } else if (reply == "keep") {
    out.ok = true;
  } else if (reply.rfind("error:", 0) == 0) {
    out.error = reply.substr(6);
  } else {
    out.error = reply.empty() ? "could not publish the download" : reply;
  }
  return out;
}

void platform_show_download_progress(const std::string& name,
                                    const std::string& detail, int per_mille) {
  AndroidCall jni;
  if (!jni) return;
  jmethodID method = jni.method("showDownloadProgress", "([B[BI)V");
  if (!method) return;
  jni.env->CallVoidMethod(jni.activity, method, jni.bytes(name), jni.bytes(detail),
                          per_mille);
  if (jni.env->ExceptionCheck()) jni.env->ExceptionClear();
}

void platform_hide_download_progress() {
  AndroidCall jni;
  if (!jni) return;
  jmethodID method = jni.method("hideDownloadProgress", "()V");
  if (!method) return;
  jni.env->CallVoidMethod(jni.activity, method);
  if (jni.env->ExceptionCheck()) jni.env->ExceptionClear();
}

#else

void platform_pre_init() {}
void platform_init() {
#ifdef _WIN32
  // SDL knows the per-user AppData location; HOME and XDG variables are
  // normally absent in a native Windows process.
  if (char* pref = SDL_GetPrefPath("Grumbel", "xanatoo")) {
    const std::filesystem::path base(pref);
    set_platform_dir(DirKind::Config, (base / "config").string());
    set_platform_dir(DirKind::State, (base / "state").string());
    set_platform_dir(DirKind::UserData, (base / "data").string());
    set_platform_dir(DirKind::Cache, (base / "cache").string());
    SDL_free(pref);
  }
#elif defined(__EMSCRIPTEN__)
  // /persist is the IndexedDB mount (mk/wasm/persist.js). The cache stays in
  // memory so that thumbnails and downloads do not fill the browser store.
  set_platform_dir(DirKind::Config, "/persist/config");
  set_platform_dir(DirKind::State, "/persist/state");
  set_platform_dir(DirKind::UserData, "/persist/data");
  set_platform_dir(DirKind::Cache, "/cache");
#endif
}
void platform_auto_updates(bool) {}
void platform_check_for_update() {}
void platform_request_keyboard(SDL_Window*) {}
void platform_release_keyboard(SDL_Window*) {}
bool platform_text_input_at_start() { return true; }
bool platform_publishes_downloads() { return false; }
DownloadStorageAccess platform_download_storage() { return DownloadStorageAccess::Ready; }
void platform_request_download_storage() {}
PublishedDownload platform_publish_download(const std::string&, const std::string&,
                                           const std::string&, const std::string&) {
  return {};
}
void platform_show_download_progress(const std::string&, const std::string&, int) {}
void platform_hide_download_progress() {}
float platform_default_ui_scale(SDL_Window* window) {
#if defined(XANATOO_R36S) && XANATOO_R36S
  (void)window;
  return 0.75f;  // 24 px toolbar icons on the 640×480 screen
#elif defined(XANATOO_SDL3) && XANATOO_SDL3
  // Pixel density × the desktop's content scale: 1.5 on a sway output at
  // scale 1.5, 2 on a Retina display, the Windows / Xft.dpi scale on X11.
  const float scale = window ? SDL_GetWindowDisplayScale(window) : 0.f;
  return scale > 0.f ? scale : 1.f;
#else
  (void)window;
  return 1.f;
#endif
}

#endif

#ifdef XANATOO_X11_GUARD
namespace {

// Xlib's XErrorEvent, declared here so the build needs no X11 headers and
// the binary no libX11 link: SDL loads libX11 itself (or links it), and
// these calls resolve against that copy. The layout is fixed X11 ABI.
struct XErrorEventAbi {
  int type;
  void* display;
  unsigned long resourceid;
  unsigned long serial;
  unsigned char error_code;
  unsigned char request_code;
  unsigned char minor_code;
};
using XErrorHandlerFn = int (*)(void*, XErrorEventAbi*);
using XSetErrorHandlerFn = XErrorHandlerFn (*)(XErrorHandlerFn);
using XQueryExtensionFn = int (*)(void*, const char*, int*, int*, int*);

XErrorHandlerFn g_prev_x_handler = nullptr;
int g_xi_opcode = -1;
int g_xi_bad_device = -1;  // XInput's first error + XI_BadDevice (0)

int x_error_handler(void* display, XErrorEventAbi* e) {
  if (e && e->request_code == g_xi_opcode && e->error_code == g_xi_bad_device) {
    std::fprintf(stderr,
                 "xanatoo: ignored X input error for vanished device 0x%lx\n",
                 e->resourceid);
    return 0;
  }
  return g_prev_x_handler ? g_prev_x_handler(display, e) : 0;
}

}  // namespace

void platform_window_ready(SDL_Window* window) {
  if (g_prev_x_handler || !window) return;
  const char* driver = SDL_GetCurrentVideoDriver();
  if (!driver || std::strcmp(driver, "x11") != 0) return;
  void* display = SDL_GetPointerProperty(SDL_GetWindowProperties(window),
                                         SDL_PROP_WINDOW_X11_DISPLAY_POINTER,
                                         nullptr);
  if (!display) return;
  // Only an already loaded libX11 (SDL's): never pull in a second copy.
  void* lib = dlopen("libX11.so.6", RTLD_LAZY | RTLD_NOLOAD);
  if (!lib) return;
  auto set_handler = reinterpret_cast<XSetErrorHandlerFn>(dlsym(lib, "XSetErrorHandler"));
  auto query_ext = reinterpret_cast<XQueryExtensionFn>(dlsym(lib, "XQueryExtension"));
  int opcode = 0, first_event = 0, first_error = 0;
  if (set_handler && query_ext &&
      query_ext(display, "XInputExtension", &opcode, &first_event, &first_error)) {
    g_xi_opcode = opcode;
    g_xi_bad_device = first_error;
    g_prev_x_handler = set_handler(x_error_handler);
  }
  dlclose(lib);  // NOLOAD handle: libX11 itself stays loaded
}
#else
void platform_window_ready(SDL_Window*) {}
#endif

}  // namespace xanatoo
