// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke
// Network and process side of bot_wall.hpp: the OpenAlex lookup and the
// headless browser run. See docs/BOT_WALLS.md.
#include "xanatoo/bot_wall.hpp"

#include "xanatoo/http_url.hpp"
#include "xanatoo/paths.hpp"
#include "xanatoo/transfer_meter.hpp"
#include "xanatoo/util.hpp"
#include "xanatoo/version.hpp"

#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
#include "xanatoo/https.hpp"
#endif

#if defined(XANATOO_HTTPS) && XANATOO_HTTPS && \
    (defined(__linux__) || defined(__APPLE__)) && \
    !defined(__ANDROID__) && !defined(__EMSCRIPTEN__)
#define XANATOO_HEADLESS_BROWSER 1
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <mutex>
#include <poll.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
extern char** environ;
#else
#define XANATOO_HEADLESS_BROWSER 0
#endif

namespace xanatoo {

std::string open_access_lookup(std::string_view doi, std::string_view blocked_host) {
#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
  if (doi.empty()) return {};
  std::string err;
  const auto r = https_get_follow(openalex_work_url(doi), user_agent("open access lookup"), &err);
  if (!r || r->status != 200) return {};
  return openalex_open_copy(r->body, blocked_host);
#else
  (void)doi;
  (void)blocked_host;
  return {};
#endif
}

#if XANATOO_HEADLESS_BROWSER
namespace {

bool is_executable(const std::string& path) {
  struct stat st{};
  return ::stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode) &&
         ::access(path.c_str(), X_OK) == 0;
}

// Runs one browser at a time: a second instance on the same profile would
// hand its URL to the first and exit.
std::mutex g_headless_mutex;

}  // namespace
#endif

std::string find_headless_browser() {
#if XANATOO_HEADLESS_BROWSER
  // Chromium and Chrome: --dump-dom prints the rendered page. Firefox's
  // headless mode can only take screenshots; Brave's --dump-dom hangs
  // without output (Brave 1.100), so it is not used.
  static constexpr const char* kNames[] = {
      "chromium", "chromium-browser", "google-chrome-stable", "google-chrome"};
  const char* path_env = std::getenv("PATH");
  const std::string path = path_env ? path_env : "/usr/bin:/bin";
  for (const char* name : kNames) {
    for (size_t start = 0; start <= path.size();) {
      size_t end = path.find(':', start);
      if (end == std::string::npos) end = path.size();
      const std::string dir = path.substr(start, end - start);
      if (!dir.empty() && is_executable(dir + "/" + name)) return dir + "/" + name;
      start = end + 1;
    }
  }
#if defined(__APPLE__)
  for (const char* app : {"/Applications/Chromium.app/Contents/MacOS/Chromium",
                          "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"})
    if (is_executable(app)) return app;
#endif
#endif
  return {};
}

