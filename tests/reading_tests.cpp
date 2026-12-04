// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// Offline tests for the reading trail (reading.hpp, docs/READING.md): unit
// keys and costs, the credit split, the gates and the side store deltas.
// Part of xanatoo_tests (test_reading is called from unit_tests.cpp).

#include "xanatoo/parse.hpp"
#include "xanatoo/paths.hpp"
#include "xanatoo/reading.hpp"
#include "xanatoo/sidestore.hpp"

#include <cmath>
#include <cstdio>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#if defined(_WIN32)
#include <process.h>
#define XANATOO_PID _getpid()
#else
#include <unistd.h>
#define XANATOO_PID getpid()
#endif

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
#define EXPECT(x) expect((x), #x, __FILE__, __LINE__)

bool near(float a, float b, float eps = 1e-3f) { return std::fabs(a - b) <= eps; }

using namespace xanatoo;

void test_reading_keys() {
  EXPECT(reading_normalize("  a \n\t b  ") == "a b");
  EXPECT(reading_normalize("") == "");
  EXPECT(reading_hash("a b") == reading_hash(reading_normalize(" a  b ")));
  EXPECT(reading_hash("x") != reading_hash("y"));
  EXPECT(reading_hash("") != 0);
}

void test_reading_units() {
  const Document doc = parse_markup(
      "# Title\n\nSame text.\n\nSame text.\n\nOther paragraph here.\n");
  const ReadingUnits u = reading_units(doc);
  EXPECT(u.units.size() >= 4);
  // The repeated paragraph gets two distinct keys.
  std::vector<uint64_t> same;
  for (const ReadingUnit& r : u.units)
    if (r.key == reading_hash("Same text.") ||
        r.key == reading_hash(std::string("Same text.") + "\x1f#1"))
      same.push_back(r.key);
  EXPECT(same.size() == 2 && same[0] != same[1]);
  // Cost: characters at 25/s; the heading at half.
  float title = -1.f, para = -1.f;
  for (const ReadingUnit& r : u.units) {
    if (r.key == reading_hash("Title")) title = r.cost;
    if (r.key == reading_hash("Other paragraph here.")) para = r.cost;
  }
  EXPECT(near(para, 21.f / 25.f));
  EXPECT(near(title, 5.f / 25.f * 0.5f));
  for (const auto& [node, range] : u.by_node) EXPECT(range.second > range.first);

  // Long blocks are split into chunks covering 0…1.
  std::string longtext;
  for (int i = 0; i < 400; ++i) longtext += "word" + std::to_string(i) + " ";
  ReadingCosts small;
  small.chunk_bytes = 500;
  const ReadingUnits lu = reading_units(parse_markup(longtext), small);
  EXPECT(lu.units.size() > 3);
  EXPECT(near(lu.units.front().begin, 0.f));
  EXPECT(near(lu.units.back().end, 1.f));
  for (size_t i = 1; i < lu.units.size(); ++i)
    EXPECT(near(lu.units[i].begin, lu.units[i - 1].end));
  // Same text, same keys: independent of everything but content.
  const ReadingUnits again = reading_units(parse_markup(longtext), small);
  EXPECT(again.units.size() == lu.units.size() &&
         again.units[1].key == lu.units[1].key);
}

void test_reading_credit() {
  EXPECT(reading_slices(0.f, 1.f) == kReadingAllSeen);
  EXPECT(reading_slices(0.f, 0.5f) == 0x00FF);
  EXPECT(reading_slices(0.5f, 0.5f) == 0);

  ReadingTrail t;
  // Two units fully visible, costs 1 and 3: time splits 1:3.
  std::vector<ReadingVisible> vis{{1, 1.f, 0.f, 1.f}, {2, 3.f, 0.f, 1.f}};
  EXPECT(near(reading_credit(t, vis, 2.f, 100), 2.f));
  EXPECT(near(t[1].credit, 0.5f) && near(t[2].credit, 1.5f));
  EXPECT(near(reading_fraction(t[1]), 0.5f));
  // Unit 1 fills first; the rest goes to unit 2 (unread before re-reading).
  float fresh2 = 0.f;
  reading_credit(t, vis, 2.f, 200, &fresh2);
  EXPECT(near(fresh2, 2.f));
  EXPECT(near(t[1].credit, 1.f));
  EXPECT(near(t[2].credit, 3.f));
  EXPECT(near(t[1].pending_credit, 1.f));
  // All read: re-reading, capped at twice the cost; none of it is fresh.
  float fresh = -1.f;
  reading_credit(t, vis, 100.f, 300, &fresh);
  EXPECT(near(fresh, 0.f));
  EXPECT(near(t[1].credit, 2.f) && near(t[2].credit, 6.f));
  EXPECT(near(reading_fraction(t[2]), 1.f));
  EXPECT(t[1].first_time == 100 && t[1].last_time == 300);

  // Half visible: credit only up to the seen half.
  ReadingTrail h;
  std::vector<ReadingVisible> half{{7, 4.f, 0.f, 0.5f}};
  reading_credit(h, half, 100.f, 1);
  EXPECT(near(h[7].credit, 2.f));
  EXPECT(h[7].seen == 0x00FF);
  EXPECT(near(reading_cap(h[7]), 2.f));
}

