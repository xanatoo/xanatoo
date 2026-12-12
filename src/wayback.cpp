// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/wayback.hpp"

#include "xanatoo/text_escape.hpp"
#include "xanatoo/util.hpp"

#include <cctype>
#include <cstdio>
#include <functional>
#include <map>

namespace xanatoo {

namespace {

constexpr std::string_view kPrefix = "wayback:";
constexpr std::string_view kSnapshotHost = "web.archive.org";

bool all_digits(std::string_view s) {
  if (s.empty()) return false;
  for (char c : s)
    if (!std::isdigit(static_cast<unsigned char>(c))) return false;
  return true;
}

bool is_http_url(std::string_view s) {
  return (starts_with_ci(s, "https://") && s.size() > 8) ||
         (starts_with_ci(s, "http://") && s.size() > 7);
}

bool is_archive_host(std::string_view url) {
  size_t h = url.find("://");
  if (h == std::string_view::npos) return false;
  std::string_view host = url.substr(h + 3);
  host = host.substr(0, host.find_first_of("/?#:"));
  const std::string low = ascii_lower(host);
  return low == "archive.org" || ends_with(low, ".archive.org");
}

// The 14 digits of a 4–14 digit timestamp (missing parts: Jan 1, 00:00:00).
std::string full_timestamp(std::string_view t) {
  static constexpr std::string_view kDefault = "00000101000000";
  return std::string(t) + std::string(kDefault.substr(t.size()));
}

std::string query_escape(std::string_view s) {
  static constexpr char kHex[] = "0123456789ABCDEF";
  std::string out;
  for (char ch : s) {
    const auto c = static_cast<unsigned char>(ch);
    if (std::isalnum(c) || c == '-' || c == '.' || c == '_' || c == '~') {
      out += ch;
    } else {
      out += '%';
      out += kHex[c >> 4];
      out += kHex[c & 15];
    }
  }
  return out;
}

// A Markdown link; our parser takes the label literally up to ']'.
std::string md_link(std::string_view text, std::string_view target) {
  std::string out = "[";
  for (char c : text) out += c == '[' ? '(' : c == ']' ? ')' : c;
  out += "](";
  for (char c : target) {
    if (c == '(') out += "%28";
    else if (c == ')') out += "%29";
    else if (c == ' ') out += "%20";
    else if (c == '<') out += "%3C";
    else if (c == '>') out += "%3E";
    else out += c;
  }
  return out + ")";
}

constexpr const char* kMonthShort[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                       "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
constexpr const char* kMonthLong[] = {"January", "February", "March",     "April",
                                      "May",     "June",     "July",      "August",
                                      "September", "October", "November", "December"};

int month_index(std::string_view ts) {  // 0–11, -1 if invalid
  if (ts.size() < 6) return -1;
  const int m = (ts[4] - '0') * 10 + (ts[5] - '0');
  return m >= 1 && m <= 12 ? m - 1 : -1;
}

// Status worth a note beside a capture: not 200 and not a revisit ("-").
std::string status_note(const WaybackCapture& c) {
  if (c.status.empty() || c.status == "200" || c.status == "-") return {};
  return " (" + c.status + ")";
}

}  // namespace

std::optional<WaybackRef> parse_wayback_ref(std::string_view ref) {
  if (!starts_with(ref, kPrefix)) return std::nullopt;
  std::string_view rest = ref.substr(kPrefix.size());
  WaybackRef r;
  const size_t slash = rest.find('/');
  if (slash != std::string_view::npos && slash > 0 && rest[slash - 1] == '*') {
    // "*/URL" or "YYYY*/URL": the list of captures.
    const std::string_view year = rest.substr(0, slash - 1);
    if (!year.empty() && (year.size() != 4 || !all_digits(year)))
      return std::nullopt;
    r.captures = true;
    r.timestamp = std::string(year);
    rest = rest.substr(slash + 1);
  } else if (slash != std::string_view::npos && slash >= 4 && slash <= 14 &&
             all_digits(rest.substr(0, slash))) {
    r.timestamp = std::string(rest.substr(0, slash));
    rest = rest.substr(slash + 1);
  }
  if (!is_http_url(rest)) return std::nullopt;
  r.url = std::string(rest);
  return r;
}

bool is_wayback_ref(std::string_view ref) {
  return parse_wayback_ref(ref).has_value();
}

std::string wayback_ref_string(const WaybackRef& r) {
  if (r.captures) return std::string(kPrefix) + r.timestamp + "*/" + r.url;
  return std::string(kPrefix) + (r.timestamp.empty() ? "" : r.timestamp + "/") +
         r.url;
}

std::string wayback_snapshot_url(const WaybackRef& r) {
  // The archive's own calendar page (JavaScript) for a captures ref.
  if (r.captures)
    return "https://web.archive.org/web/" + r.timestamp + "*/" + r.url;
  // "2" is the Wayback Machine's own spelling of "latest capture".
  return "https://web.archive.org/web/" +
         (r.timestamp.empty() ? std::string("2") : r.timestamp) + "id_/" + r.url;
}

std::optional<WaybackRef> wayback_ref_from_snapshot_url(std::string_view url) {
  std::string_view rest;
  for (std::string_view p : {"https://web.archive.org/web/",
                             "http://web.archive.org/web/"})
    if (starts_with_ci(url, p)) rest = url.substr(p.size());
  if (rest.empty()) return std::nullopt;
  size_t i = 0;
  while (i < rest.size() && std::isdigit(static_cast<unsigned char>(rest[i]))) ++i;
  if ((i == 0 || i == 4) && i + 1 < rest.size() && rest[i] == '*' &&
      rest[i + 1] == '/') {
    // The calendar: web/*/URL, web/2015*/URL.
    WaybackRef r;
    r.captures = true;
    r.timestamp = std::string(rest.substr(0, i));
    rest = rest.substr(i + 2);
    if (!is_http_url(rest)) return std::nullopt;
    r.url = std::string(rest);
    return r;
  }
  if (i < 4 || i > 14) return std::nullopt;
  WaybackRef r;
  r.timestamp = std::string(rest.substr(0, i));
  size_t j = i;  // optional modifier: id_, if_, im_, js_, cs_ …
  while (j < rest.size() && std::isalpha(static_cast<unsigned char>(rest[j]))) ++j;
  if (j < rest.size() && rest[j] == '_') ++j;
  else j = i;
  if (j >= rest.size() || rest[j] != '/') return std::nullopt;
  rest = rest.substr(j + 1);
  if (!is_http_url(rest)) return std::nullopt;
  r.url = std::string(rest);
  return r;
}

std::string wayback_lookup_ref(std::string_view page_url) {
  if (!is_http_url(page_url) || is_archive_host(page_url)) return {};
  std::string_view u = page_url.substr(0, page_url.find('#'));
  return wayback_ref_string({"", std::string(u)});
}

std::string wayback_timestamp_label(std::string_view t) {
  if (!all_digits(t) || t.size() < 4 || t.size() > 14) return {};
  const std::string full = full_timestamp(t);
  return full.substr(0, 4) + "-" + full.substr(4, 2) + "-" + full.substr(6, 2) +
         " " + full.substr(8, 2) + ":" + full.substr(10, 2) + ":" +
         full.substr(12, 2);
}

std::string wayback_captures_ref(std::string_view url, std::string_view year) {
  WaybackRef r;
  r.captures = true;
  r.timestamp = std::string(year);
  r.url = std::string(url);
  return wayback_ref_string(r);
}

std::string wayback_cdx_url(const WaybackRef& r) {
  // Failed captures (4xx, 5xx) are dropped before collapsing, so a month's
  // entry is its first capture that shows the page.
  std::string q = "https://web.archive.org/cdx/search/cdx?url=" +
                  query_escape(r.url) +
                  "&fl=timestamp,statuscode&filter=!statuscode:%5B45%5D..";
  if (r.timestamp.empty())
    q += "&collapse=timestamp:6";
  else
    q += "&collapse=timestamp:8&from=" + r.timestamp + "&to=" + r.timestamp;
  return q;
}

std::vector<WaybackCapture> parse_wayback_cdx(std::string_view body) {
  std::vector<WaybackCapture> out;
  while (!body.empty()) {
    const size_t nl = body.find('\n');
    std::string_view line = body.substr(0, nl);
    body = nl == std::string_view::npos ? std::string_view{} : body.substr(nl + 1);
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    trim_ascii(line);
    const size_t sp = line.find(' ');
    const std::string_view ts = line.substr(0, sp);
    if (ts.size() != 14 || !all_digits(ts)) continue;
    WaybackCapture c;
    c.timestamp = std::string(ts);
    if (sp != std::string_view::npos) {
      std::string_view st = line.substr(sp + 1);
      trim_ascii(st);
      c.status = std::string(st.substr(0, st.find(' ')));
    }
    out.push_back(std::move(c));
  }
  return out;
}

std::string wayback_captures_markdown(const WaybackRef& r,
                                      const std::vector<WaybackCapture>& list) {
  const std::string& url = r.url;
  auto snapshot = [&](const WaybackCapture& c) {
    return wayback_ref_string({c.timestamp, url, false});
  };
  std::string md;
  if (r.timestamp.empty()) {
    md += "# Archived copies of " + markdown_escape_inline(url) + "\n\n";
    if (list.empty()) {
      md += "The Wayback Machine has no copy of this page.\n";
      return md;
    }
    md += "The first capture of each month at the Wayback Machine, " +
          std::to_string(list.size()) + (list.size() == 1 ? " month" : " months") +
          " from " + list.front().timestamp.substr(0, 4) + "-" +
          list.front().timestamp.substr(4, 2) + " to " +
          list.back().timestamp.substr(0, 4) + "-" +
          list.back().timestamp.substr(4, 2) + ". A year leads to its days.\n\n";
    // Newest year first; months in calendar order.
    std::map<std::string, std::vector<const WaybackCapture*>, std::greater<>> years;
    for (const WaybackCapture& c : list) years[c.timestamp.substr(0, 4)].push_back(&c);
    for (const auto& [year, caps] : years) {
      md += "## " + md_link(year, wayback_captures_ref(url, year)) + "\n\n";
      std::string line;
      for (const WaybackCapture* c : caps) {
        const int m = month_index(c->timestamp);
        if (m < 0) continue;
        if (!line.empty()) line += " · ";
        line += md_link(std::string(kMonthShort[m]) + status_note(*c), snapshot(*c));
      }
      md += line + "\n\n";
    }
    return md;
  }
  const std::string& year = r.timestamp;
  // Neighbouring years, all years: on the service strip.
  md += "# " + markdown_escape_inline(url) + " in " + year + "\n\n";
  if (list.empty()) {
    md += "No captures in " + year + ".\n";
    return md;
  }
  md += "The first capture of each day, " + std::to_string(list.size()) +
        (list.size() == 1 ? " day" : " days") + ".\n\n";
  int month = -1;
  std::string line;
  for (const WaybackCapture& c : list) {
    const int m = month_index(c.timestamp);
    if (m < 0) continue;
    if (m != month) {
      if (!line.empty()) md += line + "\n\n";
      line.clear();
      md += std::string("## ") + kMonthLong[m] + "\n\n";
      month = m;
    }
    if (!line.empty()) line += " · ";
    const int day = (c.timestamp[6] - '0') * 10 + (c.timestamp[7] - '0');
    line += md_link(std::to_string(day) + status_note(c), snapshot(c));
  }
  if (!line.empty()) md += line + "\n";
  return md;
}

std::string wayback_ref_for_date(std::string_view date, std::string_view url) {
  if (!is_http_url(url)) return {};
  trim_ascii(date);
  std::vector<std::string> parts;
  for (size_t i = 0; i < date.size();) {
    if (!std::isdigit(static_cast<unsigned char>(date[i]))) {
      const char c = date[i];
      if (c != '-' && c != '/' && c != '.' && c != ' ' && c != ':' && c != 'T')
        return {};
      ++i;
      continue;
    }
    size_t j = i;
    while (j < date.size() && std::isdigit(static_cast<unsigned char>(date[j]))) ++j;
    parts.emplace_back(date.substr(i, j - i));
    i = j;
  }
  std::string ts;
  if (parts.size() == 1) {
    ts = parts[0];  // 2015, 201503, 20150301 …
    if (ts.size() < 4 || ts.size() > 14 || ts.size() % 2) return {};
  } else if (parts.size() > 1 && parts.size() <= 6 && parts[0].size() == 4) {
    ts = parts[0];
    for (size_t k = 1; k < parts.size(); ++k) {
      if (parts[k].empty() || parts[k].size() > 2) return {};
      ts += parts[k].size() == 1 ? "0" + parts[k] : parts[k];
    }
  } else {
    return {};
  }
  // Each given part in range; missing parts are filled for the check only.
  const std::string full = full_timestamp(ts);
  auto num = [&](size_t at) { return std::stoi(full.substr(at, 2)); };
  const int year = std::stoi(full.substr(0, 4));
  if (year < 1990 || num(4) < 1 || num(4) > 12 || num(6) < 1 || num(6) > 31 ||
      num(8) > 23 || num(10) > 59 || num(12) > 59 || year > 2999)
    return {};
  return wayback_ref_string({ts, std::string(url), false});
}

std::string wayback_shift_months(std::string_view t, int months) {
  if (!all_digits(t) || t.size() < 4 || t.size() > 14) return {};
  std::string full = full_timestamp(t);
  const int y = std::stoi(full.substr(0, 4));
  int m = std::stoi(full.substr(4, 2));
  if (m < 1 || m > 12) return {};
  const int total = y * 12 + (m - 1) + months;
  if (total < 0 || total / 12 > 9999) return {};
  char head[16];
  int day = std::stoi(full.substr(6, 2));
  if (months != 0 && day > 28) day = 28;
  std::snprintf(head, sizeof head, "%04d%02d%02d", total / 12, total % 12 + 1, day);
  return std::string(head) + full.substr(8);
}

}  // namespace xanatoo
