// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/code_highlight.hpp"

#include "xanatoo/util.hpp"

#include <algorithm>
#include <string>
#include <unordered_set>
#include <utility>

namespace xanatoo {

namespace {

using Words = std::unordered_set<std::string_view>;

// How one language is lexed. Everything a language does not use stays at
// its default, so the table below lists only what differs.
struct Lang {
  std::string_view id;
  std::vector<std::string_view> names;       // aliases, fence / class names
  std::vector<std::string_view> extensions;  // ".cpp" (lower case)
  std::vector<std::string_view> line_comments;
  std::vector<std::pair<std::string_view, std::string_view>> block_comments;
  bool nested_comments = false;
  std::string_view quotes = "\"'";
  std::string_view raw_quotes;   // quotes without backslash escapes
  bool multiline_strings = false;  // else a string ends at the line end
  bool triple_quotes = false;      // """ … """ (and ''' when ' quotes)
  std::vector<std::string_view> string_prefixes;  // r"…", u8"…" (lower case)
  bool cpp_raw = false;     // R"delim( … )delim"
  bool rust_raw = false;    // r#"…"#, lifetimes 'a
  bool lua_long = false;    // [[ … ]], [==[ … ]==], --[[ … ]]
  bool nix_indented = false;  // '' … ''
  bool hash_preproc = false;  // #include at the line start
  bool hash_attribute = false;  // #[…] / #![…]
  bool at_decorators = false;   // @name
  bool hash_comment_word = false;  // '#' is a comment only at a word start
  bool capital_types = false;   // CamelCase names are types
  bool case_insensitive = false;
  bool string_keys = false;     // "key": in JSON
  std::string_view key_separators;  // key = / key: at the line start
  bool sections = false;        // [section] lines (INI, TOML)
  bool list_keys = false;       // "- key:" (YAML)
  bool tab_recipes = false;     // Makefile: tab lines hold no keys
  std::string_view ident_extra;  // identifier characters besides [A-Za-z0-9_]
  std::string_view ident_start_extra;
  Words keywords;
  Words types;
};

Words words(std::initializer_list<std::string_view> w) { return Words(w); }

const Words& c_keywords() {
  static const Words w = words({
      "auto", "break", "case", "const", "continue", "default", "do", "else",
      "enum", "extern", "for", "goto", "if", "inline", "register", "restrict",
      "return", "sizeof", "static", "struct", "switch", "typedef", "union",
      "volatile", "while", "_Alignas", "_Alignof", "_Atomic", "_Bool",
      "_Generic", "_Noreturn", "_Static_assert", "_Thread_local", "NULL",
      "true", "false", "nullptr", "alignas", "alignof", "static_assert",
      "thread_local", "typeof", "constexpr"});
  return w;
}

const Words& c_types() {
  static const Words w = words({
      "void", "char", "short", "int", "long", "float", "double", "signed",
      "unsigned", "bool", "size_t", "ssize_t", "ptrdiff_t", "intptr_t",
      "uintptr_t", "int8_t", "int16_t", "int32_t", "int64_t", "uint8_t",
      "uint16_t", "uint32_t", "uint64_t", "wchar_t", "char8_t", "char16_t",
      "char32_t", "FILE", "va_list", "off_t", "time_t"});
  return w;
}

Words merged(const Words& a, std::initializer_list<std::string_view> more) {
  Words w = a;
  w.insert(more.begin(), more.end());
  return w;
}

const std::vector<Lang>& languages() {
  static const std::vector<Lang> langs = [] {
    std::vector<Lang> v;
    const std::vector<std::pair<std::string_view, std::string_view>> c_block = {
        {"/*", "*/"}};
    {
      Lang l;
      l.id = "c";
      l.names = {"c", "h"};
      l.extensions = {".c"};
      l.line_comments = {"//"};
      l.block_comments = c_block;
      l.string_prefixes = {"l", "u", "u8"};
      l.hash_preproc = true;
      l.keywords = c_keywords();
      l.types = c_types();
      v.push_back(std::move(l));
    }
    {
      Lang l;
      l.id = "cpp";
      l.names = {"cpp", "c++", "cxx", "cc", "hpp", "hxx", "hh", "objc",
                 "objective-c", "cuda"};
      l.extensions = {".cpp", ".cc", ".cxx", ".c++", ".hpp", ".hh", ".hxx",
                      ".h", ".ipp", ".inl", ".tpp", ".cu", ".m", ".mm"};
      l.line_comments = {"//"};
      l.block_comments = c_block;
      l.string_prefixes = {"l", "u", "u8"};
      l.cpp_raw = true;
      l.hash_preproc = true;
      l.keywords = merged(c_keywords(), {
          "and", "and_eq", "asm", "bitand", "bitor", "catch", "class",
          "compl", "concept", "consteval", "constinit", "const_cast",
          "co_await", "co_return", "co_yield", "decltype", "delete",
          "dynamic_cast", "explicit", "export", "final", "friend", "import",
          "module", "mutable", "namespace", "new", "noexcept", "not",
          "not_eq", "operator", "or", "or_eq", "override", "private",
          "protected", "public", "reinterpret_cast", "requires",
          "static_cast", "template", "this", "throw", "try", "typeid",
          "typename", "using", "virtual", "xor", "xor_eq"});
      l.types = merged(c_types(), {"string", "string_view", "vector", "map",
                                   "optional", "std"});
      v.push_back(std::move(l));
    }
    {
      Lang l;
      l.id = "csharp";
      l.names = {"csharp", "c#", "cs"};
      l.extensions = {".cs"};
      l.line_comments = {"//"};
      l.block_comments = c_block;
      l.hash_preproc = true;
      l.capital_types = true;
      l.keywords = words({
          "abstract", "as", "async", "await", "base", "break", "case",
          "catch", "checked", "class", "const", "continue", "default",
          "delegate", "do", "else", "enum", "event", "explicit", "extern",
          "false", "finally", "fixed", "for", "foreach", "get", "goto", "if",
          "implicit", "in", "interface", "internal", "is", "lock",
          "namespace", "new", "null", "operator", "out", "override",
          "params", "private", "protected", "public", "readonly", "record",
          "ref", "return", "sealed", "set", "sizeof", "stackalloc", "static",
          "struct", "switch", "this", "throw", "true", "try", "typeof",
          "unchecked", "unsafe", "using", "var", "virtual", "volatile",
          "when", "where", "while", "yield"});
      l.types = words({"bool", "byte", "char", "decimal", "double", "dynamic",
                       "float", "int", "long", "object", "sbyte", "short",
                       "string", "uint", "ulong", "ushort", "void"});
      v.push_back(std::move(l));
    }
    {
      Lang l;
      l.id = "java";
      l.names = {"java"};
      l.extensions = {".java"};
      l.line_comments = {"//"};
      l.block_comments = c_block;
      l.triple_quotes = true;
      l.at_decorators = true;
      l.capital_types = true;
      l.keywords = words({
          "abstract", "assert", "break", "case", "catch", "class", "const",
          "continue", "default", "do", "else", "enum", "extends", "final",
          "finally", "for", "goto", "if", "implements", "import",
          "instanceof", "interface", "native", "new", "null", "package",
          "permits", "private", "protected", "public", "record", "return",
          "sealed", "static", "strictfp", "super", "switch", "synchronized",
          "this", "throw", "throws", "transient", "true", "false", "try",
          "var", "volatile", "while", "yield"});
      l.types = words({"boolean", "byte", "char", "double", "float", "int",
                       "long", "short", "void"});
      v.push_back(std::move(l));
    }
    {
      Lang l;
      l.id = "kotlin";
      l.names = {"kotlin", "kt", "kts"};
      l.extensions = {".kt", ".kts"};
      l.line_comments = {"//"};
      l.block_comments = c_block;
      l.nested_comments = true;
      l.triple_quotes = true;
      l.multiline_strings = false;
      l.at_decorators = true;
      l.capital_types = true;
      l.keywords = words({
          "as", "break", "class", "continue", "do", "else", "false", "for",
          "fun", "if", "in", "interface", "is", "null", "object", "package",
          "return", "super", "this", "throw", "true", "try", "typealias",
          "typeof", "val", "var", "when", "while", "by", "catch",
          "constructor", "data", "enum", "finally", "import", "init",
          "internal", "lateinit", "open", "override", "private", "protected",
          "public", "sealed", "suspend", "companion", "abstract", "inline"});
      v.push_back(std::move(l));
    }
    {
      Lang l;
      l.id = "swift";
      l.names = {"swift"};
      l.extensions = {".swift"};
      l.line_comments = {"//"};
      l.block_comments = c_block;
      l.nested_comments = true;
      l.quotes = "\"";
      l.triple_quotes = true;
      l.at_decorators = true;
      l.capital_types = true;
      l.keywords = words({
          "associatedtype", "class", "deinit", "enum", "extension",
          "fileprivate", "func", "import", "init", "inout", "internal", "let",
          "open", "operator", "private", "protocol", "public", "rethrows",
          "static", "struct", "subscript", "typealias", "var", "break",
          "case", "continue", "default", "defer", "do", "else",
          "fallthrough", "for", "guard", "if", "in", "repeat", "return",
          "switch", "where", "while", "as", "catch", "false", "is", "nil",
          "self", "Self", "super", "throw", "throws", "true", "try", "async",
          "await", "some", "any", "mutating", "override", "weak"});
      v.push_back(std::move(l));
    }
    {
      Lang l;
      l.id = "scala";
      l.names = {"scala"};
      l.extensions = {".scala", ".sc"};
      l.line_comments = {"//"};
      l.block_comments = c_block;
      l.nested_comments = true;
      l.triple_quotes = true;
      l.at_decorators = true;
      l.capital_types = true;
      l.keywords = words({
          "abstract", "case", "catch", "class", "def", "do", "else", "enum",
          "extends", "false", "final", "finally", "for", "given", "if",
          "implicit", "import", "lazy", "match", "new", "null", "object",
          "override", "package", "private", "protected", "return", "sealed",
          "super", "then", "this", "throw", "trait", "true", "try", "type",
          "using", "val", "var", "while", "with", "yield"});
      v.push_back(std::move(l));
    }
    {
      Lang l;
      l.id = "dart";
      l.names = {"dart"};
      l.extensions = {".dart"};
      l.line_comments = {"//"};
      l.block_comments = c_block;
      l.triple_quotes = true;
      l.string_prefixes = {"r"};
      l.at_decorators = true;
      l.capital_types = true;
      l.keywords = words({
          "abstract", "as", "assert", "async", "await", "break", "case",
          "catch", "class", "const", "continue", "default", "do", "else",
          "enum", "export", "extends", "extension", "factory", "false",
          "final", "finally", "for", "if", "implements", "import", "in",
          "is", "late", "library", "mixin", "new", "null", "on", "part",
          "required", "rethrow", "return", "static", "super", "switch",
          "this", "throw", "true", "try", "var", "void", "while", "with",
          "yield"});
      l.types = words({"int", "double", "num", "bool", "dynamic"});
      v.push_back(std::move(l));
    }
    {
      Lang l;
      l.id = "javascript";
      l.names = {"javascript", "js", "jsx", "mjs", "cjs", "node"};
      l.extensions = {".js", ".mjs", ".cjs", ".jsx"};
      l.line_comments = {"//"};
      l.block_comments = c_block;
      l.quotes = "\"'`";
      l.ident_extra = "$";
      l.ident_start_extra = "$";
      l.keywords = words({
          "async", "await", "break", "case", "catch", "class", "const",
          "continue", "debugger", "default", "delete", "do", "else",
          "export", "extends", "false", "finally", "for", "from", "function",
          "if", "import", "in", "instanceof", "let", "new", "null", "of",
          "return", "static", "super", "switch", "this", "throw", "true",
          "try", "typeof", "undefined", "var", "void", "while", "with",
          "yield"});
      v.push_back(std::move(l));
    }
    {
      Lang l = v.back();
      l.id = "typescript";
      l.names = {"typescript", "ts", "tsx"};
      l.extensions = {".ts", ".tsx", ".mts", ".cts"};
      l.at_decorators = true;
      l.capital_types = true;
      l.keywords.insert({"abstract", "as", "declare", "enum", "implements",
                         "interface", "keyof", "namespace", "private",
                         "protected", "public", "readonly", "satisfies",
                         "type", "is", "infer"});
      l.types = words({"any", "boolean", "never", "number", "object",
                       "string", "symbol", "unknown", "bigint"});
      v.push_back(std::move(l));
    }
    {
      Lang l;
      l.id = "go";
      l.names = {"go", "golang"};
      l.extensions = {".go"};
      l.line_comments = {"//"};
      l.block_comments = c_block;
      l.quotes = "\"'`";
      l.raw_quotes = "`";
      l.keywords = words({
          "break", "case", "chan", "const", "continue", "default", "defer",
          "else", "fallthrough", "for", "func", "go", "goto", "if", "import",
          "interface", "map", "package", "range", "return", "select",
          "struct", "switch", "type", "var", "true", "false", "nil", "iota"});
      l.types = words({
          "bool", "byte", "complex64", "complex128", "error", "float32",
          "float64", "int", "int8", "int16", "int32", "int64", "rune",
          "string", "uint", "uint8", "uint16", "uint32", "uint64", "uintptr",
          "any"});
      v.push_back(std::move(l));
    }
    {
      Lang l;
      l.id = "rust";
      l.names = {"rust", "rs"};
      l.extensions = {".rs"};
      l.line_comments = {"//"};
      l.block_comments = c_block;
      l.nested_comments = true;
      l.multiline_strings = true;
      l.string_prefixes = {"b", "c"};
      l.rust_raw = true;
      l.hash_attribute = true;
      l.capital_types = true;
      l.keywords = words({
          "as", "async", "await", "break", "const", "continue", "crate",
          "dyn", "else", "enum", "extern", "false", "fn", "for", "if", "impl",
          "in", "let", "loop", "match", "mod", "move", "mut", "pub", "ref",
          "return", "self", "Self", "static", "struct", "super", "trait",
          "true", "type", "union", "unsafe", "use", "where", "while",
          "yield"});
      l.types = words({"bool", "char", "f32", "f64", "i8", "i16", "i32",
                       "i64", "i128", "isize", "str", "u8", "u16", "u32",
                       "u64", "u128", "usize"});
      v.push_back(std::move(l));
    }
    {
      Lang l;
      l.id = "python";
      l.names = {"python", "py", "python3", "py3", "pyw", "sage", "bazel",
                 "starlark", "bzl"};
      l.extensions = {".py", ".pyw", ".pyi", ".bzl", ".star"};
      l.line_comments = {"#"};
      l.triple_quotes = true;
      l.string_prefixes = {"r", "b", "f", "u", "rb", "br", "fr", "rf"};
      l.at_decorators = true;
      l.keywords = words({
          "False", "None", "True", "and", "as", "assert", "async", "await",
          "break", "class", "continue", "def", "del", "elif", "else",
          "except", "finally", "for", "from", "global", "if", "import", "in",
          "is", "lambda", "nonlocal", "not", "or", "pass", "raise", "return",
          "try", "while", "with", "yield", "match", "case", "self"});
      l.types = words({"int", "float", "str", "bytes", "bool", "list",
                       "dict", "set", "tuple", "object", "type"});
      v.push_back(std::move(l));
    }
    {
      Lang l;
      l.id = "ruby";
      l.names = {"ruby", "rb"};
      l.extensions = {".rb", ".rake", ".gemspec"};
      l.line_comments = {"#"};
      l.block_comments = {{"=begin", "=end"}};
      l.quotes = "\"'`";
      l.multiline_strings = true;
      l.capital_types = true;
      l.keywords = words({
          "BEGIN", "END", "alias", "and", "begin", "break", "case", "class",
          "def", "defined?", "do", "else", "elsif", "end", "ensure", "false",
          "for", "if", "in", "module", "next", "nil", "not", "or", "redo",
          "rescue", "retry", "return", "self", "super", "then", "true",
          "undef", "unless", "until", "when", "while", "yield", "require",
          "attr_reader", "attr_accessor", "private", "puts"});
      v.push_back(std::move(l));
    }
    {
      Lang l;
      l.id = "perl";
      l.names = {"perl", "pl", "pm"};
      l.extensions = {".pl", ".pm", ".t"};
      l.line_comments = {"#"};
      l.raw_quotes = "'";
      l.multiline_strings = true;
      l.hash_comment_word = true;
      l.keywords = words({
          "my", "our", "local", "sub", "if", "elsif", "else", "unless",
          "while", "until", "for", "foreach", "last", "next", "redo",
          "return", "use", "no", "package", "require", "do", "eval", "and",
          "or", "not", "print", "undef"});
      v.push_back(std::move(l));
    }
    {
      Lang l;
      l.id = "php";
      l.names = {"php"};
      l.extensions = {".php"};
      l.line_comments = {"//", "#"};
      l.block_comments = c_block;
      l.multiline_strings = true;
      l.ident_extra = "$";
      l.ident_start_extra = "$";
      l.case_insensitive = true;
      l.keywords = words({
          "abstract", "and", "array", "as", "break", "case", "catch", "class",
          "clone", "const", "continue", "declare", "default", "do", "echo",
          "else", "elseif", "empty", "enum", "extends", "false", "final",
          "finally", "fn", "for", "foreach", "function", "global", "if",
          "implements", "include", "instanceof", "interface", "isset",
          "match", "namespace", "new", "null", "or", "print", "private",
          "protected", "public", "readonly", "require", "require_once",
          "return", "static", "switch", "throw", "trait", "true", "try",
          "unset", "use", "var", "while", "yield"});
      v.push_back(std::move(l));
    }
    {
      Lang l;
      l.id = "shell";
      l.names = {"shell", "sh", "bash", "zsh", "ksh", "console",
                 "shellscript", "ebuild"};
      l.extensions = {".sh", ".bash", ".zsh", ".ksh", ".bashrc", ".profile",
                      ".zshrc", ".ebuild"};
      l.line_comments = {"#"};
      l.quotes = "\"'`";
      l.raw_quotes = "'";
      l.multiline_strings = true;
      l.hash_comment_word = true;
      l.ident_extra = "-";
      l.keywords = words({
          "if", "then", "else", "elif", "fi", "case", "esac", "for", "while",
          "until", "do", "done", "in", "function", "select", "time",
          "return", "exit", "export", "local", "readonly", "declare",
          "unset", "shift", "source", "set", "trap", "eval", "exec",
          "break", "continue", "echo", "printf", "read", "cd", "test"});
      v.push_back(std::move(l));
    }
    {
      Lang l;
      l.id = "lua";
      l.names = {"lua"};
      l.extensions = {".lua"};
      l.line_comments = {"--"};
      l.lua_long = true;
      l.keywords = words({
          "and", "break", "do", "else", "elseif", "end", "false", "for",
          "function", "goto", "if", "in", "local", "nil", "not", "or",
          "repeat", "return", "then", "true", "until", "while", "self"});
      v.push_back(std::move(l));
    }
    {
      Lang l;
      l.id = "haskell";
      l.names = {"haskell", "hs"};
      l.extensions = {".hs", ".lhs"};
      l.line_comments = {"--"};
      l.block_comments = {{"{-", "-}"}};
      l.nested_comments = true;
      l.quotes = "\"";
      l.ident_extra = "'";
      l.capital_types = true;
      l.keywords = words({
          "case", "class", "data", "default", "deriving", "do", "else",
          "forall", "foreign", "if", "import", "in", "infix", "infixl",
          "infixr", "instance", "let", "module", "newtype", "of",
          "qualified", "then", "type", "where", "as", "hiding"});
      v.push_back(std::move(l));
    }
    {
      Lang l;
      l.id = "lisp";
      l.names = {"lisp", "scheme", "elisp", "emacs-lisp", "clojure", "clj",
                 "racket", "common-lisp", "cl", "fennel", "xss", "sexp"};
      l.extensions = {".el", ".scm", ".lisp", ".lsp", ".cl", ".clj", ".cljs",
                      ".edn", ".rkt", ".fnl", ".xss"};
      l.line_comments = {";"};
      l.block_comments = {{"#|", "|#"}};
      l.nested_comments = true;
      l.quotes = "\"";
      l.multiline_strings = true;
      l.ident_extra = "-?!*+<>=/:.%&^~#";
      l.ident_start_extra = "-?!*+<>=/:%&^~";
      l.keywords = words({
          "define", "defun", "defmacro", "defvar", "defparameter",
          "defconst", "defcustom", "defn", "def", "defstruct", "defclass",
          "defmethod", "lambda", "let", "let*", "letrec", "if", "when",
          "unless", "cond", "case", "and", "or", "not", "begin", "progn",
          "do", "loop", "set!", "setq", "setf", "quote", "require",
          "provide", "use-package", "fn", "ns", "else", "nil", "t", "#t",
          "#f", "inherit", "role", "page", "fonts", "stylesheet"});
      v.push_back(std::move(l));
    }
    {
      Lang l;
      l.id = "nix";
      l.names = {"nix"};
      l.extensions = {".nix"};
      l.line_comments = {"#"};
      l.block_comments = c_block;
      l.quotes = "\"";
      l.multiline_strings = true;
      l.nix_indented = true;
      l.ident_extra = "-'";
      l.keywords = words({
          "assert", "else", "if", "import", "in", "inherit", "let", "or",
          "rec", "then", "with", "true", "false", "null", "builtins"});
      v.push_back(std::move(l));
    }
    {
      Lang l;
      l.id = "cmake";
      l.names = {"cmake"};
      l.extensions = {".cmake"};
      l.line_comments = {"#"};
      l.block_comments = {{"#[[", "]]"}};
      l.quotes = "\"";
      l.multiline_strings = true;
      l.case_insensitive = true;
      l.keywords = words({
          "if", "elseif", "else", "endif", "foreach", "endforeach", "while",
          "endwhile", "function", "endfunction", "macro", "endmacro",
          "return", "break", "continue", "set", "unset", "option",
          "project", "add_executable", "add_library", "add_subdirectory",
          "target_link_libraries", "target_include_directories",
          "target_compile_definitions", "target_compile_options",
          "target_sources", "find_package", "include", "install", "list",
          "message", "string", "file", "cmake_minimum_required",
          "add_custom_command", "add_custom_target", "add_test",
          "configure_file", "include_directories", "pkg_check_modules",
          "get_filename_component", "math"});
      v.push_back(std::move(l));
    }
    {
      Lang l;
      l.id = "make";
      l.names = {"make", "makefile", "mk", "gnumake"};
      l.extensions = {".mk", ".mak"};
      l.line_comments = {"#"};
      l.quotes = "";
      l.key_separators = ":=";
      l.tab_recipes = true;
      l.keywords = words({
          "ifeq", "ifneq", "ifdef", "ifndef", "else", "endif", "include",
          "define", "endef", "export", "unexport", "override", "vpath",
          ".PHONY"});
      v.push_back(std::move(l));
    }
    {
      Lang l;
      l.id = "dockerfile";
      l.names = {"dockerfile", "docker", "containerfile"};
      l.extensions = {".dockerfile"};
      l.line_comments = {"#"};
      l.case_insensitive = true;
      l.keywords = words({
          "from", "run", "cmd", "label", "expose", "env", "add", "copy",
          "entrypoint", "volume", "user", "workdir", "arg", "onbuild",
          "stopsignal", "healthcheck", "shell", "as", "maintainer"});
      v.push_back(std::move(l));
    }
    {
      Lang l;
      l.id = "sql";
      l.names = {"sql", "sqlite", "postgresql", "psql", "mysql", "plsql"};
      l.extensions = {".sql"};
      l.line_comments = {"--"};
      l.block_comments = c_block;
      l.raw_quotes = "'\"";
      l.multiline_strings = true;
      l.case_insensitive = true;
      l.keywords = words({
          "select", "from", "where", "insert", "into", "values", "update",
          "set", "delete", "create", "table", "index", "view", "drop",
          "alter", "add", "column", "primary", "key", "foreign",
          "references", "not", "null", "unique", "default", "and", "or",
          "in", "is", "like", "between", "join", "inner", "left", "right",
          "outer", "full", "cross", "on", "as", "group", "by", "order",
          "having", "limit", "offset", "union", "all", "distinct", "case",
          "when", "then", "else", "end", "exists", "begin", "commit",
          "rollback", "transaction", "with", "returning", "if", "pragma",
          "trigger", "true", "false", "asc", "desc", "conflict", "do",
          "nothing", "replace", "without", "rowid", "check", "constraint",
          "autoincrement", "count", "sum", "min", "max", "avg", "coalesce"});
      l.types = words({"integer", "int", "text", "real", "blob", "numeric",
                       "varchar", "char", "boolean", "date", "timestamp",
                       "bigint", "smallint", "float", "double", "serial"});
      v.push_back(std::move(l));
    }
    {
      Lang l;
      l.id = "json";
      l.names = {"json", "jsonc", "json5", "geojson"};
      l.extensions = {".json", ".jsonc", ".json5", ".geojson"};
      l.line_comments = {"//"};
      l.block_comments = c_block;
      l.quotes = "\"";
      l.string_keys = true;
      l.keywords = words({"true", "false", "null"});
      v.push_back(std::move(l));
    }
    {
      Lang l;
      l.id = "yaml";
      l.names = {"yaml", "yml"};
      l.extensions = {".yaml", ".yml"};
      l.line_comments = {"#"};
      l.raw_quotes = "'";
      l.hash_comment_word = true;
      l.key_separators = ":";
      l.list_keys = true;
      l.keywords = words({"true", "false", "null", "yes", "no", "on", "off",
                          "True", "False", "Null", "~"});
      v.push_back(std::move(l));
    }
    {
      Lang l;
      l.id = "toml";
      l.names = {"toml"};
      l.extensions = {".toml"};
      l.line_comments = {"#"};
      l.raw_quotes = "'";
      l.triple_quotes = true;
      l.key_separators = "=";
      l.sections = true;
      l.keywords = words({"true", "false"});
      v.push_back(std::move(l));
    }
    {
      Lang l;
      l.id = "ini";
      l.names = {"ini", "cfg", "conf", "properties", "desktop", "systemd",
                 "gitconfig", "editorconfig"};
      l.extensions = {".ini", ".cfg", ".properties", ".desktop", ".service",
                      ".socket", ".timer", ".editorconfig", ".gitconfig"};
      l.line_comments = {"#", ";"};
      l.quotes = "";
      l.key_separators = "=";
      l.sections = true;
      l.keywords = words({"true", "false", "yes", "no"});
      v.push_back(std::move(l));
    }
    return v;
  }();
  return langs;
}

const Lang* find_lang(std::string_view name) {
  std::string n = ascii_lower(name);
  std::string_view s = n;
  trim_ascii(s);
  for (std::string_view prefix : {"language-", "lang-", "highlight-source-",
                                  "source-", "sourcecode-", "brush:"}) {
    if (starts_with(s, prefix)) {
      s.remove_prefix(prefix.size());
      break;
    }
  }
  trim_ascii(s);
  // "```python {.numberLines}", "rust,ignore": the first word names it.
  const size_t cut = s.find_first_of(" \t,{");
  if (cut != std::string_view::npos) s = s.substr(0, cut);
  if (s.empty()) return nullptr;
  for (const Lang& l : languages()) {
    if (s == l.id) return &l;
    for (std::string_view a : l.names)
      if (s == a) return &l;
  }
  return nullptr;
}

bool ascii_alnum(unsigned char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
         (c >= '0' && c <= '9');
}
bool ascii_digit(unsigned char c) { return c >= '0' && c <= '9'; }

class Lexer {
public:
  Lexer(const Lang& lang, std::string_view text) : L_(lang), s_(text) {}

private:
  const Lang& L_;
  std::string_view s_;
  size_t i_ = 0;
  std::vector<CodeRun> out_;
  // Start of the current line; the key of a key = value line was looked at.
  size_t line_ = 0;
  bool line_checked_ = false;