ReadingUnit unit(uint64_t key, float cost) {
  ReadingUnit u;
  u.key = key;
  u.cost = cost;
  return u;
}

// Node 1: one unit; node 2: two chunks, [0, 0.5) and [0.5, 1).
ReadingUnits two_blocks() {
  ReadingUnits u;
  u.units.push_back({1, 0.f, 1.f, 11, 4.f});
  u.units.push_back({2, 0.f, 0.5f, 21, 2.f});
  u.units.push_back({2, 0.5f, 1.f, 22, 2.f});
  u.by_node[1] = {0, 1};
  u.by_node[2] = {1, 3};
  u.total_cost = 8.f;
  return u;
}

void test_reading_visible() {
  const ReadingUnits u = two_blocks();
  float cost = 0.f;
  // Scrolling: block 1 at 0–100, block 2 at 100–300; view 50–200.
  const std::vector<ReadingBox> flow = {{1, 0.f, 100.f}, {2, 100.f, 200.f}};
  auto vis = reading_visible(u, flow, 50.f, 200.f, false, cost);
  EXPECT(vis.size() == 2);
  EXPECT(vis[0].key == 11 && near(vis[0].top, 0.5f) && near(vis[0].bottom, 1.f));
  EXPECT(vis[1].key == 21 && near(vis[1].top, 0.f) && near(vis[1].bottom, 1.f));
  EXPECT(near(cost, 2.f + 2.f));
  // Not paged, a second box of a block is ignored.
  const std::vector<ReadingBox> twice = {{1, 0.f, 100.f}, {1, 500.f, 100.f}};
  EXPECT(reading_visible(u, twice, 500.f, 600.f, false, cost).empty());
  // Paged: block 2 cut in two pieces of 100, the second on the next page
  // (y 1000). Only that page is on screen: the second chunk.
  const std::vector<ReadingBox> paged = {
      {1, 0.f, 100.f}, {2, 100.f, 100.f}, {2, 1000.f, 100.f}};
  vis = reading_visible(u, paged, 1000.f, 1500.f, true, cost);
  EXPECT(vis.size() == 1 && vis[0].key == 22);
  EXPECT(near(vis[0].top, 0.f) && near(vis[0].bottom, 1.f));
  EXPECT(near(cost, 2.f));
  // Both pages side by side (a two-column spread): the whole block.
  const std::vector<ReadingBox> spread = {
      {1, 0.f, 100.f}, {2, 100.f, 100.f}, {2, 0.f, 100.f}};
  vis = reading_visible(u, spread, 0.f, 500.f, true, cost);
  EXPECT(vis.size() == 3 && near(cost, 8.f));
}

