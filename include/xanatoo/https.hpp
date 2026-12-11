// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

#include <cstddef>
#include <optional>
#include <functional>
#include <cstdint>
#include <string>
#include <string_view>

#include "xanatoo/tcp.hpp"  // tcp_connect_host (Gemini, small-net, …)

namespace xanatoo {

// Accept-Language sent with every HTTP(S) request ("de,en;q=0.9"; the
// user's preferred languages, page_links.hpp accept_language_value). Empty
// = "en-US,en;q=0.9". Thread-safe. The browser build leaves it to the
// browser (a forbidden header for fetch).
void set_accept_language(std::string value);
std::string accept_language();

// Minimal HTTP/1.1 client. http:// uses plain TCP (port 80); https:// uses
// TlsStream (OpenSSL or Mbed TLS, port 443). The historical `https_*` names
// accept either scheme so existing service clients share one implementation.

struct HttpResult {
  int status = 0;
  std::string body;
  std::string location;
  std::string content_type;
};

// Applied at connection time (before DNS-address selection / TLS handshake).
// HTTPS always verifies its certificate by default; http:// remains available
// as explicitly plaintext browsing. NIP-11 additionally requires HTTPS,
// public-only resolved addresses, and a small response bound.
struct HttpRequestSecurity {
  bool verify_tls = true;     // require trusted CA and hostname for HTTPS
  bool public_only = false;   // reject private/local resolved IPs
  bool require_https = false; // reject http:// before opening a socket
  size_t max_response_bytes = 12 * 1024 * 1024;
};

// Streaming GET for large responses. Headers are delivered before any body
// bytes; on_body receives decoded transfer chunks, without buffering the
// entire file. Returning false from either callback aborts the transfer.
struct HttpStreamHeaders {
  int status = 0;
  std::string location;
  std::string content_type;
  std::string content_disposition;
  int64_t content_length = -1; // unknown, e.g. chunked
  std::string server;          // Server: (who answered: cloudflare, ESF, ...)
  std::string cf_mitigated;    // cf-mitigated: challenge (Cloudflare bot check)
  std::string retry_after;     // Retry-After: (rate limiting)
  std::string content_encoding; // as sent; the body arrives already decoded
  std::string etag;            // ETag: / Last-Modified: as sent (history
  std::string last_modified;   // observations, docs/HISTORY.md "D")
  std::string content_range;   // Content-Range: of a 206 answer ("bytes 0-9/100")
};
using HttpHeaderCallback = std::function<bool(const HttpStreamHeaders&)>;
using HttpBodyCallback = std::function<bool(std::string_view)>;

// `extra_headers`: full header lines ending with "\r\n" ("Range: bytes=10-\r\n");
// the browser build forwards only its allowed request headers.
bool https_get_follow_stream(std::string_view url, std::string_view user_agent,
                             const HttpHeaderCallback& on_headers,
                             const HttpBodyCallback& on_body,
                             std::string* err = nullptr,
                             std::string* final_url = nullptr,
                             std::string_view extra_headers = {},
                             bool accept_gzip = false);

// HTTP/1.1 request over TCP or TLS. `extra_headers` are full header lines ending
// with "\r\n" (e.g. "Authorization: Bearer …\r\n"). `body` is optional
// request body (sets Content-Length when non-empty). The native client can
// retry a GET or HEAD once before any response bytes arrive. Set
// replay_safe only for other requests that can safely be sent again.
std::optional<HttpResult> https_request(std::string_view method,
                                        std::string_view url,
                                        std::string_view user_agent,
                                        std::string_view extra_headers,
                                        std::string_view body,
                                        std::string* err = nullptr,
                                        HttpRequestSecurity security = {},
                                        bool replay_safe = false);

std::optional<HttpResult> https_get(std::string_view url,
                                    std::string_view user_agent,
                                    std::string* err = nullptr);

// GET following up to five redirects (including relative and cross-scheme
// Location headers). `final_url` receives the last URL requested.
std::optional<HttpResult> https_get_follow(std::string_view url,
                                           std::string_view user_agent,
                                           std::string* err = nullptr,
                                           std::string* final_url = nullptr);

// https_get_follow over kept-alive connections (a few idle ones per host,
// shared by all threads, closed after 20 s): for many small requests to one
// server, such as the image fetcher's. Blocks SIGPIPE in the calling thread
// (a write to a connection the server closed then fails instead).
std::optional<HttpResult> https_get_follow_pooled(
    std::string_view url, std::string_view user_agent,
    std::string* err = nullptr, std::string* final_url = nullptr,
    std::string_view referring_page = {});

}  // namespace xanatoo
