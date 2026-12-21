// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/editor.hpp"
#include "xanatoo/layout.hpp"
#include "xanatoo/table_grid.hpp"
#include "xanatoo/util.hpp"
#include <cctype>
#include <cmath>
#include <algorithm>
#include <limits>
#include <string>
#include <unordered_set>

namespace xanatoo {

static std::pair<uint32_t, size_t> decode_cp(const std::string& s, size_t byte_i) {
  if (byte_i >= s.size()) return {0, 0};
  unsigned char c = static_cast<unsigned char>(s[byte_i]);
  if (c < 0x80) return {c, 1};
  if ((c & 0xe0) == 0xc0 && byte_i + 1 < s.size())
    return {((c & 0x1f) << 6) | (s[byte_i + 1] & 0x3f), 2};
  if ((c & 0xf0) == 0xe0 && byte_i + 2 < s.size())
    return {((c & 0x0f) << 12) | ((s[byte_i + 1] & 0x3f) << 6) | (s[byte_i + 2] & 0x3f), 3};
  if ((c & 0xf8) == 0xf0 && byte_i + 3 < s.size())
    return {((c & 0x07) << 18) | ((s[byte_i + 1] & 0x3f) << 12) |
            ((s[byte_i + 2] & 0x3f) << 6) | (s[byte_i + 3] & 0x3f), 4};
  return {c, 1};
}

static size_t utf8_char_count(const std::string& s) {
  size_t n = 0, i = 0;
  while (i < s.size()) {
    auto [cp, len] = decode_cp(s, i);
    (void)cp;
    if (len == 0) break;
    i += len;
    ++n;
  }
  return n;
}

static size_t utf8_byte_offset(const std::string& s, size_t char_index) {
  size_t i = 0, n = 0;
  while (i < s.size() && n < char_index) {
    auto [cp, len] = decode_cp(s, i);
    (void)cp;
    if (len == 0) break;
    i += len;
    ++n;
  }
  return i;
}

struct CaretKey {
  size_t node_ord = 0;
  size_t span = 0;
  size_t ch = 0;
};

static bool key_less(const CaretKey& a, const CaretKey& b) {
  if (a.node_ord != b.node_ord) return a.node_ord < b.node_ord;
  if (a.span != b.span) return a.span < b.span;
  return a.ch < b.ch;
}

static int key_cmp(const CaretKey& a, const CaretKey& b) {
  if (key_less(a, b)) return -1;
  if (key_less(b, a)) return 1;
  return 0;
}

// ---- Selection helpers ----

namespace {

// Child indices from doc.root down to the text node `id` (document order is
// a pre-order walk). False when `id` is not a text node reachable from the
// root, or a parent link does not match the children lists: the caller then
// falls back to one walk of the whole document.
bool tree_path(const Document& doc, NodeId id, std::vector<size_t>& out) {
  out.clear();
  if (doc.root == INVALID_NODE || id == INVALID_NODE) return false;
  const Node& leaf = doc.get(id);
  if (leaf.id != id || !is_text_node_kind(leaf.kind)) return false;
  NodeId cur = id;
  while (cur != doc.root) {
    const Node& n = doc.get(cur);
    if (n.id != cur || n.parent == INVALID_NODE) return false;
    const Node& p = doc.get(n.parent);
    if (p.id != n.parent) return false;
    auto it = std::find(p.children.begin(), p.children.end(), cur);
    if (it == p.children.end()) return false;
    out.push_back(static_cast<size_t>(it - p.children.begin()));
    if (out.size() > doc.nodes.size()) return false;  // parent cycle
    cur = n.parent;
  }
  std::reverse(out.begin(), out.end());
  return true;
}

}  // namespace

int caret_cmp(const Document& doc, const Caret& a, const Caret& b) {
  // Fast path: compare the nodes' positions in the tree instead of listing
  // every text node of the document (hover tests compare carets against
  // each linked quote on every mouse move; long threads have thousands).
  if (a.node == b.node) {
    CaretKey ka{0, a.span_index, a.char_index};
    CaretKey kb{0, b.span_index, b.char_index};
    if (key_less(ka, kb)) return -1;
    if (key_less(kb, ka)) return 1;
    return 0;
  }
  std::vector<size_t> pa, pb;
  if (tree_path(doc, a.node, pa) && tree_path(doc, b.node, pb)) {
    // Pre-order: an ancestor precedes its descendants.
    return std::lexicographical_compare(pa.begin(), pa.end(), pb.begin(), pb.end())
               ? -1 : 1;
  }
  // A node outside the tree or a parent link that does not match the
  // children lists: place both nodes with one walk of the document.
  std::vector<NodeId> nodes;
  if (doc.root != INVALID_NODE) collect_text_nodes(doc, doc.root, nodes);
  auto ord = [&](NodeId id) {
    auto it = std::find(nodes.begin(), nodes.end(), id);
    return static_cast<size_t>(it - nodes.begin());
  };
  return key_cmp({ord(a.node), a.span_index, a.char_index},
                 {ord(b.node), b.span_index, b.char_index});
}

TextOrder text_order(const Document& doc) {
  std::vector<NodeId> nodes;
  if (doc.root != INVALID_NODE) collect_text_nodes(doc, doc.root, nodes);
  TextOrder o;
  o.count = static_cast<uint32_t>(nodes.size());
  o.ord.assign(static_cast<size_t>(doc.next_id), o.count);
  for (size_t i = 0; i < nodes.size(); ++i) {
    const auto id = static_cast<size_t>(nodes[i]);
    if (id >= o.ord.size()) o.ord.resize(id + 1, o.count);
    // A node listed twice (a corrupt tree) keeps its first place, as the
    // search in caret_cmp finds it.
    if (o.ord[id] == o.count) o.ord[id] = static_cast<uint32_t>(i);
  }
  return o;
}

int caret_cmp(const TextOrder& order, const Caret& a, const Caret& b) {
  return key_cmp({order.of(a.node), a.span_index, a.char_index},
                 {order.of(b.node), b.span_index, b.char_index});
}

bool caret_in(const TextOrder& order, const Selection& s, const Caret& c) {
  return caret_cmp(order, s.anchor, c) <= 0 && caret_cmp(order, c, s.focus) <= 0;
}

// ---- Hit testing ----

void index_glyphs(LayoutResult& layout) {
  const auto& gs = layout.glyphs;
  layout.glyphs_by_y.resize(gs.size());
  for (size_t i = 0; i < gs.size(); ++i)
    layout.glyphs_by_y[i] = static_cast<uint32_t>(i);
  // Mostly sorted already (text runs top to bottom); columns, asides and
  // floats interleave.
  std::stable_sort(layout.glyphs_by_y.begin(), layout.glyphs_by_y.end(),
                   [&](uint32_t a, uint32_t b) { return gs[a].y < gs[b].y; });
}

void glyphs_in_band(const LayoutResult& layout, float y0, float y1,
                    std::vector<uint32_t>& out) {
  out.clear();
  const auto& gs = layout.glyphs;
  const auto& idx = layout.glyphs_by_y;
  if (idx.size() != gs.size()) {
    for (size_t i = 0; i < gs.size(); ++i)
      if (gs[i].y >= y0 && gs[i].y <= y1) out.push_back(static_cast<uint32_t>(i));
    return;
  }
  auto lo = std::lower_bound(idx.begin(), idx.end(), y0,
                             [&](uint32_t i, float y) { return gs[i].y < y; });
  for (auto it = lo; it != idx.end() && gs[*it].y <= y1; ++it)
    out.push_back(*it);
  // Visit in layout order so ties resolve as a full scan would.
  std::sort(out.begin(), out.end());
}

std::optional<Caret> hit_test(const LayoutResult& layout,
                              float sx, float sy, float scroll_y) {
  if (layout.glyphs.empty()) return std::nullopt;

  // Prefer glyphs whose line band contains sy; fall back to nearest overall.
  // Baseline is g.y; after scroll, gy is viewport Y in content space.
  float best_on = std::numeric_limits<float>::max();
  float best_any = std::numeric_limits<float>::max();
  Caret best_on_c{};
  Caret best_any_c{};
  bool found_on = false, found_any = false;

  // Only lines near the pointer, so huge pages are not O(all glyphs) on
  // every motion event.
  std::vector<uint32_t> near;
  glyphs_in_band(layout, sy + scroll_y - 120.f, sy + scroll_y + 80.f, near);
  for (uint32_t i : near) {
    const auto& g = layout.glyphs[i];
    // Org TODO/tag decorations are laid out with node = INVALID_NODE — not
    // a valid caret target.
    if (g.node == INVALID_NODE) continue;
    float gy = g.y - scroll_y;
    float gx = g.x;
    float gw = g.advance > 0.f ? g.advance : 8.f;
    if (i + 1 < layout.glyphs.size() &&
        layout.glyphs[i + 1].node == g.node &&
        std::abs(layout.glyphs[i + 1].y - g.y) < 0.5f) {
      gw = layout.glyphs[i + 1].x - g.x;
      if (gw < 1.f) gw = g.advance > 0.f ? g.advance : 8.f;
    }
    float mid = g.caret_only ? gx : gx + gw * 0.5f;
    size_t ch = g.char_index + (!g.caret_only && sx >= mid ? 1 : 0);
    float dx = sx - mid;
    float cy = gy - 6.f;  // mid of typical body ink band
    float dy = sy - cy;
    float d = dx * dx + dy * dy * 4.f;

    if (d < best_any) {
      best_any = d;
      best_any_c = Caret{g.node, g.span_index, ch};
      found_any = true;
    }
    const bool on_line = (sy >= gy - 18.f && sy <= gy + 6.f);
    if (on_line && d < best_on) {
      best_on = d;
      best_on_c = Caret{g.node, g.span_index, ch};
      found_on = true;
    }
  }
  if (found_on) return best_on_c;
  if (found_any) return best_any_c;
  return std::nullopt;
}

std::optional<Caret> nearest_caret(const LayoutResult& layout, float x,
                                   float y) {
  std::optional<Caret> best;
  float best_dy = std::numeric_limits<float>::max();
  float best_dx = best_dy;
  for (const auto& g : layout.glyphs) {
    if (g.node == INVALID_NODE) continue;
    const float dy = std::abs(g.y - y);
    const float dx = std::abs(g.x - x);
    if (dy < best_dy || (dy == best_dy && dx < best_dx)) {
      best_dy = dy;
      best_dx = dx;
      best = Caret{g.node, g.span_index, g.char_index};
    }
  }
  return best;
}

CaretScreenPos caret_screen_pos(const LayoutResult& layout,
                                const Caret& caret,
                                float scroll_y,
                                float line_height) {
  CaretScreenPos pos;
  pos.height = line_height;

  // Char index of the glyph `pos` follows (when valid and not exact).
  size_t before_char = 0;
  for (size_t i = 0; i < layout.glyphs.size(); ++i) {
    const auto& g = layout.glyphs[i];
    if (g.node != caret.node || g.span_index != caret.span_index) continue;

    if (g.char_index == caret.char_index) {
      pos.x = g.x;
      pos.y = g.y - scroll_y;
      pos.valid = true;
      return pos;
    }
    if (g.char_index < caret.char_index) {
      before_char = g.char_index;
      float gw = g.advance > 0.f ? g.advance : 8.f;
      if (i + 1 < layout.glyphs.size() &&
          layout.glyphs[i + 1].node == g.node &&
          layout.glyphs[i + 1].span_index == g.span_index &&
          std::abs(layout.glyphs[i + 1].y - g.y) < 0.5f) {
        gw = layout.glyphs[i + 1].x - g.x;
      }
      pos.x = g.x + gw;
      pos.y = g.y - scroll_y;
      pos.valid = true;
    }
  }

  // A line of a partly materialised block (line-level virtualization): the
  // caret is on the last skipped line starting at or before it, unless a
  // materialised glyph lies between that line start and the caret.
  const SkippedLine* line = nullptr;
  for (const SkippedLine& l : layout.skipped_lines) {
    if (l.node != caret.node) continue;
    if (l.span_index > caret.span_index ||
        (l.span_index == caret.span_index && l.char_index > caret.char_index))
      continue;
    if (!line || l.span_index > line->span_index ||
        (l.span_index == line->span_index && l.char_index > line->char_index))
      line = &l;
  }
  if (line && (!pos.valid || (line->span_index == caret.span_index &&
                              line->char_index > before_char))) {
    pos.x = line->x;
    pos.y = line->y - scroll_y;
    pos.valid = true;
  }
  if (!pos.valid) {
    for (const auto& box : layout.boxes) {
      if (box.node == caret.node) {
        pos.x = box.x;
        pos.y = box.y + line_height * 0.75f - scroll_y;
        pos.valid = true;
        break;
      }
    }
  }
  return pos;
}

using GlyphKey = std::tuple<NodeId, size_t, size_t>;

static GlyphKey caret_key(const Caret& c) {
  return {c.node, c.span_index, c.char_index};
}

template<typename RangeAt>
static std::vector<SelRect> range_rects(const LayoutResult& layout,
                                       float scroll_y,
                                       const GlyphExtents& extents,
                                       RangeAt range_at) {
  std::vector<SelRect> rects;
  if (layout.glyphs.empty() || extents.empty()) return rects;
  auto extent_of = [&](const PositionedGlyph& g) {
    size_t i = static_cast<size_t>(g.font);
    return i < extents.size() ? extents[i] : extents[0];
  };

  // Group selected glyphs by baseline into runs
  struct Run {
    float x0, x1, y;
    float ascent, descent;
  };
  std::vector<Run> runs;
  Run cur{};
  const Selection* previous = nullptr;

  for (size_t i = 0; i < layout.glyphs.size(); ++i) {
    const auto& g = layout.glyphs[i];
    const Selection* range = range_at(GlyphKey{g.node, g.span_index,
                                               g.char_index});
    if (previous && (range != previous || std::abs(g.y - cur.y) >= 0.5f)) {
      runs.push_back(cur);
      previous = nullptr;
    }
    if (!range) continue;
    float gw = g.advance > 0.f ? g.advance : 8.f;
    if (i + 1 < layout.glyphs.size() &&
        layout.glyphs[i + 1].node == g.node &&
        std::abs(layout.glyphs[i + 1].y - g.y) < 0.5f) {
      gw = layout.glyphs[i + 1].x - g.x;
    }
    const GlyphExtent e = extent_of(g);
    if (!previous) {
      cur = {g.x, g.x + gw, g.y, e.ascent, e.descent};
      previous = range;
    } else {
      cur.x1 = g.x + gw;
      cur.ascent = std::max(cur.ascent, e.ascent);
      cur.descent = std::max(cur.descent, e.descent);
    }
  }
  if (previous) runs.push_back(cur);

  for (const auto& r : runs) {
    SelRect sr;
    sr.x = r.x0;
    sr.y = r.y - r.ascent - scroll_y;
    sr.w = std::max(2.f, r.x1 - r.x0);
    sr.h = r.ascent + r.descent;
    rects.push_back(sr);
  }
  return rects;
}

std::vector<SelRect> selection_rects(const LayoutResult& layout,
                                     const Selection& sel, float scroll_y,
                                     const GlyphExtents& extents) {
  if (sel.empty()) return {};
  const auto [a, b] = std::minmax({caret_key(sel.anchor), caret_key(sel.focus)});
  return range_rects(layout, scroll_y, extents, [&](const GlyphKey& key) {
    return key >= a && key < b ? &sel : nullptr;
  });
}

std::vector<SelRect> find_highlight_rects(const LayoutResult& layout,
                                          const std::vector<Selection>& hits,
                                          const Selection& current,
                                          float scroll_y,
                                          const GlyphExtents& extents) {
  if (hits.empty()) return {};
  // Node IDs can differ from document order. Look up each glyph by its
  // source position and keep adjacent matches in separate runs.
  std::vector<const Selection*> ordered;
  ordered.reserve(hits.size());
  for (const Selection& hit : hits)
    if (hit.anchor != current.anchor || hit.focus != current.focus)
      ordered.push_back(&hit);
  std::sort(ordered.begin(), ordered.end(), [](const auto* a, const auto* b) {
    return caret_key(a->anchor) < caret_key(b->anchor);
  });
  return range_rects(layout, scroll_y, extents,
                     [&](const GlyphKey& key) -> const Selection* {
    const auto it = std::upper_bound(
        ordered.begin(), ordered.end(), key,
        [](const GlyphKey& k, const Selection* hit) {
          return k < caret_key(hit->anchor);
        });
    if (it == ordered.begin()) return nullptr;
    const Selection* hit = *std::prev(it);
    return key < caret_key(hit->focus) ? hit : nullptr;
  });
}

// ---- Editing ----


void insert_styled(Document& doc, Caret& caret, const std::string& utf8,
                   InlineKind kind, const std::string& href) {
  if (caret.node == INVALID_NODE || utf8.empty()) return;
  Node& n = doc.get(caret.node);
  if (n.id != caret.node) return;
  if (n.spans.empty()) {
    InlineSpan s;
    s.kind = kind;
    s.text = utf8;
    s.href = href;
    n.spans.push_back(std::move(s));
    caret.span_index = 0;
    caret.char_index = utf8_char_count(utf8);
    return;
  }
  if (caret.span_index >= n.spans.size()) {
    caret.span_index = n.spans.size() - 1;
    caret.char_index = utf8_char_count(n.spans.back().text);
  }

  size_t si = caret.span_index;
  InlineSpan& cur = n.spans[si];
  size_t byte_off = utf8_byte_offset(cur.text, caret.char_index);
  std::string before = cur.text.substr(0, byte_off);
  std::string after = cur.text.substr(byte_off);

  InlineSpan mid;
  mid.kind = kind;
  mid.text = utf8;
  mid.href = href;

  // Rebuild: before | mid | after (drop empty before/after)
  std::vector<InlineSpan> rebuilt;
  for (size_t i = 0; i < si; ++i) rebuilt.push_back(std::move(n.spans[i]));
  if (!before.empty()) {
    InlineSpan b = cur;
    b.text = before;
    rebuilt.push_back(std::move(b));
  }
  size_t mid_index = rebuilt.size();
  rebuilt.push_back(std::move(mid));
  if (!after.empty()) {
    InlineSpan a = cur;
    a.text = after;
    a.href = (a.kind == InlineKind::Link) ? a.href : std::string{};
    rebuilt.push_back(std::move(a));
  }
  for (size_t i = si + 1; i < n.spans.size(); ++i)
    rebuilt.push_back(std::move(n.spans[i]));
  n.spans = std::move(rebuilt);
  caret.span_index = mid_index;
  caret.char_index = utf8_char_count(utf8);
}

static void apply_style_one_node(Document& doc, NodeId nid,
                                 size_t from_span, size_t from_ch,
                                 size_t to_span, size_t to_ch,
                                 InlineKind kind, const std::string& href) {
  Selection local;
  local.anchor = {nid, from_span, from_ch};
  local.focus = {nid, to_span, to_ch};
  if (local.empty()) return;

  std::string text = selected_text(doc, local);
  if (text.empty()) return;

  const Node& n = doc.get(nid);
  bool already = false;
  if (from_span == to_span && from_span < n.spans.size()) {
    const InlineSpan& sp = n.spans[from_span];
    if (sp.kind == kind && from_ch == 0 &&
        to_ch == utf8_char_count(sp.text)) {
      already = true;
    }
  }

  delete_selection(doc, local);
  if (already) {
    insert_text(doc, local.focus, text);
  } else {
    insert_styled(doc, local.focus, text, kind, href);
  }
}

void apply_style_to_selection(Document& doc, Selection& sel, InlineKind kind,
                              const std::string& href) {
  if (sel.empty()) return;
  Caret a = sel.anchor, b = sel.focus;
  if (caret_cmp(doc, a, b) > 0) std::swap(a, b);

  if (a.node == b.node) {
    apply_style_one_node(doc, a.node, a.span_index, a.char_index,
                         b.span_index, b.char_index, kind, href);
    sel.anchor = sel.focus = a;  // approximate; caret may have moved
    // Re-find end of styled run roughly at a
    ensure_valid_caret(doc, sel.focus);
    sel.anchor = sel.focus;
    return;
  }

  std::vector<NodeId> nodes;
  if (doc.root != INVALID_NODE) collect_text_nodes(doc, doc.root, nodes);
  auto rank = [&](NodeId id) -> size_t {
    auto it = std::find(nodes.begin(), nodes.end(), id);
    return it == nodes.end() ? nodes.size() : static_cast<size_t>(it - nodes.begin());
  };
  size_t ra = rank(a.node), rb = rank(b.node);
  if (ra > rb) {
    std::swap(a, b);
    std::swap(ra, rb);
  }

  // Apply from last node to first so earlier indices stay stable enough
  for (size_t i = rb + 1; i-- > ra; ) {
    if (i >= nodes.size()) continue;
    NodeId nid = nodes[i];
    Node& n = doc.get(nid);
    if (n.spans.empty()) continue;
    size_t last = n.spans.size() - 1;
    size_t last_len = utf8_char_count(n.spans[last].text);
    size_t fs = 0, fc = 0, ts = last, tc = last_len;
    if (i == ra) {
      fs = a.span_index;
      fc = a.char_index;
    }
    if (i == rb) {
      ts = b.span_index;
      tc = b.char_index;
    }
    apply_style_one_node(doc, nid, fs, fc, ts, tc, kind, href);
  }

  ensure_valid_caret(doc, a);
  sel.anchor = sel.focus = a;
}

bool redirect_transclude_caret(Document& doc, Caret& caret) {
  if (caret.node == INVALID_NODE) return false;
  const Node& n = doc.get(caret.node);
  if (n.id != caret.node) return false;
  if (n.kind != NodeKind::Transclude) return false;
  // path.md#anchor → external (no write-through in this process)
  const std::string& src = n.src;
  if (src.empty()) return false;
  // Detect external path: anything before '#' that looks like a file path
  size_t hash = src.find('#');
  std::string path_part = (hash == std::string::npos) ? src : src.substr(0, hash);
  std::string href_part =
      (hash == std::string::npos) ? std::string{} : src.substr(hash);
  if (path_part.find('.') != std::string::npos ||
      path_part.find('/') != std::string::npos ||
      path_part.find('\\') != std::string::npos) {
    // External file include — leave caret on the Transclude (read-only)
    return false;
  }
  if (href_part.empty()) {
    if (!src.empty() && src[0] == '#')
      href_part = src;
    else
      href_part = std::string("#") + src;
  }
  NodeId target =
      transclude_text_node(doc, find_anchor_node(doc, href_part));
  if (target == INVALID_NODE || target == caret.node) return false;
  caret.node = target;
  caret.span_index = 0;
  caret.char_index = 0;
  return true;
}

void insert_text(Document& doc, Caret& caret, const std::string& utf8) {
  if (caret.node == INVALID_NODE || utf8.empty()) return;
  redirect_transclude_caret(doc, caret);
  // External transclusion body is a read-only mirror — refuse mutation
  if (doc.get(caret.node).kind == NodeKind::Transclude) return;
  Node& n = doc.get(caret.node);
  if (n.id != caret.node) return;  // stale caret → invalid-node sentinel
  if (n.spans.empty()) {
    InlineSpan s;
    s.kind = InlineKind::Text;
    s.text = utf8;
    n.spans.push_back(std::move(s));
    caret.span_index = 0;
    caret.char_index = utf8_char_count(utf8);
    return;
  }
  if (caret.span_index >= n.spans.size()) {
    caret.span_index = n.spans.size() - 1;
    caret.char_index = utf8_char_count(n.spans.back().text);
  }
  if (is_inline_object(n.spans[caret.span_index].kind)) {
    // Text next to an inline image goes into a text span of its own.
    insert_styled(doc, caret, utf8, InlineKind::Text, {});
    return;
  }
  InlineSpan& span = n.spans[caret.span_index];
  size_t byte_off = utf8_byte_offset(span.text, caret.char_index);
  span.text.insert(byte_off, utf8);
  caret.char_index += utf8_char_count(utf8);
}

static void renumber_ordered_list(Document& doc, NodeId list_id);

static NodeId enclosing_summary(const Document& doc, NodeId id) {
  while (id != INVALID_NODE && doc.get(id).kind != NodeKind::Summary)
    id = doc.get(id).parent;
  return id;
}

void delete_backward(Document& doc, Caret& caret) {
  if (caret.node == INVALID_NODE) return;
  redirect_transclude_caret(doc, caret);
  if (doc.get(caret.node).kind == NodeKind::Transclude) return;
  Node& n = doc.get(caret.node);
  if (n.id != caret.node) return;

  if (caret.char_index == 0 && caret.span_index == 0) {
    // At start of block: merge with previous text-bearing node
    NodeId cur_id = caret.node;
    std::vector<NodeId> nodes;
    if (doc.root != INVALID_NODE) collect_text_nodes(doc, doc.root, nodes);
    auto it = std::find(nodes.begin(), nodes.end(), cur_id);
    if (it == nodes.begin() || it == nodes.end()) return;
    NodeId prev_id = *(it - 1);
    // A stretch's summary and its full text stay apart.
    if (enclosing_summary(doc, prev_id) != enclosing_summary(doc, cur_id))
      return;
    Node& prev = doc.get(prev_id);
    Node& cur = doc.get(cur_id);

    size_t join_span = prev.spans.empty() ? 0 : prev.spans.size() - 1;
    size_t join_ch = prev.spans.empty() ? 0 : utf8_char_count(prev.spans.back().text);

    for (auto& sp : cur.spans) {
      prev.spans.push_back(std::move(sp));
    }
    cur.spans.clear();

    NodeId list_to_renumber = INVALID_NODE;
    if (cur.parent != INVALID_NODE) {
      Node& parent = doc.get(cur.parent);
      if (parent.kind == NodeKind::List) list_to_renumber = cur.parent;
      auto cit = std::find(parent.children.begin(), parent.children.end(), cur_id);
      if (cit != parent.children.end()) parent.children.erase(cit);
      // Drop empty list containers left behind
      if (parent.kind == NodeKind::List && parent.children.empty() &&
          parent.parent != INVALID_NODE) {
        Node& gp = doc.get(parent.parent);
        auto lit =
            std::find(gp.children.begin(), gp.children.end(), cur.parent);
        if (lit != gp.children.end()) gp.children.erase(lit);
        list_to_renumber = INVALID_NODE;
      }
    }
    if (list_to_renumber != INVALID_NODE) {
      renumber_ordered_list(doc, list_to_renumber);
    }

    caret.node = prev_id;
    caret.span_index = join_span;
    caret.char_index = join_ch;
    return;
  }

  if (n.spans.empty()) return;

  if (caret.char_index == 0) {
    if (caret.span_index > 0) {
      --caret.span_index;
      caret.char_index = utf8_char_count(n.spans[caret.span_index].text);
    } else {
      return;
    }
  }

  InlineSpan& span = n.spans[caret.span_index];
  if (span.text.empty()) return;
  size_t char_count = utf8_char_count(span.text);
  if (caret.char_index > char_count) caret.char_index = char_count;
  if (caret.char_index == 0) return;

  size_t end_byte = utf8_byte_offset(span.text, caret.char_index);
  size_t start_byte = utf8_byte_offset(span.text, caret.char_index - 1);
  span.text.erase(start_byte, end_byte - start_byte);
  --caret.char_index;
}

void delete_forward(Document& doc, Caret& caret) {
  if (caret.node == INVALID_NODE) return;
  redirect_transclude_caret(doc, caret);
  if (doc.get(caret.node).kind == NodeKind::Transclude) return;
  Node& n = doc.get(caret.node);
  if (n.id != caret.node) return;
  if (n.spans.empty() || caret.span_index >= n.spans.size()) return;

  InlineSpan& span = n.spans[caret.span_index];
  size_t char_count = utf8_char_count(span.text);
  if (caret.char_index >= char_count) {
    if (caret.span_index + 1 < n.spans.size()) {
      ++caret.span_index;
      caret.char_index = 0;
      delete_forward(doc, caret);
    }
    return;
  }
  size_t start_byte = utf8_byte_offset(span.text, caret.char_index);
  size_t end_byte = utf8_byte_offset(span.text, caret.char_index + 1);
  span.text.erase(start_byte, end_byte - start_byte);
}




bool move_block_up(Document& doc, NodeId block) {
  if (block == INVALID_NODE) return false;
  Node& n = doc.get(block);
  if (n.id != block || n.parent == INVALID_NODE) return false;
  Node& parent = doc.get(n.parent);
  if (parent.id != n.parent) return false;
  auto it = std::find(parent.children.begin(), parent.children.end(), block);
  if (it == parent.children.begin() || it == parent.children.end()) return false;
  std::iter_swap(it, it - 1);
  return true;
}

bool move_block_down(Document& doc, NodeId block) {
  if (block == INVALID_NODE) return false;
  Node& n = doc.get(block);
  if (n.id != block || n.parent == INVALID_NODE) return false;
  Node& parent = doc.get(n.parent);
  if (parent.id != n.parent) return false;
  auto it = std::find(parent.children.begin(), parent.children.end(), block);
  if (it == parent.children.end() || (it + 1) == parent.children.end()) return false;
  std::iter_swap(it, it + 1);
  return true;
}

bool relocate_block(Document& doc, NodeId block, NodeId target, bool before) {
  if (block == INVALID_NODE || target == INVALID_NODE || block == target)
    return false;
  Node& bn = doc.get(block);
  Node& tn = doc.get(target);
  if (bn.parent == INVALID_NODE || tn.parent == INVALID_NODE) return false;

  // Refuse to nest a node under itself or under one of its descendants.
  for (NodeId walk = tn.parent; walk != INVALID_NODE; walk = doc.get(walk).parent) {
    if (walk == block) return false;
  }

  NodeId old_parent_id = bn.parent;
  NodeId new_parent_id = tn.parent;
  Node& old_parent = doc.get(old_parent_id);
  Node& new_parent = doc.get(new_parent_id);

  // Structural containers stay put (Columns/Column/Document/List wrappers)
  if (bn.kind == NodeKind::Document || bn.kind == NodeKind::Columns ||
      bn.kind == NodeKind::Column || bn.kind == NodeKind::List)
    return false;
  // Don't drop onto the structural wrapper itself as a "sibling" of content
  // that lives under a different kind of parent — target must be a real sibling
  // candidate under new_parent.
  if (tn.kind == NodeKind::Document || tn.kind == NodeKind::Columns)
    return false;

  auto bit =
      std::find(old_parent.children.begin(), old_parent.children.end(), block);
  auto tit =
      std::find(new_parent.children.begin(), new_parent.children.end(), target);
  if (bit == old_parent.children.end() || tit == new_parent.children.end())
    return false;

  if (old_parent_id == new_parent_id) {
    size_t bidx = static_cast<size_t>(bit - old_parent.children.begin());
    size_t tidx = static_cast<size_t>(tit - new_parent.children.begin());
    old_parent.children.erase(bit);
    if (bidx < tidx) --tidx;
    size_t insert_at = before ? tidx : tidx + 1;
    if (insert_at > new_parent.children.size())
      insert_at = new_parent.children.size();
    new_parent.children.insert(
        new_parent.children.begin() + static_cast<std::ptrdiff_t>(insert_at),
        block);
  } else {
    // Cross-parent: detach, then attach
    old_parent.children.erase(bit);
    bn.parent = new_parent_id;

    // List membership: convert kind when crossing List boundary
    if (old_parent.kind == NodeKind::List && new_parent.kind != NodeKind::List) {
      if (bn.kind == NodeKind::ListItem) {
        bn.kind = NodeKind::Paragraph;
        bn.level = 0;
      }
    } else if (old_parent.kind != NodeKind::List &&
               new_parent.kind == NodeKind::List) {
      if (bn.kind == NodeKind::Paragraph || bn.kind == NodeKind::Heading ||
          bn.kind == NodeKind::Header || bn.kind == NodeKind::BlockQuote) {
        bn.kind = NodeKind::ListItem;
        bn.level = (new_parent.level == 1) ? 1 : 0;
      }
    }

    size_t tidx = static_cast<size_t>(
        std::find(new_parent.children.begin(), new_parent.children.end(),
                  target) -
        new_parent.children.begin());
    // target is still in new_parent
    size_t insert_at = before ? tidx : tidx + 1;
    if (insert_at > new_parent.children.size())
      insert_at = new_parent.children.size();
    new_parent.children.insert(
        new_parent.children.begin() + static_cast<std::ptrdiff_t>(insert_at),
        block);

    // Drop empty List left behind
    if (old_parent.kind == NodeKind::List && old_parent.children.empty() &&
        old_parent.parent != INVALID_NODE) {
      Node& gp = doc.get(old_parent.parent);
      auto oit = std::find(gp.children.begin(), gp.children.end(), old_parent_id);
      if (oit != gp.children.end()) gp.children.erase(oit);
      old_parent.parent = INVALID_NODE;
    } else if (old_parent.kind == NodeKind::List) {
      renumber_ordered_list(doc, old_parent_id);
    }
  }

  if (new_parent.kind == NodeKind::List)
    renumber_ordered_list(doc, new_parent_id);
  return true;
}

static void copy_node_deep(Document& doc, NodeId src_id, NodeId new_parent,
                           NodeId& out_id);

std::optional<NodeId> duplicate_block(Document& doc, NodeId block) {
  if (block == INVALID_NODE) return std::nullopt;
  // Prefer a structural unit: Caption/Image inside Figure → whole Figure;
  // TableCell/TableRow → whole Table.
  {
    NodeId walk = block;
    for (int guard = 0; guard < 8 && walk != INVALID_NODE; ++guard) {
      const Node& n = doc.get(walk);
      if (n.kind == NodeKind::Caption || n.kind == NodeKind::Image) {
        if (n.parent != INVALID_NODE &&
            doc.get(n.parent).kind == NodeKind::Figure) {
          walk = n.parent;
          continue;
        }
      }
      if (n.kind == NodeKind::TableCell || n.kind == NodeKind::TableRow) {
        if (n.parent != INVALID_NODE) {
          walk = n.parent;
          continue;
        }
      }
      break;
    }
    // Climb to Table if we stopped on a TableRow
    if (walk != INVALID_NODE && doc.get(walk).kind == NodeKind::TableRow &&
        doc.get(walk).parent != INVALID_NODE &&
        doc.get(doc.get(walk).parent).kind == NodeKind::Table) {
      walk = doc.get(walk).parent;
    }
    block = walk;
  }
  Node& src = doc.get(block);
  if (src.parent == INVALID_NODE) return std::nullopt;

  NodeId nid = doc.create(src.kind, INVALID_NODE);
  Node& dst = doc.get(nid);
  dst.kind = src.kind;
  dst.level = src.level;
  dst.col_span = src.col_span;
  dst.row_span = src.row_span;
  dst.alt = src.alt;
  dst.src = src.src;
  dst.label = src.label;
  dst.tags = src.tags;
  dst.expanded = src.expanded;
  dst.summary = src.summary;
  dst.float_side = src.float_side;
  dst.align = src.align;
  dst.valign = src.valign;
  dst.cols = src.cols;
  dst.display_scale = src.display_scale;
  dst.spans = src.spans;  // copy spans
  dst.parent = src.parent;

  // Deep-copy children
  for (NodeId cid : src.children) {
    NodeId child_copy = INVALID_NODE;
    copy_node_deep(doc, cid, nid, child_copy);
  }

  if (!doc.insert_after(block, nid)) {
    // fallback: append under parent
    doc.add_child(src.parent, nid);
  }
  if (src.parent != INVALID_NODE && doc.get(src.parent).kind == NodeKind::List)
    renumber_ordered_list(doc, src.parent);
  return nid;
}

std::optional<NodeId> insert_sibling_after(Document& doc, Caret& caret,
                                          NodeKind kind) {
  if (caret.node == INVALID_NODE) return std::nullopt;
  NodeId block = caret.node;
  Node& bn = doc.get(block);
  if (bn.parent == INVALID_NODE) return std::nullopt;

  if (bn.kind == NodeKind::Document || bn.kind == NodeKind::Columns ||
      bn.kind == NodeKind::Column || bn.kind == NodeKind::List) {
    return std::nullopt;
  }

  // Nested table cells: inserting a block while the caret is on a TableCell
  // (or inside a pure-inline cell) appends a child block rather than a
  // sibling cell, which would skew the grid.
  const bool blockish =
      kind == NodeKind::Paragraph || kind == NodeKind::Heading ||
      kind == NodeKind::Header ||
      kind == NodeKind::BlockQuote || kind == NodeKind::Note ||
      kind == NodeKind::CodeBlock || kind == NodeKind::List ||
      kind == NodeKind::HorizontalRule;
  NodeId cell_host = INVALID_NODE;
  if (blockish && bn.kind == NodeKind::TableCell) {
    cell_host = block;
  } else if (blockish && bn.parent != INVALID_NODE &&
             doc.get(bn.parent).kind == NodeKind::TableCell) {
    // Already nested — normal sibling under the cell is fine (falls through).
  }
  if (cell_host != INVALID_NODE) {
    Node& cell = doc.get(cell_host);
    // Promote existing inlines into a paragraph so they are not lost.
    if (!cell.spans.empty() && cell.children.empty()) {
      NodeId para = doc.create(NodeKind::Paragraph, cell_host);
      doc.get(para).spans = std::move(cell.spans);
      cell.spans.clear();
    }
    NodeId nid = doc.create(kind, cell_host);
    Node& nn = doc.get(nid);
    if (kind == NodeKind::Heading || kind == NodeKind::Header) nn.level = 0;
    if (kind == NodeKind::HorizontalRule) {
      NodeId para = doc.create(NodeKind::Paragraph, cell_host);
      caret.node = para;
      caret.span_index = 0;
      caret.char_index = 0;
      return nid;
    }
    if (kind == NodeKind::Paragraph || kind == NodeKind::Heading ||
        kind == NodeKind::Header || kind == NodeKind::BlockQuote ||
        kind == NodeKind::Note || kind == NodeKind::CodeBlock) {
      caret.node = nid;
      caret.span_index = 0;
      caret.char_index = 0;
    }
    return nid;
  }

  NodeId nid = doc.create(kind, INVALID_NODE);
  Node& nn = doc.get(nid);
  nn.kind = kind;
  nn.parent = bn.parent;
  if (kind == NodeKind::Heading || kind == NodeKind::Header) nn.level = 0;
  if (kind == NodeKind::ListItem) {
    Node& parent = doc.get(bn.parent);
    nn.level = (parent.kind == NodeKind::List && parent.level == 1) ? 1 : 0;
  }

  if (!doc.insert_after(block, nid)) {
    doc.add_child(bn.parent, nid);
  }

  if (kind == NodeKind::HorizontalRule) {
    NodeId para = doc.create(NodeKind::Paragraph, INVALID_NODE);
    doc.get(para).parent = bn.parent;
    if (!doc.insert_after(nid, para)) doc.add_child(bn.parent, para);
    caret.node = para;
    caret.span_index = 0;
    caret.char_index = 0;
    return nid;
  }

  if (kind == NodeKind::Paragraph || kind == NodeKind::Heading ||
      kind == NodeKind::Header || kind == NodeKind::BlockQuote ||
      kind == NodeKind::ListItem || kind == NodeKind::Note ||
      kind == NodeKind::CodeBlock || kind == NodeKind::Term ||
      kind == NodeKind::Definition) {
    caret.node = nid;
    caret.span_index = 0;
    caret.char_index = 0;
  }

  if (kind == NodeKind::ListItem && doc.get(bn.parent).kind == NodeKind::List)
    renumber_ordered_list(doc, bn.parent);

  return nid;
}

std::optional<NodeId> insert_table(Document& doc, Caret& caret) {
  auto table_id = insert_sibling_after(doc, caret, NodeKind::Table);
  if (!table_id) return std::nullopt;
  NodeId table = *table_id;
  // Header row
  NodeId hr = doc.create(NodeKind::TableRow, table);
  NodeId th1 = doc.create(NodeKind::TableCell, hr);
  doc.get(th1).level = 1;
  doc.append_text(th1, "Header");
  NodeId th2 = doc.create(NodeKind::TableCell, hr);
  doc.get(th2).level = 1;
  doc.append_text(th2, "Value");
  // Body row
  NodeId br = doc.create(NodeKind::TableRow, table);
  NodeId td1 = doc.create(NodeKind::TableCell, br);
  doc.append_text(td1, "");
  NodeId td2 = doc.create(NodeKind::TableCell, br);
  doc.append_text(td2, "");
  caret.node = td1;
  caret.span_index = 0;
  caret.char_index = 0;
  return table;
}

std::optional<NodeId> insert_deflist(Document& doc, Caret& caret) {
  auto dl = insert_sibling_after(doc, caret, NodeKind::DefList);
  if (!dl) return std::nullopt;
  NodeId list = *dl;
  NodeId term = doc.create(NodeKind::Term, list);
  doc.append_text(term, "Term");
  NodeId def = doc.create(NodeKind::Definition, list);
  doc.append_text(def, "Definition");
  caret.node = term;
  caret.span_index = 0;
  caret.char_index = 0;
  // Select term text for easy overwrite? leave caret at start
  return list;
}

std::optional<NodeId> insert_columns(Document& doc, Caret& caret, int n) {
  if (n < 2) n = 2;
  if (n > 6) n = 6;
  auto cols_id = insert_sibling_after(doc, caret, NodeKind::Columns);
  if (!cols_id) return std::nullopt;
  NodeId cols = *cols_id;
  NodeId first_para = INVALID_NODE;
  for (int i = 0; i < n; ++i) {
    NodeId col = doc.create(NodeKind::Column, cols);
    doc.get(col).display_scale = 1.f;
    NodeId para = doc.create(NodeKind::Paragraph, col);
    doc.append_text(para, "");
    if (i == 0) first_para = para;
  }
  if (first_para != INVALID_NODE) {
    caret.node = first_para;
    caret.span_index = 0;
    caret.char_index = 0;
  }
  return cols;
}

std::optional<NodeId> insert_biblio_entry(Document& doc, Caret& caret,
                                         const std::string& key) {
  // Prefer appending to an existing Biblio; otherwise create one after the
  // caret's block.
  NodeId biblio = INVALID_NODE;
  if (doc.root != INVALID_NODE) {
    for (const Node& n : doc.nodes) {
      if (n.id != INVALID_NODE && n.kind == NodeKind::Biblio) {
        biblio = n.id;
        break;
      }
    }
  }
  if (biblio == INVALID_NODE) {
    auto b = insert_sibling_after(doc, caret, NodeKind::Biblio);
    if (!b) return std::nullopt;
    biblio = *b;
  }
  NodeId entry = doc.create(NodeKind::BiblioEntry, biblio);
  doc.get(entry).label = key.empty() ? "key" : key;
  doc.append_text(entry, "Reference text");
  caret.node = entry;
  caret.span_index = 0;
  caret.char_index = 0;
  return entry;
}

std::optional<NodeId> insert_transclude(Document& doc, Caret& caret,
                                        const std::string& src) {
  if (src.empty()) return std::nullopt;
  auto tid = insert_sibling_after(doc, caret, NodeKind::Transclude);
  if (!tid) {
    // Fallback when caret is on a container: create under root after last child
    if (doc.root == INVALID_NODE) return std::nullopt;
    NodeId n = doc.create(NodeKind::Transclude, doc.root);
    doc.get(n).src = src;
    caret.node = n;
    caret.span_index = 0;
    caret.char_index = 0;
    return n;
  }
  doc.get(*tid).src = src;
  caret.node = *tid;
  caret.span_index = 0;
  caret.char_index = 0;
  return tid;
}

std::optional<NodeId> insert_image(Document& doc, Caret& caret,
                                   const std::string& path,
                                   const std::string& alt) {
  if (path.empty()) return std::nullopt;

  // Resolve a block we can insert after. Containers (Document/Columns/List)
  // are not valid insertion anchors; prefer the caret node, then the last
  // child of the root.
  NodeId block = caret.node;
  if (block != INVALID_NODE) {
    const Node& bn = doc.get(block);
    if (bn.kind == NodeKind::Document || bn.kind == NodeKind::Columns ||
        bn.kind == NodeKind::Column || bn.kind == NodeKind::List ||
        bn.parent == INVALID_NODE) {
      block = INVALID_NODE;
    }
  }
  if (block == INVALID_NODE && doc.root != INVALID_NODE) {
    const Node& root = doc.get(doc.root);
    if (!root.children.empty()) block = root.children.back();
  }
  if (block == INVALID_NODE || doc.get(block).parent == INVALID_NODE)
    return std::nullopt;

  Node& bn = doc.get(block);
  NodeId nid = doc.create(NodeKind::Image, INVALID_NODE);
  Node& img = doc.get(nid);
  img.src = path;
  img.alt = alt.empty() ? path : alt;
  img.display_scale = 1.f;

  if (!doc.insert_after(block, nid)) {
    doc.add_child(bn.parent, nid);
  }

  NodeId para = doc.create(NodeKind::Paragraph, INVALID_NODE);
  if (!doc.insert_after(nid, para)) doc.add_child(bn.parent, para);
  caret.node = para;
  caret.span_index = 0;
  caret.char_index = 0;
  return nid;
}

std::optional<NodeId> insert_figure(Document& doc, Caret& caret,
                                    const std::string& path,
                                    const std::string& alt,
                                    const std::string& caption) {
  if (path.empty()) return std::nullopt;
  auto fig_id = insert_sibling_after(doc, caret, NodeKind::Figure);
  if (!fig_id) return std::nullopt;
  NodeId fig = *fig_id;
  NodeId img = doc.create(NodeKind::Image, fig);
  doc.get(img).src = path;
  doc.get(img).alt = alt.empty() ? path : alt;
  doc.get(img).display_scale = 1.f;
  NodeId cap = doc.create(NodeKind::Caption, fig);
  doc.append_text(cap, caption.empty() ? "Caption" : caption);
  caret.node = cap;
  caret.span_index = 0;
  caret.char_index = 0;
  return fig;
}

bool set_heading_level(Document& doc, Caret& caret, int level) {
  if (caret.node == INVALID_NODE) return false;
  Node& n = doc.get(caret.node);
  if (level <= 0) {
    if (n.kind != NodeKind::Heading && n.kind != NodeKind::Header &&
        n.kind != NodeKind::BlockQuote)
      return false;
    n.kind = NodeKind::Paragraph;
    n.level = 0;
    return true;
  }
  if (level > 6) level = 6;
  if (n.kind != NodeKind::Paragraph && n.kind != NodeKind::Heading &&
      n.kind != NodeKind::Header && n.kind != NodeKind::BlockQuote &&
      n.kind != NodeKind::ListItem && n.kind != NodeKind::Note)
    return false;
  // Prefer semantic Header; keep level only for legacy outline/export hints.
  n.kind = NodeKind::Header;
  n.level = level;
  return true;
}

bool make_header(Document& doc, Caret& caret) {
  if (caret.node == INVALID_NODE) return false;
  Node& n = doc.get(caret.node);
  if (n.kind != NodeKind::Paragraph && n.kind != NodeKind::Heading &&
      n.kind != NodeKind::Header && n.kind != NodeKind::BlockQuote &&
      n.kind != NodeKind::ListItem && n.kind != NodeKind::Note)
    return false;
  n.kind = NodeKind::Header;
  n.level = 0;
  return true;
}

static bool is_sectioning_boundary(NodeKind k) {
  return k == NodeKind::Section || k == NodeKind::Article ||
         k == NodeKind::Header || k == NodeKind::Heading ||
         k == NodeKind::HorizontalRule || k == NodeKind::Thread;
}

static bool wrap_in_sectioning(Document& doc, Caret& caret, NodeKind kind) {
  if (caret.node == INVALID_NODE) return false;
  if (kind != NodeKind::Section && kind != NodeKind::Article) return false;
  Node& n = doc.get(caret.node);
  if (n.parent == INVALID_NODE) return false;
  Node& parent = doc.get(n.parent);
  std::vector<NodeId> siblings = parent.children;
  size_t idx = 0;
  bool found = false;
  for (; idx < siblings.size(); ++idx) {
    if (siblings[idx] == caret.node) {
      found = true;
      break;
    }
  }
  if (!found) return false;

  std::vector<NodeId> take;
  for (size_t i = idx; i < siblings.size(); ++i) {
    NodeId cid = siblings[i];
    const Node& c = doc.get(cid);
    if (i > idx && is_sectioning_boundary(c.kind)) break;
    if (c.kind == NodeKind::Section || c.kind == NodeKind::Article) break;
    take.push_back(cid);
  }
  if (take.empty()) return false;

  NodeId sec = doc.create(kind, INVALID_NODE);
  doc.get(sec).parent = parent.id;

  std::vector<NodeId> rebuilt;
  rebuilt.reserve(siblings.size() - take.size() + 1);
  for (size_t i = 0; i < idx; ++i) rebuilt.push_back(siblings[i]);
  rebuilt.push_back(sec);
  for (size_t i = idx + take.size(); i < siblings.size(); ++i)
    rebuilt.push_back(siblings[i]);
  parent.children = std::move(rebuilt);

  for (NodeId id : take) {
    Node& ch = doc.get(id);
    ch.parent = sec;
    doc.get(sec).children.push_back(id);
  }
  return true;
}

bool wrap_in_section(Document& doc, Caret& caret) {
  return wrap_in_sectioning(doc, caret, NodeKind::Section);
}

bool wrap_in_article(Document& doc, Caret& caret) {
  return wrap_in_sectioning(doc, caret, NodeKind::Article);
}

bool unwrap_sectioning(Document& doc, Caret& caret) {
  if (caret.node == INVALID_NODE) return false;
  NodeId cur = caret.node;
  // Walk up to nearest Section/Article
  NodeId sec = INVALID_NODE;
  for (NodeId id = cur; id != INVALID_NODE; id = doc.get(id).parent) {
    NodeKind k = doc.get(id).kind;
    if (k == NodeKind::Section || k == NodeKind::Article) {
      sec = id;
      break;
    }
  }
  if (sec == INVALID_NODE) return false;
  Node& s = doc.get(sec);
  if (s.parent == INVALID_NODE) return false;
  Node& parent = doc.get(s.parent);
  size_t idx = 0;
  for (; idx < parent.children.size(); ++idx)
    if (parent.children[idx] == sec) break;
  if (idx >= parent.children.size()) return false;

  std::vector<NodeId> kids = s.children;
  s.children.clear();
  parent.children.erase(parent.children.begin() +
                        static_cast<std::ptrdiff_t>(idx));
  for (size_t i = 0; i < kids.size(); ++i) {
    doc.get(kids[i]).parent = parent.id;
    parent.children.insert(parent.children.begin() +
                               static_cast<std::ptrdiff_t>(idx + i),
                           kids[i]);
  }
  return true;
}


NodeId enclosing_section(const Document& doc, NodeId id) {
  for (NodeId cur = id; cur != INVALID_NODE; cur = doc.get(cur).parent) {
    const Node& n = doc.get(cur);
    if (n.kind == NodeKind::Section || n.kind == NodeKind::Article)
      return cur;
  }
  return INVALID_NODE;
}

static void bump_section_header_level(Document& doc, NodeId sec, int delta) {
  const Node& s = doc.get(sec);
  for (NodeId c : s.children) {
    Node& ch = doc.get(c);
    if (ch.kind == NodeKind::Header || ch.kind == NodeKind::Heading) {
      int lv = ch.level > 0 ? ch.level : 1;
      lv += delta;
      if (lv < 1) lv = 1;
      if (lv > 9) lv = 9;
      ch.level = lv;
      break;
    }
  }
}

bool promote_section(Document& doc, Caret& caret) {
  NodeId sec = enclosing_section(doc, caret.node);
  if (sec == INVALID_NODE) return false;
  Node& s = doc.get(sec);
  if (s.parent == INVALID_NODE) return false;
  Node& parent = doc.get(s.parent);
  if (parent.kind != NodeKind::Section && parent.kind != NodeKind::Article)
    return false;
  if (parent.parent == INVALID_NODE) return false;
  Node& gp = doc.get(parent.parent);

  size_t pidx = 0;
  for (; pidx < parent.children.size(); ++pidx)
    if (parent.children[pidx] == sec) break;
  if (pidx >= parent.children.size()) return false;
  parent.children.erase(parent.children.begin() +
                        static_cast<std::ptrdiff_t>(pidx));

  size_t gidx = 0;
  for (; gidx < gp.children.size(); ++gidx)
    if (gp.children[gidx] == parent.id) break;
  if (gidx >= gp.children.size()) {
    parent.children.insert(parent.children.begin() +
                               static_cast<std::ptrdiff_t>(pidx),
                           sec);
    return false;
  }
  s.parent = gp.id;
  gp.children.insert(gp.children.begin() +
                         static_cast<std::ptrdiff_t>(gidx + 1),
                     sec);
  bump_section_header_level(doc, sec, -1);
  return true;
}

bool demote_section(Document& doc, Caret& caret) {
  NodeId sec = enclosing_section(doc, caret.node);
  if (sec == INVALID_NODE) return false;
  Node& s = doc.get(sec);
  if (s.parent == INVALID_NODE) return false;
  Node& parent = doc.get(s.parent);

  size_t idx = 0;
  for (; idx < parent.children.size(); ++idx)
    if (parent.children[idx] == sec) break;
  if (idx == 0 || idx >= parent.children.size()) return false;

  NodeId prev = INVALID_NODE;
  for (size_t i = idx; i > 0; --i) {
    NodeId cand = parent.children[i - 1];
    NodeKind k = doc.get(cand).kind;
    if (k == NodeKind::Section || k == NodeKind::Article) {
      prev = cand;
      break;
    }
  }
  if (prev == INVALID_NODE) return false;

  parent.children.erase(parent.children.begin() +
                        static_cast<std::ptrdiff_t>(idx));
  s.parent = prev;
  doc.get(prev).children.push_back(sec);
  bump_section_header_level(doc, sec, +1);
  return true;
}

bool move_section_up(Document& doc, Caret& caret) {
  NodeId sec = enclosing_section(doc, caret.node);
  if (sec == INVALID_NODE) return false;
  return move_block_up(doc, sec);
}

bool move_section_down(Document& doc, Caret& caret) {
  NodeId sec = enclosing_section(doc, caret.node);
  if (sec == INVALID_NODE) return false;
  return move_block_down(doc, sec);
}

std::string address_label(const Document& doc, NodeId id) {
  if (id == INVALID_NODE) return {};
  const Node& n = doc.get(id);
  if (!n.label.empty()) return n.label;
  if (n.kind == NodeKind::Header || n.kind == NodeKind::Heading) {
    std::string t = plain_text(doc, id);
    // Collapse internal whitespace (matches how users often write #anchors).
    std::string out;
    bool sp = false;
    for (char c : t) {
      if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
        sp = true;
        continue;
      }
      if (sp && !out.empty()) out.push_back(' ');
      sp = false;
      out.push_back(c);
    }
    return out;
  }
  if (n.kind == NodeKind::Section || n.kind == NodeKind::Article) {
    for (NodeId c : n.children) {
      const Node& ch = doc.get(c);
      if (ch.kind == NodeKind::Header || ch.kind == NodeKind::Heading) {
        if (!ch.label.empty()) return ch.label;
        return address_label(doc, c);
      }
    }
  }
  return {};
}

