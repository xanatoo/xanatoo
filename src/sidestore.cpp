// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/sidestore.hpp"
#include "xanatoo/paths.hpp"
#include "xanatoo/util.hpp"

#ifndef XANATOO_SQLITE
#define XANATOO_SQLITE 1
#endif
#if XANATOO_SQLITE
#include "xanatoo/sqlite_db.hpp"
#endif

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>

namespace xanatoo {
namespace {

#if XANATOO_SQLITE
// Reading never creates the store; writing creates its directory.
sqlite3* open_db(bool write) {
  std::string path = sidestore_path();
  if (path.empty()) return nullptr;
  if (write && !ensure_dir(state_dir())) return nullptr;
  // Step 0 is the schema from before versioning (all IF NOT EXISTS).
  static const sqlite::Migrations kSteps = {
      "CREATE TABLE IF NOT EXISTS section_fold ("
      "  doc_key TEXT NOT NULL,"
      "  section_key TEXT NOT NULL,"
      "  folded INTEGER NOT NULL DEFAULT 1,"
      "  PRIMARY KEY (doc_key, section_key)"
      ");"
      "CREATE TABLE IF NOT EXISTS annotation_layer_visibility ("
      "  layer_id TEXT PRIMARY KEY, hidden INTEGER NOT NULL);",
      // Reading trail (reading.hpp, docs/READING.md): per document (the
      // page address) and content-keyed unit; seconds kept as milliseconds.
      "CREATE TABLE reading ("
      "  doc_key TEXT NOT NULL, unit INTEGER NOT NULL,"
      "  cost_ms INTEGER NOT NULL, credit_ms INTEGER NOT NULL,"
      "  seen INTEGER NOT NULL DEFAULT 0, flags INTEGER NOT NULL DEFAULT 0,"
      "  first_time INTEGER NOT NULL, last_time INTEGER NOT NULL,"
      "  PRIMARY KEY (doc_key, unit)) WITHOUT ROWID;"
      "CREATE TABLE reading_docs ("
      "  doc_key TEXT PRIMARY KEY, title TEXT NOT NULL DEFAULT '',"
      "  last_time INTEGER NOT NULL);",
      // Read and total cost of the page as last seen, for "62 % read".
      "ALTER TABLE reading_docs ADD COLUMN read_ms INTEGER NOT NULL DEFAULT 0;"
      "ALTER TABLE reading_docs ADD COLUMN total_ms INTEGER NOT NULL DEFAULT 0;"
      // When a unit first counted as read: the Continue Reading frontier.
      "ALTER TABLE reading ADD COLUMN done_time INTEGER NOT NULL DEFAULT 0;"
      "UPDATE reading SET done_time = last_time "
      "  WHERE credit_ms * 5 >= cost_ms * 4 AND cost_ms > 0;"
      // The unit at the top of the last resting view (Continue Reading).
      "ALTER TABLE reading_docs ADD COLUMN position INTEGER NOT NULL DEFAULT 0;",
      // Audio / video: the play position to resume at.
      "ALTER TABLE reading_docs ADD COLUMN media_ms INTEGER NOT NULL DEFAULT 0;",
      // The reader's learned pace: decayed sums of attention (ms) and what
      // it read (characters or pages, × 1000).
      "CREATE TABLE reading_pace ("
      "  kind TEXT PRIMARY KEY, spent_ms INTEGER NOT NULL,"
      "  amount_milli INTEGER NOT NULL);",
  };
  sqlite::OpenOptions opt;
  opt.mode = write ? sqlite::OpenMode::Create
           : no_save() ? sqlite::OpenMode::ReadOnly
                       : sqlite::OpenMode::ReadWrite;
  return sqlite::open_store(path, kSteps, opt);
}
#endif

std::string child_index_path(const Document& doc, NodeId section) {
  std::vector<int> indices;
  NodeId cur = section;
  while (cur != INVALID_NODE) {
    const Node& n = doc.get(cur);
    if (n.parent == INVALID_NODE) break;
    const Node& p = doc.get(n.parent);
    int idx = -1;
    for (size_t i = 0; i < p.children.size(); ++i) {
      if (p.children[i] == cur) {
        idx = static_cast<int>(i);
        break;
      }
    }
    if (idx < 0) break;
    indices.push_back(idx);
    cur = n.parent;
    if (n.parent == doc.root) break;
  }
  std::string out = "path:";
  for (size_t i = indices.size(); i > 0; --i) {
    if (out.size() > 5) out.push_back('.');
    out += std::to_string(indices[i - 1]);
  }
  return out;
}

}  // namespace

std::string sidestore_path() {
  std::string dir = state_dir();
  if (dir.empty()) return {};
  return dir + "/sidestore.sqlite";
}

std::string section_stable_key(const Document& doc, NodeId section) {
  if (section == INVALID_NODE) return {};
  const Node& n = doc.get(section);
  if (!n.label.empty()) return std::string("label:") + n.label;
  // Prefer first header label or path
  for (NodeId c : n.children) {
    const Node& ch = doc.get(c);
    if (ch.kind == NodeKind::Header || ch.kind == NodeKind::Heading) {
      if (!ch.label.empty()) return std::string("label:") + ch.label;
      break;
    }
  }
  return child_index_path(doc, section);
}

#if XANATOO_SQLITE
void load_section_folds(std::string_view doc_key,
                        std::unordered_set<std::string>& folded_keys) {
  folded_keys.clear();
  if (doc_key.empty()) return;
  sqlite::Db db(open_db(false));
  if (!db) return;
  sqlite::Stmt st(db, "SELECT section_key FROM section_fold "
                      "WHERE doc_key = ? AND folded = 1;", {doc_key});
  while (st.row()) folded_keys.insert(st.text(0));
}

void save_section_fold(std::string_view doc_key, std::string_view section_key,
                       bool folded) {
  if (doc_key.empty() || section_key.empty() || no_save()) return;
  sqlite::Db db(open_db(true));
  if (!db) return;
  sqlite::Stmt st(db, folded
      ? "INSERT INTO section_fold(doc_key, section_key, folded) VALUES(?,?,1) "
        "ON CONFLICT(doc_key, section_key) DO UPDATE SET folded = 1;"
      : "DELETE FROM section_fold WHERE doc_key = ? AND section_key = ?;",
      {doc_key, section_key});
  st.run();
}

void load_hidden_annotation_layers(std::unordered_set<std::string>& hidden) {
  hidden.clear();
  sqlite::Db db(open_db(false));
  if (!db) return;
  sqlite::Stmt st(db,
      "SELECT layer_id FROM annotation_layer_visibility WHERE hidden = 1;");
  while (st.row()) hidden.insert(st.text(0));
}

void save_annotation_layer_visibility(std::string_view layer_id, bool visible) {
  if (layer_id.empty() || no_save()) return;
  sqlite::Db db(open_db(true));
  if (!db) return;
  sqlite::Stmt st(db, visible
      ? "DELETE FROM annotation_layer_visibility WHERE layer_id = ?;"
      : "INSERT INTO annotation_layer_visibility(layer_id,hidden) VALUES(?,1) "
        "ON CONFLICT(layer_id) DO UPDATE SET hidden=1;",
      {layer_id});
  st.run();
}

namespace {
int64_t to_ms(float seconds) {
  return static_cast<int64_t>(std::lround(std::max(0.f, seconds) * 1000.f));
}
}  // namespace

ReadingTrail load_reading_trail(std::string_view doc_key) {
  ReadingTrail trail;
  if (doc_key.empty()) return trail;
  sqlite::Db db(open_db(false));
  if (!db) return trail;
  sqlite::Stmt st(db, "SELECT unit, cost_ms, credit_ms, seen, flags, "
                      "first_time, last_time, done_time FROM reading "
                      "WHERE doc_key = ?;",
                  {doc_key});
  while (st.row()) {
    ReadingEntry e;
    e.cost = static_cast<float>(st.int64(1)) / 1000.f;
    e.credit = static_cast<float>(st.int64(2)) / 1000.f;
    e.seen = static_cast<uint16_t>(st.int64(3));
    e.flags = static_cast<uint8_t>(st.int64(4));
    e.first_time = st.int64(5);
    e.last_time = st.int64(6);
    e.done_time = st.int64(7);
    trail.emplace(static_cast<uint64_t>(st.int64(0)), e);
  }
  return trail;
}

bool save_reading_trail(std::string_view doc_key, const ReadingDocInfo& info,
                        ReadingTrail& trail, int64_t now_ms) {
  if (doc_key.empty() || no_save()) return false;
  // A new play position is written even without new credit (a seek while
  // paused).
  bool any = info.media_pos >= 0.0;
  for (const auto& [unit, e] : trail)
    if (e.pending_credit > 0.f || e.pending_seen) any = true;
  if (!any) return true;
  sqlite::Db db(open_db(true));
  if (!db) return false;
  sqlite::Tx tx(db);
  if (!tx.ok()) return false;
  // Deltas: several processes reading the same document add up.
  sqlite::Stmt st(db,
      "INSERT INTO reading(doc_key, unit, cost_ms, credit_ms, seen, flags, "
      "first_time, last_time, done_time) VALUES(?,?,?,?,?,?,?,?,?) "
      "ON CONFLICT(doc_key, unit) DO UPDATE SET "
      "cost_ms = excluded.cost_ms, "
      "credit_ms = min(credit_ms + excluded.credit_ms, 2 * excluded.cost_ms), "
      "seen = seen | excluded.seen, flags = flags | excluded.flags, "
      "last_time = max(last_time, excluded.last_time), "
      "done_time = CASE WHEN done_time = 0 THEN excluded.done_time "
      "  WHEN excluded.done_time = 0 THEN done_time "
      "  ELSE min(done_time, excluded.done_time) END;");
  for (auto& [unit, e] : trail) {
    if (e.pending_credit <= 0.f && !e.pending_seen) continue;
    st.reset();
    st.bind(1, doc_key)
        .bind(2, static_cast<int64_t>(unit))
        .bind(3, to_ms(e.cost))
        .bind(4, to_ms(e.pending_credit))
        .bind(5, static_cast<int64_t>(e.seen))
        .bind(6, static_cast<int64_t>(e.flags))
        .bind(7, e.first_time ? e.first_time : now_ms)
        .bind(8, e.last_time ? e.last_time : now_ms)
        .bind(9, e.done_time);
    if (!st.run()) return false;
  }
  // A negative total keeps the stored progress (not known this time), a
  // zero position the stored position.
  const bool progress = info.total_cost >= 0.f;
  sqlite::Stmt doc(db,
      "INSERT INTO reading_docs(doc_key, title, last_time, read_ms, total_ms, "
      "position, media_ms) VALUES(?,?,?,?,?,?,?) "
      "ON CONFLICT(doc_key) DO UPDATE SET last_time = excluded.last_time, "
      "title = CASE WHEN excluded.title = '' THEN title ELSE excluded.title END, "
      "read_ms = CASE WHEN ? THEN excluded.read_ms ELSE read_ms END, "
      "total_ms = CASE WHEN ? THEN excluded.total_ms ELSE total_ms END, "
      "position = CASE WHEN excluded.position = 0 THEN position "
      "  ELSE excluded.position END, "
      "media_ms = CASE WHEN ? THEN excluded.media_ms ELSE media_ms END;");
  doc.bind(1, doc_key)
      .bind(2, info.title)
      .bind(3, now_ms)
      .bind(4, progress ? to_ms(info.read_cost) : int64_t{0})
      .bind(5, progress ? to_ms(info.total_cost) : int64_t{0})
      .bind(6, static_cast<int64_t>(info.position))
      .bind(7, info.media_pos >= 0.0 ? static_cast<int64_t>(std::llround(info.media_pos * 1000.0))
                                     : int64_t{0})
      .bind(8, int64_t{progress ? 1 : 0})
      .bind(9, int64_t{progress ? 1 : 0})
      .bind(10, int64_t{info.media_pos >= 0.0 ? 1 : 0});
  if (!doc.run() || !tx.commit()) return false;
  for (auto& [unit, e] : trail) {
    e.pending_credit = 0.f;
    e.pending_seen = 0;
  }
  return true;
}

std::optional<ReadingDocInfo> load_reading_doc(std::string_view doc_key) {
  if (doc_key.empty()) return std::nullopt;
  sqlite::Db db(open_db(false));
  if (!db) return std::nullopt;
  sqlite::Stmt st(db, "SELECT title, read_ms, total_ms, position, media_ms "
                      "FROM reading_docs WHERE doc_key = ?;",
                  {doc_key});
  if (!st.row()) return std::nullopt;
  ReadingDocInfo info;
  info.title = st.text(0);
  if (st.int64(2) > 0) {
    info.read_cost = static_cast<float>(st.int64(1)) / 1000.f;
    info.total_cost = static_cast<float>(st.int64(2)) / 1000.f;
  }
  info.position = static_cast<uint64_t>(st.int64(3));
  info.media_pos = static_cast<double>(st.int64(4)) / 1000.0;
  return info;
}

void clear_reading_trail(std::string_view doc_key) {
  if (no_save()) return;
  sqlite::Db db(open_db(false));
  if (!db) return;
  sqlite::Tx tx(db);
  if (!tx.ok()) return;
  if (doc_key.empty()) {
    sqlite::Stmt(db, "DELETE FROM reading;").run();
    sqlite::Stmt(db, "DELETE FROM reading_docs;").run();
  } else {
    sqlite::Stmt(db, "DELETE FROM reading WHERE doc_key = ?;", {doc_key}).run();
    sqlite::Stmt(db, "DELETE FROM reading_docs WHERE doc_key = ?;", {doc_key})
        .run();
  }
  tx.commit();
}

void forget_reading_units(std::string_view doc_key, std::span<const uint64_t> units,
                          float read_cost) {
  if (no_save() || doc_key.empty() || units.empty()) return;
  sqlite::Db db(open_db(false));
  if (!db) return;
  sqlite::Tx tx(db);
  if (!tx.ok()) return;
  sqlite::Stmt st(db, "DELETE FROM reading WHERE doc_key = ? AND unit = ?;");
  for (uint64_t unit : units) {
    st.reset();
    st.bind(1, doc_key).bind(2, static_cast<int64_t>(unit));
    if (!st.run()) return;
  }
  if (read_cost >= 0.f)
    sqlite::Stmt(db, "UPDATE reading_docs SET read_ms = ? WHERE doc_key = ?;")
        .bind(1, to_ms(read_cost))
        .bind(2, doc_key)
        .run();
  tx.commit();
}

std::optional<ReadingPace> load_reading_pace(std::string_view kind) {
  sqlite::Db db(open_db(false));
  if (!db) return std::nullopt;
  sqlite::Stmt st(db, "SELECT spent_ms, amount_milli FROM reading_pace WHERE kind = ?;",
                  {kind});
  if (!st.row()) return std::nullopt;
  return ReadingPace{static_cast<double>(st.int64(0)) / 1000.0,
                     static_cast<double>(st.int64(1)) / 1000.0};
}

void save_reading_pace(std::string_view kind, const ReadingPace& pace) {
  if (no_save()) return;
  sqlite::Db db(open_db(true));
  if (!db) return;
  sqlite::Stmt st(db,
      "INSERT INTO reading_pace(kind, spent_ms, amount_milli) VALUES(?,?,?) "
      "ON CONFLICT(kind) DO UPDATE SET spent_ms = excluded.spent_ms, "
      "amount_milli = excluded.amount_milli;");
  st.bind(1, kind)
      .bind(2, static_cast<int64_t>(std::llround(pace.spent * 1000.0)))
      .bind(3, static_cast<int64_t>(std::llround(pace.amount * 1000.0)));
  st.run();
}

#else
// Built without SQLite (e.g. Android first port): folds are not persisted.
ReadingTrail load_reading_trail(std::string_view) { return {}; }
std::optional<ReadingDocInfo> load_reading_doc(std::string_view) {
  return std::nullopt;
}
bool save_reading_trail(std::string_view, const ReadingDocInfo&, ReadingTrail&,
                        int64_t) {
  return false;
}
void clear_reading_trail(std::string_view) {}
void forget_reading_units(std::string_view, std::span<const uint64_t>, float) {}
std::optional<ReadingPace> load_reading_pace(std::string_view) { return std::nullopt; }
void save_reading_pace(std::string_view, const ReadingPace&) {}
void load_section_folds(std::string_view, std::unordered_set<std::string>& folded_keys) {
  folded_keys.clear();
}
void save_section_fold(std::string_view, std::string_view, bool) {}
void load_hidden_annotation_layers(std::unordered_set<std::string>& hidden) {
  hidden.clear();
}
void save_annotation_layer_visibility(std::string_view, bool) {}
#endif

void folds_keys_to_ids(const Document& doc,
                       const std::unordered_set<std::string>& keys,
                       std::unordered_set<NodeId>& out_ids) {
  out_ids.clear();
  if (keys.empty()) return;
  for (const Node& n : doc.nodes) {
    if (n.kind != NodeKind::Section && n.kind != NodeKind::Article) continue;
    std::string k = section_stable_key(doc, n.id);
    if (keys.count(k)) out_ids.insert(n.id);
  }
}

void folds_ids_to_keys(const Document& doc,
                       const std::unordered_set<NodeId>& ids,
                       std::unordered_set<std::string>& out_keys) {
  out_keys.clear();
  for (NodeId id : ids) {
    std::string k = section_stable_key(doc, id);
    if (!k.empty()) out_keys.insert(std::move(k));
  }
}

}  // namespace xanatoo
