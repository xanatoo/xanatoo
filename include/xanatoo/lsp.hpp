// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

// Language Server Protocol, the pure part (docs/SOURCE_CODE.md "Layer 3"):
// message framing, the JSON xanatoo sends, reading the answers, position
// conversion and the server table. The processes are lsp_client.hpp.

#include "xanatoo/code_highlight.hpp"
#include "xanatoo/json_dom.hpp"
#include "xanatoo/types.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace xanatoo::lsp {

// `s` as a JSON string literal, quotes included.
std::string json_quote(std::string_view s);
// A Json value written back as JSON text (ids, echoed values).
std::string json_text(const Json& v);

// `Content-Length: N\r\n\r\n` + body.
std::string frame(std::string_view json);

// Splits a byte stream into message bodies. `broken` after a header it
// cannot read; the stream is useless then.
struct Reader {
  std::string buf;
  bool broken = false;
  void feed(std::string_view bytes) { buf.append(bytes); }
  std::optional<std::string> next();
};

std::string request(int64_t id, std::string_view method, std::string_view params);
std::string notification(std::string_view method, std::string_view params);
// Answers a server's request; `id_json` from json_text(id), `result` JSON.
std::string response(std::string_view id_json, std::string_view result);

std::string initialize_params(int64_t pid, std::string_view root_uri,
                              std::string_view client_version);
std::string did_open_params(std::string_view uri, std::string_view language_id,
                            int64_t version, std::string_view text);
std::string did_change_params(std::string_view uri, int64_t version,
                              std::string_view text);
std::string did_close_params(std::string_view uri);
// textDocument/definition and friends: 0-based line, UTF-16 column.
std::string position_params(std::string_view uri, size_t line, size_t character);

struct Location {
  std::string uri;
  size_t line = 0;       // 0-based
  size_t character = 0;  // UTF-16
};
// A definition answer: null, a Location, Location[] or LocationLink[].
std::vector<Location> parse_locations(const Json* result);

// One incoming message, sorted out.
struct Message {
  enum class Kind { Response, Request, Notification, Invalid };
  Kind kind = Kind::Invalid;
  std::string id_json;     // Response / Request
  int64_t id = -1;         // numeric id of a Response (ours are numbers)
  std::string method;      // Request / Notification
  Json body;               // the whole message
  const Json* result() const { return json_get(body, "result"); }
  const Json* params() const { return json_get(body, "params"); }
  // The error message of a failed Response; "" when it succeeded.
  std::string error() const;
};
Message parse_message(std::string_view text);

// Codepoint column `cp` of `line` (UTF-8) as LSP's UTF-16 column, and back.
size_t utf16_column(std::string_view line, size_t cp);
size_t codepoint_column(std::string_view line, size_t utf16);

// LSP's languageId for a code_language() id; "" when it has none.
std::string language_id(std::string_view code_lang);

// One line of `config_dir()/lsp.conf`: `<language> <command> [args…]`, or
// `<language> -` to use no server for it. `#` starts a comment line.
struct ServerConf {
  std::string lang;               // a code_language() id
  std::vector<std::string> argv;  // empty = none for this language
};
std::vector<ServerConf> parse_conf(std::string_view text);

// The command for language `lang`: the config's line, else the built-in
// default (clangd, rust-analyzer, pylsp, gopls, nil, …); empty = none.
std::vector<std::string> server_command(std::string_view lang,
                                        const std::vector<ServerConf>& conf);

// The project a file belongs to: the nearest ancestor holding `.git`,
// `compile_commands.json`, `Cargo.toml`, `go.mod`, `pyproject.toml`,
// `package.json` or `flake.nix`, else the file's own directory (then
// `*marked` is false). Touches the file system.
std::string project_root(std::string_view file_path, bool* marked = nullptr);

// Semantic tokens (textDocument/semanticTokens/full).
std::string semantic_tokens_params(std::string_view uri);
// The class of a semantic token type name ("function", "class", …); None
// for the ones the lexer knows better or xanatoo does not colour.
CodeToken semantic_class(std::string_view type);
// The class of each token type index the server announced in its
// `initialize` result (capabilities.semanticTokensProvider.legend); empty
// when it offers no full-document tokens.
std::vector<CodeToken> semantic_legend(const Json* init_result);
struct SemanticToken {
  size_t line = 0;    // 0-based
  size_t start = 0;   // UTF-16
  size_t length = 0;  // UTF-16
  uint32_t type = 0;  // legend index
};
// The answer's `data`, made absolute.
std::vector<SemanticToken> parse_semantic_tokens(const Json* result);
// The tokens on the code blocks of `doc` (a source document: lines as
// serialize_plain_text writes them), by `legend` class.
CodeOverlays semantic_overlays(const Document& doc,
                               const std::vector<SemanticToken>& tokens,
                               const std::vector<CodeToken>& legend);

}  // namespace xanatoo::lsp
