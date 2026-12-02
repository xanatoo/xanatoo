# Source code

Browsing and editing source files: syntax colours, semantic colours and
definitions through a language server or a ctags file; later
references, hover and diagnostics from the server.

## Layer 1 — source files are code documents (built)

A file that `source_language(path, text)` recognises does not go through
the Markdown parser. Without that, `*`, `#` and `_` in C++ or Python became
emphasis, headings and lists, and saving the file mangled it.
Recognised files:

- extensions (`.cpp`, `.rs`, `.py`, `.nix`, `.xss`, …),
- special names (`CMakeLists.txt`, `Makefile`, `Dockerfile`, `PKGBUILD`,
  `.bashrc`, `flake.lock`, …),
- extensionless files with a `#!` line (`#!/usr/bin/env python3`).

`source_code_document` puts the text into CodeBlocks with `src` = the
language id. Blocks split at empty lines, which keeps layout virtualised
and editing cheap. A split never falls inside a comment or string (a
blank line in a `/* … */` or `"""…"""` stays in one block), so each
block lexes alone exactly as the whole file would.

Saving goes through `serialize_plain_text`. It is byte-exact for files
that use `\n` line ends and end in a newline. Known losses: a file with no
final newline gets one, and one trailing empty line at the end of a file
is dropped. CRLF files are not split, so they stay one block.

## Layer 2 — highlighting (built)

`code_highlight.cpp` holds one small table-driven lexer: one `Lang` record
per language, with these fields:

- comment styles: line, block, nested;
- quotes and string prefixes;
- raw strings (C++ `R"d(…)d"`, Rust `r#"…"#`, Lua `[==[…]==]`, Nix `''…''`);
- `#` preprocessor / `#[attr]` / `@decorator` lines;
- keywords and types;
- config-file keys and sections (JSON, YAML, TOML, INI, Make).

There is no parser and no dependency. Token classes are `keyword`,
`type`, `string`, `comment`, `number` and `preprocessor`.

The supported languages are C, C++, C#, Java, Kotlin, Swift, Scala, Dart,
JavaScript, TypeScript, Go, Rust, Python, Ruby, Perl, PHP, shell, Lua,
Haskell, Lisp / Scheme / xss, Nix, CMake, Make, Dockerfile, SQL, JSON,
YAML, TOML and INI.

Classes are derived at layout time and never stored. For each CodeBlock
whose `src` names a known language, `highlight_code_glyphs` sets the
glyph colours from the sheet roles `code-keyword` … `code-preprocessor`
(`docs/STYLESHEETS.md`). Results are cached per node by a hash of the
text, so typing re-lexes only the block being edited.

Every place that knows a language feeds `src`:

- Markdown fences,
- `:::code lang=`,
- HTML `<pre>` / `<code>` classes (`language-x`, `lang-x`,
  `highlight-source-x`, pandoc `sourceCode x`, `data-lang`),
- forge file previews,
- remote `text/*` responses, by the URL's file name.

## Layer 3 — language server (definitions and semantic tokens built)

Optional. Without a server installed, layers 1 and 2 behave exactly as
they do now.

**Process.** One server per (language, project root). The project root is
the nearest ancestor holding `.git`, `compile_commands.json`,
`Cargo.toml`, `pyproject.toml`, `go.mod` or `flake.nix`. The server
command comes from `config_dir()/lsp.conf`, for example
`cpp clangd --background-index`, with built-in defaults: `clangd`,
`rust-analyzer`, `pylsp`, `gopls`, `nil`. Servers run as child processes
over JSON-RPC on stdio, read by a thread that posts results to the main
loop. This uses the same pattern as the other worker threads. The Windows
and Emscripten ports have no servers: those builds compile the client out.

**Sync.** `didOpen` when a source buffer loads, `didChange` with the full
text after each edit (debounced, at most every 300 ms), `didClose` when
the buffer goes. Positions are LSP's (line, UTF-16 column). The mapping to
(node, span, codepoint) goes through the block's first line number.
Blocks therefore carry a derived `first_line`, rebuilt whenever the block
list changes.

**What it adds**

- *Semantic tokens* (`textDocument/semanticTokens/full`) replace the
  lexer's classes per block when they arrive. They give the same six
  roles plus new ones, `code-function`, `code-variable` and
  `code-parameter`, which default to no colour. Stale tokens are dropped
  on edit until the next answer, so the lexer always gives the first
  frame.
- *Definitions as links.* Ctrl-hover (or a "Links" toggle) asks for
  `textDocument/definition` under the pointer and draws that identifier
  as a link. The link's address is `file:///…/x.cpp#line:120`. This needs
  a new `line:N` selector (PASSAGES.md), which resolves to the block
  holding line N and scrolls to that line. Following it opens the file as
  a source document. Links are never written into the document: they are
  derived like the colours.
