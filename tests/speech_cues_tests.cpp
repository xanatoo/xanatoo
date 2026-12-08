// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// Offline tests for speech structure cues (speech_cues.hpp).
// Part of xanatoo_tests (test_speech_cues is called from unit_tests.cpp).

#include "xanatoo/speech_cues.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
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

using namespace xanatoo;

NodeId text(Document& doc, NodeKind kind, NodeId parent) {
  const NodeId id = doc.create(kind, parent);
  doc.append_text(id, "x");
  return id;
}

void put16(std::vector<uint8_t>& v, uint16_t x) {
  v.push_back(static_cast<uint8_t>(x));
  v.push_back(static_cast<uint8_t>(x >> 8));
}
void put32(std::vector<uint8_t>& v, uint32_t x) {
  for (int i = 0; i < 4; ++i) v.push_back(static_cast<uint8_t>(x >> (8 * i)));
}
uint32_t get32(const std::vector<uint8_t>& v, size_t at) {
  return v[at] | (v[at + 1] << 8) | (v[at + 2] << 16) | (static_cast<uint32_t>(v[at + 3]) << 24);
}

// A mono 16 bit WAV of `frames` samples of value 1000 at 1000 Hz.
std::vector<uint8_t> wav16(uint32_t frames, uint16_t channels = 1) {
  std::vector<uint8_t> v;
  for (char c : std::string_view("RIFF")) v.push_back(static_cast<uint8_t>(c));
  put32(v, 36 + frames * 2 * channels);
  for (char c : std::string_view("WAVEfmt ")) v.push_back(static_cast<uint8_t>(c));
  put32(v, 16);
  put16(v, 1);
  put16(v, channels);
  put32(v, 1000);
  put32(v, 1000 * 2 * channels);
  put16(v, static_cast<uint16_t>(2 * channels));
  put16(v, 16);
  for (char c : std::string_view("data")) v.push_back(static_cast<uint8_t>(c));
  put32(v, frames * 2 * channels);
  for (uint32_t i = 0; i < frames * channels; ++i) put16(v, 1000);
  return v;
}
}  // namespace

#define EXPECT(c) expect(!!(c), #c, __FILE__, __LINE__)
#define EXPECT_EQ(a, b) expect((a) == (b), #a " == " #b, __FILE__, __LINE__)

