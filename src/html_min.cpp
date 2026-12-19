// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// Forgiving HTML fragment → document nodes (see html_min.hpp). A streaming
// tokenizer feeds a builder that keeps a stack of open block frames.
// Paragraphs are created lazily on the first visible text, so wrapper
// markup never leaves empty blocks behind.

#include "xanatoo/html_min.hpp"
#include "xanatoo/attribution.hpp"
#include "xanatoo/code_highlight.hpp"
#include "xanatoo/http_url.hpp"
#include "xanatoo/json_min.hpp"
#include "xanatoo/mathml.hpp"
#include "xanatoo/table_grid.hpp"
#include "xanatoo/text_escape.hpp"
#include "xanatoo/util.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <optional>
#include <string>
#include <utility>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace xanatoo {

namespace {

bool is_space(char c) {
  return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
}

}  // namespace

// The social relation of an <a> (types.hpp kRel*): Mastodon and other
// fediverse servers mark hashtags `rel="tag"` / `class="… hashtag"` and
// accounts `class="… mention"` (microformats h-card). Bylines mark their
// author `rel="author"` or (microformats h-entry) `class="p-author"`.
std::string_view html_social_rel(std::string_view attrs) {
  const std::string rel = ascii_lower(html_attr(attrs, "rel"));
  const std::string cls = ascii_lower(html_attr(attrs, "class"));
  if (rel_has(rel, kRelTag) || rel_has(cls, "hashtag")) return kRelTag;
  if (rel_has(rel, kRelMention) || rel_has(cls, "mention")) return kRelMention;
  if (rel_has(rel, kRelAuthor) || rel_has(cls, "p-author") || rel_has(cls, "u-author"))
    return kRelAuthor;
  return {};
}

// The date a <time> marks (attribution.hpp): microformats `dt-published` /
// `dt-updated`, schema.org `itemprop`, and HTML5's old `pubdate` flag.
std::string_view html_time_rel(std::string_view attrs) {
  const std::string cls = ascii_lower(html_attr(attrs, "class"));
  const std::string prop = ascii_lower(html_attr(attrs, "itemprop"));
  if (rel_has(cls, "dt-published") || rel_has(prop, "datepublished") ||
      html_has_attr(attrs, "pubdate"))
    return kRelPublished;
  if (rel_has(cls, "dt-updated") || rel_has(prop, "datemodified")) return kRelUpdated;
  return {};
}

namespace {

template <size_t N>
bool one_of(std::string_view t, const std::array<std::string_view, N>& set) {
  return std::find(set.begin(), set.end(), t) != set.end();
}

// Dropped together with everything inside them.
constexpr std::array<std::string_view, 12> kSkipTags = {
    "script", "style",  "iframe", "noscript", "svg",     "template",
    "head",   "object", "select", "textarea", "button",  "title"};

constexpr std::array<std::string_view, 14> kVoidTags = {
    "br",   "hr",    "img",  "meta",  "link",   "input", "source",
    "wbr",  "col",   "area", "base",  "embed",  "param", "track"};

// Unwrapped block wrappers: a paragraph boundary, nothing more.
constexpr std::array<std::string_view, 22> kBlockTags = {
    "p",      "div",    "section", "article", "header",  "footer",
    "aside",  "nav",    "main",    "figure",  "dl",      "dt",
    "dd",     "address", "center", "details", "summary", "fieldset",
    "legend", "caption", "body",   "html"};

// Page chrome (tag, class token or ARIA role) and what it is.
struct ChromeClass {
  std::string_view token;
  std::string_view role;
};

// Page chrome in drop_chrome mode, with what it is.
constexpr std::array<ChromeClass, 5> kChromeTags = {{
    {"nav", "navigation"},
    {"aside", "sidebar"},
    {"form", "form"},
    {"footer", "footer"},
    {"dialog", "dialog"},
}};

// Class tokens of page chrome in drop_chrome mode, with what they are:
// navigation boxes, share / cookie banners, edit links.
constexpr std::array<ChromeClass, 8> kChromeClasses = {{
    {"noprint", "page tools"},
    {"navbox", "navigation"},
    {"sidebar", "sidebar"},
    {"share", "sharing"},
    {"social", "sharing"},
    {"metadata", "page tools"},
    {"toc-toggle", "page tools"},
    {"advertisement", "advertisement"},
}};

// Substrings of class tokens that mark chrome ("vector-dropdown",
// "page-toolbar", "mw-editsection", "cookie-banner", …).
constexpr std::array<ChromeClass, 6> kChromeClassParts = {{
    {"dropdown", "navigation"},
    {"toolbar", "page tools"},
    {"navbar", "navigation"},
    {"breadcrumb", "navigation"},
    {"editsection", "page tools"},
    {"cookie", "cookie notice"},
}};

// Class tokens (whole or part) of text nobody sees: always dropped in
// drop_chrome mode, reader mode or not.
constexpr std::array<std::string_view, 3> kScreenReaderClassParts = {
    "sr-only", "visually-hidden", "screen-reader"};

bool screen_reader_class(std::string_view token) {
  return std::any_of(kScreenReaderClassParts.begin(), kScreenReaderClassParts.end(),
                     [&](std::string_view part) { return token.find(part) != token.npos; });
}

// ARIA landmark roles that are not the content.
constexpr std::array<ChromeClass, 6> kChromeRoles = {{
    {"navigation", "navigation"},
    {"banner", "banner"},
    {"contentinfo", "footer"},
    {"search", "search"},
    {"complementary", "sidebar"},
    {"dialog", "dialog"},
}};

// Tags that are blocks of their own (a chrome region can stand in for
// them); chrome inline elements are just dropped.
constexpr std::array<std::string_view, 12> kRegionTags = {
    "ul", "ol", "table", "menu", "pre", "blockquote",
    "h1", "h2", "h3", "h4", "h5", "h6"};

enum class FrameKind : uint8_t {
  Container,  // List / Table / TableRow: blocks go inside
  Leaf,       // BlockQuote / ListItem / TableCell / Heading / CodeBlock
  Pseudo,     // matched tag inside a leaf, flattened into its text
};

struct Frame {
  std::string tag;
  FrameKind kind = FrameKind::Pseudo;
  NodeId node = INVALID_NODE;
  int items = 0;  // ordered list: last ordinal
  bool pre = false;
  bool layout = false;  // layout <table>: rows / cells are just boundaries
  int strong_add = 0;
  int em_add = 0;
};

bool list_tag(std::string_view tag) {
  return tag == "ul" || tag == "ol";
}

void append_blocks(Document& doc, NodeId parent, std::string_view html,
                   const HtmlOptions& opt, bool root_is_chrome);
NodeId append_chrome(Document& doc, NodeId parent, std::string role,
                     std::string_view html, const HtmlOptions& opt,
                     bool root_is_chrome);

// <img> with a declared edge up to this is an icon in the text.
constexpr int kIconEdge = 48;

template <class F>
void for_each_class(std::string_view attrs, F&& fn);
std::string html_code_language(std::string_view attrs);
std::string table_float_side(std::string_view attrs);
std::string css_decl(std::string_view attrs, std::string_view key);
std::string html_cell_align(std::string_view attrs);
std::string html_cell_valign(std::string_view attrs);
std::string figure_float_side(std::string_view attrs);

class Builder {
 public:
  Builder(Document& doc, NodeId parent, const HtmlOptions& opt)
      : doc_(doc), opt_(opt), root_(parent) {}

  void open(const std::string& tag, std::string_view attrs);
  // A <table> used for page layout (nested tables, role=presentation).
  void open_layout_table() {
    block_boundary();
    Frame f;
    f.tag = "table";
    f.layout = true;
    push(std::move(f));
  }
  void close(const std::string& tag);
  void open_link(std::string href, std::string_view rel = {});
  void note_link_label(std::string_view html);
  void text(std::string_view raw);
  // A TeX formula: in the text, or a paragraph of its own when `display`.
  void math(const std::string& tex, bool display) {
    if (display && owner() == INVALID_NODE && !in_container()) close_para();
    NodeId t = ensure_target();
    if (t == INVALID_NODE) return;
    doc_.get(t).spans.push_back(inline_math(tex, display));
    if (display && owner() == INVALID_NODE && !in_container()) close_para();
  }
  // Page chrome `inner` as a Chrome node at block level (`role` = what it
  // is); dropped inside running text, list items or table cells.
  void chrome_region(std::string role, std::string_view inner,
                     const HtmlOptions& opt, bool root_is_chrome = false) {
    if (owner() != INVALID_NODE || in_container()) return;
    close_para();
    append_chrome(doc_, container(), std::move(role), inner, opt,
                  root_is_chrome);
  }
  // A site hint builds this element's nodes (a Thread, …) at block level;
  // false (nothing built) inside running text, list items or cells.
  bool replace_region(const char* lt) {
    if (owner() != INVALID_NODE || in_container() || !opt_.hint_replace)
      return false;
    close_para();
    opt_.hint_replace(doc_, container(), lt);
    return true;
  }
  void finish() {
    close_para();
    while (!frames_.empty()) pop();
    for (size_t i = wraps_.size(); i-- > 0;)
      if (wraps_[i].node != INVALID_NODE) end_box(wraps_[i].node);
    wraps_.clear();
  }

 private:
  struct Sec {
    NodeId node;
    int level;
    bool box = false;   // an <article> / <section> element, not a heading's
    size_t frames = 0;  // frames_ depth when the box opened
  };
  // An open <article> / <section> (sections mode). `node` is its Article /
  // Section, or INVALID_NODE while it is just a wrapper: a <section>
  // without id becomes one only when a heading is the first thing in it.
  struct Wrap {
    std::string tag;
    NodeId node = INVALID_NODE;
    NodeId parent = INVALID_NODE;  // container() at the start tag
    size_t count = 0;              // its children then
    bool dead = false;             // opened inside a leaf or container
  };
  struct RowGroup {
    std::string tag;
    NodeId table;
    size_t first_row;
    std::string align, valign;  // passed down to the group's rows
  };

  void open_tag(const std::string& tag, std::string_view attrs);
  bool open_section(const std::string& tag);
  void open_box_tag(const std::string& tag, std::string_view attrs);
  NodeId open_box(const std::string& tag, std::string id);
  bool close_box_tag(const std::string& tag);
  bool fresh(NodeId parent, size_t count) const;
  void end_box(NodeId n);
  void note_id(std::string id, bool anchor = false);
  void take_pending_id(NodeId n);
  bool in_container() const;
  bool in_layout_table() const;
  NodeId owner() const;
  bool pre_mode() const;
  NodeId container() const;
  NodeId target() const { return owner() != INVALID_NODE ? owner() : para_; }
  NodeId ensure_target();
  void close_para();
  void finalize(NodeId n);
  void add_break();
  void push_text(NodeId t, InlineKind kind, std::string s,
                 const std::string& href = {}, uint8_t marks = 0,
                 std::string_view rel = {});
  void emit(std::string s);
  void pop();
  void finish_row_group(NodeId table);
  size_t resolve_rowspans(NodeId table, size_t first_row);
  bool pop_to(std::string_view tag);
  void push(Frame f) {
    close_para();
    if (f.kind == FrameKind::Leaf) take_pending_id(f.node);
    frames_.push_back(std::move(f));
  }
  void block_boundary() {
    const NodeId node = owner();
    if (node == INVALID_NODE) close_para();
    else if (doc_.get(node).kind == NodeKind::Metadata) text(" ");
    else add_break();
  }
  int top_index(std::string_view tag) const;
  char last_char(NodeId n) const;

