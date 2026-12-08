// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

// Audible document structure for text to speech (docs/dev/CONTENT.md
// "Structure cues"): headings, list items, quotes, code, tables, … get
// short tones, pauses and their own tempo, spliced into each sentence's
// clip. Pure functions: no SDL, no speech engine.

#include "xanatoo/types.hpp"

#include <cstdint>
#include <vector>

namespace xanatoo {

enum class SpeechRole : uint8_t {
  Text,
  Heading,     // Header / legacy Heading; `level` 1 = top
  ListItem,
  Quote,       // BlockQuote
  Code,        // CodeBlock
  Cell,        // TableCell (data)
  HeaderCell,  // TableCell (header)
  Term,        // definition list term
  Note,        // Note / Aside / Caption / Infobox
};

// Where a sentence sits: its role, the block the role belongs to (a list
// item, a heading, …) and the group around it (the list, table, quote, …).
// The *_first / *_last flags come from mark_speech_cues.
struct SpeechCue {
  SpeechRole role = SpeechRole::Text;
  int level = 0;
  NodeId block = INVALID_NODE;
  NodeId group = INVALID_NODE;
  bool block_first = false;
  bool block_last = false;
  bool group_first = false;
  bool group_last = false;
};

// The cue of text node `node`: its nearest structural ancestor (itself
// included) up to `stop` (exclusive; INVALID_NODE: the root).
SpeechCue speech_cue_of(const Document& doc, NodeId node, NodeId stop = INVALID_NODE);

// Sets the first / last flags of cues in reading order.
void mark_speech_cues(std::vector<SpeechCue>& cues);

// One tone (or silence at `hz` 0) of a cue.
struct SpeechTone {
  float hz = 0;
  float seconds = 0;
};

struct SpeechCueSound {
  int rate = 100;  // percent of the reading rate
  bool other_voice = false;  // read in the heading voice
  std::vector<SpeechTone> before;
  std::vector<SpeechTone> after;
  double lead() const;  // seconds before the speech
  double tail() const;  // seconds after it
  bool empty() const { return before.empty() && after.empty() && rate == 100 && !other_voice; }
};

SpeechCueSound speech_cue_sound(const SpeechCue& cue);

// `wav` with the cue's tones and silences around its samples. PCM 16 bit
// or float 32 bit WAV; anything else comes back unchanged (false).
bool splice_speech_cue(std::vector<uint8_t>& wav, const SpeechCueSound& sound);

}  // namespace xanatoo
