// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// Offline tests for code_highlight.hpp: language names, source files by
// path and #! line, token runs per language, codepoint classes, and the
// source document (blocks split outside comments, byte-exact write back),
// line selectors, ctags lookups (tags.hpp) and the pure LSP layer (lsp.hpp).
// Part of xanatoo_tests.

#include "xanatoo/code_highlight.hpp"
#include "xanatoo/html_page.hpp"
#include "xanatoo/locator.hpp"
#include "xanatoo/lsp.hpp"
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

void test_lsp() {
  namespace lsp = xanatoo::lsp;
  EXPECT_EQ(lsp::json_quote("a\"b\\c\n\x01"), "\"a\\\"b\\\\c\\n\\u0001\"");
  EXPECT_EQ(lsp::frame("{}"), "Content-Length: 2\r\n\r\n{}");

  // Framing: split, joined and partial messages.
  lsp::Reader r;
  const std::string a = lsp::frame("{\"id\":1}"), b = lsp::frame("{\"x\":\"ü\"}");
  r.feed(a.substr(0, 5));
  EXPECT(!r.next());
  r.feed(a.substr(5) + b.substr(0, b.size() - 1));
  auto m1 = r.next();
  EXPECT(m1 && *m1 == "{\"id\":1}");
  EXPECT(!r.next());
  r.feed(b.substr(b.size() - 1));
  auto m2 = r.next();
  EXPECT(m2 && *m2 == "{\"x\":\"ü\"}");
  r.feed("Content-Type: application/vscode-jsonrpc; charset=utf-8\r\n"
         "content-length: 2\r\n\r\n[]");
  auto m3 = r.next();
  EXPECT(m3 && *m3 == "[]");
  r.feed("Bogus: 1\r\n\r\n{}");
  EXPECT(!r.next());
  EXPECT(r.broken);

  // Messages.
  auto resp = lsp::parse_message(
      "{\"jsonrpc\":\"2.0\",\"id\":7,\"result\":[{\"uri\":\"file:///a/b%20c.cpp\","
      "\"range\":{\"start\":{\"line\":3,\"character\":5},\"end\":{\"line\":3,"
      "\"character\":9}}}]}");
  EXPECT(resp.kind == lsp::Message::Kind::Response);
  EXPECT_EQ(resp.id, 7);
  EXPECT(resp.error().empty());
  auto locs = lsp::parse_locations(resp.result());
  EXPECT(locs.size() == 1 && locs[0].uri == "file:///a/b%20c.cpp" &&
         locs[0].line == 3 && locs[0].character == 5);
  auto link = lsp::parse_message(
      "{\"id\":8,\"result\":[{\"targetUri\":\"file:///x.rs\",\"targetRange\":"
      "{\"start\":{\"line\":1,\"character\":0}},\"targetSelectionRange\":"
      "{\"start\":{\"line\":2,\"character\":4}}}]}");
  locs = lsp::parse_locations(link.result());
  EXPECT(locs.size() == 1 && locs[0].uri == "file:///x.rs" && locs[0].line == 2);
  auto single = lsp::parse_message(
      "{\"id\":9,\"result\":{\"uri\":\"file:///y\",\"range\":{\"start\":"
      "{\"line\":0,\"character\":0}}}}");
  EXPECT_EQ(lsp::parse_locations(single.result()).size(), 1u);
  EXPECT(lsp::parse_locations(lsp::parse_message("{\"id\":1,\"result\":null}").result()).empty());
  auto err = lsp::parse_message(
      "{\"id\":2,\"error\":{\"code\":-32601,\"message\":\"nope\"}}");
  EXPECT_EQ(err.error(), "nope");
  auto req = lsp::parse_message(
      "{\"id\":\"abc\",\"method\":\"workspace/configuration\",\"params\":{}}");
  EXPECT(req.kind == lsp::Message::Kind::Request && req.id_json == "\"abc\"" &&
         req.method == "workspace/configuration");
  EXPECT_EQ(lsp::response(req.id_json, "null"),
            "{\"jsonrpc\":\"2.0\",\"id\":\"abc\",\"result\":null}");
  auto note = lsp::parse_message("{\"method\":\"window/logMessage\",\"params\":{}}");
  EXPECT(note.kind == lsp::Message::Kind::Notification);
  EXPECT(lsp::parse_message("not json").kind == lsp::Message::Kind::Invalid);

  // Outgoing JSON parses back.
  auto init = xanatoo::json_parse(lsp::initialize_params(42, "file:///p/proj", "1.0"));
  EXPECT(init && xanatoo::json_number(xanatoo::json_get(*init, "processId")) == 42);
  EXPECT(init && xanatoo::json_string(xanatoo::json_path(*init, "rootUri")) == "file:///p/proj");
  auto open = xanatoo::json_parse(
      lsp::did_open_params("file:///a.cpp", "cpp", 1, "int main() {\n\t\"x\";\n}\n"));
  EXPECT(open && xanatoo::json_string(xanatoo::json_path(*open, "textDocument/text")) ==
                     "int main() {\n\t\"x\";\n}\n");
  auto pos = xanatoo::json_parse(lsp::position_params("file:///a.cpp", 4, 7));
  EXPECT(pos && xanatoo::json_number(xanatoo::json_path(*pos, "position/character")) == 7);

  // UTF-16 columns: ü is one unit, 😀 two.
  EXPECT_EQ(lsp::utf16_column("aüb", 2), 2u);
  EXPECT_EQ(lsp::utf16_column("😀x", 1), 2u);
  EXPECT_EQ(lsp::utf16_column("😀x", 2), 3u);
  EXPECT_EQ(lsp::codepoint_column("😀x", 2), 1u);
  EXPECT_EQ(lsp::codepoint_column("aüb", 3), 3u);
  EXPECT_EQ(lsp::utf16_column("ab", 4), 4u);

  EXPECT_EQ(lsp::language_id("c++"), "cpp");
  EXPECT_EQ(lsp::language_id("sh"), "shellscript");
  EXPECT_EQ(lsp::language_id("nonsense"), "");

  auto conf = lsp::parse_conf(
      "# servers\n"
      "cpp  clangd --background-index\n"
      "\n"
      "py -\n"
      "rust\n");
  EXPECT_EQ(conf.size(), 2u);
  EXPECT(lsp::server_command("c++", conf) ==
         std::vector<std::string>({"clangd", "--background-index"}));
  EXPECT(lsp::server_command("python", conf).empty());
  EXPECT(lsp::server_command("rust", conf) == std::vector<std::string>({"rust-analyzer"}));
  EXPECT(lsp::server_command("c", {}) == std::vector<std::string>({"clangd"}));
  EXPECT(lsp::server_command("yaml", {}).empty());

  namespace fs = std::filesystem;
  const fs::path root = fs::temp_directory_path() / "xanatoo-lsp-root-test";
  std::error_code ec;
  fs::remove_all(root, ec);
  fs::create_directories(root / "proj" / "src" / "sub", ec);
  std::ofstream(root / "proj" / "Cargo.toml") << "[package]\n";
  EXPECT_EQ(lsp::project_root((root / "proj" / "src" / "sub" / "a.rs").string()),
            (root / "proj").string());
  fs::remove(root / "proj" / "Cargo.toml", ec);
  // Without a marker the file's own directory is the root — unless some
  // ancestor of the temp dir is marked (a stray /tmp/.git), which wins.
  bool above_marked = false;
  const std::string above = lsp::project_root((root / "a.rs").string(), &above_marked);
  EXPECT_EQ(lsp::project_root((root / "proj" / "src" / "sub" / "a.rs").string()),
            above_marked ? above : (root / "proj" / "src" / "sub").string());
  fs::remove_all(root, ec);
}