static std::string normalize_href_label(std::string_view href) {
  std::string h(href);
  if (h.rfind("cite:", 0) == 0) h = h.substr(5);
  if (!h.empty() && h[0] == '#') h = h.substr(1);
  auto hash = h.find('#');
  if (hash != std::string::npos) h = h.substr(hash + 1);
  return h;
}

static std::string short_node_preview(const Document& doc, NodeId id) {
  std::string t = plain_text(doc, id);
  if (t.empty()) {
    const Node& n = doc.get(id);
    if (n.kind == NodeKind::Transclude) t = n.src;
  }
  std::string out;
  bool sp = false;
  for (char c : t) {
    if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
      sp = true;
      continue;
    }
    if (sp && !out.empty()) out.push_back(' ');
    sp = false;
    out.push_back(c);
  }
  if (out.size() > 60) {
    size_t cut = 60;
    while (cut > 0 && (static_cast<unsigned char>(out[cut]) & 0xc0) == 0x80)
      --cut;
    out.resize(cut);
    out += "…";
  }
  return out.empty() ? std::string("(empty)") : out;
}

void collect_link_edges(const Document& doc, std::vector<LinkEdge>& out) {
  out.clear();
  for (const Node& n : doc.nodes) {
    if (n.id == INVALID_NODE) continue;
    if (n.kind == NodeKind::Transclude && !n.src.empty()) {
      LinkEdge e;
      e.source = n.id;
      e.kind = "include";
      e.href = n.src;
      out.push_back(std::move(e));
    }
    if (n.kind == NodeKind::Message && n.alt.rfind("about:", 0) == 0) {
      LinkEdge e;
      e.source = n.id;
      e.kind = "about";
      e.href = n.alt.substr(6);
      out.push_back(std::move(e));
    }
    for (const auto& sp : n.spans) {
      if (sp.kind == InlineKind::Link && !sp.href.empty()) {
        LinkEdge e;
        e.source = n.id;
        e.kind = "link";
        e.rel = sp.rel;
        e.href = sp.href;
        out.push_back(std::move(e));
      } else if (sp.kind == InlineKind::Cite && !sp.href.empty()) {
        LinkEdge e;
        e.source = n.id;
        e.kind = "cite";
        e.href = sp.href;
        out.push_back(std::move(e));
      }
    }
  }
}

