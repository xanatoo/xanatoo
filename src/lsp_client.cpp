// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/lsp_client.hpp"

#include "xanatoo/lsp.hpp"

#if (defined(__linux__) || defined(__APPLE__)) && !defined(__ANDROID__) && \
    !defined(__EMSCRIPTEN__)
#define XANATOO_LSP 1
#include <atomic>
#include <climits>
#include <cerrno>
#include <chrono>
#include <condition_variable>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fcntl.h>
#include <mutex>
#include <poll.h>
#include <pthread.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>
extern char** environ;
#else
#define XANATOO_LSP 0
#endif

namespace xanatoo::lsp {

#if XANATOO_LSP

struct Process {
  pid_t pid = -1;
  int in = -1;   // the server's stdin (we write)
  int out = -1;  // the server's stdout (we read)
  std::thread writer, reader;
  std::mutex mutex;
  std::condition_variable wake;
  std::deque<std::string> to_send;  // framed
  std::vector<std::string> received;
  std::atomic<bool> stop{false};
  std::atomic<bool> alive{true};
  std::string why;  // guarded by mutex

  void fail(std::string reason) {
    std::lock_guard<std::mutex> lock(mutex);
    if (why.empty()) why = std::move(reason);
    alive = false;
  }

  ~Process() {
    {
      std::lock_guard<std::mutex> lock(mutex);
      if (alive) {  // the polite end; the answer to shutdown is not awaited
        to_send.push_back(frame(request(INT32_MAX, "shutdown", "null")));
        to_send.push_back(frame(notification("exit", "null")));
      }
      stop = true;
    }
    wake.notify_all();
    if (writer.joinable()) writer.join();  // flushes shutdown / exit first
    if (in >= 0) ::close(in);
    // A polite server exits after `exit`; give it a moment, then end it.
    int status = 0;
    bool gone = pid <= 0;
    for (int i = 0; !gone && i < 20; ++i) {
      gone = ::waitpid(pid, &status, WNOHANG) == pid;
      if (!gone) std::this_thread::sleep_for(std::chrono::milliseconds(25));
    }
    if (!gone) {
      ::kill(pid, SIGTERM);
      for (int i = 0; !gone && i < 20; ++i) {
        gone = ::waitpid(pid, &status, WNOHANG) == pid;
        if (!gone) std::this_thread::sleep_for(std::chrono::milliseconds(25));
      }
      if (!gone) {
        ::kill(pid, SIGKILL);
        ::waitpid(pid, &status, 0);
      }
    }
    if (reader.joinable()) reader.join();
    if (out >= 0) ::close(out);
  }
};

namespace {

bool is_executable(const std::string& path) {
  struct stat st{};
  return ::stat(path.c_str(), &st) == 0 && S_ISREG(st.st_mode) &&
         ::access(path.c_str(), X_OK) == 0;
}

void write_loop(Process* p) {
  // A server that died makes write() raise SIGPIPE; here it only fails.
  sigset_t set;
  sigemptyset(&set);
  sigaddset(&set, SIGPIPE);
  pthread_sigmask(SIG_BLOCK, &set, nullptr);
  for (;;) {
    std::string msg;
    {
      std::unique_lock<std::mutex> lock(p->mutex);
      p->wake.wait(lock, [&] { return p->stop || !p->to_send.empty(); });
      if (p->to_send.empty()) return;  // stopping, all written
      msg = std::move(p->to_send.front());
      p->to_send.pop_front();
    }
    // Non-blocking with poll, so a server that stopped reading cannot hold
    // the app at exit for more than a second.
    size_t done = 0;
    auto give_up = std::chrono::steady_clock::time_point::max();
    while (done < msg.size()) {
      if (p->stop && give_up == std::chrono::steady_clock::time_point::max())
        give_up = std::chrono::steady_clock::now() + std::chrono::seconds(1);
      if (std::chrono::steady_clock::now() > give_up) return;
      pollfd pfd{p->in, POLLOUT, 0};
      const int r = ::poll(&pfd, 1, 100);
      if (r < 0 && errno != EINTR) {
        p->fail(std::string("poll: ") + std::strerror(errno));
        return;
      }
      if (r <= 0) continue;
      const ssize_t n = ::write(p->in, msg.data() + done, msg.size() - done);
      if (n < 0 && (errno == EINTR || errno == EAGAIN)) continue;
      if (n <= 0) {
        p->fail(std::string("write: ") + std::strerror(errno));
        return;
      }
      done += static_cast<size_t>(n);
    }
  }
}

void read_loop(Process* p) {
  Reader reader;
  char buf[64 * 1024];
  for (;;) {
    pollfd pfd{p->out, POLLIN, 0};
    const int n = ::poll(&pfd, 1, 100);
    if (n < 0 && errno == EINTR) continue;
    if (n < 0) {
      p->fail(std::string("poll: ") + std::strerror(errno));
      return;
    }
    if (n == 0) {
      if (p->stop) return;
      continue;
    }
    const ssize_t got = ::read(p->out, buf, sizeof buf);
    if (got < 0 && errno == EINTR) continue;
    if (got <= 0) {
      p->fail("the server exited");
      return;
    }
    reader.feed(std::string_view(buf, static_cast<size_t>(got)));
    std::vector<std::string> bodies;
    while (auto body = reader.next()) bodies.push_back(std::move(*body));
    if (reader.broken) {
      p->fail("unreadable server output");
      return;
    }
    if (!bodies.empty()) {
      std::lock_guard<std::mutex> lock(p->mutex);
      for (auto& b : bodies) p->received.push_back(std::move(b));
    }
  }
}

}  // namespace

bool supported() { return true; }
int64_t client_pid() { return static_cast<int64_t>(::getpid()); }

std::string find_program(const std::string& name) {
  if (name.empty()) return {};
  if (name.find('/') != std::string::npos) return is_executable(name) ? name : "";
  const char* path_env = std::getenv("PATH");
  const std::string path = path_env ? path_env : "/usr/bin:/bin";
  for (size_t start = 0; start <= path.size();) {
    size_t end = path.find(':', start);
    if (end == std::string::npos) end = path.size();
    const std::string dir = path.substr(start, end - start);
    if (!dir.empty() && is_executable(dir + "/" + name)) return dir + "/" + name;
    start = end + 1;
  }
  return {};
}

std::shared_ptr<Process> spawn_server(const std::vector<std::string>& argv,
                                      const std::string& cwd,
                                      const std::string& log_path,
                                      std::string* err) {
  auto fail = [&](std::string msg) -> std::shared_ptr<Process> {
    if (err) *err = std::move(msg);
    return nullptr;
  };
  if (argv.empty()) return fail("no server command");
  const std::string exe = find_program(argv[0]);
  if (exe.empty()) return fail(argv[0] + " is not installed (not on PATH)");

  std::vector<char*> args;
  for (const std::string& a : argv) args.push_back(const_cast<char*>(a.c_str()));
  args.push_back(nullptr);
  // A development shell's LD_LIBRARY_PATH (nix develop) makes the server
  // load libraries it was not built against.
  std::vector<char*> envp;
  for (char** e = environ; e && *e; ++e)
    if (std::strncmp(*e, "LD_LIBRARY_PATH=", 16) != 0) envp.push_back(*e);
  envp.push_back(nullptr);

  int in[2], out[2];
  if (::pipe(in) != 0) return fail(std::string("pipe: ") + std::strerror(errno));
  if (::pipe(out) != 0) {
    ::close(in[0]);
    ::close(in[1]);
    return fail(std::string("pipe: ") + std::strerror(errno));
  }
  ::fcntl(in[1], F_SETFD, FD_CLOEXEC);
  ::fcntl(in[1], F_SETFL, ::fcntl(in[1], F_GETFL) | O_NONBLOCK);
  ::fcntl(out[0], F_SETFD, FD_CLOEXEC);

  posix_spawn_file_actions_t fa;
  posix_spawn_file_actions_init(&fa);
  posix_spawn_file_actions_adddup2(&fa, in[0], 0);
  posix_spawn_file_actions_adddup2(&fa, out[1], 1);
  posix_spawn_file_actions_addopen(&fa, 2, log_path.empty() ? "/dev/null" : log_path.c_str(),
                                   O_WRONLY | O_CREAT | O_TRUNC, 0644);
  posix_spawn_file_actions_addclose(&fa, in[0]);
  posix_spawn_file_actions_addclose(&fa, out[1]);
#if defined(__GLIBC__) && (__GLIBC__ > 2 || (__GLIBC__ == 2 && __GLIBC_MINOR__ >= 29))
  if (!cwd.empty()) posix_spawn_file_actions_addchdir_np(&fa, cwd.c_str());
#else
  (void)cwd;
#endif
  posix_spawnattr_t attr;
  posix_spawnattr_init(&attr);
  // Plain signal handling: worker threads block some signals (SIGCHLD,
  // SIGPIPE), and a child must not inherit that.
  posix_spawnattr_setflags(&attr, POSIX_SPAWN_SETSIGMASK | POSIX_SPAWN_SETSIGDEF);
  sigset_t none, all;
  sigemptyset(&none);
  sigfillset(&all);
  posix_spawnattr_setsigmask(&attr, &none);
  posix_spawnattr_setsigdefault(&attr, &all);
  pid_t pid = -1;
  const int rc = ::posix_spawn(&pid, exe.c_str(), &fa, &attr, args.data(), envp.data());
  posix_spawn_file_actions_destroy(&fa);
  posix_spawnattr_destroy(&attr);
  ::close(in[0]);
  ::close(out[1]);
  if (rc != 0) {
    ::close(in[1]);
    ::close(out[0]);
    return fail("cannot start " + exe + ": " + std::strerror(rc));
  }
  auto p = std::make_shared<Process>();
  p->pid = pid;
  p->in = in[1];
  p->out = out[0];
  p->writer = std::thread(write_loop, p.get());
  p->reader = std::thread(read_loop, p.get());
  return p;
}

void send(Process& p, std::string body) {
  {
    std::lock_guard<std::mutex> lock(p.mutex);
    if (p.stop) return;
    p.to_send.push_back(frame(body));
  }
  p.wake.notify_one();
}

std::vector<std::string> receive(Process& p) {
  std::lock_guard<std::mutex> lock(p.mutex);
  std::vector<std::string> out = std::move(p.received);
  p.received.clear();
  return out;
}

bool running(const Process& p, std::string* why) {
  if (p.alive) return true;
  if (why) {
    std::lock_guard<std::mutex> lock(const_cast<Process&>(p).mutex);
    *why = p.why;
  }
  return false;
}

#else  // no server processes on this platform

struct Process {};

bool supported() { return false; }
int64_t client_pid() { return 0; }
std::string find_program(const std::string&) { return {}; }
std::shared_ptr<Process> spawn_server(const std::vector<std::string>&,
                                      const std::string&, const std::string&,
                                      std::string* err) {
  if (err) *err = "language servers are not available in this build";
  return nullptr;
}
void send(Process&, std::string) {}
std::vector<std::string> receive(Process&) { return {}; }
bool running(const Process&, std::string* why) {
  if (why) *why = "language servers are not available in this build";
  return false;
}

#endif

}  // namespace xanatoo::lsp
