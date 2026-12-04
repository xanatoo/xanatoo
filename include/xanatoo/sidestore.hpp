// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

#include "xanatoo/reading.hpp"
#include "xanatoo/types.hpp"

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace xanatoo {

// Side SQLite store under ~/.config/xanatoo/sidestore.sqlite
// Documents stay immutable; view state (folds, …) lives here.

std::string sidestore_path();

// Stable key for a Section/Article: prefer .label, else child-index path "0.2.1".
std::string section_stable_key(const Document& doc, NodeId section);

// Load fold keys for a document (empty doc_key → no-op).
void load_section_folds(std::string_view doc_key,
                        std::unordered_set<std::string>& folded_keys);

void save_section_fold(std::string_view doc_key, std::string_view section_key,
                       bool folded);

// Per-user visibility is not part of the versioned, potentially shared layer.
void load_hidden_annotation_layers(std::unordered_set<std::string>& hidden);
void save_annotation_layer_visibility(std::string_view layer_id, bool visible);

// Reading trail of a document (docs/READING.md); `doc_key` is the page
// address. Load: the stored entries (no pending deltas). Save: writes the
// entries' pending credit and seen bits as deltas added to what is stored
// (other processes may have added too) and clears them; false when nothing
// could be written (no store, no_save()); `info` replaces the stored title,
// progress and position where it knows them (non-empty, total ≥ 0,
// position ≠ 0, media_pos ≥ 0, which is written even without new credit).
// Clear: one document, or all with an empty key.
ReadingTrail load_reading_trail(std::string_view doc_key);
bool save_reading_trail(std::string_view doc_key, const ReadingDocInfo& info,
                        ReadingTrail& trail, int64_t now_ms);
std::optional<ReadingDocInfo> load_reading_doc(std::string_view doc_key);
void clear_reading_trail(std::string_view doc_key);
// Mark Section Unread: drops these units' rows (deltas only ever add) and
// sets the document's read cost to `read_cost` (< 0: keep it).
void forget_reading_units(std::string_view doc_key, std::span<const uint64_t> units,
                          float read_cost = -1.f);

// The reader's learned pace (reading_pace_*), by kind ("text", "page");
// kept in the state store, not view.conf.
std::optional<ReadingPace> load_reading_pace(std::string_view kind);
void save_reading_pace(std::string_view kind, const ReadingPace& pace);

// Map stable keys ↔ current NodeIds after a document load/layout.
void folds_keys_to_ids(const Document& doc,
                       const std::unordered_set<std::string>& keys,
                       std::unordered_set<NodeId>& out_ids);
void folds_ids_to_keys(const Document& doc,
                       const std::unordered_set<NodeId>& ids,
                       std::unordered_set<std::string>& out_keys);

}  // namespace xanatoo
