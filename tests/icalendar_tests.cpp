// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// Offline tests for icalendar.hpp: unfolding, parameters, TEXT escapes,
// dates and times, VEVENTs among other components, and the document of
// months with upcoming events first. Part of xanatoo_tests.

#include "xanatoo/icalendar.hpp"

#include "xanatoo/attribution.hpp"
#include "xanatoo/download.hpp"

#include <cstdio>
#include <string>
#include <vector>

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

using xanatoo::Document;
using xanatoo::Node;
using xanatoo::NodeId;
using xanatoo::NodeKind;

// CRLF line ends, a fold inside a multi-byte character, a VTIMEZONE and a
// VALARM whose properties must not leak into the events.
const char* const kSample =
    "\xEF\xBB\xBF"
    "BEGIN:VCALENDAR\r\n"
    "VERSION:2.0\r\n"
    "PRODID:-//test//EN\r\n"
    "X-WR-CALNAME:Film Calendar \xC2\xB7 Germany\r\n"
    "X-WR-CALDESC:Releases\\, by date\r\n"
    "BEGIN:VTIMEZONE\r\n"
    "TZID:Europe/Berlin\r\n"
    "BEGIN:STANDARD\r\n"
    "DTSTART:19701025T030000\r\n"
    "END:STANDARD\r\n"
    "END:VTIMEZONE\r\n"
    "BEGIN:VEVENT\r\n"
    "UID:b@test\r\n"
    "DTSTART;VALUE=DATE:20261218\r\n"
    "DTEND;VALUE=DATE:20261221\r\n"
    "SUMMARY:Festival\r\n"
    "CATEGORIES:Drama,Sci\\,Fi\r\n"
    "CATEGORIES:Kino\r\n"
    "DESCRIPTION:Im Kino\\n\\nDer R\xC3\r\n"
    " \xBC" "cken\\; more\r\n"
    "URL;VALUE=URI:https://filmcalendar.app/de/film/\r\n"
    " 1-festival\r\n"
    "BEGIN:VALARM\r\n"
    "ACTION:DISPLAY\r\n"
    "DESCRIPTION:Reminder\r\n"
    "END:VALARM\r\n"
    "END:VEVENT\r\n"
    "BEGIN:VEVENT\r\n"
    "UID:a@test\r\n"
    "DTSTART;TZID=\"Europe/Berlin\":20261212T200000\r\n"
    "DTEND;TZID=Europe/Berlin:20261212T220000\r\n"
    "SUMMARY;LANGUAGE=de:Premiere\r\n"
    "LOCATION:Kino 1\\, Berlin\r\n"
    "ORGANIZER;CN=\"Doe, Jane\":mailto:jane@example.org\r\n"
    "RRULE:FREQ=WEEKLY;INTERVAL=2\r\n"
    "URL:javascript:alert(1)\r\n"
    "END:VEVENT\r\n"
    "BEGIN:VEVENT\r\n"
    "UID:c@test\r\n"
    "DTSTART:20260912T180000Z\r\n"
    "DTEND:20260913T010000Z\r\n"
    "SUMMARY:Old screening\r\n"
    "STATUS:CANCELLED\r\n"
    "END:VEVENT\r\n"
    "BEGIN:VEVENT\r\n"
    "SUMMARY:Someday\r\n"
    "END:VEVENT\r\n"
    "END:VCALENDAR\r\n";

void test_predicates() {
  EXPECT(xanatoo::path_uses_icalendar("/home/me/cal.ics"));
  EXPECT(xanatoo::path_uses_icalendar("https://x.org/a.ICS?x=1"));
  EXPECT(!xanatoo::path_uses_icalendar("https://x.org/ics/page"));
  EXPECT(xanatoo::looks_like_icalendar("\xEF\xBB\xBF\r\nBEGIN:VCALENDAR\r\n"));
  EXPECT(xanatoo::looks_like_icalendar("begin:vcalendar\n"));
  EXPECT(!xanatoo::looks_like_icalendar("<html>BEGIN:VCALENDAR"));
  EXPECT(xanatoo::is_webcal_url("webcal://example.org/cal.ics"));
  EXPECT(!xanatoo::is_webcal_url("https://example.org/cal.ics"));
  EXPECT(xanatoo::webcal_http_url("webcal://example.org/c?x=1") ==
         "https://example.org/c?x=1");
  EXPECT(xanatoo::webcal_http_url("webcals://example.org/c") == "https://example.org/c");
  // Calendar feeds are attachments; they are shown, not downloaded.
  EXPECT(!xanatoo::download_response("https://filmcalendar.app/api/calendar",
                                     "text/calendar; charset=utf-8",
                                     "attachment; filename=\"film.ics\""));
  EXPECT(xanatoo::download_response("https://x.org/a", "text/plain",
                                    "attachment; filename=\"a.txt\""));
  // A .ics path served as plain bytes (aieventlist.ai) is read too.
  EXPECT(!xanatoo::download_response("https://aieventlist.ai/cities/belgrade/events.ics",
                                     "application/octet-stream", ""));
  EXPECT(xanatoo::download_response("https://x.org/a.bin",
                                    "application/octet-stream", ""));
}