void test_reading_hear() {
  const ReadingUnits u = two_blocks();
  ReadingTrail t;
  // The first quarter of block 2: half of chunk 21, all of it heard.
  EXPECT(near(reading_hear(t, u, 2, 0.f, 0.25f, 100), 1.f));
  EXPECT(near(t[21].credit, 1.f) && (t[21].flags & kReadHeard));
  EXPECT(t[21].seen == 0x00FF && t[21].done_time == 0);
  EXPECT(!t.contains(22));
  // The rest of the block: chunk 21 full, chunk 22 full.
  EXPECT(near(reading_hear(t, u, 2, 0.25f, 1.f, 200), 3.f));
  EXPECT(near(reading_fraction(t[21]), 1.f) && t[21].done_time == 200);
  EXPECT(t[22].seen == kReadingAllSeen && near(t[22].pending_credit, 2.f));
  // Heard again: nothing more (re-reading is for the eyes).
  EXPECT(near(reading_hear(t, u, 2, 0.f, 1.f, 300), 0.f));
  // A short sentence still marks the slice it touches.
  EXPECT(near(reading_hear(t, u, 1, 0.5f, 0.51f, 400), 0.04f));
  EXPECT(t[11].seen == (1u << 8));
  EXPECT(near(reading_hear(t, u, 9, 0.f, 1.f, 400), 0.f));  // no units
}

void test_reading_media() {
  EXPECT(reading_bucket_key(0) == reading_hash("t:0"));
  EXPECT(reading_bucket_key(3) == reading_hash("t:30"));
  EXPECT(reading_bucket_count(0) == 0 && reading_bucket_count(25) == 3);
  ReadingTrail t;
  // 0.25 s of play at 1×: a quarter-slice of bucket 0 (4 slices of 0.625 s
  // touched would allow more; credit is the time played).
  EXPECT(near(reading_play(t, 0.0, 0.25, 0.25, 1.0, 25.0, 100), 0.25f));
  const uint64_t b0 = reading_bucket_key(0), b1 = reading_bucket_key(1),
                 b2 = reading_bucket_key(2);
  EXPECT((t[b0].flags & kReadPlayed) && t[b0].seen == 1u && near(t[b0].cost, 10.f));
  // Across a bucket border at 2×.
  EXPECT(near(reading_play(t, 9.5, 10.5, 0.5, 2.0, 25.0, 200), 1.f));
  EXPECT(t.contains(b1) && near(t[b1].credit, 0.5f));
  // A seek forward, a jump back, too fast or too slow: nothing.
  EXPECT(reading_play(t, 10.5, 18.0, 0.25, 1.0, 25.0, 300) == 0.f);
  EXPECT(reading_play(t, 18.0, 2.0, 0.25, 1.0, 25.0, 300) == 0.f);
  EXPECT(reading_play(t, 2.0, 2.75, 0.25, 3.0, 25.0, 300) == 0.f);
  EXPECT(reading_play(t, 2.0, 2.1, 0.25, 0.4, 25.0, 300) == 0.f);
  // The last bucket is 5 s long; play past the end is cut.
  for (double s = 20.0; s < 25.0; s += 0.25)
    reading_play(t, s, s + 0.25, 0.25, 1.0, 25.0, 400);
  EXPECT(near(t[b2].cost, 5.f) && near(t[b2].credit, 5.f, 0.01f));
  EXPECT(t[b2].done_time == 400 && t[b2].seen == kReadingAllSeen);
  EXPECT(!t.contains(reading_bucket_key(3)));
  const std::vector<float> f = reading_media_fractions(t, 25.0);
  EXPECT(f.size() == 3 && near(f[2], 1.f) && near(f[1], 0.05f));
  EXPECT(near(reading_media_read(t, 25.0), 0.75f + 0.5f + 5.f, 0.01f));
  // Played again: up to twice the bucket, like re-reading.
  for (int i = 0; i < 3; ++i)
    for (double s = 20.0; s < 25.0; s += 0.25)
      reading_play(t, s, s + 0.25, 0.25, 1.0, 25.0, 500);
  EXPECT(near(t[b2].credit, 10.f, 0.01f) && t[b2].done_time == 400);
  // Resume: not at the very start, not at the end.
  EXPECT(!reading_media_resume(0.0, 600.0) && !reading_media_resume(3.0, 600.0));
  EXPECT(reading_media_resume(42.0, 600.0) == std::optional<double>(42.0));
  EXPECT(!reading_media_resume(590.0, 600.0));
  EXPECT(reading_media_resume(590.0, 0.0) == std::optional<double>(590.0));
}

