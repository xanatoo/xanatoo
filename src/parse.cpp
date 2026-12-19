// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/icalendar.hpp"
#include "xanatoo/attribution.hpp"
#include "xanatoo/parse.hpp"
#include "xanatoo/code_highlight.hpp"
#include "xanatoo/fold.hpp"
#include "xanatoo/html_page.hpp"
#include "xanatoo/jats.hpp"
#include "xanatoo/org.hpp"
#include "xanatoo/sexpr.hpp"
#include "xanatoo/table_grid.hpp"
#include "xanatoo/util.hpp"
#include <cctype>
#include <charconv>
#include <algorithm>
#include <vector>
#include <optional>
#include <cstdio>
#include <sstream>

namespace xanatoo {

namespace {

struct Line {
  std::string_view text;
  bool blank = false;
};

std::vector<Line> split_lines(std::string_view src) {
  std::vector<Line> lines;
  size_t i = 0;
  while (i < src.size()) {
    size_t start = i;
    while (i < src.size() && src[i] != '\n') ++i;
    std::string_view line = src.substr(start, i - start);
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    bool blank = true;
    for (char c : line) {
      if (!std::isspace(static_cast<unsigned char>(c))) {
        blank = false;
        break;
      }
    }
    lines.push_back({line, blank});
    if (i < src.size()) ++i;  // skip \n
  }
  return lines;
}

std::string_view trimmed(std::string_view v) {
  trim_ascii(v);
  return v;
}

// Unquoted value of a top-level "key: value" YAML line ('' / "" stripped).
std::string yaml_scalar(std::string_view v) {
  trim_ascii(v);
  if (v.size() >= 2 && (v.front() == '"' || v.front() == '\'') &&
      v.back() == v.front()) {
    const char q = v.front();
    v = v.substr(1, v.size() - 2);
    std::string out;
    for (size_t k = 0; k < v.size(); ++k) {
      if (q == '"' && v[k] == '\\' && k + 1 < v.size()) ++k;
      else if (q == '\'' && v[k] == '\'' && k + 1 < v.size() && v[k + 1] == '\'')
        ++k;
      out += v[k];
    }
    return out;
  }
  return std::string(v);
}

// Leading "---" … "---" / "..." block (pandoc, Jekyll, Hugo): reads the
// plain top-level title / author / lang keys and keeps the block verbatim.
// Returns the index of the first line after it (0 if there is none).
size_t read_front_matter(const std::vector<Line>& lines, DocumentMeta& meta) {
  // A leading horizontal rule is not front matter: line 2 must be "key:".
  if (lines.size() < 3 || trimmed(lines[0].text) != "---" ||
      lines[1].text.find(':') == std::string_view::npos ||
      lines[1].text[0] == ' ')
    return 0;
  size_t end = 1;
  while (end < lines.size() && trimmed(lines[end].text) != "---" &&
         trimmed(lines[end].text) != "...")
    ++end;
  if (end >= lines.size() || end == 1) return 0;  // no close / "---" rule
  for (size_t k = 1; k < end; ++k) {
    std::string_view l = lines[k].text;
    if (!meta.front_matter.empty()) meta.front_matter += '\n';
    meta.front_matter += l;
    if (l.empty() || l[0] == ' ' || l[0] == '\t' || l[0] == '-') continue;
    const size_t colon = l.find(':');
    if (colon == std::string_view::npos) continue;
    const std::string key = ascii_lower(trimmed(l.substr(0, colon)));
    std::string val = yaml_scalar(l.substr(colon + 1));
    if (val.empty() || val == "|" || val == ">") continue;
    if (key == "title") meta.title = std::move(val);
    else if (key == "author") meta.author = std::move(val);
    else if (key == "lang" || key == "language") meta.lang = std::move(val);
  }
  return end + 1;
}

// Detect a list-item marker at the start of a trimmed line.
// Returns bytes to skip past the marker, or 0 if not a list item.
// Sets *ordered_index to 1-based index for "N. " markers, or 0 for "- "/"* ".
size_t list_marker_len(std::string_view trimmed, int* ordered_index) {
  if (ordered_index) *ordered_index = 0;
  if (trimmed.size() >= 2 &&
      (trimmed[0] == '-' || trimmed[0] == '*' || trimmed[0] == '+') &&
      trimmed[1] == ' ') {
    return 2;
  }
  // Ordered: one or more digits, then ". "
  size_t i = 0;
  while (i < trimmed.size() &&
         std::isdigit(static_cast<unsigned char>(trimmed[i])))
    ++i;
  if (i > 0 && i + 1 < trimmed.size() && trimmed[i] == '.' &&
      trimmed[i + 1] == ' ') {
    if (ordered_index) {
      int n = 0;
      for (size_t k = 0; k < i; ++k)
        n = n * 10 + (trimmed[k] - '0');
      *ordered_index = n > 0 ? n : 1;
    }
    return i + 2;
  }
  return 0;
}


// Extract key="value" or key='value' or key=bare from a fence line.
// "[^key]: …" footnote / bibliography definition: index of the "]:" that
// closes the key, else 0.
size_t footnote_def_close(std::string_view trimmed) {
  if (!starts_with(trimmed, "[^")) return 0;
  size_t close = trimmed.find("]:");
  if (close == std::string_view::npos || close <= 2) return 0;
  if (trimmed.substr(2, close - 2).find_first_of(" \t[]") !=
      std::string_view::npos)
    return 0;
  return close;
}

std::string fence_attr(std::string_view line, std::string_view key) {
  std::string pat(key);
  pat += '=';
  // A whole key: "align=" is not the end of "valign=".
  auto pos = line.find(pat);
  while (pos != std::string_view::npos && pos > 0 &&
         !std::isspace(static_cast<unsigned char>(line[pos - 1])))
    pos = line.find(pat, pos + 1);
  if (pos == std::string_view::npos) return {};
  pos += pat.size();
  if (pos >= line.size()) return {};
  char quote = 0;
  if (line[pos] == '"' || line[pos] == '\'') {
    quote = static_cast<char>(line[pos]);
    ++pos;
    auto end = line.find(quote, pos);
    if (end == std::string_view::npos) return std::string(line.substr(pos));
    return std::string(line.substr(pos, end - pos));
  }
  size_t end = pos;
  while (end < line.size() && !std::isspace(static_cast<unsigned char>(line[end])))
    ++end;
  return std::string(line.substr(pos, end - pos));
}

// Named style variants are identifiers, not arbitrary CSS or file paths.
void read_fence_style(Document& doc, NodeId id, std::string_view fence) {
  std::string name = fence_attr(fence, "style");
  if (!name.empty() &&
      std::all_of(name.begin(), name.end(), [](unsigned char c) {
        return std::isalnum(c) || c == '_' || c == '-' || c == '.';
      }))
    doc.get(id).style = std::move(name);
}

// "![alt](src)" at text[i], with an optional pandoc-style
// "{width=16 height=16}" after it: an inline image span. Returns the index
// after it, or npos when text[i] starts no image.
size_t parse_md_image(std::string_view text, size_t i, InlineSpan& out) {
  if (text.compare(i, 2, "![") != 0) return std::string_view::npos;
  const size_t mid = text.find("](", i + 2);
  if (mid == std::string_view::npos) return std::string_view::npos;
  const size_t end = text.find(')', mid + 2);
  if (end == std::string_view::npos) return std::string_view::npos;
  std::string_view src = text.substr(mid + 2, end - (mid + 2));
  trim_ascii(src);
  if (size_t sp = src.find(' '); sp != std::string_view::npos)
    src = src.substr(0, sp);  // ![a](src "title")
  if (src.size() >= 2 && src.front() == '<' && src.back() == '>')
    src = src.substr(1, src.size() - 2);
  if (src.empty()) return std::string_view::npos;
  int w = 0, h = 0;
  size_t next = end + 1;
  if (next < text.size() && text[next] == '{') {
    const size_t bend = text.find('}', next);
    if (bend != std::string_view::npos) {
      std::string_view attrs = text.substr(next + 1, bend - next - 1);
      auto num = [&](std::string_view key) {
        size_t k = attrs.find(key);
        if (k == std::string_view::npos) return 0;
        std::string v(attrs.substr(k + key.size()));
        v = v.substr(0, v.find_first_of(" }"));
        if (v.find('%') != std::string::npos) return 0;  // relative: natural
        return std::atoi(v.c_str());
      };
      if (attrs.find('=') != std::string_view::npos) {
        w = num("width=");
        h = num("height=");
        next = bend + 1;
      }
    }
  }
  out = inline_image(std::string(src),
                     std::string(text.substr(i + 2, mid - (i + 2))), w, h);
  return next;
}

// "$tex$" or "$$tex$$" at text[i] (pandoc's tex_math_dollars rules: the
// opening $ is followed and the closing one preceded by a non-space, and the
// closing one is not followed by a digit, so "costs $5 and $6" stays text).
// Returns the index after it, or npos when text[i] starts no math.
size_t parse_md_math(std::string_view text, size_t i, InlineSpan& out) {
  if (text[i] != '$') return std::string_view::npos;
  const bool display = text.compare(i, 2, "$$") == 0;
  const size_t open = display ? 2 : 1;
  size_t j = i + open;
  if (j >= text.size()) return std::string_view::npos;
  if (!display && (std::isspace(static_cast<unsigned char>(text[j])) ||
                   text[j] == '$'))
    return std::string_view::npos;
  for (; j < text.size(); ++j) {
    if (text[j] == '\\') {
      ++j;
      continue;
    }
    if (text[j] != '$') continue;
    if (display) {
      if (text.compare(j, 2, "$$") != 0) continue;
    } else {
      if (std::isspace(static_cast<unsigned char>(text[j - 1]))) continue;
      if (j + 1 < text.size() &&
          std::isdigit(static_cast<unsigned char>(text[j + 1])))
        continue;
    }
    std::string_view tex = text.substr(i + open, j - (i + open));
    trim_ascii(tex);
    if (tex.empty()) return std::string_view::npos;
    out = inline_math(std::string(tex), display);
    return j + open;
  }
  return std::string_view::npos;
}

bool md_space(char c) {
  return c == ' ' || c == '\t' || c == '\n' || c == '\r';
}

// Closing '*' run for an opener of `n` stars (1 or 2) whose content starts
// at text[from]; npos when there is none. A run of the other width inside
// opens and closes a nested span, so in "**a *b***" the inner '*' closes
// first and the '**' after it, and in "*a **b***" the other way round.
// Escapes and `code` are skipped. A nested run only opens before and
// closes after a non-space (CommonMark flanking, so "2 * 3" stays text);
// the closer itself is lenient, so "**bold **" written by the editor reads
// back.
size_t find_star_closer(std::string_view text, size_t from, size_t n) {
  const size_t other = 3 - n;
  bool inner = false;
  size_t j = from;
  while (j < text.size()) {
    const char c = text[j];
    if (c == '\\') {
      j += 2;
      continue;
    }
    if (c == '`') {
      const size_t e = text.find('`', j + 1);
      j = e == std::string_view::npos ? j + 1 : e + 1;
      continue;
    }
    if (c != '*') {
      ++j;
      continue;
    }
    size_t run = 0;
    while (j + run < text.size() && text[j + run] == '*') ++run;
    const bool can_close = j > from && !md_space(text[j - 1]);
    const bool can_open = j + run < text.size() && !md_space(text[j + run]);
    if (j > from) {
      if (run >= 3) return inner && can_close ? j + other : j;
      if (run == n) return j;
    }
    if (run == other) {
      if (inner && can_close) inner = false;
      else if (can_open) inner = true;
    }
    j += run;
  }
  return std::string_view::npos;
}

// Nesting depth of emphasis / link text (a bound for pathological input).
constexpr int kMaxInlineDepth = 16;

void parse_inlines_at(Node& node, std::string_view text, int depth);

// `inner` parsed as the content of a styling kind (Strong / Emphasis /
// Strike), appended to node.spans with that kind or mark added.
void push_styled(Node& node, std::string_view inner, InlineKind kind,
                 int depth) {
  Node tmp;
  parse_inlines_at(tmp, inner, depth + 1);
  for (InlineSpan& sp : tmp.spans) {
    add_mark(sp, kind);
    node.spans.push_back(std::move(sp));
  }
}

// Parse inline spans for a single paragraph/heading line.
// `{rel=author datetime=2026-12-01}` at `pos` (the '{'): the span
// attributes Markdown carries after a link or a bracketed span. Values may
// be quoted ("a b"); bare words after rel= add further rel tokens (older
// `{rel=a b}`). Returns the index after '}' or npos when `pos` holds no
// attribute block with a known key.
size_t parse_md_span_attrs(std::string_view text, size_t pos, InlineSpan& s) {
  if (pos >= text.size() || text[pos] != '{') return std::string_view::npos;
  const size_t close = text.find('}', pos + 1);
  if (close == std::string_view::npos) return std::string_view::npos;
  std::string_view body = text.substr(pos + 1, close - pos - 1);
  std::string rel, datetime;
  bool known = false;
  std::string* last = nullptr;
  size_t i = 0;
  while (i < body.size()) {
    while (i < body.size() && body[i] == ' ') ++i;
    if (i >= body.size()) break;
    size_t j = i;
    while (j < body.size() && body[j] != ' ' && body[j] != '=') ++j;
    std::string_view key = body.substr(i, j - i);
    std::string value;
    const bool has_value = j < body.size() && body[j] == '=';
    if (has_value) {
      ++j;
      if (j < body.size() && body[j] == '"') {
        const size_t q = body.find('"', j + 1);
        if (q == std::string_view::npos) return std::string_view::npos;
        value = std::string(body.substr(j + 1, q - j - 1));
        j = q + 1;
      } else {
        const size_t e = std::min(body.find(' ', j), body.size());
        value = std::string(body.substr(j, e - j));
        j = e;
      }
    }
    if (has_value && key == "rel") {
      rel = value;
      last = &rel;
      known = true;
    } else if (has_value && key == "datetime") {
      datetime = value;
      last = nullptr;
      known = true;
    } else if (!has_value && last) {
      *last += ' ';
      *last += key;
    } else {
      last = nullptr;  // other keys (Pandoc classes, …) are not kept
    }
    i = j;
  }
  if (!known) return std::string_view::npos;
  s.rel = std::move(rel);
  s.datetime = std::move(datetime);
  return close + 1;
}

// The attribute block written after a span, or "".
std::string md_span_attrs(const InlineSpan& sp) {
  std::string out;
  auto add = [&](const char* key, const std::string& v) {
    if (v.empty()) return;
    out += out.empty() ? "{" : " ";
    out += key;
    out += '=';
    const bool quote = v.find_first_of(" {}\"") != std::string::npos;
    if (quote) out += '"';
    out += v;
    if (quote) out += '"';
  };
  add("rel", sp.rel);
  add("datetime", sp.datetime);
  if (!out.empty()) out += '}';
  return out;
}

void parse_inlines_at(Node& node, std::string_view text, int depth) {
  if (depth > kMaxInlineDepth) {
    InlineSpan s;
    s.text = std::string(text);
    if (!s.text.empty()) node.spans.push_back(std::move(s));
    return;
  }
  size_t i = 0;
  std::string plain;

  auto flush_plain = [&]() {
    if (!plain.empty()) {
      InlineSpan s;
      s.kind = InlineKind::Text;
      s.text = plain;
      node.spans.push_back(std::move(s));
      plain.clear();
    }
  };

  while (i < text.size()) {
    // Backslash-escaped punctuation (CommonMark / GFM)
    if (text[i] == '\\' && i + 1 < text.size()) {
      char n = text[i + 1];
      if (n == '\\' || n == '`' || n == '*' || n == '_' || n == '{' ||
          n == '}' || n == '[' || n == ']' || n == '(' || n == ')' ||
          n == '#' || n == '+' || n == '-' || n == '.' || n == '!' ||
          n == '|' || n == '~' || n == '>' || n == '$') {
        plain.push_back(n);
        i += 2;
        continue;
      }
    }
    // $inline$ and $$display$$ TeX math
    if (text[i] == '$') {
      InlineSpan m;
      const size_t next = parse_md_math(text, i, m);
      if (next != std::string_view::npos) {
        flush_plain();
        node.spans.push_back(std::move(m));
        i = next;
        continue;
      }
    }
    // **strong** (its content may hold *emphasis*, links, code, …)
    if (i + 2 < text.size() && text[i] == '*' && text[i + 1] == '*') {
      const size_t end = find_star_closer(text, i + 2, 2);
      if (end != std::string_view::npos) {
        flush_plain();
        push_styled(node, text.substr(i + 2, end - (i + 2)),
                    InlineKind::Strong, depth);
        i = end + 2;
        continue;
      }
    }
    // ~~strikethrough~~ (GFM)
    if (i + 1 < text.size() && text[i] == '~' && text[i + 1] == '~') {
      size_t end = text.find("~~", i + 2);
      if (end != std::string_view::npos) {
        flush_plain();
        push_styled(node, text.substr(i + 2, end - (i + 2)),
                    InlineKind::Strike, depth);
        i = end + 2;
        continue;
      }
    }
    // *emphasis*
    if (text[i] == '*' && i + 1 < text.size() && !md_space(text[i + 1])) {
      const size_t end = find_star_closer(text, i + 1, 1);
      if (end != std::string_view::npos) {
        flush_plain();
        push_styled(node, text.substr(i + 1, end - (i + 1)),
                    InlineKind::Emphasis, depth);
        i = end + 1;
        continue;
      }
    }
    // _emphasis_ (underscore form; avoid mid-word matches like foo_bar_baz)
    if (text[i] == '_') {
      bool left_ok = (i == 0 || text[i - 1] == ' ' || text[i - 1] == '\t' ||
                      text[i - 1] == '\n' || text[i - 1] == '(' ||
                      text[i - 1] == '[');
      if (left_ok) {
        size_t end = text.find('_', i + 1);
        if (end != std::string_view::npos && end > i + 1) {
          bool right_ok =
              (end + 1 >= text.size() || text[end + 1] == ' ' ||
               text[end + 1] == '\t' || text[end + 1] == '\n' ||
               text[end + 1] == ')' || text[end + 1] == ']' ||
               text[end + 1] == '.' || text[end + 1] == ',' ||
               text[end + 1] == ';' || text[end + 1] == ':' ||
               text[end + 1] == '!' || text[end + 1] == '?');
          if (right_ok) {
            flush_plain();
            push_styled(node, text.substr(i + 1, end - (i + 1)),
                        InlineKind::Emphasis, depth);
            i = end + 1;
            continue;
          }
        }
      }
    }
    // [^key] footnote reference (definitions are block-level "[^key]: …")
    if (text[i] == '[' && i + 1 < text.size() && text[i + 1] == '^') {
      size_t end = text.find(']', i + 2);
      if (end != std::string_view::npos && end > i + 2) {
        std::string_view key = text.substr(i + 2, end - (i + 2));
        if (key.find_first_of(" \t\n[") == std::string_view::npos) {
          flush_plain();
          InlineSpan s;
          s.kind = InlineKind::FootnoteRef;
          s.href = std::string(key);
          s.text = s.href;
          node.spans.push_back(std::move(s));
          i = end + 1;
          continue;
        }
      }
    }
    // ![alt](src) inline image; [![alt](src)](href) a linked one.
    if (text[i] == '!' || (text[i] == '[' && text.compare(i + 1, 2, "![") == 0)) {
      const bool linked = text[i] == '[';
      InlineSpan im;
      size_t next = parse_md_image(text, linked ? i + 1 : i, im);
      if (next != std::string_view::npos && linked) {
        if (text.compare(next, 2, "](") == 0) {
          const size_t end = text.find(')', next + 2);
          if (end != std::string_view::npos) {
            im.href = std::string(text.substr(next + 2, end - (next + 2)));
            next = end + 1;
          } else {
            next = std::string_view::npos;
          }
        } else {
          next = std::string_view::npos;
        }
      }
      if (next != std::string_view::npos) {
        flush_plain();
        node.spans.push_back(std::move(im));
        i = next;
        continue;
      }
    }
    // [text]{rel=author datetime=…}: a typed span without a target
    // (byline fields, attribution.hpp).
    if (text[i] == '[') {
      size_t close = i + 1;
      while (close < text.size() && text[close] != ']') {
        if (text[close] == '[') break;
        close += text[close] == '\\' ? 2 : 1;
      }
      InlineSpan s;
      const size_t next = close < text.size() && text[close] == ']' && close > i + 1
                              ? parse_md_span_attrs(text, close + 1, s)
                              : std::string_view::npos;
      if (next != std::string_view::npos) {
        flush_plain();
        std::string_view label = text.substr(i + 1, close - (i + 1));
        if (label.find_first_of("*_~`\\") != std::string_view::npos) {
          Node tmp;
          parse_inlines_at(tmp, label, depth + 1);
          for (InlineSpan& part : tmp.spans) {
            InlineSpan ts = s;
            ts.marks = span_marks(part);
            ts.text = std::move(part.text);
            node.spans.push_back(std::move(ts));
          }
        } else {
          s.text = std::string(label);
          node.spans.push_back(std::move(s));
        }
        i = next;
        continue;
      }
    }
    // [text](url) or [text](#id) or [text](cite:key); optional {rel=…}
    if (text[i] == '[') {
      size_t mid = text.find("](", i + 1);
      while (mid != std::string_view::npos && text[mid - 1] == '\\') {
        size_t bs = 0;  // an odd run of backslashes escapes the ']'
        while (bs < mid - i - 1 && text[mid - 1 - bs] == '\\') ++bs;
        if (bs % 2 == 0) break;
        mid = text.find("](", mid + 1);
      }
      if (mid != std::string_view::npos) {
        size_t end = text.find(')', mid + 2);
        if (end != std::string_view::npos) {
          flush_plain();
          InlineSpan s;
          std::string_view label = text.substr(i + 1, mid - (i + 1));
          s.text = std::string(label);
          std::string href(text.substr(mid + 2, end - (mid + 2)));
          // Citations: [Nelson 1965](cite:nelson65)
          if (href.rfind("cite:", 0) == 0) {
            s.kind = InlineKind::Cite;
            s.href = href.substr(5);
          } else {
            s.kind = InlineKind::Link;
            s.href = std::move(href);
          }
          size_t next = end + 1;
          // Optional {rel=glossary datetime=…} after the closing paren
          if (s.kind == InlineKind::Link) {
            const size_t after = parse_md_span_attrs(text, next, s);
            if (after != std::string_view::npos) next = after;
          }
          if (s.kind == InlineKind::Link &&
              label.find_first_of("*_~`\\") != std::string_view::npos) {
            // Styled link text: one Link span per styled run, each
            // carrying the faces as marks ("[*Title*](url)").
            Node tmp;
            parse_inlines_at(tmp, label, depth + 1);
            for (InlineSpan& part : tmp.spans) {
              InlineSpan ls = s;
              ls.marks = span_marks(part);
              ls.text = std::move(part.text);
              node.spans.push_back(std::move(ls));
            }
          } else {
            node.spans.push_back(std::move(s));
          }
          i = next;
          continue;
        }
      }
    }
    // `code`
    if (text[i] == '`') {
      size_t end = text.find('`', i + 1);
      if (end != std::string_view::npos) {
        flush_plain();
        InlineSpan s;
        s.kind = InlineKind::Code;
        s.text = std::string(text.substr(i + 1, end - (i + 1)));
        node.spans.push_back(std::move(s));
        i = end + 1;
        continue;
      }
    }
    // <http://…> / <https://…> / <mailto:…> autolinks
    if (text[i] == '<') {
      size_t end = text.find('>', i + 1);
      if (end != std::string_view::npos && end > i + 1) {
        std::string_view inner = text.substr(i + 1, end - (i + 1));
        bool is_url =
            starts_with(inner, "http://") || starts_with(inner, "https://") ||
            starts_with(inner, "mailto:");
        if (is_url) {
          flush_plain();
          InlineSpan s;
          s.kind = InlineKind::Link;
          s.href = std::string(inner);
          s.text = std::string(inner);
          node.spans.push_back(std::move(s));
          i = end + 1;
          continue;
        }
      }
    }
    // Bare http(s):// URLs (GFM-style autolink)
    if ((text[i] == 'h' || text[i] == 'H') && i + 7 < text.size()) {
      std::string_view rest = text.substr(i);
      size_t scheme = 0;
      if (rest.size() >= 8 &&
          (rest.substr(0, 8) == "https://" || rest.substr(0, 8) == "HTTPS://"))
        scheme = 8;
      else if (rest.size() >= 7 &&
               (rest.substr(0, 7) == "http://" || rest.substr(0, 7) == "HTTP://"))
        scheme = 7;
      if (scheme > 0) {
        size_t end = scheme;
        while (end < rest.size()) {
          unsigned char c = static_cast<unsigned char>(rest[end]);
          if (c <= 32 || c == '<' || c == '>' || c == '"' || c == '\'' ||
              c == '`' || c == ')' || c == '(' || c == '[' || c == ']' ||
              c == '{' || c == '}')
            break;
          ++end;
        }
        // Trim trailing punctuation commonly not part of the URL
        while (end > scheme) {
          char t = rest[end - 1];
          if (t == '.' || t == ',' || t == ';' || t == ':' || t == '!' ||
              t == '?' || t == '"')
            --end;
          else
            break;
        }
        if (end > scheme) {
          flush_plain();
          InlineSpan s;
          s.kind = InlineKind::Link;
          s.href = std::string(rest.substr(0, end));
          s.text = s.href;
          node.spans.push_back(std::move(s));
          i += end;
          continue;
        }
      }
    }

    plain.push_back(text[i]);
    ++i;
  }
  flush_plain();
}

void parse_inlines(Node& node, std::string_view text) {
  parse_inlines_at(node, text, 0);
}


// A block image line: ![alt](src) or [![alt](src)](href), then optional
// whitespace-separated {float=left|right width=N height=N scale=N} in any
// order, and nothing else. width= and height= are pixel sizes; a percent
// is not stored (it would become a pixel count).
struct BlockImageLine {
  std::string alt, src, href, float_side;
  float scale = 1.f;
  int width = 0;
  int height = 0;
};

std::optional<BlockImageLine> block_image_line(std::string_view t) {
  const bool linked = starts_with(t, "[![");
  const size_t open = linked ? 1 : 0;
  const size_t mid = t.find("](", open);
  if (mid == std::string_view::npos) return std::nullopt;
  size_t end = t.find(')', mid);
  if (end == std::string_view::npos) return std::nullopt;
  BlockImageLine im;
  im.alt = std::string(t.substr(open + 2, mid - open - 2));
  im.src = std::string(t.substr(mid + 2, end - (mid + 2)));
  if (linked) {
    if (t.substr(end + 1, 2) != "](") return std::nullopt;
    const size_t hend = t.find(')', end + 3);
    if (hend == std::string_view::npos) return std::nullopt;
    im.href = std::string(t.substr(end + 3, hend - end - 3));
    if (im.href.empty()) return std::nullopt;
    end = hend;
  }
  std::string_view rest = t.substr(end + 1);
  if (!rest.empty() && rest[0] == '{') {
    const size_t bend = rest.find('}');
    if (bend == std::string_view::npos) return im;  // unclosed: no attributes
    std::istringstream attrs(std::string(rest.substr(1, bend - 1)));
    std::string attr;
    while (attrs >> attr) {
      if (attr == "float=left") im.float_side = "left";
      else if (attr == "float=right") im.float_side = "right";
      else if (starts_with(attr, "width=") || starts_with(attr, "height=")) {
        const bool is_w = starts_with(attr, "width=");
        const std::string_view v(attr);
        const std::string_view num = v.substr(is_w ? 6 : 7);
        if (num.find('%') == std::string_view::npos && !num.empty()) {
          int n = 0;
          bool ok = true;
          for (char c : num) {
            if (c < '0' || c > '9' || n > 100000) {
              ok = false;
              break;
            }
            n = n * 10 + (c - '0');
          }
          if (ok && n > 0) {
            if (is_w) im.width = n;
            else im.height = n;
          }
        }
      }
      else if (starts_with(attr, "scale=")) {
        try {
          const float scale = std::stof(attr.substr(6));
          if (scale > 0.05f && scale < 10.f) im.scale = scale;
        } catch (...) {}
      }
    }
    rest = rest.substr(bend + 1);
  }
  trim_ascii(rest);
  if (!rest.empty()) return std::nullopt;
  return im;
}

}  // namespace

Document parse_markup(std::string_view source) {
  Document doc;
  NodeId root = doc.create(NodeKind::Document);

  auto lines = split_lines(source);
  size_t i = read_front_matter(lines, doc.meta);

  // Simple stack for nested containers (stretch, columns, column)
  std::vector<NodeId> stack;
  stack.push_back(root);

  // Implicit Section stack from ATX / setext headings. Body attaches to the
  // innermost open section. Cleared inside an explicit ::: fence so fence
  // structure stays the authority there; restored when the fence closes.
  struct AtxSec {
    NodeId section = INVALID_NODE;
    int depth = 0;
  };
  std::vector<AtxSec> atx_sec;

  auto current_parent = [&]() -> NodeId {
    if (!atx_sec.empty()) return atx_sec.back().section;
    return stack.back();
  };

  // Heading sections open around each fence, restored when it closes so
  // "## …" after a ::: block still nests under the enclosing "# …".
  std::vector<std::vector<AtxSec>> saved_atx;

  auto push_fence = [&](NodeId n) {
    stack.push_back(n);
    saved_atx.push_back(std::move(atx_sec));
    atx_sec.clear();
  };

  auto open_atx_section = [&](int depth) -> NodeId {
    if (depth < 1) depth = 1;
    if (depth > 16) depth = 16;
    while (!atx_sec.empty() && atx_sec.back().depth >= depth)
      atx_sec.pop_back();
    NodeId parent =
        atx_sec.empty() ? stack.back() : atx_sec.back().section;
    NodeId sec = doc.create(NodeKind::Section, parent);
    doc.get(sec).level = depth;  // soft interop for export
    atx_sec.push_back({sec, depth});
    return sec;
  };

  while (i < lines.size()) {
    const Line& L = lines[i];

    if (L.blank) {
      ++i;
      continue;
    }

    std::string_view t = L.text;
    // Trim leading spaces for block detection (but keep for paragraphs)
    size_t lead = 0;
    while (lead < t.size() && (t[lead] == ' ' || t[lead] == '\t')) ++lead;
    std::string_view trimmed = t.substr(lead);

    // Pandoc-style "::: collection" opens (other "::: x" lines close).
    std::string pandoc_open;
    if (starts_with(trimmed, "::: ")) {
      std::string_view rest = trimmed.substr(4);
      trim_ascii(rest);
      if (starts_with(rest, "collection") || starts_with(rest, "aside")) {
        pandoc_open = ":::" + std::string(rest);
        trimmed = pandoc_open;
      }
    }

    // Closing fence
    if (trimmed == ":::" || starts_with(trimmed, "::: ")) {
      // Treat bare ::: as close of current container if possible
      if (stack.size() > 1) {
        stack.pop_back();
        atx_sec = std::move(saved_atx.back());
        saved_atx.pop_back();
      }
      ++i;
      continue;
    }

    // Opening fences
    if (starts_with(trimmed, ":::article")) {
      NodeId n = doc.create(NodeKind::Article, current_parent());
      read_fence_style(doc, n, trimmed);
      std::string id = fence_attr(trimmed, "id");
      if (id.empty()) id = fence_attr(trimmed, "label");
      if (!id.empty()) doc.get(n).label = id;
      push_fence(n);
      ++i;
      continue;
    }
    if (starts_with(trimmed, ":::section")) {
      NodeId n = doc.create(NodeKind::Section, current_parent());
      read_fence_style(doc, n, trimmed);
      std::string id = fence_attr(trimmed, "id");
      if (id.empty()) id = fence_attr(trimmed, "label");
      if (!id.empty()) doc.get(n).label = id;
      push_fence(n);
      ++i;
      continue;
    }
    if (trimmed == ":::heading" || starts_with(trimmed, ":::heading ") ||
        trimmed == ":::header" || starts_with(trimmed, ":::header ") ||
        trimmed == ":::metadata" || starts_with(trimmed, ":::metadata ")) {
      // Legacy :::header is an input alias; :::heading is canonical.
      const bool metadata = starts_with(trimmed, ":::metadata");
      NodeId n = doc.create(metadata ? NodeKind::Metadata : NodeKind::Header,
                            current_parent());
      read_fence_style(doc, n, trimmed);
      std::string id = fence_attr(trimmed, "id");
      if (id.empty()) id = fence_attr(trimmed, "label");
      if (!id.empty()) doc.get(n).label = id;
      ++i;
      std::string body;
      while (i < lines.size()) {
        std::string_view lt = lines[i].text;
        size_t llead = 0;
        while (llead < lt.size() && (lt[llead] == ' ' || lt[llead] == '\t'))
          ++llead;
        std::string_view ltrim = lt.substr(llead);
        if (ltrim == ":::" || starts_with(ltrim, "::: ")) {
          ++i;
          break;
        }
        if (!body.empty()) body.push_back(' ');
        body.append(ltrim);
        ++i;
      }
      if (!body.empty()) parse_inlines(doc.get(n), body);
      continue;
    }
    if (starts_with(trimmed, ":::stretch")) {
      NodeId n = doc.create(NodeKind::Stretch, current_parent());
      // Parse summary="..." if present
      auto pos = trimmed.find("summary=\"");
      if (pos != std::string_view::npos) {
        pos += 9; // after summary="
        auto end = trimmed.find('"', pos);
        if (end != std::string_view::npos) {
          doc.get(n).summary = std::string(trimmed.substr(pos, end - pos));
        }
      }
      doc.get(n).expanded = false; // start collapsed — classic stretchtext
      push_fence(n);
      ++i;
      continue;
    }
    // :::summary — in a :::stretch: the blocks shown while it is collapsed
    if (trimmed == ":::summary" || starts_with(trimmed, ":::summary ")) {
      NodeId n = doc.create(NodeKind::Summary, current_parent());
      read_fence_style(doc, n, trimmed);
      push_fence(n);
      ++i;
      continue;
    }
    // :::chrome role="related" — page chrome of a web page (reader mode
    // hides it); role = what it is ("navigation", "related", …).
    if (trimmed == ":::chrome" || starts_with(trimmed, ":::chrome ")) {
      NodeId n = doc.create(NodeKind::Chrome, current_parent());
      read_fence_style(doc, n, trimmed);
      std::string id = fence_attr(trimmed, "id");
      if (!id.empty()) doc.get(n).label = id;
      doc.get(n).summary = fence_attr(trimmed, "role");
      push_fence(n);
      ++i;
      continue;
    }
    if (trimmed == ":::infobox" || starts_with(trimmed, ":::infobox ") ||
        trimmed == ":::properties" || starts_with(trimmed, ":::properties ") ||
        trimmed == ":::property" || starts_with(trimmed, ":::property ")) {
      const NodeKind kind = starts_with(trimmed, ":::infobox") ? NodeKind::Infobox :
          starts_with(trimmed, ":::properties") ? NodeKind::Properties : NodeKind::Property;
      const NodeId n = doc.create(kind, current_parent());
      read_fence_style(doc, n, trimmed);
      push_fence(n);
      ++i;
      continue;
    }
    if (doc.get(current_parent()).kind == NodeKind::Property &&
        (trimmed == ":::name" || starts_with(trimmed, ":::name ") ||
         trimmed == ":::value" || starts_with(trimmed, ":::value "))) {
      const bool name = starts_with(trimmed, ":::name");
      const NodeId n = doc.create(name ? NodeKind::PropertyName : NodeKind::PropertyValue,
                                  current_parent());
      std::string_view body = trimmed.substr(name ? 7 : 8);
      trim_ascii(body);
      parse_inlines(doc.get(n), body);
      ++i;
      continue;
    }
    // :::aside [side=left|right] — a text box beside the flow
    if (starts_with(trimmed, ":::aside")) {
      NodeId n = doc.create(NodeKind::Aside, current_parent());
      read_fence_style(doc, n, trimmed);
      std::string id = fence_attr(trimmed, "id");
      if (!id.empty()) doc.get(n).label = id;
      std::string side = fence_attr(trimmed, "side");
      if (side == "left" || side == "right") doc.get(n).src = side;
      push_fence(n);
      ++i;
      continue;
    }
    if (starts_with(trimmed, ":::columns")) {
      NodeId n = doc.create(NodeKind::Columns, current_parent());
      push_fence(n);
      ++i;
      continue;
    }
    if (starts_with(trimmed, ":::column")) {
      NodeId n = doc.create(NodeKind::Column, current_parent());
      // Optional weight=1.5 (relative column width)
      auto wpos = trimmed.find("weight=");
      if (wpos != std::string_view::npos) {
        wpos += 7;
        size_t wend = wpos;
        while (wend < trimmed.size() &&
               (std::isdigit(static_cast<unsigned char>(trimmed[wend])) ||
                trimmed[wend] == '.'))
          ++wend;
        try {
          float w = std::stof(std::string(trimmed.substr(wpos, wend - wpos)));
          if (w > 0.1f && w < 20.f) doc.get(n).display_scale = w;
        } catch (...) {}
      }
      push_fence(n);
      ++i;
      continue;
    }
    if (starts_with(trimmed, ":::note")) {
      NodeId n = doc.create(NodeKind::Note, current_parent());
      read_fence_style(doc, n, trimmed);
      // Optional subtype: :::note kind=tip  (stored in src)
      auto kpos = trimmed.find("kind=");
      if (kpos != std::string_view::npos) {
        kpos += 5;
        size_t kend = kpos;
        while (kend < trimmed.size() &&
               (std::isalnum(static_cast<unsigned char>(trimmed[kend])) ||
                trimmed[kend] == '-' || trimmed[kend] == '_'))
          ++kend;
        if (kend > kpos)
          doc.get(n).src = std::string(trimmed.substr(kpos, kend - kpos));
      }
      // Note is a leaf with spans (same as BlockQuote); gather body until :::
      ++i;
      std::string body;
      while (i < lines.size()) {
        std::string_view lt = lines[i].text;
        size_t llead = 0;
        while (llead < lt.size() && (lt[llead] == ' ' || lt[llead] == '\t'))
          ++llead;
        std::string_view ltrim = lt.substr(llead);
        if (ltrim == ":::" || starts_with(ltrim, "::: ")) {
          ++i;
          break;
        }
        if (!body.empty()) body.push_back(' ');
        body.append(ltrim);
        ++i;
      }
      if (!body.empty()) parse_inlines(doc.get(n), body);
      continue;
    }

    // Thread / Message (mailing list, forum, or general comments)
    // :::thread id="…" subject="…"
    // :::message id="…" from="…" date="…" in-reply-to="…" | about="#anchor"
    // :::comment is an alias for :::message
    if (starts_with(trimmed, ":::thread")) {
      NodeId n = doc.create(NodeKind::Thread, current_parent());
      std::string id = fence_attr(trimmed, "id");
      if (id.empty()) id = fence_attr(trimmed, "label");
      if (!id.empty()) doc.get(n).label = id;
      std::string sub = fence_attr(trimmed, "subject");
      if (sub.empty()) sub = fence_attr(trimmed, "title");
      // subject= is a migration alias for a leading :::heading.
      if (!sub.empty()) set_thread_title(doc, n, sub);
      push_fence(n);
      ++i;
      continue;
    }
    if (starts_with(trimmed, ":::message") || starts_with(trimmed, ":::comment")) {
      NodeId n = doc.create(NodeKind::Message, current_parent());
      std::string id = fence_attr(trimmed, "id");
      if (id.empty()) id = fence_attr(trimmed, "label");
      if (!id.empty()) doc.get(n).label = id;
      std::string from = fence_attr(trimmed, "from");
      if (from.empty()) from = fence_attr(trimmed, "author");
      if (from.empty()) from = fence_attr(trimmed, "by");
      if (!from.empty()) doc.get(n).src = from;
      std::string date = fence_attr(trimmed, "date");
      if (date.empty()) date = fence_attr(trimmed, "at");
      if (!date.empty()) doc.get(n).summary = date;
      std::string reply = fence_attr(trimmed, "in-reply-to");
      if (reply.empty()) reply = fence_attr(trimmed, "reply-to");
      if (reply.empty()) reply = fence_attr(trimmed, "parent");
      std::string about = fence_attr(trimmed, "about");
      if (!reply.empty()) {
        if (!reply.empty() && reply[0] == '#') reply.erase(reply.begin());
        doc.get(n).alt = reply;
      } else if (!about.empty()) {
        doc.get(n).alt = starts_with(about, "about:") ? about
                         : (std::string("about:") +
                            (about[0] == '#' ? about : ("#" + about)));
      }
      push_fence(n);
      ++i;
      continue;
    }

    // :::code / :::codeblock [lang=cpp] … :::
    if (starts_with(trimmed, ":::codeblock") || starts_with(trimmed, ":::code")) {
      NodeId n = doc.create(NodeKind::CodeBlock, current_parent());
      auto lpos = trimmed.find("lang=");
      if (lpos != std::string_view::npos) {
        lpos += 5;
        size_t lend = lpos;
        while (lend < trimmed.size() &&
               (std::isalnum(static_cast<unsigned char>(trimmed[lend])) ||
                trimmed[lend] == '+' || trimmed[lend] == '-' ||
                trimmed[lend] == '_' || trimmed[lend] == '#'))
          ++lend;
        if (lend > lpos)
          doc.get(n).src = std::string(trimmed.substr(lpos, lend - lpos));
      }
      ++i;
      std::string body;
      while (i < lines.size()) {
        std::string_view lt = lines[i].text;
        size_t llead = 0;
        while (llead < lt.size() && (lt[llead] == ' ' || lt[llead] == '\t'))
          ++llead;
        std::string_view ltrim = lt.substr(llead);
        if (ltrim == ":::" || starts_with(ltrim, "::: ")) {
          ++i;
          break;
        }
        if (!body.empty()) body.push_back('\n');
        body.append(lt);
        ++i;
      }
      if (!body.empty()) doc.append_text(n, body);
      continue;
    }
    // $$ … $$ display math over several lines (closing $$ ends the block)
    if (starts_with(trimmed, "$$") && trimmed.find("$$", 2) == std::string_view::npos) {
      std::string tex(trimmed.substr(2));
      size_t k = i + 1;
      bool closed = false;
      for (; k < lines.size() && !lines[k].blank; ++k) {
        std::string_view lt = lines[k].text;
        const size_t close = lt.find("$$");
        if (close != std::string_view::npos) {
          std::string_view after = lt.substr(close + 2);
          trim_ascii(after);
          if (!after.empty()) break;  // text after the closing $$
          tex += ' ';
          tex.append(lt.substr(0, close));
          closed = true;
          break;
        }
        tex += ' ';
        tex.append(lt);
      }
      std::string_view body = tex;
      trim_ascii(body);
      if (closed && !body.empty()) {
        NodeId n = doc.create(NodeKind::Paragraph, current_parent());
        doc.get(n).spans.push_back(inline_math(std::string(body), true));
        i = k + 1;
        continue;
      }
    }
    // GFM fenced code: ```lang … ```
    if (starts_with(trimmed, "```") || starts_with(trimmed, "~~~")) {
      const char fence_ch = trimmed[0];
      size_t fence_len = 0;
      while (fence_len < trimmed.size() && trimmed[fence_len] == fence_ch)
        ++fence_len;
      if (fence_len >= 3) {
        NodeId n = doc.create(NodeKind::CodeBlock, current_parent());
        // Optional language tag after the fence
        size_t lang_start = fence_len;
        while (lang_start < trimmed.size() &&
               (trimmed[lang_start] == ' ' || trimmed[lang_start] == '\t'))
          ++lang_start;
        if (lang_start < trimmed.size()) {
          size_t lang_end = lang_start;
          while (lang_end < trimmed.size() &&
                 (std::isalnum(static_cast<unsigned char>(trimmed[lang_end])) ||
                  trimmed[lang_end] == '+' || trimmed[lang_end] == '-' ||
                  trimmed[lang_end] == '_' || trimmed[lang_end] == '#' ||
                  trimmed[lang_end] == '.'))
            ++lang_end;
          if (lang_end > lang_start)
            doc.get(n).src =
                std::string(trimmed.substr(lang_start, lang_end - lang_start));
        }
        ++i;
        std::string body;
        while (i < lines.size()) {
          std::string_view lt = lines[i].text;
          size_t llead = 0;
          while (llead < lt.size() && (lt[llead] == ' ' || lt[llead] == '\t'))
            ++llead;
          std::string_view ltrim = lt.substr(llead);
          // Closing fence: same character, at least as long, no other content
          size_t close_len = 0;
          while (close_len < ltrim.size() && ltrim[close_len] == fence_ch)
            ++close_len;
          if (close_len >= fence_len) {
            size_t after = close_len;
            while (after < ltrim.size() &&
                   (ltrim[after] == ' ' || ltrim[after] == '\t'))
              ++after;
            if (after == ltrim.size()) {
              ++i;
              break;
            }
          }
          if (!body.empty()) body.push_back('\n');
          body.append(lt);
          ++i;
        }
        if (!body.empty()) doc.append_text(n, body);
        continue;
      }
    }
    if (starts_with(trimmed, ":::deflist")) {
      NodeId n = doc.create(NodeKind::DefList, current_parent());
      push_fence(n);
      ++i;
      continue;
    }
    // Self-closing fixed-layout page (docs/FIXED_LAYOUT.md):
    //   :::page src="file:///a.pdf//page:3" width=1224 height=1584 alt="3"
    if (trimmed == ":::page" || starts_with(trimmed, ":::page ")) {
      NodeId n = doc.create(NodeKind::Page, current_parent());
      Node& pg = doc.get(n);
      pg.src = fence_attr(trimmed, "src");
      pg.alt = fence_attr(trimmed, "alt");
      pg.label = fence_attr(trimmed, "id");
      auto num = [&](const char* key) {
        const std::string v = fence_attr(trimmed, key);
        int out = 0;
        auto [p, ec] = std::from_chars(v.data(), v.data() + v.size(), out);
        return ec == std::errc{} && p == v.data() + v.size() && out > 0 ? out : 0;
      };
      pg.width = num("width");
      pg.height = num("height");
      ++i;
      continue;
    }
    if (starts_with(trimmed, ":::collection")) {
      NodeId n = doc.create(NodeKind::Collection, current_parent());
      doc.get(n).summary = fence_attr(trimmed, "view");
      std::string id = fence_attr(trimmed, "id");
      if (id.empty()) id = fence_attr(trimmed, "label");
      if (!id.empty()) doc.get(n).label = id;
      push_fence(n);
      ++i;
      continue;
    }
    if (starts_with(trimmed, ":::figure")) {
      NodeId n = doc.create(NodeKind::Figure, current_parent());
      read_fence_style(doc, n, trimmed);
      std::string side = fence_attr(trimmed, "float");
      if (side == "left" || side == "right") doc.get(n).float_side = side;
      push_fence(n);
      ++i;
      continue;
    }
    if (starts_with(trimmed, ":::biblio") ||
        starts_with(trimmed, ":::bibliography")) {
      NodeId n = doc.create(NodeKind::Biblio, current_parent());
      push_fence(n);
      ++i;
      continue;
    }
    if (starts_with(trimmed, ":::table")) {
      NodeId n = doc.create(NodeKind::Table, current_parent());
      Node& t = doc.get(n);
      std::string side = fence_attr(trimmed, "float");
      if (side == "left" || side == "right") t.float_side = side;
      t.align = canonical_align(fence_attr(trimmed, "align"));
      if (t.align == "decimal") t.align.clear();
      t.valign = canonical_valign(fence_attr(trimmed, "valign"));
      t.cols = canonical_cols(fence_attr(trimmed, "cols"));
      t.width = table_width_percent(fence_attr(trimmed, "width"));
      push_fence(n);
      ++i;
      continue;
    }
    // Nested table structure (for cells with block children)
    if (starts_with(trimmed, ":::row")) {
      NodeId parent = current_parent();
      if (doc.get(parent).kind != NodeKind::Table)
        parent = doc.create(NodeKind::Table, parent);
      NodeId n = doc.create(NodeKind::TableRow, parent);
      const std::string part = fence_attr(trimmed, "part");
      doc.get(n).level = part == "head" ? 1 : part == "foot" ? 2 : 0;
      doc.get(n).align = canonical_align(fence_attr(trimmed, "align"));
      doc.get(n).valign = canonical_valign(fence_attr(trimmed, "valign"));
      push_fence(n);
      ++i;
      continue;
    }
    if (starts_with(trimmed, ":::cell") || starts_with(trimmed, ":::th")) {
      NodeId parent = current_parent();
      if (doc.get(parent).kind != NodeKind::TableRow) {
        NodeId table = parent;
        if (doc.get(table).kind != NodeKind::Table)
          table = doc.create(NodeKind::Table, parent);
        parent = doc.create(NodeKind::TableRow, table);
      }
      NodeId n = doc.create(NodeKind::TableCell, parent);
      if (starts_with(trimmed, ":::th")) doc.get(n).level = 1;
      auto cell_span = [&](const char* key, int limit) {
        const std::string value = fence_attr(trimmed, key);
        try {
          size_t used = 0;
          int v = std::stoi(value, &used);
          return used == value.size() && v > 0 ? std::min(v, limit) : 1;
        } catch (...) { return 1; }
      };
      doc.get(n).col_span = cell_span("colspan", 1000);
      doc.get(n).row_span = cell_span("rowspan", 65534);
      doc.get(n).align = canonical_align(fence_attr(trimmed, "align"));
      doc.get(n).valign = canonical_valign(fence_attr(trimmed, "valign"));
      // Optional weight=N on the fence line
      auto wpos = trimmed.find("weight=");
      if (wpos != std::string_view::npos) {
        try {
          float w = std::stof(std::string(trimmed.substr(wpos + 7)));
          if (w > 0.05f) doc.get(n).display_scale = w;
        } catch (...) {
        }
      }
      push_fence(n);
      ++i;
      continue;
    }
    // Self-closing include:
    //   :::include #LocalHeading
    //   :::include LocalHeading          → #LocalHeading
    //   :::include other.md#Section      → cross-document (path kept)
    //   :::include other.md              → whole external document body
    //   :::include "path with spaces.md#H"
    //   :::include #H excerpt="phrase"   → range within target
    if (starts_with(trimmed, ":::include")) {
      NodeId n = doc.create(NodeKind::Transclude, current_parent());
      std::string_view rest = trimmed.substr(10);  // after :::include
      while (!rest.empty() && (rest[0] == ' ' || rest[0] == '\t'))
        rest.remove_prefix(1);

      auto looks_like_path = [](const std::string& s) {
        if (s.empty() || s[0] == '#') return false;
        size_t hash = s.find('#');
        std::string path_part =
            hash == std::string::npos ? s : s.substr(0, hash);
        if (path_part.empty()) return false;
        return path_part.find('/') != std::string::npos ||
               path_part.find('\\') != std::string::npos ||
               path_part.find('.') != std::string::npos;
      };

      std::string excerpt;
      std::string rest_owned(rest);
      {
        auto epos = rest_owned.find("excerpt=");
        if (epos != std::string::npos) {
          size_t after = epos + 8;
          while (after < rest_owned.size() &&
                 (rest_owned[after] == ' ' || rest_owned[after] == '\t'))
            ++after;
          if (after < rest_owned.size() &&
              (rest_owned[after] == '"' || rest_owned[after] == '\'')) {
            char eq = rest_owned[after];
            ++after;
            size_t eend = rest_owned.find(eq, after);
            if (eend != std::string::npos) {
              excerpt = rest_owned.substr(after, eend - after);
              std::string cleaned = rest_owned.substr(0, epos);
              if (eend + 1 < rest_owned.size())
                cleaned += rest_owned.substr(eend + 1);
              while (!cleaned.empty() &&
                     (cleaned.front() == ' ' || cleaned.front() == '\t'))
                cleaned.erase(cleaned.begin());
              while (!cleaned.empty() &&
                     (cleaned.back() == ' ' || cleaned.back() == '\t'))
                cleaned.pop_back();
              rest_owned = std::move(cleaned);
            }
          }
        }
      }

      std::string target;
      if (!rest_owned.empty() &&
          (rest_owned[0] == '"' || rest_owned[0] == '\'')) {
        char q = rest_owned[0];
        size_t qend = rest_owned.find(q, 1);
        if (qend != std::string::npos)
          target = rest_owned.substr(1, qend - 1);
        else
          target = rest_owned.substr(1);
      } else {
        target = rest_owned;
        while (!target.empty() &&
               (target.back() == ' ' || target.back() == '\t'))
          target.pop_back();
      }

      if (!target.empty() && target[0] != '#' && !looks_like_path(target))
        target = "#" + target;
      doc.get(n).src = target;
      if (!excerpt.empty()) doc.get(n).summary = excerpt;
      ++i;
      continue;
    }

    // Image ![alt](src) optional {scale=1.5}; [![alt](src)](href) a linked
    // one. A line that holds more than the image is a paragraph with an
    // inline image in it.
    if (starts_with(trimmed, "![") || starts_with(trimmed, "[![")) {
      if (auto im = block_image_line(trimmed)) {
        NodeId n = doc.create(NodeKind::Image, current_parent());
        Node& node = doc.get(n);
        node.alt = std::move(im->alt);
        node.src = std::move(im->src);
        node.float_side = std::move(im->float_side);
        node.display_scale = im->scale;
        node.width = im->width;
        node.height = im->height;
        if (!im->href.empty()) {
          InlineSpan link;  // the image's link target (image_link_href)
          link.kind = InlineKind::Link;
          link.href = std::move(im->href);
          node.spans.push_back(std::move(link));
        }
        ++i;
        continue;
      }
    }

    // Horizontal rule: a line of only -, *, or _ (at least three)
    if (trimmed.size() >= 3) {
      char hc = trimmed[0];
      if (hc == '-' || hc == '*' || hc == '_') {
        bool all_same = true;
        for (char ch : trimmed) {
          if (ch != hc) {
            all_same = false;
            break;
          }
        }
        if (all_same) {
          doc.create(NodeKind::HorizontalRule, current_parent());
          ++i;
          continue;
        }
      }
    }

    // Headings
    int heading_level = 0;
    if (starts_with(trimmed, "###### ")) heading_level = 6;
    else if (starts_with(trimmed, "##### ")) heading_level = 5;
    else if (starts_with(trimmed, "#### ")) heading_level = 4;
    else if (starts_with(trimmed, "### ")) heading_level = 3;
    else if (starts_with(trimmed, "## ")) heading_level = 2;
    else if (starts_with(trimmed, "# ")) heading_level = 1;

    if (heading_level > 0) {
      size_t skip = heading_level + 1;
      NodeId sec = open_atx_section(heading_level);
      NodeId n = doc.create(NodeKind::Header, sec);
      // Soft interop depth (structure is the Section tree).
      doc.get(n).level = heading_level;
      parse_inlines(doc.get(n), trimmed.substr(skip));
      ++i;
      continue;
    }

    // Setext headings: Title\n===== → H1, Title\n----- → H2
    if (!trimmed.empty() && i + 1 < lines.size() && !lines[i + 1].blank) {
      std::string_view next = lines[i + 1].text;
      size_t nlead = 0;
      while (nlead < next.size() && (next[nlead] == ' ' || next[nlead] == '\t'))
        ++nlead;
      std::string_view ntrim = next.substr(nlead);
      if (ntrim.size() >= 3) {
        char uc = ntrim[0];
        if (uc == '=' || uc == '-') {
          bool all = true;
          for (char ch : ntrim) {
            if (ch != uc) {
              all = false;
              break;
            }
          }
          if (all && !starts_with(trimmed, "#") && !starts_with(trimmed, ">") &&
              !starts_with(trimmed, "```") && !starts_with(trimmed, "~~~") &&
              !starts_with(trimmed, "|") && !starts_with(trimmed, ":::")) {
            int setext_level = (uc == '=') ? 1 : 2;
            NodeId sec = open_atx_section(setext_level);
            NodeId n = doc.create(NodeKind::Header, sec);
            doc.get(n).level = setext_level;
            parse_inlines(doc.get(n), trimmed);
            i += 2;
            continue;
          }
        }
      }
    }

    // Unordered / ordered list (supports nested items via leading indent)
    {
      int ord = 0;
      size_t mlen = list_marker_len(trimmed, &ord);
      if (mlen > 0) {
        // Stack of (list_id, indent of items in that list)
        struct Frame {
          NodeId list;
          int indent;
        };
        std::vector<Frame> frames;
        int base_indent = static_cast<int>(lines[i].text.size() - trimmed.size());
        // recomputed properly:
        {
          std::string_view raw = lines[i].text;
          size_t lead = 0;
          while (lead < raw.size() && (raw[lead] == ' ' || raw[lead] == '\t'))
            ++lead;
          base_indent = static_cast<int>(lead);
        }
        NodeId top = doc.create(NodeKind::List, current_parent());
        doc.get(top).level = (ord > 0) ? 1 : 0;
        frames.push_back({top, base_indent});
        int item_index = 0;

        while (i < lines.size() && !lines[i].blank) {
          std::string_view lt = lines[i].text;
          size_t llead = 0;
          while (llead < lt.size() && (lt[llead] == ' ' || lt[llead] == '\t'))
            ++llead;
          std::string_view ltrim = lt.substr(llead);
          int item_ord = 0;
          size_t imlen = list_marker_len(ltrim, &item_ord);
          if (imlen == 0) break;
          int ind = static_cast<int>(llead);

          // Pop to a frame whose indent is strictly less than this line's
          // when this line is less-or-equally indented than the current frame
          while (frames.size() > 1 && ind <= frames.back().indent)
            frames.pop_back();

          // Deeper indent → nest under the previous item of the current list
          if (ind > frames.back().indent) {
            Node& cur_list = doc.get(frames.back().list);
            if (cur_list.children.empty()) {
              // No host item yet; treat as same level
            } else {
              NodeId host = cur_list.children.back();
              if (doc.get(host).kind == NodeKind::ListItem) {
                NodeId nested = doc.create(NodeKind::List, host);
                // Inherit ordered/unordered from the marker on this line
                doc.get(nested).level = (item_ord > 0) ? 1 : 0;
                frames.push_back({nested, ind});
              }
            }
          }

          NodeId list = frames.back().list;
          bool list_ordered = doc.get(list).level == 1;
          bool item_ordered = item_ord > 0;
          // Kind mismatch at this level: close the list run
          if (item_ordered != list_ordered && frames.size() == 1) break;
          // If nested and kind differs, still accept (nested can differ)

          NodeId item = doc.create(NodeKind::ListItem, list);
          ++item_index;
          doc.get(item).level = list_ordered
                                    ? (item_ord > 0 ? item_ord : item_index)
                                    : 0;
          std::string_view body = ltrim.substr(imlen);
          // GFM task list: "- [ ] text" / "- [x] text"
          if (body.size() >= 3 && body[0] == '[') {
            char mid = body[1];
            if ((mid == ' ' || mid == 'x' || mid == 'X') && body[2] == ']') {
              doc.get(item).label =
                  (mid == 'x' || mid == 'X') ? "task-done" : "task";
              body.remove_prefix(3);
              while (!body.empty() && (body[0] == ' ' || body[0] == '\t'))
                body.remove_prefix(1);
            }
          }
          // Continuation lines (indented or lazy): no list marker and no
          // block start; joined with a space so inline markup may span them.
          std::string joined;
          size_t next = i + 1;
          while (next < lines.size() && !lines[next].blank) {
            std::string_view ct = lines[next].text;
            size_t cl = 0;
            while (cl < ct.size() && (ct[cl] == ' ' || ct[cl] == '\t')) ++cl;
            std::string_view ctrim = ct.substr(cl);
            int dummy = 0;
            if (list_marker_len(ctrim, &dummy) > 0 || starts_with(ctrim, "#") ||
                starts_with(ctrim, ">") || starts_with(ctrim, "```") ||
                starts_with(ctrim, "~~~") || starts_with(ctrim, "|") ||
                starts_with(ctrim, ":::") || starts_with(ctrim, "<!--"))
              break;
            if (joined.empty()) joined.assign(body);
            joined += ' ';
            joined += ctrim;
            ++next;
          }
          // "- [+] text" (also "- [ ] [+] text") above a nested list: folded
          // until opened. Without one it is plain text.
          if (starts_with(body, "[+] ") && next < lines.size() &&
              !lines[next].blank) {
            const std::string_view nt = lines[next].text;
            const size_t nl = std::min(nt.find_first_not_of(" \t"), nt.size());
            int dummy = 0;
            if (static_cast<int>(nl) > ind &&
                list_marker_len(nt.substr(nl), &dummy) > 0) {
              doc.get(item).expanded = false;
              body.remove_prefix(4);
              if (!joined.empty()) joined.erase(0, 4);
            }
          }
          parse_inlines(doc.get(item), joined.empty() ? body : std::string_view(joined));
          i = next;
        }
        // Ordered item numbers were set while scanning; no second pass.
        continue;
      }
    }

    // Block quote: consecutive lines starting with "> "
    if (starts_with(trimmed, "> ")) {
      std::string quote;
      while (i < lines.size() && !lines[i].blank) {
        std::string_view lt = lines[i].text;
        size_t llead = 0;
        while (llead < lt.size() && (lt[llead] == ' ' || lt[llead] == '\t'))
          ++llead;
        std::string_view ltrim = lt.substr(llead);
        if (!starts_with(ltrim, "> ")) break;
        std::string_view body = ltrim.substr(2);
        bool hard_break = false;
        if (lt.size() >= 2 && lt[lt.size() - 1] == ' ' &&
            lt[lt.size() - 2] == ' ')
          hard_break = true;
        while (!body.empty() && body.back() == ' ') body.remove_suffix(1);
        if (!quote.empty()) quote.push_back(hard_break ? '\n' : ' ');
        quote.append(body);
        ++i;
      }
      if (!quote.empty()) {
        NodeId n = doc.create(NodeKind::BlockQuote, current_parent());
        parse_inlines(doc.get(n), quote);
      }
      continue;
    }

    // GFM-style pipe table (standalone or inside :::table)
    if (trimmed.size() >= 2 && trimmed[0] == '|' &&
        trimmed.find('|', 1) != std::string_view::npos) {
      NodeId parent = current_parent();
      NodeId table = parent;
      if (doc.get(parent).kind != NodeKind::Table)
        table = doc.create(NodeKind::Table, parent);

      // GFM: `\|` is a '|' of the cell (also inside code spans and link
      // targets, as in a `page|id:x` address), unescaped before the inlines.
      auto split_cells = [](std::string_view row) {
        std::vector<std::string> cells;
        if (!row.empty() && row.front() == '|') row.remove_prefix(1);
        if (!row.empty() && row.back() == '|' &&
            !(row.size() >= 2 && row[row.size() - 2] == '\\'))
          row.remove_suffix(1);
        std::string cell;
        for (size_t p = 0; p <= row.size(); ++p) {
          if (p + 1 < row.size() && row[p] == '\\' && row[p + 1] == '|') {
            cell += '|';
            ++p;
          } else if (p == row.size() || row[p] == '|') {
            std::string_view c = cell;
            while (!c.empty() && (c.front() == ' ' || c.front() == '\t'))
              c.remove_prefix(1);
            while (!c.empty() && (c.back() == ' ' || c.back() == '\t'))
              c.remove_suffix(1);
            cells.emplace_back(c);
            cell.clear();
          } else {
            cell += row[p];
          }
        }
        return cells;
      };
      auto is_sep_row = [](std::string_view row) {
        for (char c : row) {
          if (c != '|' && c != '-' && c != ':' && c != ' ' && c != '\t')
            return false;
        }
        return row.find('-') != std::string_view::npos;
      };

      bool first_row = true;
      while (i < lines.size() && !lines[i].blank) {
        std::string_view lt = lines[i].text;
        size_t llead = 0;
        while (llead < lt.size() && (lt[llead] == ' ' || lt[llead] == '\t'))
          ++llead;
        std::string_view ltrim = lt.substr(llead);
        if (ltrim.empty() || ltrim[0] != '|') break;
        if (is_sep_row(ltrim)) {
          // GFM alignment (:--- / :---: / ---:) unless the fence set cols.
          if (doc.get(table).cols.empty()) {
            std::string cols;
            for (const std::string& c : split_cells(ltrim)) {
              const bool l = !c.empty() && c.front() == ':';
              const bool r = !c.empty() && c.back() == ':';
              cols += l && r ? 'c' : r ? 'r' : 'l';
            }
            if (cols.find_first_not_of('l') != std::string::npos)
              doc.get(table).cols = cols;
          }
          ++i;
          continue;
        }
        auto cells = split_cells(ltrim);
        NodeId row = doc.create(NodeKind::TableRow, table);
        bool make_header = false;
        if (first_row && i + 1 < lines.size()) {
          std::string_view nt = lines[i + 1].text;
          size_t nlead = 0;
          while (nlead < nt.size() &&
                 (nt[nlead] == ' ' || nt[nlead] == '\t'))
            ++nlead;
          if (is_sep_row(nt.substr(nlead))) make_header = true;
        }
        for (const auto& cell_text : cells) {
          NodeId cell = doc.create(NodeKind::TableCell, row);
          if (make_header) doc.get(cell).level = 1;
          if (!cell_text.empty()) parse_inlines(doc.get(cell), cell_text);
        }
        first_row = false;
        ++i;
      }
      continue;
    }

    // Definition list body (inside :::deflist): term lines + ": definition"
    if (doc.get(current_parent()).kind == NodeKind::DefList) {
      if (starts_with(trimmed, ": ")) {
        NodeId def = doc.create(NodeKind::Definition, current_parent());
        parse_inlines(doc.get(def), trimmed.substr(2));
        ++i;
        continue;
      }
      if (!starts_with(trimmed, ":::")) {
        NodeId term = doc.create(NodeKind::Term, current_parent());
        parse_inlines(doc.get(term), trimmed);
        ++i;
        continue;
      }
    }

    // "[^key]: text" — a bibliography entry inside :::biblio, else a footnote
    if (size_t close = footnote_def_close(trimmed)) {
      std::string key(trimmed.substr(2, close - 2));
      std::string_view body = trimmed.substr(close + 2);
      trim_ascii(body);
      if (doc.get(current_parent()).kind == NodeKind::Biblio) {
        NodeId entry = doc.create(NodeKind::BiblioEntry, current_parent());
        doc.get(entry).label = std::move(key);
        if (!body.empty()) parse_inlines(doc.get(entry), body);
        ++i;
        continue;
      }
      // Footnote body: lazy continuation lines, then further paragraphs
      // indented by four spaces (or a tab) after blank lines.
      NodeId fn = doc.create(NodeKind::Footnote, current_parent());
      doc.get(fn).label = std::move(key);
      std::string para(body);
      auto flush_fn_para = [&]() {
        if (para.empty()) return;
        NodeId p = doc.create(NodeKind::Paragraph, fn);
        parse_inlines(doc.get(p), para);
        para.clear();
      };
      auto indented = [](std::string_view s) {
        return starts_with(s, "    ") || starts_with(s, "\t");
      };
      ++i;
      while (i < lines.size()) {
        if (lines[i].blank) {
          size_t j = i;
          while (j < lines.size() && lines[j].blank) ++j;
          if (j >= lines.size() || !indented(lines[j].text)) break;
          flush_fn_para();
          i = j;
        }
        std::string_view lt = lines[i].text;
        std::string_view ltrim = lt;
        trim_ascii(ltrim);
        if (!indented(lt) &&
            (footnote_def_close(ltrim) || starts_with(ltrim, ":::") ||
             starts_with(ltrim, "# ") || starts_with(ltrim, "## ") ||
             starts_with(ltrim, "![") || starts_with(ltrim, "> ") ||
             starts_with(ltrim, "|") || list_marker_len(ltrim, nullptr) > 0))
          break;
        if (!para.empty()) para.push_back(' ');
        para.append(ltrim);
        ++i;
      }
      flush_fn_para();
      continue;
    }

    // Plain text directly in a figure or table is its caption.
    if ((doc.get(current_parent()).kind == NodeKind::Figure ||
         doc.get(current_parent()).kind == NodeKind::Table) &&
        !starts_with(trimmed, "![") && !starts_with(trimmed, ":::")) {
      NodeId cap = doc.create(NodeKind::Caption, current_parent());
      parse_inlines(doc.get(cap), trimmed);
      ++i;
      continue;
    }

    // Paragraph: gather consecutive non-blank, non-fence lines.
    // Two trailing spaces → hard line break ('\n' in span text).
    // The first line is always taken: no block above claimed it (e.g. a
    // lone "|" or a malformed "![…"), and breaking on it would never
    // advance `i`.
    std::string para;
    const size_t para_start = i;
    while (i < lines.size() && !lines[i].blank) {
      std::string_view lt = lines[i].text;
      size_t llead = 0;
      while (llead < lt.size() && (lt[llead] == ' ' || lt[llead] == '\t')) ++llead;
      std::string_view ltrim = lt.substr(llead);
      if (i > para_start &&
          (starts_with(ltrim, ":::") || starts_with(ltrim, "# ") ||
          starts_with(ltrim, "## ") || starts_with(ltrim, "![") ||
          starts_with(ltrim, "> ") || starts_with(ltrim, "|") ||
          footnote_def_close(ltrim) > 0 ||
          list_marker_len(ltrim, nullptr) > 0)) {
        break;
      }
      bool hard_break = false;
      if (lt.size() >= 2 && lt[lt.size() - 1] == ' ' && lt[lt.size() - 2] == ' ')
        hard_break = true;
      while (!ltrim.empty() && ltrim.back() == ' ') ltrim.remove_suffix(1);
      if (!para.empty()) para.push_back(hard_break ? '\n' : ' ');
      para.append(ltrim);
      ++i;
    }
    if (!para.empty()) {
      NodeId n = doc.create(NodeKind::Paragraph, current_parent());
      parse_inlines(doc.get(n), para);
    }
  }

  return doc;
}

namespace {

void escape_md_plain(const std::string& text, std::string& out) {
  for (char c : text) {
    if (c == '\n') {
      // GFM hard line break
      out += "  \n";
      continue;
    }
    if (c == '\\' || c == '`' || c == '*' || c == '_' || c == '[' || c == ']' ||
        c == '(' || c == ')' || c == '#' || c == '!' || c == '|' || c == '~' ||
        c == '<' || c == '>' || c == '$') {
      out.push_back('\\');
    }
    out.push_back(c);
  }
}

// ![alt](src){width=W height=H}, wrapped in [ … ](href) when linked.
std::string md_inline_image(const InlineSpan& sp) {
  std::string img = "![" + sp.alt + "](" + sp.src + ")";
  if (sp.width > 0 || sp.height > 0) {
    img += "{";
    if (sp.width > 0) img += "width=" + std::to_string(sp.width);
    if (sp.width > 0 && sp.height > 0) img += " ";
    if (sp.height > 0) img += "height=" + std::to_string(sp.height);
    img += "}";
  }
  if (sp.href.empty()) return img;
  return "[" + img + "](" + sp.href + ")";
}

// Open / close the kMark* runs of consecutive spans as nested groups:
// before each span, close the innermost groups until only marks the span
// has stay open, then open the ones it adds (strong outside emphasis
// outside strike). `core` writes a span without its faces.
template <class Open, class Close, class Core>
void emit_marked_spans(const std::vector<InlineSpan>& spans, Open open,
                       Close close, Core core) {
  constexpr uint8_t kOrder[] = {kMarkStrong, kMarkEmphasis, kMarkStrike};
  std::vector<uint8_t> stack;
  for (const InlineSpan& sp : spans) {
    const uint8_t want = span_marks(sp);
    size_t keep = 0;
    while (keep < stack.size() && (want & stack[keep])) ++keep;
    while (stack.size() > keep) {
      close(stack.back());
      stack.pop_back();
    }
    uint8_t have = 0;
    for (uint8_t m : stack) have |= m;
    for (uint8_t m : kOrder)
      if ((want & m) && !(have & m)) {
        open(m);
        stack.push_back(m);
      }
    core(sp);
  }
  while (!stack.empty()) {
    close(stack.back());
    stack.pop_back();
  }
}

const char* md_mark_delim(uint8_t m) {
  return m == kMarkStrong ? "**" : m == kMarkEmphasis ? "*" : "~~";
}

void serialize_inlines(const Node& node, std::string& out) {
  auto delim = [&](uint8_t m) { out += md_mark_delim(m); };
  emit_marked_spans(node.spans, delim, delim, [&](const InlineSpan& sp) {
    switch (sp.kind) {
      case InlineKind::Code:
        out += "`";
        out += sp.text;
        out += "`";
        break;
      case InlineKind::Link:
        out += "[";
        escape_md_plain(sp.text, out);
        out += "](";
        out += sp.href;
        out += ")";
        out += md_span_attrs(sp);
        break;
      case InlineKind::Cite:
        out += "[";
        out += sp.text;
        out += "](cite:";
        out += sp.href;
        out += ")";
        break;
      case InlineKind::FootnoteRef:
        out += "[^";
        out += sp.href;
        out += "]";
        break;
      case InlineKind::Image:
        out += md_inline_image(sp);
        break;
      case InlineKind::Math: {
        // One line; the delimiters must touch the formula.
        std::string tex = sp.src;
        for (char& c : tex)
          if (c == '\n' || c == '\r') c = ' ';
        std::string_view t = tex;
        trim_ascii(t);
        const char* d = sp.display ? "$$" : "$";
        out += d;
        out += t;
        out += d;
        break;
      }
      default:  // Text, and the styling kinds (their faces are the groups)
        if (sp.kind == InlineKind::Text &&
            (!sp.rel.empty() || !sp.datetime.empty())) {
          out += "[";
          escape_md_plain(sp.text, out);
          out += "]";
          out += md_span_attrs(sp);
          break;
        }
        escape_md_plain(sp.text, out);
        break;
    }
  });
}

// Heading depth (1–6) if `sec` can be written as an ATX "#"-heading and
// re-parses to the same tree; 0 when it needs ::: fences.
int atx_section_depth(const Document& doc, const Node& sec) {
  auto plain = [&](const Node& n) {
    if (n.kind != NodeKind::Section || !n.label.empty() ||
        !n.style.empty() || n.children.empty())
      return false;
    const Node& h = doc.get(n.children.front());
    return h.kind == NodeKind::Header && h.label.empty() && h.style.empty() && h.src.empty() &&
           h.tags.empty() && !h.spans.empty();
  };
  if (!plain(sec)) return 0;
  int depth = 1;
  for (NodeId p = sec.parent; p != INVALID_NODE;) {
    const Node& pn = doc.get(p);
    if (pn.kind == NodeKind::Document) break;
    if (!plain(pn)) return 0;
    ++depth;
    p = pn.parent;
  }
  return depth <= 6 ? depth : 0;
}

void serialize_node(const Document& doc, NodeId id, std::string& out,
                    int indent) {
  if (id == INVALID_NODE) return;
  const Node& node = doc.get(id);
  if (node.id != id) return;
  std::string pad(static_cast<size_t>(indent), ' ');
  const std::string style_attr = node.style.empty() ? "" : " style=" + node.style;

  switch (node.kind) {
    case NodeKind::Document:
      for (NodeId c : node.children) {
        serialize_node(doc, c, out, indent);
      }
      break;

    case NodeKind::Chrome: {  // page chrome of a web page
      out += pad;
      out += ":::chrome";
      out += style_attr;
      if (!node.label.empty()) out += " id=\"" + node.label + "\"";
      if (!node.summary.empty()) out += " role=\"" + node.summary + "\"";
      out += "\n";
      for (NodeId c : node.children) serialize_node(doc, c, out, indent);
      out += pad;
      out += ":::\n\n";
      break;
    }

    case NodeKind::Heading: {
      out += pad;
      out.append(static_cast<size_t>(std::max(1, std::min(node.level, 6))), '#');
      out += ' ';
      serialize_inlines(node, out);
      out += "\n\n";
      break;
    }

    case NodeKind::Header:
    case NodeKind::Metadata: {
      out += pad;
      out += node.kind == NodeKind::Metadata ? ":::metadata" : ":::heading";
      out += style_attr;
      if (!node.label.empty()) {
        out += " id=\"";
        out += node.label;
        out += "\"";
      }
      out += "\n";
      out += pad;
      serialize_inlines(node, out);
      out += "\n";
      out += pad;
      out += ":::\n\n";
      break;
    }

    case NodeKind::Article: {
      out += pad;
      out += ":::article";
      out += style_attr;
      if (!node.label.empty()) {
        out += " id=\"";
        out += node.label;
        out += "\"";
      }
      out += "\n";
      for (NodeId c : node.children)
        serialize_node(doc, c, out, indent);
      out += pad;
      out += ":::\n\n";
      break;
    }

    case NodeKind::Section: {
      // Plain Markdown heading when the section tree is pure ATX shape
      // (unlabelled section + unlabelled Header first, only such ancestors).
      if (int depth = atx_section_depth(doc, node); depth > 0) {
        const Node& hd = doc.get(node.children.front());
        out += pad;
        out.append(static_cast<size_t>(depth), '#');
        out += ' ';
        serialize_inlines(hd, out);
        out += "\n\n";
        for (size_t ci = 1; ci < node.children.size(); ++ci)
          serialize_node(doc, node.children[ci], out, indent);
        break;
      }
      out += pad;
      out += ":::section";
      out += style_attr;
      if (!node.label.empty()) {
        out += " id=\"";
        out += node.label;
        out += "\"";
      }
      out += "\n";
      for (NodeId c : node.children)
        serialize_node(doc, c, out, indent);
      out += pad;
      out += ":::\n\n";
      break;
    }

    case NodeKind::Paragraph: {
      out += pad;
      serialize_inlines(node, out);
      out += "\n\n";
      break;
    }

    case NodeKind::BlockQuote: {
      // Emit one "> " prefix per visual line (hard breaks become new quote lines)
      std::string body;
      serialize_inlines(node, body);
      out += pad;
      out += "> ";
      for (size_t bi = 0; bi < body.size(); ++bi) {
        if (body[bi] == '\n') {
          // serialize_inlines already expands hard breaks to "  \n"
          out.push_back('\n');
          out += pad;
          out += "> ";
        } else {
          out.push_back(body[bi]);
        }
      }
      out += "\n\n";
      break;
    }

    case NodeKind::HorizontalRule: {
      out += pad;
      out += "---\n\n";
      break;
    }

    case NodeKind::Transclude: {
      out += pad;
      out += ":::include ";
      out += node.src;
      if (!node.summary.empty()) {
        out += " excerpt=\"";
        out += node.summary;
        out += "\"";
      }
      out += "\n\n";
      break;
    }

    case NodeKind::Page: {
      out += pad;
      out += ":::page src=\"" + node.src + "\"";
      out += " width=" + std::to_string(node.width);
      out += " height=" + std::to_string(node.height);
      if (!node.label.empty()) out += " id=\"" + node.label + "\"";
      if (!node.alt.empty()) out += " alt=\"" + node.alt + "\"";
      out += "\n\n";
      break;
    }

    case NodeKind::Infobox:
    case NodeKind::Properties:
    case NodeKind::Property:
      out += pad;
      out += node.kind == NodeKind::Infobox ? ":::infobox" :
             node.kind == NodeKind::Properties ? ":::properties" : ":::property";
      out += style_attr + "\n";
      for (NodeId c : node.children) serialize_node(doc, c, out, indent);
      out += pad + ":::\n\n";
      break;

    case NodeKind::PropertyName:
    case NodeKind::PropertyValue: {
      out += pad;
      out += node.kind == NodeKind::PropertyName ? ":::name " : ":::value ";
      const size_t body = out.size();
      serialize_inlines(node, out);
      // Markdown fields occupy one line.
      for (size_t i = body; i < out.size(); ++i)
        if (out[i] == '\n' || out[i] == '\r') out[i] = ' ';
      out += '\n';
      break;
    }

    case NodeKind::Aside: {
      out += pad;
      out += ":::aside";
      out += style_attr;
      if (!node.label.empty()) out += " id=\"" + node.label + "\"";
      if (!node.src.empty()) out += " side=" + node.src;
      out += "\n";
      for (NodeId c : node.children) serialize_node(doc, c, out, indent);
      out += pad;
      out += ":::\n\n";
      break;
    }

    case NodeKind::Note: {
      out += pad;
      out += ":::note";
      out += style_attr;
      if (!node.src.empty()) {
        out += " kind=";
        out += node.src;
      }
      out += "\n";
      out += pad;
      serialize_inlines(node, out);
      out += "\n";
      out += pad;
      out += ":::\n\n";
      break;
    }

    case NodeKind::CodeBlock: {
      // Prefer GFM fences for broader interop; lang stays on node.src.
      out += pad;
      out += "```";
      if (!node.src.empty()) out += node.src;
      out += "\n";
      for (const auto& sp : node.spans) out += sp.text;
      if (out.empty() || out.back() != '\n') out += "\n";
      out += pad;
      out += "```\n\n";
      break;
    }

    case NodeKind::DefList: {
      out += pad;
      out += ":::deflist\n";
      for (NodeId c : node.children)
        serialize_node(doc, c, out, indent);
      out += pad;
      out += ":::\n\n";
      break;
    }

    case NodeKind::Term: {
      out += pad;
      serialize_inlines(node, out);
      out += "\n";
      break;
    }

    case NodeKind::Definition: {
      out += pad;
      out += ": ";
      serialize_inlines(node, out);
      out += "\n";
      break;
    }

    case NodeKind::Collection: {
      out += pad;
      out += ":::collection";
      if (!node.summary.empty()) out += " view=" + node.summary;
      if (!node.label.empty()) out += " id=" + node.label;
      out += "\n";
      for (NodeId c : node.children)
        serialize_node(doc, c, out, indent);
      out += pad;
      out += ":::\n\n";
      break;
    }

    case NodeKind::Figure: {
      out += pad;
      out += ":::figure" + style_attr;
      if (!node.float_side.empty()) out += " float=" + node.float_side;
      out += "\n";
      for (NodeId c : node.children)
        serialize_node(doc, c, out, indent);
      out += pad;
      out += ":::\n\n";
      break;
    }

    case NodeKind::Caption: {
      out += pad;
      serialize_inlines(node, out);
      out += "\n\n";
      break;
    }

    case NodeKind::Biblio: {
      out += pad;
      out += ":::biblio\n";
      for (NodeId c : node.children)
        serialize_node(doc, c, out, indent);
      out += pad;
      out += ":::\n\n";
      break;
    }

    case NodeKind::BiblioEntry: {
      out += pad;
      out += "[^";
      out += node.label.empty() ? node.src : node.label;
      out += "]: ";
      serialize_inlines(node, out);
      out += "\n";
      break;
    }

    case NodeKind::Footnote: {
      // First paragraph on the "[^key]:" line, the rest indented four spaces.
      out += pad;
      out += "[^";
      out += node.label;
      out += "]:";
      bool first = true;
      for (NodeId c : node.children) {
        const Node& p = doc.get(c);
        if (p.id != c) continue;
        std::string text;
        serialize_inlines(p, text);
        if (first) {
          if (!text.empty()) out += " " + text;
          out += "\n";
          first = false;
          continue;
        }
        out += "\n";
        out += pad;
        out += "    ";
        out += text;
        out += "\n";
      }
      if (first) out += "\n";
      out += "\n";
      break;
    }

    case NodeKind::Thread: {
      out += pad;
      out += ":::thread";
      if (!node.label.empty()) {
        out += " id=\"";
        out += node.label;
        out += "\"";
      }
      if (!node.summary.empty()) {
        out += " subject=\"";
        out += node.summary;
        out += "\"";
      }
      out += "\n";
      for (NodeId c : node.children)
        serialize_node(doc, c, out, indent);
      out += pad;
      out += ":::\n\n";
      break;
    }

    case NodeKind::Message: {
      out += pad;
      out += ":::message";
      if (!node.label.empty()) {
        out += " id=\"";
        out += node.label;
        out += "\"";
      }
      if (!node.src.empty()) {
        out += " from=\"";
        out += node.src;
        out += "\"";
      }
      if (!node.summary.empty()) {
        out += " date=\"";
        out += node.summary;
        out += "\"";
      }
      if (!node.alt.empty()) {
        if (node.alt.rfind("about:", 0) == 0) {
          out += " about=\"";
          out += node.alt.substr(6);
          out += "\"";
        } else {
          out += " in-reply-to=\"";
          out += node.alt;
          out += "\"";
        }
      }
      out += "\n";
      for (NodeId c : node.children)
        serialize_node(doc, c, out, indent);
      out += pad;
      out += ":::\n\n";
      break;
    }

case NodeKind::Table: {
      // Prefer GFM pipes when every cell is inline-only; otherwise use
      // :::row / :::cell so nested blocks round-trip.
      // Alignment, spans and head / foot rows other than a leading row of
      // header cells need them too.
      bool needs_blocks = false;
      bool header_row = false;  // a pipe header row (and its --- line)
      size_t row_index = 0;
      for (NodeId row_id : node.children) {
        const Node& row = doc.get(row_id);
        if (row.kind != NodeKind::TableRow) continue;
        bool all_header = true, any_header = false;
        for (NodeId cell_id : row.children) {
          const Node& cell = doc.get(cell_id);
          if (cell.kind != NodeKind::TableCell) continue;
          if (!cell.children.empty() || cell.col_span > 1 || cell.row_span > 1 ||
              !cell.align.empty() || !cell.valign.empty())
            needs_blocks = true;
          all_header &= cell.level > 0;
          any_header |= cell.level > 0;
        }
        if (!row.align.empty() || !row.valign.empty() ||
            (row.level != 0 && !(row.level == 1 && row_index == 0 && all_header)))
          needs_blocks = true;
        if (any_header) header_row = true;
        ++row_index;
      }
      out += pad;
      out += ":::table";
      if (!node.float_side.empty()) out += " float=" + node.float_side;
      if (!node.align.empty()) out += " align=" + node.align;
      if (!node.valign.empty()) out += " valign=" + node.valign;
      if (!node.cols.empty() &&
          (needs_blocks || !header_row || node.cols.find('d') != std::string::npos))
        out += " cols=" + node.cols;
      if (node.width > 0) out += " width=" + std::to_string(node.width) + "%";
      out += "\n";
      if (needs_blocks) {
        for (NodeId row_id : node.children) {
          const Node& row = doc.get(row_id);
          if (row.kind != NodeKind::TableRow) {
            serialize_node(doc, row_id, out, indent + 2);
            continue;
          }
          out += pad;
          out += ":::row";
          if (row.level == 1) out += " part=head";
          else if (row.level == 2) out += " part=foot";
          if (!row.align.empty()) out += " align=" + row.align;
          if (!row.valign.empty()) out += " valign=" + row.valign;
          out += "\n";
          for (NodeId cell_id : row.children) {
            const Node& cell = doc.get(cell_id);
            if (cell.kind != NodeKind::TableCell) continue;
            out += pad;
            out += (cell.level > 0) ? ":::th" : ":::cell";
            if (cell.col_span > 1) out += " colspan=" + std::to_string(cell.col_span);
            if (cell.row_span > 1) out += " rowspan=" + std::to_string(cell.row_span);
            if (!cell.align.empty()) out += " align=" + cell.align;
            if (!cell.valign.empty()) out += " valign=" + cell.valign;
            if (cell.display_scale > 0.15f &&
                (cell.display_scale < 0.99f || cell.display_scale > 1.01f)) {
              out += " weight=";
              char buf[32];
              std::snprintf(buf, sizeof(buf), "%.3g", cell.display_scale);
              out += buf;
            }
            out += "\n";
            if (!cell.spans.empty()) {
              out += pad;
              out += "  ";
              serialize_inlines(cell, out);
              out += "\n";
            }
            for (NodeId c : cell.children)
              serialize_node(doc, c, out, indent + 2);
            out += pad;
            out += ":::\n";
          }
          out += pad;
          out += ":::\n";
        }
      } else {
        for (NodeId row_id : node.children) {
          const Node& row = doc.get(row_id);
          if (row.kind != NodeKind::TableRow) {
            serialize_node(doc, row_id, out, indent);
            continue;
          }
          out += pad;
          out += "|";
          bool any_header = false;
          for (NodeId cell_id : row.children) {
            const Node& cell = doc.get(cell_id);
            if (cell.kind != NodeKind::TableCell) continue;
            if (cell.level > 0) any_header = true;
            out += " ";
            // A '|' of the cell (a link target, code) is `\|`; plain text
            // comes escaped already.
            std::string text;
            serialize_inlines(cell, text);
            for (size_t k = 0; k < text.size(); ++k) {
              if (text[k] == '|' && (k == 0 || text[k - 1] != '\\'))
                out += '\\';
              out += text[k];
            }
            out += " |";
          }
          out += "\n";
          if (any_header) {
            out += pad;
            out += "|";
            size_t col = 0;
            for (NodeId cell_id : row.children) {
              if (doc.get(cell_id).kind != NodeKind::TableCell) continue;
              const char a = col < node.cols.size() ? node.cols[col] : 'l';
              out += a == 'c' ? " :---: |" : a == 'r' || a == 'd' ? " ---: |" : " --- |";
              ++col;
            }
            out += "\n";
          }
        }
      }
      out += pad;
      out += ":::\n\n";
      break;
    }

    case NodeKind::TableRow:
    case NodeKind::TableCell:
      for (NodeId c : node.children)
        serialize_node(doc, c, out, indent);
      break;

    case NodeKind::ListItem: {
      out += pad;
      // level > 0 means ordered list item with that display number
      if (node.level > 0) {
        out += std::to_string(node.level);
        out += ". ";
      } else {
        out += "- ";
      }
      if (node.label == "task" || node.label == "task-done") {
        out += (node.label == "task-done") ? "[x] " : "[ ] ";
      }
      if (!node.expanded && list_item_foldable(doc, id)) out += "[+] ";
      serialize_inlines(node, out);
      out += "\n";
      // Nested lists under this item
      for (NodeId c : node.children) {
        if (doc.get(c).kind == NodeKind::List)
          serialize_node(doc, c, out, indent + 2);
      }
      break;
    }

    case NodeKind::Image: {
      const std::string* href = image_link_href(node);
      out += pad;
      if (href) out += "[";
      out += "![";
      out += node.alt;
      out += "](";
      out += node.src;
      out += ")";
      if (href) {
        out += "](";
        out += *href;
        out += ")";
      }
      const bool scaled = node.display_scale > 0.05f &&
          (node.display_scale < 0.99f || node.display_scale > 1.01f);
      std::string attrs;
      auto add_attr = [&](const std::string& piece) {
        if (piece.empty()) return;
        if (!attrs.empty()) attrs += ' ';
        attrs += piece;
      };
      if (!node.float_side.empty()) add_attr("float=" + node.float_side);
      if (node.width > 0) add_attr("width=" + std::to_string(node.width));
      if (node.height > 0) add_attr("height=" + std::to_string(node.height));
      if (scaled) add_attr("scale=" + std::to_string(node.display_scale));
      if (!attrs.empty()) {
        out += '{';
        out += attrs;
        out += '}';
      }
      out += "\n\n";
      break;
    }

    case NodeKind::Summary: {
      out += pad;
      out += ":::summary";
      out += style_attr;
      out += "\n";
      for (NodeId c : node.children) serialize_node(doc, c, out, indent);
      out += pad;
      out += ":::\n\n";
      break;
    }

    case NodeKind::Stretch: {
      out += pad;
      out += ":::stretch";
      if (!node.summary.empty()) {
        out += " summary=\"";
        out += node.summary;
        out += "\"";
      }
      out += "\n";
      for (NodeId c : node.children) {
        serialize_node(doc, c, out, indent + 2);
      }
      out += pad;
      out += ":::\n\n";
      break;
    }

    case NodeKind::Columns: {
      out += pad;
      out += ":::columns\n";
      for (NodeId c : node.children) {
        serialize_node(doc, c, out, indent + 2);
      }
      out += pad;
      out += ":::\n\n";
      break;
    }

    case NodeKind::Column: {
      out += pad;
      out += ":::column";
      if (node.display_scale > 0.15f &&
          (node.display_scale < 0.99f || node.display_scale > 1.01f)) {
        out += " weight=";
        out += std::to_string(node.display_scale);
      }
      out += "\n";
      for (NodeId c : node.children) {
        serialize_node(doc, c, out, indent + 2);
      }
      out += pad;
      out += ":::\n\n";
      break;
    }

    case NodeKind::List:
      for (NodeId c : node.children) {
        serialize_node(doc, c, out, indent);
      }
      out += "\n";
      break;

    default:
      for (NodeId c : node.children) {
        serialize_node(doc, c, out, indent);
      }
      break;
  }
}

}  // namespace

std::string serialize_markup(const Document& doc) {
  std::string out;
  if (!doc.meta.front_matter.empty())
    out += "---\n" + doc.meta.front_matter + "\n---\n\n";
  if (doc.root != INVALID_NODE) {
    serialize_node(doc, doc.root, out, 0);
  }
  return out;
}

// ---------------------------------------------------------------------------
// S-expression format (experimental)
// ---------------------------------------------------------------------------

namespace {

size_t read_kwargs(const std::vector<SExpr>& kids, size_t start,
                   std::string* summary, bool* expanded, float* weight,
                   float* scale, std::string* alt, std::string* label = nullptr,
                   std::string* lang = nullptr) {
  size_t i = start;
  while (i + 1 < kids.size() && kids[i].kind == SExpr::Kind::Atom &&
         !kids[i].text.empty() && kids[i].text[0] == ':') {
    const std::string& k = kids[i].text;
    const SExpr& v = kids[i + 1];
    if (k == ":summary" && summary) *summary = sexpr_text(v);
    else if (k == ":expanded" && expanded) *expanded = sexpr_bool(v, true);
    else if (k == ":weight" && weight) *weight = sexpr_float(v, 1.f);
    else if (k == ":scale" && scale) *scale = sexpr_float(v, 1.f);
    else if (k == ":alt" && alt) *alt = sexpr_text(v);
    else if ((k == ":label" || k == ":anchor") && label) *label = sexpr_text(v);
    else if ((k == ":lang" || k == ":language") && lang) *lang = sexpr_text(v);
    // :title / :author handled at doc root only
    i += 2;
  }
  return i;
}

size_t read_meta_kwargs(const std::vector<SExpr>& kids, size_t start,
                        DocumentMeta& meta) {
  size_t i = start;
  while (i + 1 < kids.size() && kids[i].kind == SExpr::Kind::Atom &&
         !kids[i].text.empty() && kids[i].text[0] == ':') {
    const std::string& k = kids[i].text;
    const SExpr& v = kids[i + 1];
    if (k == ":title") meta.title = sexpr_text(v);
    else if (k == ":lang" || k == ":language") meta.lang = sexpr_text(v);
    else if (k == ":author") meta.author = sexpr_text(v);
    i += 2;
  }
  return i;
}

void append_inline_from_sexpr(Node& node, const SExpr& e) {
  if (e.kind == SExpr::Kind::String ||
      (e.kind == SExpr::Kind::Atom && !e.text.empty() && e.text[0] != ':')) {
    InlineSpan sp;
    sp.kind = InlineKind::Text;
    sp.text = sexpr_text(e);
    if (!sp.text.empty()) node.spans.push_back(std::move(sp));
    return;
  }
  if (e.kind != SExpr::Kind::List || e.kids.empty()) return;
  const SExpr& head = e.kids[0];
  if (!is_atom(head, "em") && !is_atom(head, "strong") &&
      !is_atom(head, "strike") && !is_atom(head, "s") &&
      !is_atom(head, "code") && !is_atom(head, "a") &&
      !is_atom(head, "cite") && !is_atom(head, "fnref") &&
      !is_atom(head, "text") && !is_atom(head, "img") &&
      !is_atom(head, "image") && !is_atom(head, "math") &&
      !is_atom(head, "author") && !is_atom(head, "published") &&
      !is_atom(head, "updated"))
    return;

  if (is_atom(head, "author") || is_atom(head, "published") ||
      is_atom(head, "updated")) {
    // Byline fields (attribution.hpp): (author :ref "hn:user?id=x" "x"),
    // (published :datetime "2026-12-01" :href "…" "Dec 1").
    InlineSpan sp;
    sp.kind = InlineKind::Text;
    sp.rel = head.text;
    for (size_t i = 1; i < e.kids.size(); ++i) {
      const SExpr& k = e.kids[i];
      if (k.kind == SExpr::Kind::Atom && !k.text.empty() && k.text[0] == ':' &&
          i + 1 < e.kids.size()) {
        const std::string v = sexpr_text(e.kids[++i]);
        if (k.text == ":ref" || k.text == ":href") sp.href = v;
        else if (k.text == ":datetime") sp.datetime = v;
        else if (k.text == ":rel") sp.rel += " " + v;
        continue;
      }
      sp.text += sexpr_text(k);
    }
    if (!sp.href.empty()) sp.kind = InlineKind::Link;
    node.spans.push_back(std::move(sp));
    return;
  }

  if (is_atom(head, "math")) {
    // (math "x^2" :display t) in running text
    std::string tex;
    bool display = false;
    for (size_t i = 1; i < e.kids.size(); ++i) {
      const SExpr& k = e.kids[i];
      if (k.kind == SExpr::Kind::Atom && k.text == ":display") {
        display = true;
        if (i + 1 < e.kids.size() && e.kids[i + 1].kind == SExpr::Kind::Atom &&
            (e.kids[i + 1].text == "nil" || e.kids[i + 1].text == "false")) {
          display = false;
        }
        if (i + 1 < e.kids.size() && e.kids[i + 1].kind == SExpr::Kind::Atom &&
            e.kids[i + 1].text[0] != ':')
          ++i;
      } else if (tex.empty()) {
        tex = sexpr_text(k);
      }
    }
    if (tex.empty()) return;
    node.spans.push_back(inline_math(std::move(tex), display));
    return;
  }

  if (is_atom(head, "img") || is_atom(head, "image")) {
    // (img "src" :alt "…" :width 16 :height 16 :href "…") in running text
    std::string src, alt, href;
    int w = 0, h = 0;
    for (size_t i = 1; i < e.kids.size(); ++i) {
      const SExpr& k = e.kids[i];
      if (k.kind == SExpr::Kind::Atom && !k.text.empty() && k.text[0] == ':' &&
          i + 1 < e.kids.size()) {
        const SExpr& v = e.kids[++i];
        if (k.text == ":src") src = sexpr_text(v);
        else if (k.text == ":alt") alt = sexpr_text(v);
        else if (k.text == ":href") href = sexpr_text(v);
        else if (k.text == ":width") w = sexpr_int(v, 0);
        else if (k.text == ":height") h = sexpr_int(v, 0);
      } else if (src.empty()) {
        src = sexpr_text(k);
      }
    }
    if (src.empty()) return;
    InlineSpan sp = inline_image(std::move(src), std::move(alt), w, h);
    sp.href = std::move(href);
    node.spans.push_back(std::move(sp));
    return;
  }

  if (is_atom(head, "fnref")) {
    // (fnref "key") or (fnref :key "key" "mark")
    InlineSpan sp;
    sp.kind = InlineKind::FootnoteRef;
    for (size_t i = 1; i < e.kids.size(); ++i) {
      if (e.kids[i].kind == SExpr::Kind::Atom && e.kids[i].text == ":key" &&
          i + 1 < e.kids.size()) {
        sp.href = sexpr_text(e.kids[++i]);
      } else if (sp.href.empty()) {
        sp.href = sexpr_text(e.kids[i]);
      } else {
        sp.text += sexpr_text(e.kids[i]);
      }
    }
    if (sp.href.empty()) return;
    if (sp.text.empty()) sp.text = sp.href;
    node.spans.push_back(std::move(sp));
    return;
  }

  if (is_atom(head, "a")) {
    InlineSpan sp;
    sp.kind = InlineKind::Link;
    size_t i = 1;
    if (i < e.kids.size() &&
        !(e.kids[i].kind == SExpr::Kind::Atom && !e.kids[i].text.empty() &&
          e.kids[i].text[0] == ':')) {
      sp.href = sexpr_text(e.kids[i]);
      ++i;
    }
    while (i + 1 < e.kids.size() && e.kids[i].kind == SExpr::Kind::Atom &&
           !e.kids[i].text.empty() && e.kids[i].text[0] == ':') {
      const std::string& k = e.kids[i].text;
      if (k == ":rel" || k == ":relation") sp.rel = sexpr_text(e.kids[i + 1]);
      else if (k == ":href") sp.href = sexpr_text(e.kids[i + 1]);
      else if (k == ":datetime") sp.datetime = sexpr_text(e.kids[i + 1]);
      i += 2;
    }
    for (; i < e.kids.size(); ++i) {
      if (e.kids[i].kind == SExpr::Kind::Atom && !e.kids[i].text.empty() &&
          e.kids[i].text[0] == ':') {
        if (i + 1 < e.kids.size()) ++i;
        continue;
      }
      sp.text += sexpr_text(e.kids[i]);
    }
    node.spans.push_back(std::move(sp));
    return;
  }
  if (is_atom(head, "cite")) {
    InlineSpan sp;
    sp.kind = InlineKind::Cite;
    size_t i = 1;
    while (i + 1 < e.kids.size() && e.kids[i].kind == SExpr::Kind::Atom &&
           !e.kids[i].text.empty() && e.kids[i].text[0] == ':') {
      const std::string& k = e.kids[i].text;
      if (k == ":key" || k == ":id") sp.href = sexpr_text(e.kids[i + 1]);
      i += 2;
    }
    // Bare first string may be the key when no :key
    if (sp.href.empty() && i < e.kids.size()) {
      sp.href = sexpr_text(e.kids[i]);
      ++i;
    }
    for (; i < e.kids.size(); ++i) {
      if (e.kids[i].kind == SExpr::Kind::Atom && !e.kids[i].text.empty() &&
          e.kids[i].text[0] == ':') {
        if (i + 1 < e.kids.size()) ++i;
        continue;
      }
      if (!sp.text.empty()) sp.text.push_back(' ');
      sp.text += sexpr_text(e.kids[i]);
    }
    if (sp.text.empty() && !sp.href.empty()) sp.text = sp.href;
    node.spans.push_back(std::move(sp));
    return;
  }
  InlineKind kind = InlineKind::Text;
  if (is_atom(head, "em"))
    kind = InlineKind::Emphasis;
  else if (is_atom(head, "strong"))
    kind = InlineKind::Strong;
  else if (is_atom(head, "strike") || is_atom(head, "s"))
    kind = InlineKind::Strike;
  else if (is_atom(head, "code"))
    kind = InlineKind::Code;
  InlineSpan sp;
  sp.kind = kind;
  if (kind_mark(kind) == 0) {
    for (size_t i = 1; i < e.kids.size(); ++i) sp.text += sexpr_text(e.kids[i]);
    node.spans.push_back(std::move(sp));
    return;
  }
  // (strong "a " (em "b") (a "url" "c")): nested forms keep their own kind
  // and take this one as a mark.
  auto flush = [&]() {
    if (sp.text.empty()) return;
    node.spans.push_back(std::move(sp));
    sp = InlineSpan{};
    sp.kind = kind;
  };
  for (size_t i = 1; i < e.kids.size(); ++i) {
    const SExpr& k = e.kids[i];
    if (k.kind != SExpr::Kind::List) {
      sp.text += sexpr_text(k);
      continue;
    }
    flush();
    const size_t from = node.spans.size();
    append_inline_from_sexpr(node, k);
    for (size_t j = from; j < node.spans.size(); ++j)
      add_mark(node.spans[j], kind);
  }
  flush();
}

void fill_inlines(Node& node, const std::vector<SExpr>& kids, size_t from) {
  for (size_t i = from; i < kids.size(); ++i) {
    // Skip :keyword value pairs (e.g. :id 12) so they never become text.
    if (kids[i].kind == SExpr::Kind::Atom && !kids[i].text.empty() &&
        kids[i].text[0] == ':') {
      if (i + 1 < kids.size()) ++i;
      continue;
    }
    append_inline_from_sexpr(node, kids[i]);
  }
}

void parse_sexpr_node(Document& doc, NodeId parent, const SExpr& e);

void parse_sexpr_children(Document& doc, NodeId parent,
                          const std::vector<SExpr>& kids, size_t from) {
  for (size_t i = from; i < kids.size(); ++i) {
    const SExpr& c = kids[i];
    if (c.kind == SExpr::Kind::Atom && !c.text.empty() && c.text[0] == ':') {
      ++i;
      continue;
    }
    if (c.kind == SExpr::Kind::String) {
      NodeId n = doc.create(NodeKind::Paragraph, parent);
      append_inline_from_sexpr(doc.get(n), c);
      continue;
    }
    parse_sexpr_node(doc, parent, c);
  }
}

// Table alignment keywords (:align :valign; tables also :cols :width,
// rows :part head|foot) from the leading keyword pairs of a form.
void read_table_kwargs(Node& n, const std::vector<SExpr>& kids) {
  for (size_t k = 1; k + 1 < kids.size(); k += 2) {
    const SExpr& key = kids[k];
    if (key.kind != SExpr::Kind::Atom || key.text.empty() || key.text[0] != ':') break;
    const std::string v = sexpr_text(kids[k + 1]);
    if (key.text == ":align") {
      n.align = canonical_align(v);
      if (n.kind == NodeKind::Table && n.align == "decimal") n.align.clear();
    } else if (key.text == ":valign") {
      n.valign = canonical_valign(v);
    } else if (key.text == ":cols" && n.kind == NodeKind::Table) {
      n.cols = canonical_cols(v);
    } else if (key.text == ":width" && n.kind == NodeKind::Table) {
      n.width = table_width_percent(v);
    } else if (key.text == ":part" && n.kind == NodeKind::TableRow) {
      n.level = v == "head" ? 1 : v == "foot" ? 2 : 0;
    }
  }
}

void parse_sexpr_node(Document& doc, NodeId parent, const SExpr& e) {
  if (e.kind != SExpr::Kind::List || e.kids.empty()) {
    if (e.kind == SExpr::Kind::String) {
      NodeId n = doc.create(NodeKind::Paragraph, parent);
      append_inline_from_sexpr(doc.get(n), e);
    }
    return;
  }
  const SExpr& head = e.kids[0];
  if (head.kind != SExpr::Kind::Atom) return;
  const std::string& tag = head.text;

  if (tag == "doc") {
    size_t i = read_meta_kwargs(e.kids, 1, doc.meta);
    parse_sexpr_children(doc, parent, e.kids, i);
    return;
  }

  if (tag == "heading" || tag == "header") {
    NodeId n = doc.create(NodeKind::Header, parent);
    std::string label;
    size_t i = 1;
    // Historical (heading 2 ...) forms supplied a soft depth hint. Plain
    // (heading ...) is the unranked title, just like the old (header ...).
    auto depth_arg = [&](size_t at) {
      if (tag != "heading" || at >= e.kids.size() ||
          e.kids[at].kind != SExpr::Kind::Atom) return false;
      std::string_view value = e.kids[at].text;
      if (!value.empty() && (value.front() == '-' || value.front() == '+'))
        value.remove_prefix(1);
      return !value.empty() && std::all_of(value.begin(), value.end(),
          [](unsigned char c) { return c >= '0' && c <= '9'; });
    };
    if (depth_arg(i)) doc.get(n).level = sexpr_int(e.kids[i++], 0);
    i = read_kwargs(e.kids, i, nullptr, nullptr, nullptr, nullptr, nullptr,
                           &label);
    if (depth_arg(i)) doc.get(n).level = sexpr_int(e.kids[i++], 0);
    if (!label.empty()) doc.get(n).label = label;
    fill_inlines(doc.get(n), e.kids, i);
    return;
  }

  if (tag == "article") {
    NodeId n = doc.create(NodeKind::Article, parent);
    std::string label;
    size_t i = read_kwargs(e.kids, 1, nullptr, nullptr, nullptr, nullptr, nullptr,
                           &label);
    if (!label.empty()) doc.get(n).label = label;
    parse_sexpr_children(doc, n, e.kids, i);
    return;
  }

  if (tag == "section") {
    NodeId n = doc.create(NodeKind::Section, parent);
    std::string label;
    size_t i = read_kwargs(e.kids, 1, nullptr, nullptr, nullptr, nullptr, nullptr,
                           &label);
    if (!label.empty()) doc.get(n).label = label;
    parse_sexpr_children(doc, n, e.kids, i);
    return;
  }

  if (tag == "h") {
    NodeId n = doc.create(NodeKind::Header, parent);
    size_t i = 1;
    int level = 1;
    std::string label;
    // Optional kwargs before or after level
    if (i < e.kids.size() && e.kids[i].kind == SExpr::Kind::Atom &&
        !e.kids[i].text.empty() && e.kids[i].text[0] != ':')
      level = std::max(1, std::min(6, sexpr_int(e.kids[i++], 1)));
    i = read_kwargs(e.kids, i, nullptr, nullptr, nullptr, nullptr, nullptr, &label);
    if (i < e.kids.size() && e.kids[i].kind == SExpr::Kind::Atom &&
        e.kids[i].text.size() == 1 && e.kids[i].text[0] >= '1' &&
        e.kids[i].text[0] <= '6')
      level = std::max(1, std::min(6, sexpr_int(e.kids[i++], 1)));
    doc.get(n).level = level;
    if (!label.empty()) doc.get(n).label = label;
    fill_inlines(doc.get(n), e.kids, i);
    return;
  }

  if (tag == "p" || tag == "para" || tag == "paragraph") {
    NodeId n = doc.create(NodeKind::Paragraph, parent);
    std::string label;
    size_t i = read_kwargs(e.kids, 1, nullptr, nullptr, nullptr, nullptr, nullptr,
                           &label);
    if (!label.empty()) doc.get(n).label = label;
    fill_inlines(doc.get(n), e.kids, i);
    return;
  }

  if (tag == "quote" || tag == "blockquote") {
    NodeId n = doc.create(NodeKind::BlockQuote, parent);
    std::string label;
    size_t i = read_kwargs(e.kids, 1, nullptr, nullptr, nullptr, nullptr, nullptr,
                           &label);
    if (!label.empty()) doc.get(n).label = label;
    fill_inlines(doc.get(n), e.kids, i);
    return;
  }

  // (aside :side "left" (p …) …): a box of blocks beside the flow; an
  // aside of plain text stays a note, as before.
  // (page :label "page-3" :src "file:///a.pdf//page:3" :width 1224 :height 1584)
  if (tag == "page") {
    NodeId n = doc.create(NodeKind::Page, parent);
    Node& pg = doc.get(n);
    for (size_t i = 1; i + 1 < e.kids.size(); i += 2) {
      if (e.kids[i].kind != SExpr::Kind::Atom) break;
      const std::string& k = e.kids[i].text;
      const std::string v = sexpr_text(e.kids[i + 1]);
      int num = 0;
      std::from_chars(v.data(), v.data() + v.size(), num);
      if (k == ":src") pg.src = v;
      else if (k == ":alt") pg.alt = v;
      else if (k == ":label" || k == ":anchor") pg.label = v;
      else if (k == ":width") pg.width = std::max(0, num);
      else if (k == ":height") pg.height = std::max(0, num);
    }
    return;
  }

  if (tag == "chrome") {
    NodeId n = doc.create(NodeKind::Chrome, parent);
    size_t i = 1;
    while (i + 1 < e.kids.size() && e.kids[i].kind == SExpr::Kind::Atom &&
           !e.kids[i].text.empty() && e.kids[i].text[0] == ':') {
      const std::string& k = e.kids[i].text;
      const std::string v = sexpr_text(e.kids[i + 1]);
      if (k == ":role") doc.get(n).summary = v;
      else if (k == ":label" || k == ":anchor") doc.get(n).label = v;
      i += 2;
    }
    parse_sexpr_children(doc, n, e.kids, i);
    return;
  }

  if (tag == "aside") {
    bool blocks = false;
    for (size_t k = 1; k < e.kids.size(); ++k) {
      const SExpr& c = e.kids[k];
      if (c.kind == SExpr::Kind::List && !c.kids.empty() &&
          c.kids[0].kind == SExpr::Kind::Atom) {
        const std::string& h = c.kids[0].text;
        if (h != "em" && h != "strong" && h != "strike" && h != "s" &&
            h != "code" && h != "a" && h != "cite" && h != "fnref" &&
            h != "text" && h != "img" && h != "image" && h != "math")
          blocks = true;
      }
    }
    if (blocks) {
      NodeId n = doc.create(NodeKind::Aside, parent);
      size_t i = 1;
      while (i + 1 < e.kids.size() && e.kids[i].kind == SExpr::Kind::Atom &&
             !e.kids[i].text.empty() && e.kids[i].text[0] == ':') {
        const std::string& k = e.kids[i].text;
        const std::string v = sexpr_text(e.kids[i + 1]);
        if (k == ":side" && (v == "left" || v == "right")) doc.get(n).src = v;
        else if (k == ":label" || k == ":anchor") doc.get(n).label = v;
        i += 2;
      }
      parse_sexpr_children(doc, n, e.kids, i);
      return;
    }
  }

  if (tag == "infobox" || tag == "properties" || tag == "property") {
    const NodeKind kind = tag == "infobox" ? NodeKind::Infobox :
        tag == "properties" ? NodeKind::Properties : NodeKind::Property;
    parse_sexpr_children(doc, doc.create(kind, parent), e.kids, 1);
    return;
  }
  if (doc.get(parent).kind == NodeKind::Property && (tag == "name" || tag == "value")) {
    const NodeId n = doc.create(tag == "name" ? NodeKind::PropertyName : NodeKind::PropertyValue,
                                parent);
    fill_inlines(doc.get(n), e.kids, 1);
    return;
  }

  if (tag == "note" || tag == "aside" || tag == "callout") {
    NodeId n = doc.create(NodeKind::Note, parent);
    std::string label, kind;
    size_t i = read_kwargs(e.kids, 1, nullptr, nullptr, nullptr, nullptr, nullptr,
                           &label, &kind);
    if (!label.empty()) doc.get(n).label = label;
    if (!kind.empty()) doc.get(n).src = kind;  // note subtype
    fill_inlines(doc.get(n), e.kids, i);
    return;
  }

  if (tag == "thread") {
    NodeId n = doc.create(NodeKind::Thread, parent);
    std::string label, subject;
    size_t i = 1;
    while (i + 1 < e.kids.size() && e.kids[i].kind == SExpr::Kind::Atom &&
           !e.kids[i].text.empty() && e.kids[i].text[0] == ':') {
      const std::string& k = e.kids[i].text;
      const std::string v = sexpr_text(e.kids[i + 1]);
      if (k == ":id" || k == ":label") label = v;
      else if (k == ":subject" || k == ":title") subject = v;
      i += 2;
    }
    if (!label.empty()) doc.get(n).label = label;
    if (!subject.empty()) set_thread_title(doc, n, subject);  // alias of (heading …)
    parse_sexpr_children(doc, n, e.kids, i);
    return;
  }

  if (tag == "message" || tag == "comment") {
    NodeId n = doc.create(NodeKind::Message, parent);
    std::string label, from, date, reply, about;
    size_t i = 1;
    while (i + 1 < e.kids.size() && e.kids[i].kind == SExpr::Kind::Atom &&
           !e.kids[i].text.empty() && e.kids[i].text[0] == ':') {
      const std::string& k = e.kids[i].text;
      const std::string v = sexpr_text(e.kids[i + 1]);
      if (k == ":id" || k == ":label") label = v;
      else if (k == ":from" || k == ":author" || k == ":by") from = v;
      else if (k == ":date" || k == ":at") date = v;
      else if (k == ":in-reply-to" || k == ":reply-to" || k == ":parent")
        reply = v;
      else if (k == ":about") about = v;
      i += 2;
    }
    if (!label.empty()) doc.get(n).label = label;
    if (!from.empty()) doc.get(n).src = from;
    if (!date.empty()) doc.get(n).summary = date;
    if (!reply.empty()) {
      if (!reply.empty() && reply[0] == '#') reply.erase(reply.begin());
      doc.get(n).alt = reply;
    } else if (!about.empty()) {
      doc.get(n).alt = about.rfind("about:", 0) == 0
                           ? about
                           : (std::string("about:") +
                              (about.empty() || about[0] == '#' ? about
                                                                : ("#" + about)));
    }
    parse_sexpr_children(doc, n, e.kids, i);
    return;
  }

  if (tag == "codeblock" || tag == "pre") {
    NodeId n = doc.create(NodeKind::CodeBlock, parent);
    std::string label, lang;
    size_t i = read_kwargs(e.kids, 1, nullptr, nullptr, nullptr, nullptr, nullptr,
                           &label, &lang);
    if (!label.empty()) doc.get(n).label = label;
    if (!lang.empty()) doc.get(n).src = lang;
    // Remaining strings become the code body (joined)
    std::string body;
    for (; i < e.kids.size(); ++i) {
      if (e.kids[i].kind == SExpr::Kind::Atom && !e.kids[i].text.empty() &&
          e.kids[i].text[0] == ':') {
        ++i;
        continue;
      }
      if (!body.empty()) body.push_back('\n');
      body += sexpr_text(e.kids[i]);
    }
    if (!body.empty()) {
      InlineSpan sp;
      sp.kind = InlineKind::Code;
      sp.text = body;
      doc.get(n).spans.push_back(std::move(sp));
    }
    return;
  }

  // (code :lang "…" "body…") as block when :lang present or multiple lines
  if (tag == "code") {
    std::string label, lang;
    size_t i = read_kwargs(e.kids, 1, nullptr, nullptr, nullptr, nullptr, nullptr,
                           &label, &lang);
    bool looks_block = !lang.empty() || (e.kids.size() - i) > 1;
    if (looks_block || !lang.empty()) {
      NodeId n = doc.create(NodeKind::CodeBlock, parent);
      if (!label.empty()) doc.get(n).label = label;
      if (!lang.empty()) doc.get(n).src = lang;
      std::string body;
      for (; i < e.kids.size(); ++i) {
        if (e.kids[i].kind == SExpr::Kind::Atom && !e.kids[i].text.empty() &&
            e.kids[i].text[0] == ':') {
          ++i;
          continue;
        }
        if (!body.empty()) body.push_back('\n');
        body += sexpr_text(e.kids[i]);
      }
      InlineSpan sp;
      sp.kind = InlineKind::Code;
      sp.text = body;
      doc.get(n).spans.push_back(std::move(sp));
      return;
    }
    // else: single inline-ish — still create a short code block for top-level
    NodeId n = doc.create(NodeKind::CodeBlock, parent);
    fill_inlines(doc.get(n), e.kids, i);
    for (auto& sp : doc.get(n).spans) sp.kind = InlineKind::Code;
    return;
  }

  if (tag == "deflist" || tag == "dl") {
    NodeId n = doc.create(NodeKind::DefList, parent);
    std::string label;
    size_t i = read_kwargs(e.kids, 1, nullptr, nullptr, nullptr, nullptr, nullptr,
                           &label);
    if (!label.empty()) doc.get(n).label = label;
    parse_sexpr_children(doc, n, e.kids, i);
    return;
  }

  if (tag == "term" || tag == "dt") {
    NodeId n = doc.create(NodeKind::Term, parent);
    std::string label;
    size_t i = read_kwargs(e.kids, 1, nullptr, nullptr, nullptr, nullptr, nullptr,
                           &label);
    if (!label.empty()) doc.get(n).label = label;
    fill_inlines(doc.get(n), e.kids, i);
    return;
  }

  if (tag == "def" || tag == "dd" || tag == "definition") {
    NodeId n = doc.create(NodeKind::Definition, parent);
    std::string label;
    size_t i = read_kwargs(e.kids, 1, nullptr, nullptr, nullptr, nullptr, nullptr,
                           &label);
    if (!label.empty()) doc.get(n).label = label;
    // Allow nested blocks or plain inlines
    bool has_block = false;
    for (size_t j = i; j < e.kids.size(); ++j) {
      const SExpr& c = e.kids[j];
      if (c.kind == SExpr::Kind::List && !c.kids.empty() &&
          c.kids[0].kind == SExpr::Kind::Atom) {
        const std::string& ht = c.kids[0].text;
        if (ht != "em" && ht != "strong" && ht != "strike" && ht != "s" &&
            ht != "code" && ht != "a" && ht != "text") {
          has_block = true;
          break;
        }
      }
    }
    if (has_block)
      parse_sexpr_children(doc, n, e.kids, i);
    else
      fill_inlines(doc.get(n), e.kids, i);
    return;
  }

  if (tag == "collection") {
    NodeId n = doc.create(NodeKind::Collection, parent);
    size_t i = 1;
    std::string label;
    while (i + 1 < e.kids.size() && e.kids[i].kind == SExpr::Kind::Atom &&
           starts_with(e.kids[i].text, ":")) {
      const std::string& k = e.kids[i].text;
      if (k == ":view") doc.get(n).summary = sexpr_text(e.kids[i + 1]);
      else if (k == ":label" || k == ":anchor") label = sexpr_text(e.kids[i + 1]);
      i += 2;
    }
    if (!label.empty()) doc.get(n).label = label;
    parse_sexpr_children(doc, n, e.kids, i);
    return;
  }

  if (tag == "figure") {
    NodeId n = doc.create(NodeKind::Figure, parent);
    std::string label;
    size_t i = read_kwargs(e.kids, 1, nullptr, nullptr, nullptr, nullptr, nullptr,
                           &label);
    if (!label.empty()) doc.get(n).label = label;
    for (size_t k = 1; k + 1 < i; k += 2)
      if (is_atom(e.kids[k], ":float")) {
        std::string side = sexpr_text(e.kids[k + 1]);
        if (side == "left" || side == "right") doc.get(n).float_side = side;
      }
    parse_sexpr_children(doc, n, e.kids, i);
    return;
  }

  if (tag == "caption" || tag == "metadata") {
    NodeId n = doc.create(tag == "metadata" ? NodeKind::Metadata : NodeKind::Caption,
                          parent);
    fill_inlines(doc.get(n), e.kids, 1);
    return;
  }

  if (tag == "biblio" || tag == "bibliography") {
    NodeId n = doc.create(NodeKind::Biblio, parent);
    std::string label;
    size_t i = read_kwargs(e.kids, 1, nullptr, nullptr, nullptr, nullptr, nullptr,
                           &label);
    if (!label.empty()) doc.get(n).label = label;
    parse_sexpr_children(doc, n, e.kids, i);
    return;
  }

  if (tag == "footnote" || tag == "fn") {
    NodeId n = doc.create(NodeKind::Footnote, parent);
    size_t i = 1;
    while (i + 1 < e.kids.size() && e.kids[i].kind == SExpr::Kind::Atom &&
           !e.kids[i].text.empty() && e.kids[i].text[0] == ':') {
      if (e.kids[i].text == ":key" || e.kids[i].text == ":label")
        doc.get(n).label = sexpr_text(e.kids[i + 1]);
      i += 2;
    }
    parse_sexpr_children(doc, n, e.kids, i);
    return;
  }

  if (tag == "ref" || tag == "biblio-entry") {
    NodeId n = doc.create(NodeKind::BiblioEntry, parent);
    std::string label, key;
    size_t i = read_kwargs(e.kids, 1, nullptr, nullptr, nullptr, nullptr, nullptr,
                           &label, &key);
    // :key may land in lang slot of read_kwargs — also scan manually
    if (!label.empty()) doc.get(n).label = label;
    // Re-scan for :key
    for (size_t j = 1; j + 1 < e.kids.size(); ++j) {
      if (e.kids[j].kind == SExpr::Kind::Atom && e.kids[j].text == ":key") {
        doc.get(n).label = sexpr_text(e.kids[j + 1]);
        break;
      }
    }
    if (doc.get(n).label.empty() && !key.empty()) doc.get(n).label = key;
    // skip kwargs for inlines
    i = 1;
    while (i + 1 < e.kids.size() && e.kids[i].kind == SExpr::Kind::Atom &&
           !e.kids[i].text.empty() && e.kids[i].text[0] == ':')
      i += 2;
    fill_inlines(doc.get(n), e.kids, i);
    return;
  }

  if (tag == "hr") {
    doc.create(NodeKind::HorizontalRule, parent);
    return;
  }

  if (tag == "include" || tag == "transclude") {
    NodeId n = doc.create(NodeKind::Transclude, parent);
    std::string excerpt, label;
    size_t i = read_kwargs(e.kids, 1, &excerpt, nullptr, nullptr, nullptr, nullptr,
                           &label);
    // Also accept :excerpt explicitly via summary slot; re-scan for clarity
    for (size_t j = 1; j + 1 < e.kids.size(); ++j) {
      if (e.kids[j].kind != SExpr::Kind::Atom) continue;
      const std::string& k = e.kids[j].text;
      if (k == ":excerpt" || k == ":range") {
        excerpt = sexpr_text(e.kids[j + 1]);
      } else if (k == ":src" || k == ":href") {
        // handled below as positional too
      }
    }
    // Positional src: first non-kw string
    i = 1;
    while (i + 1 < e.kids.size() && e.kids[i].kind == SExpr::Kind::Atom &&
           !e.kids[i].text.empty() && e.kids[i].text[0] == ':')
      i += 2;
    if (i < e.kids.size()) {
      doc.get(n).src = sexpr_text(e.kids[i]);
      ++i;
    }
    if (!excerpt.empty()) doc.get(n).summary = excerpt;
    if (!label.empty()) doc.get(n).label = label;
    return;
  }

  if (tag == "table") {
    NodeId n = doc.create(NodeKind::Table, parent);
    std::string label;
    size_t i = read_kwargs(e.kids, 1, nullptr, nullptr, nullptr, nullptr, nullptr,
                           &label);
    if (!label.empty()) doc.get(n).label = label;
    for (size_t k = 1; k + 1 < i; k += 2)
      if (is_atom(e.kids[k], ":float")) {
        std::string side = sexpr_text(e.kids[k + 1]);
        if (side == "left" || side == "right") doc.get(n).float_side = side;
      }
    read_table_kwargs(doc.get(n), e.kids);
    parse_sexpr_children(doc, n, e.kids, i);
    return;
  }

  if (tag == "tr" || tag == "row") {
    NodeId n = doc.create(NodeKind::TableRow, parent);
    read_table_kwargs(doc.get(n), e.kids);
    parse_sexpr_children(doc, n, e.kids, 1);
    return;
  }

  if (tag == "td" || tag == "th" || tag == "cell") {
    NodeId n = doc.create(NodeKind::TableCell, parent);
    doc.get(n).level = (tag == "th") ? 1 : 0;
    float weight = 1.f;
    size_t i =
        read_kwargs(e.kids, 1, nullptr, nullptr, &weight, nullptr, nullptr);
    for (size_t k = 1; k + 1 < i; k += 2) {
      if (is_atom(e.kids[k], ":colspan"))
        doc.get(n).col_span = std::clamp(sexpr_int(e.kids[k + 1], 1), 1, 1000);
      else if (is_atom(e.kids[k], ":rowspan"))
        doc.get(n).row_span = std::clamp(sexpr_int(e.kids[k + 1], 1), 1, 65534);
    }
    if (weight > 0.15f && weight < 20.f) doc.get(n).display_scale = weight;
    read_table_kwargs(doc.get(n), e.kids);
    while (i + 1 < e.kids.size() && e.kids[i].kind == SExpr::Kind::Atom &&
           !e.kids[i].text.empty() && e.kids[i].text[0] == ':')
      i += 2;
    // Mixed content: nested block forms become children; atoms/strings are
    // inlines. Prefer children when any List is present so nested
    // paragraphs/lists/code blocks round-trip.
    size_t first_list = e.kids.size();
    for (size_t j = i; j < e.kids.size(); ++j) {
      if (e.kids[j].kind == SExpr::Kind::List) {
        first_list = j;
        break;
      }
    }
    if (first_list < e.kids.size()) {
      if (first_list > i) {
        std::vector<SExpr> prefix(
            e.kids.begin() + static_cast<std::ptrdiff_t>(i),
            e.kids.begin() + static_cast<std::ptrdiff_t>(first_list));
        fill_inlines(doc.get(n), prefix, 0);
      }
      parse_sexpr_children(doc, n, e.kids, first_list);
    } else {
      fill_inlines(doc.get(n), e.kids, i);
    }
    return;
  }

  if (tag == "img" || tag == "image") {
    NodeId n = doc.create(NodeKind::Image, parent);
    size_t i = 1;
    // Optional leading kwargs (:id, …), then src string, then more kwargs.
    i = read_kwargs(e.kids, i, nullptr, nullptr, nullptr, nullptr, nullptr);
    if (i < e.kids.size()) {
      doc.get(n).src = sexpr_text(e.kids[i]);
      ++i;
    }
    std::string alt;
    float scale = 1.f;
    i = read_kwargs(e.kids, i, nullptr, nullptr, nullptr, &scale, &alt);
    doc.get(n).alt = alt;
    for (size_t k = 1; k + 1 < e.kids.size(); ++k) {
      if (is_atom(e.kids[k], ":float")) {
        std::string side = sexpr_text(e.kids[k + 1]);
        if (side == "left" || side == "right") doc.get(n).float_side = side;
      } else if (is_atom(e.kids[k], ":href")) {
        InlineSpan link;
        link.kind = InlineKind::Link;
        link.href = sexpr_text(e.kids[k + 1]);
        if (!link.href.empty()) doc.get(n).spans.push_back(std::move(link));
      }
    }
    if (scale > 0.05f && scale < 10.f) doc.get(n).display_scale = scale;
    if (alt.empty() && i < e.kids.size() &&
        e.kids[i].kind == SExpr::Kind::String)
      doc.get(n).alt = sexpr_text(e.kids[i]);
    return;
  }

  if (tag == "stretch") {
    NodeId n = doc.create(NodeKind::Stretch, parent);
    std::string summary;
    bool expanded = false;
    size_t i =
        read_kwargs(e.kids, 1, &summary, &expanded, nullptr, nullptr, nullptr);
    doc.get(n).summary = summary;
    doc.get(n).expanded = expanded;
    parse_sexpr_children(doc, n, e.kids, i);
    return;
  }

  if (tag == "summary") {
    parse_sexpr_children(doc, doc.create(NodeKind::Summary, parent), e.kids, 1);
    return;
  }

  if (tag == "columns") {
    NodeId n = doc.create(NodeKind::Columns, parent);
    parse_sexpr_children(doc, n, e.kids, 1);
    return;
  }

  if (tag == "column") {
    NodeId n = doc.create(NodeKind::Column, parent);
    float weight = 1.f;
    size_t i =
        read_kwargs(e.kids, 1, nullptr, nullptr, &weight, nullptr, nullptr);
    doc.get(n).display_scale = weight > 0.05f ? weight : 1.f;
    parse_sexpr_children(doc, n, e.kids, i);
    return;
  }

  if (tag == "ul" || tag == "ol") {
    NodeId list = doc.create(NodeKind::List, parent);
    doc.get(list).level = (tag == "ol") ? 1 : 0;
    int auto_index = 0;
    for (size_t i = 1; i < e.kids.size(); ++i) {
      const SExpr& item = e.kids[i];
      if (item.kind != SExpr::Kind::List || item.kids.empty() ||
          !is_atom(item.kids[0], "li"))
        continue;
      NodeId li = doc.create(NodeKind::ListItem, list);
      size_t j = 1;
      int num = 0;
      if (j < item.kids.size() && item.kids[j].kind == SExpr::Kind::Atom &&
          !item.kids[j].text.empty() &&
          std::isdigit(static_cast<unsigned char>(item.kids[j].text[0]))) {
        num = sexpr_int(item.kids[j], 0);
        ++j;
      }
      if (tag == "ol") {
        ++auto_index;
        doc.get(li).level = num > 0 ? num : auto_index;
      } else {
        doc.get(li).level = 0;
      }
      for (; j < item.kids.size(); ++j) {
        const SExpr& part = item.kids[j];
        if (part.kind == SExpr::Kind::Atom && !part.text.empty() &&
            part.text[0] == ':') {
          const std::string& key = part.text;
          if (key == ":task") {
            doc.get(li).label = "task";
            if (j + 1 < item.kids.size()) ++j;  // consume #t
            continue;
          }
          if (key == ":done") {
            doc.get(li).label = "task-done";
            if (j + 1 < item.kids.size()) ++j;
            continue;
          }
          if (key == ":expanded" && j + 1 < item.kids.size())
            doc.get(li).expanded = sexpr_bool(item.kids[j + 1], true);
          if (j + 1 < item.kids.size()) ++j;  // skip other kwargs (:id …)
          continue;
        }
        if (part.kind == SExpr::Kind::List && !part.kids.empty() &&
            part.kids[0].kind == SExpr::Kind::Atom &&
            (part.kids[0].text == "ul" || part.kids[0].text == "ol")) {
          parse_sexpr_node(doc, li, part);
        } else {
          append_inline_from_sexpr(doc.get(li), part);
        }
      }
    }
    return;
  }

  NodeId n = doc.create(NodeKind::Paragraph, parent);
  fill_inlines(doc.get(n), e.kids, 0);
}

}  // namespace


bool path_uses_gemtext(std::string_view path) {
  return path_ends_with_ci(path, ".gmi") || path_ends_with_ci(path, ".gemini");
}

bool path_uses_plain_text(std::string_view path) {
  return path_ends_with_ci(path, ".txt");
}

namespace {

void plain_text_blocks(const Document& doc, NodeId id, std::string& out) {
  const Node& n = doc.get(id);
  std::string text = record_text(n);  // spans' text; a byline with its glue
  while (!text.empty() && text.back() == '\n') text.pop_back();
  if (!text.empty()) {
    if (!out.empty()) out += "\n";
    out += text;
    out += "\n";
  }
  for (NodeId c : n.children) plain_text_blocks(doc, c, out);
}

}  // namespace

std::string serialize_plain_text(const Document& doc) {
  std::string out;
  if (doc.root != INVALID_NODE) plain_text_blocks(doc, doc.root, out);
  return out;
}

bool looks_like_gemtext(std::string_view source) {
  // Weak heuristic: several gemtext-only line leaders and few markdown tables.
  int gem_lines = 0, lines = 0;
  size_t i = 0;
  while (i < source.size() && lines < 40) {
    size_t eol = source.find('\n', i);
    if (eol == std::string_view::npos) eol = source.size();
    std::string_view line = source.substr(i, eol - i);
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    ++lines;
    if (starts_with(line, "=>") || starts_with(line, "```") ||
        (line.size() >= 2 && line[0] == '*' && line[1] == ' ') ||
        (line.size() >= 2 && line[0] == '>' && line[1] == ' '))
      ++gem_lines;
    i = (eol < source.size()) ? eol + 1 : source.size();
  }
  return gem_lines >= 3;
}

static std::string_view gem_trim(std::string_view s) {
  while (!s.empty() && (s.front() == ' ' || s.front() == '\t')) s.remove_prefix(1);
  while (!s.empty() && (s.back() == ' ' || s.back() == '\t' || s.back() == '\r'))
    s.remove_suffix(1);
  return s;
}

Document parse_gemtext(std::string_view source) {
  Document doc;
  NodeId root = doc.create(NodeKind::Document);
  std::vector<std::string_view> lines;
  {
    size_t i = 0;
    while (i < source.size()) {
      size_t eol = source.find('\n', i);
      if (eol == std::string_view::npos) {
        lines.push_back(source.substr(i));
        break;
      }
      std::string_view line = source.substr(i, eol - i);
      if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
      lines.push_back(line);
      i = eol + 1;
    }
  }

  bool pre = false;
  std::string pre_lang;
  std::string pre_body;
  NodeId list_id = INVALID_NODE;

  auto flush_pre = [&]() {
    if (!pre && pre_body.empty()) return;
    NodeId n = doc.create(NodeKind::CodeBlock, root);
    if (!pre_lang.empty()) doc.get(n).label = pre_lang;
    doc.append_text(n, pre_body);
    pre_body.clear();
    pre_lang.clear();
  };

  auto end_list = [&]() { list_id = INVALID_NODE; };

  for (size_t li = 0; li < lines.size(); ++li) {
    std::string_view raw = lines[li];

    if (pre) {
      if (starts_with(raw, "```")) {
        pre = false;
        flush_pre();
        end_list();
      } else {
        if (!pre_body.empty()) pre_body.push_back('\n');
        pre_body.append(raw);
      }
      continue;
    }

    if (starts_with(raw, "```")) {
      end_list();
      pre = true;
      pre_lang = std::string(gem_trim(raw.substr(3)));
      pre_body.clear();
      continue;
    }

    // Link: => URL [label]
    if (starts_with(raw, "=>")) {
      end_list();
      std::string_view rest = gem_trim(raw.substr(2));
      size_t sp = 0;
      while (sp < rest.size() && rest[sp] != ' ' && rest[sp] != '\t') ++sp;
      std::string url(rest.substr(0, sp));
      std::string_view label = gem_trim(rest.substr(sp));
      NodeId n = doc.create(NodeKind::Paragraph, root);
      InlineSpan span;
      span.kind = InlineKind::Link;
      span.href = url;
      span.text = label.empty() ? url : std::string(label);
      doc.get(n).spans.push_back(std::move(span));
      continue;
    }

    // Headings: # ## ### (gemtext only defines three levels)
    if (!raw.empty() && raw[0] == '#') {
      end_list();
      int level = 0;
      while (level < static_cast<int>(raw.size()) && raw[static_cast<size_t>(level)] == '#')
        ++level;
      if (level > 3) level = 3;
      size_t skip = static_cast<size_t>(level);
      if (skip < raw.size() && (raw[skip] == ' ' || raw[skip] == '\t')) ++skip;
      NodeId n = doc.create(NodeKind::Header, root);
      doc.get(n).level = level;  // soft depth hint only
      std::string_view title = gem_trim(raw.substr(skip));
      if (!title.empty()) doc.append_text(n, std::string(title));
      continue;
    }

    // List item
    if (raw.size() >= 2 && raw[0] == '*' && (raw[1] == ' ' || raw[1] == '\t')) {
      if (list_id == INVALID_NODE) {
        list_id = doc.create(NodeKind::List, root);
        doc.get(list_id).level = 0;
      }
      NodeId item = doc.create(NodeKind::ListItem, list_id);
      doc.get(item).level = 0;
      std::string_view body = gem_trim(raw.substr(2));
      if (!body.empty()) doc.append_text(item, std::string(body));
      continue;
    }

    // Quote
    if (!raw.empty() && raw[0] == '>') {
      end_list();
      size_t skip = 1;
      if (skip < raw.size() && (raw[skip] == ' ' || raw[skip] == '\t')) ++skip;
      NodeId n = doc.create(NodeKind::BlockQuote, root);
      std::string_view body = gem_trim(raw.substr(skip));
      if (!body.empty()) doc.append_text(n, std::string(body));
      continue;
    }

    // Blank line ends a list
    if (gem_trim(raw).empty()) {
      end_list();
      continue;
    }

    // Text line → paragraph
    end_list();
    NodeId n = doc.create(NodeKind::Paragraph, root);
    doc.append_text(n, std::string(raw));
  }

  if (pre) flush_pre();
  return doc;
}

static void gemtext_escape_line(std::string& out, std::string_view text) {
  // Gemtext has no inline escapes; strip control chars only.
  for (char ch : text) {
    if (ch == '\n' || ch == '\r')
      out.push_back(' ');
    else if (static_cast<unsigned char>(ch) >= 32 || ch == '\t')
      out.push_back(ch);
  }
}

static std::string gemtext_plain(const Node& n) {
  if (metadata_is_record(n)) return record_text(n);
  std::string s;
  for (const auto& sp : n.spans) {
    if (sp.kind == InlineKind::FootnoteRef)
      s += "[" + sp.href + "]";
    else if (sp.kind == InlineKind::Image)
      s += sp.alt.empty() ? "[image]" : "[" + sp.alt + "]";
    else if (sp.kind == InlineKind::Math)
      s += sp.src;
    else
      s += sp.text;
  }
  return s;
}

static void serialize_gemtext_node(const Document& doc, NodeId id, std::string& out) {
  if (id == INVALID_NODE) return;
  const Node& n = doc.get(id);
  if (n.id != id) return;
  switch (n.kind) {
    case NodeKind::Document:
      for (NodeId c : n.children) serialize_gemtext_node(doc, c, out);
      break;
    case NodeKind::Header:
    case NodeKind::Heading: {
      int lv = n.level > 0 ? std::min(3, n.level) : 1;
      out.append(static_cast<size_t>(lv), '#');
      out.push_back(' ');
      gemtext_escape_line(out, gemtext_plain(n));
      out.push_back('\n');
      break;
    }
    case NodeKind::Paragraph: {
      // If a single link span, emit => form
      if (n.spans.size() == 1 && n.spans[0].kind == InlineKind::Link &&
          !n.spans[0].href.empty()) {
        out += "=> ";
        out += n.spans[0].href;
        if (!n.spans[0].text.empty() && n.spans[0].text != n.spans[0].href) {
          out.push_back(' ');
          gemtext_escape_line(out, n.spans[0].text);
        }
        out.push_back('\n');
      } else {
        gemtext_escape_line(out, gemtext_plain(n));
        out.push_back('\n');
      }
      break;
    }
    case NodeKind::List:
      for (NodeId c : n.children) serialize_gemtext_node(doc, c, out);
      out.push_back('\n');
      break;
    case NodeKind::ListItem: {
      out += "* ";
      gemtext_escape_line(out, gemtext_plain(n));
      out.push_back('\n');
      for (NodeId c : n.children) serialize_gemtext_node(doc, c, out);
      break;
    }
    case NodeKind::BlockQuote: {
      out += "> ";
      gemtext_escape_line(out, gemtext_plain(n));
      out.push_back('\n');
      break;
    }
    case NodeKind::CodeBlock: {
      out += "```";
      if (!n.label.empty()) out += n.label;
      out.push_back('\n');
      out += gemtext_plain(n);
      if (!out.empty() && out.back() != '\n') out.push_back('\n');
      out += "```\n";
      break;
    }
    case NodeKind::Section:
    case NodeKind::Article:
    case NodeKind::Chrome:
    case NodeKind::Aside:
      for (NodeId c : n.children) serialize_gemtext_node(doc, c, out);
      break;
    case NodeKind::HorizontalRule:
      out += "\n";
      break;
    case NodeKind::Image: {
      // Gemtext has no images: a link line to the file (clients may show
      // it), then one to the image's link target.
      if (n.src.empty()) break;
      out += "=> ";
      gemtext_escape_line(out, n.src);
      if (!n.alt.empty()) {
        out.push_back(' ');
        gemtext_escape_line(out, n.alt);
      }
      out.push_back('\n');
      if (const std::string* href = image_link_href(n)) {
        out += "=> ";
        gemtext_escape_line(out, *href);
        out.push_back('\n');
      }
      break;
    }
    case NodeKind::Footnote: {
      // Gemtext has no notes: "[key] text", one line per paragraph.
      std::string line = "[" + n.label + "]";
      for (NodeId c : n.children) {
        const Node& p = doc.get(c);
        if (p.id != c) continue;
        line += " " + gemtext_plain(p);
      }
      gemtext_escape_line(out, line);
      out.push_back('\n');
      break;
    }
    default:
      for (NodeId c : n.children) serialize_gemtext_node(doc, c, out);
      if (!n.spans.empty()) {
        gemtext_escape_line(out, gemtext_plain(n));
        out.push_back('\n');
      }
      break;
  }
}

std::string serialize_gemtext(const Document& doc) {
  std::string out;
  if (doc.root != INVALID_NODE) serialize_gemtext_node(doc, doc.root, out);
  return out;
}

bool path_uses_sexpr(std::string_view path) {
  return path_ends_with_ci(path, ".sexp") || path_ends_with_ci(path, ".glyph") ||
         path_ends_with_ci(path, ".ss");
}

bool looks_like_sexpr(std::string_view source) {
  size_t i = 0;
  while (i < source.size()) {
    char c = source[i];
    if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
      ++i;
      continue;
    }
    if (c == ';') {
      while (i < source.size() && source[i] != '\n') ++i;
      continue;
    }
    return c == '(';
  }
  return false;
}