void test_read() {
  std::string err;
  auto cal = xanatoo::read_icalendar(kSample, &err);
  EXPECT(cal.has_value());
  if (!cal) return;
  EXPECT(cal->name == "Film Calendar \xC2\xB7 Germany");
  EXPECT(cal->description == "Releases, by date");
  EXPECT(cal->events.size() == 4);
  if (cal->events.size() != 4) return;
  const auto& b = cal->events[0];
  EXPECT(b.uid == "b@test");
  EXPECT(b.start.date == "20261218" && b.start.time.empty());
  EXPECT(b.end.date == "20261221");
  EXPECT(b.description == "Im Kino\n\nDer R\xC3\xBC" "cken; more");  // not the alarm's
  EXPECT(b.url == "https://filmcalendar.app/de/film/1-festival");
  EXPECT((b.categories == std::vector<std::string>{"Drama", "Sci,Fi", "Kino"}));
  const auto& a = cal->events[1];
  EXPECT(a.summary == "Premiere");
  EXPECT(a.start.date == "20261212" && a.start.time == "200000");
  EXPECT(!a.start.utc && a.start.tzid == "Europe/Berlin");
  EXPECT(a.location == "Kino 1, Berlin");
  EXPECT(a.organizer == "Doe, Jane");
  EXPECT(a.url.empty());  // only http(s) links
  EXPECT(xanatoo::format_event_when(a) == "Sat 12 Dec 2026, 20:00–22:00 (Europe/Berlin)");
  EXPECT(xanatoo::format_event_when(b) == "Fri 18 Dec 2026 – Sun 20 Dec 2026");
  const auto& c = cal->events[2];
  EXPECT(c.start.utc && c.status == "CANCELLED");
  EXPECT(xanatoo::format_event_when(c) ==
         "Sat 12 Sep 2026, 18:00 – Sun 13 Sep 2026, 01:00 UTC");
  EXPECT(xanatoo::format_event_when(cal->events[3]) == "no date");

  EXPECT(!xanatoo::read_icalendar("<html></html>", &err));
  EXPECT(!err.empty());
  auto empty = xanatoo::read_icalendar("BEGIN:VCALENDAR\nEND:VCALENDAR\n");
  EXPECT(empty && empty->events.empty());
}

std::string head_text(const Document& doc, NodeId id) {
  for (NodeId c : doc.get(id).children)
    if (doc.get(c).kind == NodeKind::Header && !doc.get(c).spans.empty())
      return doc.get(c).spans[0].text;
  return {};
}

std::vector<NodeId> kids(const Document& doc, NodeId id, NodeKind kind) {
  std::vector<NodeId> out;
  for (NodeId c : doc.get(id).children)
    if (doc.get(c).kind == kind) out.push_back(c);
  return out;
}

void test_document() {
  auto doc = xanatoo::parse_icalendar(kSample, "https://filmcalendar.app/api/calendar",
                                      nullptr, "20261211");
  EXPECT(doc.has_value());
  if (!doc) return;
  EXPECT(doc->meta.title == "Film Calendar \xC2\xB7 Germany");
  NodeId root = 0;
  for (NodeId i = 0; i < doc->nodes.size(); ++i)
    if (doc->get(i).kind == NodeKind::Document) root = i;
  const auto secs = kids(*doc, root, NodeKind::Section);
  EXPECT(secs.size() == 1);
  if (secs.empty()) return;
  const NodeId cal = secs[0];
  EXPECT(doc->get(cal).label == "calendar");
  // December (upcoming) first, then Earlier → September, then undated.
  const auto parts = kids(*doc, cal, NodeKind::Section);
  EXPECT(parts.size() == 3);
  if (parts.size() != 3) return;
  EXPECT(doc->get(parts[0]).label == "m2026-12");
  EXPECT(head_text(*doc, parts[0]) == "December 2026");
  EXPECT(doc->get(parts[1]).label == "earlier");
  EXPECT(doc->get(parts[2]).label == "undated");
  const auto dec = kids(*doc, parts[0], NodeKind::Article);
  EXPECT(dec.size() == 2);
  if (dec.size() == 2) {
    EXPECT(head_text(*doc, dec[0]) == "Premiere");  // the 12th before the 18th
    EXPECT(head_text(*doc, dec[1]) == "Festival");
    // The festival's title links to the event page; the record joins fields.
    for (NodeId c : doc->get(dec[1]).children) {
      const Node& n = doc->get(c);
      if (n.kind == NodeKind::Header)
        EXPECT(n.spans[0].href == "https://filmcalendar.app/de/film/1-festival");
      if (n.kind == NodeKind::Metadata)
        EXPECT(xanatoo::record_text(n) ==
               "Fri 18 Dec 2026 – Sun 20 Dec 2026 · Drama, Sci,Fi, Kino");
    }
    EXPECT(kids(*doc, dec[1], NodeKind::Paragraph).size() == 2);
  }
  const auto old_months = kids(*doc, parts[1], NodeKind::Section);
  EXPECT(old_months.size() == 1 && doc->get(old_months[0]).label == "m2026-09");
  if (!old_months.empty()) {
    const auto old = kids(*doc, old_months[0], NodeKind::Article);
    EXPECT(old.size() == 1 && head_text(*doc, old[0]) == "Cancelled: Old screening");
    for (NodeId c : doc->get(old[0]).children)
      if (doc->get(c).kind == NodeKind::Metadata)
        EXPECT(doc->get(c).spans[0].datetime == "2026-09-12T18:00:00Z");
  }

  // Without a date for today everything stays in date order.
  auto plain = xanatoo::parse_icalendar(kSample, "", nullptr);
  EXPECT(plain.has_value());
  if (plain) {
    NodeId c = 0;
    for (NodeId i = 0; i < plain->nodes.size(); ++i)
      if (plain->get(i).label == "calendar") c = i;
    const auto p = kids(*plain, c, NodeKind::Section);
    EXPECT(p.size() == 3 && plain->get(p[0]).label == "m2026-09" &&
           plain->get(p[1]).label == "m2026-12");
  }
}

}  // namespace

void test_icalendar(int& passed, int& failed) {
  test_predicates();
  test_read();
  test_document();
  passed += g_passed;
  failed += g_failed;
}
