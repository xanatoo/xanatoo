// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

// Reading trail (docs/READING.md): what the user has read, kept per
// content-keyed reading unit. Pure data and functions; the app samples the
// screen (app_reading.cpp) and the side store keeps the entries.

#include "xanatoo/types.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace xanatoo {

// One reading unit of a document: a text block, a chunk of a long one, a
// block image or a fixed-layout page. `begin` / `end` are the chunk's
// fraction of the block's height (0 / 1 for a whole block).
struct ReadingUnit {
  NodeId node = INVALID_NODE;
  float begin = 0.f;
  float end = 1.f;
  uint64_t key = 0;
  float cost = 0.f;  // seconds at the reading rate
};

struct ReadingUnits {
  std::vector<ReadingUnit> units;  // document order
  // Node → [first, last) index into `units`.
  std::unordered_map<NodeId, std::pair<uint32_t, uint32_t>> by_node;
  float total_cost = 0.f;
};

struct ReadingCosts {
  float chars_per_second = 25.f;  // ≈ 250 words per minute
  float image = 1.5f;             // block or inline image, formula
  float page = 8.f;               // fixed-layout page without text
  size_t chunk_bytes = 2000;      // longer blocks split into chunks
};

// Text collapsed to single spaces, trimmed: what a unit key hashes.
std::string reading_normalize(std::string_view text);

// 64-bit FNV-1a of `text`; never 0.
uint64_t reading_hash(std::string_view text);

// The reading units of `doc` in document order. Repeated text gets the
// occurrence number mixed into its key, so each copy keeps its own state.
ReadingUnits reading_units(const Document& doc, const ReadingCosts& costs = {});

// Read state of one unit. `seen` has a bit for each sixteenth of the unit
// that was on screen while attention was credited; credit can only cover
// what was seen (and up to twice the cost once all of it was).
inline constexpr int kReadingSlices = 16;
inline constexpr uint16_t kReadingAllSeen = 0xFFFF;

// A unit counts as read from this fraction on (Continue Reading skips it).
inline constexpr float kReadingDone = 0.8f;

struct ReadingEntry {
  float cost = 0.f;
  float credit = 0.f;
  uint16_t seen = 0;
  uint8_t flags = 0;
  int64_t first_time = 0;  // ms since epoch
  int64_t last_time = 0;
  int64_t done_time = 0;   // when it first counted as read (kReadingDone)
  // Not yet stored: credit gained and slices seen since the last write.
  float pending_credit = 0.f;
  uint16_t pending_seen = 0;
};

enum ReadingFlag : uint8_t {
  kReadSeen = 1,    // read on screen
  kReadHeard = 2,   // spoken by text to speech
  kReadPlayed = 4,  // media played
  kReadManual = 8,  // marked by hand
};

using ReadingTrail = std::unordered_map<uint64_t, ReadingEntry>;

// Share of the unit the seen bits cover, 0…1.
float reading_coverage(uint16_t seen);

// What is drawn: min(credit / cost, 1).
float reading_fraction(const ReadingEntry& e);

// The most credit `e` may hold: the seen part of its cost, or twice the
// cost once it was all seen (re-reading).
float reading_cap(const ReadingEntry& e);

// The seen bits for the visible part [top, bottom] (fractions of the unit):
// the slices whose centre lies inside.
uint16_t reading_slices(float top, float bottom);

// A unit on screen: its visible part as fractions of its height.
struct ReadingVisible {
  uint64_t key = 0;
  float cost = 0.f;
  float top = 0.f;
  float bottom = 1.f;
};

// A laid out block: its content y and height.
struct ReadingBox {
  NodeId node = INVALID_NODE;
  float y = 0.f;
  float height = 0.f;
};

// The units on screen between content y `top` and `bottom`, with their
// visible parts; `screen_cost` gets the cost of what is visible. With
// `pieces` a block's boxes, in order, are consecutive slices of it (a paged
// view cuts blocks at page breaks); without, its first box is the block.
std::vector<ReadingVisible> reading_visible(const ReadingUnits& u,
                                            std::span<const ReadingBox> boxes,
                                            float top, float bottom,
                                            bool pieces, float& screen_cost);

// Text that was heard (text to speech): the part [begin, end) of `node`
// (fractions of its text) counts as read in full for every unit it covers,
// which are marked seen there and heard. Returns the seconds credited.
float reading_hear(ReadingTrail& trail, const ReadingUnits& u, NodeId node,
                   float begin, float end, int64_t now_ms);

// Spends `dt` seconds of attention on the visible units in proportion to
// the cost of their visible parts. Units still unread come first; only when
// none is left does the time go to re-reading. Returns the seconds spent;
// `fresh` (optional) gets the part that went to text not read before.
float reading_credit(ReadingTrail& trail, std::span<const ReadingVisible> vis,
                     float dt, int64_t now_ms, float* fresh = nullptr);

// What is kept per document besides its units.
struct ReadingDocInfo {
  std::string title;
  float read_cost = -1.f;   // Σ cost × fraction over the current units
  float total_cost = -1.f;  // -1: not known (no view credited it yet)
  uint64_t position = 0;    // unit at the top of the last resting view
};

// The view rested this long on text not read before (fresh credit, not
// moving fast) before its top unit becomes the reading position: a glance,
// or lingering over what was read already, does not move it.
inline constexpr float kReadingPositionDwell = 5.f;

// Read cost of units [first, last) of `u`: Σ cost × fraction.
float reading_read_cost(const ReadingUnits& u, const ReadingTrail& trail,
                        size_t first, size_t last);

// The automatic bookmark: the index of the unit to continue at. The
// frontier is `position` (the last resting place) when the units still have
// it; else the unit that became read last (newest `done_time`), else the
// unit credited last. The answer is the first unread unit from the frontier
// on, else the first unread unit of the document; none when nothing was
// credited yet or everything is read.
std::optional<size_t> reading_continue(const ReadingUnits& u,
                                       const ReadingTrail& trail,
                                       uint64_t position = 0);

// One scroll position sample of a view.
struct ReadingScrollSample {
  double t = 0.0;  // seconds
  float y = 0.f;
};

// The view moved more than a third of its height within the last
// `window` seconds (counted from the last sample before it): flinging,
// jumping, paging through — not reading.
bool reading_moving_fast(std::span<const ReadingScrollSample> samples,
                         double now, float view_h, double window = 0.5);

// No input for longer than the screen's text needs twice over (at least
// 30 s): the reader went away.
bool reading_idle(double now, double last_input, float screen_cost);

}  // namespace xanatoo
