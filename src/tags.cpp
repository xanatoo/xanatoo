// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/tags.hpp"

#include "xanatoo/code_highlight.hpp"
#include "xanatoo/util.hpp"

#include <cctype>
#include <charconv>
#include <filesystem>
#include <optional>

namespace xanatoo {

namespace {

// Reads the `/^…$/` or `?^…$?` address at `s[i]`; i ends after it.
bool read_pattern(std::string_view s, size_t& i, TagDef& def) {
  const char delim = s[i++];
  std::string out;
  bool closed = false;
  for (; i < s.size(); ++i) {
    const char c = s[i];
    if (c == '\\' && i + 1 < s.size() &&
        (s[i + 1] == delim || s[i + 1] == '\\')) {
      out.push_back(s[++i]);
      continue;
    }
    if (c == delim) {
      ++i;
      closed = true;
      break;
    }
    out.push_back(c);
  }
  if (!closed) return false;
  if (starts_with(out, "^")) out.erase(0, 1);
  // A `$` that is the line's own last character comes escaped ("\$").
  if (!out.empty() && out.back() == '$' &&
      (out.size() < 2 || out[out.size() - 2] != '\\')) {
    out.pop_back();
    def.whole_line = true;
  }
  if (ends_with(out, "\\$")) {
    out.erase(out.size() - 2, 1);  // a literal `$` the line ends in
  }
  def.pattern = std::move(out);
  return true;
}

bool parse_number(std::string_view s, size_t& out) {
  const auto r = std::from_chars(s.data(), s.data() + s.size(), out);
  return r.ec == std::errc() && r.ptr == s.data() + s.size();
}

void read_fields(std::string_view rest, TagDef& def) {
  size_t i = 0;
  while (i < rest.size()) {
    size_t e = rest.find('\t', i);
    if (e == std::string_view::npos) e = rest.size();
    const std::string_view f = rest.substr(i, e - i);
    const size_t colon = f.find(':');
    if (colon == std::string_view::npos) {
      if (def.kind.empty()) def.kind = std::string(f);  // a bare kind letter
    } else if (f.substr(0, colon) == "kind") {
      def.kind = std::string(f.substr(colon + 1));
    } else if (f.substr(0, colon) == "line") {
      parse_number(f.substr(colon + 1), def.line);
    }
    i = e + 1;
  }
}

std::optional<TagDef> parse_line(std::string_view line) {
  const size_t t1 = line.find('\t');
  if (t1 == std::string_view::npos) return std::nullopt;
  const size_t t2 = line.find('\t', t1 + 1);
  if (t2 == std::string_view::npos) return std::nullopt;
  TagDef def;
  def.name = std::string(line.substr(0, t1));
  def.file = std::string(line.substr(t1 + 1, t2 - t1 - 1));
  size_t i = t2 + 1;
  if (i >= line.size()) return std::nullopt;
  if (line[i] == '/' || line[i] == '?') {
    if (!read_pattern(line, i, def)) return std::nullopt;
  } else {
    size_t e = i;
    while (e < line.size() && line[e] >= '0' && line[e] <= '9') ++e;
    if (e == i || !parse_number(line.substr(i, e - i), def.line))
      return std::nullopt;
    i = e;
  }
  if (line.substr(i).starts_with(";\"")) {
    i += 2;
    if (i < line.size() && line[i] == '\t') read_fields(line.substr(i + 1), def);
  }
  return def;
}

bool line_matches(const TagDef& def, std::string_view line) {
  if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
  return def.whole_line ? line == def.pattern : starts_with(line, def.pattern);
}

}  // namespace

std::string find_tags_file(std::string_view source_path) {
  namespace fs = std::filesystem;
  std::string_view p = source_path;
  if (starts_with(p, "file://")) p.remove_prefix(7);
  p = p.substr(0, p.find('#'));
  std::error_code ec;
  fs::path dir = fs::path(std::string(p)).parent_path();
  for (int depth = 0; !dir.empty() && depth < 64; ++depth) {
    for (const char* name : {"tags", ".tags"}) {
      const fs::path f = dir / name;
      if (fs::is_regular_file(f, ec)) return f.string();
    }
    if (fs::exists(dir / ".git", ec)) break;  // the project root
    const fs::path up = dir.parent_path();
    if (up == dir) break;
    dir = up;
  }
  return {};
}

std::vector<TagDef> find_tags(std::string_view text, std::string_view name) {
  std::vector<TagDef> out;
  if (name.empty() || name.front() == '!') return out;
  const std::string key = std::string(name) + "\t";
  size_t at = starts_with(text, key) ? 0 : text.find("\n" + key);
  while (at != std::string_view::npos) {
    if (text[at] == '\n') ++at;
    size_t eol = text.find('\n', at);
    if (eol == std::string_view::npos) eol = text.size();
    std::string_view line = text.substr(at, eol - at);
    if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
    if (auto def = parse_line(line)) out.push_back(std::move(*def));
    at = text.find("\n" + key, eol);
  }
  return out;
}

size_t tag_line(const TagDef& def, std::string_view file_text) {
  if (def.pattern.empty()) return def.line;
  // The recorded line first, when it still holds the pattern.
  size_t n = 1, begin = 0;
  size_t first_match = 0;
  while (begin <= file_text.size()) {
    size_t eol = file_text.find('\n', begin);
    if (eol == std::string_view::npos) eol = file_text.size();
    if (line_matches(def, file_text.substr(begin, eol - begin))) {
      if (def.line == 0 || n == def.line) return n;
      if (first_match == 0) first_match = n;
    }
    if (eol == file_text.size()) break;
    begin = eol + 1;
    ++n;
  }
  return first_match;
}

std::string identifier_at(std::string_view text, size_t cp,
                          std::string_view lang) {
  const bool lisp = code_language(lang) == "lisp";
  auto ident = [&](unsigned char c) {
    return std::isalnum(c) || c == '_' || c >= 0x80 ||
           (lisp && (c == '-' || c == '?' || c == '!' || c == '*'));
  };
  // Codepoint → byte.
  size_t byte = 0;
  for (size_t seen = 0; byte < text.size(); ++byte) {
    if ((static_cast<unsigned char>(text[byte]) & 0xC0) == 0x80) continue;
    if (seen++ == cp) break;
  }
  // A caret just after a word (at its end) still names it.
  size_t b = byte;
  if ((b >= text.size() || !ident(static_cast<unsigned char>(text[b]))) &&
      b > 0 && ident(static_cast<unsigned char>(text[b - 1])))
    --b;
  if (b >= text.size() || !ident(static_cast<unsigned char>(text[b])))
    return {};
  size_t s = b, e = b;
  while (s > 0 && ident(static_cast<unsigned char>(text[s - 1]))) --s;
  while (e < text.size() && ident(static_cast<unsigned char>(text[e]))) ++e;
  if (std::isdigit(static_cast<unsigned char>(text[s]))) return {};
  return std::string(text.substr(s, e - s));
}

}  // namespace xanatoo