void collect_backlinks(const Document& doc, std::string_view label,
                       std::vector<BacklinkEntry>& out) {
  out.clear();
  if (label.empty()) return;
  std::string want(label);
  if (!want.empty() && want[0] == '#') want = want.substr(1);

  std::vector<LinkEdge> edges;
  collect_link_edges(doc, edges);
  for (const auto& e : edges) {
    std::string lab = normalize_href_label(e.href);
    bool same_doc = true;
    if (e.href.find("://") != std::string::npos) same_doc = false;
    if (!e.href.empty() && e.href[0] != '#' && e.kind == "link") {
      if (e.href.find('#') == std::string::npos &&
          (e.href.find('/') != std::string::npos ||
           e.href.find('.') != std::string::npos))
        same_doc = false;
    }
    if (e.kind == "include") {
      std::string src = e.href;
      auto hash = src.find('#');
      std::string path = hash == std::string::npos ? src : src.substr(0, hash);
      if (!path.empty()) same_doc = false;
    }
    if (!same_doc) continue;
    if (ascii_lower(lab) != ascii_lower(want)) continue;
    BacklinkEntry b;
    b.source = e.source;
    b.kind = e.kind;
    b.rel = e.rel;
    b.href = e.href;
    b.preview = short_node_preview(doc, e.source);
    out.push_back(std::move(b));
  }
}

