// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
// Offline tests for the Wayback Machine refs.
#include "xanatoo/wayback.hpp"

#include <cassert>
#include <string>

using namespace xanatoo;

int main() {
  auto a = parse_wayback_ref("wayback:https://example.com/a?b=1");
  assert(a && a->timestamp.empty() && a->url == "https://example.com/a?b=1");
  auto b = parse_wayback_ref("wayback:20150301/http://example.com/");
  assert(b && b->timestamp == "20150301" && b->url == "http://example.com/");
  assert(!parse_wayback_ref("wayback:"));
  assert(!parse_wayback_ref("wayback:example.com"));
  assert(!parse_wayback_ref("wayback:123/https://x.org/"));  // too short
  assert(!parse_wayback_ref("https://example.com/"));
  assert(wayback_ref_string(*b) == "wayback:20150301/http://example.com/");
  assert(wayback_ref_string(*a) == "wayback:https://example.com/a?b=1");
  assert(wayback_snapshot_url(*a) ==
         "https://web.archive.org/web/2id_/https://example.com/a?b=1");
  assert(wayback_snapshot_url(*b) ==
         "https://web.archive.org/web/20150301id_/http://example.com/");

  auto s = wayback_ref_from_snapshot_url(
      "https://web.archive.org/web/20210101000012id_/http://example.com/x");
  assert(s && s->timestamp == "20210101000012" && s->url == "http://example.com/x");
  s = wayback_ref_from_snapshot_url("http://web.archive.org/web/2021/https://e.org/");
  assert(s && s->timestamp == "2021" && s->url == "https://e.org/");
  assert(!wayback_ref_from_snapshot_url("https://web.archive.org/save/https://e.org/"));
  assert(!wayback_ref_from_snapshot_url("https://example.com/web/2021/https://e.org/"));

  assert(wayback_lookup_ref("https://example.com/p#frag") ==
         "wayback:https://example.com/p");
  assert(wayback_lookup_ref("https://web.archive.org/web/2021/https://e.org/").empty());
  assert(wayback_lookup_ref("https://archive.org/details/x").empty());
  assert(wayback_lookup_ref("/home/user/a.md").empty());
  assert(wayback_lookup_ref("hn:item?id=1").empty());

  assert(wayback_timestamp_label("20150301123456") == "2015-03-01 12:34:56");
  assert(wayback_timestamp_label("2015") == "2015-01-01 00:00:00");
  assert(wayback_timestamp_label("20x5").empty());

  // Captures lists: "*" (by month) and "YYYY*" (by day).
  auto c = parse_wayback_ref("wayback:*/https://e.org/a");
  assert(c && c->captures && c->timestamp.empty() && c->url == "https://e.org/a");
  auto cy = parse_wayback_ref("wayback:2015*/https://e.org/a");
  assert(cy && cy->captures && cy->timestamp == "2015");
  assert(!parse_wayback_ref("wayback:201*/https://e.org/a"));
  assert(!parse_wayback_ref("wayback:201503*/https://e.org/a"));
  assert(wayback_ref_string(*cy) == "wayback:2015*/https://e.org/a");
  assert(wayback_captures_ref("https://e.org/a") == "wayback:*/https://e.org/a");
  assert(wayback_captures_ref("https://e.org/a", "2015") == wayback_ref_string(*cy));
  assert(wayback_snapshot_url(*c) == "https://web.archive.org/web/*/https://e.org/a");
  auto cal = wayback_ref_from_snapshot_url("https://web.archive.org/web/2015*/https://e.org/a");
  assert(cal && cal->captures && cal->timestamp == "2015");
  cal = wayback_ref_from_snapshot_url("https://web.archive.org/web/*/https://e.org/a");
  assert(cal && cal->captures && cal->timestamp.empty());
  assert(!wayback_ref_from_snapshot_url("https://web.archive.org/web/20150301*/https://e.org/"));

  assert(wayback_cdx_url(*c) ==
         "https://web.archive.org/cdx/search/cdx?url=https%3A%2F%2Fe.org%2Fa"
         "&fl=timestamp,statuscode&filter=!statuscode:%5B45%5D..&collapse=timestamp:6");
  assert(wayback_cdx_url(*cy).find("&collapse=timestamp:8&from=2015&to=2015") !=
         std::string::npos);

  const auto caps = parse_wayback_cdx(
      "20141201000000 302\n20150112023101 200\r\n20150211204525 -\nbad line\n"
      "2015 200\n20150303060313 200 extra\n");
  assert(caps.size() == 4);
  assert(caps[0].status == "302" && caps[2].status == "-");
  assert(caps[3].timestamp == "20150303060313" && caps[3].status == "200");

  // All years: newest year first, months as links, redirects noted.
  const std::string all = wayback_captures_markdown(*c, caps);
  assert(all.find("## [2015](wayback:2015*/https://e.org/a)") <
         all.find("## [2014](wayback:2014*/https://e.org/a)"));
  assert(all.find("[Dec (302)](wayback:20141201000000/https://e.org/a)") !=
         std::string::npos);
  assert(all.find("[Jan](wayback:20150112023101/https://e.org/a) · [Feb]") !=
         std::string::npos);
  assert(all.find("4 months from 2014-12 to 2015-03") != std::string::npos);
  assert(wayback_captures_markdown(*c, {}).find("no copy") != std::string::npos);
  // One year: months as headings, days as links, neighbouring years.
  const std::string year = wayback_captures_markdown(*cy, caps);
  assert(year.find("## February\n\n[11](wayback:20150211204525/https://e.org/a)") !=
         std::string::npos);
  assert(year.find("wayback:2014*") == std::string::npos);  // on the strip
  // A ')' in the URL cannot end the Markdown link.
  assert(wayback_captures_markdown(*parse_wayback_ref("wayback:*/https://e.org/(x)"),
                                   caps)
             .find("https://e.org/%28x%29)") != std::string::npos);

  // Typed dates.
  const std::string u = "https://e.org/";
  assert(wayback_ref_for_date("2015", u) == "wayback:2015/https://e.org/");
  assert(wayback_ref_for_date(" 2015-03 ", u) == "wayback:201503/https://e.org/");
  assert(wayback_ref_for_date("2015-3-1", u) == "wayback:20150301/https://e.org/");
  assert(wayback_ref_for_date("2015/03/01", u) == "wayback:20150301/https://e.org/");
  assert(wayback_ref_for_date("20150301", u) == "wayback:20150301/https://e.org/");
  assert(wayback_ref_for_date("2015-03-01 12:30", u) ==
         "wayback:201503011230/https://e.org/");
  assert(wayback_ref_for_date("2015-03-01T12:30:05", u) ==
         "wayback:20150301123005/https://e.org/");
  assert(wayback_ref_for_date("2015-13", u).empty());
  assert(wayback_ref_for_date("2015-02-32", u).empty());
  assert(wayback_ref_for_date("201", u).empty());
  assert(wayback_ref_for_date("March 2015", u).empty());
  assert(wayback_ref_for_date("15-03-01", u).empty());
  assert(wayback_ref_for_date("", u).empty());
  assert(wayback_ref_for_date("2015", "hn:item?id=1").empty());

  // Steps through time.
  assert(wayback_shift_months("20150315123456", -1) == "20150215123456");
  assert(wayback_shift_months("20150131000000", 1) == "20150228000000");
  assert(wayback_shift_months("20150115000000", -1) == "20141215000000");
  assert(wayback_shift_months("20151115000000", 12) == "20161115000000");
  assert(wayback_shift_months("2015", -12) == "20140101000000");
  assert(wayback_shift_months("x", 1).empty());
  return 0;
}