  Document& doc_;
  const HtmlOptions& opt_;
  NodeId root_;
  std::vector<Frame> frames_;
  std::vector<RowGroup> row_groups_;
  std::unordered_map<NodeId, size_t> resolved_table_rows_;
  std::vector<Sec> secs_;   // open Sections (sections mode)
  std::vector<Wrap> wraps_;  // open <article> / <section> (sections mode)
  bool id_taken_ = false;    // open_tag used the element's id itself
  std::string pending_id_;  // id= waiting for the next block (anchors mode)
  // The block whose label is only a wrapper's id or an empty <a id> at its
  // start; an <a id> before its first text replaces it (note_id).
  NodeId weak_label_ = INVALID_NODE;
  NodeId para_ = INVALID_NODE;
  int em_ = 0, strong_ = 0, code_ = 0, strike_ = 0;
  struct Link {
    std::string href;
    std::string_view rel;
    std::string label;
    bool rendered = false;
  };
  std::vector<Link> links_;
  std::vector<std::string> times_;  // <time datetime="…">, independent of links
  std::vector<std::string_view> time_rels_;  // … and the date each one marks
  bool pre_start_ = false;          // drop the newline right after <pre>
};

NodeId Builder::owner() const {
  for (auto it = frames_.rbegin(); it != frames_.rend(); ++it) {
    if (it->kind == FrameKind::Leaf) return it->node;
    if (it->kind == FrameKind::Container) return INVALID_NODE;
  }
  return INVALID_NODE;
}

bool Builder::pre_mode() const {
  for (auto it = frames_.rbegin(); it != frames_.rend(); ++it) {
    if (it->pre) return true;
    if (it->kind != FrameKind::Pseudo) return false;
  }
  return false;
}

NodeId Builder::container() const {
  for (auto it = frames_.rbegin(); it != frames_.rend(); ++it)
    if (it->kind == FrameKind::Container) return it->node;
  return secs_.empty() ? root_ : secs_.back().node;
}

// Innermost table frame is a layout table.
bool Builder::in_layout_table() const {
  for (auto it = frames_.rbegin(); it != frames_.rend(); ++it)
    if (it->tag == "table") return it->layout;
  return false;
}

bool Builder::in_container() const {
  for (const Frame& f : frames_)
    if (f.kind == FrameKind::Container) return true;
  return false;
}

void Builder::take_pending_id(NodeId n) {
  if (pending_id_.empty() || n == INVALID_NODE) return;
  if (doc_.get(n).label.empty()) {
    doc_.get(n).label = std::move(pending_id_);
    weak_label_ = n;
  }
  pending_id_.clear();
}

// An element id becomes the label of the block it sits in (so "#id" links
// jump there), or of the next block when none is open yet. An empty
// `anchor` (<a id>) before a block's first text names that block even when
// a wrapper's id got there first (<div id=box><p><a id=Title></a>Title,
// links go to #Title); the id it replaces moves on to the next block.
void Builder::note_id(std::string id, bool anchor) {
  // "task" / "task-done" labels draw list checkboxes.
  if (id.empty() || id == "task" || id == "task-done") return;
  NodeId t = target();
  if (t != INVALID_NODE && doc_.get(t).label.empty()) {
    doc_.get(t).label = std::move(id);
    if (anchor) weak_label_ = t;
  } else if (anchor && t != INVALID_NODE && t == weak_label_ &&
             doc_.get(t).spans.empty()) {
    std::string old = std::exchange(doc_.get(t).label, std::move(id));
    if (pending_id_.empty()) pending_id_ = std::move(old);
  } else {
    pending_id_ = std::move(id);
  }
}

NodeId Builder::ensure_target() {
  if (NodeId t = target(); t != INVALID_NODE) return t;
  NodeId c = container();
  NodeKind ck = doc_.get(c).kind;
  if (ck == NodeKind::Table || ck == NodeKind::TableRow) return INVALID_NODE;
  para_ = doc_.create(ck == NodeKind::List ? NodeKind::ListItem
                                           : NodeKind::Paragraph,
                      c);
  take_pending_id(para_);
  return para_;
}

char Builder::last_char(NodeId n) const {
  if (n == INVALID_NODE) return '\0';
  const auto& spans = doc_.get(n).spans;
  for (auto it = spans.rbegin(); it != spans.rend(); ++it)
    if (!it->text.empty()) return it->text.back();
  return '\0';
}

// Trim trailing whitespace; HN-style "> " paragraphs become quotes.
void Builder::finalize(NodeId n) {
  auto& spans = doc_.get(n).spans;
  while (!spans.empty()) {
    std::string& t = spans.back().text;
    while (!t.empty() && is_space(t.back())) t.pop_back();
    if (!t.empty()) break;
    spans.pop_back();
  }
  Node& node = doc_.get(n);
  if (opt_.gt_quotes && node.kind == NodeKind::Paragraph && !spans.empty() &&
      spans.front().kind == InlineKind::Text && starts_with(spans.front().text, ">")) {
    node.kind = NodeKind::BlockQuote;
    std::string& t = spans.front().text;
    size_t k = 1;
    while (k < t.size() && t[k] == ' ') ++k;
    t.erase(0, k);
  }
}

void Builder::close_para() {
  if (para_ == INVALID_NODE) return;
  finalize(para_);
  para_ = INVALID_NODE;
}

void Builder::push_text(NodeId t, InlineKind kind, std::string s,
                        const std::string& href, uint8_t marks,
                        std::string_view rel) {
  auto& spans = doc_.get(t).spans;
  const std::string_view dt = times_.empty() ? std::string_view{}
                                              : std::string_view(times_.back());
  if (!spans.empty() && spans.back().kind == kind && spans.back().href == href &&
      spans.back().marks == marks && spans.back().datetime == dt &&
      spans.back().rel == rel) {
    spans.back().text += s;
    return;
  }
  InlineSpan span;
  span.kind = kind;
  span.text = std::move(s);
  span.href = href;
  span.marks = marks;
  span.datetime = dt;
  span.rel = std::string(rel);
  spans.push_back(std::move(span));
}

void Builder::add_break() {
  NodeId t = target();
  if (t == INVALID_NODE) return;
  char c = last_char(t);
  if (c == '\0' || c == '\n') return;
  auto& spans = doc_.get(t).spans;
  while (!spans.empty() && !spans.back().text.empty() &&
         spans.back().text.back() == ' ')
    spans.back().text.pop_back();
  push_text(t, InlineKind::Text, "\n");
}

void Builder::emit(std::string s) {
  if (s.empty()) return;
  NodeId t = ensure_target();
  if (t == INVALID_NODE) return;
  std::string href;
  std::string_view rel;
  for (auto it = links_.rbegin(); it != links_.rend(); ++it) {
    if (it->href.empty()) continue;
    href = it->href;
    rel = it->rel;
    if (!it->rendered) {
      std::string_view text = s;
      trim_ascii(text);
      it->rendered = !text.empty();
    }
    break;
  }
  InlineKind kind = InlineKind::Text;
  if (pre_mode() && href.empty()) kind = InlineKind::Text;  // links stay
  else if (!href.empty()) kind = InlineKind::Link;
  else if (code_ > 0) kind = InlineKind::Code;
  else if (strong_ > 0) kind = InlineKind::Strong;
  else if (em_ > 0) kind = InlineKind::Emphasis;
  else if (strike_ > 0) kind = InlineKind::Strike;
  // Faces of enclosing <strong> / <em> / <s> the kind does not show
  // (<strong><a>…</a></strong>, <b><i>…</i></b>).
  uint8_t marks = 0;
  if (!pre_mode()) {
    if (strong_ > 0) marks |= kMarkStrong;
    if (em_ > 0) marks |= kMarkEmphasis;
    if (strike_ > 0) marks |= kMarkStrike;
    marks &= static_cast<uint8_t>(~kind_mark(kind));
  }
  const bool link = kind == InlineKind::Link;
  std::string_view span_rel = link ? rel : std::string_view{};
  if (span_rel.empty() && !time_rels_.empty()) span_rel = time_rels_.back();
  push_text(t, kind, std::move(s), link ? href : std::string{}, marks, span_rel);
}

void Builder::text(std::string_view raw) {
  std::string s = html_decode_entities(raw);
  if (pre_mode()) {
    if (pre_start_ && !s.empty() && s[0] == '\n') s.erase(0, 1);
    if (pre_start_ && !s.empty()) pre_start_ = false;
    emit(std::move(s));
    return;
  }
  std::string out;
  bool space = false;
  for (char c : s) {
    // U+00A0 stays: it is deliberate spacing.
    if (is_space(c)) {
      space = true;
      continue;
    }
    if (space) out.push_back(' ');
    space = false;
    out.push_back(c);
  }
  if (space) out.push_back(' ');
  char last = last_char(target());
  if (!out.empty() && out[0] == ' ' &&
      (last == '\0' || last == ' ' || last == '\n'))
    out.erase(0, 1);
  emit(std::move(out));
}

int Builder::top_index(std::string_view tag) const {
  for (int i = static_cast<int>(frames_.size()) - 1; i >= 0; --i)
    if (frames_[static_cast<size_t>(i)].tag == tag) return i;
  return -1;
}

void Builder::pop() {
  close_para();
  Frame f = std::move(frames_.back());
  frames_.pop_back();
  if (f.tag == "table" && f.kind == FrameKind::Container) {
    finish_row_group(f.node);
    resolve_rowspans(f.node, resolved_table_rows_[f.node]);
    resolved_table_rows_.erase(f.node);
    std::string& cols = doc_.get(f.node).cols;  // <col>s without alignment
    if (cols.find_first_not_of('l') == std::string::npos) cols.clear();
  }
  if (f.kind == FrameKind::Leaf) finalize(f.node);
  strong_ -= f.strong_add;
  em_ -= f.em_add;
  if (f.pre) {
    pre_start_ = false;
    if (f.kind == FrameKind::Pseudo) add_break();
  }
  if (f.kind == FrameKind::Pseudo && f.tag[0] == 'h') add_break();
}

size_t Builder::resolve_rowspans(NodeId table, size_t first_row) {
  std::vector<NodeId> rows;
  for (NodeId child : doc_.get(table).children)
    if (doc_.get(child).kind == NodeKind::TableRow) rows.push_back(child);
  for (size_t r = first_row; r < rows.size(); ++r)
    for (NodeId child : doc_.get(rows[r]).children) {
      Node& cell = doc_.get(child);
      if (cell.kind != NodeKind::TableCell) continue;
      const int remaining = static_cast<int>(rows.size() - r);
      if (cell.row_span == 0) cell.row_span = remaining;
      else cell.row_span = std::min(cell.row_span, remaining);
    }
  return rows.size();
}

void Builder::finish_row_group(NodeId table) {
  if (row_groups_.empty() || row_groups_.back().table != table) return;
  resolved_table_rows_[table] = resolve_rowspans(table, row_groups_.back().first_row);
  row_groups_.pop_back();
}

bool Builder::pop_to(std::string_view tag) {
  int i = top_index(tag);
  if (i < 0) return false;
  while (static_cast<int>(frames_.size()) > i) pop();
  return true;
}

void Builder::open(const std::string& tag, std::string_view attrs) {
  if (!opt_.anchors) {
    open_tag(tag, attrs);
    return;
  }
  std::string id = html_attr(attrs, "id");
  if (id.empty() && tag == "a") id = html_attr(attrs, "name");
  // An element's own id beats a wrapper's (<section id=x><h2 id=Title>).
  if (!id.empty()) pending_id_.clear();
  id_taken_ = false;
  open_tag(tag, attrs);
  if (!std::exchange(id_taken_, false))
    note_id(std::move(id), tag == "a" && html_attr(attrs, "href").empty());
}

// h1–h6 at block level in sections mode: close sections of the same or a
// deeper level, open a Section with a Header title.
bool Builder::open_section(const std::string& tag) {
  if (!opt_.sections || owner() != INVALID_NODE || in_container()) return false;
  const int level = tag[1] - '0';
  close_para();
  // A wrapper <section> that starts with this heading is its section.
  if (!wraps_.empty() && wraps_.back().node == INVALID_NODE &&
      !wraps_.back().dead && container() == wraps_.back().parent &&
      fresh(wraps_.back().parent, wraps_.back().count))
    wraps_.back().node = open_box(wraps_.back().tag, {});
  NodeId sec = INVALID_NODE;
  if (!secs_.empty() && secs_.back().box && secs_.back().level == 0 &&
      fresh(secs_.back().node, 0)) {
    // The first heading in an <article> / <section> is its title.
    sec = secs_.back().node;
    secs_.back().level = level;
  } else {
    // Headings end the sections of other headings, never an element's.
    while (!secs_.empty() && !secs_.back().box && secs_.back().level >= level)
      secs_.pop_back();
    sec = doc_.create(NodeKind::Section, container());
    secs_.push_back({sec, level});
  }
  doc_.get(sec).level = level;
  Frame f;
  f.tag = tag;
  f.kind = FrameKind::Leaf;
  f.node = doc_.create(NodeKind::Header, sec);
  doc_.get(f.node).level = level;
  push(std::move(f));
  return true;
}

// Nothing but empty paragraphs below `parent` after its first `count`
// children.
bool Builder::fresh(NodeId parent, size_t count) const {
  if (para_ != INVALID_NODE) return false;
  const auto& kids = doc_.get(parent).children;
  for (size_t i = count; i < kids.size(); ++i) {
    const Node& n = doc_.get(kids[i]);
    if (n.kind != NodeKind::Paragraph || !n.children.empty()) return false;
    for (const InlineSpan& sp : n.spans)
      if (!sp.text.empty()) return false;
  }
  return true;
}

// An unlabelled box that stayed empty leaves the tree (a page split around
// its lone <article> sees just the start tag in the page header).
void Builder::end_box(NodeId n) {
  Node& box = doc_.get(n);
  if (!box.label.empty() || box.parent == INVALID_NODE || !fresh(n, 0)) return;
  auto& kids = doc_.get(box.parent).children;
  if (kids.empty() || kids.back() != n) return;
  kids.pop_back();
  box.parent = INVALID_NODE;
  box.children.clear();
}

// An Article / Section for an element at block level, `id` its label.
NodeId Builder::open_box(const std::string& tag, std::string id) {
  close_para();
  const NodeId n = doc_.create(
      tag == "article" ? NodeKind::Article : NodeKind::Section, container());
  if (!id.empty()) {
    doc_.get(n).label = std::move(id);
    id_taken_ = true;
  } else {
    take_pending_id(n);
  }
  Sec s{n, 0};
  s.box = true;
  s.frames = frames_.size();
  secs_.push_back(s);
  return n;
}

// <article> and <section> in sections mode: an <article> is always an
// Article, a <section> a Section when it has an id or starts with a heading
// (open_section); other <section>s are layout wrappers.
void Builder::open_box_tag(const std::string& tag, std::string_view attrs) {
  Wrap w;
  w.tag = tag;
  if (owner() != INVALID_NODE || in_container()) {
    block_boundary();
    w.dead = true;
  } else {
    close_para();
    w.parent = container();
    w.count = doc_.get(w.parent).children.size();
    const std::string id = opt_.anchors ? html_attr(attrs, "id") : "";
    if (tag == "article" || !id.empty()) w.node = open_box(tag, id);
  }
  wraps_.push_back(std::move(w));
}

// End tag of an open <article> / <section>: closes what is still open in
// it, and its Article / Section. False when none is open.
bool Builder::close_box_tag(const std::string& tag) {
  auto it = std::find_if(wraps_.rbegin(), wraps_.rend(),
                         [&](const Wrap& w) { return w.tag == tag; });
  if (it == wraps_.rend()) return false;
  const size_t at = static_cast<size_t>(wraps_.rend() - it) - 1;
  close_para();
  for (size_t i = wraps_.size(); i-- > at;) {
    const NodeId n = wraps_[i].node;
    if (n == INVALID_NODE) continue;
    auto sec = std::find_if(secs_.begin(), secs_.end(),
                            [&](const Sec& s) { return s.node == n; });
    if (sec == secs_.end()) continue;
    while (frames_.size() > sec->frames) pop();
    secs_.erase(sec, secs_.end());
    end_box(n);
  }
  wraps_.resize(at);
  block_boundary();
  return true;
}

void Builder::open_link(std::string href, std::string_view rel) {
  if (!href.empty()) href = resolve_url(opt_.base_url, href);
  if (!href.empty()) href = ddg_direct_url(std::move(href));
  if (opt_.anchors && !href.empty() && href[0] != '#') {
    // Same-page link → in-document "#id".
    std::string_view page =
        opt_.page_url.empty() ? opt_.base_url : opt_.page_url;
    page = page.substr(0, page.find('#'));
    if (!page.empty() && href.size() > page.size() &&
        starts_with(href, page) && href[page.size()] == '#')
      href.erase(0, page.size());
  }
  links_.push_back({std::move(href), rel, {}, false});
}

void Builder::note_link_label(std::string_view html) {
  if (links_.empty() || links_.back().href.empty() || links_.back().rendered)
    return;
  const std::string text = html_to_plain(html);
  if (text.empty()) return;
  auto& label = links_.back().label;
  if (!label.empty()) label += ' ';
  label += text;
}

void Builder::open_tag(const std::string& tag, std::string_view attrs) {
  const bool in_leaf = owner() != INVALID_NODE;

  if ((tag == "thead" || tag == "tbody" || tag == "tfoot") && !in_leaf) {
    int ti = top_index("table");
    if (ti >= 0 && frames_[static_cast<size_t>(ti)].kind == FrameKind::Container) {
      NodeId table = frames_[static_cast<size_t>(ti)].node;
      finish_row_group(table);
      // Rows outside an explicit group form an implicit group, which ends
      // before the next thead/tbody/tfoot starts.
      const size_t count = resolve_rowspans(table, resolved_table_rows_[table]);
      resolved_table_rows_[table] = count;
      row_groups_.push_back({tag, table, count, html_cell_align(attrs),
                             html_cell_valign(attrs)});
    }
    return;
  }

  // Inline markup.
  if (tag == "a") {
    open_link(html_attr(attrs, "href"), html_social_rel(attrs));
    return;
  }
  if (tag == "time") {
    times_.push_back(html_attr(attrs, "datetime"));
    time_rels_.push_back(html_time_rel(attrs));
    return;
  }
  if (tag == "em" || tag == "i" || tag == "cite" || tag == "dfn" ||
      tag == "var") {
    ++em_;
    return;
  }
  if (tag == "strong" || tag == "b") {
    ++strong_;
    return;
  }
  if (tag == "code" || tag == "tt" || tag == "kbd" || tag == "samp") {
    ++code_;
    // <pre><code class="language-rust">: the code block's language.
    if (tag == "code" && pre_mode() && owner() != INVALID_NODE) {
      Node& n = doc_.get(owner());
      if (n.kind == NodeKind::CodeBlock && n.src.empty())
        n.src = html_code_language(attrs);
    }
    return;
  }
  if (tag == "del" || tag == "s" || tag == "strike") {
    ++strike_;
    return;
  }
  if (tag == "br") {
    if (pre_mode()) emit("\n");
    else if (!in_leaf && para_ != INVALID_NODE && last_char(para_) == '\n')
      close_para();  // <br><br> separates paragraphs
    else add_break();
    return;
  }
  if (tag == "img") {
    std::string src = html_img_src(attrs);
    if (src.empty()) return;
    // alt="" marks a decorative image.
    if (opt_.drop_chrome && top_index("figure") < 0 && html_has_attr(attrs, "alt") &&
        html_attr(attrs, "alt").empty())
      return;
    // Declared size; 0 when absent or not a number ("auto").
    auto edge = [&](std::string_view name) {
      const std::string v = html_attr(attrs, name);
      return v.find('%') != std::string::npos ? 0 : std::atoi(v.c_str());
    };
    const int w = edge("width");
    const int h = edge("height");
    // 1×1 spacers / tracking pixels.
    if (opt_.drop_chrome && ((w > 0 && w <= 2) || (h > 0 && h <= 2) ||
                             html_attr(attrs, "width") == "0" ||
                             html_attr(attrs, "height") == "0"))
      return;
    std::string alt = html_to_plain(html_attr(attrs, "alt"));
    src = resolve_url(opt_.base_url, src);
    // A real Image at block level; icons (small declared size) and images
    // inside quotes, list items or cells stay links in the text. So does an
    // image inside an <a>: as a block it would lose the link and a click
    // would show the thumbnail instead of the linked target.
    const bool icon = (w > 0 && w <= kIconEdge) || (h > 0 && h <= kIconEdge);
    if (opt_.images && !in_leaf && !icon &&
        (links_.empty() || top_index("figure") >= 0) &&
        !starts_with(src, "data:")) {
      const NodeKind ck = doc_.get(container()).kind;
      if (ck != NodeKind::List && ck != NodeKind::Table &&
          ck != NodeKind::TableRow) {
        close_para();
        NodeId im = doc_.create(NodeKind::Image, container());
        Node& image = doc_.get(im);
        image.src = std::move(src);
        image.alt = std::move(alt);
        // Pixel size for layout. A later reopen must not probe the file
        // again; a percent is not a pixel size (edge() already dropped it).
        if (w > 0 && w <= 100000) image.width = w;
        if (h > 0 && h <= 100000) image.height = h;
        if (!links_.empty() && !links_.back().href.empty()) {
          InlineSpan link;
          link.kind = InlineKind::Link;
          link.href = links_.back().href;
          links_.back().rendered = true;
          doc_.get(im).spans.push_back(std::move(link));
        }
        take_pending_id(im);
        return;
      }
    }
    NodeId t = ensure_target();
    if (t == INVALID_NODE) return;
    if (opt_.images && !starts_with(src, "data:")) {
      // In the text: an inline image, linked when inside an <a>.
      InlineSpan im = inline_image(std::move(src), std::move(alt), w, h);
      if (!links_.empty()) {
        im.href = links_.back().href;
        if (!im.href.empty()) links_.back().rendered = true;
      }
      doc_.get(t).spans.push_back(std::move(im));
      return;
    }
    if (!links_.empty()) links_.back().rendered = true;
    push_text(t, InlineKind::Link, alt.empty() ? "[image]" : "[image: " + alt + "]",
              src);
    return;
  }

  if ((tag == "article" || tag == "section") && opt_.sections) {
    open_box_tag(tag, attrs);
    return;
  }

  // A box beside the flow (HtmlOptions::asides); inside running text, list
  // items or cells just a paragraph boundary.
  if (tag == "aside" && opt_.asides && !in_leaf && !in_container()) {
    close_para();
    Frame f;
    f.tag = tag;
    f.kind = FrameKind::Container;
    f.node = doc_.create(NodeKind::Aside, container());
    take_pending_id(f.node);
    push(std::move(f));
    return;
  }

  if (tag == "figure" && !in_leaf && !in_container()) {
    close_para();
    Frame f;
    f.tag = tag;
    f.kind = FrameKind::Container;
    f.node = doc_.create(NodeKind::Figure, container());
    doc_.get(f.node).float_side = figure_float_side(attrs);
    take_pending_id(f.node);
    push(std::move(f));
    return;
  }

  // Lists.
  if (list_tag(tag)) {
    Frame f;
    f.tag = tag;
    NodeId host = owner();
    if (host != INVALID_NODE && doc_.get(host).kind == NodeKind::ListItem &&
        top_index("li") >= 0 &&
        frames_[static_cast<size_t>(top_index("li"))].node == host) {
      f.kind = FrameKind::Container;
      f.node = doc_.create(NodeKind::List, host);
    } else if (in_leaf) {
      add_break();  // list inside a quote / cell: "• " lines
    } else {
      close_para();
      f.kind = FrameKind::Container;
      f.node = doc_.create(NodeKind::List, container());
    }
    if (f.node != INVALID_NODE) doc_.get(f.node).level = tag == "ol" ? 1 : 0;
    push(std::move(f));
    return;
  }
  if (tag == "li") {
    if (!frames_.empty() && frames_.back().tag == "li") pop();
    if (!frames_.empty() && frames_.back().kind == FrameKind::Container &&
        doc_.get(frames_.back().node).kind == NodeKind::List) {
      Frame& list = frames_.back();
      Frame f;
      f.tag = "li";
      f.kind = FrameKind::Leaf;
      f.node = doc_.create(NodeKind::ListItem, list.node);
      doc_.get(f.node).level = doc_.get(list.node).level == 1 ? ++list.items : 0;
      push(std::move(f));
      return;
    }
    block_boundary();
    Frame f;
    f.tag = "li";
    push(std::move(f));
    emit("• ");
    return;
  }

  if (tag == "metadata" && opt_.sections) {
    block_boundary();
    Frame f;
    f.tag = tag;
    if (!in_leaf && !in_container()) {
      f.kind = FrameKind::Leaf;
      f.node = doc_.create(NodeKind::Metadata, container());
    }
    push(std::move(f));
    return;
  }

  // Quotes, code, headings.
  if (tag.size() == 2 && tag[0] == 'h' && tag[1] >= '1' && tag[1] <= '6' &&
      open_section(tag))
    return;
  if (tag == "blockquote" || tag == "pre" ||
      (tag.size() == 2 && tag[0] == 'h' && tag[1] >= '1' && tag[1] <= '6')) {
    Frame f;
    f.tag = tag;
    f.pre = tag == "pre";
    if (tag[0] == 'h') f.strong_add = 1;
    if (in_leaf) {
      add_break();
    } else {
      close_para();
      f.kind = FrameKind::Leaf;
      NodeKind k = tag == "pre"          ? NodeKind::CodeBlock
                   : tag == "blockquote" ? NodeKind::BlockQuote
                                         : NodeKind::Heading;
      f.node = doc_.create(k, container());
      if (k == NodeKind::Heading) doc_.get(f.node).level = tag[1] - '0';
      if (k == NodeKind::CodeBlock) doc_.get(f.node).src = html_code_language(attrs);
    }
    strong_ += f.strong_add;
    push(std::move(f));
    pre_start_ = tag == "pre";
    return;
  }

  // Tables.
  if (tag == "table") {
    Frame f;
    f.tag = tag;
    if (in_leaf) {
      add_break();
    } else {
      close_para();
      f.kind = FrameKind::Container;
      f.node = doc_.create(NodeKind::Table, container());
      Node& t = doc_.get(f.node);
      t.float_side = table_float_side(attrs);
      // width="100%" / style width: a percentage stretches the table; fixed
      // lengths are ignored (the table fits its content).
      std::string width = css_decl(attrs, "width");
      if (width.empty()) width = ascii_lower(html_attr(attrs, "width"));
      t.width = table_width_percent(width);
      const std::string align = ascii_lower(html_attr(attrs, "align"));
      if (t.float_side.empty() &&
          (align == "center" || (css_decl(attrs, "margin-left") == "auto" &&
                                 css_decl(attrs, "margin-right") == "auto") ||
           css_decl(attrs, "margin").find("auto") != std::string::npos))
        t.align = "center";
      t.valign = html_cell_valign(attrs);
    }
    push(std::move(f));
    return;
  }
  if (tag == "col" && !in_leaf) {
    // <col span=2 align=right>: column letters for the table's `cols`.
    const int ti = top_index("table");
    if (ti >= 0 && frames_[static_cast<size_t>(ti)].kind == FrameKind::Container &&
        !in_layout_table()) {
      Node& t = doc_.get(frames_[static_cast<size_t>(ti)].node);
      const std::string a = html_cell_align(attrs);
      long n = std::strtol(html_attr(attrs, "span").c_str(), nullptr, 10);
      n = std::clamp(n, 1L, 1000L);
      if (t.cols.size() + static_cast<size_t>(n) <= 1000)
        t.cols.append(static_cast<size_t>(n), a.empty() ? 'l' : a[0]);
    }
    return;
  }
  if ((tag == "tr" || tag == "td" || tag == "th") && in_layout_table()) {
    block_boundary();
    return;
  }
  if (tag == "tr" || tag == "td" || tag == "th") {
    if (!frames_.empty() && (frames_.back().tag == "td" || frames_.back().tag == "th"))
      pop();
    if (tag == "tr" && !frames_.empty() && frames_.back().tag == "tr") pop();
    const bool in_table = !frames_.empty() &&
                          frames_.back().kind == FrameKind::Container &&
                          (doc_.get(frames_.back().node).kind == NodeKind::Table ||
                           doc_.get(frames_.back().node).kind == NodeKind::TableRow);
    if (!in_table) {
      // Table markup inside a leaf (or stray cells): plain separators.
      if (tag == "tr") add_break();
      else if (target() != INVALID_NODE && last_char(target()) != '\n' &&
               last_char(target()) != '\0')
        emit(" | ");
      return;
    }
    if (tag != "tr" && doc_.get(frames_.back().node).kind == NodeKind::Table)
      open("tr", {});  // cell without a row
    Frame f;
    f.tag = tag;
    if (tag == "tr") {
      f.kind = FrameKind::Container;
      const NodeId table = frames_.back().node;
      f.node = doc_.create(NodeKind::TableRow, table);
      Node& row = doc_.get(f.node);
      row.align = html_cell_align(attrs);
      row.valign = html_cell_valign(attrs);
      if (!row_groups_.empty() && row_groups_.back().table == table) {
        const RowGroup& g = row_groups_.back();
        row.level = g.tag == "thead" ? 1 : g.tag == "tfoot" ? 2 : 0;
        if (row.align.empty()) row.align = g.align;
        if (row.valign.empty()) row.valign = g.valign;
      }
    } else {
      f.kind = FrameKind::Leaf;
      f.node = doc_.create(NodeKind::TableCell, frames_.back().node);
      doc_.get(f.node).level = tag == "th" ? 1 : 0;
      auto span = [&](const char* name, int limit, bool zero_allowed) {
        const std::string raw = html_attr(attrs, name);
        std::string_view trimmed = raw;
        trim_ascii(trimmed);
        const std::string value(trimmed);
        if (value.empty()) return 1;
        char* end = nullptr;
        long n = std::strtol(value.c_str(), &end, 10);
        if (end == value.c_str() || *end != '\0' || n < 0 || (!zero_allowed && n == 0))
          return 1;
        return static_cast<int>(std::min<long>(n, limit));
      };
      doc_.get(f.node).col_span = span("colspan", 1000, false);
      doc_.get(f.node).row_span = span("rowspan", 65534, true);
      doc_.get(f.node).align = html_cell_align(attrs);
      doc_.get(f.node).valign = html_cell_valign(attrs);
    }
    push(std::move(f));
    return;
  }

  if (tag == "hr") {
    if (in_leaf) {
      add_break();
    } else {
      close_para();
      doc_.create(NodeKind::HorizontalRule, container());
    }
    return;
  }
  if (tag == "figcaption" || tag == "caption") {
    block_boundary();
    Frame f;
    f.tag = tag;
    if (!in_leaf && ((tag == "figcaption" && doc_.get(container()).kind == NodeKind::Figure) ||
                     (tag == "caption" && doc_.get(container()).kind == NodeKind::Table))) {
      f.kind = FrameKind::Leaf;
      f.node = doc_.create(NodeKind::Caption, container());
    } else {
      f.em_add = 1;
      ++em_;
    }
    push(std::move(f));
    return;
  }
  if (one_of(tag, kBlockTags)) block_boundary();
}

void Builder::close(const std::string& tag) {
  if ((tag == "thead" || tag == "tbody" || tag == "tfoot") &&
      !row_groups_.empty() && row_groups_.back().tag == tag) {
    int ti = top_index("table");
    if (ti < 0 || frames_[static_cast<size_t>(ti)].node != row_groups_.back().table)
      return;
    int ri = top_index("tr");
    if (ri > ti && ti >= 0) pop_to("tr");
    finish_row_group(row_groups_.back().table);
    return;
  }
  if ((tag == "article" || tag == "section") && opt_.sections) {
    if (!close_box_tag(tag)) block_boundary();
    return;
  }
  if ((tag == "aside" || tag == "figure") && top_index(tag) >= 0) {
    pop_to(tag);
    return;
  }
  if (tag == "a") {
    if (!links_.empty()) {
      if (!links_.back().rendered && !links_.back().label.empty())
        emit(std::move(links_.back().label));
      links_.pop_back();
    }
    return;
  }
  if (tag == "time") {
    if (!times_.empty()) times_.pop_back();
    if (!time_rels_.empty()) time_rels_.pop_back();
    return;
  }
  if (tag == "em" || tag == "i" || tag == "cite" || tag == "dfn" ||
      tag == "var") {
    em_ = std::max(0, em_ - 1);
    return;
  }
  if (tag == "strong" || tag == "b") {
    strong_ = std::max(0, strong_ - 1);
    return;
  }
  if (tag == "code" || tag == "tt" || tag == "kbd" || tag == "samp") {
    code_ = std::max(0, code_ - 1);
    return;
  }
  if (tag == "del" || tag == "s" || tag == "strike") {
    strike_ = std::max(0, strike_ - 1);
    return;
  }
  if ((tag == "tr" || tag == "td" || tag == "th") && in_layout_table()) {
    block_boundary();
    return;
  }
  if (tag == "ul" || tag == "ol" || tag == "li" || tag == "blockquote" ||
      tag == "pre" || tag == "table" || tag == "tr" || tag == "td" ||
      tag == "th" || tag == "figcaption" || tag == "caption" ||
      (tag == "metadata" && opt_.sections) ||
      (tag.size() == 2 && tag[0] == 'h' && tag[1] >= '1' && tag[1] <= '6')) {
    // A list / table close also ends its unclosed items / cells.
    if (pop_to(tag) && owner() != INVALID_NODE) {
      if (tag == "metadata") block_boundary();
      else add_break();
    }
    return;
  }
  if (one_of(tag, kBlockTags)) block_boundary();
}

// Lower-case tag name at the start of `s` ("div", "h2", "content:encoded").
std::string tag_name(std::string_view s) {
  size_t e = 0;
  while (e < s.size() &&
         (std::isalnum(static_cast<unsigned char>(s[e])) || s[e] == '-' ||
          s[e] == ':'))
    ++e;
  return ascii_lower(s.substr(0, e));
}

// End of the tag starting at `lt` (index of '>'). A quote opens an
// attribute value only after '=', so a stray '"' (SMF writes
// `<tr class="…" ">`) does not hide the tag's '>'. A quoted value may
// still contain '>'.
size_t tag_end(std::string_view html, size_t lt) {
  char quote = 0;
  for (size_t i = lt + 1; i < html.size(); ++i) {
    char c = html[i];
    if (quote) {
      if (c == quote) quote = 0;
      continue;
    }
    if (c == '"' || c == '\'') {
      size_t j = i;
      while (j > lt + 1 && is_space(html[j - 1])) --j;
      if (html[j - 1] == '=') quote = c;
      continue;
    }
    if (c == '>') return i;
  }
  return std::string_view::npos;
}

// "<br/>" / "<x a='b' />", but not the unquoted "<a href=x/>".
bool ends_self_closed(std::string_view tag) {
  if (tag.empty() || tag.back() != '/') return false;
  if (tag.size() == 1) return true;
  char c = tag[tag.size() - 2];
  return is_space(c) || c == '"' || c == '\'' ||
         tag.find('=') == std::string_view::npos;
}

template <class F>
void for_each_class(std::string_view attrs, F&& fn) {
  std::string cls = ascii_lower(html_attr(attrs, "class"));
  size_t p = 0;
  while (p < cls.size()) {
    size_t e = cls.find_first_of(" \t\n", p);
    if (e == std::string::npos) e = cls.size();
    std::string_view tok = std::string_view(cls).substr(p, e - p);
    if (!tok.empty() && fn(tok)) return;
    p = e + 1;
  }
}

// The language of <pre> / <code> by its classes: "language-x", "lang-x",
// "highlight-source-x" (GitHub), "sourceCode x" (pandoc), or data-lang.
std::string html_code_language(std::string_view attrs) {
  std::string lang = code_language(html_attr(attrs, "data-lang"));
  if (!lang.empty()) return lang;
  bool source_code = false;
  for_each_class(attrs, [&](std::string_view tok) {
    source_code = source_code || tok == "sourcecode";
    return false;
  });
  for_each_class(attrs, [&](std::string_view tok) {
    const bool prefixed = starts_with(tok, "language-") ||
                          starts_with(tok, "lang-") ||
                          starts_with(tok, "highlight-source-");
    if (!prefixed && !source_code) return false;
    lang = code_language(tok);
    return !lang.empty();
  });
  return lang;
}

std::string figure_float_side(std::string_view attrs) {
  std::string side;
  bool explicit_alignment = false;
  for_each_class(attrs, [&](std::string_view tok) {
    if (tok == "mw-halign-left") side = "left";
    else if (tok == "mw-halign-right") side = "right";
    else if (tok != "mw-halign-none" && tok != "mw-halign-center") return false;
    explicit_alignment = true;
    return true;
  });
  if (explicit_alignment) return side;
  // MediaWiki floats thumbnails and framed files right by default. Parsoid
  // omits an alignment class when the default applies.
  const std::string type = ascii_lower(html_attr(attrs, "typeof"));
  if (type.find("mw:file/thumb") != std::string::npos ||
      type.find("mw:file/frame") != std::string::npos)
    return "right";
  return {};
}

// One declaration of a style attribute, lower-case and trimmed ("" if none).
std::string css_decl(std::string_view attrs, std::string_view want) {
  const std::string style = ascii_lower(html_attr(attrs, "style"));
  std::string found;
  size_t pos = 0;
  while (pos < style.size()) {
    size_t end = style.find(';', pos);
    if (end == std::string::npos) end = style.size();
    std::string_view decl(style.data() + pos, end - pos);
    size_t colon = decl.find(':');
    if (colon != std::string_view::npos) {
      std::string_view key = decl.substr(0, colon), value = decl.substr(colon + 1);
      trim_ascii(key);
      trim_ascii(value);
      if (ends_with(value, "!important")) {
        value.remove_suffix(10);
        trim_ascii(value);
      }
      if (key == want) found = std::string(value);  // the last one wins
    }
    pos = end + 1;
  }
  return found;
}

// Cell / row alignment: CSS text-align, then the HTML 4 align attribute
// (align=char is decimal alignment); canonical words (table_grid.hpp).
std::string html_cell_align(std::string_view attrs) {
  std::string a = canonical_align(css_decl(attrs, "text-align"));
  if (a.empty()) a = canonical_align(html_attr(attrs, "align"));
  return a;
}

std::string html_cell_valign(std::string_view attrs) {
  std::string v = canonical_valign(css_decl(attrs, "vertical-align"));
  if (v.empty()) v = canonical_valign(html_attr(attrs, "valign"));
  return v;
}

// HTML float hints and MediaWiki's semantic infobox class. Explicit CSS or
// align overrides the class, including float:none.
std::string table_float_side(std::string_view attrs) {
  const std::string style = ascii_lower(html_attr(attrs, "style"));
  size_t pos = 0;
  while (pos < style.size()) {
    size_t end = style.find(';', pos);
    if (end == std::string::npos) end = style.size();
    std::string_view decl(style.data() + pos, end - pos);
    size_t colon = decl.find(':');
    if (colon != std::string_view::npos) {
      std::string_view key = decl.substr(0, colon), value = decl.substr(colon + 1);
      trim_ascii(key);
      trim_ascii(value);
      if (key == "float" && (value == "left" || value == "right" || value == "none"))
        return value == "none" ? std::string{} : std::string(value);
    }
    pos = end + 1;
  }
  const std::string align = ascii_lower(html_attr(attrs, "align"));
  if (align == "left" || align == "right") return align;
  std::string side;
  for_each_class(attrs, [&](std::string_view tok) {
    if (tok == "floatleft") side = "left";
    else if (tok == "infobox" || tok == "floatright") side = "right";
    return !side.empty();
  });
  return side;
}

size_t find_ci(std::string_view hay, std::string_view needle, size_t from);

// The TeX source of a math element, `inner` being what lies between its tags:
// MathML `<annotation encoding="application/x-tex">`, else the `alttext` of
// <math>, else the "extsrc" of Wikipedia's data-mw. "" when it has none.
std::string math_tex_source(std::string_view attrs, std::string_view inner) {
  size_t a = 0;
  while ((a = find_ci(inner, "<annotation", a)) != std::string_view::npos) {
    const size_t te = inner.find('>', a);
    if (te == std::string_view::npos) break;
    const std::string_view tag = inner.substr(a, te - a);
    const std::string enc = ascii_lower(html_attr(tag.substr(11), "encoding"));
    if (enc.find("tex") != std::string::npos) {
      const size_t ce = find_ci(inner, "</annotation", te);
      std::string_view body = inner.substr(
          te + 1, (ce == std::string_view::npos ? inner.size() : ce) - te - 1);
      std::string tex = html_decode_entities(body);
      std::string_view t = tex;
      trim_ascii(t);
      if (!t.empty()) return std::string(t);
    }
    a = te;
  }
  std::string alt = html_decode_entities(html_attr(attrs, "alttext"));
  std::string_view t = alt;
  trim_ascii(t);
  if (!t.empty()) return std::string(t);
  const std::string dm = html_decode_entities(html_attr(attrs, "data-mw"));
  if (const size_t k = dm.find("\"extsrc\":\""); k != std::string::npos) {
    size_t e = k + 10;
    while (e < dm.size() && dm[e] != '"') e += dm[e] == '\\' ? 2 : 1;
    std::string tex = json_unescape(std::string_view(dm).substr(k + 10, e - k - 10));
    std::string_view u = tex;
    trim_ascii(u);
    return std::string(u);
  }
  // Presentation MathML alone (JATS articles, MathML pages): converted.
  if (find_ci(inner, "<m", 0) != std::string_view::npos) return mathml_to_tex(inner);
  return {};
}

// React streaming SSR (Next.js) sends the page as `<div hidden id="S:0">`
// segments that a script moves into their `<template id="B:0">` slots;
// without the script they are the page, so they stay.
bool is_react_stream_segment(std::string_view attrs) {
  const std::string id = html_attr(attrs, "id");
  if (id.size() < 3 || id[0] != 'S' || id[1] != ':') return false;
  return std::all_of(id.begin() + 2, id.end(),
                     [](char c) { return c >= '0' && c <= '9'; });
}

// Hidden, aria-hidden, display:none, (nearly) transparent or
// screen-reader-only: not shown by a browser either, dropped in both modes.
bool is_hidden(std::string_view attrs) {
  if (html_has_attr(attrs, "hidden") && !is_react_stream_segment(attrs))
    return true;
  if (ascii_lower(html_attr(attrs, "aria-hidden")) == "true") return true;
  std::string style = ascii_lower(html_attr(attrs, "style"));
  style.erase(std::remove(style.begin(), style.end(), ' '), style.end());
  if (style.find("display:none") != std::string::npos) return true;
  // opacity:0, opacity:0.001, …: under 1 %, an invisible placeholder.
  for (size_t k = style.find("opacity:"); k != std::string::npos;
       k = style.find("opacity:", k + 8)) {
    if (k > 0 && style[k - 1] != ';') continue;  // fill-opacity, …
    std::string_view v = std::string_view(style).substr(k + 8);
    if (v.starts_with("0.00") || v.starts_with(".00") || v == "0" ||
        v.starts_with("0;") || v.starts_with("0!"))
      return true;
  }
  bool hidden = false;
  for_each_class(attrs, [&](std::string_view tok) {
    // WordPress.org's Glossary plugin expands definitions on hover.
    hidden = tok == "hidden" || tok == "glossary-item-hidden-content" ||
             tok.find("skip-link") != tok.npos || screen_reader_class(tok);
    return hidden;
  });
  return hidden;
}

// What a chrome element is ("navigation", "sidebar", …), from its tag,
// ARIA role or class tokens; empty for content.
std::string_view chrome_role(std::string_view tag, std::string_view attrs) {
  for (const ChromeClass& c : kChromeTags)
    if (tag == c.token) return c.role;
  const std::string role = ascii_lower(html_attr(attrs, "role"));
  for (const ChromeClass& c : kChromeRoles)
    if (role == c.token) return c.role;
  std::string_view found;
  for_each_class(attrs, [&](std::string_view tok) {
    for (const ChromeClass& c : kChromeClasses)
      if (tok == c.token) found = c.role;
    for (const ChromeClass& c : kChromeClassParts)
      if (found.empty() && tok.find(c.token) != std::string_view::npos)
        found = c.role;
    return !found.empty();
  });
  return found;
}

size_t find_ci(std::string_view hay, std::string_view needle, size_t from);

// ---- Related content ("Related Links", "You May Also Like") -------------

// Class / id parts of related-content boxes and the widgets that fill them.
constexpr std::array<std::string_view, 9> kRelatedParts = {
    "related",      "recommended", "also-like", "alsolike", "read-next",
    "more-stories", "morestories", "outbrain",  "taboola"};

// How such a box is titled (lower case; a heading starting with one).
constexpr std::array<std::string_view, 18> kRelatedHeadings = {
    "related",
    "you may also like",
    "you might also like",
    "you may also enjoy",
    "you might also enjoy",
    "you may be interested",
    "you might be interested",
    "more from",
    "more stories",
    "more like this",
    "more on this",
    "read next",
    "what to read next",
    "read more",
    "up next",
    "recommended",
    "recommendations",
    "suggested"};

// Tags a related-content box comes in.
constexpr std::array<std::string_view, 6> kRelatedTags = {
    "div", "section", "aside", "nav", "ul", "ol"};

}  // namespace

