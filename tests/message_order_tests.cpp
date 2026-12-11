// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// Offline tests for message_order.hpp: sort keys of Thread items, reply
// trees kept intact, pinned items on top, the remembered-order keys and
// their view.conf form. Part of xanatoo_tests.

#include "xanatoo/message_order.hpp"

#include "xanatoo/attribution.hpp"

#include <cstdio>
#include <string>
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
#define EXPECT(c) expect(!!(c), #c, __FILE__, __LINE__)

using xanatoo::Document;
using xanatoo::InlineSpan;
using xanatoo::MessageOrder;
using xanatoo::NodeId;
using xanatoo::NodeKind;

// A Message as the forum helpers make it: header spans [0] author, [1] date
// (with the ISO instant), then a score field.
NodeId message(Document& doc, NodeId thread, const std::string& label,
               const std::string& author, const std::string& iso,
               const std::string& score = {}, const std::string& reply_to = {},
               bool pinned = false) {
  NodeId m = doc.create(NodeKind::Message, thread);
  auto& n = doc.get(m);
  n.label = label;
  n.src = author;
  n.summary = iso.substr(0, 10);
  n.alt = reply_to;
  InlineSpan a;
  a.kind = xanatoo::InlineKind::Strong;
  a.text = author;
  n.spans.push_back(a);
  InlineSpan d;
  d.text = n.summary;
  d.datetime = iso;
  n.spans.push_back(d);
  if (!reply_to.empty()) {
    InlineSpan r;
    r.kind = xanatoo::InlineKind::Link;
    r.href = "#id:" + reply_to;
    n.spans.push_back(r);
  }
  auto field = [&](const std::string& text, std::string_view rel) {
    InlineSpan f;
    f.role = xanatoo::InlineRole::Metadata;
    f.text = text;
    f.rel = std::string(rel);
    doc.get(m).spans.push_back(f);
  };
  if (!score.empty()) field(score, xanatoo::kRelScore);
  if (pinned) field("pinned", xanatoo::kRelPinned);
  return m;
}

std::vector<std::string> labels(const Document& doc, NodeId thread) {
  std::vector<std::string> out;
  for (NodeId c : doc.get(thread).children) {
    const auto& n = doc.get(c);
    out.push_back(n.kind == NodeKind::Message || n.kind == NodeKind::Article
                      ? n.label
                      : "|");
  }
  return out;
}

using L = std::vector<std::string>;

void test_names() {
  for (MessageOrder o : xanatoo::kMessageOrders)
    EXPECT(xanatoo::message_order_from(xanatoo::message_order_name(o)) == o);
  EXPECT(!xanatoo::message_order_from("sideways"));
  EXPECT(xanatoo::message_order_label(MessageOrder::Newest) == "Newest First");
}

void test_parsers() {
  EXPECT(xanatoo::parse_score("42 points") == 42.0);
  EXPECT(xanatoo::parse_score("1.2K likes") == 1200.0);
  EXPECT(xanatoo::parse_score("3M") == 3e6);
  EXPECT(xanatoo::parse_score("-3 votes") == -3.0);
  EXPECT(xanatoo::parse_score("1,234 points") == 1234.0);
  EXPECT(xanatoo::parse_score("12 kudos") == 12.0);  // 'k' of a word: no suffix
  EXPECT(!xanatoo::parse_score("no score"));
  EXPECT(xanatoo::parse_message_time("2024-01-15T12:34:56Z") == 1705322096);
  EXPECT(xanatoo::parse_message_time("2024-01-15 12:34 UTC") == 1705322040);
  EXPECT(xanatoo::parse_message_time("2024-01-15 12:34:56") == 1705322096);
  EXPECT(xanatoo::parse_message_time("2024-01-15") == 1705276800);
  EXPECT(!xanatoo::parse_message_time("yesterday"));
  EXPECT(!xanatoo::parse_message_time("2024-01-15 12:34 CET"));
}

