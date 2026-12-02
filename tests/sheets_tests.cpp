// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// Offline tests for sheets.hpp: which documents the page viewer takes,
// spread pairing, the four layouts and position lookups. Part of
// xanatoo_tests.

#include "xanatoo/fixed_layout.hpp"
#include "xanatoo/sheets.hpp"

#include <cmath>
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

using namespace xanatoo;

FixedLayoutSource source(int n, int w = 100, int h = 150,
                         const char* scheme = "file:///b.pdf//page:") {
  FixedLayoutSource src;
  src.title = "book";
  for (int i = 1; i <= n; ++i)
    src.pages.push_back({scheme + std::to_string(i), std::to_string(i), w, h, {}});
  return src;
}

bool near(float a, float b) { return std::abs(a - b) < 0.6f; }

void test_pages() {
  FixedLayoutSource src = source(4);
  src.outline.push_back({1, "One", 1});
  src.outline.push_back({1, "Two", 3});
  src.pages[1].width = 0;  // unreadable: a notice, still a page document
  const Document doc = fixed_layout_document(src);
  const auto pages = sheet_pages(doc);
  EXPECT(pages.size() == 3);
  EXPECT(pages[0].label == "1" && pages[2].label == "4");
  EXPECT(!sheet_pages_comic(pages));
  EXPECT(sheet_pages_comic(sheet_pages(
      fixed_layout_document(source(2, 100, 150, "file:///c.cbz//archive:")))));

  // An empty paragraph (the caret's room in a loaded buffer) is fine.
  Document caret = fixed_layout_document(source(2));
  caret.create(NodeKind::Paragraph, caret.root);
  EXPECT(sheet_pages(caret).size() == 2);

  // Text among the pages: not for the viewer.
  Document mixed = fixed_layout_document(source(2));
  const NodeId p = mixed.create(NodeKind::Paragraph, mixed.root);
  mixed.append_text(p, "hello");
  EXPECT(sheet_pages(mixed).empty());
  EXPECT(sheet_pages(Document{}).empty());
}

void test_groups() {
  auto pages = sheet_pages(fixed_layout_document(source(6)));
  SheetSettings s;
  s.mode = SheetMode::Spread;
  auto g = sheet_groups(pages, s);
  // cover · 2-3 · 4-5 · 6
  EXPECT(g.size() == 4);
  EXPECT(g[0].first == 0 && g[0].count == 1);
  EXPECT(g[1].first == 1 && g[1].count == 2);
  EXPECT(g[3].first == 5 && g[3].count == 1);
  s.cover_alone = false;
  g = sheet_groups(pages, s);
  EXPECT(g.size() == 3 && g[0].count == 2);
  // 1-2 · wide 3 alone · 4-5 · 6: pairing goes on after it.
  pages[2].w = 300;
  g = sheet_groups(pages, s);
  EXPECT(g.size() == 4);
  EXPECT(g[0].count == 2 && g[1].first == 2 && g[1].count == 1);
  EXPECT(g[2].first == 3 && g[2].count == 2);
  s.mode = SheetMode::Single;
  EXPECT(sheet_groups(pages, s).size() == 6);
}