// Share of the visible text of `html` that is inside links (0..1, 0 for no
// text); scripts, styles and comments do not count.
double html_link_share(std::string_view html) {
  size_t total = 0, linked = 0;
  int in_a = 0;
  size_t i = 0;
  while (i < html.size()) {
    const char c = html[i];
    if (c != '<') {
      if (!std::isspace(static_cast<unsigned char>(c))) {
        ++total;
        if (in_a > 0) ++linked;
      }
      ++i;
      continue;
    }
    if (html.compare(i, 4, "<!--") == 0) {
      const size_t e = html.find("-->", i + 4);
      i = e == std::string_view::npos ? html.size() : e + 3;
      continue;
    }
    size_t n = i + 1;
    const bool close = n < html.size() && html[n] == '/';
    if (close) ++n;
    size_t ne = n;
    while (ne < html.size() &&
           std::isalnum(static_cast<unsigned char>(html[ne])))
      ++ne;
    const std::string name = ascii_lower(html.substr(n, ne - n));
    if (name.empty()) {  // a lone '<' is text
      ++total;
      if (in_a > 0) ++linked;
      ++i;
      continue;
    }
    const size_t gt = tag_end(html, i);
    if (gt == std::string_view::npos) break;
    i = gt + 1;
    if (name == "a") in_a = close ? std::max(0, in_a - 1) : in_a + 1;
    if (!close && (name == "script" || name == "style")) {
      const size_t e = find_ci(html, "</" + name, i);
      i = e == std::string_view::npos ? html.size() : e;
    }
  }
  return total == 0 ? 0.0 : static_cast<double>(linked) / total;
}

