// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// Offline tests for authors and dates (attribution.hpp, docs/AUTHORS.md).
// Part of xanatoo_tests (test_attribution is called from unit_tests.cpp).

#include "xanatoo/attribution.hpp"
#include "xanatoo/nostr.hpp"
#include "xanatoo/parse.hpp"
#include "xanatoo/util.hpp"

#include <algorithm>
#include <cstdio>
#include <string>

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
}  // namespace

#define EXPECT(c) expect(!!(c), #c, __FILE__, __LINE__)
#define EXPECT_EQ(a, b) expect((a) == (b), #a " == " #b, __FILE__, __LINE__)

using namespace xanatoo;

namespace {

InlineSpan author(std::string name, std::string ref = {}) {
  InlineSpan s;
  s.kind = ref.empty() ? InlineKind::Text : InlineKind::Link;
  s.text = std::move(name);
  s.href = std::move(ref);
  s.rel = std::string(kRelAuthor);
  return s;
}

InlineSpan published(std::string dt) {
  InlineSpan s;
  s.text = dt;
  s.datetime = std::move(dt);
  s.rel = std::string(kRelPublished);
  return s;
}

NodeId byline(Document& doc, NodeId parent, std::vector<InlineSpan> spans) {
  NodeId m = doc.create(NodeKind::Metadata, parent);
  doc.get(m).spans = std::move(spans);
  return m;
}

const std::vector<InlineSpan>& doc_first_spans(const Document& d) {
  return d.get(d.get(d.root).children.at(0)).spans;
}

NodeId para(Document& doc, NodeId parent, const std::string& text) {
  NodeId p = doc.create(NodeKind::Paragraph, parent);
  doc.append_text(p, text);
  return p;
}

void test_scoping() {
  Document doc;
  doc.root = doc.create(NodeKind::Document);
  NodeId art = doc.create(NodeKind::Article, doc.root);
  byline(doc, art, {author("Alice", "hn:user?id=alice"), published("2026-12-01")});
  NodeId intro = doc.create(NodeKind::Section, art);
  NodeId p1 = para(doc, intro, "by Alice");
  NodeId bob_sec = doc.create(NodeKind::Section, art);
  byline(doc, bob_sec, {author("Bob")});
  NodeId sub = doc.create(NodeKind::Section, bob_sec);
  NodeId p2 = para(doc, sub, "by Bob");

  Attribution a = attribution_of(doc, p1);
  EXPECT_EQ(a.authors.size(), 1u);
  EXPECT_EQ(a.authors[0].ref, "hn:user?id=alice");
  EXPECT_EQ(a.authors[0].name, "Alice");
  EXPECT_EQ(a.source, art);
  EXPECT_EQ(a.published, "2026-12-01");
  EXPECT_EQ(a.date_source, art);
  EXPECT(!a.quoted);

  Attribution b = attribution_of(doc, p2);
  EXPECT_EQ(b.authors.size(), 1u);
  EXPECT_EQ(b.authors[0].name, "Bob");
  EXPECT(b.authors[0].ref.empty());
  EXPECT_EQ(b.source, bob_sec);
  // Dates are not inherited past the node that names the authors.
  EXPECT(b.published.empty());

  // own_attribution only reads the node itself.
  EXPECT(!own_attribution(doc, intro).known());
  EXPECT(own_attribution(doc, art).known());
}

void test_boundaries() {
  Document doc;
  doc.root = doc.create(NodeKind::Document);
  doc.meta.author = "Feed Owner";
  NodeId feed = doc.create(NodeKind::Section, doc.root);
  NodeId entry = doc.create(NodeKind::Article, feed);
  NodeId p = para(doc, entry, "entry without a byline");
  // The Article is a boundary: the document's author does not pass it.
  EXPECT(!attribution_of(doc, p).known());
  // Outside articles the document author applies.
  NodeId loose = para(doc, feed, "loose");
  Attribution l = attribution_of(doc, loose);
  EXPECT_EQ(l.authors.size(), 1u);
  EXPECT_EQ(l.authors[0].name, "Feed Owner");
  EXPECT_EQ(l.source, doc.root);

  // A quote inside an attributed article is not by the article's author.
  NodeId art = doc.create(NodeKind::Article, doc.root);
  byline(doc, art, {author("Alice")});
  NodeId q = doc.create(NodeKind::BlockQuote, art);
  NodeId qp = para(doc, q, "quoted");
  Attribution qa = attribution_of(doc, qp);
  EXPECT(!qa.known());
  EXPECT(qa.quoted);
  // … unless the quote names its own.
  byline(doc, q, {author("Bob", "hn:user?id=bob")});
  qa = attribution_of(doc, qp);
  EXPECT_EQ(qa.authors.size(), 1u);
  EXPECT_EQ(qa.authors[0].name, "Bob");
  EXPECT_EQ(qa.source, q);
}

void test_messages() {
  Document doc;
  doc.root = doc.create(NodeKind::Document);
  NodeId thread = doc.create(NodeKind::Thread, doc.root);
  NodeId m = doc.create(NodeKind::Message, thread);
  doc.get(m).src = "mort96";
  doc.get(m).spans.resize(2);
  doc.get(m).spans[0].kind = InlineKind::Link;
  doc.get(m).spans[0].href = "https://news.ycombinator.com/user?id=mort96";
  doc.get(m).spans[1].kind = InlineKind::Link;
  doc.get(m).spans[1].datetime = "2026-11-30T09:12:00Z";
  NodeId p = para(doc, m, "body");
  Attribution a = attribution_of(doc, p);
  EXPECT_EQ(a.authors.size(), 1u);
  EXPECT_EQ(a.authors[0].ref, "hn:user?id=mort96");
  EXPECT_EQ(a.authors[0].name, "mort96");
  EXPECT_EQ(a.published, "2026-11-30T09:12:00Z");
  EXPECT_EQ(a.source, m);

  // Deleted accounts are no agent, and the message stays a boundary.
  NodeId gone = doc.create(NodeKind::Message, thread);
  doc.get(gone).src = "[deleted]";
  NodeId gp = para(doc, gone, "gone");
  EXPECT(!attribution_of(doc, gp).known());

  // Mail From: gives a mailto: ref; the shown date is not a datetime.
  NodeId mail = doc.create(NodeKind::Message, thread);
  doc.get(mail).src = "\"Ada Lovelace\" <ada@Example.ORG>";
  doc.get(mail).summary = "Yesterday";
  Attribution ma = own_attribution(doc, mail);
  EXPECT_EQ(ma.authors.size(), 1u);
  EXPECT_EQ(ma.authors[0].name, "Ada Lovelace");
  EXPECT_EQ(ma.authors[0].ref, "mailto:ada@example.org");
  EXPECT(ma.published.empty());
}

void test_multiple_and_dedup() {
  Document doc;
  doc.root = doc.create(NodeKind::Document);
  NodeId art = doc.create(NodeKind::Article, doc.root);
  byline(doc, art, {author("Alice", "hn:user?id=alice"),
                    author("Alice again", "https://news.ycombinator.com/user?id=alice"),
                    author("Bob")});
  Attribution a = own_attribution(doc, art);
  EXPECT_EQ(a.authors.size(), 2u);
  EXPECT_EQ(a.authors[0].name, "Alice");
  EXPECT_EQ(a.authors[1].name, "Bob");
}

void test_records() {
  Node meta;
  meta.kind = NodeKind::Metadata;
  meta.spans = {author("mort96", "hn:user?id=mort96"), InlineSpan{}, published("2026")};
  meta.spans[1].text = " ";
  EXPECT(metadata_is_record(meta));
  InlineSpan score;
  score.role = InlineRole::Metadata;
  score.rel = "score";
  score.text = "312 points";
  meta.spans.push_back(score);
  InlineSpan link;
  link.kind = InlineKind::Link;
  link.href = "hn:item?id=42";
  link.text = "87 comments";
  meta.spans.push_back(link);
  EXPECT(metadata_is_record(meta));
  InlineSpan prose;
  prose.text = "Notes by ";
  meta.spans.insert(meta.spans.begin(), prose);
  EXPECT(!metadata_is_record(meta));
  Node empty;
  empty.kind = NodeKind::Metadata;
  EXPECT(!metadata_is_record(empty));
  EXPECT(record_glue(empty).before.empty());

  // The glue: "by" after another field, ", " between authors, " · " else.
  Node hn;
  hn.kind = NodeKind::Metadata;
  hn.spans = {score, author("a", "hn:user?id=a"), author("b"), published("Nov 30"), link};
  EXPECT_EQ(record_text(hn), "312 points by a, b \u00b7 Nov 30 \u00b7 87 comments");
  Node first;
  first.kind = NodeKind::Metadata;
  first.spans = {author("Ann"), InlineSpan{}, published("2026")};
  first.spans[1].text = "\n  ";
  EXPECT_EQ(record_text(first), "by Ann \u00b7 2026");
  EXPECT(!record_glue(first).shown[1]);
  Document d = parse_xml("<doc><metadata><author>Ann</author> "
                         "<published datetime=\"2026\">2026</published></metadata></doc>");
  EXPECT(serialize_plain_text(d).find("by Ann \u00b7 2026") != std::string::npos);
  EXPECT(serialize_gemtext(d).find("by Ann \u00b7 2026") != std::string::npos);
}

void test_canonical_refs() {
  EXPECT_EQ(canonical_agent_ref("https://news.ycombinator.com/user?id=Mort96"),
            "hn:user?id=Mort96");
  EXPECT_EQ(canonical_agent_ref("hn:user?id=mort96"), "hn:user?id=mort96");
  EXPECT_EQ(canonical_agent_ref("https://old.reddit.com/user/SomeOne/"),
            "https://www.reddit.com/user/someone");
  EXPECT_EQ(canonical_agent_ref("https://www.reddit.com/u/SomeOne"),
            "https://www.reddit.com/user/someone");
  EXPECT_EQ(canonical_agent_ref("mailto:Ada@Example.ORG"), "mailto:Ada@example.org");
  const std::string hex(64, 'a');
  const std::string npub = "nostr:" + nostr_bech32("npub", hex);
  EXPECT(npub.size() > 10);
  EXPECT_EQ(canonical_agent_ref("nostr:" + hex), npub);
  EXPECT_EQ(canonical_agent_ref("nostr:" + std::string(64, 'A')), npub);
  EXPECT_EQ(canonical_agent_ref(npub.substr(6)), npub);
  EXPECT_EQ(canonical_agent_ref(npub), npub);
  // No generic normalization.
  EXPECT_EQ(canonical_agent_ref("https://Example.org/@Bob/"), "https://Example.org/@Bob/");
  EXPECT_EQ(agent_key({"", " Ada "}), "name:Ada");
  EXPECT_EQ(agent_key({"https://news.ycombinator.com/user?id=x", "x"}), "hn:user?id=x");
}

void test_xml_syntax() {
  const std::string src =
      "<doc><article><metadata>"
      "<author ref=\"hn:user?id=mort96\">mort96</author> "
      "<author>Ada</author> "
      "<published datetime=\"2026-11-30\" href=\"hn:item?id=1\">Nov 30</published> "
      "<updated datetime=\"2026-12-01\">Dec 1</updated>"
      "</metadata><p>Body</p></article></doc>";
  Document doc = parse_xml(src);
  NodeId art = doc.get(doc.root).children.at(0);
  NodeId meta = doc.get(art).children.at(0);
  const auto& spans = doc.get(meta).spans;
  EXPECT(metadata_is_record(doc.get(meta)));
  EXPECT_EQ(spans.at(0).kind, InlineKind::Link);
  EXPECT_EQ(spans.at(0).href, "hn:user?id=mort96");
  EXPECT_EQ(spans.at(0).rel, "author");
  EXPECT_EQ(spans.at(2).kind, InlineKind::Text);
  EXPECT_EQ(spans.at(2).rel, "author");
  EXPECT_EQ(spans.at(4).kind, InlineKind::Link);
  EXPECT_EQ(spans.at(4).href, "hn:item?id=1");
  EXPECT_EQ(spans.at(4).datetime, "2026-11-30");
  Attribution a = attribution_of(doc, doc.get(art).children.at(1));
  EXPECT_EQ(a.authors.size(), 2u);
  EXPECT_EQ(a.published, "2026-11-30");
  EXPECT_EQ(a.updated, "2026-12-01");
  const std::string out = serialize_xml(doc);
  EXPECT(out.find("<author ref=\"hn:user?id=mort96\">mort96</author>") != std::string::npos);
  EXPECT(out.find("<author>Ada</author>") != std::string::npos);
  EXPECT(out.find("<published href=\"hn:item?id=1\" datetime=\"2026-11-30\">") != std::string::npos ||
         out.find("<published datetime=\"2026-11-30\" href=\"hn:item?id=1\">") != std::string::npos);
  EXPECT(out.find("rel=") == std::string::npos);
  EXPECT_EQ(serialize_xml(parse_xml(out)), out);
  // Extra rel tokens survive; a plain <a rel="author"> is written as <author>.
  Document d2 = parse_xml(
      "<doc><p><author ref=\"x:y\" rel=\"me\">Y</author></p></doc>");
  EXPECT_EQ(d2.get(d2.get(d2.root).children.at(0)).spans.at(0).rel, "author me");
  EXPECT(serialize_xml(d2).find("<author ref=\"x:y\" rel=\"me\">Y</author>") != std::string::npos);
}

void test_markdown_syntax() {
  const std::string src =
      ":::metadata\n"
      "[mort96](hn:user?id=mort96){rel=author} [Ada]{rel=author} "
      "[Nov 30](hn:item?id=1){rel=published datetime=2026-11-30}\n"
      ":::\n\nBody with [glossary](#g){rel=glossary} link.\n";
  Document doc = parse_markup(src);
  NodeId meta = doc.get(doc.root).children.at(0);
  EXPECT_EQ(doc.get(meta).kind, NodeKind::Metadata);
  const auto& sp = doc.get(meta).spans;
  EXPECT_EQ(sp.size(), 5u);
  EXPECT_EQ(sp.at(0).kind, InlineKind::Link);
  EXPECT_EQ(sp.at(0).rel, "author");
  EXPECT_EQ(sp.at(2).kind, InlineKind::Text);
  EXPECT_EQ(sp.at(2).text, "Ada");
  EXPECT_EQ(sp.at(2).rel, "author");
  EXPECT_EQ(sp.at(4).datetime, "2026-11-30");
  EXPECT_EQ(sp.at(4).rel, "published");
  EXPECT(metadata_is_record(doc.get(meta)));
  Attribution a = own_attribution(doc, doc.root);
  EXPECT_EQ(a.authors.size(), 2u);
  EXPECT_EQ(a.published, "2026-11-30");
  const std::string out = serialize_markup(doc);
  EXPECT(out.find("[Ada]{rel=author}") != std::string::npos);
  EXPECT(out.find("{rel=published datetime=2026-11-30}") != std::string::npos);
  EXPECT(out.find("{rel=glossary}") != std::string::npos);
  EXPECT_EQ(serialize_markup(parse_markup(out)), out);
  // Older multi-token rel and quoted values.
  Document d2 = parse_markup("[x](y){rel=a b} [z]{rel=\"c d\" datetime=2026}\n");
  const auto& s2 = doc_first_spans(d2);
  EXPECT_EQ(s2.at(0).rel, "a b");
  EXPECT_EQ(s2.at(2).rel, "c d");
  EXPECT_EQ(s2.at(2).datetime, "2026");
  EXPECT(serialize_markup(d2).find("[z]{rel=\"c d\" datetime=2026}") != std::string::npos);
  // Brackets without attributes stay text.
  Document d3 = parse_markup("see [note]{.class} here\n");
  EXPECT(doc_first_spans(d3).at(0).rel.empty());
}

void test_sexpr_syntax() {
  Document doc = parse_sexpr(
      "(document (article (metadata (author :ref \"hn:user?id=x\" \"x\") \" \" "
      "(author \"Ada\") (published :datetime \"2026-11-30\" \"Nov 30\")) "
      "(p \"Body\")))");
  NodeId art = doc.get(doc.root).children.at(0);
  NodeId meta = doc.get(art).children.at(0);
  EXPECT_EQ(doc.get(meta).kind, NodeKind::Metadata);
  Attribution a = attribution_of(doc, doc.get(art).children.at(1));
  EXPECT_EQ(a.authors.size(), 2u);
  EXPECT_EQ(a.authors.at(0).ref, "hn:user?id=x");
  EXPECT_EQ(a.authors.at(1).name, "Ada");
  EXPECT_EQ(a.published, "2026-11-30");
  EXPECT(metadata_is_record(doc.get(meta)));
  EXPECT(serialize_xml(doc).find("<author ref=\"hn:user?id=x\">x</author>") != std::string::npos);
}

}  // namespace