void test_flat_orders() {
  Document doc;
  NodeId root = doc.create(NodeKind::Document);
  doc.root = root;
  NodeId thread = doc.create(NodeKind::Thread, root);
  message(doc, thread, "a", "carol", "2024-01-02T00:00:00Z", "5 points");
  message(doc, thread, "b", "alice", "2024-01-03T00:00:00Z", "1.5K points");
  message(doc, thread, "c", "Bob", "2024-01-01T00:00:00Z");
  message(doc, thread, "d", "alice", "2024-01-01T12:00:00Z", "7 points");

  const auto support = xanatoo::message_order_support(doc);
  EXPECT(support.any && support.time && support.score && support.author);

  EXPECT(xanatoo::apply_message_order(doc, MessageOrder::Newest));
  EXPECT((labels(doc, thread) == L{"b", "a", "d", "c"}));
  xanatoo::apply_message_order(doc, MessageOrder::Oldest);
  EXPECT((labels(doc, thread) == L{"c", "d", "a", "b"}));
  // Without a score last, in served order.
  xanatoo::apply_message_order(doc, MessageOrder::Score);
  EXPECT((labels(doc, thread) == L{"b", "d", "a", "c"}));
  // Case-insensitive; one author's posts oldest first.
  xanatoo::apply_message_order(doc, MessageOrder::Author);
  EXPECT((labels(doc, thread) == L{"d", "b", "c", "a"}));
  // Back to the order the client made them in; again changes nothing.
  EXPECT(xanatoo::apply_message_order(doc, MessageOrder::Source));
  EXPECT((labels(doc, thread) == L{"a", "b", "c", "d"}));
  EXPECT(!xanatoo::apply_message_order(doc, MessageOrder::Source));
}

void test_reply_tree() {
  // A discussion: the story, a heading, replies two levels deep.
  Document doc;
  NodeId root = doc.create(NodeKind::Document);
  doc.root = root;
  NodeId thread = doc.create(NodeKind::Thread, root);
  message(doc, thread, "op", "op", "2024-01-01T00:00:00Z");
  doc.create(NodeKind::Header, thread);  // "3 comments"
  message(doc, thread, "r1", "x", "2024-01-02T00:00:00Z", {}, "op");
  message(doc, thread, "r1a", "y", "2024-01-05T00:00:00Z", {}, "r1");
  message(doc, thread, "r1b", "z", "2024-01-06T00:00:00Z", {}, "r1");
  message(doc, thread, "r2", "w", "2024-01-03T00:00:00Z", {}, "#op");

  xanatoo::apply_message_order(doc, MessageOrder::Newest);
  // The story stays first, the heading in its slot, replies under parents.
  EXPECT((labels(doc, thread) == L{"op", "|", "r2", "r1", "r1b", "r1a"}));
  xanatoo::apply_message_order(doc, MessageOrder::Source);
  EXPECT((labels(doc, thread) == L{"op", "|", "r1", "r1a", "r1b", "r2"}));

  // A reply cycle (bad data) loses no item.
  doc.get(doc.get(thread).children[0]).alt = "r1";
  xanatoo::apply_message_order(doc, MessageOrder::Oldest);
  EXPECT(labels(doc, thread).size() == 6);
}

void test_pinned() {
  Document doc;
  NodeId root = doc.create(NodeKind::Document);
  doc.root = root;
  NodeId thread = doc.create(NodeKind::Thread, root);
  message(doc, thread, "old", "mod", "2020-01-01T00:00:00Z", {}, {}, true);
  message(doc, thread, "x", "a", "2024-01-01T00:00:00Z");
  message(doc, thread, "y", "b", "2024-02-01T00:00:00Z");
  EXPECT(xanatoo::message_keys(doc, doc.get(thread).children[0]).pinned);
  xanatoo::apply_message_order(doc, MessageOrder::Newest);
  EXPECT((labels(doc, thread) == L{"old", "y", "x"}));
  xanatoo::apply_message_order(doc, MessageOrder::Oldest);
  EXPECT((labels(doc, thread) == L{"old", "x", "y"}));
}