void test_scroll() {
  const Document doc = fixed_layout_document(source(3));
  const auto pages = sheet_pages(doc);
  SheetGeometry g;
  SheetSettings s;  // Scroll, fit width
  auto l = layout_sheets(doc, pages, s, 500.f, 400.f, g);
  EXPECT(l.layout.images.size() == 3);
  const auto& a = l.layout.images[0];
  EXPECT(near(a.width, 468.f) && near(a.height, 702.f));
  EXPECT(near(a.x, 16.f) && near(a.y, 16.f));
  EXPECT(a.page_w == 100 && a.page_h == 150);
  EXPECT(near(l.layout.images[1].y, 16.f + 702.f + 12.f));
  EXPECT(near(l.width, 500.f));
  EXPECT(l.slots.size() == 3);
  EXPECT(sheet_current_page(l, 0.f, 400.f) == 0);
  EXPECT(sheet_current_page(l, 720.f, 400.f) == 1);
  EXPECT(near(sheet_page_scroll(l, 1, 16.f), 730.f - 16.f));
  EXPECT(sheet_page_at(l, 100.f, 800.f) == 1);
  EXPECT(sheet_page_at(l, 5.f, 800.f) == -1);

  // Zoomed past the view: the canvas grows, pages centred in it.
  s.fit = SheetFit::Zoom;
  s.zoom = 6.f;
  l = layout_sheets(doc, pages, s, 500.f, 400.f, g);
  EXPECT(near(l.width, 600.f + 32.f));
  EXPECT(near(l.layout.images[0].x, 16.f));
  s.zoom = 1.f;
  l = layout_sheets(doc, pages, s, 500.f, 400.f, g);
  EXPECT(near(l.layout.images[0].x, 200.f));

  // Fit page: the whole page in the view.
  s.fit = SheetFit::Page;
  l = layout_sheets(doc, pages, s, 500.f, 400.f, g);
  EXPECT(near(l.layout.images[0].height, 368.f));
}

void test_single_and_spread() {
  const Document doc = fixed_layout_document(source(5));
  const auto pages = sheet_pages(doc);
  SheetGeometry g;
  SheetSettings s;
  s.mode = SheetMode::Single;
  s.fit = SheetFit::Page;
  auto l = layout_sheets(doc, pages, s, 800.f, 400.f, g);
  EXPECT(l.slots.size() == 5);
  // Each slot one screen, page centred.
  EXPECT(near(l.slots[0].y, 0.f) && near(l.slots[0].h, 400.f));
  EXPECT(near(l.slots[1].y, 400.f));
  EXPECT(near(l.layout.images[1].y, 416.f));
  EXPECT(near(l.layout.images[1].x, (800.f - l.layout.images[1].width) / 2.f));
  EXPECT(near(l.layout.content_height, 2000.f));
  EXPECT(near(sheet_page_scroll(l, 3, 16.f), 1200.f));
  EXPECT(sheet_current_page(l, 1200.f, 400.f) == 3);

  s.mode = SheetMode::Spread;  // cover · 2-3 · 4-5
  l = layout_sheets(doc, pages, s, 800.f, 400.f, g);
  EXPECT(l.slots.size() == 3);
  EXPECT(l.slot_of[1] == 1 && l.slot_of[2] == 1);
  const auto& left = l.layout.images[static_cast<size_t>(l.image_of[1])];
  const auto& right = l.layout.images[static_cast<size_t>(l.image_of[2])];
  EXPECT(near(left.x + left.width, right.x));  // touching, left to right
  EXPECT(sheet_current_page(l, 400.f, 400.f) == 1);
  s.rtl = true;
  l = layout_sheets(doc, pages, s, 800.f, 400.f, g);
  const auto& l2 = l.layout.images[static_cast<size_t>(l.image_of[1])];
  const auto& r2 = l.layout.images[static_cast<size_t>(l.image_of[2])];
  EXPECT(near(r2.x + r2.width, l2.x));  // page 2 on the right

  // Zoomed in: a slot taller than the view.
  s.fit = SheetFit::Width;
  l = layout_sheets(doc, pages, s, 800.f, 400.f, g);
  EXPECT(l.slots[1].h > 400.f);
}