NodeId resolve_transclude_local(const Document& doc, std::string_view src) {
  if (src.empty()) return INVALID_NODE;
  std::string s(src);
  auto hash = s.find('#');
  std::string path = hash == std::string::npos ? std::string{} : s.substr(0, hash);
  std::string anchor = hash == std::string::npos ? s : s.substr(hash);
  if (path.empty() && !anchor.empty() && anchor[0] != '#')
    anchor = "#" + anchor;
  if (!path.empty()) return INVALID_NODE;
  if (anchor.empty()) return INVALID_NODE;
  return transclude_text_node(doc, find_anchor_node(doc, anchor));
}


bool toggle_task_item(Document& doc, Caret& caret) {
  if (caret.node == INVALID_NODE) return false;
  Node& n = doc.get(caret.node);
  if (n.id != caret.node) return false;
  if (n.kind == NodeKind::ListItem) {
    if (n.label == "task") {
      n.label = "task-done";
    } else if (n.label == "task-done") {
      n.label.clear();
    } else {
      // Ordered items stay numbered; clear number-only identity via label.
      n.label = "task";
    }
    return true;
  }
  // Promote paragraph-like text to an unordered task item.
  if (!toggle_list(doc, caret, false)) return false;
  Node& item = doc.get(caret.node);
  if (item.kind == NodeKind::ListItem) item.label = "task";
  return true;
}

bool toggle_list(Document& doc, Caret& caret, bool ordered) {
  if (caret.node == INVALID_NODE) return false;
  Node& n = doc.get(caret.node);
  if (n.id != caret.node) return false;

  // Unwrap: ListItem → Paragraph, drop empty List
  if (n.kind == NodeKind::ListItem) {
    NodeId item_id = caret.node;
    NodeId list_id = n.parent;
    if (list_id == INVALID_NODE) return false;
    Node& list = doc.get(list_id);
    if (list.id != list_id || list.kind != NodeKind::List) return false;
    NodeId list_parent = list.parent;
    if (list_parent == INVALID_NODE) return false;

    Node& lp = doc.get(list_parent);
    if (lp.id != list_parent) return false;

    auto iit = std::find(list.children.begin(), list.children.end(), item_id);
    if (iit != list.children.end()) list.children.erase(iit);
    n.kind = NodeKind::Paragraph;
    n.level = 0;
    n.parent = list_parent;

    if (list.children.empty()) {
      auto lit = std::find(lp.children.begin(), lp.children.end(), list_id);
      if (lit != lp.children.end()) {
        *lit = item_id;
      } else {
        lp.children.push_back(item_id);
      }
      list.parent = INVALID_NODE;
    } else {
      auto lit = std::find(lp.children.begin(), lp.children.end(), list_id);
      size_t insert_at =
          (lit != lp.children.end())
              ? static_cast<size_t>(lit - lp.children.begin()) + 1
              : lp.children.size();
      if (insert_at > lp.children.size()) insert_at = lp.children.size();
      lp.children.insert(
          lp.children.begin() + static_cast<std::ptrdiff_t>(insert_at),
          item_id);
      renumber_ordered_list(doc, list_id);
    }
    return true;
  }

  // Wrap: Paragraph / Heading / BlockQuote → ListItem under new List
  if (n.kind != NodeKind::Paragraph && n.kind != NodeKind::Heading &&
      n.kind != NodeKind::Header && n.kind != NodeKind::BlockQuote) {
    return false;
  }
  if (n.parent == INVALID_NODE) return false;

  NodeId block_id = caret.node;
  NodeId parent_id = n.parent;
  Node& parent = doc.get(parent_id);
  auto pit =
      std::find(parent.children.begin(), parent.children.end(), block_id);
  if (pit == parent.children.end()) return false;
  size_t idx = static_cast<size_t>(pit - parent.children.begin());

  NodeId list_id = doc.create(NodeKind::List, INVALID_NODE);
  Node& list = doc.get(list_id);
  list.level = ordered ? 1 : 0;
  list.parent = parent_id;

  n.kind = NodeKind::ListItem;
  n.level = ordered ? 1 : 0;
  n.parent = list_id;
  list.children.push_back(block_id);

  parent.children[idx] = list_id;
  return true;
}

bool indent_list_item(Document& doc, Caret& caret) {
  if (caret.node == INVALID_NODE) return false;
  Node& item = doc.get(caret.node);
  if (item.id != caret.node || item.kind != NodeKind::ListItem) return false;
  NodeId list_id = item.parent;
  if (list_id == INVALID_NODE) return false;
  Node& list = doc.get(list_id);
  if (list.id != list_id || list.kind != NodeKind::List) return false;

  auto it = std::find(list.children.begin(), list.children.end(), caret.node);
  if (it == list.children.begin() || it == list.children.end()) return false;
  NodeId prev_id = *(it - 1);
  Node& prev = doc.get(prev_id);
  if (prev.kind != NodeKind::ListItem) return false;

  // Prefer an existing nested List under the previous item
  NodeId nested = INVALID_NODE;
  for (NodeId c : prev.children) {
    if (doc.get(c).kind == NodeKind::List) {
      nested = c;
      break;
    }
  }
  if (nested == INVALID_NODE) {
    nested = doc.create(NodeKind::List, prev_id);
    Node& nl = doc.get(nested);
    nl.level = list.level;  // same ordered/unordered as outer
    nl.parent = prev_id;
  }

  list.children.erase(it);
  item.parent = nested;
  doc.get(nested).children.push_back(caret.node);
  doc.get(prev_id).expanded = true;  // the moved item stays in sight

  // Renumber both lists
  renumber_ordered_list(doc, list_id);
  renumber_ordered_list(doc, nested);
  return true;
}

bool outdent_list_item(Document& doc, Caret& caret) {
  if (caret.node == INVALID_NODE) return false;
  Node& item = doc.get(caret.node);
  if (item.id != caret.node || item.kind != NodeKind::ListItem) return false;
  NodeId nested_id = item.parent;
  if (nested_id == INVALID_NODE) return false;
  Node& nested = doc.get(nested_id);
  if (nested.id != nested_id || nested.kind != NodeKind::List) return false;
  NodeId host_item_id = nested.parent;
  if (host_item_id == INVALID_NODE) return false;
  Node& host_item = doc.get(host_item_id);
  if (host_item.id != host_item_id || host_item.kind != NodeKind::ListItem)
    return false;
  NodeId outer_id = host_item.parent;
  if (outer_id == INVALID_NODE) return false;
  Node& outer = doc.get(outer_id);
  if (outer.id != outer_id || outer.kind != NodeKind::List) return false;

  auto nit =
      std::find(nested.children.begin(), nested.children.end(), caret.node);
  if (nit == nested.children.end()) return false;
  nested.children.erase(nit);

  auto oit =
      std::find(outer.children.begin(), outer.children.end(), host_item_id);
  if (oit == outer.children.end()) return false;
  size_t insert_at = static_cast<size_t>(oit - outer.children.begin()) + 1;
  item.parent = outer_id;
  outer.children.insert(
      outer.children.begin() + static_cast<std::ptrdiff_t>(insert_at),
      caret.node);

  if (nested.children.empty()) {
    auto hit = std::find(host_item.children.begin(), host_item.children.end(),
                         nested_id);
    if (hit != host_item.children.end()) host_item.children.erase(hit);
    nested.parent = INVALID_NODE;
  } else {
    renumber_ordered_list(doc, nested_id);
  }
  renumber_ordered_list(doc, outer_id);
  return true;
}

static void copy_node_deep(Document& doc, NodeId src_id, NodeId new_parent,
                           NodeId& out_id) {
  const Node& src = doc.get(src_id);
  out_id = doc.create(src.kind, new_parent);
  Node& dst = doc.get(out_id);
  dst.level = src.level;
  dst.col_span = src.col_span;
  dst.row_span = src.row_span;
  dst.alt = src.alt;
  dst.src = src.src;
  dst.label = src.label;
  dst.tags = src.tags;
  dst.expanded = src.expanded;
  dst.summary = src.summary;
  dst.float_side = src.float_side;
  dst.align = src.align;
  dst.valign = src.valign;
  dst.cols = src.cols;
  dst.display_scale = src.display_scale;
  dst.spans = src.spans;
  for (NodeId cid : src.children) {
    NodeId child_copy = INVALID_NODE;
    copy_node_deep(doc, cid, out_id, child_copy);
  }
}

NodeId enclosing_stretch(const Document& doc, NodeId id) {
  while (id != INVALID_NODE) {
    const Node& n = doc.get(id);
    if (n.kind == NodeKind::Stretch) return id;
    id = n.parent;
  }
  return INVALID_NODE;
}

std::optional<NodeId> unwrap_stretch(Document& doc, NodeId block_or_stretch) {
  NodeId sid = enclosing_stretch(doc, block_or_stretch);
  if (sid == INVALID_NODE) return std::nullopt;
  Node& stretch = doc.get(sid);
  if (stretch.parent == INVALID_NODE) return std::nullopt;
  Node& parent = doc.get(stretch.parent);
  auto it = std::find(parent.children.begin(), parent.children.end(), sid);
  if (it == parent.children.end()) return std::nullopt;
  size_t idx = static_cast<size_t>(it - parent.children.begin());

  // A summary becomes ordinary blocks before the full text.
  std::vector<NodeId> kids;
  for (NodeId cid : stretch.children) {
    if (doc.get(cid).kind != NodeKind::Summary) {
      kids.push_back(cid);
      continue;
    }
    const std::vector<NodeId> blocks = doc.get(cid).children;
    doc.get(cid).children.clear();
    kids.insert(kids.end(), blocks.begin(), blocks.end());
  }
  stretch.children.clear();
  // Remove stretch from parent
  parent.children.erase(parent.children.begin() + static_cast<std::ptrdiff_t>(idx));
  // Insert children in its place
  for (size_t i = 0; i < kids.size(); ++i) {
    NodeId cid = kids[i];
    doc.get(cid).parent = parent.id;
    parent.children.insert(
        parent.children.begin() + static_cast<std::ptrdiff_t>(idx + i), cid);
  }
  if (kids.empty()) return std::nullopt;
  return kids.front();
}

bool wrap_block_in_stretch(Document& doc, NodeId block,
                           const std::string& summary) {
  if (block == INVALID_NODE) return false;
  Node& n = doc.get(block);
  if (n.parent == INVALID_NODE) return false;
  if (n.kind == NodeKind::Stretch || n.kind == NodeKind::Document) return false;

  NodeId parent = n.parent;
  Node& p = doc.get(parent);
  auto it = std::find(p.children.begin(), p.children.end(), block);
  if (it == p.children.end()) return false;
  size_t idx = static_cast<size_t>(it - p.children.begin());

  // Create stretch under same parent, then move block under it
  NodeId sid = doc.create(NodeKind::Stretch, INVALID_NODE);
  Node& stretch = doc.get(sid);
  stretch.parent = parent;
  stretch.expanded = false;
  if (!summary.empty()) {
    stretch.summary = summary;
  } else {
    std::string text;
    for (const auto& sp : n.spans) text += sp.text;
    if (text.size() > 48) text = text.substr(0, 48) + "…";
    stretch.summary = text.empty() ? "…" : text;
  }

  // Replace block with stretch in parent children
  p.children[idx] = sid;
  // Detach block from parent and attach under stretch
  n.parent = sid;
  stretch.children.push_back(block);
  return true;
}

