// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// Offline tests for code_highlight.hpp: language names, source files by
// path and #! line, token runs per language, codepoint classes, and the
// source document (blocks split outside comments, byte-exact write back),
// line selectors and ctags lookups (tags.hpp).
// Part of xanatoo_tests.

#include "xanatoo/code_highlight.hpp"
#include "xanatoo/html_page.hpp"
#include "xanatoo/locator.hpp"
#include "xanatoo/parse.hpp"
#include "xanatoo/tags.hpp"

#include <filesystem>
#include <fstream>

#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

namespace {
int g_passed = 0;
int g_failed = 0;
void expect(bool cond, const char* expr, const char* file, int line) {
  if (cond) {
    ++g_passed;
    return;
  }
  ++g_failed;
  std::fprintf(stderr, "FAIL %s:%d: %s\n", file, line, expr);
}
#define EXPECT(c) expect(!!(c), #c, __FILE__, __LINE__)
#define EXPECT_EQ(a, b) expect((a) == (b), #a " == " #b, __FILE__, __LINE__)

using xanatoo::CodeRun;
using xanatoo::CodeToken;

// The token of the first occurrence of `what` in `text` (whole run must
// cover it), None when it is plain.
CodeToken token_of(std::string_view lang, std::string_view text,
                   std::string_view what, size_t nth = 0) {
  size_t at = text.find(what);
  while (nth-- > 0 && at != std::string_view::npos)
    at = text.find(what, at + 1);
  if (at == std::string_view::npos) return CodeToken::None;
  for (const CodeRun& r : xanatoo::highlight_code(lang, text))
    if (r.begin <= at && at + what.size() <= r.end) return r.token;
  return CodeToken::None;
}

void test_names() {
  using xanatoo::code_language;
  EXPECT_EQ(code_language("C++"), "cpp");
  EXPECT_EQ(code_language("language-rust"), "rust");
  EXPECT_EQ(code_language("py"), "python");
  EXPECT_EQ(code_language("rust,ignore"), "rust");
  EXPECT_EQ(code_language("python {.numberLines}"), "python");
  EXPECT_EQ(code_language("bash"), "shell");
  EXPECT_EQ(code_language("brainfuck"), "");
  EXPECT_EQ(code_language(""), "");

  using xanatoo::source_language;
  EXPECT_EQ(source_language("/src/layout.cpp"), "cpp");
  EXPECT_EQ(source_language("include/x.H"), "cpp");
  EXPECT_EQ(source_language("a/CMakeLists.txt"), "cmake");
  EXPECT_EQ(source_language("notes.txt"), "");
  EXPECT_EQ(source_language("README.md"), "");
  EXPECT_EQ(source_language("doc.sexp"), "");
  EXPECT_EQ(source_language("styles/night.xss"), "lisp");
  EXPECT_EQ(source_language("Makefile"), "make");
  EXPECT_EQ(source_language("https://example.org/raw/main/x.rs?plain=1"), "rust");
  EXPECT_EQ(source_language("bin/run", "#!/bin/sh\necho hi\n"), "shell");
  EXPECT_EQ(source_language("bin/tool", "#!/usr/bin/env -S python3 -u\n"), "python");
  EXPECT_EQ(source_language("bin/tool", "plain words\n"), "");
  EXPECT_EQ(source_language(".bashrc"), "shell");
}

void test_tokens() {
  const std::string_view cpp =
      "#include <vector>\n"
      "// a comment\n"
      "int main() { /* x */ return 0x1F + 1.5e-3; }\n"
      "auto s = R\"x(raw \" text)x\"; char c = '\\n';\n"
      "std::string u = u8\"hi\";\n";
  EXPECT(token_of("cpp", cpp, "#include") == CodeToken::Preprocessor);
  EXPECT(token_of("cpp", cpp, "<vector>") == CodeToken::String);
  EXPECT(token_of("cpp", cpp, "// a comment") == CodeToken::Comment);
  EXPECT(token_of("cpp", cpp, "int") == CodeToken::Type);
  EXPECT(token_of("cpp", cpp, "main") == CodeToken::None);
  EXPECT(token_of("cpp", cpp, "/* x */") == CodeToken::Comment);
  EXPECT(token_of("cpp", cpp, "return") == CodeToken::Keyword);
  EXPECT(token_of("cpp", cpp, "0x1F") == CodeToken::Number);
  EXPECT(token_of("cpp", cpp, "1.5e-3") == CodeToken::Number);
  EXPECT(token_of("cpp", cpp, "R\"x(raw \" text)x\"") == CodeToken::String);
  EXPECT(token_of("cpp", cpp, "'\\n'") == CodeToken::String);
  EXPECT(token_of("cpp", cpp, "u8\"hi\"") == CodeToken::String);

  // An unterminated string ends at the line end (C): the next line lexes.
  EXPECT(token_of("c", "x = \"open\nreturn;", "return") == CodeToken::Keyword);

  const std::string_view py =
      "@decorator\n"
      "def f(x: int) -> str:\n"
      "    \"\"\"Doc \"quoted\"\n    more\"\"\"\n"
      "    return rb'\\d' + f\"{x}\"  # done\n";
  EXPECT(token_of("python", py, "@decorator") == CodeToken::Preprocessor);
  EXPECT(token_of("python", py, "def") == CodeToken::Keyword);
  EXPECT(token_of("python", py, "str") == CodeToken::Type);
  EXPECT(token_of("python", py, "more") == CodeToken::String);
  EXPECT(token_of("python", py, "rb'\\d'") == CodeToken::String);
  EXPECT(token_of("python", py, "f\"{x}\"") == CodeToken::String);
  EXPECT(token_of("python", py, "# done") == CodeToken::Comment);

  const std::string_view rs =
      "#[derive(Debug)]\n"
      "fn get<'a>(v: &'a Vec<u8>) -> Option<char> {\n"
      "    let c = 'x'; let r = r#\"a \"b\"\"#; /* a /* nested */ c */ 1..2\n"
      "}\n";
  EXPECT(token_of("rust", rs, "#[derive(Debug)]") == CodeToken::Preprocessor);
  EXPECT(token_of("rust", rs, "fn") == CodeToken::Keyword);
  EXPECT(token_of("rust", rs, "'a") == CodeToken::None);  // a lifetime
  EXPECT(token_of("rust", rs, "Vec") == CodeToken::Type);
  EXPECT(token_of("rust", rs, "u8") == CodeToken::Type);
  EXPECT(token_of("rust", rs, "'x'") == CodeToken::String);
  EXPECT(token_of("rust", rs, "r#\"a \"b\"\"#") == CodeToken::String);
  EXPECT(token_of("rust", rs, "/* a /* nested */ c */") == CodeToken::Comment);
  EXPECT(token_of("rust", rs, "1") == CodeToken::Number);

  const std::string_view sh =
      "#!/bin/sh\nif [ \"$x\" = 'a\\' ]; then echo ${#x} # note\nfi\n";
  EXPECT(token_of("shell", sh, "#!/bin/sh") == CodeToken::Comment);
  EXPECT(token_of("shell", sh, "if") == CodeToken::Keyword);
  EXPECT(token_of("shell", sh, "'a\\'") == CodeToken::String);  // no escapes
  EXPECT(token_of("shell", sh, "#x}") == CodeToken::None);
  EXPECT(token_of("shell", sh, "# note") == CodeToken::Comment);

  const std::string_view json = "{ \"name\": \"x\", \"n\": -1.5, \"ok\": true }";
  EXPECT(token_of("json", json, "\"name\"") == CodeToken::Keyword);
  EXPECT(token_of("json", json, "\"x\"") == CodeToken::String);
  EXPECT(token_of("json", json, "1.5") == CodeToken::Number);
  EXPECT(token_of("json", json, "true") == CodeToken::Keyword);

  const std::string_view yaml = "jobs:\n  - name: build  # c\n    url: http://x\n";
  EXPECT(token_of("yaml", yaml, "jobs") == CodeToken::Keyword);
  EXPECT(token_of("yaml", yaml, "name") == CodeToken::Keyword);
  EXPECT(token_of("yaml", yaml, "url") == CodeToken::Keyword);
  EXPECT(token_of("yaml", yaml, "http") == CodeToken::None);
  EXPECT(token_of("yaml", yaml, "# c") == CodeToken::Comment);

  const std::string_view toml = "[package]\nname = \"x\" # c\n";
  EXPECT(token_of("toml", toml, "[package]") == CodeToken::Preprocessor);
  EXPECT(token_of("toml", toml, "name") == CodeToken::Keyword);
  EXPECT(token_of("toml", toml, "\"x\"") == CodeToken::String);

  const std::string_view lisp =
      "(role code-block (color \"#fff\")) ; c\n(define x :key 12) #| a |#";
  EXPECT(token_of("lisp", lisp, "role") == CodeToken::Keyword);
  EXPECT(token_of("lisp", lisp, "code-block") == CodeToken::None);
  EXPECT(token_of("lisp", lisp, "\"#fff\"") == CodeToken::String);
  EXPECT(token_of("lisp", lisp, "; c") == CodeToken::Comment);
  EXPECT(token_of("lisp", lisp, ":key") == CodeToken::Type);
  EXPECT(token_of("lisp", lisp, "12") == CodeToken::Number);
  EXPECT(token_of("lisp", lisp, "#| a |#") == CodeToken::Comment);

  const std::string_view lua = "--[[ long\ncomment ]] local s = [==[x]==] -- c";
  EXPECT(token_of("lua", lua, "comment ]]") == CodeToken::Comment);
  EXPECT(token_of("lua", lua, "local") == CodeToken::Keyword);
  EXPECT(token_of("lua", lua, "[==[x]==]") == CodeToken::String);
  EXPECT(token_of("lua", lua, "-- c") == CodeToken::Comment);

  const std::string_view sql = "SELECT name FROM t WHERE x = 'it''s' -- c";
  EXPECT(token_of("sql", sql, "SELECT") == CodeToken::Keyword);
  EXPECT(token_of("sql", sql, "name") == CodeToken::None);
  EXPECT(token_of("sql", sql, "-- c") == CodeToken::Comment);

  const std::string_view mk = "CFLAGS += -O2\nall: x.o\n\tcc -o x x.o # c\n";
  EXPECT(token_of("make", mk, "CFLAGS") == CodeToken::Keyword);
  EXPECT(token_of("make", mk, "all") == CodeToken::Keyword);
  EXPECT(token_of("make", mk, "cc") == CodeToken::None);

  EXPECT(xanatoo::highlight_code("nonesuch", "int x;").empty());

  // Runs come in order and never overlap.
  const auto runs = xanatoo::highlight_code("cpp", cpp);
  bool ordered = true;
  for (size_t i = 0; i < runs.size(); ++i) {
    ordered = ordered && runs[i].begin < runs[i].end;
    if (i) ordered = ordered && runs[i - 1].end <= runs[i].begin;
  }
  EXPECT(ordered);
}

void test_classes() {
  // One class per codepoint: "ä" is two bytes, one entry.
  const auto c = xanatoo::code_token_classes("c", "\"ä\" x");
  EXPECT_EQ(c.size(), 5u);
  EXPECT(c[0] == CodeToken::String && c[2] == CodeToken::String);
  EXPECT(c[3] == CodeToken::None && c[4] == CodeToken::None);
  EXPECT(xanatoo::code_token_classes("nonesuch", "x").empty());
}

void test_document() {
  using namespace xanatoo;
  const std::string src =
      "/* first\n\nsame comment */\nint a;\n\nint b;\n\n\n\nint c;\n";
  const Document doc = parse_document(src, "x.c");
  const Node& root = doc.get(doc.root);
  // The empty line inside the comment does not split; the others do.
  EXPECT_EQ(root.children.size(), 3u);
  for (NodeId id : root.children) {
    EXPECT(doc.get(id).kind == NodeKind::CodeBlock);
    EXPECT_EQ(doc.get(id).src, "c");
  }
  EXPECT_EQ(serialize_document(doc, "x.c"), src);

  // Python's triple-quoted string keeps its blank line inside one block.
  const std::string py = "x = \"\"\"a\n\nb\"\"\"\n\ny = 1\n";
  const Document pd = parse_document(py, "m.py");
  EXPECT_EQ(pd.get(pd.root).children.size(), 2u);
  EXPECT_EQ(serialize_document(pd, "m.py"), py);

  // A script without an extension, by its #! line, both ways.
  const std::string sh = "#!/bin/sh\n\necho '(not a sexp)'\n";
  const Document sd = parse_document(sh, "/usr/bin/tool");
  EXPECT_EQ(doc.get(doc.root).children.empty(), false);
  EXPECT_EQ(sd.get(sd.get(sd.root).children.front()).src, "shell");
  EXPECT_EQ(serialize_document(sd, "/usr/bin/tool"), sh);

  // Not source: Markdown stays Markdown.
  const Document md = parse_document("# Title\n", "README");
  EXPECT(md.get(md.get(md.root).children.front()).kind != NodeKind::CodeBlock);

  // An empty file still has a block to type into.
  const Document empty = parse_document("", "e.rs");
  EXPECT_EQ(empty.get(empty.root).children.size(), 1u);
}

void test_html() {
  using namespace xanatoo;
  auto first_code = [](const Document& d) -> std::string {
    for (size_t i = 0; i < d.nodes.size(); ++i)
      if (d.nodes[i].kind == NodeKind::CodeBlock) return d.nodes[i].src;
    return "?";
  };
  EXPECT_EQ(first_code(parse_html_page(
                "<pre><code class=\"language-rust\">fn x() {}</code></pre>")),
            "rust");
  EXPECT_EQ(first_code(parse_html_page(
                "<pre class=\"sourceCode python\"><code>x = 1</code></pre>")),
            "python");
  EXPECT_EQ(first_code(parse_html_page(
                "<pre class=\"go\"><code>x</code></pre>")),
            "");  // a bare class name may mean anything
}

// line:N against the file's own line numbers, across block splits.
void test_lines() {
  using namespace xanatoo;
  const std::string src =
      "int a;\n"          // 1
      "int b;\n"          // 2
      "\n"                // 3  split
      "\n"                // 4  first line of the next block
      "int c; // ä\n"     // 5
      "int d;\n";         // 6
  const Document doc = parse_document(src, "x.c");
  EXPECT_EQ(doc.get(doc.root).children.size(), 2u);
  const NodeId b0 = doc.get(doc.root).children[0];
  const NodeId b1 = doc.get(doc.root).children[1];

  EXPECT(parse_locator("x.c#line:5").point ==
         (Selector{SelectorKind::Line, "5"}));
  EXPECT_EQ(format_locator(parse_locator("x.c#line:2-5")), "x.c#line:2-5");
  EXPECT(line_selector(7) == (Selector{SelectorKind::Line, "7"}));
  EXPECT(line_selector(7, 9) == (Selector{SelectorKind::Line, "7-9"}));

  Selection s;
  auto line = [&](std::string_view v) {
    return resolve_line(doc, INVALID_NODE, {SelectorKind::Line, std::string(v)}, s);
  };
  EXPECT(line("1") == Resolve::Exact);
  EXPECT(s.anchor == (Caret{b0, 0, 0}) && s.focus == (Caret{b0, 0, 6}));
  EXPECT(line("2") == Resolve::Exact);
  EXPECT(s.anchor == (Caret{b0, 0, 7}) && s.focus == (Caret{b0, 0, 13}));
  EXPECT(line("4") == Resolve::Exact);  // the empty first line of block 2
  EXPECT(s.anchor == (Caret{b1, 0, 0}) && s.focus == (Caret{b1, 0, 0}));
  EXPECT(line("3") == Resolve::Exact);  // the gap: starts at the next block
  EXPECT(s.anchor.node == b1);
  EXPECT(line("5") == Resolve::Exact);  // codepoints, not bytes
  EXPECT(s.anchor == (Caret{b1, 0, 1}) && s.focus == (Caret{b1, 0, 12}));
  EXPECT(line("6") == Resolve::Exact);
  EXPECT(s.focus == (Caret{b1, 0, 19}));
  EXPECT(line("2-5") == Resolve::Exact);
  EXPECT(s.anchor == (Caret{b0, 0, 7}) && s.focus == (Caret{b1, 0, 12}));
  EXPECT(line("6-99") == Resolve::Exact);  // clamped
  EXPECT(line("7") == Resolve::Lost);
  EXPECT(line("0") == Resolve::Lost);
  EXPECT(line("x") == Resolve::Lost);
  EXPECT(line("5-4") == Resolve::Lost);
  EXPECT(resolve_line(doc, b0, {SelectorKind::Line, "5"}, s) == Resolve::Lost);

  EXPECT_EQ(line_number(doc, Caret{b0, 0, 0}), 1u);
  EXPECT_EQ(line_number(doc, Caret{b0, 0, 6}), 1u);
  EXPECT_EQ(line_number(doc, Caret{b0, 0, 7}), 2u);
  EXPECT_EQ(line_number(doc, Caret{b1, 0, 0}), 4u);
  EXPECT_EQ(line_number(doc, Caret{b1, 0, 19}), 6u);
  // Every line resolves back to its own number.
  for (size_t n : {1u, 2u, 4u, 5u, 6u}) {
    line(std::to_string(n));
    EXPECT_EQ(line_number(doc, s.anchor), n);
  }
}

void test_tags() {
  using xanatoo::find_tags;
  using xanatoo::tag_line;
  using xanatoo::identifier_at;
  const std::string tags =
      "!_TAG_FILE_FORMAT\t2\t/extended format/\n"
      "!_TAG_FILE_SORTED\t1\t/0=unsorted/\n"
      "main\tsrc/main.cpp\t/^int main(int argc, char** argv) {$/;\"\tf\tline:12\n"
      "path\tsrc/a.cpp\t/^std::string path = \"a\\/b\\\\c\";$/;\"\tkind:variable\n"
      "path\tsrc/b.cpp\t/^struct path {$/;\"\ts\n"
      "price\tx.sh\t/^price=\\$/;\"\tv\n"
      "long\tx.c\t/^static void long_function_with_a_cut(int a,/;\"\tf\n"
      "num\tx.c\t42;\"\td\n"
      "mainly\tx.c\t7\n"
      "back\tx.c\t?^int back;$?\r\n";
  auto m = find_tags(tags, "main");
  EXPECT_EQ(m.size(), 1u);
  if (!m.empty()) {
    EXPECT_EQ(m[0].file, "src/main.cpp");
    EXPECT_EQ(m[0].pattern, "int main(int argc, char** argv) {");
    EXPECT(m[0].whole_line);
    EXPECT_EQ(m[0].line, 12u);
    EXPECT_EQ(m[0].kind, "f");
  }
  auto p = find_tags(tags, "path");
  EXPECT_EQ(p.size(), 2u);
  if (p.size() == 2) {
    EXPECT_EQ(p[0].pattern, "std::string path = \"a/b\\c\";");
    EXPECT_EQ(p[0].kind, "variable");
    EXPECT_EQ(p[1].file, "src/b.cpp");
  }
  auto pr = find_tags(tags, "price");
  EXPECT(pr.size() == 1 && pr[0].pattern == "price=$" && !pr[0].whole_line);
  auto lg = find_tags(tags, "long");
  EXPECT(lg.size() == 1 && !lg[0].whole_line);
  auto num = find_tags(tags, "num");
  EXPECT(num.size() == 1 && num[0].line == 42 && num[0].pattern.empty() &&
         num[0].kind == "d");
  EXPECT_EQ(find_tags(tags, "mainly").size(), 1u);
  auto bk = find_tags(tags, "back");
  EXPECT(bk.size() == 1 && bk[0].pattern == "int back;");
  EXPECT(find_tags(tags, "ma").empty());
  EXPECT(find_tags(tags, "!_TAG_FILE_FORMAT").empty());
  EXPECT(find_tags(tags, "").empty());

  const std::string file =
      "// x\n"
      "static void long_function_with_a_cut(int a,\n"
      "                                     int b) {}\n"
      "int main(int argc, char** argv) {\n"
      "}\n"
      "int main(int argc, char** argv) {\r\n";
  if (!lg.empty()) EXPECT_EQ(tag_line(lg[0], file), 2u);
  if (!m.empty()) {
    EXPECT_EQ(tag_line(m[0], file), 4u);  // line 12 moved: first match
    auto at6 = m[0];
    at6.line = 6;
    EXPECT_EQ(tag_line(at6, file), 6u);  // the recorded line, CRLF too
    EXPECT_EQ(tag_line(m[0], "int main(int argc, char** argv) { }\n"), 0u);
  }
  if (!num.empty()) EXPECT_EQ(tag_line(num[0], file), 42u);

  EXPECT_EQ(identifier_at("  foo_bar(x);", 4), "foo_bar");
  EXPECT_EQ(identifier_at("  foo_bar(x);", 2), "foo_bar");
  EXPECT_EQ(identifier_at("  foo_bar(x);", 9), "foo_bar");  // just after it
  EXPECT_EQ(identifier_at("  foo_bar(x);", 10), "x");
  EXPECT_EQ(identifier_at("a + b", 2), "");
  EXPECT_EQ(identifier_at("x = 42;", 5), "");
  EXPECT_EQ(identifier_at("größe = 1", 3), "größe");
  EXPECT_EQ(identifier_at("(set-face! x)", 3, "scheme"), "set-face!");
  EXPECT_EQ(identifier_at("a-b", 0, "cpp"), "a");
  EXPECT_EQ(identifier_at("", 0), "");

  // The nearest tags file, not past the project root.
  namespace fs = std::filesystem;
  const fs::path root =
      fs::temp_directory_path() / "xanatoo-tags-test";
  std::error_code ec;
  fs::remove_all(root, ec);
  fs::create_directories(root / "proj" / "src" / "deep", ec);
  fs::create_directories(root / "proj" / ".git", ec);
  std::ofstream(root / "tags") << "outside\n";
  const std::string src = (root / "proj" / "src" / "deep" / "a.cpp").string();
  EXPECT_EQ(xanatoo::find_tags_file(src), "");
  std::ofstream(root / "proj" / "tags") << "x\n";
  EXPECT_EQ(xanatoo::find_tags_file(src), (root / "proj" / "tags").string());
  std::ofstream(root / "proj" / "src" / ".tags") << "x\n";
  EXPECT_EQ(xanatoo::find_tags_file("file://" + src + "#line:3"),
            (root / "proj" / "src" / ".tags").string());
  fs::remove_all(root, ec);
}

}  // namespace

void test_code_highlight(int& passed, int& failed) {
  test_names();
  test_tokens();
  test_classes();
  test_document();
  test_html();
  test_lines();
  test_tags();
  passed += g_passed;
  failed += g_failed;
}