void test_reading_slice6() {
  // Hints: a weighted unit gets its weight's share of the time.
  {
    ReadingTrail t;
    std::vector<ReadingVisible> vis{{11, 10.f, 0.f, 1.f}, {21, 10.f, 0.f, 1.f}};
    vis[1].weight = kReadingHintWeight;
    reading_credit(t, vis, 4.f, 1);
    EXPECT(near(t[11].credit, 1.f) && near(t[21].credit, 3.f));
  }
  // Mark read / unread.
  {
    const ReadingUnits u = two_blocks();
    ReadingTrail t;
    std::vector<ReadingVisible> vis{{11, 4.f, 0.f, 1.f}};
    reading_credit(t, vis, 1.f, 1);
    EXPECT(near(reading_mark_read(t, u, 0, 2, 50), 3.f + 2.f));
    EXPECT(near(t[11].credit, 4.f) && t[11].seen == kReadingAllSeen &&
           (t[11].flags & kReadManual) && t[11].done_time == 50 &&
           near(t[11].pending_credit, 4.f));
    EXPECT(near(t[21].credit, 2.f) && t[21].first_time == 50);
    EXPECT(!t.contains(22));
    // Marking again adds nothing.
    EXPECT(near(reading_mark_read(t, u, 0, 2, 60), 0.f) && t[11].done_time == 50);
    const std::vector<uint64_t> gone = reading_mark_unread(t, u, 1, 3);
    EXPECT(gone == std::vector<uint64_t>{21});
    EXPECT(t.contains(11) && !t.contains(21));
    EXPECT(reading_mark_unread(t, u, 0, 99).size() == 1 && t.empty());
  }
  // Units carry their kind.
  {
    const ReadingUnits u = reading_units(parse_markup("Some text.\n"));
    EXPECT(!u.units.empty() && u.units[0].kind == ReadingKind::Text);
  }
  // Pace.
  {
    ReadingPace p;
    EXPECT(!reading_pace_wpm(p) && !reading_pace_page_s(p));
    EXPECT(!reading_pace_add(p, 0.0, 100.0, 0.0));
    // 20 chars/s over two minutes: 200 words per minute.
    for (int i = 0; i < 12; ++i) EXPECT(reading_pace_add(p, 10.0, 200.0, 25.0));
    EXPECT(reading_pace_wpm(p) == std::optional<int>(200));
    // Far off (ten times faster): dropped.
    EXPECT(!reading_pace_add(p, 1.0, 200.0, 20.0));
    EXPECT(reading_pace_wpm(p) == std::optional<int>(200));
    // A slower stretch pulls it down, newer samples weigh more.
    for (int i = 0; i < 5; ++i) reading_pace_add(p, 10.0, 100.0, 20.0);
    const int slower = reading_pace_wpm(p).value_or(0);
    EXPECT(slower > 100 && slower < 200);
    // Clamped.
    ReadingPace fast{100.0, 100.0 * 200.0};
    EXPECT(reading_pace_wpm(fast) == std::optional<int>(800));
    // Pages: none before five, then seconds per page.
    ReadingPace pages;
    reading_pace_add(pages, 12.0, 1.0, 0.0);
    EXPECT(!reading_pace_page_s(pages));
    // (Decayed: six samples are not quite five pages yet.)
    for (int i = 0; i < 5; ++i) reading_pace_add(pages, 12.0, 1.0, 1.0 / 12.0);
    EXPECT(!reading_pace_page_s(pages));
    for (int i = 0; i < 3; ++i) reading_pace_add(pages, 12.0, 1.0, 1.0 / 12.0);
    EXPECT(reading_pace_page_s(pages) == std::optional<int>(12));
  }
}

