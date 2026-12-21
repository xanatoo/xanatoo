// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/message_order.hpp"

#include "xanatoo/attribution.hpp"
#include "xanatoo/service_bar.hpp"
#include "xanatoo/time.hpp"
#include "xanatoo/util.hpp"

#include <algorithm>
#include <cctype>
#include <unordered_map>
#include <vector>

namespace xanatoo {

namespace {

struct OrderName {
  MessageOrder order;
  std::string_view name, label;
};
constexpr OrderName kNames[] = {
    {MessageOrder::Source, "source", "As Served"},
    {MessageOrder::Newest, "newest", "Newest First"},
    {MessageOrder::Oldest, "oldest", "Oldest First"},
    {MessageOrder::Score, "score", "Top Score"},
    {MessageOrder::Author, "author", "By Author"},
};

bool is_item(const Node& n) {
  return n.kind == NodeKind::Message || n.kind == NodeKind::Article;
}

bool digit(char c) { return c >= '0' && c <= '9'; }

// Fields of an item: its own spans, then those of its direct children that
// are not posts themselves (a listing entry's Metadata / Caption record).
template <class F>
void for_each_field(const Document& doc, const Node& item, F&& f) {
  for (const InlineSpan& s : item.spans) f(s, true);
  for (NodeId c : item.children) {
    const Node& ch = doc.get(c);
    if (is_item(ch) || ch.kind == NodeKind::Thread) continue;
    for (const InlineSpan& s : ch.spans) f(s, false);
  }
}

}  // namespace

std::string_view message_order_name(MessageOrder o) {
  for (const auto& n : kNames)
    if (n.order == o) return n.name;
  return "source";
}

std::string_view message_order_label(MessageOrder o) {
  for (const auto& n : kNames)
    if (n.order == o) return n.label;
  return "As Served";
}

std::optional<MessageOrder> message_order_from(std::string_view name) {
  for (const auto& n : kNames)
    if (n.name == name) return n.order;
  return std::nullopt;
}

std::optional<double> parse_score(std::string_view text) {
  size_t i = 0;
  while (i < text.size() && (text[i] == ' ' || text[i] == '\t')) ++i;
  bool negative = false;
  if (i < text.size() && (text[i] == '-' || text[i] == '+')) {
    negative = text[i] == '-';
    ++i;
  } else if (text.substr(i, 3) == "\xE2\x88\x92") {  // U+2212 minus
    negative = true;
    i += 3;
  }
  double value = 0, scale = 0;
  bool any = false;
  for (; i < text.size(); ++i) {
    const char c = text[i];
    if (digit(c)) {
      any = true;
      if (scale > 0) {
        value += (c - '0') * scale;
        scale /= 10;
      } else {
        value = value * 10 + (c - '0');
      }
    } else if (c == ',' && any && scale == 0 && i + 1 < text.size() &&
               digit(text[i + 1])) {
      continue;  // thousands separator
    } else if (c == '.' && any && scale == 0 && i + 1 < text.size() &&
               digit(text[i + 1])) {
      scale = 0.1;
    } else {
      break;
    }
  }
  if (!any) return std::nullopt;
  if (i < text.size()) {
    const char u = static_cast<char>(std::toupper(static_cast<unsigned char>(text[i])));
    const bool word_end = i + 1 >= text.size() ||
                          !std::isalpha(static_cast<unsigned char>(text[i + 1]));
    if (word_end && u == 'K') value *= 1e3;
    else if (word_end && u == 'M') value *= 1e6;
    else if (word_end && u == 'B') value *= 1e9;
  }
  return negative ? -value : value;
}

std::optional<int64_t> parse_message_time(std::string_view text) {
  trim_ascii(text);
  if (text.empty()) return std::nullopt;
  if (auto t = parse_timestamp(text)) return t;
  // "YYYY-MM-DD[ HH:MM[:SS]][ UTC]": the services' display form, in UTC.
  if (text.size() < 10 || !digit(text[0]) || text[4] != '-' || text[7] != '-')
    return std::nullopt;
  std::string iso(text.substr(0, 10));
  std::string_view rest = text.substr(10);
  std::string clock = "00:00:00";
  if (rest.size() >= 6 && (rest[0] == ' ' || rest[0] == 'T') && digit(rest[1]) &&
      rest[3] == ':') {
    clock = std::string(rest.substr(1, 5)) + ":00";
    rest.remove_prefix(6);
    if (rest.size() >= 3 && rest[0] == ':' && digit(rest[1]) && digit(rest[2])) {
      clock.replace(6, 2, rest.substr(1, 2));
      rest.remove_prefix(3);
    }
  }
  trim_ascii(rest);
  if (!rest.empty() && rest != "UTC" && rest != "GMT" && rest != "Z")
    return std::nullopt;
  return parse_timestamp(iso + "T" + clock + "Z");
}

MessageKeys message_keys(const Document& doc, NodeId item) {
  MessageKeys k;
  const Node& n = doc.get(item);
  if (n.kind == NodeKind::Message) k.author = n.src;
  std::optional<int64_t> any_time;
  for_each_field(doc, n, [&](const InlineSpan& s, bool own) {
    if (!s.datetime.empty()) {
      const bool published = s.rel.empty() || rel_has(s.rel, kRelPublished);
      if (published && !k.time) k.time = parse_message_time(s.datetime);
      if (!any_time) any_time = parse_message_time(s.datetime);
    }
    if (rel_has(s.rel, kRelScore) && !k.score) k.score = parse_score(s.text);
    if (rel_has(s.rel, kRelPinned)) k.pinned = true;
    if (!own && k.author.empty() && rel_has(s.rel, kRelAuthor)) k.author = s.text;
  });
  if (!k.time) k.time = any_time;
  if (!k.time && n.kind == NodeKind::Message) k.time = parse_message_time(n.summary);
  return k;
}

bool MessageOrderSupport::allows(MessageOrder o) const {
  switch (o) {
    case MessageOrder::Source: return any;
    case MessageOrder::Newest:
    case MessageOrder::Oldest: return any && time;
    case MessageOrder::Score: return any && score;
    case MessageOrder::Author: return any && author;
  }
  return false;
}

MessageOrderSupport message_order_support(const Document& doc) {
  MessageOrderSupport s;
  for (const Node& t : doc.nodes) {
    if (t.kind != NodeKind::Thread || t.id == INVALID_NODE) continue;
    size_t items = 0;
    for (NodeId c : t.children) {
      const Node& ch = doc.get(c);
      if (!is_item(ch)) continue;
      ++items;
      const MessageKeys k = message_keys(doc, c);
      s.time |= k.time.has_value();
      s.score |= k.score.has_value();
      s.author |= !k.author.empty();
    }
    s.any |= items >= 2;
  }
  return s;
}

std::vector<size_t> reply_parents(const Document& doc,
                                  const std::vector<NodeId>& items) {
  std::unordered_map<std::string, size_t> by_label;
  for (size_t i = 0; i < items.size(); ++i) {
    const std::string& l = doc.get(items[i]).label;
    if (!l.empty()) by_label.emplace(l, i);
  }
  // Reply forest: an item answering another item of the thread is its child.
  std::vector<size_t> parent(items.size(), items.size());
  for (size_t i = 0; i < items.size(); ++i) {
    std::string_view alt = doc.get(items[i]).alt;
    if (alt.empty() || starts_with(alt, "about:")) continue;
    if (alt.front() == '#') alt.remove_prefix(1);
    if (starts_with(alt, "id:")) alt.remove_prefix(3);
    auto it = by_label.find(std::string(alt));
    if (it != by_label.end() && it->second != i) parent[i] = it->second;
  }
  return parent;
}

namespace {

bool order_thread(Document& doc, NodeId thread, MessageOrder order) {
  std::vector<size_t> slots;
  std::vector<NodeId> items;
  {
    const Node& t = doc.get(thread);
    for (size_t i = 0; i < t.children.size(); ++i)
      if (is_item(doc.get(t.children[i]))) {
        slots.push_back(i);
        items.push_back(t.children[i]);
      }
  }
  if (items.size() < 2) return false;

  const auto parent = reply_parents(doc, items);

  std::vector<MessageKeys> keys;
  keys.reserve(items.size());
  for (NodeId id : items) keys.push_back(message_keys(doc, id));
  std::vector<std::string> authors;
  if (order == MessageOrder::Author)
    for (const auto& k : keys) authors.push_back(ascii_lower(k.author));

  auto before = [&](size_t a, size_t b) {
    const MessageKeys& ka = keys[a];
    const MessageKeys& kb = keys[b];
    if (order != MessageOrder::Source && ka.pinned != kb.pinned) return ka.pinned;
    switch (order) {
      case MessageOrder::Source: break;
      case MessageOrder::Newest:
      case MessageOrder::Oldest:
        if (ka.time.has_value() != kb.time.has_value()) return ka.time.has_value();
        if (ka.time && *ka.time != *kb.time)
          return order == MessageOrder::Newest ? *ka.time > *kb.time
                                               : *ka.time < *kb.time;
        break;
      case MessageOrder::Score:
        if (ka.score.has_value() != kb.score.has_value()) return ka.score.has_value();
        if (ka.score && *ka.score != *kb.score) return *ka.score > *kb.score;
        break;
      case MessageOrder::Author:
        if (authors[a].empty() != authors[b].empty()) return authors[b].empty();
        if (authors[a] != authors[b]) return authors[a] < authors[b];
        if (ka.time && kb.time && *ka.time != *kb.time) return *ka.time < *kb.time;
        break;
    }
    return items[a] < items[b];
  };

  std::vector<std::vector<size_t>> kids(items.size());
  std::vector<size_t> roots;
  for (size_t i = 0; i < items.size(); ++i)
    (parent[i] == items.size() ? roots : kids[parent[i]]).push_back(i);
  std::sort(roots.begin(), roots.end(), before);
  for (auto& k : kids) std::sort(k.begin(), k.end(), before);

  std::vector<NodeId> out;
  out.reserve(items.size());
  std::vector<bool> seen(items.size(), false);
  auto emit = [&](size_t top) {
    std::vector<size_t> stack{top};
    while (!stack.empty()) {
      const size_t i = stack.back();
      stack.pop_back();
      if (seen[i]) continue;
      seen[i] = true;
      out.push_back(items[i]);
      for (auto it = kids[i].rbegin(); it != kids[i].rend(); ++it) stack.push_back(*it);
    }
  };
  for (size_t r : roots) emit(r);
  // Items on a reply cycle reach no root: they follow in this order.
  std::vector<size_t> rest;
  for (size_t i = 0; i < items.size(); ++i)
    if (!seen[i]) rest.push_back(i);
  std::sort(rest.begin(), rest.end(), before);
  for (size_t i : rest) emit(i);

  Node& t = doc.get(thread);
  bool moved = false;
  for (size_t i = 0; i < slots.size(); ++i) {
    if (t.children[slots[i]] != out[i]) moved = true;
    t.children[slots[i]] = out[i];
  }
  return moved;
}

}  // namespace

bool apply_message_order(Document& doc, MessageOrder order) {
  std::vector<NodeId> threads;
  for (const Node& n : doc.nodes)
    if (n.kind == NodeKind::Thread && n.id != INVALID_NODE) threads.push_back(n.id);
  bool moved = false;
  for (NodeId t : threads) moved |= order_thread(doc, t, order);
  return moved;
}

std::string message_order_key(std::string_view address) {
  if (auto bar = service_bar(address); bar && !bar->id.empty()) {
    const std::string& id = bar->id;
    return id.substr(0, id.find(':'));
  }
  const size_t colon = address.find(':');
  if (colon != std::string_view::npos && colon > 1) {
    const std::string scheme = ascii_lower(address.substr(0, colon));
    if (std::all_of(scheme.begin(), scheme.end(), [](char c) {
          return std::isalnum(static_cast<unsigned char>(c)) || c == '+' ||
                 c == '-' || c == '.';
        }))
      return scheme;
  }
  return "file";
}

MessageOrders parse_message_orders(std::string_view text) {
  MessageOrders out;
  while (!text.empty()) {
    const size_t comma = text.find(',');
    std::string_view item = text.substr(0, comma);
    text = comma == std::string_view::npos ? std::string_view{} : text.substr(comma + 1);
    trim_ascii(item);
    const size_t colon = item.rfind(':');
    if (colon == std::string_view::npos || colon == 0) continue;
    if (auto o = message_order_from(item.substr(colon + 1)))
      out[std::string(item.substr(0, colon))] = *o;
  }
  return out;
}

std::string format_message_orders(const MessageOrders& orders) {
  std::string out;
  for (const auto& [key, order] : orders) {
    if (key.empty() || key.find_first_of(",:") != std::string::npos) continue;
    if (!out.empty()) out += ',';
    out += key;
    out += ':';
    out += message_order_name(order);
  }
  return out;
}

}  // namespace xanatoo
