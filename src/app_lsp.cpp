// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

// Language servers (docs/SOURCE_CODE.md "Layer 3"): started when a view
// shows a source file of a project (or by Go to Definition anywhere), then
// kept in sync with the buffers they were shown. Their semantic tokens
// colour the code (DocBuffer::code_overlays); definitions open as
// `file#line:N`. Without a server the lexer colours and the ctags lookup
// (app_tags.cpp) answers.

#include "xanatoo/app.hpp"
#include "xanatoo/code_highlight.hpp"
#include "xanatoo/file_url.hpp"
#include "xanatoo/locator.hpp"
#include "xanatoo/lsp.hpp"
#include "xanatoo/lsp_client.hpp"
#include "xanatoo/parse.hpp"
#include "xanatoo/paths.hpp"
#include "xanatoo/revstore.hpp"
#include "xanatoo/tags.hpp"
#include "xanatoo/version.hpp"

#include <filesystem>
#include <fstream>
#include <iterator>

namespace xanatoo::app {

namespace {

namespace fs = std::filesystem;
namespace lsp = xanatoo::lsp;

constexpr uint32_t kSyncDelayMs = 300;
constexpr uint32_t kAnswerTimeoutMs = 30000;  // a cold server indexes first

uint32_t now_ms() { return xanatoo::sdl::ticks(); }
uint32_t since(uint64_t t) { return now_ms() - static_cast<uint32_t>(t); }

void load_conf(App& app) {
  if (app.lsp.conf_loaded) return;
  app.lsp.conf_loaded = true;
  const std::string dir = config_dir();
  if (dir.empty()) return;
  std::ifstream in(dir + "/lsp.conf", std::ios::binary);
  if (!in) return;
  const std::string text((std::istreambuf_iterator<char>(in)),
                         std::istreambuf_iterator<char>());
  app.lsp.conf = lsp::parse_conf(text);
}

void send_now(LspServer& s, std::string body) {
  if (s.proc) lsp::send(*s.proc, std::move(body));
}

// Held back until the server answered `initialize`.
void send(LspServer& s, std::string body) {
  if (s.ready) send_now(s, std::move(body));
  else s.waiting.push_back(std::move(body));
}

bool valid_pane(int pi) { return pi >= 0 && pi < kMaxViews; }

// The local file `b` shows: its content file, or for a stored copy (the
// first edit of a local file makes one, app_drafts.cpp) the file it was
// imported from; the server then sees the copy as that file's unsaved
// text. Absolute; "" when there is none. Touches the file system.
std::string local_file_of(const DocBuffer& b) {
  std::error_code ec;
  std::string file = content_file(b);
  if (is_stored_document_ref(b.path)) {
    file.clear();
    if (const auto origin = find_document_origin(std::string_view(b.path).substr(3)))
      if (origin->source.starts_with("file:")) file = origin->source.substr(5);
  }
  if (file.empty() || !fs::is_regular_file(file, ec)) return {};
  const fs::path abs = fs::weakly_canonical(fs::absolute(file, ec), ec);
  return ec ? file : abs.string();
}

// The local source file view `pi` shows, and its language.
struct Source {
  std::string content;  // content_file() as is (sync compares this)
  std::string file;     // absolute
  std::string lang;
};

Source source_of(App& app, int pi) {
  if (!valid_pane(pi)) return {};
  Pane& p = app.panes[pi];
  const DocBuffer* b = find_buf(app, p.buf);
  if (!b || &doc_of(app, p) != &b->doc) return {};
  const std::string file = local_file_of(*b);
  if (file.empty()) return {};
  Source src;
  src.lang = xanatoo::source_language(file);
  if (src.lang.empty())  // an extensionless script: its #! line
    src.lang = xanatoo::source_language(
        file, xanatoo::serialize_plain_text(b->doc).substr(0, 256));
  if (src.lang.empty() || lsp::language_id(src.lang).empty()) return {};
  src.content = content_file(*b);
  src.file = file;
  return src;
}

std::string key_of(const std::vector<std::string>& argv, const std::string& root) {
  std::string key;
  for (const auto& a : argv) key += a + " ";
  return key + "\n" + root;
}

// The running server for `src`, started when needed; null when there is
// none (not configured, not installed, failed before). `shown`: only
// because a view shows the file, so not for a file outside any project
// (a server per loose directory is too many).
LspServer* server_for(App& app, const Source& src, bool shown = false) {
  if (!lsp::supported()) return nullptr;
  load_conf(app);
  const auto argv = lsp::server_command(src.lang, app.lsp.conf);
  if (argv.empty()) return nullptr;
  bool marked = false;
  const std::string root = lsp::project_root(src.file, &marked);
  const std::string key = key_of(argv, root);
  for (LspServer& s : app.lsp.servers)
    if (s.key == key) return s.dead ? nullptr : &s;
  if (shown && !marked) return nullptr;
  LspServer s;
  s.key = key;
  s.root = root;
  s.name = fs::path(argv[0]).filename().string();
  std::string log;
  const std::string cache = cache_dir();
  if (!cache.empty() && ensure_dir(cache + "/lsp")) log = cache + "/lsp/" + s.name + ".log";
  std::string err;
  s.proc = lsp::spawn_server(argv, root, log, &err);
  if (!s.proc) {
    s.dead = true;
    s.error = err;
    app.lsp.servers.push_back(std::move(s));
    return nullptr;
  }
  s.init_id = s.next_id++;
  send_now(s, lsp::request(s.init_id, "initialize",
                           lsp::initialize_params(lsp::client_pid(),
                                                  xanatoo::file_url(root),
                                                  version_string())));
  app.lsp.servers.push_back(std::move(s));
  return &app.lsp.servers.back();
}

void send_change(LspServer& s, LspDoc& d, const DocBuffer& b) {
  ++d.version;
  d.sent_gen = b.doc_gen;
  d.changed_ms = 0;
  send(s, lsp::notification("textDocument/didChange",
                            lsp::did_change_params(d.uri, d.version,
                                                   xanatoo::serialize_plain_text(b.doc))));
}

// didOpen once per file; later the buffer's current text.
LspDoc& open_doc(LspServer& s, const DocBuffer& b, const Source& src) {
  const std::string uri = xanatoo::file_url(src.file);
  for (LspDoc& d : s.docs)
    if (d.uri == uri) {
      d.content = src.content;
      if (d.buf != b.id || d.sent_gen != b.doc_gen) {
        d.buf = b.id;
        send_change(s, d, b);
      }
      return d;
    }
  LspDoc d;
  d.buf = b.id;
  d.content = src.content;
  d.file = src.file;
  d.uri = uri;
  d.sent_gen = b.doc_gen;
  send(s, lsp::notification("textDocument/didOpen",
                            lsp::did_open_params(uri, lsp::language_id(src.lang), d.version,
                                                 xanatoo::serialize_plain_text(b.doc))));
  s.docs.push_back(std::move(d));
  return s.docs.back();
}

size_t codepoints(std::string_view s) {
  size_t n = 0;
  for (const char c : s) n += (static_cast<unsigned char>(c) & 0xC0) != 0x80;
  return n;
}

// LSP's (0-based line, UTF-16 column) of `at`.
bool caret_position(const xanatoo::Document& d, const xanatoo::Caret& at,
                    size_t& line0, size_t& col16) {
  if (at.node == xanatoo::INVALID_NODE || at.node >= d.next_id) return false;
  const size_t line = xanatoo::line_number(d, at);
  if (line == 0) return false;
  const xanatoo::Node& n = d.get(at.node);
  if (at.span_index >= n.spans.size()) return false;
  std::string text;
  size_t byte = 0;
  for (size_t i = 0; i < n.spans.size(); ++i) {
    if (i == at.span_index) {
      const std::string& t = n.spans[i].text;
      size_t b = 0;
      for (size_t seen = 0; b < t.size(); ++b) {
        if ((static_cast<unsigned char>(t[b]) & 0xC0) == 0x80) continue;
        if (seen++ == at.char_index) break;
      }
      byte = text.size() + b;
    }
    text += n.spans[i].text;
  }
  const size_t start = byte == 0 ? 0 : text.rfind('\n', byte - 1);
  const size_t from = start == std::string::npos || byte == 0 ? 0 : start + 1;
  size_t eol = text.find('\n', from);
  if (eol == std::string::npos) eol = text.size();
  const std::string_view line_text(text.data() + from, eol - from);
  line0 = line - 1;
  col16 = lsp::utf16_column(line_text, codepoints(text.substr(from, byte - from)));
  return true;
}

void on_definition(App& app, LspServer& s, const LspPending& q, const lsp::Message& m) {
  if (!valid_pane(q.pane)) return;
  Pane& p = app.panes[q.pane];
  const DocBuffer* b = find_buf(app, q.buf);
  if (p.buf != q.buf || !b || b->doc_gen != q.doc_gen) return;  // moved on
  const std::string error = m.error();
  struct Target {
    std::string file;
    size_t line;
  };
  std::vector<Target> targets;
  if (error.empty())
    for (const auto& loc : lsp::parse_locations(m.result())) {
      std::string path = xanatoo::file_url_path(loc.uri);
      if (path.empty()) continue;
      std::error_code ec;
      const fs::path canon = fs::weakly_canonical(path, ec);
      targets.push_back({ec ? path : canon.string(), loc.line + 1});
    }
  if (targets.empty()) {
    ctags_definition(app, q.pane, q.at,
                     s.name + (error.empty() ? " found none" : ": " + error));
    return;
  }
  // Asked on a definition: the next one, if there is another.
  size_t pick = 0;
  for (size_t i = 0; i < targets.size(); ++i)
    if (targets[i].line == q.line && targets[i].file == q.file) {
      if (targets.size() == 1) {
        flash_status(app, "This is the definition (" + s.name + ")");
        return;
      }
      pick = (i + 1) % targets.size();
      break;
    }
  const Target& t = targets[pick];
  // In a stored copy of the file, its own lines are the copy's.
  const std::string& here = content_file(*b);
  const std::string base = t.file == q.file && here != t.file ? b->path : t.file;
  if (!navigate_pane(app, q.pane, base + "#line:" + std::to_string(t.line))) return;
  std::string msg = fs::path(t.file).filename().string() + ":" + std::to_string(t.line) +
                    " (" + s.name + ")";
  if (targets.size() > 1)
    msg += ", " + std::to_string(pick + 1) + " of " + std::to_string(targets.size());
  flash_status(app, msg);
}

void on_tokens(App& app, const LspServer& s, const LspPending& q, const lsp::Message& m) {
  DocBuffer* b = find_buf(app, q.buf);
  if (!b || b->doc_gen != q.doc_gen || !m.error().empty()) return;  // a newer ask follows
  b->code_overlays =
      lsp::semantic_overlays(b->doc, lsp::parse_semantic_tokens(m.result()), s.legend);
  app.needs_layout = true;
}

// The server asked something: a plain answer keeps it going.
void answer_request(LspServer& s, const lsp::Message& m) {
  std::string result = "null";
  if (m.method == "workspace/configuration") {
    const Json* items = m.params() ? json_get(*m.params(), "items") : nullptr;
    result = "[";
    const size_t n = items && items->type == Json::Type::Array ? items->items.size() : 0;
    for (size_t i = 0; i < n; ++i) result += i ? ",null" : "null";
    result += "]";
  } else if (m.method == "workspace/workspaceFolders") {
    result = "[{\"uri\":" + lsp::json_quote(xanatoo::file_url(s.root)) + ",\"name\":" +
             lsp::json_quote(fs::path(s.root).filename().string()) + "}]";
  }
  send_now(s, lsp::response(m.id_json, result));
}

void handle(App& app, LspServer& s, const lsp::Message& m) {
  using K = lsp::Message::Kind;
  if (m.kind == K::Request) {
    answer_request(s, m);
    return;
  }
  if (m.kind == K::Notification) {
    if (m.method == "window/showMessage" && m.params()) {
      const Json* type = json_get(*m.params(), "type");
      if (type && type->type == Json::Type::Number && type->n <= 1)  // errors only
        flash_status(app, s.name + ": " + json_string(json_get(*m.params(), "message")));
    }
    return;
  }
  if (m.kind != K::Response) return;
  if (m.id == s.init_id) {
    const std::string error = m.error();
    if (!error.empty()) {
      s.dead = true;
      s.error = error;
      flash_status(app, s.name + " did not start: " + error);
      return;
    }
    s.ready = true;
    s.legend = lsp::semantic_legend(m.result());
    send_now(s, lsp::notification("initialized", "{}"));
    for (std::string& w : s.waiting) send_now(s, std::move(w));
    s.waiting.clear();
    return;
  }
  for (size_t i = 0; i < s.pending.size(); ++i)
    if (s.pending[i].id == m.id) {
      const LspPending q = s.pending[i];
      s.pending.erase(s.pending.begin() + static_cast<std::ptrdiff_t>(i));
      if (q.kind == LspPending::Kind::Tokens) on_tokens(app, s, q, m);
      else on_definition(app, s, q, m);
      return;
    }
}

}  // namespace

std::string lsp_server_name(App& app, int pi) {
  const Source src = source_of(app, pi);
  if (src.file.empty()) return {};
  load_conf(app);
  const auto argv = lsp::server_command(src.lang, app.lsp.conf);
  return argv.empty() ? std::string() : fs::path(argv[0]).filename().string();
}

bool lsp_definition(App& app, int pi, const xanatoo::Caret& at) {
  const Source src = source_of(app, pi);
  if (src.file.empty()) return false;
  LspServer* s = server_for(app, src);
  if (!s) return false;
  DocBuffer* b = find_buf(app, app.panes[pi].buf);
  size_t line0 = 0, col = 0;
  if (!b || !caret_position(b->doc, at, line0, col)) return false;
  LspDoc& d = open_doc(*s, *b, src);
  if (d.sent_gen != b->doc_gen) send_change(*s, d, *b);
  LspPending q;
  q.id = s->next_id++;
  q.pane = pi;
  q.buf = b->id;
  q.doc_gen = b->doc_gen;
  q.at = at;
  q.file = src.file;
  q.line = line0 + 1;
  q.sent_ms = now_ms();
  send(*s, lsp::request(q.id, "textDocument/definition",
                        lsp::position_params(d.uri, line0, col)));
  s->pending.push_back(q);
  flash_status(app, (s->ready ? "Asking " : "Starting ") + s->name + " …");
  return true;
}

bool go_to_definition(App& app, int pi, const xanatoo::Caret& at) {
  if (!valid_pane(pi)) return false;
  xanatoo::Document& d = doc_of(app, app.panes[pi]);
  if (at.node == xanatoo::INVALID_NODE || at.node >= d.next_id) return false;
  const xanatoo::Node& n = d.get(at.node);
  if (at.span_index >= n.spans.size() ||
      xanatoo::identifier_at(n.spans[at.span_index].text, at.char_index, n.src).empty()) {
    flash_status(app, "No name at the caret");
    return false;
  }
  if (lsp_definition(app, pi, at)) return true;
  // Why no server answered, for the ctags message.
  std::string hint;
  const std::string name = lsp_server_name(app, pi);
  if (!name.empty() && lsp::supported()) {
    hint = "or install " + name;
    for (const LspServer& s : app.lsp.servers)
      if (s.dead && s.name == name && lsp::find_program(name) != "")
        hint = name + " failed: " + s.error;
  }
  return ctags_definition(app, pi, at, hint);
}

namespace {

// Views showing a source file of a project open it with its server (the
// file checks run only when what a view shows changes).
void open_shown(App& app) {
  if (!lsp::supported()) return;
  for (const int pi : live_views(app)) {
    if (!valid_pane(pi)) continue;
    const DocBuffer* b = find_buf(app, app.panes[pi].buf);
    LspState::Seen& seen = app.lsp.seen[pi];
    const std::string& content = b ? content_file(*b) : std::string();
    if (!b || (seen.buf == b->id && seen.content == content)) continue;
    seen.buf = b->id;
    seen.content = content;
    const Source src = source_of(app, pi);
    if (src.file.empty()) continue;
    if (LspServer* s = server_for(app, src, true)) open_doc(*s, *b, src);
  }
}

bool tokens_pending(const LspServer& s, BufferId buf) {
  for (const LspPending& q : s.pending)
    if (q.kind == LspPending::Kind::Tokens && q.buf == buf) return true;
  return false;
}

}  // namespace

void poll_lsp(App& app) {
  open_shown(app);
  for (LspServer& s : app.lsp.servers) {
    if (s.dead || !s.proc) continue;
    for (const std::string& body : lsp::receive(*s.proc)) {
      handle(app, s, lsp::parse_message(body));
      if (s.dead) break;
    }
    std::string why;
    if (!s.dead && !lsp::running(*s.proc, &why)) {
      s.dead = true;
      s.error = why;
      flash_status(app, s.name + " stopped: " + why);
    }
    if (s.dead) {
      s.pending.clear();
      s.docs.clear();
      s.proc.reset();
      continue;
    }
    for (size_t i = 0; i < s.pending.size();) {
      if (since(s.pending[i].sent_ms) > kAnswerTimeoutMs) {
        if (s.pending[i].kind == LspPending::Kind::Definition)
          flash_status(app, "No answer from " + s.name);
        s.pending.erase(s.pending.begin() + static_cast<std::ptrdiff_t>(i));
      } else {
        ++i;
      }
    }
    // Edits reach the server at most every kSyncDelayMs; a closed buffer
    // (or one now showing another file) closes the document.
    for (size_t i = 0; i < s.docs.size();) {
      LspDoc& d = s.docs[i];
      const DocBuffer* b = find_buf(app, d.buf);
      // A first edit turns the file into a stored copy of it: still the
      // same file for the server.
      if (b && content_file(*b) != d.content && local_file_of(*b) == d.file)
        d.content = content_file(*b);
      if (!b || content_file(*b) != d.content) {
        if (DocBuffer* shown = find_buf(app, d.buf)) shown->code_overlays.clear();
        send(s, lsp::notification("textDocument/didClose", lsp::did_close_params(d.uri)));
        s.docs.erase(s.docs.begin() + static_cast<std::ptrdiff_t>(i));
        continue;
      }
      if (b->doc_gen != d.sent_gen) {
        if (d.changed_ms == 0) d.changed_ms = now_ms() | 1;
        else if (since(d.changed_ms) >= kSyncDelayMs) send_change(s, d, *b);
      }
      // Fresh tokens for each new version the server has.
      if (s.ready && !s.legend.empty() && d.sent_gen == b->doc_gen &&
          d.tokens_version != d.version && !tokens_pending(s, d.buf)) {
        LspPending q;
        q.kind = LspPending::Kind::Tokens;
        q.id = s.next_id++;
        q.buf = d.buf;
        q.doc_gen = b->doc_gen;
        q.sent_ms = now_ms();
        d.tokens_version = d.version;
        send_now(s, lsp::request(q.id, "textDocument/semanticTokens/full",
                                 lsp::semantic_tokens_params(d.uri)));
        s.pending.push_back(q);
      }
      ++i;
    }
  }
}

}  // namespace xanatoo::app