void test_reading_continue() {
  ReadingUnits u;
  for (uint64_t k = 1; k <= 5; ++k) u.units.push_back(unit(k, 2.f));
  u.total_cost = 10.f;
  ReadingTrail t;
  EXPECT(!reading_continue(u, t));  // nothing read yet
  auto read = [&](uint64_t k, float credit, int64_t when) {
    ReadingEntry& e = t[k];
    e.cost = 2.f;
    e.credit = credit;
    e.last_time = when;
    if (e.done_time == 0 && credit >= 2.f * kReadingDone) e.done_time = when;
  };
  read(1, 2.f, 10);
  read(2, 2.f, 20);
  EXPECT(reading_continue(u, t) == std::optional<size_t>(2));
  // Half read at the frontier: continue right there.
  read(3, 1.f, 30);
  EXPECT(reading_continue(u, t) == std::optional<size_t>(2));
  // Rested further down (unit 5) without finishing anything there.
  EXPECT(reading_continue(u, t, 5) == std::optional<size_t>(4));
  EXPECT(near(reading_read_cost(u, t, 0, 5), 5.f));
  EXPECT(near(reading_read_cost(u, t, 2, 5), 1.f));
  // Skipped ahead and finished the end: back to the gap.
  read(5, 2.f, 40);
  read(3, 2.f, 35);
  EXPECT(reading_continue(u, t) == std::optional<size_t>(3));
  // Glancing at the top again (newer credit, read long ago): the frontier
  // stays at what became read last.
  read(1, 2.f, 60);
  EXPECT(reading_continue(u, t) == std::optional<size_t>(3));
  // A reading position wins over the frontier: from there on.
  EXPECT(reading_continue(u, t, 1) == std::optional<size_t>(3));
  EXPECT(reading_continue(u, t, 99) == std::optional<size_t>(3));  // gone
  read(4, 2.f, 70);
  EXPECT(!reading_continue(u, t));  // all read
  EXPECT(!reading_continue(u, t, 2));
}

void test_reading_gates() {
  std::vector<ReadingScrollSample> s{{0.0, 0.f}, {0.2, 10.f}, {0.4, 20.f}};
  EXPECT(!reading_moving_fast(s, 0.4, 300.f));
  s.push_back({0.5, 400.f});
  EXPECT(reading_moving_fast(s, 0.5, 300.f));
  // Long after the jump, still: reading again.
  s.push_back({2.0, 400.f});
  s.push_back({2.2, 400.f});
  EXPECT(!reading_moving_fast(s, 2.2, 300.f));
  // A jump right after a pause counts (sample before the window).
  std::vector<ReadingScrollSample> p{{0.0, 0.f}, {5.0, 900.f}};
  EXPECT(reading_moving_fast(p, 5.0, 300.f));
  EXPECT(!reading_idle(10.0, 0.0, 1.f));
  EXPECT(reading_idle(31.0, 0.0, 1.f));
  EXPECT(!reading_idle(31.0, 0.0, 20.f));
  EXPECT(reading_idle(41.0, 0.0, 20.f));
}

ReadingDocInfo titled(const char* title) {
  ReadingDocInfo i;
  i.title = title;
  return i;
}
ReadingDocInfo progress(float read, float total, uint64_t position) {
  ReadingDocInfo i;
  i.read_cost = read;
  i.total_cost = total;
  i.position = position;
  return i;
}