static bool node_content_empty(const Node& n) {
  for (const auto& sp : n.spans) {
    if (!sp.text.empty()) return false;
  }
  return true;
}

// Renumber ordered-list items 1..N under a List node.
static void renumber_ordered_list(Document& doc, NodeId list_id) {
  if (list_id == INVALID_NODE) return;
  Node& list = doc.get(list_id);
  if (list.id != list_id || list.kind != NodeKind::List || list.level != 1)
    return;
  int num = 1;
  for (NodeId c : list.children) {
    Node& item = doc.get(c);
    if (item.id == c && item.kind == NodeKind::ListItem) {
      item.level = num++;
    }
  }
}

// Remove a child id from its parent’s children vector (does not destroy the node).
static bool detach_from_parent(Document& doc, NodeId id) {
  Node& n = doc.get(id);
  if (n.id != id || n.parent == INVALID_NODE) return false;
  Node& parent = doc.get(n.parent);
  if (parent.id != n.parent) return false;  // stale parent id
  auto it = std::find(parent.children.begin(), parent.children.end(), id);
  if (it == parent.children.end()) return false;
  parent.children.erase(it);
  n.parent = INVALID_NODE;
  return true;
}

bool split_block(Document& doc, Caret& caret) {
  if (caret.node == INVALID_NODE) return false;
  Node& n = doc.get(caret.node);
  if (n.id != caret.node) return false;
  if (!is_text_node_kind(n.kind)) return false;

  // Enter on an empty list item exits the list: drop the item and place a
  // fresh paragraph after the list (common editor behaviour).
  if (n.kind == NodeKind::ListItem && node_content_empty(n) &&
      caret.span_index == 0 && caret.char_index == 0) {
    NodeId item_id = caret.node;
    NodeId list_id = n.parent;
    if (list_id == INVALID_NODE) return false;
    Node& list = doc.get(list_id);
    if (list.kind != NodeKind::List) return false;

    // Remember list position before we possibly remove it.
    NodeId list_parent = list.parent;
    size_t list_index = 0;
    bool have_index = false;
    if (list_parent != INVALID_NODE) {
      Node& lp = doc.get(list_parent);
      auto lit = std::find(lp.children.begin(), lp.children.end(), list_id);
      if (lit != lp.children.end()) {
        list_index = static_cast<size_t>(lit - lp.children.begin());
        have_index = true;
      }
    }

    detach_from_parent(doc, item_id);

    // If the list is now empty, remove it and put a paragraph where it was.
    if (list.children.empty()) {
      detach_from_parent(doc, list_id);
      NodeId para = doc.create(NodeKind::Paragraph, INVALID_NODE);
      if (list_parent != INVALID_NODE) {
        Node& lp = doc.get(list_parent);
        doc.get(para).parent = list_parent;
        if (have_index && list_index <= lp.children.size()) {
          lp.children.insert(lp.children.begin() +
                                 static_cast<std::ptrdiff_t>(list_index),
                             para);
        } else {
          lp.children.push_back(para);
        }
      }
      caret.node = para;
      caret.span_index = 0;
      caret.char_index = 0;
      return true;
    }

    renumber_ordered_list(doc, list_id);

    NodeId para = doc.create(NodeKind::Paragraph, INVALID_NODE);
    if (!doc.insert_after(list_id, para)) {
      if (list_parent != INVALID_NODE) doc.add_child(list_parent, para);
      else return false;
    }
    caret.node = para;
    caret.span_index = 0;
    caret.char_index = 0;
    return true;
  }

  // Code blocks: Enter inserts a hard newline inside the block (layout
  // respects '\n'). Splitting into two CodeBlock siblings is rarely wanted.
  if (n.kind == NodeKind::CodeBlock) {
    insert_text(doc, caret, "\n");
    return true;
  }

  // Table cells: Enter inserts a new row after the current one, with the
  // same column count. Caret moves to the cell in the same column.
  // (Splitting into a sibling cell would skew the column grid.)
  if (n.kind == NodeKind::TableCell) {
    NodeId cell_id = caret.node;
    NodeId row_id = n.parent;
    if (row_id == INVALID_NODE || doc.get(row_id).kind != NodeKind::TableRow)
      return false;
    Node& row = doc.get(row_id);
    NodeId table_id = row.parent;
    if (table_id == INVALID_NODE || doc.get(table_id).kind != NodeKind::Table)
      return false;

    bool has_spans = false;
    for (NodeId rid : doc.get(table_id).children)
      if (doc.get(rid).kind == NodeKind::TableRow)
        for (NodeId cid : doc.get(rid).children) {
          const Node& cell = doc.get(cid);
          has_spans |= cell.kind == NodeKind::TableCell &&
                       (cell.col_span > 1 || cell.row_span > 1);
        }
    if (has_spans) {
      const TableGrid grid = build_table_grid(doc, table_id);
      size_t row_index = grid.rows.size(), target_col = 0;
      for (size_t r = 0; r < grid.rows.size(); ++r)
        if (grid.rows[r] == row_id) { row_index = r; break; }
      for (const TablePlacement& placement : grid.cells)
        if (placement.id == cell_id) { target_col = placement.col; break; }
      if (row_index == grid.rows.size() || grid.columns == 0) return false;
      const size_t insert_row = row_index + 1;
      std::vector<bool> occupied(grid.columns, false);
      for (const TablePlacement& placement : grid.cells) {
        if (placement.row > row_index || placement.row + placement.rows <= insert_row)
          continue;
        Node& spanning = doc.get(placement.id);
        spanning.row_span = std::min(65534, spanning.row_span + 1);
        for (size_t c = placement.col; c < placement.col + placement.cols; ++c)
          occupied[c] = true;
      }
      NodeId new_row = doc.create(NodeKind::TableRow, INVALID_NODE);
      if (!doc.insert_after(row_id, new_row)) doc.add_child(table_id, new_row);
      NodeId focus_cell = INVALID_NODE;
      size_t best_distance = grid.columns + 1;
      for (size_t c = 0; c < grid.columns; ++c) {
        if (occupied[c]) continue;
        NodeId nc = doc.create(NodeKind::TableCell, new_row);
        doc.append_text(nc, "");
        const size_t distance = c > target_col ? c - target_col : target_col - c;
        if (distance < best_distance) { focus_cell = nc; best_distance = distance; }
      }
      if (focus_cell != INVALID_NODE) {
        caret.node = focus_cell;
        caret.span_index = 0;
        caret.char_index = 0;
      }
      return true;
    }

    // Column index of the current cell among TableCell siblings
    size_t col = 0;
    size_t n_cols = 0;
    for (NodeId c : row.children) {
      if (doc.get(c).kind != NodeKind::TableCell) continue;
      if (c == cell_id) col = n_cols;
      ++n_cols;
    }
    if (n_cols == 0) return false;

    NodeId new_row = doc.create(NodeKind::TableRow, INVALID_NODE);
    if (!doc.insert_after(row_id, new_row)) {
      doc.add_child(table_id, new_row);
    }
    NodeId focus_cell = INVALID_NODE;
    for (size_t i = 0; i < n_cols; ++i) {
      NodeId nc = doc.create(NodeKind::TableCell, new_row);
      // Preserve header-ness only for the first body? New rows are body cells.
      doc.append_text(nc, "");
      if (i == col) focus_cell = nc;
    }
    if (focus_cell == INVALID_NODE) return false;
    caret.node = focus_cell;
    caret.span_index = 0;
    caret.char_index = 0;
    return true;
  }

  // Header / legacy Heading: Enter starts body text (Paragraph sibling), not
  // another title — matches article/section writing flow.
  NodeKind sibling_kind = n.kind;
  if (n.kind == NodeKind::Header || n.kind == NodeKind::Heading)
    sibling_kind = NodeKind::Paragraph;

  // Create a new sibling of the same kind (ListItem stays a ListItem).
  NodeId new_id = doc.create(sibling_kind, INVALID_NODE);  // parent set by insert_after
  Node& neu = doc.get(new_id);
  if (sibling_kind == n.kind)
    neu.level = n.level;
  else
    neu.level = 0;

  // Move spans after the caret into the new node
  if (!n.spans.empty() && caret.span_index < n.spans.size()) {
    InlineSpan& cur = n.spans[caret.span_index];
    size_t byte_off = utf8_byte_offset(cur.text, caret.char_index);

    // Right half of current span
    InlineSpan right;
    right.kind = cur.kind;
    right.href = cur.href;
    right.target = cur.target;
    right.text = cur.text.substr(byte_off);
    cur.text.erase(byte_off);

    // Collect remaining spans
    std::vector<InlineSpan> moved;
    if (!right.text.empty()) moved.push_back(std::move(right));
    for (size_t i = caret.span_index + 1; i < n.spans.size(); ++i) {
      moved.push_back(std::move(n.spans[i]));
    }
    n.spans.resize(caret.span_index + 1);
    // Drop empty trailing span
    if (!n.spans.empty() && n.spans.back().text.empty() && n.spans.size() > 1) {
      n.spans.pop_back();
    }
    neu.spans = std::move(moved);
  }

  if (!doc.insert_after(caret.node, new_id)) {
    // Fallback: add as child of parent
    if (n.parent != INVALID_NODE) {
      doc.add_child(n.parent, new_id);
    } else {
      return false;
    }
  }

  // Ordered lists: renumber so the new item and following ones stay sequential.
  if (n.kind == NodeKind::ListItem && n.parent != INVALID_NODE) {
    renumber_ordered_list(doc, n.parent);
  }

  caret.node = new_id;
  caret.span_index = 0;
  caret.char_index = 0;
  return true;
}

// Drop empty inline spans; keep the node itself (may be an empty paragraph).
static void compact_spans(Node& n) {
  // Keep empty-text spans that still carry an href (link/cite with no label).
  n.spans.erase(std::remove_if(n.spans.begin(), n.spans.end(),
                               [](const InlineSpan& s) {
                                 return s.text.empty() && s.href.empty();
                               }),
                n.spans.end());
}

static void erase_range_in_node(Node& n, size_t from_span, size_t from_ch,
                                size_t to_span, size_t to_ch) {
  if (n.spans.empty()) return;
  auto erase_in_span = [&](size_t si, size_t from, size_t to) {
    if (si >= n.spans.size()) return;
    InlineSpan& sp = n.spans[si];
    size_t from_b = utf8_byte_offset(sp.text, from);
    size_t to_b = utf8_byte_offset(sp.text, to);
    if (to_b > from_b) sp.text.erase(from_b, to_b - from_b);
  };
  if (from_span == to_span) {
    erase_in_span(from_span, from_ch, to_ch);
    return;
  }
  size_t start_len = utf8_char_count(n.spans[from_span].text);
  erase_in_span(from_span, from_ch, start_len);
  for (size_t si = from_span + 1; si < to_span && si < n.spans.size(); ++si) {
    n.spans[si].text.clear();
  }
  if (to_span < n.spans.size()) {
    erase_in_span(to_span, 0, to_ch);
  }
}

void delete_selection(Document& doc, Selection& sel) {
  if (sel.empty()) return;
  redirect_transclude_caret(doc, sel.anchor);
  redirect_transclude_caret(doc, sel.focus);
  if (doc.get(sel.focus.node).kind == NodeKind::Transclude) return;
  Caret a = sel.anchor;
  Caret b = sel.focus;
  if (caret_cmp(doc, a, b) > 0) std::swap(a, b);

  if (a.node == b.node) {
    Node& n = doc.get(a.node);
    if (n.id != a.node) return;
    erase_range_in_node(n, a.span_index, a.char_index, b.span_index, b.char_index);
    compact_spans(n);
    sel.anchor = sel.focus = a;
    return;
  }

  // Multi-node: clear from caret a to end of start node, clear full middle
  // text nodes, clear from start of end node to caret b.
  std::vector<NodeId> nodes;
  if (doc.root != INVALID_NODE) collect_text_nodes(doc, doc.root, nodes);

  auto rank = [&](NodeId id) -> size_t {
    auto it = std::find(nodes.begin(), nodes.end(), id);
    return it == nodes.end() ? nodes.size() : static_cast<size_t>(it - nodes.begin());
  };
  size_t ra = rank(a.node);
  size_t rb = rank(b.node);
  if (ra > rb) {
    std::swap(a, b);
    std::swap(ra, rb);
  }

  // Start node: from a to end
  {
    Node& n = doc.get(a.node);
    if (!n.spans.empty()) {
      size_t last = n.spans.size() - 1;
      size_t last_len = utf8_char_count(n.spans[last].text);
      erase_range_in_node(n, a.span_index, a.char_index, last, last_len);
    }
    compact_spans(n);
  }
  // Middle nodes: detach emptied text blocks (leave start/end anchors)
  for (size_t i = ra + 1; i < rb && i < nodes.size(); ++i) {
    NodeId mid = nodes[i];
    doc.get(mid).spans.clear();
    detach_from_parent(doc, mid);
  }
  // End node: from start to b
  {
    Node& n = doc.get(b.node);
    if (!n.spans.empty()) {
      erase_range_in_node(n, 0, 0, b.span_index, b.char_index);
    }
    compact_spans(n);
  }

  sel.anchor = sel.focus = a;
}

// ---- Movement ----

bool move_left(Document& doc, Caret& caret) {
  if (caret.node == INVALID_NODE) return false;
  Node& n = doc.get(caret.node);
  if (n.id != caret.node) return false;
  if (caret.char_index > 0) {
    --caret.char_index;
    return true;
  }
  if (caret.span_index > 0 && !n.spans.empty()) {
    if (caret.span_index > n.spans.size())
      caret.span_index = n.spans.size();
    --caret.span_index;
    caret.char_index = utf8_char_count(n.spans[caret.span_index].text);
    return true;
  }
  return false;
}

bool move_right(Document& doc, Caret& caret) {
  if (caret.node == INVALID_NODE) return false;
  Node& n = doc.get(caret.node);
  if (n.id != caret.node) return false;
  if (n.spans.empty() || caret.span_index >= n.spans.size()) return false;
  size_t len = utf8_char_count(n.spans[caret.span_index].text);
  if (caret.char_index < len) {
    ++caret.char_index;
    return true;
  }
  if (caret.span_index + 1 < n.spans.size()) {
    ++caret.span_index;
    caret.char_index = 0;
    return true;
  }
  return false;
}

static bool is_word_char(uint32_t cp) {
  if (cp >= '0' && cp <= '9') return true;
  if (cp >= 'A' && cp <= 'Z') return true;
  if (cp >= 'a' && cp <= 'z') return true;
  if (cp == '_' || cp >= 0x80) return true;
  return false;
}

static uint32_t char_at(const Node& n, size_t span, size_t ch) {
  if (span >= n.spans.size()) return 0;
  const std::string& t = n.spans[span].text;
  size_t bi = utf8_byte_offset(t, ch);
  auto [cp, len] = decode_cp(t, bi);
  return cp;
}

bool advance_caret(Document& doc, Caret& caret, size_t n) {
  for (size_t i = 0; i < n; ++i) {
    if (!move_right(doc, caret)) return false;
  }
  return true;
}

void select_node(Document& doc, Selection& sel, NodeId node) {
  if (node == INVALID_NODE) return;
  const Node& n = doc.get(node);
  if (n.id != node) return;
  if (!is_text_node_kind(n.kind)) return;
  sel.anchor = {node, 0, 0};
  sel.focus = {node, 0, 0};
  if (n.spans.empty()) return;
  sel.focus.span_index = n.spans.size() - 1;
  sel.focus.char_index = utf8_char_count(n.spans.back().text);
}

static Selection subtree_selection(const Document& doc, NodeId root) {
  std::vector<NodeId> nodes;
  collect_text_nodes(doc, root, nodes);
  if (nodes.empty()) return {};
  Selection range{{nodes.front(), 0, 0}, {nodes.back(), 0, 0}};
  const Node& last = doc.get(range.focus.node);
  if (!last.spans.empty()) {
    range.focus.span_index = last.spans.size() - 1;
    range.focus.char_index = utf8_char_count(last.spans.back().text);
  }
  return range;
}

void expand_selection(Document& doc, Selection& sel) {
  const auto grows = [&](const Selection& range) {
    return !range.empty() &&
           !(range.anchor == sel.anchor && range.focus == sel.focus) &&
           !(range.anchor == sel.focus && range.focus == sel.anchor);
  };
  if (sel.anchor.node == sel.focus.node) {
    Selection block;
    select_node(doc, block, sel.focus.node);
    if (grows(block)) {
      sel = block;
      return;
    }
  }

  std::unordered_set<NodeId> ancestors;
  for (NodeId id = sel.anchor.node; id != INVALID_NODE; id = doc.get(id).parent)
    ancestors.insert(id);

  // The first shared ancestor contains both endpoints, regardless of direction.
  for (NodeId id = sel.focus.node; id != INVALID_NODE; id = doc.get(id).parent) {
    if (!ancestors.contains(id)) continue;
    Selection range = subtree_selection(doc, id);
    if (grows(range)) {
      sel = range;
      return;
    }
    if (id == doc.root) return;
  }
  select_all(doc, sel);
}

void select_all(Document& doc, Selection& sel) {
  sel = subtree_selection(doc, doc.root);
}

// The character right after / before a caret inside its node, stepping
// over span boundaries; false at the node's end / start.
static bool char_after(const Node& n, Caret c, uint32_t& cp) {
  while (c.span_index + 1 < n.spans.size() &&
         c.char_index >= utf8_char_count(n.spans[c.span_index].text)) {
    ++c.span_index;
    c.char_index = 0;
  }
  if (c.span_index >= n.spans.size() ||
      c.char_index >= utf8_char_count(n.spans[c.span_index].text))
    return false;
  cp = char_at(n, c.span_index, c.char_index);
  return true;
}