  void emit(size_t b, size_t e, CodeToken t) {
    if (e <= b || t == CodeToken::None) return;
    if (!out_.empty() && out_.back().token == t && out_.back().end == b) {
      out_.back().end = static_cast<uint32_t>(e);
      return;
    }
    out_.push_back({static_cast<uint32_t>(b), static_cast<uint32_t>(e), t});
  }

  bool at(size_t p, std::string_view w) const {
    return p + w.size() <= s_.size() && s_.compare(p, w.size(), w) == 0;
  }
  char ch(size_t p) const { return p < s_.size() ? s_[p] : '\0'; }

  bool ident_char(char c) const {
    const auto u = static_cast<unsigned char>(c);
    return ascii_alnum(u) || c == '_' || u >= 0x80 ||
           (c && L_.ident_extra.find(c) != std::string_view::npos);
  }
  bool ident_start(char c) const {
    const auto u = static_cast<unsigned char>(c);
    return (ascii_alnum(u) && !ascii_digit(u)) || c == '_' || u >= 0x80 ||
           (c && L_.ident_start_extra.find(c) != std::string_view::npos);
  }
  // Only blanks between the line start and `p`.
  bool line_lead(size_t p) const {
    for (size_t k = line_; k < p; ++k)
      if (s_[k] != ' ' && s_[k] != '\t') return false;
    return true;
  }
  size_t line_end(size_t p) const {
    const size_t e = s_.find('\n', p);
    return e == std::string_view::npos ? s_.size() : e;
  }