namespace {

// The text of a heading (h1–h6) the element starting at `from` opens with
// (only tags and blanks before it), else empty.
std::string leading_heading(std::string_view html, size_t from) {
  const size_t limit = std::min(html.size(), from + 1500);
  size_t i = from;
  while (i < limit) {
    const char c = html[i];
    if (std::isspace(static_cast<unsigned char>(c))) {
      ++i;
      continue;
    }
    if (c != '<') return {};
    if (html.compare(i, 4, "<!--") == 0) {
      const size_t e = html.find("-->", i + 4);
      if (e == std::string_view::npos) return {};
      i = e + 3;
      continue;
    }
    const size_t gt = tag_end(html, i);
    if (gt == std::string_view::npos) return {};
    if (i + 2 < html.size() && (html[i + 1] == 'h' || html[i + 1] == 'H') &&
        html[i + 2] >= '1' && html[i + 2] <= '6' &&
        (i + 3 >= html.size() || !std::isalnum(static_cast<unsigned char>(
                                     html[i + 3])))) {
      const std::string name = "h" + std::string(1, html[i + 2]);
      const size_t end = html_element_end(html, gt + 1, name);
      size_t close = html.rfind('<', end - 1);
      if (close == std::string_view::npos || close < gt + 1) close = end;
      return html_to_plain(html.substr(gt + 1, close - gt - 1));
    }
    i = gt + 1;
  }
  return {};
}

bool related_heading(std::string heading) {
  heading = ascii_lower(heading);
  std::string_view h = heading;
  trim_ascii(h);
  if (starts_with(h, "related work")) return false;  // a paper's section
  for (std::string_view p : kRelatedHeadings)
    if (starts_with(h, p) &&
        (h.size() == p.size() ||
         !std::isalnum(static_cast<unsigned char>(h[p.size()]))))
      return true;
  return false;
}

}  // namespace