void test_listing_entries() {
  // A ranked listing: Articles with a Metadata record of fields.
  Document doc;
  NodeId root = doc.create(NodeKind::Document);
  doc.root = root;
  NodeId thread = doc.create(NodeKind::Thread, root);
  auto entry = [&](const std::string& label, const std::string& points,
                   const std::string& who, const std::string& iso) {
    NodeId a = doc.create(NodeKind::Article, thread);
    doc.get(a).label = label;
    NodeId meta = doc.create(NodeKind::Metadata, a);
    auto field = [&](const std::string& text, std::string_view rel,
                     const std::string& dt = {}) {
      InlineSpan f;
      f.role = xanatoo::InlineRole::Metadata;
      f.text = text;
      f.rel = std::string(rel);
      f.datetime = dt;
      doc.get(meta).spans.push_back(f);
    };
    field(points, xanatoo::kRelScore);
    field(who, xanatoo::kRelAuthor);
    field(iso.substr(0, 10), xanatoo::kRelPublished, iso);
  };
  entry("1", "10 points", "zed", "2024-03-01T00:00:00Z");
  entry("2", "300 points", "amy", "2024-01-01T00:00:00Z");
  entry("3", "42 points", "max", "2024-02-01T00:00:00Z");
  const auto k = xanatoo::message_keys(doc, doc.get(thread).children[1]);
  EXPECT(k.score == 300.0 && k.author == "amy" && k.time.has_value());
  xanatoo::apply_message_order(doc, MessageOrder::Score);
  EXPECT((labels(doc, thread) == L{"2", "3", "1"}));
  xanatoo::apply_message_order(doc, MessageOrder::Newest);
  EXPECT((labels(doc, thread) == L{"1", "3", "2"}));
  xanatoo::apply_message_order(doc, MessageOrder::Author);
  EXPECT((labels(doc, thread) == L{"2", "3", "1"}));
}

void test_support() {
  Document doc;
  NodeId root = doc.create(NodeKind::Document);
  doc.root = root;
  NodeId thread = doc.create(NodeKind::Thread, root);
  message(doc, thread, "one", "a", "2024-01-01T00:00:00Z");
  EXPECT(!xanatoo::message_order_support(doc).any);  // one post: nothing to order
  message(doc, thread, "two", "b", "2024-01-02T00:00:00Z");
  const auto s = xanatoo::message_order_support(doc);
  EXPECT(s.any && s.time && !s.score);
  EXPECT(s.allows(MessageOrder::Newest) && !s.allows(MessageOrder::Score));
}

void test_keys_and_config() {
  EXPECT(xanatoo::message_order_key("nostr:note1abc") == "nostr");
  EXPECT(xanatoo::message_order_key("lemmy:lemmy.ml/c/linux") == "lemmy");
  EXPECT(xanatoo::message_order_key("/home/me/notes.md") == "file");
  EXPECT(xanatoo::message_order_key("https://example.org/forum") == "https");

  const auto m = xanatoo::parse_message_orders(
      "nostr:newest, reddit:score,bad,lemmy:sideways,:oldest");
  EXPECT(m.size() == 2);
  EXPECT(m.at("nostr") == MessageOrder::Newest);
  EXPECT(m.at("reddit") == MessageOrder::Score);
  EXPECT(xanatoo::format_message_orders(m) == "nostr:newest,reddit:score");
  EXPECT(xanatoo::parse_message_orders(xanatoo::format_message_orders(m)) == m);
}

}  // namespace

void test_message_order(int& passed, int& failed) {
  test_names();
  test_parsers();
  test_flat_orders();
  test_reply_tree();
  test_pinned();
  test_listing_entries();
  test_support();
  test_keys_and_config();
  passed += g_passed;
  failed += g_failed;
}