  void step() {
    const char c = s_[i_];
    if (c == '\n') {
      ++i_;
      line_ = i_;
      line_checked_ = false;
      return;
    }
    if (!line_checked_) {
      line_checked_ = true;
      if (line_start()) return;
    }
    if (comment()) return;
    if (raw_string()) return;
    if (string_literal(i_, i_)) return;
    if (directive()) return;
    if (number()) return;
    if (ident_start(c)) {
      word();
      return;
    }
    ++i_;
  }

  // Sections and keys of configuration formats, at the line start.
  bool line_start() {
    if (L_.key_separators.empty() && !L_.sections) return false;
    size_t p = i_;
    if (L_.tab_recipes && ch(p) == '\t') return false;
    while (ch(p) == ' ' || ch(p) == '\t') ++p;
    const size_t eol = line_end(p);
    if (L_.sections && ch(p) == '[') {
      const size_t close = s_.find(']', p);
      if (close != std::string_view::npos && close < eol) {
        // [[array.of.tables]]
        const size_t e = ch(close + 1) == ']' ? close + 2 : close + 1;
        emit(p, e, CodeToken::Preprocessor);
        i_ = e;
        return true;
      }
    }
    if (L_.list_keys && ch(p) == '-' && (ch(p + 1) == ' ')) {
      p += 2;
      while (ch(p) == ' ') ++p;
    }
    if (L_.key_separators.empty()) return false;
    for (const auto& lc : L_.line_comments)
      if (at(p, lc)) return false;
    size_t k = p;
    while (k < eol && L_.key_separators.find(s_[k]) == std::string_view::npos &&
           s_[k] != '"' && s_[k] != '\'' && s_[k] != '#' &&
           !(s_[k] == ' ' && L_.list_keys && ch(k + 1) == '#'))
      ++k;
    if (k >= eol || k == p || L_.key_separators.find(s_[k]) == std::string_view::npos)
      return false;
    // YAML keys end in ": " or ":" at the line end ("http://…" is a value).
    if (L_.list_keys && k + 1 < eol && s_[k + 1] != ' ' && s_[k + 1] != '\t')
      return false;
    size_t e = k;
    while (e > p && (s_[e - 1] == ' ' || s_[e - 1] == '\t' ||
                     s_[e - 1] == '+' || s_[e - 1] == '?' || s_[e - 1] == ':'))
      --e;
    if (e == p) return false;
    // A Makefile assignment "VAR := …" / rule "target: …"; a keyword such as
    // "ifeq (…)" is no key.
    const std::string_view key = s_.substr(p, e - p);
    if (L_.keywords.count(key) || key.find('(') != std::string_view::npos ||
        key.find(' ') != std::string_view::npos)
      if (!L_.list_keys && !L_.sections) return false;
    emit(p, e, CodeToken::Keyword);
    i_ = e;
    return true;
  }

