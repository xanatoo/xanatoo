// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

#include "xanatoo/editor.hpp"
#include "xanatoo/types.hpp"

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace xanatoo {

// Addresses of passages, see docs/PASSAGES.md:
//   base//selector//selector#selector
// `//` cuts (the passage is shown as a document of its own), `#` points (the
// whole thing, with the passage marked).

enum class SelectorKind : uint8_t {
  Id, Path, Text, Rect, At,
  SourceRaw, SourceXml,  // payload-free document-view pipes
  Gallery,  // payload-free: the images of what the pipes before it show
  Item,     // item:N (1-based) of a gallery, after `//gallery`
  Line,     // line:N or line:N-M (1-based) of a text / source file
};

inline bool is_source_pipe(SelectorKind kind) {
  return kind == SelectorKind::SourceRaw ||
         kind == SelectorKind::SourceXml;
}

struct Selector {
  SelectorKind kind = SelectorKind::Id;
  // Decoded payload. Text stays percent-encoded: its grammar splits on ','
  // and '-' first, so an escaped comma must survive until then.
  std::string value;

  bool operator==(const Selector& o) const {
    return kind == o.kind && value == o.value;
  }
};

struct Locator {
  std::string base;  // the only part buffers, caches and fetches ever see
  std::vector<Selector> pipes;
  std::optional<Selector> point;

  bool has_selectors() const { return !pipes.empty() || point.has_value(); }
};

// Never fails: without selectors the whole input is the base. Only known
// selector names or source-raw/source-xml/gallery at the end
// are taken;
// thumtoo pipes
// (`//page:12`) and any other `//` stay in the base.
Locator parse_locator(std::string_view address);
std::string format_locator(const Locator& loc);

// One step towards the whole document: drops the point, else the last pipe
// becomes the point (the context of a cut, the cut still marked). A view
// pipe (source-*) is dropped; so is a gallery, with its `#item:` point, and
// what it was the gallery of becomes the point.
// False without selectors.
bool locator_up(Locator& loc);

enum class Resolve : uint8_t { Exact, Lost };

// Node named by an Id or Path selector, searched below `within`
// (INVALID_NODE = the whole document). A heading stands for its section.
Resolve resolve_node(const Document& doc, NodeId within, const Selector& sel,
                     NodeId& out);

// The selector that names `node`: its label or heading, else a child-index
// path.
Selector node_selector(const Document& doc, NodeId node);

// From the first to the last character of the text below `node`.
Selection node_range(const Document& doc, NodeId node);

// The blocks a view can be cut to around `node`, innermost first: the block
// itself and each enclosing one below the root. A heading stands for its
// section; lists, columns, table rows / cells and a Thread's title are
// skipped (their item, the table, the thread are the blocks).
std::vector<NodeId> cut_blocks(const Document& doc, NodeId node);
// What a block is called in menus ("Article", "Section", "Paragraph", …).
std::string_view block_kind_name(NodeKind kind);
// Its title: the heading's text, else the start of its text; at most
// `max_chars` characters (with "…").
std::string block_title(const Document& doc, NodeId node,
                        size_t max_chars = 40);

// Text selectors, grammar of the web's text fragments, parts percent-encoded:
//   [prefix-,]start[,end][,-suffix]   a range
//   prefix-,,-suffix                  a point between two contexts
// Matching collapses whitespace and ignores ASCII case.
struct TextQuote {
  std::string prefix, start, end, suffix;  // decoded
};
std::optional<TextQuote> parse_text_quote(std::string_view value);
std::string format_text_quote(const TextQuote& q);

// Range (or empty selection for a point) a Text selector names below
// `within` (INVALID_NODE = the whole document); the first match wins.
Resolve resolve_text(const Document& doc, NodeId within, const Selector& sel,
                     Selection& out);

// Lines, as a plain text or source file is written (serialize_plain_text):
// the text blocks in document order, each ending in a line break, one
// empty line between two blocks. `line:N` is line N, `line:N-M` lines N to
// M (clamped to the last line); the range runs from the line's first
// character to its last, so a line selector also marks. Lost when N is past
// the end or the range is not below `within` (INVALID_NODE = anywhere).
// Numbers count the whole document, also inside a cut.
Resolve resolve_line(const Document& doc, NodeId within, const Selector& sel,
                     Selection& out);
// The 1-based line the caret is on, counted as above; 0 when it is in no
// text block.
size_t line_number(const Document& doc, const Caret& caret);
Selector line_selector(size_t first, size_t last = 0);
// The text blocks in document order with the 1-based line each starts on,
// counted as above.
struct TextBlockLine {
  NodeId node = INVALID_NODE;
  size_t first_line = 0;
};
std::vector<TextBlockLine> text_block_lines(const Document& doc);

// Text selector for `sel` (empty: a point at its caret), with as much
// context as it takes to be unique below `within`.
Selector text_selector(const Document& doc, NodeId within,
                       const Selection& sel);

}  // namespace xanatoo
