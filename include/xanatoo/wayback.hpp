// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

// Old versions of web pages from the Internet Archive's Wayback Machine.
// See docs/ARCHIVE.md.
//
//   wayback:https://example.com/page             nearest snapshot
//   wayback:20150301/https://example.com/page    nearest to that date
//                                                (YYYY, YYYYMM … YYYYMMDDhhmmss)
//   wayback:*/https://example.com/page           captures, one per month
//   wayback:2015*/https://example.com/page       captures of 2015, one per day
//
// The ref fetches https://web.archive.org/web/<ts>id_/<url> (id_ = the page as
// archived, without the Wayback toolbar) through the ordinary web page reader.
// Everything here is pure; the fetch is `web_fetch` on `wayback_snapshot_url`.

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace xanatoo {

struct WaybackRef {
  std::string timestamp;  // "" = nearest to now, else 4–14 digits;
                          // captures: "" = all years, else the year
  std::string url;        // original http(s) URL
  bool captures = false;  // the list of captures ("*"), not a snapshot
};

// One line of the CDX API's answer: a capture and its HTTP status ("-" for
// revisits and other records without one).
struct WaybackCapture {
  std::string timestamp;  // 14 digits
  std::string status;
};

std::optional<WaybackRef> parse_wayback_ref(std::string_view ref);
bool is_wayback_ref(std::string_view ref);
std::string wayback_ref_string(const WaybackRef& r);
// https://web.archive.org/web/<ts>id_/<url>
std::string wayback_snapshot_url(const WaybackRef& r);
// A web.archive.org snapshot URL (any modifier: id_, if_, im_, none) → its
// ref with the snapshot's timestamp; nullopt for anything else.
std::optional<WaybackRef> wayback_ref_from_snapshot_url(std::string_view url);
// The ref to look up for a page address: plain http(s) pages only (not
// archive.org itself, not local or native refs); "" otherwise.
std::string wayback_lookup_ref(std::string_view page_url);
// The captures list of a page: all years, or one year ("2015").
std::string wayback_captures_ref(std::string_view url, std::string_view year = {});
// CDX query behind a captures ref: one capture per month for all years,
// one per day for a year.
std::string wayback_cdx_url(const WaybackRef& captures);
// Lines "TIMESTAMP STATUS" of the CDX text output; malformed lines skipped.
std::vector<WaybackCapture> parse_wayback_cdx(std::string_view body);
// The captures page (Markdown) for a captures ref and its CDX answer.
std::string wayback_captures_markdown(const WaybackRef& captures,
                                      const std::vector<WaybackCapture>& list);
// The snapshot ref for a typed date: "2015", "2015-03", "2015-03-01",
// "2015/3/1", "20150301", "2015-03-01 12:30" …; "" when it is no date.
std::string wayback_ref_for_date(std::string_view date, std::string_view url);
// A timestamp moved by whole months (day clamped to 28 when it moves),
// 14 digits; "" if `timestamp` is invalid.
std::string wayback_shift_months(std::string_view timestamp, int months);
// "2015-03-01 12:00:00" style label of a snapshot timestamp ("" if invalid).
std::string wayback_timestamp_label(std::string_view timestamp);

}  // namespace xanatoo