  bool comment() {
    for (const auto& [open, close] : L_.block_comments) {
      if (!at(i_, open)) continue;
      // Ruby's =begin only at the line start.
      if (open[0] == '=' && i_ != line_) continue;
      const size_t b = i_;
      size_t p = i_ + open.size();
      int depth = 1;
      while (p < s_.size()) {
        if (L_.nested_comments && at(p, open)) {
          ++depth;
          p += open.size();
        } else if (at(p, close)) {
          p += close.size();
          if (--depth == 0) break;
        } else {
          ++p;
        }
      }
      emit(b, p, CodeToken::Comment);
      i_ = p;
      return true;
    }
    for (std::string_view lc : L_.line_comments) {
      if (!at(i_, lc)) continue;
      if (lc == "#" && L_.hash_comment_word && i_ > line_) {
        const char prev = s_[i_ - 1];
        if (prev != ' ' && prev != '\t' && prev != ';' && prev != '(') continue;
      }
      const size_t b = i_;
      if (L_.lua_long && lc == "--") {
        const size_t e = long_bracket(i_ + 2);
        if (e) {
          emit(b, e, CodeToken::Comment);
          i_ = e;
          return true;
        }
      }
      i_ = line_end(i_);
      emit(b, i_, CodeToken::Comment);
      return true;
    }
    return false;
  }

