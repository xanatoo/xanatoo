// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/drag_payload.hpp"

#include "xanatoo/file_url.hpp"
#include "xanatoo/locator.hpp"
#include "xanatoo/native.hpp"

namespace xanatoo {

namespace {

bool is_absolute_path(std::string_view s) {
  if (s.starts_with('/')) return true;
  // C:\a or C:/a
  return s.size() >= 3 && ((s[0] >= 'A' && s[0] <= 'Z') ||
                           (s[0] >= 'a' && s[0] <= 'z')) &&
         s[1] == ':' && (s[2] == '\\' || s[2] == '/');
}

std::string html_escape(std::string_view s) {
  std::string out;
  out.reserve(s.size());
  for (const char c : s) {
    switch (c) {
      case '&': out += "&amp;"; break;
      case '<': out += "&lt;"; break;
      case '>': out += "&gt;"; break;
      case '"': out += "&quot;"; break;
      default: out += c;
    }
  }
  return out;
}

// UTF-8 → UTF-16LE; invalid bytes become U+FFFD.
std::string utf16le(std::string_view s) {
  std::string out;
  auto unit = [&](uint32_t u) {
    out += static_cast<char>(u & 0xff);
    out += static_cast<char>((u >> 8) & 0xff);
  };
  for (size_t i = 0; i < s.size();) {
    const auto c = static_cast<unsigned char>(s[i]);
    uint32_t cp = 0xfffd;
    size_t n = 1;
    if (c < 0x80) {
      cp = c;
    } else if ((c >> 5) == 6) {
      n = 2, cp = c & 0x1f;
    } else if ((c >> 4) == 14) {
      n = 3, cp = c & 0x0f;
    } else if ((c >> 3) == 30) {
      n = 4, cp = c & 0x07;
    }
    if (n > 1) {
      if (i + n > s.size()) {
        cp = 0xfffd, n = 1;
      } else {
        for (size_t k = 1; k < n; ++k) {
          const auto cc = static_cast<unsigned char>(s[i + k]);
          if ((cc >> 6) != 2) { cp = 0xfffd, n = 1; break; }
          cp = (cp << 6) | (cc & 0x3f);
        }
      }
    }
    i += n;
    if (cp >= 0x10000) {
      cp -= 0x10000;
      unit(0xd800 + (cp >> 10));
      unit(0xdc00 + (cp & 0x3ff));
    } else {
      unit(cp);
    }
  }
  return out;
}

}  // namespace

std::string drag_url_for(std::string_view address) {
  const std::string base = parse_locator(address).base;
  if (base.empty()) return std::string(address);
  if (base.find("://") != std::string::npos) return base;
  if (std::string web = page_web_url(base); !web.empty()) return web;
  if (is_absolute_path(base)) return file_url(base);
  return std::string(address);
}

DragPayload make_drag_payload(std::string address, std::string title,
                              std::string url) {
  DragPayload p;
  p.url = url.empty() ? drag_url_for(address) : std::move(url);
  p.address = std::move(address);
  p.title = std::move(title);
  return p;
}

const std::vector<std::string_view>& drag_mime_types() {
  static const std::vector<std::string_view> types = {
      kXanatooAddressMime,
      "text/x-moz-url",
      "text/plain;charset=utf-8",
      "UTF8_STRING",
      "text/uri-list",
      "_NETSCAPE_URL",
      "text/html",
      "text/plain",
      "STRING",
      "TEXT",
  };
  return types;
}

std::string drag_data(const DragPayload& p, std::string_view mime) {
  const std::string& title = p.title.empty() ? p.url : p.title;
  if (mime == kXanatooAddressMime) return p.address;
  if (mime == "text/x-moz-url") return utf16le(p.url + "\n" + title);
  if (mime == "text/uri-list") return p.url + "\r\n";
  if (mime == "_NETSCAPE_URL") return p.url + "\n" + title;
  if (mime == "text/html")
    return "<a href=\"" + html_escape(p.url) + "\">" + html_escape(title) +
           "</a>";
  if (mime == "text/plain;charset=utf-8" || mime == "UTF8_STRING" ||
      mime == "text/plain" || mime == "STRING" || mime == "TEXT")
    return p.url;
  return {};
}

}  // namespace xanatoo
