// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#include "xanatoo/speech_cues.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <numbers>
#include <unordered_map>
#include <utility>

namespace xanatoo {
namespace {

int header_level(const Document& doc, NodeId header) {
  int level = 0;
  for (NodeId id = doc.get(header).parent; id != INVALID_NODE; id = doc.get(id).parent) {
    const auto kind = doc.get(id).kind;
    if (kind == NodeKind::Section || kind == NodeKind::Article) ++level;
  }
  return std::max(1, level);
}

}  // namespace

SpeechCue speech_cue_of(const Document& doc, NodeId node, NodeId stop) {
  SpeechCue cue;
  // The nearest role wins (a quote in a list item is a quote); the group is
  // the container of that role's block.
  for (NodeId id = node; id != INVALID_NODE && id != stop; id = doc.get(id).parent) {
    const Node& n = doc.get(id);
    if (n.id != id) break;
    const NodeId parent = n.parent;
    auto set = [&](SpeechRole role, NodeId group) {
      cue.role = role;
      cue.block = id;
      cue.group = group;
    };
    switch (n.kind) {
      case NodeKind::Heading:
        set(SpeechRole::Heading, INVALID_NODE);
        cue.level = std::clamp(n.level, 1, 6);
        return cue;
      case NodeKind::Header:
        set(SpeechRole::Heading, INVALID_NODE);
        cue.level = header_level(doc, id);
        return cue;
      case NodeKind::ListItem:
        set(SpeechRole::ListItem, parent);
        return cue;
      case NodeKind::BlockQuote:
        set(SpeechRole::Quote, id);
        return cue;
      case NodeKind::CodeBlock:
        set(SpeechRole::Code, id);
        return cue;
      case NodeKind::TableCell: {
        // The table, past its row (and any row group).
        NodeId table = parent;
        while (table != INVALID_NODE && doc.get(table).kind != NodeKind::Table)
          table = doc.get(table).parent;
        set(n.level == 1 ? SpeechRole::HeaderCell : SpeechRole::Cell, table);
        return cue;
      }
      case NodeKind::Term:
        set(SpeechRole::Term, parent);
        return cue;
      case NodeKind::Note:
      case NodeKind::Aside:
      case NodeKind::Caption:
      case NodeKind::Infobox:
        set(SpeechRole::Note, id);
        return cue;
      default:
        break;
    }
  }
  return cue;
}

void mark_speech_cues(std::vector<SpeechCue>& cues) {
  // A nested list's items belong to their own group; the outer one goes on
  // around them, so it only starts and ends once.
  std::unordered_map<NodeId, std::pair<size_t, size_t>> groups;
  for (size_t i = 0; i < cues.size(); ++i) {
    if (cues[i].group == INVALID_NODE) continue;
    auto [it, fresh] = groups.try_emplace(cues[i].group, i, i);
    if (!fresh) it->second.second = i;
  }
  for (size_t i = 0; i < cues.size(); ++i) {
    auto& c = cues[i];
    if (c.block != INVALID_NODE) {
      c.block_first = i == 0 || cues[i - 1].block != c.block;
      c.block_last = i + 1 == cues.size() || cues[i + 1].block != c.block;
    }
    if (c.group != INVALID_NODE) {
      const auto& [first, last] = groups.at(c.group);
      c.group_first = first == i;
      c.group_last = last == i;
    }
  }
}

double SpeechCueSound::lead() const {
  double s = 0;
  for (const auto& t : before) s += t.seconds;
  return s;
}

double SpeechCueSound::tail() const {
  double s = 0;
  for (const auto& t : after) s += t.seconds;
  return s;
}

SpeechCueSound speech_cue_sound(const SpeechCue& cue) {
  SpeechCueSound s;
  auto add = [](std::vector<SpeechTone>& to, std::initializer_list<SpeechTone> tones) {
    to.insert(to.end(), tones);
  };
  switch (cue.role) {
    case SpeechRole::Text:
      break;
    case SpeechRole::Heading:
      // A rising chime, slower speech in the heading voice and a long rest
      // after: a new section is impossible to miss. Deeper levels get less.
      s.other_voice = true;
      if (cue.level <= 1) {
        s.rate = 85;
        if (cue.block_first) add(s.before, {{0, .5f}, {523, .11f}, {784, .18f}, {0, .3f}});
        if (cue.block_last) add(s.after, {{0, .55f}});
      } else if (cue.level == 2) {
        s.rate = 88;
        if (cue.block_first) add(s.before, {{0, .4f}, {587, .1f}, {784, .14f}, {0, .25f}});
        if (cue.block_last) add(s.after, {{0, .45f}});
      } else {
        s.rate = 92;
        if (cue.block_first) add(s.before, {{0, .3f}, {659, .12f}, {0, .2f}});
        if (cue.block_last) add(s.after, {{0, .35f}});
      }
      break;
    case SpeechRole::ListItem:
      if (cue.group_first) add(s.before, {{0, .25f}});
      if (cue.block_first) add(s.before, {{0, .1f}, {1318, .04f}, {0, .12f}});
      if (cue.block_last) add(s.after, {{0, .12f}});
      if (cue.group_last) add(s.after, {{1175, .05f}, {880, .07f}, {0, .3f}});
      break;
    case SpeechRole::Quote:
      s.rate = 95;
      if (cue.group_first) add(s.before, {{0, .25f}, {392, .12f}, {0, .15f}});
      if (cue.group_last) add(s.after, {{0, .12f}, {330, .12f}, {0, .25f}});
      break;
    case SpeechRole::Code:
      s.rate = 90;
      if (cue.group_first) add(s.before, {{0, .25f}, {220, .1f}, {0, .12f}});
      if (cue.group_last) add(s.after, {{0, .12f}, {196, .1f}, {0, .25f}});
      break;
    case SpeechRole::Cell:
    case SpeechRole::HeaderCell:
      if (cue.group_first) add(s.before, {{0, .25f}, {523, .05f}, {659, .05f}, {784, .06f}, {0, .12f}});
      if (cue.block_first) add(s.before, {{0, .15f}});
      if (cue.role == SpeechRole::HeaderCell) {
        s.rate = 90;
        if (cue.block_first) add(s.before, {{988, .03f}, {0, .08f}});
      }
      if (cue.group_last) add(s.after, {{0, .12f}, {784, .05f}, {523, .08f}, {0, .3f}});
      break;
    case SpeechRole::Term:
      s.rate = 92;
      if (cue.block_first) add(s.before, {{0, .25f}});
      if (cue.block_last) add(s.after, {{0, .25f}});
      break;
    case SpeechRole::Note:
      if (cue.group_first) add(s.before, {{0, .25f}, {698, .08f}, {0, .12f}});
      if (cue.group_last) add(s.after, {{0, .3f}});
      break;
  }
  return s;
}

namespace {

uint16_t le16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | (p[1] << 8)); }
uint32_t le32(const uint8_t* p) {
  return static_cast<uint32_t>(p[0]) | (static_cast<uint32_t>(p[1]) << 8) |
         (static_cast<uint32_t>(p[2]) << 16) | (static_cast<uint32_t>(p[3]) << 24);
}
void put32(uint8_t* p, uint32_t v) {
  for (int i = 0; i < 4; ++i) p[i] = static_cast<uint8_t>(v >> (8 * i));
}