Document parse_sexpr(std::string_view source) {
  Document doc;
  NodeId root = doc.create(NodeKind::Document);
  SExprParser parser(source);
  SExpr top = parser.parse_top();
  if (top.kind == SExpr::Kind::List && !top.kids.empty() &&
      is_atom(top.kids[0], "doc")) {
    parse_sexpr_children(doc, root, top.kids,
                         read_meta_kwargs(top.kids, 1, doc.meta));
  } else if (top.kind == SExpr::Kind::List) {
    parse_sexpr_children(doc, root, top.kids, 0);
  } else if (top.kind == SExpr::Kind::String) {
    NodeId n = doc.create(NodeKind::Paragraph, root);
    append_inline_from_sexpr(doc.get(n), top);
  }
  return doc;
}

Document parse_stored_document(std::string_view data) {
  return looks_like_sexpr(data) ? parse_sexpr(data) : parse_xml(data);
}

std::string serialize_stored_document(const Document& doc) {
  return serialize_xml(doc, nullptr, XmlInvalid::Replace);
}

namespace {

// A source file (source_language): by its name, or a script without an
// extension whose first code block starts with "#!".
bool path_holds_source(std::string_view path, const Document& doc) {
  if (!source_language(path).empty()) return true;
  if (doc.root == INVALID_NODE) return false;
  const Node& root = doc.get(doc.root);
  if (root.children.empty()) return false;
  const Node& first = doc.get(root.children.front());
  if (first.kind != NodeKind::CodeBlock || first.src.empty() ||
      first.spans.empty())
    return false;
  return !source_language(path, first.spans.front().text).empty();
}

}  // namespace

