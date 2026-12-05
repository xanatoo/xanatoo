// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/socket.hpp"

#include <cerrno>
#include <cstring>

#ifdef _WIN32
#include <mutex>
#else
#include <fcntl.h>
#include <poll.h>
#include <sys/time.h>
#include <unistd.h>
#endif

namespace xanatoo {

#ifdef _WIN32

void net_startup() {
  static std::once_flag once;
  std::call_once(once, [] {
    WSADATA data;
    WSAStartup(MAKEWORD(2, 2), &data);
  });
}

namespace {
SOCKET to_socket(int fd) { return static_cast<SOCKET>(fd); }

bool set_nonblocking(int fd, bool on) {
  u_long mode = on ? 1 : 0;
  return ioctlsocket(to_socket(fd), FIONBIO, &mode) == 0;
}
}  // namespace

int sock_open(int family, int type, int protocol) {
  net_startup();
  const SOCKET s = ::socket(family, type, protocol);
  return s == INVALID_SOCKET ? -1 : static_cast<int>(s);
}

void sock_close(int fd) {
  if (fd >= 0) ::closesocket(to_socket(fd));
}

long sock_send(int fd, const void* data, size_t size) {
  const int n = ::send(to_socket(fd), static_cast<const char*>(data),
                       static_cast<int>(size), 0);
  return n == SOCKET_ERROR ? -1 : n;
}

long sock_recv(int fd, void* data, size_t size) {
  const int n = ::recv(to_socket(fd), static_cast<char*>(data),
                       static_cast<int>(size), 0);
  return n == SOCKET_ERROR ? -1 : n;
}

int sock_error() {
  switch (const int e = WSAGetLastError()) {
    case WSAEINTR: return EINTR;
    case WSAEWOULDBLOCK: return EINPROGRESS;  // connect; recv sees TIMEDOUT
    case WSAETIMEDOUT: return EAGAIN;
    // The rest stay Winsock codes: msvcrt's strerror does not know the
    // POSIX socket errno values, FormatMessage does know these.
    default: return e;
  }
}

std::string sock_strerror(int error) {
  if (error < WSABASEERR) return std::strerror(error);
  char buf[256] = {};
  const DWORD n = FormatMessageA(
      FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, nullptr,
      static_cast<DWORD>(error), 0, buf, sizeof(buf), nullptr);
  std::string text(buf, n);
  while (!text.empty() && (text.back() == '\n' || text.back() == '\r' ||
                           text.back() == '.' || text.back() == ' '))
    text.pop_back();
  return text.empty() ? "Winsock error " + std::to_string(error) : text;
}

void sock_set_timeouts(int fd, int seconds) {
  const DWORD ms = static_cast<DWORD>(seconds) * 1000;
  setsockopt(to_socket(fd), SOL_SOCKET, SO_RCVTIMEO,
             reinterpret_cast<const char*>(&ms), sizeof(ms));
  setsockopt(to_socket(fd), SOL_SOCKET, SO_SNDTIMEO,
             reinterpret_cast<const char*>(&ms), sizeof(ms));
}

int sock_wait_readable(int fd, int timeout_ms) {
  WSAPOLLFD p{};
  p.fd = to_socket(fd);
  p.events = POLLRDNORM;
  const int rc = WSAPoll(&p, 1, timeout_ms);
  return rc == SOCKET_ERROR ? -1 : rc;
}

namespace {
int wait_connected(int fd, int timeout_ms) {
  WSAPOLLFD p{};
  p.fd = to_socket(fd);
  p.events = POLLWRNORM;
  const int rc = WSAPoll(&p, 1, timeout_ms);
  if (rc <= 0) return -1;
  int soerr = 0;
  int len = sizeof(soerr);
  if (getsockopt(to_socket(fd), SOL_SOCKET, SO_ERROR,
                 reinterpret_cast<char*>(&soerr), &len) != 0 || soerr != 0)
    return -1;
  return 0;
}
}  // namespace

#else  // POSIX

void net_startup() {}

namespace {
bool set_nonblocking(int fd, bool on) {
  const int flags = fcntl(fd, F_GETFL, 0);
  if (flags < 0) return false;
  return fcntl(fd, F_SETFL, on ? flags | O_NONBLOCK : flags & ~O_NONBLOCK) == 0;
}

int wait_connected(int fd, int timeout_ms) {
  pollfd p{fd, POLLOUT, 0};
  if (::poll(&p, 1, timeout_ms) <= 0) return -1;
  int soerr = 0;
  socklen_t len = sizeof(soerr);
  if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &soerr, &len) != 0 || soerr != 0)
    return -1;
  return 0;
}
}  // namespace

int sock_open(int family, int type, int protocol) {
  return ::socket(family, type, protocol);
}

void sock_close(int fd) {
  if (fd >= 0) ::close(fd);
}

long sock_send(int fd, const void* data, size_t size) {
#ifdef MSG_NOSIGNAL
  constexpr int flags = MSG_NOSIGNAL;
#else
  constexpr int flags = 0;
#endif
  return ::send(fd, data, size, flags);
}

long sock_recv(int fd, void* data, size_t size) {
  return ::recv(fd, data, size, 0);
}

int sock_error() {
  return errno == EWOULDBLOCK ? EAGAIN : errno;
}

std::string sock_strerror(int error) { return std::strerror(error); }

void sock_set_timeouts(int fd, int seconds) {
  timeval tv{};
  tv.tv_sec = seconds;
  setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
  setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
}

int sock_wait_readable(int fd, int timeout_ms) {
  pollfd p{fd, POLLIN, 0};
  return ::poll(&p, 1, timeout_ms);
}

#endif

bool sock_send_all(int fd, const void* data, size_t size) {
  const char* p = static_cast<const char*>(data);
  while (size) {
    const long n = sock_send(fd, p, size);
    if (n < 0 && sock_error() == EINTR) continue;
    if (n <= 0) return false;
    p += n;
    size -= static_cast<size_t>(n);
  }
  return true;
}

bool sock_connect_timeout(int fd, const sockaddr* addr, socklen_t len,
                          int timeout_ms) {
  if (!set_nonblocking(fd, true)) return false;
  int rc = ::connect(fd, addr, len);
  if (rc != 0)
    rc = sock_error() == EINPROGRESS ? wait_connected(fd, timeout_ms) : -1;
  set_nonblocking(fd, false);
  return rc == 0;
}

}  // namespace xanatoo