// Whether the element `tag` (attributes `attrs`, content from `open`) is a
// box of links to other pages: its classes / id or its heading say so, and
// most of its text is links.
bool is_related_block(std::string_view html, size_t open,
                      std::string_view tag, std::string_view attrs) {
  if (!one_of(tag, kRelatedTags)) return false;
  bool named = false;
  auto check = [&](std::string_view tok) {
    // WordPress marks posts by their tags: "tag-related" is not a box.
    if (starts_with(tok, "tag-") || starts_with(tok, "category-"))
      return false;
    for (std::string_view p : kRelatedParts)
      if (tok.find(p) != std::string_view::npos) named = true;
    return named;
  };
  for_each_class(attrs, check);
  if (!named) check(ascii_lower(html_attr(attrs, "id")));
  if (!named && !related_heading(leading_heading(html, open))) return false;
  const size_t end = html_element_end(html, open, tag);
  return html_link_share(html.substr(open, end - open)) >= 0.5;
}

namespace {

// role=presentation, or a table that holds another table (old-school page
// grids), or a lone big cell.
bool is_layout_table(std::string_view html, size_t after_open,
                     std::string_view attrs) {
  if (!table_float_side(attrs).empty()) return false;
  bool infobox = false;
  for_each_class(attrs, [&](std::string_view tok) {
    infobox = tok == "infobox";
    return infobox;
  });
  if (infobox) return false;
  if (ascii_lower(html_attr(attrs, "role")) == "presentation") return true;
  size_t end = html_element_end(html, after_open, "table");
  std::string_view inner = html.substr(after_open, end - after_open);
  // A spanning cell is explicit table structure, including in a single-row
  // table. Ignore cells of nested tables when classifying the outer table.
  int depth = 0;
  for (size_t p = 0; (p = inner.find('<', p)) != std::string_view::npos;) {
    const size_t e = tag_end(inner, p);
    if (e == std::string_view::npos) break;
    const bool closing = p + 1 < inner.size() && inner[p + 1] == '/';
    const size_t at = p + (closing ? 2 : 1);
    const std::string tag = tag_name(inner.substr(at, e - at));
    if (tag == "table") {
      if (closing) { if (depth > 0) --depth; }
      else ++depth;
    } else if (depth == 0 && !closing && (tag == "td" || tag == "th")) {
      std::string_view cell_attrs = inner.substr(at + tag.size(), e - at - tag.size());
      if (html_has_attr(cell_attrs, "colspan") || html_has_attr(cell_attrs, "rowspan"))
        return false;
    }
    p = e + 1;
  }
  if (find_ci(inner, "<table", 0) != std::string_view::npos) return true;
  // A single row: a frame around content, not data.
  size_t rows = 0;
  for (size_t p = 0; (p = find_ci(inner, "<tr", p)) != std::string_view::npos;
       p += 3)
    if (p + 3 < inner.size() && !std::isalnum(static_cast<unsigned char>(inner[p + 3])))
      ++rows;
  return rows <= 1;
}

size_t find_ci(std::string_view hay, std::string_view needle, size_t from) {
  for (size_t i = from; i + needle.size() <= hay.size(); ++i)
    if (starts_with_ci(hay.substr(i), needle)) return i;
  return std::string_view::npos;
}

}  // namespace