static void test_nodes_by_agent() {
  Document doc;
  doc.root = doc.create(NodeKind::Document);
  NodeId thread = doc.create(NodeKind::Thread, doc.root);
  auto message = [&](NodeId parent, const std::string& user) {
    NodeId m = doc.create(NodeKind::Message, parent);
    doc.get(m).src = user;
    doc.get(m).spans.resize(1);
    doc.get(m).spans[0].kind = InlineKind::Link;
    doc.get(m).spans[0].href = "https://news.ycombinator.com/user?id=" + user;
    para(doc, m, "text");
    return m;
  };
  NodeId a1 = message(thread, "ann");
  NodeId b1 = message(a1, "bo");
  NodeId a2 = message(b1, "ann");
  NodeId a3 = message(thread, "ann");
  EXPECT_EQ(nodes_by_agent(doc, "hn:user?id=ann"), (std::vector<NodeId>{a1, a2, a3}));
  EXPECT_EQ(nodes_by_agent(doc, "hn:user?id=bo"), (std::vector<NodeId>{b1}));
  EXPECT(nodes_by_agent(doc, "hn:user?id=cy").empty());
  EXPECT(nodes_by_agent(doc, "").empty());
}

static void test_text_nodes_by_agent() {
  Document doc;
  doc.root = doc.create(NodeKind::Document);
  NodeId thread = doc.create(NodeKind::Thread, doc.root);
  std::vector<NodeId> paras;
  auto message = [&](NodeId parent, const std::string& user) {
    NodeId m = doc.create(NodeKind::Message, parent);
    doc.get(m).src = user;
    doc.get(m).spans.resize(1);
    doc.get(m).spans[0].kind = InlineKind::Link;
    doc.get(m).spans[0].href = "https://news.ycombinator.com/user?id=" + user;
    paras.push_back(para(doc, m, "text by " + user));
    return m;
  };
  NodeId a1 = message(thread, "ann");
  NodeId quote = doc.create(NodeKind::BlockQuote, a1);
  NodeId quoted = para(doc, quote, "someone else");
  NodeId b1 = message(a1, "bo");
  message(b1, "ann");
  message(thread, "ann");
  const auto has = [](const std::vector<NodeId>& v, NodeId id) {
    return std::find(v.begin(), v.end(), id) != v.end();
  };
  const auto ann = text_nodes_by_agent(doc, "hn:user?id=ann");
  EXPECT(has(ann, paras[0]) && has(ann, paras[2]) && has(ann, paras[3]));
  // Not the nested reply by someone else, nor the quotation.
  EXPECT(!has(ann, paras[1]) && !has(ann, quoted));
  // Document order, every entry a text node.
  std::vector<NodeId> all;
  collect_text_nodes(doc, doc.root, all);
  std::vector<NodeId> ordered;
  for (NodeId id : all)
    if (has(ann, id)) ordered.push_back(id);
  EXPECT_EQ(ann, ordered);
  const auto bo = text_nodes_by_agent(doc, "hn:user?id=bo");
  EXPECT(has(bo, paras[1]) && !has(bo, paras[0]) && !has(bo, paras[2]));
  EXPECT(text_nodes_by_agent(doc, "hn:user?id=cy").empty());
  EXPECT(text_nodes_by_agent(doc, "").empty());
}