  // Lua [[ … ]] / [==[ … ]==] at `p`: the end, or 0.
  size_t long_bracket(size_t p) const {
    if (ch(p) != '[') return 0;
    size_t q = p + 1;
    while (ch(q) == '=') ++q;
    if (ch(q) != '[') return 0;
    std::string close = "]" + std::string(q - p - 1, '=') + "]";
    const size_t e = s_.find(close, q + 1);
    return e == std::string_view::npos ? s_.size() : e + close.size();
  }

  bool raw_string() {
    const size_t b = i_;
    if (L_.lua_long) {
      const size_t e = long_bracket(i_);
      if (e) {
        emit(b, e, CodeToken::String);
        i_ = e;
        return true;
      }
    }
    if (L_.nix_indented && at(i_, "''")) {
      size_t p = i_ + 2;
      while (p < s_.size()) {
        if (at(p, "'''") || at(p, "''$") || at(p, "''\\")) {
          p += 3;
        } else if (at(p, "''")) {
          p += 2;
          break;
        } else {
          ++p;
        }
      }
      emit(b, std::min(p, s_.size()), CodeToken::String);
      i_ = std::min(p, s_.size());
      return true;
    }
    return false;
  }

  // A quoted string at `p` whose token starts at `b` (a prefix before it).
  bool string_literal(size_t b, size_t p) {
    const char q = ch(p);
    if (!q || L_.quotes.find(q) == std::string_view::npos) return false;
    if (L_.rust_raw && q == '\'') return rust_quote(b, p);
    if (L_.triple_quotes) {
      const std::string triple(3, q);
      if (at(p, triple)) {
        size_t e = s_.find(triple, p + 3);
        // A closing quote right after the triple belongs to the string.
        while (e != std::string_view::npos && ch(e + 3) == q) ++e;
        e = e == std::string_view::npos ? s_.size() : e + 3;
        emit(b, e, CodeToken::String);
        i_ = e;
        return true;
      }
    }
    const bool raw = L_.raw_quotes.find(q) != std::string_view::npos;
    const bool multiline = L_.multiline_strings || q == '`';
    size_t e = p + 1;
    while (e < s_.size()) {
      const char c = s_[e];
      if (c == '\\' && !raw) {
        e += 2;
        continue;
      }
      if (c == q) {
        ++e;
        break;
      }
      if (c == '\n' && !multiline) break;
      ++e;
    }
    e = std::min(e, s_.size());
    emit(b, e, CodeToken::String);
    i_ = e;
    return true;
  }