namespace {

std::optional<std::string_view> find_attr(std::string_view attrs,
                                          std::string_view name) {
  size_t i = 0;
  while (i < attrs.size()) {
    while (i < attrs.size() && (is_space(attrs[i]) || attrs[i] == '/')) ++i;
    size_t n0 = i;
    while (i < attrs.size() && !is_space(attrs[i]) && attrs[i] != '=' &&
           attrs[i] != '>' && attrs[i] != '/')
      ++i;
    std::string_view key = attrs.substr(n0, i - n0);
    while (i < attrs.size() && is_space(attrs[i])) ++i;
    std::string_view value;
    if (i < attrs.size() && attrs[i] == '=') {
      ++i;
      while (i < attrs.size() && is_space(attrs[i])) ++i;
      if (i < attrs.size() && (attrs[i] == '"' || attrs[i] == '\'')) {
        char q = attrs[i++];
        size_t v0 = i;
        while (i < attrs.size() && attrs[i] != q) ++i;
        value = attrs.substr(v0, i - v0);
        if (i < attrs.size()) ++i;
      } else {
        size_t v0 = i;
        while (i < attrs.size() && !is_space(attrs[i]) && attrs[i] != '>') ++i;
        value = attrs.substr(v0, i - v0);
      }
    }
    if (key.empty()) {
      if (i < attrs.size()) ++i;
      continue;
    }
    if (key.size() == name.size() && starts_with_ci(key, name)) return value;
  }
  return std::nullopt;
}

}  // namespace

