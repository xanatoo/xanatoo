// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/lsp.hpp"

#include "xanatoo/code_highlight.hpp"
#include "xanatoo/util.hpp"

#include <charconv>
#include <cmath>
#include <cstdio>
#include <filesystem>

namespace xanatoo::lsp {

std::string json_quote(std::string_view s) {
  std::string out;
  out.reserve(s.size() + 2);
  out += '"';
  for (const char ch : s) {
    const auto c = static_cast<unsigned char>(ch);
    switch (c) {
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      default:
        if (c < 0x20 || c == 0x7f) {
          char hex[8];
          std::snprintf(hex, sizeof hex, "\\u%04x", c);
          out += hex;
        } else {
          out += ch;
        }
    }
  }
  out += '"';
  return out;
}

std::string json_text(const Json& v) {
  switch (v.type) {
    case Json::Type::Null: return "null";
    case Json::Type::Bool: return v.b ? "true" : "false";
    case Json::Type::Number: {
      if (std::isfinite(v.n) && v.n == std::floor(v.n) && std::fabs(v.n) < 9e15)
        return std::to_string(static_cast<int64_t>(v.n));
      char buf[32];
      std::snprintf(buf, sizeof buf, "%.17g", v.n);
      return buf;
    }
    case Json::Type::String: return json_quote(v.s);
    case Json::Type::Array: {
      std::string out = "[";
      for (size_t i = 0; i < v.items.size(); ++i) {
        if (i) out += ',';
        out += json_text(v.items[i]);
      }
      return out + "]";
    }
    case Json::Type::Object: {
      std::string out = "{";
      for (size_t i = 0; i < v.fields.size(); ++i) {
        if (i) out += ',';
        out += json_quote(v.fields[i].first) + ":" + json_text(v.fields[i].second);
      }
      return out + "}";
    }
  }
  return "null";
}

std::string frame(std::string_view json) {
  return "Content-Length: " + std::to_string(json.size()) + "\r\n\r\n" +
         std::string(json);
}

std::optional<std::string> Reader::next() {
  if (broken) return std::nullopt;
  const size_t end = buf.find("\r\n\r\n");
  if (end == std::string::npos) {
    if (buf.size() > 4096) broken = true;  // no header is that long
    return std::nullopt;
  }
  size_t length = 0;
  bool have_length = false;
  size_t at = 0;
  while (at < end) {
    size_t eol = buf.find("\r\n", at);
    if (eol == std::string::npos || eol > end) eol = end;
    const std::string_view line(buf.data() + at, eol - at);
    if (starts_with_ci(line, "content-length:")) {
      std::string_view v = line.substr(15);
      trim_ascii(v);
      const auto r = std::from_chars(v.data(), v.data() + v.size(), length);
      have_length = r.ec == std::errc() && r.ptr == v.data() + v.size();
    }
    at = eol + 2;
  }
  if (!have_length || length > (256u << 20)) {
    broken = true;
    return std::nullopt;
  }
  const size_t body = end + 4;
  if (buf.size() - body < length) return std::nullopt;
  std::string out = buf.substr(body, length);
  buf.erase(0, body + length);
  return out;
}

std::string request(int64_t id, std::string_view method, std::string_view params) {
  return "{\"jsonrpc\":\"2.0\",\"id\":" + std::to_string(id) +
         ",\"method\":" + json_quote(method) + ",\"params\":" + std::string(params) + "}";
}

std::string notification(std::string_view method, std::string_view params) {
  return "{\"jsonrpc\":\"2.0\",\"method\":" + json_quote(method) +
         ",\"params\":" + std::string(params) + "}";
}

std::string response(std::string_view id_json, std::string_view result) {
  return "{\"jsonrpc\":\"2.0\",\"id\":" + std::string(id_json) +
         ",\"result\":" + std::string(result) + "}";
}

std::string initialize_params(int64_t pid, std::string_view root_uri,
                              std::string_view client_version) {
  std::string name = std::string(root_uri);
  const size_t slash = name.find_last_of('/');
  if (slash != std::string::npos) name.erase(0, slash + 1);
  return "{\"processId\":" + std::to_string(pid) +
         ",\"clientInfo\":{\"name\":\"xanatoo\",\"version\":" +
         json_quote(client_version) + "}" +
         ",\"rootUri\":" + json_quote(root_uri) +
         ",\"workspaceFolders\":[{\"uri\":" + json_quote(root_uri) +
         ",\"name\":" + json_quote(name) + "}]" +
         ",\"capabilities\":{"
         "\"general\":{\"positionEncodings\":[\"utf-16\"]},"
         "\"workspace\":{\"workspaceFolders\":true,\"configuration\":false},"
         "\"window\":{\"workDoneProgress\":false},"
         "\"textDocument\":{"
         "\"synchronization\":{\"dynamicRegistration\":false,\"didSave\":false},"
         "\"definition\":{\"linkSupport\":true},"
         "\"declaration\":{\"linkSupport\":true}}}}";
}

std::string did_open_params(std::string_view uri, std::string_view language_id,
                            int64_t version, std::string_view text) {
  return "{\"textDocument\":{\"uri\":" + json_quote(uri) +
         ",\"languageId\":" + json_quote(language_id) +
         ",\"version\":" + std::to_string(version) +
         ",\"text\":" + json_quote(text) + "}}";
}

std::string did_change_params(std::string_view uri, int64_t version,
                              std::string_view text) {
  return "{\"textDocument\":{\"uri\":" + json_quote(uri) +
         ",\"version\":" + std::to_string(version) +
         "},\"contentChanges\":[{\"text\":" + json_quote(text) + "}]}";
}

std::string did_close_params(std::string_view uri) {
  return "{\"textDocument\":{\"uri\":" + json_quote(uri) + "}}";
}

std::string position_params(std::string_view uri, size_t line, size_t character) {
  return "{\"textDocument\":{\"uri\":" + json_quote(uri) +
         "},\"position\":{\"line\":" + std::to_string(line) +
         ",\"character\":" + std::to_string(character) + "}}";
}

namespace {

bool read_location(const Json& v, Location& out) {
  if (v.type != Json::Type::Object) return false;
  // Location {uri, range}; LocationLink {targetUri, targetSelectionRange}.
  const Json* uri = json_get(v, "uri");
  const Json* range = json_get(v, "range");
  if (!uri) {
    uri = json_get(v, "targetUri");
    range = json_get(v, "targetSelectionRange");
    if (!range) range = json_get(v, "targetRange");
  }
  if (!uri || uri->type != Json::Type::String || !range) return false;
  const Json* start = json_get(*range, "start");
  if (!start) return false;
  const Json* line = json_get(*start, "line");
  const Json* ch = json_get(*start, "character");
  if (!line || line->type != Json::Type::Number || line->n < 0) return false;
  out.uri = uri->s;
  out.line = static_cast<size_t>(line->n);
  out.character =
      ch && ch->type == Json::Type::Number && ch->n >= 0 ? static_cast<size_t>(ch->n) : 0;
  return true;
}

}  // namespace

std::vector<Location> parse_locations(const Json* result) {
  std::vector<Location> out;
  if (!result) return out;
  Location loc;
  if (result->type == Json::Type::Array) {
    for (const Json& item : result->items)
      if (read_location(item, loc)) out.push_back(loc);
  } else if (read_location(*result, loc)) {
    out.push_back(loc);
  }
  return out;
}

std::string Message::error() const {
  const Json* e = json_get(body, "error");
  if (!e || e->type == Json::Type::Null) return {};
  std::string msg = json_string(json_get(*e, "message"));
  return msg.empty() ? "error" : msg;
}

Message parse_message(std::string_view text) {
  Message m;
  auto parsed = json_parse(text);
  if (!parsed || parsed->type != Json::Type::Object) return m;
  m.body = std::move(*parsed);
  const Json* id = json_get(m.body, "id");
  const Json* method = json_get(m.body, "method");
  const bool has_id = id && id->type != Json::Type::Null;
  if (method && method->type == Json::Type::String) {
    m.method = method->s;
    if (has_id) {
      m.kind = Message::Kind::Request;
      m.id_json = json_text(*id);
    } else {
      m.kind = Message::Kind::Notification;
    }
  } else if (has_id) {
    m.kind = Message::Kind::Response;
    m.id_json = json_text(*id);
    if (id->type == Json::Type::Number) m.id = static_cast<int64_t>(id->n);
  }
  return m;
}

size_t utf16_column(std::string_view line, size_t cp) {
  size_t units = 0, seen = 0;
  for (size_t i = 0; i < line.size() && seen < cp;) {
    const auto c = static_cast<unsigned char>(line[i]);
    const size_t len = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
    units += len == 4 ? 2 : 1;
    ++seen;
    i += len;
  }
  return units + (cp - seen);  // past the end: one unit each
}

size_t codepoint_column(std::string_view line, size_t utf16) {
  size_t units = 0, cps = 0;
  for (size_t i = 0; i < line.size() && units < utf16;) {
    const auto c = static_cast<unsigned char>(line[i]);
    const size_t len = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
    units += len == 4 ? 2 : 1;
    ++cps;
    i += len;
  }
  return cps + (utf16 > units ? utf16 - units : 0);
}

std::string language_id(std::string_view code_lang) {
  const std::string l = code_language(code_lang);
  if (l == "shell") return "shellscript";
  if (l == "make") return "makefile";
  if (l == "lisp") return "lisp";
  return l;  // the other ids are LSP's own ("cpp", "rust", "python", …)
}

std::vector<ServerConf> parse_conf(std::string_view text) {
  std::vector<ServerConf> out;
  size_t at = 0;
  while (at <= text.size()) {
    size_t eol = text.find('\n', at);
    if (eol == std::string_view::npos) eol = text.size();
    std::string_view line = text.substr(at, eol - at);
    trim_ascii(line);
    at = eol + 1;
    if (line.empty() || line.front() == '#') {
      if (eol == text.size()) break;
      continue;
    }
    std::vector<std::string> words;
    for (size_t i = 0; i < line.size();) {
      while (i < line.size() && (line[i] == ' ' || line[i] == '\t')) ++i;
      size_t e = i;
      while (e < line.size() && line[e] != ' ' && line[e] != '\t') ++e;
      if (e > i) words.emplace_back(line.substr(i, e - i));
      i = e;
    }
    if (words.size() >= 2) {
      ServerConf c;
      c.lang = code_language(words[0]);
      if (c.lang.empty()) c.lang = words[0];
      if (!(words.size() == 2 && words[1] == "-"))
        c.argv.assign(words.begin() + 1, words.end());
      out.push_back(std::move(c));
    }
    if (eol == text.size()) break;
  }
  return out;
}

std::vector<std::string> server_command(std::string_view lang,
                                        const std::vector<ServerConf>& conf) {
  const std::string l = code_language(lang);
  if (l.empty()) return {};
  for (auto it = conf.rbegin(); it != conf.rend(); ++it)
    if (it->lang == l) return it->argv;
  if (l == "c" || l == "cpp") return {"clangd"};
  if (l == "rust") return {"rust-analyzer"};
  if (l == "python") return {"pylsp"};
  if (l == "go") return {"gopls"};
  if (l == "nix") return {"nil"};
  if (l == "javascript" || l == "typescript")
    return {"typescript-language-server", "--stdio"};
  if (l == "lua") return {"lua-language-server"};
  if (l == "shell") return {"bash-language-server", "start"};
  if (l == "haskell") return {"haskell-language-server-wrapper", "--lsp"};
  return {};
}

std::string project_root(std::string_view file_path) {
  namespace fs = std::filesystem;
  std::error_code ec;
  const fs::path start = fs::path(std::string(file_path)).parent_path();
  fs::path dir = start;
  for (int depth = 0; !dir.empty() && depth < 64; ++depth) {
    for (const char* marker : {".git", "compile_commands.json", "Cargo.toml",
                               "go.mod", "pyproject.toml", "package.json",
                               "flake.nix"})
      if (fs::exists(dir / marker, ec)) return dir.string();
    const fs::path up = dir.parent_path();
    if (up == dir) break;
    dir = up;
  }
  return start.string();
}

}  // namespace xanatoo::lsp
