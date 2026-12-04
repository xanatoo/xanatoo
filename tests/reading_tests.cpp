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
  reading_credit(t, vis, 2.f, 200);
  EXPECT(near(t[1].credit, 1.f));
  EXPECT(near(t[2].credit, 3.f));
  EXPECT(near(t[1].pending_credit, 1.f));
  // All read: re-reading, capped at twice the cost.
  reading_credit(t, vis, 100.f, 300);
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
    EXPECT(save_reading_trail("file:/book.md", "Book", a, 1000));
    EXPECT(near(a[11].pending_credit, 0.f) && a[11].pending_seen == 0);
    // A second process adds its own delta.
    ReadingTrail b;
    reading_credit(b, vis, 0.5f, 2000);
    EXPECT(save_reading_trail("file:/book.md", "Book", b, 2000));
    ReadingTrail l = load_reading_trail("file:/book.md");
    EXPECT(l.size() == 1);
    EXPECT(near(l[11].credit, 1.5f, 0.01f));
    EXPECT(l[11].seen == kReadingAllSeen);
    EXPECT(near(l[11].cost, 2.f, 0.01f));
    EXPECT(l[11].first_time == 1000 && l[11].last_time == 2000);
    // Nothing pending: nothing changes.
    EXPECT(save_reading_trail("file:/book.md", "Book", l, 3000));
    EXPECT(near(load_reading_trail("file:/book.md")[11].credit, 1.5f, 0.01f));
    ReadingTrail o;
    reading_credit(o, vis, 1.f, 1);
    save_reading_trail("file:/other.md", "", o, 1);
    clear_reading_trail("file:/book.md");
    EXPECT(load_reading_trail("file:/book.md").empty());
    EXPECT(!load_reading_trail("file:/other.md").empty());
    clear_reading_trail({});
    EXPECT(load_reading_trail("file:/other.md").empty());
    // --no-save: nothing written.
    set_no_save(true);
    ReadingTrail n;
    reading_credit(n, vis, 1.f, 1);
    EXPECT(!save_reading_trail("file:/n.md", "", n, 1));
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
  test_reading_gates();
  test_reading_store();
  passed += g_passed;
  failed += g_failed;
}