void test_grid_and_outline() {
  FixedLayoutSource src = source(7);
  src.outline.push_back({1, "Start", 1});
  src.outline.push_back({1, "Later", 6});
  const Document doc = fixed_layout_document(src);
  const auto pages = sheet_pages(doc);
  SheetGeometry g;
  g.label_h = 20.f;
  SheetSettings s;
  s.mode = SheetMode::Grid;
  s.thumb = 100.f;  // cells 78 wide
  auto l = layout_sheets(doc, pages, s, 400.f, 300.f, g);
  EXPECT(l.columns == 4);  // (368 + 12) / 90
  EXPECT(l.slots.size() == 2);
  EXPECT(l.slots[1].first == 4 && l.slots[1].count == 3);
  EXPECT(l.slot_of[5] == 1);
  // Pictures sit on the cell's bottom line.
  const auto& im = l.layout.images[0];
  EXPECT(near(im.y + im.height, 16.f + 100.f));
  EXPECT(sheet_page_at(l, im.x + 2.f, im.y + 2.f) == 0);
  EXPECT(sheet_current_page(l, 140.f, 300.f) == 4);
  // The section "Later" stands at page 6's row.
  bool found = false;
  for (const LayoutBox& b : l.layout.boxes) {
    const Node& n = doc.get(b.node);
    if (n.kind == NodeKind::Section && !n.children.empty() &&
        doc.get(n.children[0]).spans.size() == 1 &&
        doc.get(n.children[0]).spans[0].text == "Later") {
      found = near(b.y, l.slots[1].y);
    }
  }
  EXPECT(found);
  EXPECT(sheet_slot_at(l, -5.f) == 0);
  EXPECT(sheet_slot_at(l, 1e6f) == 1);
}

void test_names() {
  SheetMode m = SheetMode::Scroll;
  EXPECT(parse_sheet_mode("spread", m) && m == SheetMode::Spread);
  EXPECT(!parse_sheet_mode("paged", m));
  EXPECT(sheet_mode_name(SheetMode::Grid) == "grid");
  EXPECT(default_sheet_settings(true).mode == SheetMode::Single);
  EXPECT(default_sheet_settings(false).fit == SheetFit::Width);
}

void test_memories() {
  SheetMemories m;
  SheetMemory a;
  a.settings.mode = SheetMode::Spread;
  a.settings.fit = SheetFit::Zoom;
  a.settings.zoom = 1.25f;
  a.settings.rtl = true;
  a.page = 12;
  remember_sheet(m, "file:///c/My Comic.cbz", a);
  SheetMemory b;
  remember_sheet(m, "https://x.org/a.pdf", b);
  const SheetMemories back = parse_sheet_memories(format_sheet_memories(m));
  EXPECT(back.size() == 2);
  const SheetMemory* got = find_sheet_memory(back, "file:///c/My Comic.cbz");
  EXPECT(got && *got == a);
  EXPECT(back[1].first == "https://x.org/a.pdf" && back[1].second == b);
  EXPECT(!find_sheet_memory(back, "file:///c/other.cbz"));

  // Remembering again moves it to the end; the oldest drop beyond the cap.
  remember_sheet(m, "file:///c/My Comic.cbz", b, 2);
  EXPECT(m.size() == 2 && m[1].first == "file:///c/My Comic.cbz");
  remember_sheet(m, "file:///d.pdf", a, 2);
  EXPECT(m.size() == 2 && m[0].first == "file:///c/My Comic.cbz");
  remember_sheet(m, "bad\taddress", a);
  EXPECT(m.size() == 2);

  // Junk and out-of-range values.
  const SheetMemories junk = parse_sheet_memories(
      "# comment\nnope width 1 1 0 200 0\tx\n"
      "single page 99 1 0 5 -3\tfile:///y.cbz\r\n"
      "single page 1 1 0 200 4\n");
  EXPECT(junk.size() == 1);
  EXPECT(junk[0].second.settings.zoom == 16.f &&
         junk[0].second.settings.thumb == 60.f && junk[0].second.page == 0);
}

}  // namespace

void test_sheets(int& passed, int& failed) {
  test_pages();
  test_groups();
  test_scroll();
  test_single_and_spread();
  test_grid_and_outline();
  test_names();
  test_memories();
  passed += g_passed;
  failed += g_failed;
}