std::string html_attr(std::string_view attrs, std::string_view name) {
  auto v = find_attr(attrs, name);
  return v ? html_decode_entities(*v) : std::string{};
}

size_t html_tag_end(std::string_view html, size_t lt) {
  return tag_end(html, lt);
}

bool html_has_attr(std::string_view attrs, std::string_view name) {
  return find_attr(attrs, name).has_value();
}

std::string html_srcset_pick(std::string_view set) {
  // Candidates: "url [descriptor]" separated by commas. A URL runs to the
  // next whitespace (it may contain commas itself); a trailing ',' ends
  // a candidate without a descriptor.
  constexpr float kMaxW = 1600.f;  // enough for a wide column on HiDPI
  std::string best_w, small_w, best_x;
  float best_wv = 0.f, small_wv = 0.f, best_xv = 0.f;
  size_t i = 0;
  while (i < set.size()) {
    while (i < set.size() && (is_space(set[i]) || set[i] == ',')) ++i;
    size_t u = i;
    while (i < set.size() && !is_space(set[i])) ++i;
    std::string url(set.substr(u, i - u));
    bool ended = false;
    if (!url.empty() && url.back() == ',') {
      url.pop_back();
      ended = true;
    }
    std::string desc;
    if (!ended) {
      size_t d = i;
      while (i < set.size() && set[i] != ',') ++i;
      std::string_view dv = set.substr(d, i - d);
      trim_ascii(dv);
      desc = std::string(dv);
    }
    if (url.empty() || starts_with(url, "data:")) continue;
    const float v = desc.empty() ? 1.f : static_cast<float>(std::atof(desc.c_str()));
    if (!desc.empty() && (desc.back() == 'w' || desc.back() == 'W')) {
      if (v <= kMaxW && v > best_wv) { best_wv = v; best_w = url; }
      if (v > kMaxW && (small_w.empty() || v < small_wv)) { small_wv = v; small_w = url; }
    } else if (v > 0.f && v <= 2.f && v > best_xv) {
      best_xv = v;
      best_x = url;
    }
  }
  if (!best_w.empty()) return best_w;
  if (!small_w.empty()) return small_w;
  return best_x;
}

std::string html_img_src(std::string_view attrs) {
  // srcset (or a lazy data-srcset) offers larger versions than src, which
  // is often a small fallback: prefer its pick.
  for (std::string_view a : {"srcset", "data-srcset"}) {
    std::string v = html_srcset_pick(html_attr(attrs, a));
    if (!v.empty()) return v;
  }
  std::string src = html_attr(attrs, "src");
  if (!src.empty() && !starts_with(src, "data:")) return src;
  // Lazy loading: a placeholder (or nothing) in src, the image elsewhere.
  for (std::string_view a : {"data-src", "data-lazy-src", "data-original"}) {
    std::string v = html_attr(attrs, a);
    if (!v.empty() && !starts_with(v, "data:")) return v;
  }
  return src;
}

size_t html_element_end(std::string_view html, size_t after_open,
                        std::string_view tag) {
  if (tag == "script" || tag == "style") {
    // Raw text: "a<b" in a script is not a tag.
    size_t c = find_ci(html, "</" + std::string(tag), after_open);
    size_t e = c == std::string_view::npos ? c : tag_end(html, c);
    return e == std::string_view::npos ? html.size() : e + 1;
  }
  int depth = 1;
  size_t i = after_open;
  while (i < html.size()) {
    size_t lt = html.find('<', i);
    if (lt == std::string_view::npos) break;
    // Comments are no tags: a stray quote in one (slashdot.org's
    // `<!-- //x/index2.pl" -->`) would make tag_end run on to the next
    // quote and skip the closing tag.
    if (html.compare(lt, 4, "<!--") == 0) {
      size_t c = html.find("-->", lt + 4);
      if (c == std::string_view::npos) break;
      i = c + 3;
      continue;
    }
    const bool closing = lt + 1 < html.size() && html[lt + 1] == '/';
    const size_t at = lt + 1 + (closing ? 1 : 0);
    // "a < b" in text, "<!DOCTYPE", "<?xml": no element tag.
    if (at >= html.size() ||
        !std::isalpha(static_cast<unsigned char>(html[at]))) {
      i = lt + 1;
      continue;
    }
    size_t e = tag_end(html, lt);
    if (e == std::string_view::npos) break;
    const std::string name = tag_name(html.substr(at));
    // Script / style bodies are raw text ("</div>" in a JS string).
    if (!closing && (name == "script" || name == "style") &&
        !ends_self_closed(html.substr(lt, e - lt))) {
      i = html_element_end(html, e + 1, name);
      continue;
    }
    if (name == tag) {
      const bool self_close = ends_self_closed(html.substr(lt, e - lt));
      if (closing) {
        if (--depth == 0) return e + 1;
      } else if (!self_close) {
        ++depth;
      }
    }
    i = e + 1;
  }
  return html.size();
}

bool html_has_class(std::string_view attrs, std::string_view cls) {
  const std::string v = html_attr(attrs, "class");
  std::string_view s = v;
  size_t i = 0;
  while (i < s.size()) {
    while (i < s.size() && std::isspace(static_cast<unsigned char>(s[i]))) ++i;
    size_t e = i;
    while (e < s.size() && !std::isspace(static_cast<unsigned char>(s[e]))) ++e;
    if (s.substr(i, e - i) == cls) return true;
    i = e;
  }
  return false;
}

std::string ddg_direct_url(std::string href) {
  const auto url = parse_http_url(href);
  if (!url) return href;
  const std::string host = ascii_lower(url->host);
  if (host != "duckduckgo.com" && !ends_with(host, ".duckduckgo.com"))
    return href;
  const std::string_view target = url->target;
  const size_t qmark = target.find('?');
  const std::string_view path = target.substr(0, qmark);
  if (path != "/l" && path != "/l/") return href;
  if (qmark == std::string_view::npos) return href;
  const std::string_view query = target.substr(qmark + 1);
  std::optional<std::string_view> uddg;
  for (size_t i = 0; i < query.size();) {
    size_t amp = query.find('&', i);
    if (amp == std::string_view::npos) amp = query.size();
    const std::string_view kv = query.substr(i, amp - i);
    const size_t eq = kv.find('=');
    const std::string_view key =
        eq == std::string_view::npos ? kv : kv.substr(0, eq);
    if (key == "uddg") {
      uddg = eq == std::string_view::npos ? std::string_view{}
                                          : kv.substr(eq + 1);
      break;
    }
    i = amp < query.size() ? amp + 1 : query.size();
  }
  if (!uddg || uddg->empty()) return href;
  // The value is the destination percent-encoded once. A second decode
  // only applies when the first result is not itself an http(s) URL, so a
  // real %20 / %2F in the destination stays encoded.
  std::string dest = percent_decode(*uddg);
  if (!parse_http_url(dest)) {
    const std::string again = percent_decode(dest);
    if (again == dest || !parse_http_url(again)) return href;
    dest = again;
  }
  return dest;
}

std::string resolve_url(std::string_view base, std::string_view href) {
  std::string_view h = href;
  trim_ascii(h);
  if (h.empty() || base.empty()) return std::string(h);
  // Has a scheme ("https:", "mailto:", "gemini:")?
  size_t colon = h.find(':');
  if (colon != std::string_view::npos &&
      h.find_first_of("/?#") > colon && colon > 0)
    return std::string(h);
  size_t scheme_end = base.find("://");
  if (scheme_end == std::string_view::npos) return std::string(h);
  if (starts_with(h, "//"))
    return std::string(base.substr(0, scheme_end + 1)) + std::string(h);
  size_t host_end = base.find_first_of("/?#", scheme_end + 3);
  std::string_view origin = base.substr(0, host_end);
  if (h[0] == '/') return std::string(origin) + std::string(h);
  std::string_view no_frag = base.substr(0, base.find('#'));
  if (h[0] == '#') return std::string(no_frag) + std::string(h);
  std::string_view no_query = no_frag.substr(0, no_frag.find('?'));
  if (h[0] == '?') return std::string(no_query) + std::string(h);
  // Relative path: directory of the base path, then fold "./" and "../".
  std::string dir = host_end == std::string_view::npos
                        ? "/"
                        : std::string(no_query.substr(host_end));
  dir.erase(dir.rfind('/') + 1);
  std::string path = dir + std::string(h);
  std::vector<std::string> segs;
  size_t p = 1;
  while (p <= path.size()) {
    size_t e = path.find('/', p);
    if (e == std::string::npos) e = path.size();
    std::string seg = path.substr(p, e - p);
    if (seg == "..") {
      if (!segs.empty()) segs.pop_back();
      if (e == path.size()) segs.emplace_back();
    } else if (seg != "." || e == path.size()) {
      segs.push_back(seg == "." ? std::string{} : seg);
    }
    p = e + 1;
  }
  std::string out(origin);
  for (const auto& s : segs) out += "/" + s;
  return out;
}

std::string html_to_plain(std::string_view html) {
  std::string raw;
  for (size_t i = 0; i < html.size(); ++i) {
    const bool tag = html[i] == '<' && i + 1 < html.size() &&
                     (std::isalpha(static_cast<unsigned char>(html[i + 1])) ||
                      html[i + 1] == '/' || html[i + 1] == '!');
    if (!tag) {
      raw.push_back(html[i]);
      continue;
    }
    size_t e = tag_end(html, i);
    if (e == std::string_view::npos) break;
    // Inline tags join words ("<b>x</b>y"); block tags separate them.
    std::string name = tag_name(html.substr(i + 1 + (html[i + 1] == '/')));
    if (name == "br" || name == "li" || name == "td" || name == "th" ||
        name == "tr" || (name.size() == 2 && name[0] == 'h') ||
        one_of(name, kBlockTags))
      raw.push_back(' ');
    i = e;
  }
  std::string s = html_decode_entities(raw);
  std::string out;
  bool space = false;
  for (char c : s) {
    if (is_space(c)) {
      space = !out.empty();
      continue;
    }
    if (space) out.push_back(' ');
    space = false;
    out.push_back(c);
  }
  return out;
}