bool path_holds_lines(std::string_view path, const Document& doc) {
  return path_uses_plain_text(path) || path_holds_source(path, doc);
}

Document parse_document(std::string_view source, std::string_view path) {
  if (path_uses_jats(path) || (path_uses_xml(path) && looks_like_jats(source)))
    return jats_document(source);
  if (path_uses_xml(path)) return parse_xml(source);
  // Before the S-expression sniff: a text file may well start with '('.
  if (const std::string lang = source_language(path, source); !lang.empty())
    return source_code_document(source, lang);
  if (path_uses_plain_text(path)) return plain_text_document(source);
  if (path_uses_icalendar(path))
    if (auto cal = parse_icalendar(source, {}, nullptr, icalendar_today())) return *cal;
  if (looks_like_sexpr(source)) return parse_sexpr(source);
  if (path_uses_sexpr(path)) return parse_xml(source);
  if (path_uses_gemtext(path))
    return parse_gemtext(source);
  if (path_uses_org(path))
    return parse_org(source);
  if (path_uses_html(path))
    return parse_html_page(source);
  return parse_markup(source);
}

std::string serialize_document(const Document& doc, std::string_view path) {
  if (path_uses_xml(path)) return serialize_xml(doc);
  if (path_holds_lines(path, doc)) return serialize_plain_text(doc);
  // S-expressions are read only: what xanatoo keeps of a .sexp document
  // (its drafts) is XML, which parse_document reads back by content.
  if (path_uses_sexpr(path)) return serialize_xml(doc);
  if (path_uses_gemtext(path)) return serialize_gemtext(doc);
  if (path_uses_org(path)) return serialize_org(doc);
  return serialize_markup(doc);
}

}  // namespace xanatoo
