// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/reading.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <functional>

namespace xanatoo {

std::string reading_normalize(std::string_view text) {
  std::string out;
  out.reserve(text.size());
  bool space = false;
  for (char c : text) {
    const bool ws = c == ' ' || c == '\t' || c == '\n' || c == '\r' ||
                    c == '\f' || c == '\v';
    if (ws) {
      space = !out.empty();
      continue;
    }
    if (space) out += ' ';
    space = false;
    out += c;
  }
  return out;
}

uint64_t reading_hash(std::string_view text) {
  uint64_t h = 0xcbf29ce484222325ull;
  for (unsigned char c : text) {
    h ^= c;
    h *= 0x100000001b3ull;
  }
  return h ? h : 1;
}

namespace {

// Code points of UTF-8 text (continuation bytes not counted).
size_t utf8_chars(std::string_view s) {
  size_t n = 0;
  for (unsigned char c : s)
    if ((c & 0xC0) != 0x80) ++n;
  return n;
}

float kind_factor(NodeKind k) {
  switch (k) {
    case NodeKind::CodeBlock:
    case NodeKind::TableCell: return 2.f;
    case NodeKind::Header:
    case NodeKind::Heading: return 0.5f;
    default: return 1.f;
  }
}

// Nodes whose spans are page text (a Message's spans are its header links,
// already part of its blocks' look; no unit of their own).
bool text_block(const Node& n) {
  return !n.spans.empty() && n.kind != NodeKind::Message &&
         n.kind != NodeKind::Thread;
}

}  // namespace

ReadingUnits reading_units(const Document& doc, const ReadingCosts& costs) {
  ReadingUnits out;
  if (doc.root == INVALID_NODE || doc.root >= doc.next_id) return out;
  std::unordered_map<uint64_t, uint32_t> occurrences;
  const float rate = std::max(1.f, costs.chars_per_second);
  auto add = [&](NodeId node, float begin, float end, std::string_view keytext,
                 float cost, ReadingKind kind = ReadingKind::Text) {
    uint64_t key = reading_hash(keytext);
    if (const uint32_t n = occurrences[key]++; n > 0)
      key = reading_hash(std::string(keytext) + "\x1f#" + std::to_string(n));
    out.units.push_back(ReadingUnit{node, begin, end, key, cost, kind});
    out.total_cost += cost;
  };
  std::function<void(NodeId)> visit = [&](NodeId id) {
    if (id == INVALID_NODE || id >= doc.next_id) return;
    const Node& n = doc.get(id);
    if (n.id != id) return;
    const uint32_t first = static_cast<uint32_t>(out.units.size());
    if (n.kind == NodeKind::Image && !n.src.empty()) {
      add(id, 0.f, 1.f, "image:" + n.src, costs.image, ReadingKind::Image);
    } else if (n.kind == NodeKind::Page) {
      add(id, 0.f, 1.f, "page:" + n.src, costs.page, ReadingKind::Page);
    } else if (text_block(n)) {
      std::string raw;
      float extra = 0.f;
      for (const InlineSpan& s : n.spans) {
        if (s.kind == InlineKind::Image) {
          extra += costs.image;
          raw += " [image:" + s.src + "] ";
        } else if (s.kind == InlineKind::Math) {
          extra += costs.image;
          raw += " [math:" + s.src + "] ";
        } else {
          raw += s.text;
        }
      }
      const std::string text = reading_normalize(raw);
      const float factor = kind_factor(n.kind);
      if (!text.empty()) {
        if (text.size() <= costs.chunk_bytes || costs.chunk_bytes == 0) {
          add(id, 0.f, 1.f, text,
              static_cast<float>(utf8_chars(text)) / rate * factor + extra);
        } else {
          // Chunks end at the first space after chunk_bytes; their height
          // share is their byte share of the block.
          const float total = static_cast<float>(text.size());
          size_t at = 0;
          while (at < text.size()) {
            size_t end = std::min(text.size(), at + costs.chunk_bytes);
            if (end < text.size()) {
              const size_t sp = text.find(' ', end);
              end = sp == std::string::npos ? text.size() : sp;
            }
            // A short tail joins the chunk before it.
            if (text.size() - end < costs.chunk_bytes / 4) end = text.size();
            const std::string_view part(text.data() + at, end - at);
            add(id, static_cast<float>(at) / total,
                static_cast<float>(end) / total, part,
                static_cast<float>(utf8_chars(part)) / rate * factor +
                    extra * static_cast<float>(part.size()) / total);
            at = end;
          }
        }
      }
    }
    const uint32_t last = static_cast<uint32_t>(out.units.size());
    if (last > first) out.by_node.emplace(id, std::make_pair(first, last));
    for (NodeId c : n.children) visit(c);
  };
  visit(doc.root);
  return out;
}

float reading_coverage(uint16_t seen) {
  return static_cast<float>(std::popcount(seen)) / kReadingSlices;
}

float reading_fraction(const ReadingEntry& e) {
  if (e.cost <= 0.f) return 0.f;
  return std::clamp(e.credit / e.cost, 0.f, 1.f);
}

float reading_cap(const ReadingEntry& e) {
  if (e.seen == kReadingAllSeen) return 2.f * e.cost;
  return e.cost * reading_coverage(e.seen);
}

uint16_t reading_slices(float top, float bottom) {
  uint16_t bits = 0;
  for (int i = 0; i < kReadingSlices; ++i) {
    const float centre = (static_cast<float>(i) + 0.5f) / kReadingSlices;
    if (centre >= top && centre <= bottom) bits |= static_cast<uint16_t>(1u << i);
  }
  return bits;
}

float reading_credit(ReadingTrail& trail, std::span<const ReadingVisible> vis,
                     float dt, int64_t now_ms, float* fresh) {
  if (fresh) *fresh = 0.f;
  if (dt <= 0.f || vis.empty()) return 0.f;
  struct Item {
    ReadingEntry* e;
    float vcost;
  };
  std::vector<Item> items;
  items.reserve(vis.size());
  for (const ReadingVisible& v : vis) {
    if (v.cost <= 0.f || v.bottom <= v.top) continue;
    ReadingEntry& e = trail[v.key];
    e.cost = v.cost;
    if (e.first_time == 0) e.first_time = now_ms;
    const uint16_t bits = reading_slices(v.top, v.bottom);
    e.pending_seen |= static_cast<uint16_t>(bits & ~e.seen);
    e.seen |= bits;
    items.push_back({&e, v.cost * (std::min(v.bottom, 1.f) - std::max(v.top, 0.f)) *
                             std::max(v.weight, 0.f)});
  }
  // First pass: what is not read yet; else re-reading up to the cap.
  for (const bool reread : {false, true}) {
    float total = 0.f;
    for (const Item& it : items) {
      const float limit = reread ? reading_cap(*it.e)
                                 : std::min(it.e->cost, reading_cap(*it.e));
      if (it.e->credit < limit - 1e-4f) total += it.vcost;
    }
    if (total <= 0.f) continue;
    float spent = 0.f;
    for (const Item& it : items) {
      const float limit = reread ? reading_cap(*it.e)
                                 : std::min(it.e->cost, reading_cap(*it.e));
      const float need = limit - it.e->credit;
      if (need <= 1e-4f) continue;
      const float share = std::min(need, dt * it.vcost / total);
      it.e->credit += share;
      it.e->pending_credit += share;
      it.e->last_time = now_ms;
      it.e->flags |= kReadSeen;
      if (it.e->done_time == 0 && reading_fraction(*it.e) >= kReadingDone)
        it.e->done_time = now_ms;
      spent += share;
    }
    if (fresh && !reread) *fresh = spent;
    return spent;
  }
  return 0.f;
}

std::vector<ReadingVisible> reading_visible(const ReadingUnits& u,
                                            std::span<const ReadingBox> boxes,
                                            float top, float bottom,
                                            bool pieces, float& screen_cost) {
  std::vector<ReadingVisible> vis;
  screen_cost = 0.f;
  // Per block in order of first appearance: its height so far and the
  // visible part as a fraction range of the whole (min / max over pieces).
  struct Block {
    float total = 0.f;
    float lo = 0.f, hi = 0.f;  // visible y range in block coordinates
    bool shown = false;
  };
  std::vector<NodeId> order;
  std::unordered_map<NodeId, Block> blocks;
  for (const ReadingBox& b : boxes) {
    if (b.height <= 0.f || !u.by_node.contains(b.node)) continue;
    auto [it, fresh] = blocks.try_emplace(b.node);
    if (fresh) order.push_back(b.node);
    else if (!pieces) continue;
    Block& k = it->second;
    const float v0 = std::max(b.y, top), v1 = std::min(b.y + b.height, bottom);
    if (v1 > v0) {
      const float lo = k.total + (v0 - b.y), hi = k.total + (v1 - b.y);
      k.lo = k.shown ? std::min(k.lo, lo) : lo;
      k.hi = k.shown ? std::max(k.hi, hi) : hi;
      k.shown = true;
    }
    k.total += b.height;
  }
  for (NodeId node : order) {
    const Block& k = blocks[node];
    if (!k.shown || k.total <= 0.f) continue;
    const float f0 = k.lo / k.total, f1 = k.hi / k.total;
    const auto [first, last] = u.by_node.at(node);
    for (uint32_t i = first; i < last; ++i) {
      const ReadingUnit& unit = u.units[i];
      const float h = unit.end - unit.begin;
      const float v0 = std::max(unit.begin, f0), v1 = std::min(unit.end, f1);
      if (h <= 0.f || v1 <= v0) continue;
      const float a = (v0 - unit.begin) / h, z = (v1 - unit.begin) / h;
      vis.push_back({unit.key, unit.cost, a, z, 1.f, unit.kind});
      screen_cost += unit.cost * (z - a);
    }
  }
  return vis;
}

float reading_hear(ReadingTrail& trail, const ReadingUnits& u, NodeId node,
                   float begin, float end, int64_t now_ms) {
  auto it = u.by_node.find(node);
  if (it == u.by_node.end() || end <= begin) return 0.f;
  float spent = 0.f;
  for (uint32_t i = it->second.first; i < it->second.second; ++i) {
    const ReadingUnit& unit = u.units[i];
    const float h = unit.end - unit.begin;
    const float v0 = std::max(unit.begin, begin), v1 = std::min(unit.end, end);
    if (h <= 0.f || unit.cost <= 0.f || v1 <= v0) continue;
    const float a = (v0 - unit.begin) / h, z = (v1 - unit.begin) / h;
    ReadingEntry& e = trail[unit.key];
    e.cost = unit.cost;
    if (e.first_time == 0) e.first_time = now_ms;
    // Every slice the heard part touches (a short sentence may not reach a
    // slice centre).
    uint16_t bits = 0;
    for (int s = 0; s < kReadingSlices; ++s) {
      const float s0 = static_cast<float>(s) / kReadingSlices;
      const float s1 = static_cast<float>(s + 1) / kReadingSlices;
      if (s1 > a && s0 < z) bits |= static_cast<uint16_t>(1u << s);
    }
    e.pending_seen |= static_cast<uint16_t>(bits & ~e.seen);
    e.seen |= bits;
    // Up to the unit's cost; heard text read before gets nothing more.
    const float share =
        std::min(unit.cost * (z - a), std::max(0.f, unit.cost - e.credit));
    e.flags |= kReadHeard;
    e.last_time = now_ms;
    if (share <= 0.f) continue;
    e.credit += share;
    e.pending_credit += share;
    if (e.done_time == 0 && reading_fraction(e) >= kReadingDone)
      e.done_time = now_ms;
    spent += share;
  }
  return spent;
}

float reading_mark_read(ReadingTrail& trail, const ReadingUnits& u, size_t first,
                        size_t last, int64_t now_ms) {
  float added = 0.f;
  last = std::min(last, u.units.size());
  for (size_t i = first; i < last; ++i) {
    const ReadingUnit& unit = u.units[i];
    if (unit.cost <= 0.f) continue;
    ReadingEntry& e = trail[unit.key];
    e.cost = unit.cost;
    if (e.first_time == 0) e.first_time = now_ms;
    e.pending_seen |= static_cast<uint16_t>(kReadingAllSeen & ~e.seen);
    e.seen = kReadingAllSeen;
    e.flags |= kReadManual;
    e.last_time = now_ms;
    if (e.credit < unit.cost) {
      const float add = unit.cost - e.credit;
      e.credit += add;
      e.pending_credit += add;
      added += add;
    }
    if (e.done_time == 0) e.done_time = now_ms;
  }
  return added;
}

std::vector<uint64_t> reading_mark_unread(ReadingTrail& trail, const ReadingUnits& u,
                                          size_t first, size_t last) {
  std::vector<uint64_t> keys;
  last = std::min(last, u.units.size());
  for (size_t i = first; i < last; ++i)
    if (trail.erase(u.units[i].key)) keys.push_back(u.units[i].key);
  return keys;
}

bool reading_pace_add(ReadingPace& pace, double spent, double amount, double rate) {
  if (!(spent > 0.0) || !(amount > 0.0)) return false;
  if (rate > 0.0) {
    const double r = amount / spent / rate;
    if (r < 1.0 / 3.0 || r > 3.0) return false;
  }
  pace.spent = pace.spent * kReadingPaceDecay + spent;
  pace.amount = pace.amount * kReadingPaceDecay + amount;
  return true;
}

std::optional<int> reading_pace_wpm(const ReadingPace& pace) {
  if (pace.spent < 60.0 || pace.amount <= 0.0) return std::nullopt;
  // chars/s × 10 = words per minute (ReadingCosts: 25 chars/s ≈ 250).
  const double wpm = pace.amount / pace.spent * 10.0;
  return static_cast<int>(std::lround(std::clamp(wpm, 100.0, 800.0)));
}

std::optional<int> reading_pace_page_s(const ReadingPace& pace) {
  if (pace.amount < 5.0 || pace.spent <= 0.0) return std::nullopt;
  return static_cast<int>(std::lround(std::clamp(pace.spent / pace.amount, 1.0, 120.0)));
}

uint64_t reading_bucket_key(int bucket) {
  return reading_hash("t:" + std::to_string(static_cast<int64_t>(bucket) *
                                            static_cast<int64_t>(kReadingBucket)));
}

int reading_bucket_count(double duration) {
  if (!(duration > 0.0)) return 0;
  return static_cast<int>(std::ceil(duration / kReadingBucket));
}

namespace {
float bucket_cost(int bucket, double duration) {
  const double start = bucket * kReadingBucket;
  const double len = duration > 0.0 ? std::min(kReadingBucket, duration - start)
                                    : kReadingBucket;
  return static_cast<float>(std::max(len, 0.0));
}
}  // namespace

float reading_play(ReadingTrail& trail, double from, double to, double dt,
                   double speed, double duration, int64_t now_ms) {
  if (speed < 0.5 || speed > 2.5 || !(to > from) || !(dt > 0.0) || from < 0.0)
    return 0.f;
  // Play advances by about dt × speed; allow for clock jitter and the audio
  // buffer catching up, nothing like a seek.
  if (to - from > dt * speed * 1.5 + 0.25) return 0.f;
  if (duration > 0.0) to = std::min(to, duration);
  float spent = 0.f;
  const int first = static_cast<int>(std::floor(from / kReadingBucket));
  const int last = static_cast<int>(std::floor(std::nextafter(to, from) / kReadingBucket));
  for (int b = first; b <= last; ++b) {
    const float cost = bucket_cost(b, duration);
    if (cost <= 0.f) continue;
    const double b0 = b * kReadingBucket;
    const double v0 = std::max(from, b0), v1 = std::min(to, b0 + cost);
    if (v1 <= v0) continue;
    ReadingEntry& e = trail[reading_bucket_key(b)];
    e.cost = cost;
    if (e.first_time == 0) e.first_time = now_ms;
    const float a = static_cast<float>((v0 - b0) / cost);
    const float z = static_cast<float>((v1 - b0) / cost);
    uint16_t bits = 0;
    for (int s = 0; s < kReadingSlices; ++s) {
      const float s0 = static_cast<float>(s) / kReadingSlices;
      const float s1 = static_cast<float>(s + 1) / kReadingSlices;
      if (s1 > a && s0 < z) bits |= static_cast<uint16_t>(1u << s);
    }
    e.pending_seen |= static_cast<uint16_t>(bits & ~e.seen);
    e.seen |= bits;
    e.flags |= kReadPlayed;
    e.last_time = now_ms;
    // Played again: up to twice the cost, like re-reading.
    const float share = std::min(static_cast<float>(v1 - v0),
                                 std::max(0.f, reading_cap(e) - e.credit));
    if (share <= 0.f) continue;
    e.credit += share;
    e.pending_credit += share;
    if (e.done_time == 0 && reading_fraction(e) >= kReadingDone) e.done_time = now_ms;
    spent += share;
  }
  return spent;
}

std::vector<float> reading_media_fractions(const ReadingTrail& trail, double duration) {
  std::vector<float> out(static_cast<size_t>(reading_bucket_count(duration)), 0.f);
  for (size_t b = 0; b < out.size(); ++b)
    if (auto it = trail.find(reading_bucket_key(static_cast<int>(b))); it != trail.end())
      out[b] = reading_fraction(it->second);
  return out;
}

float reading_media_read(const ReadingTrail& trail, double duration) {
  float read = 0.f;
  const int n = reading_bucket_count(duration);
  for (int b = 0; b < n; ++b)
    if (auto it = trail.find(reading_bucket_key(b)); it != trail.end())
      read += bucket_cost(b, duration) * reading_fraction(it->second);
  return read;
}

std::optional<double> reading_media_resume(double pos, double duration) {
  if (!(pos >= 5.0)) return std::nullopt;
  if (duration > 0.0 && pos > duration - 15.0) return std::nullopt;
  return pos;
}

float reading_read_cost(const ReadingUnits& u, const ReadingTrail& trail,
                        size_t first, size_t last) {
  float read = 0.f;
  last = std::min(last, u.units.size());
  for (size_t i = first; i < last; ++i)
    if (auto it = trail.find(u.units[i].key); it != trail.end())
      read += u.units[i].cost * reading_fraction(it->second);
  return read;
}

std::optional<size_t> reading_continue(const ReadingUnits& u,
                                       const ReadingTrail& trail,
                                       uint64_t position) {
  auto entry = [&](size_t i) -> const ReadingEntry* {
    auto it = trail.find(u.units[i].key);
    return it == trail.end() ? nullptr : &it->second;
  };
  auto unread = [&](size_t i) {
    const ReadingEntry* e = entry(i);
    return u.units[i].cost > 0.f &&
           (!e || reading_fraction(*e) < kReadingDone);
  };
  std::optional<size_t> frontier, credited, at;
  int64_t newest_done = 0, newest = 0;
  for (size_t i = 0; i < u.units.size(); ++i) {
    if (position && u.units[i].key == position && !at) at = i;
    const ReadingEntry* e = entry(i);
    if (!e || e->credit <= 0.f) continue;
    if (e->done_time > 0 && e->done_time >= newest_done) {
      newest_done = e->done_time;
      frontier = i;
    }
    if (e->last_time >= newest) {
      newest = e->last_time;
      credited = i;
    }
  }
  if (at) frontier = at;
  if (!frontier) frontier = credited;
  if (!frontier) return std::nullopt;
  for (size_t i = *frontier; i < u.units.size(); ++i)
    if (unread(i)) return i;
  for (size_t i = 0; i < *frontier; ++i)
    if (unread(i)) return i;
  return std::nullopt;
}

bool reading_moving_fast(std::span<const ReadingScrollSample> samples,
                         double now, float view_h, double window) {
  // The window's samples and the last one before it: a jump right after a
  // pause (no samples for a while) still counts as one.
  const ReadingScrollSample* before = nullptr;
  for (const ReadingScrollSample& s : samples)
    if (s.t < now - window && (!before || s.t >= before->t)) before = &s;
  float lo = before ? before->y : 0.f, hi = lo;
  bool any = before != nullptr;
  for (const ReadingScrollSample& s : samples) {
    if (s.t < now - window) continue;
    if (!any) {
      lo = hi = s.y;
      any = true;
    }
    lo = std::min(lo, s.y);
    hi = std::max(hi, s.y);
  }
  return any && hi - lo > view_h / 3.f;
}

bool reading_idle(double now, double last_input, float screen_cost) {
  return now - last_input > std::max(30.0, 2.0 * screen_cost);
}

}  // namespace xanatoo
