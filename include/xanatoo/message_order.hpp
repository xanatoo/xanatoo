// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

// Message order (docs/dev/CONTENT.md "Message order"): the reader's choice
// of how the posts of a Thread follow each other — as the service served
// them, by date either way, by score or by author. Pure: a document system
// over the normalized Thread / Message markup, so it is the same for every
// service and for threads mixing several of them.
//
// Split of responsibilities:
//   - A service client picks *which* posts come (its own sort / filter:
//     HN Top vs New, Reddit Hot vs Top; the service strip's rows) and
//     emits them in the service's order — the "As Served" order.
//   - It annotates each post with the normalized keys: author (Message src
//     / rel author), date (an ISO `datetime`), score (rel score) and
//     pinned (rel pinned).
//   - This module rearranges the items of each Thread by those keys. Reply
//     trees (Message alt = in-reply-to) stay intact: siblings are ordered
//     among themselves, replies stay under their parent. Pinned items stay
//     on top. Non-item children (title, "12 comments" heading) keep their
//     slots.

#include "xanatoo/types.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace xanatoo {

enum class MessageOrder : uint8_t { Source, Newest, Oldest, Score, Author };

inline constexpr MessageOrder kMessageOrders[] = {
    MessageOrder::Source, MessageOrder::Newest, MessageOrder::Oldest,
    MessageOrder::Score, MessageOrder::Author};

// "source", "newest", … (view.conf, command arguments).
std::string_view message_order_name(MessageOrder o);
std::optional<MessageOrder> message_order_from(std::string_view name);
// Menu label: "As Served", "Newest First", …
std::string_view message_order_label(MessageOrder o);

// The sort keys of one Thread item (Message, or a listing's Article).
struct MessageKeys {
  std::optional<int64_t> time;  // Unix seconds
  std::optional<double> score;  // leading number of the score field
  std::string author;
  bool pinned = false;
};
MessageKeys message_keys(const Document& doc, NodeId item);

// "42 points" → 42, "1.2K likes" → 1200, "-3" → -3; nullopt without a number.
std::optional<double> parse_score(std::string_view text);
// ISO 8601 instant, or "2024-01-15 12:34[:56] UTC" (taken as UTC).
std::optional<int64_t> parse_message_time(std::string_view text);

// Which orders the document can use: a Thread with two or more items, and
// whether any item carries a date / score / author.
struct MessageOrderSupport {
  bool any = false;
  bool time = false, score = false, author = false;
  bool allows(MessageOrder o) const;
};
MessageOrderSupport message_order_support(const Document& doc);

// Resolve in-reply-to among siblings. Each entry is an index into items,
// or items.size() for a root, missing parent or passage annotation.
std::vector<size_t> reply_parents(const Document& doc,
                                  const std::vector<NodeId>& items);

// Rearrange the items of every Thread; true when anything moved. Source
// order is node-id order (the order the client created the items in).
bool apply_message_order(Document& doc, MessageOrder order);

// The key a remembered order belongs to: the service ("nostr", "reddit",
// "lemmy", "mastodon", "discourse", …; instances share one), else the
// address scheme ("file", "https").
std::string message_order_key(std::string_view address);

// view.conf `message_order=nostr:newest,reddit:score`.
using MessageOrders = std::map<std::string, MessageOrder>;
MessageOrders parse_message_orders(std::string_view text);
std::string format_message_orders(const MessageOrders& orders);

}  // namespace xanatoo