static void test_quotes_and_transclusion() {
  Document doc;
  doc.root = doc.create(NodeKind::Document);
  NodeId thread = doc.create(NodeKind::Thread, doc.root);
  auto message = [&](NodeId parent, const std::string& user) {
    NodeId m = doc.create(NodeKind::Message, parent);
    doc.get(m).src = user;
    doc.get(m).spans.resize(1);
    doc.get(m).spans[0].kind = InlineKind::Link;
    doc.get(m).spans[0].href = "https://news.ycombinator.com/user?id=" + user;
    return m;
  };
  NodeId a = message(thread, "ann");
  para(doc, a, "The quick brown fox jumps over the lazy dog every morning.");
  NodeId b = message(a, "bo");
  NodeId q = doc.create(NodeKind::BlockQuote, b);
  doc.append_text(q, "quick brown fox jumps over the lazy dog");
  NodeId reply = para(doc, b, "I doubt that.");
  NodeId u = doc.create(NodeKind::BlockQuote, b);
  doc.append_text(u, "Something nobody here wrote at all, really.");

  // Without links a quote is by nobody known; the speaker is the quoter.
  Attribution plain = attribution_of(doc, q);
  EXPECT(!plain.known());
  EXPECT(plain.quoted);
  Attribution speaker = speaker_attribution(doc, q, plain);
  EXPECT_EQ(speaker.authors.at(0).name, "bo");

  // The quote link names the quoted message's author.
  const auto links = find_quote_links(doc);
  EXPECT_EQ(links.size(), 1u);
  Attribution linked = attribution_at(doc, Caret{q, 0, 3}, links);
  EXPECT_EQ(linked.authors.size(), 1u);
  EXPECT_EQ(linked.authors.at(0).name, "ann");
  EXPECT(linked.quoted);
  EXPECT_EQ(attribution_at(doc, Caret{reply, 0, 0}, links).authors.at(0).name, "bo");
  Attribution unlinked = attribution_at(doc, Caret{u, 0, 0}, links);
  EXPECT(!unlinked.known());
  EXPECT_EQ(speaker_attribution(doc, u, unlinked).authors.at(0).name, "bo");
  // A known author is never replaced by the speaker.
  EXPECT_EQ(speaker_attribution(doc, q, linked).authors.at(0).name, "ann");

  // A same-document include is by the source passage's author.
  Document d2;
  d2.root = d2.create(NodeKind::Document);
  NodeId art = d2.create(NodeKind::Article, d2.root);
  byline(d2, art, {author("Cy")});
  para(d2, art, "Kernel");
  NodeId other = d2.create(NodeKind::Article, d2.root);
  byline(d2, other, {author("Di")});
  NodeId inc = d2.create(NodeKind::Transclude, other);
  d2.get(inc).src = "#Kernel";
  Attribution t = attribution_of(d2, inc);
  EXPECT_EQ(t.authors.size(), 1u);
  EXPECT_EQ(t.authors.at(0).name, "Cy");
  d2.get(inc).src = "Kernel";  // a bare anchor is local first
  EXPECT_EQ(attribution_of(d2, inc).authors.at(0).name, "Cy");

  // An include of another file is by that file's author, never the host's.
  Document ext;
  ext.root = ext.create(NodeKind::Document);
  ext.meta.author = "Eve";
  NodeId ea = ext.create(NodeKind::Article, ext.root);
  byline(ext, ea, {author("Fay"), published("2025-04-01")});
  para(ext, ea, "Shell");
  para(ext, ext.root, "Loose");
  std::string asked;
  const IncludeLoader load = [&](const std::string& path) -> const Document* {
    asked = path;
    return path == "other.md" ? &ext : nullptr;
  };
  d2.get(inc).src = "other.md#Shell";
  Attribution x = attribution_of(d2, inc, load);
  EXPECT_EQ(asked, "other.md");
  EXPECT_EQ(x.authors.size(), 1u);
  EXPECT_EQ(x.authors.at(0).name, "Fay");
  EXPECT_EQ(x.published, "2025-04-01");
  EXPECT_EQ(x.source, inc);
  EXPECT_EQ(x.date_source, inc);
  EXPECT_EQ(attribution_at(d2, Caret{inc, 0, 0}, {}, load).authors.at(0).name, "Fay");
  d2.get(inc).src = "other.md";  // the whole file: its document author
  EXPECT_EQ(attribution_of(d2, inc, load).authors.at(0).name, "Eve");
  d2.get(inc).src = "other.md#Loose";
  EXPECT_EQ(attribution_of(d2, inc, load).authors.at(0).name, "Eve");
  d2.get(inc).src = "missing.md#Shell";
  EXPECT(!attribution_of(d2, inc, load).known());
  d2.get(inc).src = "other.md#Shell";
  EXPECT(!attribution_of(d2, inc).known());  // no loader
}

static void test_agent_message_url() {
  EXPECT_EQ(agent_message_url(Agent{"mailto:ann@example.org", "Ann"}), "mailto:ann@example.org");
  EXPECT_EQ(agent_message_url(Agent{"mailto:", ""}), "");
  EXPECT_EQ(agent_message_url(Agent{"matrix:u/alice:example.org", "Alice"}),
            "https://matrix.to/#/@alice:example.org");
  EXPECT_EQ(agent_message_url(Agent{"matrix:r/room:example.org", ""}), "");
  EXPECT_EQ(agent_message_url(Agent{"https://news.ycombinator.com/user?id=pg", "pg"}), "");
}

void test_attribution(int& passed, int& failed) {
  test_agent_message_url();
  test_nodes_by_agent();
  test_text_nodes_by_agent();
  test_quotes_and_transclusion();
  test_scoping();
  test_boundaries();
  test_messages();
  test_multiple_and_dedup();
  test_records();
  test_canonical_refs();
  test_xml_syntax();
  test_markdown_syntax();
  test_sexpr_syntax();
  passed += g_passed;
  failed += g_failed;
}