static bool char_before(const Node& n, Caret c, uint32_t& cp) {
  if (n.spans.empty()) return false;
  if (c.span_index >= n.spans.size()) {
    c.span_index = n.spans.size() - 1;
    c.char_index = utf8_char_count(n.spans[c.span_index].text);
  }
  while (c.char_index == 0 && c.span_index > 0) {
    --c.span_index;
    c.char_index = utf8_char_count(n.spans[c.span_index].text);
  }
  if (c.char_index == 0) return false;
  cp = char_at(n, c.span_index, c.char_index - 1);
  return true;
}

// 0 = word, 1 = space, 2 = other (punctuation, symbols).
static int char_class(uint32_t cp) {
  if (is_word_char(cp)) return 0;
  if (cp == ' ' || cp == '\t' || cp == '\n' || cp == '\r') return 1;
  return 2;
}

void select_word_at(Document& doc, Selection& sel) {
  if (sel.focus.node == INVALID_NODE) return;
  const Node& n = doc.get(sel.focus.node);
  if (n.id != sel.focus.node) return;
  Caret c = sel.focus;
  // The caret sits between two characters: take the run of the one after
  // it (the click landed at the start of that word), unless only the one
  // before it is a word character (click at a word's end).
  uint32_t after = 0, before = 0;
  bool has_after = char_after(n, c, after);
  bool has_before = char_before(n, c, before);
  int cls;
  if (has_after && (char_class(after) == 0 || !has_before ||
                    char_class(before) != 0))
    cls = char_class(after);
  else if (has_before)
    cls = char_class(before);
  else
    return;
  // Step over one character, skipping empty span boundaries first.
  auto step_left = [&](Caret& k) {
    while (k.char_index == 0 && k.span_index > 0) {
      --k.span_index;
      k.char_index = utf8_char_count(n.spans[k.span_index].text);
    }
    if (k.char_index > 0) --k.char_index;
  };
  auto step_right = [&](Caret& k) {
    while (k.span_index + 1 < n.spans.size() &&
           k.char_index >= utf8_char_count(n.spans[k.span_index].text)) {
      ++k.span_index;
      k.char_index = 0;
    }
    ++k.char_index;
  };
  Caret start = c, end = c;
  uint32_t cp = 0;
  while (char_before(n, start, cp) && char_class(cp) == cls) step_left(start);
  while (char_after(n, end, cp) && char_class(cp) == cls) step_right(end);
  sel.anchor = start;
  sel.focus = end;
}



bool move_word_left(Document& doc, Caret& caret) {
  if (caret.node == INVALID_NODE) return false;
  if (!move_left(doc, caret)) {
    if (!move_to_prev_node(doc, caret)) return false;
  }
  // Skip non-word to the left
  while (!(caret.span_index == 0 && caret.char_index == 0)) {
    Caret prev = caret;
    if (!move_left(doc, prev) || prev.node != caret.node) break;
    uint32_t cp = char_at(doc.get(prev.node), prev.span_index, prev.char_index);
    if (is_word_char(cp)) break;
    caret = prev;
  }
  // Skip word chars to the left
  while (!(caret.span_index == 0 && caret.char_index == 0)) {
    Caret prev = caret;
    if (!move_left(doc, prev) || prev.node != caret.node) break;
    uint32_t cp = char_at(doc.get(prev.node), prev.span_index, prev.char_index);
    if (!is_word_char(cp)) break;
    caret = prev;
  }
  return true;
}

bool move_word_right(Document& doc, Caret& caret) {
  if (caret.node == INVALID_NODE) return false;
  auto at_end = [&](const Node& n) {
    if (n.spans.empty()) return true;
    size_t last = n.spans.size() - 1;
    return caret.span_index >= last &&
           caret.char_index >= utf8_char_count(n.spans[last].text);
  };
  Node* n = &doc.get(caret.node);
  while (!at_end(*n)) {
    uint32_t cp = char_at(*n, caret.span_index, caret.char_index);
    if (is_word_char(cp)) break;
    if (!move_right(doc, caret)) {
      if (!move_to_next_node(doc, caret)) return true;
      n = &doc.get(caret.node);
      break;
    }
  }
  n = &doc.get(caret.node);
  while (!at_end(*n)) {
    uint32_t cp = char_at(*n, caret.span_index, caret.char_index);
    if (!is_word_char(cp)) break;
    if (!move_right(doc, caret)) {
      move_to_next_node(doc, caret);
      break;
    }
  }
  return true;
}

std::optional<Caret> jump_to_href(const Document& doc, const std::string& href) {
  NodeId id = find_anchor_node(doc, href);
  if (id == INVALID_NODE) return std::nullopt;
  return Caret{id, 0, 0};
}

std::vector<FootnoteMark> visible_footnote_marks(const Document& doc,
                                                 const LayoutResult& layout,
                                                 float top, float bottom) {
  std::vector<FootnoteMark> marks;
  std::unordered_set<std::string> shown;  // Footnote blocks in the band
  for (const LayoutBox& b : layout.boxes) {
    if (b.y > bottom || b.y + b.height < top) continue;
    const Node& n = doc.get(b.node);
    if (n.id == b.node && n.kind == NodeKind::Footnote)
      shown.insert(ascii_lower(n.label));
  }
  NodeId last_node = INVALID_NODE;
  size_t last_span = 0;
  for (size_t gi = 0; gi < layout.glyphs.size(); ++gi) {
    const PositionedGlyph& g = layout.glyphs[gi];
    if (g.kind != InlineKind::FootnoteRef || g.node == INVALID_NODE) continue;
    if (g.y < top || g.y > bottom) continue;
    if (g.node == last_node && g.span_index == last_span) continue;
    last_node = g.node;
    last_span = g.span_index;
    const Node& n = doc.get(g.node);
    if (n.id != g.node || g.span_index >= n.spans.size()) continue;
    const std::string& key = n.spans[g.span_index].href;
    if (key.empty() || shown.count(ascii_lower(key))) continue;
    auto it = std::find_if(marks.begin(), marks.end(),
                           [&](const FootnoteMark& m) { return m.key == key; });
    if (it == marks.end())
      marks.push_back({key, g.y, gi});
    else if (g.y < it->y) {
      it->y = g.y;
      it->glyph = gi;
    }
  }
  return marks;
}

std::vector<std::string> visible_footnote_keys(const Document& doc,
                                               const LayoutResult& layout,
                                               float top, float bottom) {
  std::vector<std::string> keys;
  for (auto& m : visible_footnote_marks(doc, layout, top, bottom))
    keys.push_back(std::move(m.key));
  return keys;
}

FootnoteStripFit fit_footnote_strip(const std::vector<float>& mark_top,
                                    const std::vector<float>& mark_bottom,
                                    const std::vector<float>& strip_h,
                                    float bottom, float max_h) {
  const size_t m = std::min({mark_top.size(), mark_bottom.size(),
                             strip_h.empty() ? 0 : strip_h.size() - 1});
  if (m == 0) return {};
  std::vector<float> low(m);  // lowest bottom among marks [0, i]
  for (size_t i = 0; i < m; ++i)
    low[i] = i ? std::max(low[i - 1], mark_bottom[i]) : mark_bottom[i];
  for (size_t n = m; n >= 1; --n) {
    float lo = strip_h[n];
    if (n < m) lo = std::max(lo, bottom - mark_top[n]);
    const float hi = std::min(max_h, bottom - low[n - 1]);
    if (lo <= hi) return {n, lo};
  }
  // The notes overflow the strip: at its full height, the marks above it.
  size_t n = 0;
  while (n < m && low[n] <= bottom - max_h) ++n;
  if (n == 0) return {m, strip_h[m]};
  return {n, std::min(max_h, strip_h[n])};
}

static NodeId copy_subtree(const Document& src, NodeId id, Document& dst,
                           NodeId parent) {
  const Node& n = src.get(id);
  if (n.id != id) return INVALID_NODE;
  const NodeId c = dst.create(n.kind, parent);
  Node copy = n;
  copy.id = c;
  copy.parent = parent;
  copy.children.clear();
  dst.get(c) = std::move(copy);
  for (NodeId child : n.children) copy_subtree(src, child, dst, c);
  return c;
}

Document extract_footnotes(const Document& doc,
                           const std::vector<std::string>& keys,
                           std::vector<NodeId>* sources) {
  Document out;
  out.create(NodeKind::Document);
  for (const std::string& key : keys) {
    const NodeId fn = find_footnote(doc, key);
    if (fn == INVALID_NODE) continue;
    copy_subtree(doc, fn, out, out.root);
    if (sources) sources->push_back(fn);
  }
  return out;
}

std::vector<size_t> balance_columns(const std::vector<float>& heights,
                                    size_t columns) {
  const size_t m = heights.size();
  const size_t n = std::min(columns, m);
  if (n == 0) return {};
  std::vector<float> sum(m + 1, 0.f);  // prefix sums
  for (size_t i = 0; i < m; ++i) sum[i + 1] = sum[i] + heights[i];
  // best[c][j]: tallest run when items [0, j) fill c + 1 runs; cut[c][j] the
  // first item of the last of those runs.
  constexpr float kInf = 1e30f;
  std::vector<std::vector<float>> best(n, std::vector<float>(m + 1, kInf));
  std::vector<std::vector<size_t>> cut(n, std::vector<size_t>(m + 1, 0));
  for (size_t j = 1; j <= m; ++j) best[0][j] = sum[j];
  for (size_t c = 1; c < n; ++c)
    for (size_t j = c + 1; j <= m; ++j)
      for (size_t i = c; i < j; ++i) {
        const float v = std::max(best[c - 1][i], sum[j] - sum[i]);
        if (v < best[c][j]) {
          best[c][j] = v;
          cut[c][j] = i;
        }
      }
  std::vector<size_t> starts(n, 0);
  size_t j = m;
  for (size_t c = n - 1; c > 0; --c) {
    starts[c] = cut[c][j];
    j = starts[c];
  }
  return starts;
}

std::optional<std::string> link_preview_text(const Document& doc,
                                            const std::string& href) {
  if (href.empty() || href[0] != '#') return std::nullopt;
  auto dest = jump_to_href(doc, href);
  if (!dest) return std::nullopt;
  std::string text = node_text(doc, dest->node);
  // Collapse internal whitespace for a single-line tooltip.
  std::string compact;
  compact.reserve(text.size());
  bool space = false;
  for (char c : text) {
    if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
      space = true;
      continue;
    }
    if (space && !compact.empty()) compact.push_back(' ');
    space = false;
    compact.push_back(c);
  }
  constexpr size_t kMax = 80;
  if (compact.size() > kMax) {
    // Truncate on a UTF-8 boundary.
    size_t cut = kMax;
    while (cut > 0 &&
           (static_cast<unsigned char>(compact[cut]) & 0xc0) == 0x80)
      --cut;
    compact.resize(cut);
    compact += "…";
  }
  if (compact.empty()) return std::string{"(empty)"};
  return compact;
}

std::optional<LinkHit> hit_test_link_ex(const Document& doc,
                                        const LayoutResult& layout,
                                        float mx, float my, float scroll_y) {
  const float adj_y = my + scroll_y;
  // Inline images: their link, else the image itself (opens the viewer).
  for (const PositionedImage& im : layout.images) {
    if (!im.in_text || mx < im.x || mx > im.x + im.width || adj_y < im.y ||
        adj_y > im.y + im.height)
      continue;
    const Node& n = doc.get(im.node);
    if (im.span_index >= n.spans.size()) continue;
    const InlineSpan& sp = n.spans[im.span_index];
    LinkHit hit;
    hit.kind = InlineKind::Link;
    hit.rel = sp.rel;
    hit.node = im.node;
    hit.span_index = im.span_index;
    hit.href = sp.href.empty() ? sp.src : sp.href;
    if (im.auto_link != 0 && im.auto_link <= layout.auto_links.size()) {
      hit.auto_link = im.auto_link;
      hit.href = layout.auto_links[im.auto_link - 1];
      hit.rel.clear();
    }
    if (hit.href.empty()) continue;
    return hit;
  }
  // Same run of a link on one line (kind, span, auto link, baseline).
  auto same_run = [&](const PositionedGlyph& a, const PositionedGlyph& b) {
    return a.kind == b.kind && a.node == b.node &&
           a.span_index == b.span_index && a.auto_link == b.auto_link &&
           std::abs(a.y - b.y) < 0.5f;
  };
  std::vector<uint32_t> near;
  glyphs_in_band(layout, adj_y - 18.f - 0.5f, adj_y + 18.f + 0.5f, near);
  for (uint32_t i : near) {
    const auto& g = layout.glyphs[i];
    if (g.kind != InlineKind::Link && g.kind != InlineKind::Cite &&
        g.kind != InlineKind::FootnoteRef)
      continue;
    // Not the start of its run: tested with the run's first glyph.
    if (i > 0 && same_run(layout.glyphs[i - 1], g)) continue;
    // One rect per line: a wrapped link continues as a new run on the
    // next line, tested on its own.
    float x0 = g.x;
    float x1 = x0 + std::max(1.f, g.advance);
    size_t j = i;
    while (j + 1 < layout.glyphs.size() &&
           same_run(layout.glyphs[j + 1], g)) {
      ++j;
      x1 = layout.glyphs[j].x + std::max(1.f, layout.glyphs[j].advance);
    }
    float y0 = g.y - 18.f;
    float y1 = g.y + 6.f;
    if (mx >= x0 && mx <= x1 && adj_y >= y0 && adj_y <= y1) {
      const Node& n = doc.get(g.node);
      if (g.auto_link != 0 && g.auto_link <= layout.auto_links.size()) {
        // A URL in plain text: the target is the text itself.
        LinkHit hit;
        hit.kind = InlineKind::Link;
        hit.node = g.node;
        hit.span_index = g.span_index;
        hit.auto_link = g.auto_link;
        hit.href = layout.auto_links[g.auto_link - 1];
        return hit;
      }
      if (g.span_index < n.spans.size()) {
        const auto& sp = n.spans[g.span_index];
        LinkHit hit;
        hit.kind = sp.kind;
        hit.rel = sp.rel;
        hit.node = g.node;
        hit.span_index = g.span_index;
        if (sp.kind == InlineKind::FootnoteRef) {
          hit.href = footnote_href(sp.href);
        } else if (sp.kind == InlineKind::Cite) {
          if (!sp.href.empty() && sp.href[0] == '#')
            hit.href = sp.href;
          else
            hit.href = std::string("#") + sp.href;
        } else {
          hit.href = sp.href;
        }
        return hit;
      }
    }
  }
  return std::nullopt;
}

std::optional<std::string> hit_test_link(const Document& doc,
                                         const LayoutResult& layout,
                                         float mx, float my, float scroll_y) {
  auto hit = hit_test_link_ex(doc, layout, mx, my, scroll_y);
  if (!hit) return std::nullopt;
  return hit->href;
}

std::optional<std::string> hit_test_timestamp(const Document& doc,
                                              const LayoutResult& layout,
                                              float mx, float my,
                                              float scroll_y) {
  const float y = my + scroll_y;
  std::vector<uint32_t> near;
  glyphs_in_band(layout, y - 6.f, y + 18.f, near);
  for (uint32_t i : near) {
    const auto& g = layout.glyphs[i];
    if (g.node == INVALID_NODE || y < g.y - 18.f || y > g.y + 6.f ||
        mx < g.x || mx > g.x + std::max(8.f, g.advance))
      continue;
    const Node& n = doc.get(g.node);
    if (g.span_index >= n.spans.size()) continue;
    if (!n.spans[g.span_index].datetime.empty())
      return n.spans[g.span_index].datetime;
  }
  return std::nullopt;
}

static bool move_vertical(const LayoutResult& layout, Caret& caret,
                          float preferred_x, int direction) {
  const auto pos = caret_screen_pos(layout, caret, 0.f, 0.f);
  if (!pos.valid) return false;

  float target_distance = std::numeric_limits<float>::max();
  for (const auto& g : layout.glyphs) {
    if (g.node == INVALID_NODE) continue;
    const float distance = direction * (g.y - pos.y);
    if (distance > 0.5f && distance < target_distance)
      target_distance = distance;
  }

  float best_dx = std::numeric_limits<float>::max();
  std::optional<Caret> best;
  for (const auto& g : layout.glyphs) {
    if (g.node == INVALID_NODE) continue;
    const float distance = direction * (g.y - pos.y);
    if (std::abs(distance - target_distance) > 0.5f) continue;
    const float dx = std::abs(g.x - preferred_x);
    if (dx < best_dx) {
      best_dx = dx;
      best = Caret{g.node, g.span_index, g.char_index};
    }
  }
  if (!best) return false;
  caret = *best;
  return true;
}

bool move_up(const LayoutResult& layout, Caret& caret, float preferred_x) {
  return move_vertical(layout, caret, preferred_x, -1);
}

bool move_down(const LayoutResult& layout, Caret& caret, float preferred_x) {
  return move_vertical(layout, caret, preferred_x, 1);
}

bool move_to_prev_node(Document& doc, Caret& caret) {
  std::vector<NodeId> nodes;
  if (doc.root != INVALID_NODE) collect_text_nodes(doc, doc.root, nodes);
  auto it = std::find(nodes.begin(), nodes.end(), caret.node);
  if (it == nodes.begin() || it == nodes.end()) return false;
  --it;
  caret.node = *it;
  caret.span_index = 0;
  caret.char_index = 0;
  return true;
}