std::optional<std::string> headless_fetch(std::string_view url, std::string* err) {
  auto fail = [&](std::string msg) -> std::optional<std::string> {
    if (err) *err = std::move(msg);
    return std::nullopt;
  };
#if XANATOO_HEADLESS_BROWSER
  if (!starts_with_ci(url, "http://") && !starts_with_ci(url, "https://"))
    return fail("headless: only http(s) pages");
  const std::string browser = find_headless_browser();
  if (browser.empty())
    return fail("No headless browser found: install Chromium (for example "
                "nixpkgs#chromium) and make sure it is on PATH");
  const std::string cache = cache_dir();
  if (cache.empty()) return fail("headless browser: no cache directory for its profile");
  const std::string profile = cache + "/headless-chromium";
  if (!ensure_dir(profile)) return fail("headless browser: cannot create " + profile);

  std::lock_guard<std::mutex> lock(g_headless_mutex);
  if (transfer_cancelled()) return fail(transfer_cancelled_error());

  const std::vector<std::string> args = headless_browser_args(browser, profile, url);
  std::vector<char*> argv;
  for (const std::string& a : args) argv.push_back(const_cast<char*>(a.c_str()));
  argv.push_back(nullptr);

  // A development shell's LD_LIBRARY_PATH (nix develop) makes the browser
  // load libraries it was not built against; it does not need ours.
  std::vector<char*> envp;
  for (char** e = environ; e && *e; ++e)
    if (std::strncmp(*e, "LD_LIBRARY_PATH=", 16) != 0) envp.push_back(*e);
  envp.push_back(nullptr);

  int out[2];
  if (::pipe(out) != 0) return fail(std::string("pipe: ") + std::strerror(errno));
  ::fcntl(out[0], F_SETFD, FD_CLOEXEC);

  posix_spawn_file_actions_t fa;
  posix_spawn_file_actions_init(&fa);
  posix_spawn_file_actions_addopen(&fa, 0, "/dev/null", O_RDONLY, 0);
  posix_spawn_file_actions_adddup2(&fa, out[1], 1);
  posix_spawn_file_actions_addopen(&fa, 2, "/dev/null", O_WRONLY, 0);
  posix_spawn_file_actions_addclose(&fa, out[1]);
  posix_spawnattr_t attr;
  posix_spawnattr_init(&attr);
  // Its own process group, so a stop ends the browser's helpers too; and
  // plain signal handling: the worker thread blocks SIGCHLD, and a browser
  // that inherits that never notices its own helpers ending (it hangs).
  posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETPGROUP | POSIX_SPAWN_SETSIGMASK |
                                      POSIX_SPAWN_SETSIGDEF);
  posix_spawnattr_setpgroup(&attr, 0);
  sigset_t none, all;
  sigemptyset(&none);
  sigfillset(&all);
  posix_spawnattr_setsigmask(&attr, &none);
  posix_spawnattr_setsigdefault(&attr, &all);
  pid_t pid = -1;
  const int rc = ::posix_spawn(&pid, browser.c_str(), &fa, &attr, argv.data(), envp.data());
  posix_spawn_file_actions_destroy(&fa);
  posix_spawnattr_destroy(&attr);
  ::close(out[1]);
  if (rc != 0) {
    ::close(out[0]);
    return fail("cannot start " + browser + ": " + std::strerror(rc));
  }

  constexpr size_t kMaxBytes = 12 * 1024 * 1024;
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(60);
  std::string html;
  std::string problem;
  int status = 0;
  bool exited = false;
  for (;;) {
    if (transfer_cancelled()) {
      problem = transfer_cancelled_error();
      break;
    }
    if (std::chrono::steady_clock::now() > deadline) {
      problem = "headless browser timed out";
      break;
    }
    pollfd p{out[0], POLLIN, 0};
    const int n = ::poll(&p, 1, 100);
    if (n < 0 && errno == EINTR) continue;
    if (n < 0) {
      problem = std::string("poll: ") + std::strerror(errno);
      break;
    }
    if (n == 0) {
      // Gone, and nothing more to read: a helper that inherited the pipe
      // (crash handler) may keep it open, so EOF alone is not enough.
      if (exited) break;
      exited = ::waitpid(pid, &status, WNOHANG) == pid;
      continue;
    }
    char buf[64 * 1024];
    const ssize_t got = ::read(out[0], buf, sizeof buf);
    if (got < 0 && errno == EINTR) continue;
    if (got <= 0) break;  // end of output
    if (html.size() + static_cast<size_t>(got) > kMaxBytes) {
      problem = "page exceeds 12 MiB text limit";
      break;
    }
    html.append(buf, static_cast<size_t>(got));
    meter_bytes(static_cast<size_t>(got));
  }
  ::close(out[0]);
  // Its helpers too (also the ones that outlived it).
  ::kill(-pid, SIGKILL);
  while (!exited && ::waitpid(pid, &status, 0) < 0 && errno == EINTR) {
  }
  if (!problem.empty()) return fail(problem);
  if (html.empty()) {
    if (WIFEXITED(status))
      return fail("headless browser printed nothing (exit " +
                  std::to_string(WEXITSTATUS(status)) + ")");
    return fail("headless browser printed nothing");
  }
  return html;
#else
  (void)url;
  return fail("headless browser loads need a Linux or macOS desktop build");
#endif
}

}  // namespace xanatoo
