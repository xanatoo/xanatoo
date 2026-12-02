// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

// Definitions from a ctags `tags` file (universal-ctags / exuberant-ctags
// format), for Go to Definition in source files (docs/SOURCE_CODE.md).
// Pure: the caller reads the files.

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace xanatoo {

struct TagDef {
  std::string name;
  std::string file;     // as written in the tags file (relative to its dir)
  std::string pattern;  // the search line without /^ … $/, unescaped
  bool whole_line = false;  // pattern ended in `$` (else a prefix: ctags cuts long lines)
  size_t line = 0;      // from a numeric address or a `line:` field; 0 = unknown
  std::string kind;     // "f", "function", … (whatever the file says)
};

// The nearest `tags` / `.tags` file in the directory of `source_path` or
// any parent, stopping after the first directory with a `.git`; "" when
// there is none. Touches the file system.
std::string find_tags_file(std::string_view source_path);

// Every entry for `name` in a tags file's text, in file order. Pseudo tags
// (`!_TAG_…`) never match.
std::vector<TagDef> find_tags(std::string_view tags_text, std::string_view name);

// The 1-based line `def` names in `file_text`: its `line`, else the first
// line its pattern matches; 0 when the pattern is gone (file changed).
size_t tag_line(const TagDef& def, std::string_view file_text);

// The identifier around codepoint `cp` of `text` (letters, digits, `_`,
// non-ASCII, and `-` / `?` / `!` / `*` in Lisp); "" when
// there is none, or it starts with a digit.
std::string identifier_at(std::string_view text, size_t cp,
                          std::string_view lang = {});

}  // namespace xanatoo