  // Rust: 'a' / '\n' are characters, 'a (a lifetime / label) is not.
  bool rust_quote(size_t b, size_t p) {
    size_t e = p + 1;
    if (ch(e) == '\\') {
      e += 2;
      while (e < s_.size() && e < p + 12 && s_[e] != '\'' && s_[e] != '\n') ++e;
    } else if (e < s_.size()) {
      // One codepoint.
      ++e;
      while (e < s_.size() && (static_cast<unsigned char>(s_[e]) & 0xC0) == 0x80) ++e;
    }
    if (ch(e) != '\'') {
      i_ = p + 1;  // a lifetime: the name lexes as a word
      return true;
    }
    emit(b, e + 1, CodeToken::String);
    i_ = e + 1;
    return true;
  }

  bool directive() {
    const char c = s_[i_];
    const size_t b = i_;
    if (c == '#' && L_.hash_preproc && line_lead(i_)) {
      size_t p = i_ + 1;
      while (ch(p) == ' ' || ch(p) == '\t') ++p;
      const size_t w = p;
      while (ident_char(ch(p))) ++p;
      const std::string_view name = s_.substr(w, p - w);
      emit(b, p, CodeToken::Preprocessor);
      i_ = p;
      if (name == "include" || name == "import" || name == "include_next") {
        size_t q = p;
        while (ch(q) == ' ' || ch(q) == '\t') ++q;
        if (ch(q) == '<') {
          const size_t close = s_.find('>', q);
          if (close != std::string_view::npos && close < line_end(q)) {
            emit(q, close + 1, CodeToken::String);
            i_ = close + 1;
          }
        }
      }
      return true;
    }
    if (c == '#' && L_.hash_attribute &&
        (ch(i_ + 1) == '[' || (ch(i_ + 1) == '!' && ch(i_ + 2) == '['))) {
      size_t p = i_ + (ch(i_ + 1) == '!' ? 2 : 1);
      int depth = 0;
      const size_t eol = line_end(p);
      while (p < eol) {
        if (s_[p] == '[') ++depth;
        if (s_[p] == ']' && --depth == 0) {
          ++p;
          break;
        }
        ++p;
      }
      emit(b, p, CodeToken::Preprocessor);
      i_ = p;
      return true;
    }
    if (c == '#' && (L_.hash_preproc || L_.hash_attribute)) {
      // Not a directive: a comment where '#' starts one (none of these).
      ++i_;
      return true;
    }
    if (c == '@' && L_.at_decorators && ident_start(ch(i_ + 1)) &&
        (i_ == 0 || !ident_char(s_[i_ - 1]))) {
      size_t p = i_ + 1;
      while (ident_char(ch(p)) || (ch(p) == '.' && ident_start(ch(p + 1)))) ++p;
      emit(b, p, CodeToken::Preprocessor);
      i_ = p;
      return true;
    }
    return false;
  }

