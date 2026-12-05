// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

// Portable TCP socket calls for the network clients: BSD sockets on Unix,
// Winsock 2 on Windows. A socket is an `int` everywhere (a Winsock SOCKET
// is a small handle value; INVALID_SOCKET becomes -1), so every client keeps
// its `int fd`. Never call ::close / ::read / ::write / ::send / ::recv /
// ::poll / fcntl / setsockopt on a socket directly: Windows sockets are not
// file descriptors. Implementation: src/socket.cpp.

#include <cstddef>
#include <string>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#endif

namespace xanatoo {

// Winsock needs WSAStartup before the first getaddrinfo / socket call; a
// no-op elsewhere. Cheap after the first call, safe from any thread.
void net_startup();

// New socket (net_startup included), or -1.
int sock_open(int family, int type, int protocol);
void sock_close(int fd);

// One send / recv (no SIGPIPE on Unix). The result is the byte count, 0 on
// an orderly close (recv), or -1 with the reason in sock_error().
long sock_send(int fd, const void* data, size_t size);
long sock_recv(int fd, void* data, size_t size);

// Send everything (retries short writes and EINTR).
bool sock_send_all(int fd, const void* data, size_t size);

// The error of the last failed socket call on this thread, as an errno
// value: EINTR, EAGAIN (also a receive / send timeout), EINPROGRESS (a
// non-blocking connect under way), ...; other Winsock codes stay as they are.
int sock_error();
std::string sock_strerror(int error);

// SO_RCVTIMEO / SO_SNDTIMEO.
void sock_set_timeouts(int fd, int seconds);

// connect() that gives up after timeout_ms; leaves the socket blocking.
bool sock_connect_timeout(int fd, const sockaddr* addr, socklen_t len,
                          int timeout_ms);

// Waits until the socket is readable (or closed / failed): 1 ready,
// 0 timeout, -1 error. timeout_ms 0 only checks.
int sock_wait_readable(int fd, int timeout_ms);

}  // namespace xanatoo
