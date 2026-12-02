// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

// Syntax highlighting of code blocks by a small table-driven lexer per
// language: keywords, types, strings, comments, numbers and preprocessor
// lines. No parser, no dependencies; the classes are derived at layout
// time and never stored in the document (docs/SOURCE_CODE.md).

#include "xanatoo/types.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace xanatoo {

// What a run of code text is; the sheet roles `code-keyword`, `code-type`,
// `code-string`, `code-comment`, `code-number`, `code-preprocessor`, and
// from a language server only `code-function`, `code-variable`,
// `code-parameter`.
enum class CodeToken : uint8_t {
  None, Keyword, Type, String, Comment, Number, Preprocessor,
  Function, Variable, Parameter
};
inline constexpr size_t kCodeTokenCount = 10;  // None included

// Classes a language server gave a code block's codepoints (None = the
// lexer's), valid while the block's text hashes to `text_hash`
// (code_text_hash of its spans' text). Derived, never stored.
struct CodeOverlay {
  size_t text_hash = 0;
  std::vector<CodeToken> classes;
};
using CodeOverlays = std::unordered_map<NodeId, CodeOverlay>;
inline size_t code_text_hash(std::string_view text) {
  return std::hash<std::string_view>{}(text);
}

// A run of one class, in bytes of the lexed text.
struct CodeRun {
  uint32_t begin = 0;
  uint32_t end = 0;
  CodeToken token = CodeToken::None;
};

// The canonical language id ("cpp", "python", …) for a fence / class name
// or alias ("c++", "py", "language-rust", "sh"); "" when unknown.
std::string code_language(std::string_view name);

// The language of a source file by its name (extension, Makefile,
// CMakeLists.txt, …) or, failing that, by a `#!` line at the start of
// `head`; "" when the path is no source file xanatoo knows.
std::string source_language(std::string_view path, std::string_view head = {});

// Runs of `text` in language `lang` (any name code_language accepts), in
// order, without gaps of class None. Empty for an unknown language.
std::vector<CodeRun> highlight_code(std::string_view lang, std::string_view text);

// The class of every codepoint of `text` (UTF-8), for layout: index i is
// the i-th codepoint. Empty for an unknown language.
std::vector<CodeToken> code_token_classes(std::string_view lang,
                                          std::string_view text);

// A source file as a document: its text in code blocks of language `lang`,
// split at empty lines outside comments and strings (small blocks keep
// layout virtualised; each block lexes alone as the whole file would).
// serialize_plain_text writes it back byte for byte when the text ends in
// a newline and uses '\n' line ends.
Document source_code_document(std::string_view text, std::string_view lang);

}  // namespace xanatoo