  bool number() {
    const char c = s_[i_];
    const bool dot = c == '.' && ascii_digit(static_cast<unsigned char>(ch(i_ + 1)));
    if (!ascii_digit(static_cast<unsigned char>(c)) && !dot) return false;
    if (i_ > 0 && ident_char(s_[i_ - 1])) return false;
    const size_t b = i_;
    size_t p = i_ + 1;
    while (p < s_.size()) {
      const char d = s_[p];
      if (ascii_alnum(static_cast<unsigned char>(d)) || d == '_' || d == '\'') {
        // Exponent sign: 1e-5, 0x1p+3 (not 0xe+1: hex digits).
        if ((d == 'e' || d == 'E' || d == 'p' || d == 'P') &&
            (ch(p + 1) == '+' || ch(p + 1) == '-') &&
            !(ch(b) == '0' && (ch(b + 1) == 'x' || ch(b + 1) == 'X') &&
              (d == 'e' || d == 'E')))
          ++p;
        ++p;
      } else if (d == '.' && ascii_digit(static_cast<unsigned char>(ch(p + 1)))) {
        ++p;
      } else {
        break;
      }
    }
    // An identifier that starts with a digit (Lisp "1+", Nix "2nd-pass").
    if ((L_.id == "lisp" || L_.id == "nix") && ident_char(ch(p))) {
      while (ident_char(ch(p))) ++p;
      i_ = p;
      return true;
    }
    emit(b, p, CodeToken::Number);
    i_ = p;
    return true;
  }

  void word() {
    const size_t b = i_;
    size_t p = i_ + 1;
    while (p < s_.size() && ident_char(s_[p])) ++p;
    std::string_view w = s_.substr(b, p - b);
    i_ = p;
    // String prefixes: r"…", u8"…", b'…', f"…", @"…".
    const char next = ch(p);
    if (next && L_.quotes.find(next) != std::string_view::npos) {
      const std::string lw = ascii_lower(w);
      if (L_.cpp_raw && next == '"' && !lw.empty() && lw.back() == 'r' &&
          w.back() == 'R' &&
          (lw.size() == 1 || std::find(L_.string_prefixes.begin(),
                                       L_.string_prefixes.end(),
                                       std::string_view(lw).substr(0, lw.size() - 1)) !=
                                 L_.string_prefixes.end())) {
        cpp_raw_string(b, p);
        return;
      }
      for (std::string_view sp : L_.string_prefixes)
        if (lw == sp) {
          string_literal(b, p);
          return;
        }
    }
    if (L_.rust_raw && (w == "r" || w == "br" || w == "cr") &&
        (next == '#' || next == '"')) {
      size_t q = p;
      while (ch(q) == '#') ++q;
      if (ch(q) == '"') {
        const std::string close = "\"" + std::string(q - p, '#');
        const size_t e = s_.find(close, q + 1);
        const size_t end = e == std::string_view::npos ? s_.size() : e + close.size();
        emit(b, end, CodeToken::String);
        i_ = end;
        return;
      }
    }
    if (L_.ident_start_extra.find(':') != std::string_view::npos && w[0] == ':' &&
        w.size() > 1) {
      emit(b, p, CodeToken::Type);  // Lisp :keyword
      return;
    }
    if (is_keyword(w)) {
      emit(b, p, CodeToken::Keyword);
      return;
    }
    if (is_type(w)) {
      emit(b, p, CodeToken::Type);
      return;
    }
  }

  void cpp_raw_string(size_t b, size_t quote) {
    size_t p = quote + 1;
    const size_t open = s_.find('(', p);
    if (open == std::string_view::npos || open - p > 16) {
      string_literal(b, quote);
      return;
    }
    const std::string close =
        ")" + std::string(s_.substr(p, open - p)) + "\"";
    const size_t e = s_.find(close, open + 1);
    const size_t end = e == std::string_view::npos ? s_.size() : e + close.size();
    emit(b, end, CodeToken::String);
    i_ = end;
  }

