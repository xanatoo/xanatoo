// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

// iCalendar (RFC 5545, `.ics`, text/calendar) as a read-only document:
// the calendar's events by month, upcoming ones first. Pure code, no
// network: web_fetch hands it text/calendar bodies, parse_document local
// `.ics` files. docs/dev/SERVICES.md "Calendars".

#include "xanatoo/types.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace xanatoo {

// `.ics` / `.ical` / `.ifb` (query and fragment ignored).
bool path_uses_icalendar(std::string_view path);

// The body starts (after a BOM / blank lines) with BEGIN:VCALENDAR.
bool looks_like_icalendar(std::string_view body);

// `webcal://host/…` (the subscription scheme) and `webcals://`: fetched
// over HTTPS and always read as a calendar, whatever the Content-Type
// (GitHub release assets are application/octet-stream attachments).
bool is_webcal_url(std::string_view s);
// The https:// URL of a webcal address; other addresses unchanged.
std::string webcal_http_url(std::string_view s);

// One VEVENT, values unescaped. Dates are kept as written: "YYYYMMDD"
// (all-day) or "YYYYMMDDTHHMMSS" with `utc` for a trailing Z, else local
// to `tzid` (floating when that is empty).
struct CalendarTime {
  std::string date;  // YYYYMMDD
  std::string time;  // HHMMSS, empty for an all-day date
  bool utc = false;
  std::string tzid;
  bool empty() const { return date.empty(); }
};

struct CalendarEvent {
  std::string uid;
  std::string summary;
  std::string description;
  std::string location;
  std::string url;
  std::string status;     // upper case: CONFIRMED, TENTATIVE, CANCELLED
  std::string organizer;  // CN, else the address without mailto:
  std::string rrule;      // raw RRULE value
  std::vector<std::string> categories;
  CalendarTime start;
  CalendarTime end;       // DTEND (exclusive for all-day dates)
};

struct Calendar {
  std::string name;
  std::string description;
  std::vector<CalendarEvent> events;  // in file order
};

// Unfolds, unescapes and collects the VEVENTs; nullopt when there is no
// VCALENDAR at all.
std::optional<Calendar> read_icalendar(std::string_view text,
                                       std::string* err = nullptr);

// "Sat 12 Sep 2026", "Sat 12 Sep 2026, 20:00–22:00 UTC", …
std::string format_event_when(const CalendarEvent& e);

// The calendar as a document: a Section headed by its name, one Section
// per month ("September 2026", label "m2026-09") of event Articles
// (summary linked to the event URL; when / location / categories as a
// record; the description as paragraphs). Months from `today`
// ("YYYYMMDD"; empty = keep every month in order) come first, earlier
// ones after them under "Earlier events".
std::optional<Document> parse_icalendar(std::string_view text,
                                        std::string_view url,
                                        std::string* err = nullptr,
                                        std::string_view today = {});

// Today's local date as "YYYYMMDD", for parse_icalendar.
std::string icalendar_today();

#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
// GET the https:// form of a webcal address and read the body as a
// calendar (redirects followed, Content-Type ignored).
std::optional<Document> calendar_fetch(std::string_view url,
                                       std::string* err = nullptr);
#endif

}  // namespace xanatoo
