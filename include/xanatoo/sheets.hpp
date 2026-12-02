// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

// The page viewer's layout (docs/FIXED_LAYOUT.md "Page viewer"): a document
// made only of fixed-layout pages (PDF, DjVu, comic archives) is shown as
// sheets on a desk instead of going through the text layout. Pure: from the
// pages, the view settings and the view size to a plain LayoutResult (page
// images and boxes) plus the slots page turns step through. Like
// paginate.hpp it is a system between the document and the renderer, so
// the scrollbar, the outline and scroll positions keep working on it.

#include "xanatoo/layout.hpp"
#include "xanatoo/types.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace xanatoo {

enum class SheetMode : uint8_t {
  Scroll,  // pages below each other, scrolled freely
  Single,  // one page per screen (a slot), turned
  Spread,  // two pages side by side, turned
  Grid,    // overview: every page small, in rows
};
enum class SheetFit : uint8_t {
  Width,  // as wide as the view
  Page,   // the whole page (spread) in the view
  Zoom,   // SheetSettings::zoom
};

struct SheetSettings {
  SheetMode mode = SheetMode::Scroll;
  SheetFit fit = SheetFit::Width;
  float zoom = 1.f;         // SheetFit::Zoom: screen px per page px
  bool cover_alone = true;  // Spread: the first page on its own
  bool rtl = false;         // Spread: right to left (manga)
  float thumb = 200.f;      // Grid: height of a cell's picture, screen px
  bool operator==(const SheetSettings&) const = default;
};

// The default look: comics (archive members) one page per screen fitted,
// documents scrolled at the width of the view.
SheetSettings default_sheet_settings(bool comic);
std::string_view sheet_mode_name(SheetMode m);  // "scroll", "single", …
bool parse_sheet_mode(std::string_view s, SheetMode& out);

// What a page document is opened with again (state_dir()/pages.conf):
// its settings and the page it was left on (0-based).
struct SheetMemory {
  SheetSettings settings;
  int page = 0;
  bool operator==(const SheetMemory&) const = default;
};
// By document address (the base, no selector), least recently used first.
using SheetMemories = std::vector<std::pair<std::string, SheetMemory>>;
// One line per document: "mode fit zoom cover rtl thumb page<TAB>address";
// '#' lines and malformed lines are skipped, values clamped.
SheetMemories parse_sheet_memories(std::string_view text);
std::string format_sheet_memories(const SheetMemories& m);
const SheetMemory* find_sheet_memory(const SheetMemories& m,
                                     std::string_view address);
// Stores `mem` for `address` as the most recent entry, dropping the least
// recently used beyond `max_entries`.
void remember_sheet(SheetMemories& m, std::string_view address,
                    const SheetMemory& mem, size_t max_entries = 500);

struct SheetPage {
  NodeId node = INVALID_NODE;
  int w = 0, h = 0;   // NodeKind::Page width / height
  std::string src;    // thumtoo location
  std::string label;  // page label (number or member name)
};

// The pages of a page document in reading order; empty when `doc` holds
// anything but pages, their outline sections / headings and the notices
// of unreadable pages (fixed_layout_document), i.e. when it is not shown
// by the page viewer.
std::vector<SheetPage> sheet_pages(const Document& doc);
// Pages are archive members (a comic): opens one page per screen.
bool sheet_pages_comic(const std::vector<SheetPage>& pages);

// Pages shown together: [first, first + count). Spread mode pairs pages,
// the cover (with cover_alone) and wide pages (a double page scan) stand
// alone; the other modes have one page per group.
struct SheetGroup {
  int first = 0;
  int count = 1;
};
std::vector<SheetGroup> sheet_groups(const std::vector<SheetPage>& pages,
                                     const SheetSettings& s);

// A stretch of the canvas a page turn moves to: one group (Single /
// Spread / Scroll) or one row of the overview (Grid).
struct SheetSlot {
  int first = 0, count = 1;  // pages
  float y = 0.f, h = 0.f;
};

struct SheetGeometry {
  float margin = 16.f;  // around the canvas content
  float gap = 12.f;     // between pages (Scroll) / cells (Grid)
  float label_h = 0.f;  // Grid: room under each cell for its label
};

struct SheetLayout {
  LayoutResult layout;           // images (page_w > 0) and boxes
  std::vector<SheetSlot> slots;
  std::vector<int> slot_of;      // per page
  std::vector<int> image_of;     // per page: index into layout.images
  float width = 0.f;             // canvas width (>= the view's)
  int columns = 1;               // Grid
};

SheetLayout layout_sheets(const Document& doc,
                          const std::vector<SheetPage>& pages,
                          const SheetSettings& s, float view_w, float view_h,
                          const SheetGeometry& g);

// The page the view at (scroll_y, view_h) stands on: the first page whose
// picture reaches below the top third of the view; -1 without pages.
int sheet_current_page(const SheetLayout& l, float scroll_y, float view_h);
// The slot holding content y (clamped to the first / last).
int sheet_slot_at(const SheetLayout& l, float y);
// Scroll y that shows page `page` (its slot's top; Scroll mode: a margin
// above the page).
float sheet_page_scroll(const SheetLayout& l, int page, float margin);
// Page whose cell / picture holds the content point, -1 = none.
int sheet_page_at(const SheetLayout& l, float x, float y);

}  // namespace xanatoo