  bool is_keyword(std::string_view w) const {
    if (L_.keywords.count(w)) return true;
    if (!L_.case_insensitive) return false;
    const std::string lw = ascii_lower(w);
    return L_.keywords.count(lw) > 0;
  }
  bool is_type(std::string_view w) const {
    if (L_.types.count(w)) return true;
    if (L_.case_insensitive && L_.types.count(ascii_lower(w))) return true;
    if (!L_.capital_types || w.size() < 2) return false;
    if (w[0] < 'A' || w[0] > 'Z') return false;
    // CamelCase, not an ALL_CAPS constant.
    for (char c : w)
      if (c >= 'a' && c <= 'z') return true;
    return false;
  }

public:
  // After the lexing pass: JSON strings followed by ':' are keys.
  void mark_keys() {
    if (!L_.string_keys) return;
    for (CodeRun& r : out_) {
      if (r.token != CodeToken::String) continue;
      size_t p = r.end;
      while (p < s_.size() && (s_[p] == ' ' || s_[p] == '\t')) ++p;
      if (ch(p) == ':') r.token = CodeToken::Keyword;
    }
  }
  std::vector<CodeRun> take() { return std::move(out_); }
  void lex() {
    while (i_ < s_.size()) step();
  }
};

std::string_view base_name(std::string_view path) {
  const size_t q = path.find_first_of("?#");
  if (q != std::string_view::npos) path = path.substr(0, q);
  const size_t slash = path.find_last_of("/\\");
  return slash == std::string_view::npos ? path : path.substr(slash + 1);
}

}  // namespace

std::string code_language(std::string_view name) {
  const Lang* l = find_lang(name);
  return l ? std::string(l->id) : std::string();
}

std::string source_language(std::string_view path, std::string_view head) {
  const std::string base = ascii_lower(base_name(path));
  if (base == "cmakelists.txt") return "cmake";
  if (base == "makefile" || base == "gnumakefile" || base == "kbuild")
    return "make";
  if (base == "dockerfile" || base == "containerfile" ||
      starts_with(base, "dockerfile."))
    return "dockerfile";
  if (base == "pkgbuild" || base == "apkbuild" || base == ".bashrc" ||
      base == ".bash_profile" || base == ".profile" || base == ".zshrc")
    return "shell";
  if (base == "rakefile" || base == "gemfile") return "ruby";
  if (base == "flake.lock") return "json";
  if (base == ".gitconfig" || base == ".editorconfig") return "ini";
  const size_t dot = base.rfind('.');
  if (dot != std::string::npos && dot > 0) {
    const std::string_view ext = std::string_view(base).substr(dot);
    for (const Lang& l : languages())
      for (std::string_view e : l.extensions)
        if (ext == e) return std::string(l.id);
    return {};  // another extension: not a source file
  }
  // No extension: a script by its #! line.
  if (!starts_with(head, "#!")) return {};
  std::string_view line = head.substr(2, head.find('\n') - 2);
  trim_ascii(line);
  // "/usr/bin/env -S python3 -u" → "python3"
  std::vector<std::string_view> parts;
  size_t p = 0;
  while (p < line.size()) {
    const size_t e = std::min(line.find(' ', p), line.size());
    if (e > p) parts.push_back(line.substr(p, e - p));
    p = e + 1;
  }
  for (std::string_view part : parts) {
    std::string_view prog = base_name(part);
    if (prog == "env" || starts_with(prog, "-")) continue;
    while (!prog.empty() && (ascii_digit(static_cast<unsigned char>(prog.back())) ||
                             prog.back() == '.'))
      prog.remove_suffix(1);
    if (prog == "sh" || prog == "bash" || prog == "zsh" || prog == "ksh" ||
        prog == "dash" || prog == "ash")
      return "shell";
    if (prog == "node" || prog == "nodejs" || prog == "deno" || prog == "bun")
      return "javascript";
    if (prog == "nix-shell") return "shell";
    if (prog == "python" || prog == "pypy") return "python";
    if (prog == "make") return "make";
    for (std::string_view name : {"ruby", "perl", "php", "lua"})
      if (prog == name) return code_language(name);
    return {};
  }
  return {};
}

std::vector<CodeRun> highlight_code(std::string_view lang, std::string_view text) {
  const Lang* l = find_lang(lang);
  if (!l) return {};
  Lexer lx(*l, text);
  lx.lex();
  lx.mark_keys();
  return lx.take();
}

std::vector<CodeToken> code_token_classes(std::string_view lang,
                                          std::string_view text) {
  const std::vector<CodeRun> runs = highlight_code(lang, text);
  if (runs.empty() && !find_lang(lang)) return {};
  std::vector<CodeToken> out;
  out.reserve(text.size());
  size_t r = 0;
  for (size_t i = 0; i < text.size(); ++i) {
    if ((static_cast<unsigned char>(text[i]) & 0xC0) == 0x80) continue;
    while (r < runs.size() && runs[r].end <= i) ++r;
    out.push_back(r < runs.size() && runs[r].begin <= i ? runs[r].token
                                                        : CodeToken::None);
  }
  return out;
}

Document source_code_document(std::string_view text, std::string_view lang) {
  Document doc;
  doc.meta.lines = true;
  const NodeId root = doc.create(NodeKind::Document);
  const std::string id = code_language(lang);
  // Bytes inside a comment or string that spans lines: no split there.
  const std::vector<CodeRun> runs = highlight_code(id, text);
  size_t r = 0;
  auto inside_run = [&](size_t pos) {
    while (r < runs.size() && runs[r].end <= pos) ++r;
    return r < runs.size() && runs[r].begin < pos;
  };
  size_t chunk = 0;
  auto flush = [&](size_t end) {
    if (end <= chunk) return;
    const NodeId n = doc.create(NodeKind::CodeBlock, root);
    doc.get(n).src = id;
    // Without its line end (the writer adds one), so the block shows no
    // empty last line.
    std::string_view body = text.substr(chunk, end - chunk);
    while (!body.empty() && body.back() == '\n') body.remove_suffix(1);
    InlineSpan sp;
    sp.text = std::string(body);
    doc.get(n).spans.push_back(std::move(sp));
  };
  size_t i = 0;
  while (i < text.size()) {
    size_t eol = text.find('\n', i);
    if (eol == std::string_view::npos) eol = text.size();
    // An empty line ends the block before it (the writer puts it back),
    // when there is text before and after and no comment or string runs
    // across. Further empty lines stay at the start of the next block.
    if (eol == i && eol + 1 < text.size() &&
        text.substr(chunk, i - chunk).find_first_not_of('\n') !=
            std::string_view::npos &&
        !inside_run(i)) {
      flush(i);
      chunk = i + 1;
    }
    i = eol + 1;
  }
  flush(text.size());
  if (doc.get(root).children.empty()) {
    const NodeId n = doc.create(NodeKind::CodeBlock, root);
    doc.get(n).src = id;
  }
  return doc;
}

}  // namespace xanatoo