void test_speech_cues(int& passed, int& failed) {
  Document doc;
  doc.root = doc.create(NodeKind::Document);
  const NodeId sec = doc.create(NodeKind::Section, doc.root);
  const NodeId h1 = text(doc, NodeKind::Header, sec);
  const NodeId sub = doc.create(NodeKind::Section, sec);
  const NodeId h2 = text(doc, NodeKind::Header, sub);
  const NodeId p = text(doc, NodeKind::Paragraph, sub);
  const NodeId list = doc.create(NodeKind::List, sub);
  const NodeId item1 = doc.create(NodeKind::ListItem, list);
  const NodeId i1a = text(doc, NodeKind::Paragraph, item1);
  const NodeId inner = doc.create(NodeKind::List, item1);
  const NodeId inner_item = doc.create(NodeKind::ListItem, inner);
  const NodeId ii = text(doc, NodeKind::Paragraph, inner_item);
  const NodeId i1b = text(doc, NodeKind::Paragraph, item1);
  const NodeId item2 = doc.create(NodeKind::ListItem, list);
  const NodeId i2 = text(doc, NodeKind::Paragraph, item2);
  const NodeId quote = doc.create(NodeKind::BlockQuote, sub);
  const NodeId q = text(doc, NodeKind::Paragraph, quote);
  const NodeId table = doc.create(NodeKind::Table, sub);
  const NodeId row = doc.create(NodeKind::TableRow, table);
  const NodeId cell = text(doc, NodeKind::TableCell, row);
  doc.get(cell).level = 1;
  const NodeId legacy = text(doc, NodeKind::Heading, doc.root);
  doc.get(legacy).level = 3;

  auto h1c = speech_cue_of(doc, h1);
  EXPECT(h1c.role == SpeechRole::Heading);
  EXPECT_EQ(h1c.level, 1);
  EXPECT_EQ(speech_cue_of(doc, h2).level, 2);
  EXPECT_EQ(speech_cue_of(doc, legacy).level, 3);
  EXPECT(speech_cue_of(doc, p).role == SpeechRole::Text);
  // A passage cut at the sub-section still knows the heading's depth.
  EXPECT_EQ(speech_cue_of(doc, h2, sub).level, 2);
  auto ic = speech_cue_of(doc, i1a);
  EXPECT(ic.role == SpeechRole::ListItem);
  EXPECT_EQ(ic.block, item1);
  EXPECT_EQ(ic.group, list);
  EXPECT_EQ(speech_cue_of(doc, ii).group, inner);
  auto qc = speech_cue_of(doc, q);
  EXPECT(qc.role == SpeechRole::Quote);
  EXPECT_EQ(qc.group, quote);
  auto cc = speech_cue_of(doc, cell);
  EXPECT(cc.role == SpeechRole::HeaderCell);
  EXPECT_EQ(cc.group, table);
  // Stopping at the item: the paragraph is plain text.
  EXPECT(speech_cue_of(doc, i1a, item1).role == SpeechRole::Text);

  // Reading order: two sentences in i1a, then the nested item, i1b, i2.
  std::vector<SpeechCue> cues = {speech_cue_of(doc, i1a), speech_cue_of(doc, i1a),
                                 speech_cue_of(doc, ii), speech_cue_of(doc, i1b),
                                 speech_cue_of(doc, i2), speech_cue_of(doc, q)};
  mark_speech_cues(cues);
  EXPECT(cues[0].block_first && !cues[0].block_last && cues[0].group_first);
  EXPECT(!cues[1].block_first && cues[1].block_last && !cues[1].group_last);
  EXPECT(cues[2].group_first && cues[2].group_last);
  // Back in the outer item after the nested list: another start of item1.
  EXPECT(cues[3].block_first && !cues[3].group_first && !cues[3].group_last);
  EXPECT(cues[4].block_first && cues[4].group_last);
  EXPECT(cues[5].group_first && cues[5].group_last);

  // Sounds: a top heading chimes, slows down and switches voice; plain text
  // has no cue at all.
  auto hs = speech_cue_sound(cues[0]);
  EXPECT(hs.lead() > 0.1);
  SpeechCue top = h1c;
  top.block_first = top.block_last = true;
  auto ts = speech_cue_sound(top);
  EXPECT(ts.other_voice && ts.rate < 100 && ts.lead() > 0.5 && ts.tail() > 0.3);
  EXPECT(speech_cue_sound(SpeechCue{}).empty());
  auto last_item = speech_cue_sound(cues[4]);
  EXPECT(last_item.tail() > 0.3);  // the list's end tones

  // Splicing: header lengths follow, original samples sit after the lead.
  auto wav = wav16(100);
  SpeechCueSound sound;
  sound.before = {{0, 0.05f}, {440, 0.05f}};
  sound.after = {{0, 0.02f}};
  EXPECT(splice_speech_cue(wav, sound));
  EXPECT_EQ(get32(wav, 40), (100u + 100u + 20u) * 2u);
  EXPECT_EQ(get32(wav, 4), static_cast<uint32_t>(wav.size() - 8));
  EXPECT_EQ(wav.size(), 44u + 220u * 2u);
  EXPECT_EQ(wav[44], 0);                       // silence first
  EXPECT_EQ(wav[44 + 100 * 2], 1000 & 0xff);   // then the voice
  EXPECT_EQ(wav[44 + 199 * 2], 1000 & 0xff);
  EXPECT_EQ(wav[44 + 200 * 2], 0);             // trailing silence
  // Stereo: every frame keeps both channels.
  auto stereo = wav16(10, 2);
  EXPECT(splice_speech_cue(stereo, sound));
  EXPECT_EQ(get32(stereo, 40), (10u + 120u) * 4u);
  // Not a WAV: left alone.
  std::vector<uint8_t> junk = {'O', 'g', 'g', 'S', 0, 0, 0, 0, 0, 0, 0, 0};
  EXPECT(!splice_speech_cue(junk, sound));
  EXPECT_EQ(junk.size(), 12u);

  passed += g_passed;
  failed += g_failed;
}