bool move_to_next_node(Document& doc, Caret& caret) {
  std::vector<NodeId> nodes;
  if (doc.root != INVALID_NODE) collect_text_nodes(doc, doc.root, nodes);
  auto it = std::find(nodes.begin(), nodes.end(), caret.node);
  if (it == nodes.end() || (it + 1) == nodes.end()) return false;
  ++it;
  caret.node = *it;
  caret.span_index = 0;
  caret.char_index = 0;
  return true;
}

bool move_to_document_start(Document& doc, Caret& caret) {
  std::vector<NodeId> nodes;
  if (doc.root != INVALID_NODE) collect_text_nodes(doc, doc.root, nodes);
  if (nodes.empty()) return false;
  caret.node = nodes.front();
  caret.span_index = 0;
  caret.char_index = 0;
  return true;
}

bool move_to_document_end(Document& doc, Caret& caret) {
  std::vector<NodeId> nodes;
  if (doc.root != INVALID_NODE) collect_text_nodes(doc, doc.root, nodes);
  if (nodes.empty()) return false;
  caret.node = nodes.back();
  const Node& n = doc.get(caret.node);
  if (n.spans.empty()) {
    caret.span_index = 0;
    caret.char_index = 0;
  } else {
    caret.span_index = n.spans.size() - 1;
    caret.char_index = utf8_char_count(n.spans.back().text);
  }
  return true;
}

void ensure_valid_caret(Document& doc, Caret& caret) {
  if (caret.node != INVALID_NODE) {
    const Node& n = doc.get(caret.node);
    // Reject free/deleted slots and non-text kinds
    if (n.id == caret.node && is_text_node_kind(n.kind)) {
      if (n.spans.empty()) {
        caret.span_index = 0;
        caret.char_index = 0;
        return;
      }
      if (caret.span_index >= n.spans.size()) {
        caret.span_index = n.spans.size() - 1;
        caret.char_index = utf8_char_count(n.spans.back().text);
      } else {
        const size_t max_ch =
            utf8_char_count(n.spans[caret.span_index].text);
        if (caret.char_index > max_ch) caret.char_index = max_ch;
      }
      return;
    }
  }
  std::vector<NodeId> nodes;
  if (doc.root != INVALID_NODE) collect_text_nodes(doc, doc.root, nodes);
  if (!nodes.empty()) {
    caret.node = nodes.front();
    caret.span_index = 0;
    caret.char_index = 0;
    return;
  }
  // Empty document: seed a paragraph so typing can resume.
  if (doc.root == INVALID_NODE) {
    doc.root = doc.create(NodeKind::Document);
  }
  NodeId para = doc.create(NodeKind::Paragraph, doc.root);
  caret.node = para;
  caret.span_index = 0;
  caret.char_index = 0;
}


std::string node_text(const Document& doc, NodeId id) {
  return plain_text(doc, id);
}

void paste_plain_text(Document& doc, Caret& caret, const std::string& text) {
  if (text.empty() || caret.node == INVALID_NODE) return;
  redirect_transclude_caret(doc, caret);
  if (doc.get(caret.node).kind == NodeKind::Transclude) return;

  // Normalize newlines
  std::string norm;
  norm.reserve(text.size());
  for (size_t i = 0; i < text.size(); ++i) {
    if (text[i] == '\r') {
      if (i + 1 < text.size() && text[i + 1] == '\n') continue;
      norm.push_back('\n');
    } else {
      norm.push_back(text[i]);
    }
  }

  // Code blocks keep literal newlines (and tabs); do not paragraph-split.
  if (doc.get(caret.node).kind == NodeKind::CodeBlock) {
    insert_text(doc, caret, norm);
    return;
  }

  // Split on blank lines into paragraph chunks
  std::vector<std::string> chunks;
  size_t i = 0;
  while (i < norm.size()) {
    while (i < norm.size() && norm[i] == '\n') ++i;  // skip leading blanks
    if (i >= norm.size()) break;
    size_t start = i;
    while (i < norm.size()) {
      if (norm[i] == '\n' && i + 1 < norm.size() && norm[i + 1] == '\n') break;
      ++i;
    }
    std::string chunk = norm.substr(start, i - start);
    // Single newlines → spaces
    for (char& c : chunk) {
      if (c == '\n' || c == '\t') c = ' ';
    }
    // Collapse runs of spaces
    std::string cleaned;
    bool prev_space = false;
    for (char c : chunk) {
      if (c == ' ') {
        if (!prev_space) cleaned.push_back(' ');
        prev_space = true;
      } else {
        cleaned.push_back(c);
        prev_space = false;
      }
    }
    // Trim
    while (!cleaned.empty() && cleaned.front() == ' ') cleaned.erase(cleaned.begin());
    while (!cleaned.empty() && cleaned.back() == ' ') cleaned.pop_back();
    if (!cleaned.empty()) chunks.push_back(std::move(cleaned));
    while (i < norm.size() && norm[i] == '\n') ++i;
  }

  if (chunks.empty()) return;

  // First chunk into the current caret position
  insert_text(doc, caret, chunks[0]);

  // Remaining chunks → new sibling paragraphs
  for (size_t ci = 1; ci < chunks.size(); ++ci) {
    if (!insert_sibling_after(doc, caret, NodeKind::Paragraph)) {
      // Fallback: append with separators
      insert_text(doc, caret, "\n\n");
      insert_text(doc, caret, chunks[ci]);
      continue;
    }
    insert_text(doc, caret, chunks[ci]);
  }
}

bool document_has_headings(const Document& doc) {
  if (doc.root == INVALID_NODE) return false;
  std::vector<NodeId> stack{doc.root};
  while (!stack.empty()) {
    const NodeId id = stack.back();
    stack.pop_back();
    if (id == INVALID_NODE || id >= doc.next_id) continue;
    const Node& n = doc.get(id);
    if (n.id != id) continue;
    if (n.kind == NodeKind::Heading || n.kind == NodeKind::Header) return true;
    stack.insert(stack.end(), n.children.begin(), n.children.end());
  }
  return false;
}

DocStats document_stats(const Document& doc) {
  DocStats s;
  std::vector<NodeId> nodes;
  if (doc.root != INVALID_NODE) collect_text_nodes(doc, doc.root, nodes);
  for (NodeId id : nodes) {
    const Node& n = doc.get(id);
    if (n.kind == NodeKind::Heading || n.kind == NodeKind::Header)
      ++s.headings;
    ++s.text_blocks;
    const std::string t = node_text(doc, id);
    s.chars += t.size();
    bool in_word = false;
    for (unsigned char c : t) {
      const bool ws = (c == ' ' || c == '\t' || c == '\n' || c == '\r');
      if (ws) {
        in_word = false;
      } else if (!in_word) {
        in_word = true;
        ++s.words;
      }
    }
  }
  return s;
}

namespace {

// Split plain text into words with [begin,end) character indices.
struct WordTok {
  std::string text;
  size_t begin = 0;
  size_t end = 0;
};

std::vector<WordTok> tokenize_words(const std::string& s) {
  std::vector<WordTok> out;
  size_t i = 0;
  const size_t n = s.size();
  auto is_word = [](unsigned char c) {
    return std::isalnum(c) || c == '_' || c >= 0x80;
  };
  while (i < n) {
    while (i < n && !is_word(static_cast<unsigned char>(s[i]))) ++i;
    if (i >= n) break;
    size_t start = i;
    while (i < n && is_word(static_cast<unsigned char>(s[i]))) ++i;
    WordTok t;
    t.text = s.substr(start, i - start);
    // Character indices: for ASCII-heavy text byte offset ≈ char index;
    // use utf8_char_count on prefixes for correctness.
    t.begin = utf8_char_count(s.substr(0, start));
    t.end = utf8_char_count(s.substr(0, i));
    out.push_back(std::move(t));
  }
  return out;
}

// Jaccard-ish similarity on word sets (0..1).
float word_similarity(const std::vector<WordTok>& wa,
                      const std::vector<WordTok>& wb) {
  if (wa.empty() && wb.empty()) return 1.f;
  if (wa.empty() || wb.empty()) return 0.f;
  std::vector<std::string> sa, sb;
  sa.reserve(wa.size());
  sb.reserve(wb.size());
  for (const auto& w : wa) sa.push_back(ascii_lower(w.text));
  for (const auto& w : wb) sb.push_back(ascii_lower(w.text));
  std::sort(sa.begin(), sa.end());
  std::sort(sb.begin(), sb.end());
  size_t inter = 0;
  size_t i = 0, j = 0;
  while (i < sa.size() && j < sb.size()) {
    if (sa[i] == sb[j]) {
      ++inter;
      ++i;
      ++j;
    } else if (sa[i] < sb[j]) {
      ++i;
    } else {
      ++j;
    }
  }
  size_t uni = sa.size() + sb.size() - inter;
  if (uni == 0) return 1.f;
  return static_cast<float>(inter) / static_cast<float>(uni);
}

void word_lcs_marks(const std::vector<WordTok>& wa,
                    const std::vector<WordTok>& wb,
                    NodeId node_a, NodeId node_b,
                    std::vector<DiffWordMark>& out_a,
                    std::vector<DiffWordMark>& out_b) {
  const size_t na = wa.size(), nb = wb.size();
  if (na == 0 && nb == 0) return;
  const size_t cols = nb + 1;
  std::vector<size_t> dp((na + 1) * cols, 0);
  auto at = [&](size_t i, size_t j) -> size_t& { return dp[i * cols + j]; };
  for (size_t i = 1; i <= na; ++i) {
    for (size_t j = 1; j <= nb; ++j) {
      if (ascii_lower(wa[i - 1].text) == ascii_lower(wb[j - 1].text))
        at(i, j) = at(i - 1, j - 1) + 1;
      else
        at(i, j) = std::max(at(i - 1, j), at(i, j - 1));
    }
  }
  std::vector<char> keep_a(na, 0), keep_b(nb, 0);
  size_t i = na, j = nb;
  while (i > 0 && j > 0) {
    if (ascii_lower(wa[i - 1].text) == ascii_lower(wb[j - 1].text) &&
        at(i, j) == at(i - 1, j - 1) + 1) {
      keep_a[i - 1] = 1;
      keep_b[j - 1] = 1;
      --i;
      --j;
    } else if (at(i - 1, j) >= at(i, j - 1)) {
      --i;
    } else {
      --j;
    }
  }
  for (size_t k = 0; k < na; ++k) {
    if (keep_a[k]) continue;
    DiffWordMark m;
    m.node = node_a;
    m.char_begin = wa[k].begin;
    m.char_end = wa[k].end;
    out_a.push_back(m);
  }
  for (size_t k = 0; k < nb; ++k) {
    if (keep_b[k]) continue;
    DiffWordMark m;
    m.node = node_b;
    m.char_begin = wb[k].begin;
    m.char_end = wb[k].end;
    out_b.push_back(m);
  }
}

}  // namespace

void compute_diff_marks(const Document& a, const Document& b,
                        std::vector<NodeId>& changed_a,
                        std::vector<NodeId>& changed_b,
                        std::vector<DiffWordMark>* word_a,
                        std::vector<DiffWordMark>* word_b) {
  changed_a.clear();
  changed_b.clear();
  if (word_a) word_a->clear();
  if (word_b) word_b->clear();
  std::vector<NodeId> nodes_a, nodes_b;
  if (a.root != INVALID_NODE) collect_text_nodes(a, a.root, nodes_a);
  if (b.root != INVALID_NODE) collect_text_nodes(b, b.root, nodes_b);

  const size_t na = nodes_a.size();
  const size_t nb = nodes_b.size();
  if (na == 0 && nb == 0) return;

  // Plain-text fingerprints for equality (structural block alignment).
  std::vector<std::string> ta(na), tb(nb);
  for (size_t i = 0; i < na; ++i) ta[i] = node_text(a, nodes_a[i]);
  for (size_t j = 0; j < nb; ++j) tb[j] = node_text(b, nodes_b[j]);

  // Longest common subsequence of equal block texts. Nodes not in the
  // LCS are treated as changed / inserted / deleted. This survives
  // insertions and deletions without cascading false positives the way
  // a pure index-aligned scan does.
  // dp[i][j] = LCS length of ta[0..i) and tb[0..j). Flat (na+1)*(nb+1).
  const size_t cols = nb + 1;
  std::vector<size_t> dp((na + 1) * cols, 0);
  auto at = [&](size_t i, size_t j) -> size_t& { return dp[i * cols + j]; };

  for (size_t i = 1; i <= na; ++i) {
    for (size_t j = 1; j <= nb; ++j) {
      if (ta[i - 1] == tb[j - 1])
        at(i, j) = at(i - 1, j - 1) + 1;
      else
        at(i, j) = std::max(at(i - 1, j), at(i, j - 1));
    }
  }

  std::vector<char> keep_a(na, 0), keep_b(nb, 0);
  size_t i = na, j = nb;
  while (i > 0 && j > 0) {
    if (ta[i - 1] == tb[j - 1] && at(i, j) == at(i - 1, j - 1) + 1) {
      keep_a[i - 1] = 1;
      keep_b[j - 1] = 1;
      --i;
      --j;
    } else if (at(i - 1, j) >= at(i, j - 1)) {
      --i;
    } else {
      --j;
    }
  }

  std::vector<size_t> rest_a, rest_b;
  for (size_t k = 0; k < na; ++k)
    if (!keep_a[k]) rest_a.push_back(k);
  for (size_t k = 0; k < nb; ++k)
    if (!keep_b[k]) rest_b.push_back(k);

  // Pair similar remaining blocks as "modified" for word-level marks.
  std::vector<char> paired_a(rest_a.size(), 0), paired_b(rest_b.size(), 0);
  if (word_a && word_b) {
    for (size_t ia = 0; ia < rest_a.size(); ++ia) {
      if (paired_a[ia]) continue;
      float best = 0.f;
      size_t best_ib = rest_b.size();
      auto wa = tokenize_words(ta[rest_a[ia]]);
      for (size_t ib = 0; ib < rest_b.size(); ++ib) {
        if (paired_b[ib]) continue;
        auto wb = tokenize_words(tb[rest_b[ib]]);
        float sim = word_similarity(wa, wb);
        if (sim > best) {
          best = sim;
          best_ib = ib;
        }
      }
      // Require meaningful overlap to treat as a modification, not
      // unrelated insert+delete.
      if (best_ib < rest_b.size() && best >= 0.35f) {
        paired_a[ia] = 1;
        paired_b[best_ib] = 1;
        auto wb = tokenize_words(tb[rest_b[best_ib]]);
        word_lcs_marks(wa, wb, nodes_a[rest_a[ia]], nodes_b[rest_b[best_ib]],
                       *word_a, *word_b);
      }
    }
  }

  for (size_t k = 0; k < na; ++k)
    if (!keep_a[k]) changed_a.push_back(nodes_a[k]);
  for (size_t k = 0; k < nb; ++k)
    if (!keep_b[k]) changed_b.push_back(nodes_b[k]);
}

bool table_move_cell(Document& doc, Caret& caret, bool forward) {
  if (caret.node == INVALID_NODE) return false;
  const Node& cell = doc.get(caret.node);
  if (cell.kind != NodeKind::TableCell) return false;
  NodeId row_id = cell.parent;
  if (row_id == INVALID_NODE || doc.get(row_id).kind != NodeKind::TableRow)
    return false;
  NodeId table_id = doc.get(row_id).parent;
  if (table_id == INVALID_NODE || doc.get(table_id).kind != NodeKind::Table)
    return false;

  // Flatten all cells in document order within the table.
  std::vector<NodeId> cells;
  for (NodeId rid : doc.get(table_id).children) {
    if (doc.get(rid).kind != NodeKind::TableRow) continue;
    for (NodeId cid : doc.get(rid).children) {
      if (doc.get(cid).kind == NodeKind::TableCell) cells.push_back(cid);
    }
  }
  if (cells.size() < 2) return false;
  auto it = std::find(cells.begin(), cells.end(), caret.node);
  if (it == cells.end()) return false;
  size_t idx = static_cast<size_t>(it - cells.begin());
  if (forward) {
    if (idx + 1 >= cells.size()) return false;
    ++idx;
  } else {
    if (idx == 0) return false;
    --idx;
  }
  caret.node = cells[idx];
  caret.span_index = 0;
  caret.char_index = 0;
  return true;
}

