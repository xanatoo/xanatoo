// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

// The passage a view shows (docs/PASSAGES.md): the selectors of its address
// are view state, the buffer stays the whole document. Pipes cut the layout
// to a node, the `#` part scrolls to a node and marks it.

#include "xanatoo/app.hpp"
#include "xanatoo/file_url.hpp"
#include "xanatoo/paths.hpp"
#include "xanatoo/html_page.hpp"
#include "xanatoo/native.hpp"
#include "xanatoo/parse.hpp"
#include "xanatoo/search.hpp"
#include "xanatoo/source_view.hpp"
#include "xanatoo/util.hpp"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <stdexcept>

namespace xanatoo::app {

// The page a view shows, without its selectors (the base of pane_address).
std::string pane_page(App& app, Pane& p) {
  if (const DocBuffer* b = find_buf(app, p.buf); b && b->blank_tab) return {};
  std::string page = path_of(app, p);
  return page.empty() ? app.gemini_current_url : page;
}
namespace {


bool locator_live(const Pane& p) {
  return p.locator_buf != kNoBuffer && p.locator_buf == p.buf;
}

bool node_alive(const xanatoo::Document& d, xanatoo::NodeId id) {
  return id != xanatoo::INVALID_NODE && id < d.next_id && d.get(id).id == id;
}

bool within(const xanatoo::Document& d, xanatoo::NodeId id,
            xanatoo::NodeId scope) {
  if (scope == xanatoo::INVALID_NODE) return true;
  for (xanatoo::NodeId cur = id; cur != xanatoo::INVALID_NODE;
       cur = d.get(cur).parent)
    if (cur == scope) return true;
  return false;
}

// Selectors → what the view shows. What cannot be found drops out of `loc`,
// with all that depended on it, and the first such selector lands in `lost`.
struct Resolved {
  xanatoo::NodeId cut = xanatoo::INVALID_NODE;
  xanatoo::NodeId target = xanatoo::INVALID_NODE;  // where to scroll
  std::optional<xanatoo::Selection> mark;          // the `#` passage
  xanatoo::NodeId box = xanatoo::INVALID_NODE;     // a `#` block, not text
  std::optional<xanatoo::Selection> cut_text;      // a text pipe, marked too
};

// Lowest node holding both ends of a text range.
xanatoo::NodeId common_block(const xanatoo::Document& d,
                             const xanatoo::Selection& s) {
  for (xanatoo::NodeId cur = s.anchor.node; cur != xanatoo::INVALID_NODE;
       cur = d.get(cur).parent)
    if (within(d, s.focus.node, cur)) return cur;
  return d.root;
}

bool resolve_one(const xanatoo::Document& d, xanatoo::NodeId scope,
                 const xanatoo::Selector& sel, xanatoo::NodeId& node,
                 std::optional<xanatoo::Selection>& text) {
  if (sel.kind == xanatoo::SelectorKind::Text ||
      sel.kind == xanatoo::SelectorKind::Line) {
    xanatoo::Selection s;
    const xanatoo::Resolve r = sel.kind == xanatoo::SelectorKind::Line
        ? xanatoo::resolve_line(d, scope, sel, s)
        : xanatoo::resolve_text(d, scope, sel, s);
    if (r == xanatoo::Resolve::Lost) return false;
    text = s;
    node = s.anchor.node;
    return true;
  }
  return xanatoo::resolve_node(d, scope, sel, node) == xanatoo::Resolve::Exact;
}

Resolved resolve_locator(const xanatoo::Document& d, xanatoo::Locator& loc,
                         std::string& lost) {
  Resolved r;
  size_t good = 0;
  for (; good < loc.pipes.size(); ++good) {
    xanatoo::NodeId n = xanatoo::INVALID_NODE;
    std::optional<xanatoo::Selection> text;
    // Text cuts the blocks around the range (not clipped yet), so nothing
    // can follow it.
    if (r.cut_text || !resolve_one(d, r.cut, loc.pipes[good], n, text)) break;
    r.cut = text ? common_block(d, *text) : n;
    r.cut_text = text;
  }
  if (good < loc.pipes.size()) {
    lost = loc.pipes[good].value;
    loc.pipes.resize(good);
    loc.point.reset();
    r.cut_text.reset();
  } else if (loc.point) {
    std::optional<xanatoo::Selection> text;
    if (resolve_one(d, r.cut, *loc.point, r.target, text)) {
      r.mark = text ? *text : xanatoo::node_range(d, r.target);
      if (!text) r.box = r.target;
    } else {
      lost = loc.point->value;
      loc.point.reset();
    }
  }
  if (!r.mark && r.cut_text) {
    r.mark = r.cut_text;
    r.target = r.cut_text->anchor.node;
  }
  return r;
}

void set_marks(Pane& p, const Resolved& r) {
  p.marks.clear();
  p.mark_box = r.box;
  if (r.mark && r.box == xanatoo::INVALID_NODE) p.marks.push_back(*r.mark);
}

// First text of `node`, where a caret can sit.
xanatoo::Caret caret_in(const xanatoo::Document& d, xanatoo::NodeId node) {
  std::vector<xanatoo::NodeId> texts;
  xanatoo::collect_text_nodes(d, node, texts);
  return {texts.empty() ? node : texts.front(), 0, 0};
}

// Whitespace collapsed, at most `max` bytes (whole UTF-8 characters).
std::string one_line(std::string_view s, size_t max) {
  std::string out;
  for (char c : s) {
    const bool space = c == ' ' || c == '\t' || c == '\n' || c == '\r';
    if (space && (out.empty() || out.back() == ' ')) continue;
    out.push_back(space ? ' ' : c);
  }
  if (!out.empty() && out.back() == ' ') out.pop_back();
  if (out.size() > max) {
    out.resize(max + 1);
    xanatoo::utf8_pop_back(out);
    out += "…";
  }
  return out;
}

}  // namespace

std::string today() {
  const std::time_t now = std::time(nullptr);
  char buf[16] = {};
  if (const std::tm* tm = std::localtime(&now))
    std::strftime(buf, sizeof(buf), "%Y-%m-%d", tm);
  return buf;
}

namespace {

std::optional<xanatoo::SelectorKind> source_pipe(const xanatoo::Locator& loc) {
  for (const auto& pipe : loc.pipes)
    if (xanatoo::is_source_pipe(pipe.kind)) return pipe.kind;
  return std::nullopt;
}

bool has_gallery_pipe(const xanatoo::Locator& loc) {
  return std::any_of(loc.pipes.begin(), loc.pipes.end(),
                     [](const xanatoo::Selector& s) {
                       return s.kind == xanatoo::SelectorKind::Gallery;
                     });
}

std::optional<std::string> raw_source_of(const DocBuffer& b) {
  if (b.raw_source) return b.raw_source;
  // A local file's raw view reflects the bytes currently on disk, not the
  // document's possibly edited semantic tree. For fetched pages, use the
  // saved response body instead of making a second network request.
  std::error_code ec;
  const std::string file = xanatoo::is_data_address(b.path)
      ? xanatoo::data_address_path(b.path) : b.path;
  if (!std::filesystem::is_regular_file(file, ec)) return std::nullopt;
  std::ifstream in(file, std::ios::binary);
  if (!in) return std::nullopt;
  return std::string(std::istreambuf_iterator<char>(in),
                     std::istreambuf_iterator<char>());
}

xanatoo::Document build_source_view(const DocBuffer& b,
                                   xanatoo::SelectorKind kind) {
  std::optional<std::string> raw;
  if (kind == xanatoo::SelectorKind::SourceRaw) raw = raw_source_of(b);
  try {
    return xanatoo::source_view_document(xanatoo::source_view_text(
        b.doc, kind, raw ? std::optional<std::string_view>(*raw)
                         : std::nullopt));
  } catch (const std::invalid_argument& e) {
    xanatoo::SourceViewText failed;
    failed.text = "Could not produce source view:\n" + std::string(e.what()) + "\n";
    failed.language = "text";
    return xanatoo::source_view_document(failed);
  }
}

}  // namespace

void reset_pane_locator(Pane& p) {
  p.locator = {};
  p.locator_buf = kNoBuffer;
  p.source_doc.reset();
  p.source_buf = kNoBuffer;
  p.cut = xanatoo::INVALID_NODE;
  p.marks.clear();
  p.mark_box = xanatoo::INVALID_NODE;
  p.section_focus = false;
  p.gallery = {};
}

xanatoo::NodeId pane_cut(App& app, Pane& p) {
  // Another page came in by a way that knows nothing of passages (tabs,
  // split trail, …). The nodes are of the old document.
  if (p.locator_buf != kNoBuffer && p.locator_buf != p.buf)
    reset_pane_locator(p);
  if (!locator_live(p) || !find_buf(app, p.buf)) return xanatoo::INVALID_NODE;
  return node_alive(doc_of(app, p), p.cut) ? p.cut : xanatoo::INVALID_NODE;
}

std::string page_address(std::string_view page) {
  if (!xanatoo::looks_like_local_path(page)) return std::string(page);
  std::error_code ec;
  std::filesystem::path abs =
      std::filesystem::absolute(std::filesystem::path(page), ec);
  if (ec) return std::string(page);
  std::string s = abs.lexically_normal().generic_string();
  if (xanatoo::ends_with(page, "/") && !xanatoo::ends_with(s, "/")) s += '/';
  return xanatoo::file_url(s);
}

std::string canonical_address(std::string_view address) {
  if (address.empty()) return {};
  xanatoo::Locator loc = xanatoo::parse_locator(address);
  if (!xanatoo::looks_like_local_path(loc.base)) return std::string(address);
  loc.base = page_address(loc.base);
  return xanatoo::format_locator(loc);
}

bool same_page(std::string_view a, std::string_view b) {
  if (a == b) return true;
  if (a.empty() || b.empty()) return false;
  return page_address(a) == page_address(b);
}

std::string pane_address(App& app, Pane& p) {
  std::string page = page_address(pane_page(app, p));
  if (!locator_live(p) || page.empty()) return page;
  xanatoo::Locator loc = p.locator;
  loc.base = std::move(page);
  return xanatoo::format_locator(loc);
}

std::string pane_web_url(App& app, Pane& p) {
  const std::string page = pane_page(app, p);
  if (!xanatoo::is_search_ref(page)) return xanatoo::page_web_url(page);
  // A web search is its result page; JSON engines have none.
  const std::string target =
      xanatoo::search_target(page, app.search.engines);
  return xanatoo::is_web_url(target) ? target : xanatoo::page_web_url(target);
}

std::string pane_browser_url(App& app, Pane& p) {
  if (std::string web = pane_web_url(app, p); !web.empty()) return web;
  const std::string page = pane_page(app, p);
  return xanatoo::is_web_url(page) ? page : std::string();
}

void apply_locator(App& app, int pi, xanatoo::Locator loc) {
  Pane& p = app.panes[pi];
  // A passage change while the reading's text is on screen ends it. The
  // gallery (grid or one image) hides that text the way another tab does:
  // reading goes on, and coming back adopts the passage then on screen.
  if (app.speech.view == pi && p.buf == app.speech.buffer &&
      !app.speech.detached && p.locator.pipes != loc.pipes) {
    if (has_gallery_pipe(loc) && !source_pipe(loc))
      app.speech.away = true;
    else if (!app.speech.away)
      audio_stop(app);
  }
  // Source views replace the presentation, not the underlying document.
  if (const auto source = source_pipe(loc)) {
    if (loc.pipes.size() != 1 || loc.point) {
      flash_status(app, "Source pipes currently stand alone (no other selectors)");
      loc.pipes = {{*source, {}}};
      loc.point.reset();
    }
    p.source_doc = build_source_view(buf(app, p.buf), *source);
    p.source_buf = p.buf;
    p.gallery = {};
    loc.base.clear();
    p.locator = std::move(loc);
    p.locator_buf = p.buf;
    p.cut = xanatoo::INVALID_NODE;
    p.marks.clear();
    p.mark_box = xanatoo::INVALID_NODE;
    p.section_focus = false;
    p.sel = {};
    xanatoo::ensure_valid_caret(*p.source_doc, p.sel.focus);
    p.sel.anchor = p.sel.focus;
    p.scroll_y = 0.f;
    p.view_anchor.reset();
    p.layout = {};
    drop_height_hints_for_buf(app, p.buf);
    app.needs_layout = true;
    return;
  }
  if (has_gallery_pipe(loc)) {
    apply_gallery_locator(app, pi, std::move(loc), /*keep=*/false);
    return;
  }
  const bool was_source = p.source_buf == p.buf && p.source_doc.has_value();
  if (was_source) {
    p.source_doc.reset();
    p.source_buf = kNoBuffer;
    p.gallery = {};
    p.sel = {};
    p.scroll_y = 0.f;
    p.view_anchor.reset();
    p.layout = {};
    drop_height_hints_for_buf(app, p.buf);
  }
  xanatoo::Document& d = buf(app, p.buf).doc;
  const xanatoo::NodeId old_cut = pane_cut(app, p);
  std::string lost;
  const Resolved r = resolve_locator(d, loc, lost);
  if (!lost.empty()) flash_status(app, "Passage not found: " + lost);
  const xanatoo::NodeId cut = r.cut, target = r.target;

  // The cut opens around what it showed: that text stays on its spot,
  // unless the address points somewhere else.
  const bool widens =
      old_cut != xanatoo::INVALID_NODE && cut != old_cut &&
      within(d, old_cut, cut) &&
      (target == xanatoo::INVALID_NODE || within(d, old_cut, target) ||
       within(d, target, old_cut));
  std::optional<ViewAnchor> hold;
  if (widens) hold = view_anchor_at(app, p, 0.f, 0.f);

  const bool focus = p.section_focus;
  loc.base.clear();
  const bool any = loc.has_selectors();
  p.locator = std::move(loc);
  p.locator_buf = any ? p.buf : kNoBuffer;
  p.cut = cut;
  p.section_focus = focus && cut != xanatoo::INVALID_NODE;
  set_marks(p, r);
  app.needs_layout = true;
  if (cut != old_cut) drop_height_hints_for_buf(app, p.buf);

  if (widens) {
    p.view_anchor = hold;
  } else if (target != xanatoo::INVALID_NODE || cut != old_cut) {
    const xanatoo::Caret dest =
        r.mark ? r.mark->anchor
               : caret_in(d, target != xanatoo::INVALID_NODE ? target : cut);
    p.sel = {dest, dest};
    xanatoo::ensure_valid_caret(d, p.sel.focus);
    p.sel.anchor = p.sel.focus;
    p.scroll_y = 0.f;
    p.layout = {};
    if (target != xanatoo::INVALID_NODE) {
      const int saved = app.focus;
      app.focus = pi;  // expand_ancestors_for_node works on the focused pane
      expand_ancestors_for_node(app, dest.node);
      app.focus = saved;
      // A passage without text (a collection of images) holds no caret: the
      // view goes to its box, the caret stays where it is valid.
      const xanatoo::Selection valid = p.sel;
      if (!within(d, p.sel.focus.node, target)) {
        // force_full_pane_layout would move the caret back out of it.
        if (p.layout.boxes.empty()) force_full_pane_layout(app, p);
        p.sel = {dest, dest};
      }
      scroll_caret_to_top(app, p, target);
      p.sel = valid;
    }
  }
}

std::vector<xanatoo::GalleryItem> page_gallery_items(
    App& app, const xanatoo::Document& d, xanatoo::NodeId scope) {
  std::vector<xanatoo::GalleryItem> items = xanatoo::gallery_items(d, scope);
  if (!node_alive(d, scope) ||
      d.get(scope).kind != xanatoo::NodeKind::Collection)
    return items;
  // A collection's gallery steps through its cards as the view sorts them.
  const auto it = app.collection_views.find(scope);
  const xanatoo::CollectionSort sort =
      it != app.collection_views.end() ? it->second.sort
                                       : xanatoo::CollectionSort::Document;
  if (sort == xanatoo::CollectionSort::Document) return items;
  std::vector<xanatoo::GalleryItem> sorted;
  for (const auto& card : xanatoo::collection_items(d, scope, sort)) {
    const int i = xanatoo::gallery_index_of(items, card.image);
    if (i >= 0) sorted.push_back(items[static_cast<size_t>(i)]);
  }
  for (const auto& item : items)  // images that are no cards, after them
    if (xanatoo::gallery_index_of(sorted, item.src) < 0)
      sorted.push_back(item);
  return sorted;
}

void apply_gallery_locator(App& app, int pi, xanatoo::Locator loc, bool keep) {
  Pane& p = app.panes[pi];
  const xanatoo::Document& d = buf(app, p.buf).doc;
  const auto g = std::find_if(loc.pipes.begin(), loc.pipes.end(),
                              [](const xanatoo::Selector& s) {
                                return s.kind == xanatoo::SelectorKind::Gallery;
                              });
  // Before `|gallery`: the cut whose images it shows. After it: at most
  // one `item:N`.
  xanatoo::Locator scope;
  scope.pipes.assign(loc.pipes.begin(), g);
  std::vector<xanatoo::Selector> tail(g + 1, loc.pipes.end());
  std::string lost;
  const Resolved r = resolve_locator(d, scope, lost);
  if (!lost.empty()) flash_status(app, "Passage not found: " + lost);

  GalleryView old = std::move(p.gallery);
  const bool same_view = keep && old.buf == p.buf;
  GalleryView& gv = p.gallery;
  gv = {};
  gv.buf = p.buf;
  gv.items = page_gallery_items(app, d, r.cut);
  std::string title = d.meta.title.empty() ? "Images" : "Images: " + d.meta.title;
  p.source_doc = xanatoo::gallery_document(gv.items, title, &gv.cards);
  p.source_buf = p.buf;

  if (!tail.empty()) {
    const int i = tail.front().kind == xanatoo::SelectorKind::Item
                      ? xanatoo::gallery_item_index(tail.front().value,
                                                    gv.items.size())
                      : -1;
    if (i < 0) {
      flash_status(app, "No such image: " + tail.front().value);
      tail.clear();
    } else {
      gv.index = i;
      tail.resize(1);
      tail.front().value = xanatoo::gallery_item_value(i);
    }
  }
  int point = -1;
  if (loc.point) {
    point = loc.point->kind == xanatoo::SelectorKind::Item
                ? xanatoo::gallery_item_index(loc.point->value, gv.items.size())
                : -1;
    if (point < 0 || gv.index >= 0) loc.point.reset();
  }
  if (same_view && old.index == gv.index) {
    gv.scale = old.scale;
    gv.pan_x = old.pan_x;
    gv.pan_y = old.pan_y;
  }

  loc.base.clear();
  loc.pipes = scope.pipes;
  loc.pipes.push_back({xanatoo::SelectorKind::Gallery, {}});
  loc.pipes.insert(loc.pipes.end(), tail.begin(), tail.end());
  p.locator = std::move(loc);
  p.locator_buf = p.buf;
  p.cut = xanatoo::INVALID_NODE;
  p.marks.clear();
  p.mark_box = xanatoo::INVALID_NODE;
  p.section_focus = false;
  app.needs_layout = true;
  if (same_view) return;  // the grid keeps its scroll position
  p.sel = {};
  xanatoo::ensure_valid_caret(*p.source_doc, p.sel.focus);
  p.sel.anchor = p.sel.focus;
  p.scroll_y = 0.f;
  p.view_anchor.reset();
  p.layout = {};
  drop_height_hints_for_buf(app, p.buf);
  if (point >= 0 && static_cast<size_t>(point) < gv.cards.size()) {
    // From an image (its grid button): the grid at its card.
    const xanatoo::Selection home = p.sel;
    force_full_pane_layout(app, p);
    p.sel.focus = {gv.cards[static_cast<size_t>(point)], 0, 0};
    p.sel.anchor = p.sel.focus;
    scroll_caret_to_top(app, p);
    p.sel = home;  // an image holds no caret
  }
}

void set_pane_cut(App& app, Pane& p, xanatoo::NodeId node) {
  if (pane_cut(app, p) == node && !p.source_doc) return;
  p.source_doc.reset();
  p.source_buf = kNoBuffer;
  p.gallery = {};
  p.marks.clear();
  p.mark_box = xanatoo::INVALID_NODE;
  p.locator = {};
  p.cut = node;
  p.locator_buf = node == xanatoo::INVALID_NODE ? kNoBuffer : p.buf;
  if (node != xanatoo::INVALID_NODE)
    p.locator.pipes.push_back(xanatoo::node_selector(doc_of(app, p), node));
  drop_height_hints_for_buf(app, p.buf);
  app.needs_layout = true;
}

std::string block_address(App& app, Pane& p, xanatoo::NodeId node) {
  xanatoo::Locator loc;
  loc.base = page_address(pane_page(app, p));
  loc.pipes.push_back(xanatoo::node_selector(doc_of(app, p), node));
  return xanatoo::format_locator(loc);
}

void dismiss_text_marks(Pane& p) { p.marks.clear(); }

xanatoo::NodeId pane_mark_box(App& app, const Pane& p) {
  if (!locator_live(p) || !find_buf(app, p.buf) || p.source_doc) return xanatoo::INVALID_NODE;
  const xanatoo::Document& d = buf(app, p.buf).doc;
  return node_alive(d, p.mark_box) ? p.mark_box : xanatoo::INVALID_NODE;
}

std::optional<xanatoo::LayoutBox> mark_box_rect(App& app, const Pane& p) {
  const xanatoo::NodeId node = pane_mark_box(app, p);
  if (node == xanatoo::INVALID_NODE || p.layout_buf != p.buf)
    return std::nullopt;
  // A message's card is its drawn edge (header and bar included).
  for (const xanatoo::MessageCard& mc : p.layout.message_cards)
    if (mc.box.node == node) return mc.box;
  for (const xanatoo::LayoutBox& b : p.layout.boxes)
    if (b.node == node && b.height > 0.f) return b;
  return std::nullopt;
}

void refresh_pane_locator(App& app, Pane& p) {
  if (!locator_live(p)) return;
  if (has_gallery_pipe(p.locator) && !source_pipe(p.locator)) {
    const int pi = static_cast<int>(&p - app.panes);
    apply_gallery_locator(app, pi, p.locator, /*keep=*/true);
    return;
  }
  if (const auto source = source_pipe(p.locator)) {
    p.source_doc = build_source_view(buf(app, p.buf), *source);
    p.source_buf = p.buf;
    p.cut = xanatoo::INVALID_NODE;
    p.marks.clear();
    p.mark_box = xanatoo::INVALID_NODE;
    p.sel = {};
    xanatoo::ensure_valid_caret(*p.source_doc, p.sel.focus);
    p.sel.anchor = p.sel.focus;
    p.layout = {};
    app.needs_layout = true;
    return;
  }
  std::string lost;
  const Resolved r = resolve_locator(buf(app, p.buf).doc, p.locator, lost);
  if (!lost.empty()) flash_status(app, "Passage not found: " + lost);
  p.cut = r.cut;
  set_marks(p, r);
  if (!p.locator.has_selectors()) p.locator_buf = kNoBuffer;
}

namespace {

// Bookmarks with selectors whose page is `page`.
template <typename F>
void for_page_bookmarks(App& app, const std::string& page, F&& f) {
  if (page.empty()) return;
  for (const xanatoo::Bookmark& b : app.bookmarks) {
    xanatoo::Locator loc = xanatoo::parse_locator(b.address);
    if (loc.has_selectors() && same_page(loc.base, page))
      f(b, std::move(loc));
  }
}

}  // namespace

int bookmarks_in_page(App& app, Pane& p) {
  int n = 0;
  for_page_bookmarks(app, pane_page(app, p),
                     [&](const xanatoo::Bookmark&, const xanatoo::Locator&) {
                       ++n;
                     });
  return n;
}

void update_bookmark_marks(App& app, Pane& p) {
  BookmarkMarks& bm = p.bookmark_marks;
  if (!app.view_settings.bookmark_marks || !find_buf(app, p.buf)) {
    bm = {};
    return;
  }
  if (bm.buf == p.buf && bm.bookmarks_gen == app.bookmarks_gen &&
      bm.layout_gen == p.layout.generation)
    return;
  // Typing relayouts every key: search again once it pauses. Until then
  // the marks are stale and not drawn.
  const Uint32 now = xanatoo::sdl::ticks();
  if (bm.buf == p.buf && bm.bookmarks_gen == app.bookmarks_gen &&
      now - bm.at < 400)
    return;
  bm.buf = p.buf;
  bm.bookmarks_gen = app.bookmarks_gen;
  bm.layout_gen = p.layout.generation;
  bm.at = now;
  bm.items.clear();
  const xanatoo::Document& d = doc_of(app, p);
  for_page_bookmarks(app, pane_page(app, p),
                     [&](const xanatoo::Bookmark& b, xanatoo::Locator loc) {
    std::string lost;
    const Resolved r = resolve_locator(d, loc, lost);
    // A cut alone (a section bookmark) names no text to mark.
    if (r.mark) bm.items.push_back({b.address, *r.mark});
  });
}

bool bookmark_marks_fresh(const Pane& p) {
  return p.bookmark_marks.buf == p.buf &&
         p.bookmark_marks.layout_gen == p.layout.generation;
}

void update_annotation_marks(App& app, Pane& p) {
  AnnotationMarks& am = p.annotation_marks;
  const DocBuffer* b = find_buf(app, p.buf);
  if (!b || p.source_buf == p.buf) {
    am = {};
    return;
  }
  if (am.buf == p.buf && am.layers_gen == app.annotation_layers_gen &&
      am.layout_gen == p.layout.generation) return;
  const Uint32 now = xanatoo::sdl::ticks();
  if (am.buf == p.buf && am.layers_gen == app.annotation_layers_gen &&
      now - am.at < 400) return;
  am.buf = p.buf;
  am.layers_gen = app.annotation_layers_gen;
  am.layout_gen = p.layout.generation;
  am.at = now;
  am.items.clear();
  am.unresolved = 0;
  const std::string page = pane_page(app, p);
  const std::string key = !b->doc_key.empty() ? b->doc_key : page;
  const xanatoo::Document& doc = doc_of(app, p);
  for (const auto& layer : app.annotation_layers) {
    if (app.hidden_annotation_layers.contains(layer.id)) continue;
    for (const auto& annotation : layer.annotations) {
      for (const auto& target : annotation.targets) {
        if (target.document_key != key && !same_page(target.document_key, page))
          continue;
        auto loc = xanatoo::parse_locator(target.locator);
        if (!same_page(loc.base, page) && loc.base != key) continue;
        std::string lost;
        const Resolved resolved = resolve_locator(doc, loc, lost);
        const auto range = resolved.mark
            ? resolved.mark
            : (resolved.cut != xanatoo::INVALID_NODE
                ? std::optional<xanatoo::Selection>(
                      xanatoo::node_range(doc, resolved.cut))
                : std::nullopt);
        if (!lost.empty() || !range) {
          ++am.unresolved; // keep the annotation; its source may have changed
          continue;
        }
        am.items.push_back({annotation.id, layer.id, annotation.kind,
                            annotation.body, *range});
      }
    }
  }
}

bool annotation_marks_fresh(const Pane& p) {
  return p.annotation_marks.buf == p.buf &&
         p.annotation_marks.layout_gen == p.layout.generation;
}

std::vector<AnnotationIcon> annotation_icons(App& app, Pane& p) {
  std::vector<AnnotationIcon> out;
  if (!annotation_marks_fresh(p)) return out;
  const float lh = static_cast<float>(layout_fonts(app, p.layout).regular.line_height());
  for (size_t i = 0; i < p.annotation_marks.items.size(); ++i) {
    const AnnotationMark& mark = p.annotation_marks.items[i];
    if (mark.kind != "note" || mark.range.empty()) continue;
    const auto cp = xanatoo::caret_screen_pos(
        p.layout, mark.range.anchor, p.scroll_y, lh);
    if (!cp.valid || cp.y < -lh || cp.y > static_cast<float>(p.h) + lh)
      continue;
    AnnotationIcon icon;
    icon.item = i;
    icon.w = 9.f;
    icon.h = 10.f;
    icon.x = std::max(2.f, cp.x - icon.w - 2.f);
    icon.y = cp.y - cp.height * 0.8f;
    // Multiple independent layers may annotate the same passage.
    for (const auto& previous : out)
      if (std::abs(previous.y - icon.y) < 3.f &&
          std::abs(previous.x - icon.x) < icon.w + 2.f)
        icon.x = std::max(2.f, previous.x - icon.w - 3.f);
    out.push_back(icon);
  }
  return out;
}

const AnnotationMark* annotation_icon_at(App& app, Pane& p,
                                         float lx, float my) {
  for (const auto& icon : annotation_icons(app, p))
    if (lx >= icon.x - 2.f && lx <= icon.x + icon.w + 2.f &&
        my >= icon.y - 2.f && my <= icon.y + icon.h + 2.f)
      return &p.annotation_marks.items[icon.item];
  return nullptr;
}

void select_annotation(App& app, int pi, const std::string& annotation_id) {
  Pane& p = app.panes[pi];
  update_annotation_marks(app, p);
  if (annotation_marks_fresh(p)) {
    for (const AnnotationMark& mark : p.annotation_marks.items) {
      if (mark.annotation_id != annotation_id) continue;
      p.sel = mark.range;
      const xanatoo::NodeId cut = pane_cut(app, p);
      if (cut != xanatoo::INVALID_NODE &&
          !within(doc_of(app, p), mark.range.anchor.node, cut))
        set_pane_cut(app, p, xanatoo::INVALID_NODE);
      std::swap(p.sel.anchor, p.sel.focus);
      scroll_caret_into_view(app, p);
      std::swap(p.sel.anchor, p.sel.focus);
      app.needs_layout = true;
      return;
    }
  }
  flash_status(app, "Annotation anchor could not be resolved");
}

std::vector<BookmarkIcon> bookmark_icons(App& app, Pane& p) {
  std::vector<BookmarkIcon> out;
  if (!bookmark_marks_fresh(p)) return out;
  const xanatoo::Document& d = doc_of(app, p);
  const float lh = static_cast<float>(layout_fonts(app, p.layout).regular.line_height());
  const auto& items = p.bookmark_marks.items;
  for (size_t i = 0; i < items.size(); ++i) {
    const xanatoo::Caret& at = items[i].range.anchor;
    const auto cp = xanatoo::caret_screen_pos(p.layout, at, p.scroll_y, lh);
    if (!cp.valid || cp.y < -lh || cp.y > static_cast<float>(p.h) + lh)
      continue;
    // Left of the block's drag grip, level with the passage's first line.
    float left = cp.x;
    for (xanatoo::NodeId n = at.node; n != xanatoo::INVALID_NODE;
         n = d.get(n).parent) {
      const auto box = std::find_if(
          p.layout.boxes.begin(), p.layout.boxes.end(),
          [&](const xanatoo::LayoutBox& b) { return b.node == n; });
      if (box != p.layout.boxes.end()) {
        left = box->x;
        break;
      }
    }
    BookmarkIcon ic;
    ic.item = i;
    ic.w = 10.f;
    ic.h = std::max(12.f, cp.height * 0.8f);
    ic.x = std::max(2.f, left - kBlockGripW - ic.w - 2.f);
    ic.y = cp.y - cp.height * 0.8f;
    // Several bookmarks on one line: side by side, towards the edge.
    for (const BookmarkIcon& o : out)
      if (std::abs(o.y - ic.y) < 2.f && o.x - ic.x < ic.w + 2.f)
        ic.x = std::max(2.f, o.x - ic.w - 3.f);
    out.push_back(ic);
  }
  return out;
}

const BookmarkMark* bookmark_icon_at(App& app, Pane& p, float lx, float my) {
  for (const BookmarkIcon& ic : bookmark_icons(app, p))
    if (lx >= ic.x - 2.f && lx < ic.x + ic.w + 2.f && my >= ic.y &&
        my < ic.y + ic.h + 2.f)
      return &p.bookmark_marks.items[ic.item];
  return nullptr;
}

void select_bookmark(App& app, int pi, const std::string& address) {
  Pane& p = app.panes[pi];
  for (const BookmarkMark& m : p.bookmark_marks.items) {
    if (m.address != address) continue;
    p.sel = m.range;
    // Not inside a cut that leaves it out: the passage shows in the page.
    const xanatoo::NodeId cut = pane_cut(app, p);
    if (cut != xanatoo::INVALID_NODE &&
        !within(doc_of(app, p), m.range.anchor.node, cut))
      set_pane_cut(app, p, xanatoo::INVALID_NODE);
    std::swap(p.sel.anchor, p.sel.focus);  // the caret at the start
    scroll_caret_into_view(app, p);
    std::swap(p.sel.anchor, p.sel.focus);
    app.needs_layout = true;
    return;
  }
  flash_status(app, "Bookmark not found in this page");
}

std::string cut_address(const std::string& address) {
  xanatoo::Locator loc = xanatoo::parse_locator(address);
  if (loc.point) {
    loc.pipes.push_back(*loc.point);
    loc.point.reset();
  }
  return xanatoo::format_locator(loc);
}

xanatoo::Bookmark bookmark_for_view(App& app, Pane& p, bool position) {
  xanatoo::Bookmark b;
  b.address = pane_address(app, p);
  // The page's own address without tracking parameters (rel=canonical).
  if (&p == &focused_pane(app))
    if (std::string c = focused_canonical(app); !c.empty()) b.address = c;
  b.created = today();
  if (b.address.empty()) return b;
  if (p.sel.empty() && !position) return b;
  xanatoo::Document& d = doc_of(app, p);
  const xanatoo::NodeId sec = xanatoo::enclosing_section(d, p.sel.focus.node);
  if (sec != xanatoo::INVALID_NODE)
    for (xanatoo::NodeId c : d.get(sec).children)
      if (d.get(c).kind == xanatoo::NodeKind::Header ||
          d.get(c).kind == xanatoo::NodeKind::Heading) {
        b.title = one_line(xanatoo::plain_text(d, c), 80);
        break;
      }
  // The passage keeps the cut it was made in, its text is the point.
  xanatoo::Locator loc = xanatoo::parse_locator(b.address);
  // Plain text and source files by their line numbers (`#line:12`),
  // which other tools and editors share.
  xanatoo::Selector sel;
  if (xanatoo::path_holds_lines(loc.base, d)) {
    size_t a = xanatoo::line_number(d, p.sel.anchor);
    size_t z = xanatoo::line_number(d, p.sel.focus);
    if (a > z) std::swap(a, z);
    if (a > 0) sel = xanatoo::line_selector(a, z);
  }
  if (sel.value.empty()) sel = xanatoo::text_selector(d, pane_cut(app, p), p.sel);
  loc.point = sel;
  b.address = xanatoo::format_locator(loc);
  if (!p.sel.empty()) {
    b.quote = one_line(xanatoo::selected_text(d, p.sel), 160);
  } else if (xanatoo::Selection line;
             sel.kind == xanatoo::SelectorKind::Line &&
             xanatoo::resolve_line(d, xanatoo::INVALID_NODE, sel, line) ==
                 xanatoo::Resolve::Exact) {
    b.quote = one_line(xanatoo::selected_text(d, line), 160);  // the line
  } else if (const auto q = xanatoo::parse_text_quote(sel.value)) {
    b.quote = one_line(q->prefix, 60) + " ‸ " + one_line(q->suffix, 60);
  }
  return b;
}

}  // namespace xanatoo::app
