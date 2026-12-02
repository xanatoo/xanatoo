// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

// Go to Definition in source files through the project's ctags file
// (tags.hpp, docs/SOURCE_CODE.md): the identifier at the caret, looked up,
// opened as `file#line:N`.

#include "xanatoo/app.hpp"
#include "xanatoo/locator.hpp"
#include "xanatoo/tags.hpp"
#include "xanatoo/util.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>
#include <optional>

namespace xanatoo::app {

namespace {

namespace fs = std::filesystem;

std::optional<std::string> read_text(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return std::nullopt;
  return std::string(std::istreambuf_iterator<char>(in),
                     std::istreambuf_iterator<char>());
}

// The tags file's text, re-read only when it changed.
const std::string* tags_text(App& app, const std::string& path) {
  std::error_code ec;
  const auto time = fs::last_write_time(path, ec);
  if (ec) return nullptr;
  const int64_t mtime = time.time_since_epoch().count();
  if (app.tags.path != path || app.tags.mtime != mtime) {
    auto text = read_text(path);
    if (!text) return nullptr;
    app.tags = TagsFile{path, mtime, std::move(*text)};
  }
  return &app.tags.text;
}

fs::path canonical_or_same(const fs::path& p) {
  std::error_code ec;
  fs::path c = fs::weakly_canonical(p, ec);
  return ec ? p : c;
}

struct Target {
  fs::path file;
  size_t line = 0;
};

}  // namespace

bool ctags_definition(App& app, int pi, const xanatoo::Caret& at,
                      const std::string& hint) {
  Pane& p = app.panes[pi];
  const DocBuffer* b = find_buf(app, p.buf);
  xanatoo::Document& d = doc_of(app, p);
  if (!b || at.node == xanatoo::INVALID_NODE || at.node >= d.next_id) return false;
  const std::string& file = content_file(*b);
  std::error_code ec;
  if (file.empty() || !fs::is_regular_file(file, ec)) {
    flash_status(app, "Go to Definition works in local source files");
    return false;
  }
  const xanatoo::Node& n = d.get(at.node);
  if (at.span_index >= n.spans.size()) return false;
  const std::string word = xanatoo::identifier_at(
      n.spans[at.span_index].text, at.char_index, n.src);
  if (word.empty()) {
    flash_status(app, "No name at the caret");
    return false;
  }
  const std::string tags_path = xanatoo::find_tags_file(file);
  if (tags_path.empty()) {
    flash_status(app, "No tags file for " + fs::path(file).parent_path().string() +
                          " (run `ctags -R` in the project" +
                          (hint.empty() ? std::string() : "; " + hint) + ")");
    return false;
  }
  const std::string* tags = tags_text(app, tags_path);
  const auto defs = tags ? xanatoo::find_tags(*tags, word)
                         : std::vector<xanatoo::TagDef>{};
  if (defs.empty()) {
    flash_status(app, "No definition of " + word + " in the tags file");
    return false;
  }

  // Where each one is now (patterns survive edits that move lines).
  const fs::path tags_dir = fs::path(tags_path).parent_path();
  const fs::path here = canonical_or_same(file);
  std::vector<Target> targets;
  constexpr size_t kMaxDefs = 32;
  for (const auto& def : defs) {
    if (targets.size() == kMaxDefs) break;
    fs::path f = fs::path(def.file);
    if (f.is_relative()) f = tags_dir / f;
    f = canonical_or_same(f);
    size_t line = def.line;
    if (!def.pattern.empty()) {
      // The open buffer may hold unsaved edits; the file is what tags saw.
      if (auto text = read_text(f)) line = xanatoo::tag_line(def, *text);
    }
    if (line > 0) targets.push_back({f, line});
  }
  if (targets.empty()) {
    flash_status(app, "Definition of " + word + " not found (tags file out of date?)");
    return false;
  }

  // On a definition: the next one. Else the first in this file, else the first.
  const size_t line_here = xanatoo::line_number(d, at);
  size_t pick = 0;
  bool on_def = false;
  for (size_t i = 0; i < targets.size(); ++i)
    if (targets[i].file == here && targets[i].line == line_here) {
      pick = (i + 1) % targets.size();
      on_def = true;
      break;
    }
  if (!on_def)
    for (size_t i = 0; i < targets.size(); ++i)
      if (targets[i].file == here) {
        pick = i;
        break;
      }
  if (on_def && targets.size() == 1) {
    flash_status(app, "This is the definition of " + word);
    return true;
  }
  const Target& t = targets[pick];
  const std::string address =
      t.file.string() + "#" + "line:" + std::to_string(t.line);
  if (!navigate_pane(app, pi, address)) return false;
  std::string msg = word + ": " + t.file.filename().string() + ":" +
                    std::to_string(t.line);
  if (targets.size() > 1)
    msg += " (" + std::to_string(pick + 1) + " of " +
           std::to_string(targets.size()) + ", F12 again for the next)";
  flash_status(app, msg);
  return true;
}

}  // namespace xanatoo::app