void test_lsp_semantic() {
  namespace lsp = xanatoo::lsp;
  auto init = xanatoo::json_parse(
      "{\"capabilities\":{\"semanticTokensProvider\":{\"full\":{\"delta\":true},"
      "\"legend\":{\"tokenTypes\":[\"variable\",\"class\",\"keyword\",\"function\","
      "\"parameter\",\"macro\"],\"tokenModifiers\":[]}}}}");
  EXPECT(init.has_value());
  const auto legend = lsp::semantic_legend(&*init);
  EXPECT(legend == std::vector<CodeToken>({CodeToken::Variable, CodeToken::Type,
                                           CodeToken::None, CodeToken::Function,
                                           CodeToken::Parameter, CodeToken::Preprocessor}));
  auto none = xanatoo::json_parse("{\"capabilities\":{\"semanticTokensProvider\":"
                                  "{\"range\":true,\"legend\":{\"tokenTypes\":[\"class\"]}}}}");
  EXPECT(none && lsp::semantic_legend(&*none).empty());

  // Relative encoding: same line adds to the previous start.
  auto ans = xanatoo::json_parse(
      "{\"data\":[0,4,4,3,0, 0,6,3,4,0, 2,1,6,1,0, 5,9,5,0,0]}");
  const auto toks = lsp::parse_semantic_tokens(&*ans);
  EXPECT_EQ(toks.size(), 4u);
  EXPECT(toks.size() == 4 && toks[1].line == 0 && toks[1].start == 10 &&
         toks[2].line == 2 && toks[2].start == 1 && toks[3].line == 7 &&
         toks[3].start == 9);

  // Lines across blocks; "größe" on the last line puts columns after ö/ß.
  const std::string text =
      "void twice(int x) {}\n"   // line 0
      "\n"
      "int main() {\n"            // line 2 (block 2 starts)
      "  Square größe{3};\n"      // line 3
      "}\n";
  const xanatoo::Document doc = xanatoo::source_code_document(text, "cpp");
  std::vector<lsp::SemanticToken> st = {
      {0, 5, 5, 3}, {0, 15, 1, 4},   // twice: function, x: parameter
      {3, 2, 6, 1}, {3, 9, 5, 0},    // Square: class, größe: variable
      {1, 0, 3, 1},                  // the gap: ignored
      {3, 2, 99, 2},                 // keyword: the lexer's
  };
  const xanatoo::CodeOverlays ov = lsp::semantic_overlays(doc, st, legend);
  auto class_of = [&](std::string_view word) {
    for (const xanatoo::NodeId id : doc.get(doc.root).children) {
      std::string t;
      for (const auto& sp : doc.get(id).spans) t += sp.text;
      const size_t at = t.find(word);
      if (at == std::string::npos) continue;
      const auto it = ov.find(id);
      if (it == ov.end() || it->second.text_hash != xanatoo::code_text_hash(t))
        return CodeToken::Keyword;
      size_t cp = 0;
      for (size_t i = 0; i < at; ++i) cp += (static_cast<unsigned char>(t[i]) & 0xC0) != 0x80;
      return cp < it->second.classes.size() ? it->second.classes[cp] : CodeToken::Keyword;
    }
    return CodeToken::Keyword;
  };
  EXPECT(class_of("twice") == CodeToken::Function);
  EXPECT(class_of("x)") == CodeToken::Parameter);
  EXPECT(class_of("Square") == CodeToken::Type);
  EXPECT(class_of("größe") == CodeToken::Variable);
  EXPECT(class_of("{3}") == CodeToken::None);
  EXPECT(class_of("int main") == CodeToken::None);

  const auto lines = xanatoo::text_block_lines(doc);
  EXPECT(lines.size() == 2 && lines[0].first_line == 1 && lines[1].first_line == 3);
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
  test_lsp();
  test_lsp_semantic();
  passed += g_passed;
  failed += g_failed;
}