// Samples of `tones` at `rate`, every channel the same: a sine with 6 ms
// fades so it neither clicks nor drowns the voice.
std::vector<float> render_tones(const std::vector<SpeechTone>& tones, uint32_t rate) {
  std::vector<float> out;
  for (const auto& t : tones) {
    const size_t n = static_cast<size_t>(std::lround(t.seconds * rate));
    const size_t fade = std::min<size_t>(n / 2, rate * 6 / 1000);
    for (size_t i = 0; i < n; ++i) {
      if (t.hz <= 0) {
        out.push_back(0);
        continue;
      }
      float env = 1;
      if (i < fade) env = static_cast<float>(i) / static_cast<float>(fade);
      else if (n - i <= fade) env = static_cast<float>(n - i) / static_cast<float>(fade);
      out.push_back(0.28f * env *
                    static_cast<float>(std::sin(2 * std::numbers::pi * t.hz * i / rate)));
    }
  }
  return out;
}

}  // namespace

bool splice_speech_cue(std::vector<uint8_t>& wav, const SpeechCueSound& sound) {
  if (sound.before.empty() && sound.after.empty()) return true;
  const size_t size = wav.size();
  if (size < 12 || std::memcmp(wav.data(), "RIFF", 4) != 0 ||
      std::memcmp(wav.data() + 8, "WAVE", 4) != 0)
    return false;
  uint16_t format = 0, channels = 0, bits = 0;
  uint32_t rate = 0;
  size_t data = 0, data_size = 0;
  bool have_fmt = false;
  for (size_t at = 12; at + 8 <= size;) {
    const uint8_t* chunk = wav.data() + at;
    const size_t len = le32(chunk + 4);
    if (std::memcmp(chunk, "fmt ", 4) == 0 && len >= 16 && at + 8 + 16 <= size) {
      format = le16(chunk + 8);
      channels = le16(chunk + 10);
      rate = le32(chunk + 12);
      bits = le16(chunk + 22);
      // WAVE_FORMAT_EXTENSIBLE: the sub-format's first two bytes.
      if (format == 0xfffe && len >= 40 && at + 8 + 26 <= size) format = le16(chunk + 32);
      have_fmt = true;
    } else if (std::memcmp(chunk, "data", 4) == 0) {
      data = at + 8;
      // Streamed WAVs leave the length open (0 or ~0): the rest of the file.
      data_size = std::min(len, size - data);
      if (len == 0) data_size = size - data;
      break;
    }
    at += 8 + len + (len & 1);
  }
  const bool pcm16 = format == 1 && bits == 16;
  const bool float32 = format == 3 && bits == 32;
  if (!have_fmt || data == 0 || channels == 0 || rate == 0 || (!pcm16 && !float32))
    return false;
  const size_t frame = static_cast<size_t>(channels) * (bits / 8);
  data_size -= data_size % frame;

  auto encode = [&](const std::vector<float>& samples) {
    std::vector<uint8_t> out;
    out.reserve(samples.size() * frame);
    for (float v : samples) {
      for (uint16_t c = 0; c < channels; ++c) {
        if (pcm16) {
          const auto s = static_cast<int16_t>(std::lround(std::clamp(v, -1.f, 1.f) * 32767));
          out.push_back(static_cast<uint8_t>(s & 0xff));
          out.push_back(static_cast<uint8_t>((s >> 8) & 0xff));
        } else {
          uint8_t b[4];
          std::memcpy(b, &v, 4);  // little-endian hosts only, as the decoders
          out.insert(out.end(), b, b + 4);
        }
      }
    }
    return out;
  };
  const auto head = encode(render_tones(sound.before, rate));
  const auto tail = encode(render_tones(sound.after, rate));

  std::vector<uint8_t> out;
  out.reserve(data + head.size() + data_size + tail.size());
  out.insert(out.end(), wav.begin(), wav.begin() + static_cast<ptrdiff_t>(data));
  out.insert(out.end(), head.begin(), head.end());
  out.insert(out.end(), wav.begin() + static_cast<ptrdiff_t>(data),
             wav.begin() + static_cast<ptrdiff_t>(data + data_size));
  out.insert(out.end(), tail.begin(), tail.end());
  const size_t new_data = head.size() + data_size + tail.size();
  put32(out.data() + data - 4, static_cast<uint32_t>(new_data));
  put32(out.data() + 4, static_cast<uint32_t>(out.size() - 8));
  wav = std::move(out);
  return true;
}

}  // namespace xanatoo