namespace {

NodeId append_chrome(Document& doc, NodeId parent, std::string role,
                     std::string_view html, const HtmlOptions& opt,
                     bool root_is_chrome) {
  NodeId c = doc.create(NodeKind::Chrome, parent);
  doc.get(c).summary = std::move(role);
  append_blocks(doc, c, html, opt, root_is_chrome);
  const std::vector<NodeId> inner = doc.get(c).children;
  if (inner.size() > 1 ||
      (inner.size() == 1 && doc.get(inner[0]).kind != NodeKind::Chrome))
    return c;
  // Nothing readable inside: unhook it again (the arena keeps the node). A
  // lone inner region (<header><nav>) takes its place, with its own role.
  auto& kids = doc.get(parent).children;
  auto it = std::find(kids.begin(), kids.end(), c);
  if (inner.empty()) {
    kids.erase(it);
  } else {
    *it = inner[0];
    doc.get(inner[0]).parent = parent;
    doc.get(c).children.clear();
  }
  doc.get(c).parent = INVALID_NODE;
  return inner.empty() ? INVALID_NODE : inner[0];
}

void append_blocks(Document& doc, NodeId parent, std::string_view html,
                   const HtmlOptions& opt, bool root_is_chrome) {
  Builder b(doc, parent, opt);
  size_t i = 0;
  size_t text_start = 0;
  const char* headline_close = nullptr;
  auto flush_text = [&](size_t end) {
    if (end > text_start) b.text(html.substr(text_start, end - text_start));
  };
  while (i < html.size()) {
    if (html[i] != '<') {
      ++i;
      continue;
    }
    std::string_view rest = html.substr(i);
    if (starts_with(rest, "<!--")) {
      flush_text(i);
      size_t e = html.find("-->", i + 4);
      i = e == std::string_view::npos ? html.size() : e + 3;
      text_start = i;
      continue;
    }
    if (starts_with(rest, "<![CDATA[")) {
      flush_text(i);
      size_t e = html.find("]]>", i + 9);
      size_t end = e == std::string_view::npos ? html.size() : e;
      b.text(html.substr(i + 9, end - i - 9));
      i = e == std::string_view::npos ? html.size() : e + 3;
      text_start = i;
      continue;
    }
    const bool closing = rest.size() > 1 && rest[1] == '/';
    const size_t name_at = closing ? 2 : 1;
    const bool tagish =
        rest.size() > name_at &&
        (std::isalpha(static_cast<unsigned char>(rest[name_at])) ||
         (!closing && (rest[1] == '!' || rest[1] == '?')));
    if (!tagish) {  // a literal '<' in text
      ++i;
      continue;
    }
    size_t e = tag_end(html, i);
    if (e == std::string_view::npos) break;
    flush_text(i);
    text_start = e + 1;
    if (rest[1] == '!' || rest[1] == '?') {  // doctype / processing instruction
      i = e + 1;
      continue;
    }
    std::string_view inside = html.substr(i + name_at, e - i - name_at);
    std::string name = tag_name(inside);
    const char* lt = html.data() + i;
    const HtmlPageTag* page_tag = opt.page_tag ? opt.page_tag(lt) : nullptr;
    if (closing) {
      if (lt == headline_close) {
        b.close("a");
        headline_close = nullptr;
      }
      if (page_tag && !page_tag->name.empty()) name = page_tag->name;
      b.close(name);
      i = e + 1;
      continue;
    }
    std::string_view attrs = inside.substr(name.size());
    const bool self_close = ends_self_closed(attrs);
    // Site hints (site_hints.hpp) come before every heuristic. A drop also
    // covers void tags written <img …/>, which have no end tag to skip to.
    // The enclosing Chrome already represents this list's chrome role.
    // Parse the list itself while still classifying its descendants.
    const bool chrome_root = root_is_chrome && i == 0;
    bool hinted_content = false;
    if (opt.hint && !chrome_root) {
      HtmlHint h = opt.hint(html.data() + i);
      const auto past = [&](const char* p) {
        return static_cast<size_t>(p - html.data());
      };
      // Bounds from the page's own tree; clipped to this fragment.
      const size_t end = h.end && h.end >= html.data() + e + 1
                             ? std::min(past(h.end), html.size())
                             : html.size();
      switch (h.kind) {
        case HtmlHint::Kind::None:
          break;
        case HtmlHint::Kind::Content:
          hinted_content = true;
          break;
        case HtmlHint::Kind::Drop:
          i = text_start = end;
          continue;
        case HtmlHint::Kind::Chrome: {
          const bool keep_list = list_tag(name);
          const size_t in = keep_list ? i : e + 1;
          const size_t in_end =
              !keep_list && h.inner_end
                  ? std::clamp(past(h.inner_end), in, end) : end;
          if (opt.chrome_nodes)
            b.chrome_region(h.role.empty() ? "page part" : h.role,
                            html.substr(in, in_end - in), opt, keep_list);
          i = text_start = end;
          continue;
        }
        case HtmlHint::Kind::Replace:
          if (b.replace_region(html.data() + i)) {
            i = text_start = end;
            continue;
          }
          break;
      }
    }
    if (!self_close) {
      // Math: <math> (MathML), MathJax's <script type="math/tex">, KaTeX and
      // Wikipedia's wrappers, which all carry the TeX source along.
      bool is_math = name == "math";
      bool display = ascii_lower(html_attr(attrs, "display")) == "block";
      if (name == "script") {
        const std::string type = ascii_lower(html_attr(attrs, "type"));
        is_math = starts_with(type, "math/tex");
        display = type.find("mode=display") != std::string::npos;
      } else if (!is_math && (name == "span" || name == "div")) {
        for_each_class(attrs, [&](std::string_view tok) {
          if (tok == "mwe-math-element" || tok == "katex" ||
              tok == "katex-display")
            is_math = true;
          if (tok == "mwe-math-element-block" || tok == "katex-display")
            display = true;
          return false;
        });
        if (!is_math && html_attr(attrs, "typeof").find("mw:Extension/math") !=
                            std::string::npos)
          is_math = true;
      }
      if (is_math) {
        const size_t end = html_element_end(html, e + 1, name);
        const std::string_view inner = html.substr(e + 1, end - e - 1);
        std::string tex =
            name == "script"
                ? html_decode_entities(inner.substr(0, inner.rfind("</")))
                : math_tex_source(attrs, inner);
        std::string_view t = tex;
        trim_ascii(t);
        if (!t.empty()) {
          b.math(std::string(t), display);
          i = end;
          text_start = i;
          continue;
        }
      }
    }
    if (one_of(name, kSkipTags) && !self_close) {
      size_t c = find_ci(html, "</" + name, e + 1);
      size_t ce = c == std::string_view::npos ? std::string_view::npos
                                              : tag_end(html, c);
      i = ce == std::string_view::npos ? html.size() : ce + 1;
      text_start = i;
      continue;
    }
    if (opt.drop_chrome && !chrome_root && !self_close &&
        !one_of(name, kVoidTags)) {
      std::string_view role = is_hidden(attrs) || hinted_content
                                  ? std::string_view{}
                                  : chrome_role(name, attrs);
      // An aside in the content is chrome only by its classes or role
      // (role=complementary is what every aside is).
      if (name == "aside" && opt.asides && !is_hidden(attrs)) {
        role = chrome_role("div", attrs);
        if (ascii_lower(html_attr(attrs, "role")) == "complementary")
          role = {};
      }
      // "Related Links", "You May Also Like": links to other pages.
      if ((role.empty() || role == "navigation" || role == "sidebar") &&
          !hinted_content && !is_hidden(attrs) &&
          is_related_block(html, e + 1, name, attrs))
        role = "related";
      // ASP.NET-style pages wrap all of <body> in one <form>.
      if (role == "form") {
        std::string_view in = html.substr(
            e + 1, html_element_end(html, e + 1, name) - e - 1);
        if (find_ci(in, "<main", 0) != std::string_view::npos ||
            find_ci(in, "<article", 0) != std::string_view::npos ||
            find_ci(in, "<h1", 0) != std::string_view::npos)
          role = {};
      }
      if (is_hidden(attrs) || !role.empty()) {
        const bool keep_list = list_tag(name);
        const size_t start = keep_list ? i : e + 1;
        i = html_element_end(html, e + 1, name);
        text_start = i;
        // Keep an icon-only link usable when its SVG or icon font is skipped.
        if (name == "span" && !html_has_attr(attrs, "hidden") &&
            ascii_lower(html_attr(attrs, "aria-hidden")) != "true") {
          for_each_class(attrs, [&](std::string_view token) {
            if (!screen_reader_class(token)) return false;
            b.note_link_label(html.substr(e + 1, i - e - 1));
            return true;
          });
        }
        // A block of chrome becomes a Chrome region (reader mode hides it);
        // hidden text and chrome inside running text are dropped.
        if (!role.empty() && opt.chrome_nodes &&
            (one_of(name, kBlockTags) || one_of(name, kRegionTags) ||
             std::any_of(kChromeTags.begin(), kChromeTags.end(),
                         [&](const ChromeClass& c) { return c.token == name; })))
          b.chrome_region(std::string(role), html.substr(start, i - start),
                          opt, keep_list);
        continue;
      }
    }
    // Sphinx and Zensical add a decorative pilcrow to heading links.
    // The heading or its enclosing section already supplies the target.
    if (opt.drop_chrome && !hinted_content && !self_close && name == "a" &&
        html_has_class(attrs, "headerlink") &&
        !html_has_attr(attrs, "id") && !html_has_attr(attrs, "name") &&
        starts_with(html_attr(attrs, "href"), "#")) {
      const size_t end = html_element_end(html, e + 1, name);
      const auto inner = html.substr(e + 1, end - e - 1);
      const size_t close = inner.rfind("</");
      if (close != std::string_view::npos &&
          html_to_plain(inner.substr(0, close)) == "¶") {
        i = text_start = end;
        continue;
      }
    }
    if (opt.drop_chrome && name == "table" && !self_close &&
        is_layout_table(html, e + 1, attrs)) {
      b.open_layout_table();
      i = e + 1;
      continue;
    }
    if (page_tag && !page_tag->name.empty()) name = page_tag->name;
    b.open(name, attrs);
    if (!headline_close && page_tag && page_tag->close &&
        page_tag->close < html.data() + html.size()) {
      b.open_link(page_tag->href);
      headline_close = page_tag->close;
    }
    if (self_close && !one_of(name, kVoidTags)) b.close(name);
    i = e + 1;
  }
  flush_text(html.size());
  b.finish();
}

}  // namespace

NodeId html_append_chrome(Document& doc, NodeId parent, std::string role,
                          std::string_view html, const HtmlOptions& opt) {
  return append_chrome(doc, parent, std::move(role), html, opt, false);
}

void html_append_blocks(Document& doc, NodeId parent, std::string_view html,
                        const HtmlOptions& opt) {
  append_blocks(doc, parent, html, opt, false);
}

}  // namespace xanatoo