void test_reading_store() {
  namespace fs = std::filesystem;
  const fs::path state = fs::temp_directory_path() /
      ("xanatoo-reading-" + std::to_string(XANATOO_PID));
  fs::create_directories(state);
  set_dir_override(DirKind::State, state.string());
  {
    ReadingTrail a;
    std::vector<ReadingVisible> vis{{11, 2.f, 0.f, 1.f}};
    reading_credit(a, vis, 1.f, 1000);
    EXPECT(save_reading_trail("file:/book.md", titled("Book"), a, 1000));
    EXPECT(near(a[11].pending_credit, 0.f) && a[11].pending_seen == 0);
    // A second process adds its own delta.
    ReadingTrail b;
    reading_credit(b, vis, 0.5f, 2000);
    EXPECT(save_reading_trail("file:/book.md", titled("Book"), b, 2000));
    ReadingTrail l = load_reading_trail("file:/book.md");
    EXPECT(l.size() == 1);
    EXPECT(near(l[11].credit, 1.5f, 0.01f));
    EXPECT(l[11].seen == kReadingAllSeen);
    EXPECT(near(l[11].cost, 2.f, 0.01f));
    EXPECT(l[11].first_time == 1000 && l[11].last_time == 2000);
    EXPECT(l[11].done_time == 0);  // 1.5 of 2 s is not read yet
    // Nothing pending: nothing changes.
    EXPECT(save_reading_trail("file:/book.md", titled("Book"), l, 3000));
    EXPECT(near(load_reading_trail("file:/book.md")[11].credit, 1.5f, 0.01f));
    // Progress: replaced when given, kept when not.
    EXPECT(!load_reading_doc("file:/none.md"));
    EXPECT(load_reading_doc("file:/book.md").value_or(ReadingDocInfo{}).title == "Book");
    ReadingTrail p;
    reading_credit(p, vis, 1.f, 5000);
    EXPECT(save_reading_trail("file:/book.md", progress(1.f, 4.f, 11), p, 5000));
    auto info = load_reading_doc("file:/book.md").value_or(ReadingDocInfo{});
    EXPECT(near(info.read_cost, 1.f) && near(info.total_cost, 4.f));
    EXPECT(info.position == 11 && info.title == "Book");
    reading_credit(p, vis, 0.1f, 6000);
    EXPECT(save_reading_trail("file:/book.md", {}, p, 6000));
    info = load_reading_doc("file:/book.md").value_or(ReadingDocInfo{});
    EXPECT(near(info.total_cost, 4.f) && info.position == 11);
    ReadingTrail q;
    reading_credit(q, vis, 1.f, 7000);  // 1.5 + 0.1 + 1 ≥ 80 % of 2 s
    EXPECT(save_reading_trail("file:/book.md", {}, q, 7000));
    EXPECT(load_reading_trail("file:/book.md")[11].done_time == 0);  // q alone: 50 %
    // A play position is written even without credit, kept when not given.
    ReadingDocInfo m;
    m.media_pos = 61.5;
    ReadingTrail none;
    EXPECT(save_reading_trail("file:/song.ogg", m, none, 7000));
    EXPECT(near(static_cast<float>(
                    load_reading_doc("file:/song.ogg").value_or(ReadingDocInfo{}).media_pos),
                61.5f));
    EXPECT(save_reading_trail("file:/song.ogg", {}, none, 7100));
    EXPECT(near(static_cast<float>(
                    load_reading_doc("file:/song.ogg").value_or(ReadingDocInfo{}).media_pos),
                61.5f));
    m.media_pos = 0.0;  // finished: from the start next time
    EXPECT(save_reading_trail("file:/song.ogg", m, none, 7200));
    EXPECT(load_reading_doc("file:/song.ogg").value_or(ReadingDocInfo{}).media_pos == 0.0);
    ReadingTrail o;
    reading_credit(o, vis, 1.f, 1);
    save_reading_trail("file:/other.md", {}, o, 1);
    // Unread: the rows go, the read cost follows.
    ReadingTrail f;
    std::vector<ReadingVisible> two{{11, 2.f, 0.f, 1.f}, {12, 2.f, 0.f, 1.f}};
    reading_credit(f, two, 4.f, 8000);
    EXPECT(save_reading_trail("file:/forget.md", progress(4.f, 4.f, 0), f, 8000));
    const std::vector<uint64_t> drop{12};
    forget_reading_units("file:/forget.md", drop, 2.f);
    const ReadingTrail fl = load_reading_trail("file:/forget.md");
    EXPECT(fl.contains(11) && !fl.contains(12));
    EXPECT(near(load_reading_doc("file:/forget.md").value_or(ReadingDocInfo{}).read_cost, 2.f));
    // The learned pace.
    EXPECT(!load_reading_pace("text"));
    save_reading_pace("text", ReadingPace{120.5, 2410.25});
    const ReadingPace lp = load_reading_pace("text").value_or(ReadingPace{});
    EXPECT(std::fabs(lp.spent - 120.5) < 1e-3 && std::fabs(lp.amount - 2410.25) < 1e-3);
    clear_reading_trail("file:/book.md");
    EXPECT(load_reading_trail("file:/book.md").empty());
    EXPECT(!load_reading_trail("file:/other.md").empty());
    clear_reading_trail({});
    EXPECT(load_reading_trail("file:/other.md").empty());
    // --no-save: nothing written.
    set_no_save(true);
    ReadingTrail n;
    reading_credit(n, vis, 1.f, 1);
    EXPECT(!save_reading_trail("file:/n.md", {}, n, 1));
    set_no_save(false);
    EXPECT(load_reading_trail("file:/n.md").empty());
  }
  set_dir_override(DirKind::State, {});
  std::error_code ec;
  fs::remove_all(state, ec);
}

}  // namespace

void test_reading(int& passed, int& failed) {
  g_passed = g_failed = 0;
  test_reading_keys();
  test_reading_units();
  test_reading_credit();
  test_reading_continue();
  test_reading_visible();
  test_reading_hear();
  test_reading_media();
  test_reading_slice6();
  test_reading_gates();
  test_reading_store();
  passed += g_passed;
  failed += g_failed;
}
