// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// Offline tests for drag-and-drop payloads (drag_payload.hpp).
// Part of xanatoo_tests (test_drag_payload is called from unit_tests.cpp).

#include "xanatoo/drag_payload.hpp"

#include <algorithm>
#include <cstdio>

namespace {
int g_passed = 0;
int g_failed = 0;
void expect(bool cond, const char* expr, const char* file, int line) {
  if (cond) {
    ++g_passed;
    return;
  }
  ++g_failed;
  std::fprintf(stderr, "FAIL %s:%d: %s\n", file, line, expr);
}
#define EXPECT(c) expect((c), #c, __FILE__, __LINE__)

using namespace xanatoo;

size_t rank(std::string_view mime) {
  const auto& t = drag_mime_types();
  return static_cast<size_t>(std::find(t.begin(), t.end(), mime) - t.begin());
}
}  // namespace

void test_drag_payload(int& passed, int& failed) {
  // Web addresses lose their passage selectors; refs become web pages.
  EXPECT(drag_url_for("https://example.org/a") == "https://example.org/a");
  EXPECT(drag_url_for("https://example.org/a//id:intro") ==
         "https://example.org/a");
  EXPECT(drag_url_for("gemini://example.org/") == "gemini://example.org/");
  EXPECT(drag_url_for("hn:item?id=42") ==
         "https://news.ycombinator.com/item?id=42");
  EXPECT(drag_url_for("/home/u/a b.md") == "file:///home/u/a%20b.md");
  EXPECT(drag_url_for("nostr:npub1xyz") == "nostr:npub1xyz");

  const DragPayload p = make_drag_payload("hn:item?id=42//id:c7", "A <story>");
  EXPECT(p.address == "hn:item?id=42//id:c7");
  EXPECT(p.url == "https://news.ycombinator.com/item?id=42");
  EXPECT(drag_data(p, kXanatooAddressMime) == p.address);
  EXPECT(drag_data(p, "text/uri-list") == p.url + "\r\n");
  EXPECT(drag_data(p, "text/plain;charset=utf-8") == p.url);
  EXPECT(drag_data(p, "UTF8_STRING") == p.url);
  EXPECT(drag_data(p, "_NETSCAPE_URL") == p.url + "\nA <story>");
  EXPECT(drag_data(p, "text/html") ==
         "<a href=\"https://news.ycombinator.com/item?id=42\">A &lt;story&gt;"
         "</a>");
  EXPECT(drag_data(p, "image/png").empty());

  // text/x-moz-url: UTF-16LE, a BMP character and a surrogate pair.
  const DragPayload u = make_drag_payload("x:", "\xc3\xa4\xf0\x9f\x98\x80",
                                          "h://a");
  const std::string moz = drag_data(u, "text/x-moz-url");
  const std::string want = std::string("h\0:\0/\0/\0a\0\n\0\xe4\0", 14) +
                           std::string("\x3d\xd8\x00\xde", 4);
  EXPECT(moz == want);
  // No title: the URL stands in.
  EXPECT(drag_data(make_drag_payload("hn:", "", "h://a"), "_NETSCAPE_URL") ==
         "h://a\nh://a");

  // Offer order: our address first; SDL readers find plain text before the
  // uri-list (which they read for files only).
  EXPECT(rank(kXanatooAddressMime) == 0);
  EXPECT(rank("text/plain;charset=utf-8") < rank("text/uri-list"));
  EXPECT(rank("UTF8_STRING") < rank("text/uri-list"));
  for (std::string_view m : drag_mime_types())
    EXPECT(!drag_data(p, m).empty());

  passed += g_passed;
  failed += g_failed;
}
