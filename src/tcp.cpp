// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/tcp.hpp"
#include "xanatoo/net_address.hpp"
#include "xanatoo/socket.hpp"

#include <string>

namespace xanatoo {

int tcp_connect(const std::string& host, int port, std::string* err,
                bool public_only) {
  net_startup();
  addrinfo hints {};
  hints.ai_socktype = SOCK_STREAM;
  hints.ai_family = AF_UNSPEC;
  addrinfo* res = nullptr;
  std::string port_s = std::to_string(port);
  if (const int gai = getaddrinfo(host.c_str(), port_s.c_str(), &hints, &res)) {
    if (err) *err = "DNS lookup failed for " + host + " (" + gai_strerror(gai) + ")";
    return -1;
  }
  int fd = -1;
  int last_error = 0;
  bool attempted = false;
  for (addrinfo* p = res; p; p = p->ai_next) {
    if (public_only && !public_ip_address(p->ai_addr)) continue;
    attempted = true;
    fd = sock_open(p->ai_family, p->ai_socktype, p->ai_protocol);
    if (fd < 0) continue;
    sock_set_timeouts(fd, 15);
    if (public_only) {
      // Untrusted auto-discovery must not block on an unresponsive host for
      // the default OS TCP connect timeout (sometimes many minutes).
      if (sock_connect_timeout(fd, p->ai_addr,
                               static_cast<socklen_t>(p->ai_addrlen), 4000))
        break;
    } else if (::connect(fd, p->ai_addr,
                         static_cast<socklen_t>(p->ai_addrlen)) == 0) {
      break;
    }
    last_error = sock_error();
    sock_close(fd);
    fd = -1;
  }
  freeaddrinfo(res);
  if (fd < 0 && err) *err = attempted ? "connect failed to " + host + ":" +
                                            port_s + " (" +
                                            sock_strerror(last_error) + ")" :
                          "private/local address excluded for " + host;
  return fd;
}

}  // namespace xanatoo