- *References as backlinks.* `textDocument/references` for the
  identifier at the cursor fills the backlinks panel, with one entry per
  `file#line:N` and the line text as its excerpt.
- *Hover.* `textDocument/hover` text shows in the existing tooltip after
  the usual delay. It is shown as Markdown, through `parse_document`.
- *Diagnostics* (later): a gutter mark plus a tooltip, using the find
  marks' drawing.

**Cheaper alternative for links:** universal-ctags. A `tags` file in the
project root, or `ctags -R` run on demand, gives definition links for
every language ctags knows, with no running server. It cannot do
references, hover or semantic tokens. Worth doing first, as a fallback
the LSP layer can reuse: both produce `file#line:N` targets.

**Order of work**

1. `line:N` selector — built: `resolve_line` / `line_number` /
   `line_selector` (locator.hpp) count lines as `serialize_plain_text`
   writes them (each block, then one empty line), so numbers match the
   file in any editor. `x.cpp#line:120-140` scrolls to line 120 (also deep
   inside a long block) and marks the range; a bookmark in a `.txt` or
   source file stores its line, not a text quote.
2. ctags definitions — built: **F12** (Go → Definition) or **Ctrl+click**
   on a name in a local source file looks it up in the nearest `tags` /
   `.tags` file (searched upward, stopping at the `.git` directory) and
   opens `file#line:N`. ctags search patterns are re-found in the file
   (so lines that moved since `ctags -R` still work; long lines that ctags
   cut match as prefixes); numeric addresses and `line:` fields are used
   as given. With several definitions, one in the same file wins; F12 on
   a definition goes to the next. Nothing runs ctags: no tags file just
   gives a status message.
3. LSP process + sync + definitions — built. Pure protocol in `lsp.hpp`
   (framing `Reader`, the JSON sent, `parse_message`, `parse_locations`
   for Location / Location[] / LocationLink[], UTF-16 ↔ codepoint columns,
   `lsp.conf` parsing, `project_root`); the child process with a writer
   and a reader thread in `lsp_client.hpp` (Linux / macOS only); the app
   side in `app_lsp.cpp`. A server starts when a view shows a source file
   inside a project (a marked root: `.git`, `Cargo.toml`, …), or on the
   first F12 / Ctrl+click anywhere; its stderr goes to
   `cache_dir()/lsp/<server>.log`. Messages wait until `initialize` is
   answered. Then the buffer is opened (`didOpen`), edits follow as
   full-text `didChange` (300 ms debounce), and closing the buffer sends
   `didClose`. An answer arriving after the view moved on is dropped; no
   answer within 30 s, an empty answer, a missing or a crashed server all
   fall back to the ctags lookup, with the reason in the status line. A
   server that stopped is not restarted until xanatoo restarts. At exit
   each server gets `shutdown` / `exit`, then SIGTERM, then SIGKILL.
   `config_dir()/lsp.conf`, one line per language:

   ```
   # language command [args…]; "-" = no server
   cpp clangd --background-index
   python -
   ```

   Built-in commands: clangd (c, cpp), rust-analyzer, pylsp, gopls, nil,
   typescript-language-server (js, ts), lua-language-server,
   bash-language-server, haskell-language-server-wrapper. Checked under
   Xvfb with clangd, including a column after `ö` / `ß`.
4. Semantic tokens — built. `initialize` asks for full-document tokens;
   the legend's type names map to classes by `semantic_class` (types,
   classes, namespaces, concepts → `code-type`; functions and methods →
   `code-function`; variables, properties, enum members →
   `code-variable`; parameters → `code-parameter`; macros →
   `code-preprocessor`; the rest, keywords included, stay the lexer's).
   After every `didOpen` / `didChange` xanatoo asks
   `textDocument/semanticTokens/full` again; `semantic_overlays` turns the
   answer into per-block classes (`DocBuffer::code_overlays`, block found
   by its first line, `text_block_lines`), each stamped with the hash of
   the block text it was computed for. Layout lays a block's overlay over
   the lexer classes only while that hash still matches, so an edited
   block shows the lexer's colours until the next answer, never stale
   ones. A semantic class whose role has no colour leaves the lexer's.
   The new roles `code-function`, `code-variable` and `code-parameter`
   have no colour in the shipped sheets; a user sheet can set them.
   Editing a local source file makes a stored copy of it (`db:doc:…`);
   the server keeps seeing the copy as the file it came from (its
   `DocumentOrigin`), so colours and definitions keep working, and a
   definition in the same file stays in the copy. Checked under Xvfb with
   clangd.
5. References / hover.
6. Diagnostics.
