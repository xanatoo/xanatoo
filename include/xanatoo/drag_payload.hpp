// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

// What a dragged link or page address carries to another program. One drag
// offers the same target in several MIME types: xanatoo reads its own
// address (with passage selectors and native service refs); browsers, editors
// and file managers read a plain URL they can open. Pure code, no SDL.

#include <string>
#include <string_view>
#include <vector>

namespace xanatoo {

// The xanatoo address of the target, as typed in the address bar
// (`hn:item?id=1`, `https://h/p//id:intro`, `/home/u/a.md`). One line UTF-8.
inline constexpr std::string_view kXanatooAddressMime =
    "application/x-xanatoo-address";

struct DragPayload {
  std::string address;  // xanatoo address (may carry `//` selectors)
  std::string url;      // what other programs open: web, file:// or address
  std::string title;    // link text / page title; may be empty
};

// The URL other programs get for a xanatoo address: the address itself for
// web and other `scheme://` URLs (selectors dropped), the web page of a
// service ref (`hn:` → news.ycombinator.com), file:// for a local path,
// else the address unchanged (`nostr:`, `draft:`).
std::string drag_url_for(std::string_view address);

// `url` empty: drag_url_for(address).
DragPayload make_drag_payload(std::string address, std::string title,
                              std::string url = {});

// MIME types (and X11 target names) offered, in preference order. SDL
// receivers take the first text type they know, so plain text comes before
// text/uri-list (SDL drops non-file URIs from a uri-list).
const std::vector<std::string_view>& drag_mime_types();

// The bytes for `mime`, "" when it is not one of drag_mime_types().
// text/x-moz-url is UTF-16LE "url\ntitle"; text/uri-list ends in CRLF.
std::string drag_data(const DragPayload& p, std::string_view mime);

}  // namespace xanatoo