void collect_outline(const Document& doc, std::vector<OutlineEntry>& out,
                     const std::unordered_set<NodeId>* folded_sections,
                     std::string_view fallback_title, bool skip_chrome) {
  out.clear();
  if (doc.root == INVALID_NODE) return;

  // Preamble: top-level blocks before the first Section / heading.
  {
    const Node& root = doc.get(doc.root);
    const NodeId first =
        root.children.empty() ? INVALID_NODE : root.children.front();
    const NodeKind k =
        first == INVALID_NODE ? NodeKind::Section : doc.get(first).kind;
    const bool titled =
        k == NodeKind::Thread && thread_title(doc, first) != INVALID_NODE;
    if (k != NodeKind::Section && k != NodeKind::Article &&
        k != NodeKind::Header && k != NodeKind::Heading && !titled) {
      OutlineEntry e;
      e.node = first;
      e.level = 1;
      e.preamble = true;
      e.text = !doc.meta.title.empty() ? doc.meta.title
               : !fallback_title.empty() ? std::string(fallback_title)
                                         : std::string("(top)");
      out.push_back(std::move(e));
    }
  }

  auto is_folded = [&](NodeId id) {
    return folded_sections &&
           folded_sections->find(id) != folded_sections->end();
  };

  auto first_header_child = [&](const Node& sec) -> NodeId {
    for (NodeId c : sec.children) {
      const Node& ch = doc.get(c);
      if (ch.kind == NodeKind::Header || ch.kind == NodeKind::Heading)
        return c;
    }
    return INVALID_NODE;
  };

  auto has_nested_section = [&](const Node& sec) {
    for (NodeId c : sec.children) {
      const Node& ch = doc.get(c);
      if (ch.kind == NodeKind::Section || ch.kind == NodeKind::Article)
        return true;
    }
    return false;
  };

  // DFS: Section/Article emit one outline row (from title Header) and optionally
  // recurse. Legacy Header/Heading without a section parent still appear.
  struct Frame {
    NodeId id;
    int depth;
  };
  std::vector<Frame> stack;
  stack.push_back({doc.root, 0});
  while (!stack.empty()) {
    Frame fr = stack.back();
    stack.pop_back();
    const Node& n = doc.get(fr.id);
    if (n.id != fr.id) continue;
    if (skip_chrome && n.kind == NodeKind::Chrome) continue;

    const bool titled_thread =
        n.kind == NodeKind::Thread && thread_title(doc, fr.id) != INVALID_NODE;
    if (n.kind == NodeKind::Section || n.kind == NodeKind::Article ||
        titled_thread) {
      const int depth = std::max(1, std::min(8, fr.depth + 1));
      OutlineEntry e;
      e.section = fr.id;
      e.article = n.kind == NodeKind::Article;
      e.node = titled_thread ? thread_title(doc, fr.id) : first_header_child(n);
      if (e.node == INVALID_NODE) e.node = fr.id;
      e.level = depth;
      if (e.node != INVALID_NODE && e.node != fr.id) {
        const Node& h = doc.get(e.node);
        if (h.level > 0)
          e.level = std::max(1, std::min(8, h.level));
        e.text = node_text(doc, e.node);
      }
      if (e.text.empty()) e.text = "(empty section)";
      e.has_children = !titled_thread && has_nested_section(n);  // threads do not fold
      e.folded = is_folded(fr.id);
      out.push_back(std::move(e));
      if (e.folded) continue;  // hide nested outline rows while folded
      for (auto it = n.children.rbegin(); it != n.children.rend(); ++it)
        stack.push_back({*it, depth});
      continue;
    }

    // Legacy ranked heading not wrapped in a Section (older docs).
    if (n.kind == NodeKind::Heading || n.kind == NodeKind::Header) {
      const Node& parent = (n.parent != INVALID_NODE) ? doc.get(n.parent) : n;
      if (((parent.kind == NodeKind::Section || parent.kind == NodeKind::Article) &&
           first_header_child(parent) == fr.id) ||
          thread_title(doc, n.parent) == fr.id) {
        // The section's title: already represented by the section row.
      } else {
        OutlineEntry e;
        e.node = fr.id;
        e.section = INVALID_NODE;
        if (n.level > 0)
          e.level = std::max(1, std::min(8, n.level));
        else
          e.level = std::max(1, std::min(8, fr.depth + 1));  // below its section
        e.text = node_text(doc, fr.id);
        if (e.text.empty()) e.text = "(empty header)";
        out.push_back(std::move(e));
      }
    }

    for (auto it = n.children.rbegin(); it != n.children.rend(); ++it)
      stack.push_back({*it, fr.depth});
  }
}

static std::string slice_node_text(const Node& n, size_t from_span, size_t from_ch,
                                   size_t to_span, size_t to_ch) {
  if (n.spans.empty()) return {};
  auto slice_span = [](const InlineSpan& sp, size_t from, size_t to) {
    if (sp.kind == InlineKind::Math) {
      // A formula copies as its TeX with the dollar delimiters.
      if (to <= from) return std::string{};
      const char* d = sp.display ? "$$" : "$";
      return d + sp.src + d;
    }
    size_t from_b = utf8_byte_offset(sp.text, from);
    size_t to_b = utf8_byte_offset(sp.text, to);
    if (to_b < from_b) return std::string{};
    return sp.text.substr(from_b, to_b - from_b);
  };
  std::string out;
  if (from_span == to_span) {
    if (from_span < n.spans.size()) {
      out = slice_span(n.spans[from_span], from_ch, to_ch);
    }
    return out;
  }
  if (from_span < n.spans.size()) {
    size_t len = utf8_char_count(n.spans[from_span].text);
    out += slice_span(n.spans[from_span], from_ch, len);
  }
  for (size_t si = from_span + 1; si < to_span && si < n.spans.size(); ++si) {
    out += slice_span(n.spans[si], 0, utf8_char_count(n.spans[si].text));
  }
  if (to_span < n.spans.size()) {
    out += slice_span(n.spans[to_span], 0, to_ch);
  }
  return out;
}

static bool in_skipped_block(const Document& doc, NodeId id,
                             const std::unordered_set<NodeId>& skip) {
  if (skip.empty()) return false;
  for (; id != INVALID_NODE && id < doc.next_id; id = doc.get(id).parent)
    if (skip.contains(id)) return true;
  return false;
}

// Text nodes of the document outside the subtrees `skip`.
static std::vector<NodeId> text_nodes_except(const Document& doc,
                                             const std::vector<NodeId>& skip) {
  std::vector<NodeId> nodes;
  collect_text_nodes(doc, doc.root, nodes);
  if (skip.empty()) return nodes;
  const std::unordered_set<NodeId> out_of_sight(skip.begin(), skip.end());
  std::erase_if(nodes, [&](NodeId id) {
    return in_skipped_block(doc, id, out_of_sight);
  });
  return nodes;
}

std::string selected_text(const Document& doc, const Selection& sel,
                          const std::vector<NodeId>& skip) {
  if (sel.empty()) return {};
  Caret a = sel.anchor;
  Caret b = sel.focus;
  if (caret_cmp(doc, a, b) > 0) std::swap(a, b);

  // Keep the endpoints for ordering, even if a fold hides the first or
  // last selected message (for example after Select All).
  const std::unordered_set<NodeId> hidden(skip.begin(), skip.end());
  auto visible = [&](NodeId id) {
    return !in_skipped_block(doc, id, hidden);
  };
  if (a.node == b.node) {
    if (!visible(a.node)) return {};
    return slice_node_text(doc.get(a.node), a.span_index, a.char_index,
                           b.span_index, b.char_index);
  }

  std::vector<NodeId> nodes;
  if (doc.root != INVALID_NODE) collect_text_nodes(doc, doc.root, nodes);
  auto rank = [&](NodeId id) -> size_t {
    auto it = std::find(nodes.begin(), nodes.end(), id);
    return it == nodes.end() ? nodes.size() : static_cast<size_t>(it - nodes.begin());
  };
  size_t ra = rank(a.node);
  size_t rb = rank(b.node);
  if (ra > rb) {
    std::swap(a, b);
    std::swap(ra, rb);
  }

  std::string out;
  // Start node: from a to end
  if (visible(a.node)) {
    const Node& n = doc.get(a.node);
    if (!n.spans.empty()) {
      size_t last = n.spans.size() - 1;
      size_t last_len = utf8_char_count(n.spans[last].text);
      out += slice_node_text(n, a.span_index, a.char_index, last, last_len);
    }
  }
  for (size_t i = ra + 1; i < rb && i < nodes.size(); ++i) {
    if (!visible(nodes[i])) continue;
    if (!out.empty()) out += "\n\n";
    const Node& mid = doc.get(nodes[i]);
    if (mid.spans.empty()) continue;
    const size_t last = mid.spans.size() - 1;
    out += slice_node_text(mid, 0, 0, last, utf8_char_count(mid.spans[last].text));
  }
  if (visible(b.node)) {
    const Node& n = doc.get(b.node);
    if (!n.spans.empty()) {
      if (!out.empty()) out += "\n\n";
      out += slice_node_text(n, 0, 0, b.span_index, b.char_index);
    }
  }
  return out;
}

// ---- Find ----

// Simple (one code point to one) lower case of the common scripts.
static uint32_t fold_cp(uint32_t cp) {
  if (cp < 0x80) return cp >= 'A' && cp <= 'Z' ? cp + 32 : cp;
  if (cp == 0xA0) return ' ';  // no-break space
  if (cp >= 0xC0 && cp <= 0xDE) return cp == 0xD7 ? cp : cp + 32;
  if (cp == 0x130) return 'i';  // I with dot
  if (cp == 0x178) return 0xFF;
  if ((cp >= 0x100 && cp <= 0x137) || (cp >= 0x14A && cp <= 0x177))
    return cp | 1;
  if ((cp >= 0x139 && cp <= 0x148) || (cp >= 0x179 && cp <= 0x17E))
    return (cp & 1) ? cp + 1 : cp;
  if (cp == 0x386) return 0x3AC;
  if (cp >= 0x388 && cp <= 0x38A) return cp + 37;
  if (cp == 0x38C) return 0x3CC;
  if (cp == 0x38E || cp == 0x38F) return cp + 63;
  if (cp >= 0x391 && cp <= 0x3AB) return cp == 0x3A2 ? cp : cp + 32;
  if (cp == 0x3C2) return 0x3C3;  // final sigma
  if (cp >= 0x410 && cp <= 0x42F) return cp + 32;
  if (cp >= 0x400 && cp <= 0x40F) return cp + 80;
  if (cp >= 0x460 && cp <= 0x481) return cp | 1;
  if (cp >= 0x1E00 && cp <= 0x1EFF && !(cp >= 0x1E96 && cp <= 0x1E9F))
    return cp | 1;
  return cp;
}

static std::u32string fold_text(const std::string& s) {
  std::u32string out;
  for (size_t bi = 0; bi < s.size();) {
    const auto [cp, len] = decode_cp(s, bi);
    if (len == 0) break;
    out.push_back(fold_cp(cp));
    bi += len;
  }
  return out;
}

namespace {

// Text of one node as the search sees it: folded, one unit per code point,
// with the (span, char) each unit came from.
struct FoldedNode {
  std::u32string text;
  std::vector<std::pair<size_t, size_t>> at;

  void read(const Node& n) {
    text.clear();
    at.clear();
    for (size_t si = 0; si < n.spans.size(); ++si) {
      const std::u32string part = fold_text(n.spans[si].text);
      for (size_t ci = 0; ci < part.size(); ++ci) at.emplace_back(si, ci);
      text += part;
    }
  }

  // Units before the caret position.
  size_t index_of(const Caret& c) const {
    const std::pair<size_t, size_t> key{c.span_index, c.char_index};
    return static_cast<size_t>(
        std::lower_bound(at.begin(), at.end(), key) - at.begin());
  }

  // The `len` (> 0) units at `pos`. The end stays in the span of the last
  // one, so a match across spans is covered whole.
  Selection range(NodeId id, size_t pos, size_t len) const {
    const auto& a = at[pos];
    const auto& b = at[pos + len - 1];
    return Selection{Caret{id, a.first, a.second},
                     Caret{id, b.first, b.second + 1}};
  }
};

// Where a search in `nodes` (document order) starts from `from`: its node,
// or the next searched one after a node that is skipped.
struct FindStart {
  size_t rank = 0;
  bool inside = false;  // nodes[rank] is from.node
};

FindStart find_start(const Document& doc, const std::vector<NodeId>& nodes,
                     const Caret& from) {
  const auto it = std::find(nodes.begin(), nodes.end(), from.node);
  if (it != nodes.end())
    return {static_cast<size_t>(it - nodes.begin()), true};
  std::vector<NodeId> all;
  collect_text_nodes(doc, doc.root, all);
  size_t rank = 0;
  for (NodeId id : all) {
    if (id == from.node) return {rank, false};
    if (rank < nodes.size() && nodes[rank] == id) ++rank;
  }
  return {};
}

}  // namespace

std::optional<Selection> find_next(const Document& doc,
                                   const std::string& query,
                                   const Caret& from,
                                   const std::vector<NodeId>& skip) {
  const std::u32string q = fold_text(query);
  if (q.empty() || doc.root == INVALID_NODE) return std::nullopt;
  const std::vector<NodeId> nodes = text_nodes_except(doc, skip);
  const FindStart start = find_start(doc, nodes, from);
  FoldedNode text;
  // To the end, then from the top up to (and including) the start node.
  for (size_t k = 0; k <= nodes.size(); ++k) {
    if (nodes.empty()) break;
    const size_t i = (start.rank + k) % nodes.size();
    text.read(doc.get(nodes[i]));
    const size_t first = k == 0 && start.inside ? text.index_of(from) : 0;
    const size_t pos = text.text.find(q, first);
    if (pos != std::u32string::npos)
      return text.range(nodes[i], pos, q.size());
  }
  return std::nullopt;
}

std::vector<Caret> find_all(const Document& doc, const std::string& query,
                            size_t max, const std::vector<NodeId>& skip) {
  std::vector<Caret> out;
  for (const Selection& hit : find_ranges(doc, query, max, skip))
    out.push_back(hit.anchor);
  return out;
}

std::vector<Selection> find_ranges(const Document& doc, const std::string& query,
                                    size_t max, const std::vector<NodeId>& skip) {
  std::vector<Selection> out;
  const std::u32string q = fold_text(query);
  if (q.empty() || max == 0 || doc.root == INVALID_NODE) return out;
  FoldedNode text;
  for (NodeId id : text_nodes_except(doc, skip)) {
    text.read(doc.get(id));
    for (size_t pos = text.text.find(q); pos != std::u32string::npos;
         pos = text.text.find(q, pos + q.size())) {
      out.push_back(text.range(id, pos, q.size()));
      if (out.size() >= max) return out;
    }
  }
  return out;
}

std::optional<Selection> find_prev(const Document& doc,
                                   const std::string& query,
                                   const Caret& from,
                                   const std::vector<NodeId>& skip) {
  const std::u32string q = fold_text(query);
  if (q.empty() || doc.root == INVALID_NODE) return std::nullopt;
  const std::vector<NodeId> nodes = text_nodes_except(doc, skip);
  const size_t count = nodes.size();
  if (count == 0) return std::nullopt;
  const FindStart start = find_start(doc, nodes, from);
  FoldedNode text;
  // Before the caret in its node, the nodes above, then from the end down
  // to (and including) the start node. Outside a searched node: the nodes
  // above it first.
  const size_t lead = start.inside ? 0 : 1;
  for (size_t k = lead; k <= count + lead; ++k) {
    const size_t i = (start.rank + 2 * count - k) % count;
    text.read(doc.get(nodes[i]));
    const size_t end =
        k == 0 ? text.index_of(from) : text.text.size();
    if (end < q.size()) continue;
    const size_t pos = text.text.rfind(q, end - q.size());
    if (pos != std::u32string::npos)
      return text.range(nodes[i], pos, q.size());
  }
  return std::nullopt;
}

bool is_match(const Document& doc, const std::string& query,
              const Selection& sel) {
  if (sel.empty() || sel.anchor.node != sel.focus.node) return false;
  if (sel.anchor.node == INVALID_NODE || sel.anchor.node >= doc.next_id)
    return false;
  const std::u32string q = fold_text(query);
  if (q.empty()) return false;
  FoldedNode text;
  text.read(doc.get(sel.anchor.node));
  size_t a = text.index_of(sel.anchor), b = text.index_of(sel.focus);
  if (a > b) std::swap(a, b);
  return b - a == q.size() && text.text.compare(a, q.size(), q) == 0;
}

Caret find_origin(const Document& doc, const Selection& sel, bool end) {
  const bool forward = caret_cmp(doc, sel.anchor, sel.focus) <= 0;
  return forward == end ? sel.focus : sel.anchor;
}

size_t replace_all(Document& doc, const std::string& query,
                   const std::string& replacement,
                   const std::vector<NodeId>& skip) {
  const std::u32string q = fold_text(query);
  if (q.empty() || doc.root == INVALID_NODE) return 0;
  const size_t added = utf8_char_count(replacement);
  size_t count = 0;
  FoldedNode text;
  for (NodeId id : text_nodes_except(doc, skip)) {
    text.read(doc.get(id));
    for (size_t pos = text.text.find(q); pos != std::u32string::npos;) {
      const size_t before = text.text.size();
      Selection sel = text.range(id, pos, q.size());
      delete_selection(doc, sel);
      text.read(doc.get(id));
      if (text.text.size() == before) {  // not editable here (transclusion)
        pos = text.text.find(q, pos + q.size());
        continue;
      }
      if (!replacement.empty()) insert_text(doc, sel.focus, replacement);
      ++count;
      // Go on after the replacement: it may contain the query ("a" → "aa").
      text.read(doc.get(id));
      pos = text.text.find(q, pos + added);
    }
  }
  return count;
}

// ---- History ----

History::History(size_t max_depth) : max_depth_(max_depth) {}

void History::reset(const Document& doc, const Selection& sel) {
  undo_.clear();
  redo_.clear();
  undo_.push_back({doc, sel});
}

void History::push(const Document& doc, const Selection& sel) {
  redo_.clear();
  // Full document snapshots are O(nodes). Cap depth hard on large trees so
  // a 10MB org file does not keep dozens of full copies in RAM.
  size_t depth = max_depth_;
  const size_t n = doc.nodes.size();
  if (n > 80000)
    depth = 4;
  else if (n > 20000)
    depth = 8;
  else if (n > 5000)
    depth = 16;
  undo_.push_back({doc, sel});
  while (undo_.size() > depth) undo_.pop_front();
}

bool History::undo(Document& doc, Selection& sel) {
  if (undo_.size() <= 1) return false;
  redo_.push_back({doc, sel});
  undo_.pop_back();
  doc = undo_.back().doc;
  sel = undo_.back().sel;
  return true;
}

bool History::redo(Document& doc, Selection& sel) {
  if (redo_.empty()) return false;
  undo_.push_back({doc, sel});
  doc = redo_.back().doc;
  sel = redo_.back().sel;
  redo_.pop_back();
  return true;
}

}  // namespace xanatoo
