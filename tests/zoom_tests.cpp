// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// Offline tests for zoom.hpp: zoom steps and limits, the percentage, the
// scope names and the per-site zoom.conf format. Part of xanatoo_tests.

#include "xanatoo/zoom.hpp"

#include <cstdio>
#include <string>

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
#define EXPECT(c) expect(!!(c), #c, __FILE__, __LINE__)

using xanatoo::ZoomScope;
using xanatoo::ZoomSizes;

void test_sizes() {
  const ZoomSizes base{17, 26};
  EXPECT((xanatoo::zoom_sizes(base, 0) == base));
  EXPECT((xanatoo::zoom_sizes(base, 3) == ZoomSizes{20, 32}));
  EXPECT((xanatoo::zoom_sizes(base, -2) == ZoomSizes{15, 22}));
  // Limits hold however far the steps go.
  EXPECT((xanatoo::zoom_sizes(base, 100) == ZoomSizes{48, 64}));
  EXPECT((xanatoo::zoom_sizes(base, -100) == ZoomSizes{10, 14}));
  EXPECT(xanatoo::clamp_zoom_steps(17, 50) == 31);
  EXPECT(xanatoo::clamp_zoom_steps(17, -50) == -7);
  EXPECT(xanatoo::clamp_zoom_steps(17, 2) == 2);
  EXPECT((ZoomSizes{17, 26} < ZoomSizes{18, 20}));
  EXPECT(!(ZoomSizes{17, 26} < ZoomSizes{17, 26}));
}

void test_percent() {
  EXPECT(xanatoo::zoom_percent(17, 17) == 100);
  EXPECT(xanatoo::zoom_percent(20, 17) == 118);
  EXPECT(xanatoo::zoom_percent(34, 17) == 200);
  EXPECT(xanatoo::zoom_percent(17, 0) == 100);
}

void test_scope_names() {
  for (ZoomScope s : {ZoomScope::Shared, ZoomScope::Site, ZoomScope::Tab})
    EXPECT(xanatoo::zoom_scope_from(xanatoo::zoom_scope_name(s)) == s);
  EXPECT(xanatoo::zoom_scope_from("bogus") == ZoomScope::Shared);
}

void test_site_zooms() {
  const auto z = xanatoo::parse_site_zooms(
      "# comment\n"
      "domain:example.org=2\r\n"
      "service:hn=-1\n"
      "local=3 \n"
      "domain:zero.org=0\n"   // 0 is the default: dropped
      "domain:big.org=99\n"   // clamped
      "bad key=1\n"
      "domain:x.org=1x\n"
      "domain:y.org=\n"
      "noequals\n");
  EXPECT(z.size() == 4);
  EXPECT(z.at("domain:example.org") == 2);
  EXPECT(z.at("service:hn") == -1);
  EXPECT(z.at("local") == 3);
  EXPECT(z.at("domain:big.org") == xanatoo::kZoomMaxSteps);
  // Written and read back unchanged; zeros are not written.
  auto with_zero = z;
  with_zero["domain:gone.org"] = 0;
  EXPECT(xanatoo::parse_site_zooms(xanatoo::format_site_zooms(with_zero)) == z);
  EXPECT(xanatoo::format_site_zooms(with_zero).find("gone") == std::string::npos);
  EXPECT(xanatoo::zoom_key_label("domain:example.org") == "example.org");
  EXPECT(xanatoo::zoom_key_label("service:hn") == "hn");
  EXPECT(xanatoo::zoom_key_label("local") == "local files");
}

}  // namespace

void test_zoom(int& passed, int& failed) {
  test_sizes();
  test_percent();
  test_scope_names();
  test_site_zooms();
  passed += g_passed;
  failed += g_failed;
}
