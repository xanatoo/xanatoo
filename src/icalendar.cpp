// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// iCalendar (RFC 5545) reader: content lines are unfolded, split into
// name / parameters / value, VEVENTs collected (nested VALARMs and the
// VTIMEZONEs skipped) and shown as a document of months and events.

#include "xanatoo/icalendar.hpp"

#include "xanatoo/util.hpp"

#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
#include "xanatoo/http_status.hpp"
#include "xanatoo/https.hpp"
#include "xanatoo/version.hpp"

#include <iostream>
#endif

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <ctime>
#include <map>

namespace xanatoo {

namespace {

struct ContentLine {
  std::string name;  // upper case
  std::vector<std::pair<std::string, std::string>> params;  // name upper case
  std::string value;                                        // still escaped
};

std::string upper(std::string s) {
  for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  return s;
}

std::string_view skip_bom(std::string_view s) {
  if (starts_with(s, "\xEF\xBB\xBF")) s.remove_prefix(3);
  return s;
}

// Physical lines → logical lines: a line starting with a space or tab
// continues the previous one (RFC 5545 3.1). CRLF and bare LF both end lines.
std::vector<std::string> unfold(std::string_view text) {
  std::vector<std::string> out;
  size_t i = 0;
  while (i < text.size()) {
    size_t e = text.find('\n', i);
    if (e == std::string_view::npos) e = text.size();
    std::string_view line = text.substr(i, e - i);
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    if (!line.empty() && (line[0] == ' ' || line[0] == '\t') && !out.empty())
      out.back().append(line.substr(1));
    else if (!line.empty())
      out.emplace_back(line);
    i = e + 1;
  }
  return out;
}

// NAME;PARAM=a,"b;c";P2=x:value — the first ':' outside quotes ends the
// parameters.
std::optional<ContentLine> split_line(std::string_view l) {
  ContentLine cl;
  size_t i = 0;
  while (i < l.size() && l[i] != ';' && l[i] != ':') ++i;
  if (i == 0 || i >= l.size()) return std::nullopt;
  cl.name = upper(std::string(l.substr(0, i)));
  while (i < l.size() && l[i] == ';') {
    ++i;
    size_t eq = i;
    while (eq < l.size() && l[eq] != '=' && l[eq] != ':' && l[eq] != ';') ++eq;
    std::string pname = upper(std::string(l.substr(i, eq - i)));
    std::string pvalue;
    i = eq;
    if (i < l.size() && l[i] == '=') {
      ++i;
      bool quoted = false;
      while (i < l.size() && (quoted || (l[i] != ';' && l[i] != ':'))) {
        if (l[i] == '"') quoted = !quoted;
        else pvalue.push_back(l[i]);
        ++i;
      }
    }
    cl.params.emplace_back(std::move(pname), std::move(pvalue));
  }
  if (i >= l.size() || l[i] != ':') return std::nullopt;
  cl.value = std::string(l.substr(i + 1));
  return cl;
}

std::string param(const ContentLine& cl, std::string_view name) {
  for (const auto& [k, v] : cl.params)
    if (k == name) return v;
  return {};
}

// TEXT values: \\ \; \, \n \N (RFC 5545 3.3.11).
std::string unescape(std::string_view v) {
  std::string out;
  out.reserve(v.size());
  for (size_t i = 0; i < v.size(); ++i) {
    if (v[i] != '\\' || i + 1 >= v.size()) {
      out.push_back(v[i]);
      continue;
    }
    const char c = v[++i];
    out.push_back(c == 'n' || c == 'N' ? '\n' : c);
  }
  return out;
}

std::string trimmed(std::string s) {
  std::string_view v = s;
  trim_ascii(v);
  return std::string(v);
}

// A TEXT list split at unescaped commas (CATEGORIES).
std::vector<std::string> split_list(std::string_view v) {
  std::vector<std::string> out;
  size_t start = 0;
  for (size_t i = 0; i <= v.size(); ++i) {
    if (i < v.size() && v[i] == '\\') {
      ++i;
      continue;
    }
    if (i == v.size() || v[i] == ',') {
      std::string item = trimmed(unescape(v.substr(start, i - start)));
      if (!item.empty()) out.push_back(std::move(item));
      start = i + 1;
    }
  }
  return out;
}

bool all_digits(std::string_view s) {
  return !s.empty() && std::all_of(s.begin(), s.end(), [](char c) {
    return c >= '0' && c <= '9';
  });
}

CalendarTime read_time(const ContentLine& cl) {
  CalendarTime t;
  std::string v = trimmed(cl.value);
  // A DATE-TIME list (rare in DTSTART): the first one.
  v = v.substr(0, v.find(','));
  if (v.size() >= 8 && all_digits(std::string_view(v).substr(0, 8)))
    t.date = v.substr(0, 8);
  else
    return t;
  if (v.size() >= 15 && v[8] == 'T' && all_digits(std::string_view(v).substr(9, 6))) {
    t.time = v.substr(9, 6);
    t.utc = v.size() > 15 && (v[15] == 'Z' || v[15] == 'z');
    if (!t.utc) t.tzid = param(cl, "TZID");
  }
  return t;
}

std::string organizer_name(const ContentLine& cl) {
  std::string cn = trimmed(param(cl, "CN"));
  if (!cn.empty()) return cn;
  std::string v = trimmed(cl.value);
  if (starts_with_ci(v, "mailto:")) v.erase(0, 7);
  return v;
}

// --- dates -----------------------------------------------------------

int num(std::string_view s) {
  int n = 0;
  for (char c : s) n = n * 10 + (c - '0');
  return n;
}

// Days since 1970-01-01 (proleptic Gregorian; Howard Hinnant's algorithm).
long days_from_civil(int y, int m, int d) {
  y -= m <= 2;
  const long era = (y >= 0 ? y : y - 399) / 400;
  const long yoe = y - era * 400;
  const long doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
  const long doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
  return era * 146097 + doe - 719468;
}

constexpr const char* kMonths[] = {"January", "February", "March",     "April",
                                   "May",     "June",     "July",      "August",
                                   "September", "October", "November", "December"};
constexpr const char* kWeekdays[] = {"Thu", "Fri", "Sat", "Sun", "Mon", "Tue", "Wed"};

int month_of(std::string_view date) { return num(date.substr(4, 2)); }

bool valid_date(std::string_view date) {
  if (date.size() != 8) return false;
  const int m = month_of(date), d = num(date.substr(6, 2));
  return m >= 1 && m <= 12 && d >= 1 && d <= 31;
}

long day_number(std::string_view date) {
  return days_from_civil(num(date.substr(0, 4)), month_of(date), num(date.substr(6, 2)));
}

// "Sat 12 Sep 2026"
std::string format_day(std::string_view date) {
  if (!valid_date(date)) return std::string(date);
  const long dn = day_number(date);
  const int wd = static_cast<int>(((dn % 7) + 7) % 7);
  std::string out = kWeekdays[wd];
  out += ' ';
  out += std::to_string(num(date.substr(6, 2)));
  out += ' ';
  out += std::string(kMonths[month_of(date) - 1]).substr(0, 3);
  out += ' ';
  out += std::string(date.substr(0, 4));
  return out;
}

std::string civil_date(long dn) {
  // Inverse of days_from_civil.
  dn += 719468;
  const long era = (dn >= 0 ? dn : dn - 146096) / 146097;
  const long doe = dn - era * 146097;
  const long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  long y = yoe + era * 400;
  const long doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const long mp = (5 * doy + 2) / 153;
  const long d = doy - (153 * mp + 2) / 5 + 1;
  const long m = mp + (mp < 10 ? 3 : -9);
  y += m <= 2;
  char buf[64];
  std::snprintf(buf, sizeof buf, "%04ld%02ld%02ld", y, m, d);
  return buf;
}

std::string hhmm(std::string_view time) {
  return std::string(time.substr(0, 2)) + ":" + std::string(time.substr(2, 2));
}

std::string zone_suffix(const CalendarTime& t) {
  if (t.utc) return " UTC";
  if (!t.tzid.empty()) return " (" + t.tzid + ")";
  return {};
}

// "2026-09-12T20:00:00Z": only UTC times are instants without a zone table.
std::string iso_instant(const CalendarTime& t) {
  if (!t.utc || t.time.size() != 6) return {};
  return t.date.substr(0, 4) + "-" + t.date.substr(4, 2) + "-" + t.date.substr(6, 2) +
         "T" + t.time.substr(0, 2) + ":" + t.time.substr(2, 2) + ":" +
         t.time.substr(4, 2) + "Z";
}

std::string repeat_text(std::string_view rrule) {
  std::string freq, interval;
  for (std::string_view r = rrule; !r.empty();) {
    const size_t semi = r.find(';');
    std::string_view part = r.substr(0, semi);
    const size_t eq = part.find('=');
    if (eq != std::string_view::npos) {
      const std::string k = upper(std::string(part.substr(0, eq)));
      if (k == "FREQ") freq = upper(std::string(part.substr(eq + 1)));
      if (k == "INTERVAL") interval = std::string(part.substr(eq + 1));
    }
    if (semi == std::string_view::npos) break;
    r.remove_prefix(semi + 1);
  }
  static const std::map<std::string, std::pair<const char*, const char*>> kUnits = {
      {"SECONDLY", {"every second", "seconds"}}, {"MINUTELY", {"every minute", "minutes"}},
      {"HOURLY", {"hourly", "hours"}},           {"DAILY", {"daily", "days"}},
      {"WEEKLY", {"weekly", "weeks"}},           {"MONTHLY", {"monthly", "months"}},
      {"YEARLY", {"yearly", "years"}}};
  const auto it = kUnits.find(freq);
  if (it == kUnits.end()) return "repeats";
  if (all_digits(interval) && num(interval) > 1)
    return "repeats every " + interval + " " + it->second.second;
  return std::string("repeats ") + it->second.first;
}

// --- document --------------------------------------------------------

void append_plain_paragraphs(Document& doc, NodeId parent, std::string_view text) {
  std::string para;
  auto flush = [&] {
    std::string_view p = para;
    trim_ascii(p);
    if (!p.empty()) doc.append_text(doc.create(NodeKind::Paragraph, parent), std::string(p));
    para.clear();
  };
  size_t i = 0;
  while (i <= text.size()) {
    size_t e = text.find('\n', i);
    if (e == std::string_view::npos) e = text.size();
    std::string_view line = text.substr(i, e - i);
    trim_ascii(line);
    if (line.empty()) {
      flush();
    } else {
      if (!para.empty()) para.push_back('\n');
      para.append(line);
    }
    i = e + 1;
  }
  flush();
}

void add_field(Node& cap, std::string text, std::string rel,
               std::string datetime = {}) {
  InlineSpan s;
  s.role = InlineRole::Metadata;
  s.text = std::move(text);
  s.rel = std::move(rel);
  s.datetime = std::move(datetime);
  cap.spans.push_back(std::move(s));
}

void heading(Document& doc, NodeId parent, std::string text, std::string href = {}) {
  NodeId head = doc.create(NodeKind::Header, parent);
  InlineSpan s;
  s.kind = href.empty() ? InlineKind::Text : InlineKind::Link;
  s.text = std::move(text);
  s.href = std::move(href);
  doc.get(head).spans.push_back(std::move(s));
}

void append_event(Document& doc, NodeId parent, const CalendarEvent& e, int n) {
  NodeId art = doc.create(NodeKind::Article, parent);
  doc.get(art).label = "e" + std::to_string(n);
  std::string title = e.summary.empty() ? "(untitled event)" : e.summary;
  if (e.status == "CANCELLED") title = "Cancelled: " + title;
  heading(doc, art, std::move(title), e.url);
  NodeId cap = doc.create(NodeKind::Metadata, art);
  Node& c = doc.get(cap);
  add_field(c, format_event_when(e), "when", iso_instant(e.start));
  if (!e.rrule.empty()) add_field(c, repeat_text(e.rrule), "repeat");
  if (e.status == "TENTATIVE") add_field(c, "tentative", "status");
  if (!e.location.empty()) add_field(c, e.location, "location");
  if (!e.organizer.empty()) add_field(c, e.organizer, "organizer");
  if (!e.categories.empty()) {
    std::string cats;
    for (const std::string& k : e.categories) cats += (cats.empty() ? "" : ", ") + k;
    add_field(c, std::move(cats), "category");
  }
  append_plain_paragraphs(doc, art, e.description);
}

}  // namespace

bool path_uses_icalendar(std::string_view path) {
  path = path.substr(0, path.find_first_of("?#"));
  return path_ends_with_ci(path, ".ics") || path_ends_with_ci(path, ".ical") ||
         path_ends_with_ci(path, ".ifb");
}

bool looks_like_icalendar(std::string_view body) {
  body = skip_bom(body);
  while (!body.empty() && std::isspace(static_cast<unsigned char>(body.front())))
    body.remove_prefix(1);
  return starts_with_ci(body, "BEGIN:VCALENDAR");
}

bool is_webcal_url(std::string_view s) {
  trim_ascii(s);
  return starts_with_ci(s, "webcal://") || starts_with_ci(s, "webcals://");
}

std::string webcal_http_url(std::string_view s) {
  trim_ascii(s);
  if (starts_with_ci(s, "webcals://")) return "https://" + std::string(s.substr(10));
  if (starts_with_ci(s, "webcal://")) return "https://" + std::string(s.substr(9));
  return std::string(s);
}

std::optional<Calendar> read_icalendar(std::string_view text, std::string* err) {
  Calendar cal;
  bool in_calendar = false, seen_calendar = false;
  std::vector<std::string> stack;  // open components inside VCALENDAR
  CalendarEvent ev;
  std::string cal_desc;
  for (const std::string& raw : unfold(skip_bom(text))) {
    auto cl = split_line(raw);
    if (!cl) continue;
    if (cl->name == "BEGIN") {
      const std::string comp = upper(trimmed(cl->value));
      if (!in_calendar) {
        in_calendar = comp == "VCALENDAR";
        seen_calendar = seen_calendar || in_calendar;
        continue;
      }
      stack.push_back(comp);
      if (stack.size() == 1 && comp == "VEVENT") ev = CalendarEvent{};
      continue;
    }
    if (cl->name == "END") {
      const std::string comp = upper(trimmed(cl->value));
      if (stack.empty()) {
        if (comp == "VCALENDAR") in_calendar = false;
        continue;
      }
      if (stack.size() == 1 && stack.back() == "VEVENT") cal.events.push_back(std::move(ev));
      stack.pop_back();
      continue;
    }
    if (!in_calendar) continue;
    if (stack.empty()) {
      if (cl->name == "X-WR-CALNAME" || (cl->name == "NAME" && cal.name.empty()))
        cal.name = trimmed(unescape(cl->value));
      else if (cl->name == "X-WR-CALDESC" ||
               (cl->name == "DESCRIPTION" && cal.description.empty()))
        cal.description = trimmed(unescape(cl->value));
      continue;
    }
    if (stack.size() != 1 || stack.back() != "VEVENT") continue;
    const std::string& n = cl->name;
    if (n == "UID") ev.uid = trimmed(cl->value);
    else if (n == "SUMMARY") ev.summary = trimmed(unescape(cl->value));
    else if (n == "DESCRIPTION") ev.description = unescape(cl->value);
    else if (n == "LOCATION") ev.location = trimmed(unescape(cl->value));
    else if (n == "URL") ev.url = trimmed(cl->value);
    else if (n == "STATUS") ev.status = upper(trimmed(cl->value));
    else if (n == "ORGANIZER") ev.organizer = organizer_name(*cl);
    else if (n == "RRULE") ev.rrule = trimmed(cl->value);
    else if (n == "DTSTART") ev.start = read_time(*cl);
    else if (n == "DTEND") ev.end = read_time(*cl);
    else if (n == "CATEGORIES")
      for (std::string& k : split_list(cl->value)) ev.categories.push_back(std::move(k));
  }
  if (!seen_calendar) {
    if (err) *err = "not an iCalendar file (no BEGIN:VCALENDAR)";
    return std::nullopt;
  }
  // Only http(s) event links: a calendar may carry anything in URL.
  for (CalendarEvent& e : cal.events)
    if (!starts_with_ci(e.url, "https://") && !starts_with_ci(e.url, "http://"))
      e.url.clear();
  return cal;
}

std::string format_event_when(const CalendarEvent& e) {
  const CalendarTime& s = e.start;
  if (s.empty()) return "no date";
  std::string out = format_day(s.date);
  if (s.time.empty()) {
    // All-day: DTEND is the day after the last one.
    if (!e.end.empty() && e.end.time.empty() && valid_date(s.date) &&
        valid_date(e.end.date)) {
      const long last = day_number(e.end.date) - 1;
      if (last > day_number(s.date)) out += " – " + format_day(civil_date(last));
    }
    return out;
  }
  out += ", " + hhmm(s.time);
  const CalendarTime& t = e.end;
  if (!t.empty() && t.time.size() == 6 && t.utc == s.utc && t.tzid == s.tzid) {
    if (t.date == s.date) out += "–" + hhmm(t.time);
    else out += " – " + format_day(t.date) + ", " + hhmm(t.time);
  }
  return out + zone_suffix(s);
}

std::optional<Document> parse_icalendar(std::string_view text, std::string_view url_in,
                                        std::string* err, std::string_view today) {
  auto cal = read_icalendar(text, err);
  if (!cal) return std::nullopt;
  const std::string url(url_in);

  std::vector<const CalendarEvent*> dated, undated;
  for (const CalendarEvent& e : cal->events)
    (valid_date(e.start.date) ? dated : undated).push_back(&e);
  std::stable_sort(dated.begin(), dated.end(),
                   [](const CalendarEvent* a, const CalendarEvent* b) {
                     if (a->start.date != b->start.date) return a->start.date < b->start.date;
                     return a->start.time < b->start.time;  // all-day first
                   });

  Document doc;
  NodeId root = doc.create(NodeKind::Document);
  const std::string title = cal->name.empty() ? (url.empty() ? "Calendar" : url) : cal->name;
  doc.meta.title = title;
  NodeId sec = doc.create(NodeKind::Section, root);
  doc.get(sec).label = "calendar";
  heading(doc, sec, title);
  if (!cal->description.empty() && cal->description != title)
    doc.append_text(doc.create(NodeKind::Paragraph, sec), cal->description,
                    InlineKind::Emphasis);
  if (cal->events.empty())
    doc.append_text(doc.create(NodeKind::Paragraph, sec), "This calendar has no events.");
  else if (!dated.empty()) {
    const std::string& first = dated.front()->start.date;
    const std::string& last = dated.back()->start.date;
    doc.append_text(doc.create(NodeKind::Paragraph, sec),
                    first == last ? format_day(first)
                                  : format_day(first) + " – " + format_day(last));
  }

  // Upcoming months first, then the earlier ones (each in date order).
  const std::string this_month =
      today.size() >= 6 ? std::string(today.substr(0, 6)) : std::string{};
  auto earlier = [&](const CalendarEvent* e) {
    return !this_month.empty() && e->start.date.substr(0, 6) < this_month;
  };
  std::stable_partition(dated.begin(), dated.end(),
                        [&](const CalendarEvent* e) { return !earlier(e); });

  int n = 0;
  NodeId earlier_sec = INVALID_NODE;
  std::string month;
  NodeId month_sec = INVALID_NODE;
  for (const CalendarEvent* e : dated) {
    NodeId parent = sec;
    if (earlier(e)) {
      if (earlier_sec == INVALID_NODE) {
        earlier_sec = doc.create(NodeKind::Section, sec);
        doc.get(earlier_sec).label = "earlier";
        heading(doc, earlier_sec, "Earlier events");
        month.clear();
      }
      parent = earlier_sec;
    }
    const std::string m = e->start.date.substr(0, 6);
    if (m != month) {
      month = m;
      month_sec = doc.create(NodeKind::Section, parent);
      doc.get(month_sec).label = "m" + m.substr(0, 4) + "-" + m.substr(4, 2);
      heading(doc, month_sec,
              std::string(kMonths[month_of(e->start.date) - 1]) + " " + m.substr(0, 4));
    }
    append_event(doc, month_sec, *e, ++n);
  }
  if (!undated.empty()) {
    NodeId s = doc.create(NodeKind::Section, sec);
    doc.get(s).label = "undated";
    heading(doc, s, "Without a date");
    for (const CalendarEvent* e : undated) append_event(doc, s, *e, ++n);
  }

  NodeId foot = doc.create(NodeKind::Paragraph, root);
  const size_t count = cal->events.size();
  doc.append_text(foot, std::to_string(count) + (count == 1 ? " event" : " events"));
  if (!url.empty()) {
    doc.append_text(foot, " · ");
    InlineSpan fs;
    fs.kind = InlineKind::Link;
    fs.text = url;
    fs.href = url;
    doc.get(foot).spans.push_back(std::move(fs));
  }
  return doc;
}

std::string icalendar_today() {
  const std::time_t now = std::time(nullptr);
  std::tm tm{};
#if defined(_WIN32)
  localtime_s(&tm, &now);
#else
  localtime_r(&now, &tm);
#endif
  char buf[48];
  std::snprintf(buf, sizeof buf, "%04d%02d%02d", tm.tm_year + 1900, tm.tm_mon + 1,
                tm.tm_mday);
  return buf;
}

#if defined(XANATOO_HTTPS) && XANATOO_HTTPS

std::optional<Document> calendar_fetch(std::string_view url_in, std::string* err) {
  static const std::string kUserAgent = user_agent("calendar reader");
  const std::string url = webcal_http_url(url_in);
  std::cerr << "Calendar: GET " << url << "\n";
  auto resp = https_get_follow(url, kUserAgent, err);
  if (!resp) return std::nullopt;
  if (resp->status != 200) {
    if (err) *err = http_status_error(resp->status);
    return std::nullopt;
  }
  // Charset from the header, else UTF-8 (RFC 5545's default).
  const std::string charset = detect_charset(resp->content_type, resp->body);
  std::string body = to_utf8(std::move(resp->body), charset);
  return parse_icalendar(body, url_in, err, icalendar_today());
}

#endif  // XANATOO_HTTPS

}  // namespace xanatoo
