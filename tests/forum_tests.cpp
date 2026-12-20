// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// Offline tests for the forum clients (forums.hpp): refs and their web
// forms, and the document mappers fed with cut-down recorded API replies.
// Part of xanatoo_tests (test_forums is called from unit_tests.cpp).

#include "xanatoo/attribution.hpp"
#include "xanatoo/forums.hpp"
#include "xanatoo/forge.hpp"
#include "xanatoo/native.hpp"
#include "xanatoo/page_links.hpp"
#include "xanatoo/gallery.hpp"
#include "xanatoo/json_dom.hpp"
#include "xanatoo/layout.hpp"
#include "xanatoo/service_bar.hpp"
#include "xanatoo/search.hpp"
#include "xanatoo/subscriptions.hpp"
#include "xanatoo/util.hpp"

#include <cstdio>
#include <string>
#include <string_view>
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
}  // namespace

#define EXPECT(c) expect(!!(c), #c, __FILE__, __LINE__)
#define EXPECT_EQ(a, b) expect((a) == (b), #a " == " #b, __FILE__, __LINE__)

using namespace xanatoo;

namespace {

Json parse(std::string_view text) {
  auto j = json_parse(text);
  EXPECT(j.has_value());
  return j ? *j : Json{};
}

ForumRef ref(std::string_view s) {
  auto r = parse_forum_ref(s);
  EXPECT(r.has_value());
  return r ? *r : ForumRef{};
}

std::string all_text(const Document& d) {
  std::string out;
  for (const Node& n : d.nodes) {
    for (const InlineSpan& s : n.spans) out += s.text + "|";
    out += n.src + "|";
  }
  return out;
}

// A link of the address's service strip.
bool bar_has(std::string_view address, std::string_view href) {
  const auto bar = service_bar(address);
  if (!bar) return false;
  for (const ServiceRow& row : bar->rows)
    for (const ServiceLink& l : row.links)
      if (l.ref == href) return true;
  return false;
}

// Text of the strip's current links, "|"-joined.
std::string bar_current(std::string_view address) {
  std::string out;
  if (const auto bar = service_bar(address))
    for (const ServiceRow& row : bar->rows)
      for (const ServiceLink& l : row.links)
        if (l.current) out += l.text + "|";
  return out;
}

bool has_href(const Document& d, std::string_view href) {
  for (const Node& n : d.nodes)
    for (const InlineSpan& s : n.spans)
      if (s.href == href) return true;
  return false;
}

const Node* message(const Document& d, std::string_view label) {
  for (const Node& n : d.nodes)
    if (n.kind == NodeKind::Message && n.label == label) return &n;
  return nullptr;
}

size_t count_kind(const Document& d, NodeKind k) {
  size_t n = 0;
  for (const Node& node : d.nodes) n += node.kind == k;
  return n;
}

void test_refs() {
  EXPECT(is_forum_ref("lobsters:"));
  EXPECT(is_forum_ref("fourchan:"));
  EXPECT(!is_forum_ref("discourse:"));  // needs a host
  EXPECT_EQ(ref("bsky:").path, "bsky.app/feed/whats-hot");  // Discover
  EXPECT_EQ(forum_ref_from_web_url("https://bsky.app/"),
            "bsky:bsky.app/feed/whats-hot");
  EXPECT(!is_forum_ref("discourse:bad host/x"));
  EXPECT(!is_forum_ref("hn:"));

  ForumRef d = ref("discourse:Discourse.NixOS.org/t/zhf/81027/?page=2#id:5");
  EXPECT(d.site == ForumSite::Discourse);
  EXPECT_EQ(d.host, "discourse.nixos.org");
  EXPECT_EQ(d.path, "t/zhf/81027");
  EXPECT_EQ(d.page, 2);
  EXPECT_EQ(d.fragment, "id:5");
  EXPECT_EQ(forum_ref_string(d), "discourse:discourse.nixos.org/t/zhf/81027?page=2#id:5");
  EXPECT_EQ(forum_web_url(d), "https://discourse.nixos.org/t/zhf/81027?page=2");
  EXPECT_EQ(forum_up_ref(d), "discourse:discourse.nixos.org");
  EXPECT_EQ(forum_up_ref(ref("discourse:discourse.nixos.org")), "");

  EXPECT_EQ(forum_ref_string(ref("fourchan:g")), "fourchan:g/");
  EXPECT_EQ(forum_web_url(ref("fourchan:g/thread/1")), "https://boards.4chan.org/g/thread/1");
  EXPECT_EQ(forum_web_url(ref("fourchan:g/")), "https://boards.4chan.org/g/");
  EXPECT_EQ(forum_up_ref(ref("fourchan:g/thread/1#id:2")), "fourchan:g/");
  EXPECT_EQ(forum_up_ref(ref("fourchan:g/")), "fourchan:");
  EXPECT_EQ(forum_up_ref(ref("fourchan:")), "");

  EXPECT_EQ(forum_web_url(ref("lobsters:newest?page=3")), "https://lobste.rs/newest/page/3");
  EXPECT_EQ(forum_web_url(ref("lobsters:?page=2")), "https://lobste.rs/page/2");
  EXPECT_EQ(forum_up_ref(ref("lobsters:s/abc")), "lobsters:");

  ForumRef b = ref("bsky:alice.bsky.social?cursor=2026-11-03T16%3A06%3A41.753Z");
  EXPECT_EQ(b.cursor, "2026-11-03T16%3A06%3A41.753Z");
  EXPECT_EQ(forum_ref_string(b), "bsky:alice.bsky.social?cursor=2026-11-03T16%3A06%3A41.753Z");
  EXPECT(ref("bsky:alice?cursor=a&b").cursor == "a");
  EXPECT(ref("bsky:alice?cursor=<x>").cursor.empty());
  EXPECT_EQ(forum_web_url(ref("bsky:alice.bsky.social/post/3k")),
            "https://bsky.app/profile/alice.bsky.social/post/3k");
  EXPECT_EQ(forum_up_ref(ref("bsky:alice.bsky.social/post/3k")), "bsky:alice.bsky.social");
  EXPECT_EQ(forum_web_url(ref("bsky:hashtag/caf%C3%A9")), "https://bsky.app/hashtag/caf%C3%A9");
  EXPECT_EQ(forum_web_url(ref("bsky:bsky.app/feed/whats-hot")),
            "https://bsky.app/profile/bsky.app/feed/whats-hot");
  EXPECT_EQ(forum_up_ref(ref("bsky:bsky.app/feed/whats-hot")), "bsky:bsky.app");
  EXPECT_EQ(forum_up_ref(ref("bsky:hashtag/art")), "");

  // Web pages of the fixed-host sites → refs.
  EXPECT_EQ(forum_ref_from_web_url("https://lobste.rs/"), "lobsters:");
  EXPECT_EQ(forum_ref_from_web_url("https://lobste.rs/hottest"), "lobsters:");
  EXPECT_EQ(forum_ref_from_web_url("https://lobste.rs/s/spmgsd/codeberg_s_domain"),
            "lobsters:s/spmgsd");
  EXPECT_EQ(forum_ref_from_web_url("https://lobste.rs/t/rust/page/2"), "lobsters:t/rust?page=2");
  EXPECT_EQ(forum_ref_from_web_url("https://lobste.rs/~jcs"), "lobsters:~jcs/stories");
  EXPECT_EQ(forum_ref_from_web_url("https://lobste.rs/about"), "");
  EXPECT_EQ(forum_ref_from_web_url("https://boards.4chan.org/g/thread/123/some-slug#p456"),
            "fourchan:g/thread/123#id:456");
  EXPECT_EQ(forum_ref_from_web_url("https://boards.4chan.org/aco/catalog#s=csdg"), "fourchan:aco/");
  EXPECT_EQ(forum_ref_from_web_url("https://stackoverflow.com/questions/11227809/why-is"),
            "stackexchange:stackoverflow.com/questions/11227809");
  EXPECT_EQ(forum_ref_from_web_url("https://unix.stackexchange.com/questions/1/x/2#2"),
            "stackexchange:unix.stackexchange.com/questions/1#id:2");
  EXPECT_EQ(forum_ref_from_web_url("https://superuser.com/q/42"),
            "stackexchange:superuser.com/questions/42");
  EXPECT_EQ(forum_ref_from_web_url("https://askubuntu.com/questions/tagged/apt"),
            "stackexchange:askubuntu.com/questions/tagged/apt");
  EXPECT_EQ(forum_ref_from_web_url("https://api.stackexchange.com/2.3/questions"), "");
  EXPECT_EQ(forum_ref_from_web_url("https://stackoverflow.com/users/1"),
            "stackexchange:stackoverflow.com/users/1");
  EXPECT_EQ(forum_ref_from_web_url("https://serverfault.com/users/42502/andyortlieb?tab=answers"),
            "stackexchange:serverfault.com/users/42502");
  EXPECT_EQ(forum_ref_from_web_url("https://stackoverflow.com/users/edit/1"), "");
  EXPECT_EQ(forum_ref_from_web_url("https://www.serverfault.com/questions/5"),
            "stackexchange:serverfault.com/questions/5");
  EXPECT_EQ(forum_ref_from_web_url("https://meta.superuser.com/"),
            "stackexchange:meta.superuser.com");
  EXPECT_EQ(forum_web_url(ref("stackexchange:serverfault.com/users/42502?page=2")),
            "https://serverfault.com/users/42502?page=2");
  EXPECT_EQ(forum_ref_from_web_url("https://bsky.app/profile/bsky.app/post/3n2"),
            "bsky:bsky.app/post/3n2");
  EXPECT_EQ(forum_ref_from_web_url("https://bsky.app/search"), "");
  EXPECT_EQ(forum_ref_from_web_url("https://bsky.app/search?q=open+web"),
            "bsky:search?query=open%20web");
  EXPECT_EQ(forum_web_url(ref("bsky:search?query=open+web")),
            "https://bsky.app/search?q=open%20web");
  EXPECT_EQ(forum_up_ref(ref("bsky:search?query=x")), "");
  EXPECT_EQ(forum_ref_from_web_url("https://bsky.app/profile/bsky.app/feed/whats-hot"),
            "bsky:bsky.app/feed/whats-hot");
  EXPECT_EQ(forum_ref_from_web_url("https://bsky.app/hashtag/café"), "bsky:hashtag/caf%C3%A9");
  EXPECT_EQ(forum_ref_from_web_url("https://bsky.app/hashtag/caf%C3%A9"), "bsky:hashtag/caf%C3%A9");
  EXPECT_EQ(forum_ref_from_web_url("https://bsky.app/hashtag/"), "");
  // Discourse / Flarum run anywhere: never guessed from a URL.
  EXPECT_EQ(forum_ref_from_web_url("https://discourse.nixos.org/t/x/1"), "");
}

// Byline records (docs/AUTHORS.md): every Metadata node of a listing is
// a record of fields (no "by" / " · " prose), and the first Article's
// authors come from it.
bool records_only(const Document& d) {
  for (const Node& n : d.nodes)
    if (n.kind == NodeKind::Metadata && !metadata_is_record(n)) return false;
  return true;
}

std::string first_authors(const Document& d) {
  for (const Node& n : d.nodes)
    if (n.kind == NodeKind::Article) {
      std::string out;
      for (const Agent& a : attribution_of(d, n.id).authors)
        out += (out.empty() ? "" : ",") + a.name + "<" + a.ref + ">";
      return out;
    }
  return {};
}

void test_discourse() {
  const ForumRef list_ref = ref("discourse:discourse.nixos.org");
  Json list = parse(R"({"users":[{"id":7,"username":"alice"}],
    "topic_list":{"more_topics_url":"/latest?page=1","topics":[
      {"id":81027,"title":"Zero Hydra Failures &amp; more","slug":"zhf","posts_count":4,
       "views":1163,"like_count":54,"pinned":true,"category_id":8,
       "excerpt":"Hi everyone,\ntoday&hellip;","last_posted_at":"2026-11-12T21:29:00.513Z",
       "posters":[{"user_id":7}]}]}})");
  Document l = discourse_list_document(list, list_ref);
  EXPECT(has_href(l, "discourse:discourse.nixos.org/t/zhf/81027"));
  EXPECT(has_href(l, "discourse:discourse.nixos.org/c/8"));
  EXPECT(has_href(l, "discourse:discourse.nixos.org?page=2"));  // more_topics_url
  EXPECT(has_href(l, "https://discourse.nixos.org/u/alice"));
  const std::string lt = all_text(l);
  EXPECT(lt.find("Zero Hydra Failures & more") != std::string::npos);
  EXPECT(lt.find("3 replies") != std::string::npos);
  EXPECT(lt.find("Hi everyone, today…") != std::string::npos);
  EXPECT(records_only(l));
  EXPECT_EQ(first_authors(l), "alice<https://discourse.nixos.org/u/alice>");

  // Page 2 of a topic whose post numbers have a gap (post 3 deleted).
  Json topic = parse(R"({"id":81027,"title":"ZHF","slug":"zhf","posts_count":4,"chunk_size":2,
    "post_stream":{"stream":[11,12,14,15],"posts":[
      {"id":14,"post_number":4,"username":"bob","created_at":"2026-11-08T03:10:00Z",
       "cooked":"<p>See <a href=\"https://discourse.nixos.org/t/other/5/2\">this</a></p>",
       "reply_to_post_number":2,"actions_summary":[{"id":2,"count":3}]},
      {"id":15,"post_number":5,"username":"carol","created_at":"2026-11-09T00:00:00Z",
       "cooked":"","post_type":3}]}})");
  Document t = discourse_topic_document(topic, ref("discourse:discourse.nixos.org/t/zhf/81027/4"));
  const Node* m = message(t, "4");
  EXPECT(m != nullptr);
  EXPECT(message(t, "5") == nullptr);  // moderator action without text
  if (m) {
    EXPECT_EQ(m->src, "bob");
    EXPECT_EQ(m->spans[1].href, "discourse:discourse.nixos.org/t/zhf/81027?page=2#id:4");
    EXPECT_EQ(m->spans[2].href, "#id:2");  // reply-to, not indented
    EXPECT(m->alt.empty());
    EXPECT_EQ(m->spans[3].text, "3 likes");
  }
  EXPECT(has_href(t, "discourse:discourse.nixos.org/t/other/5/2"));
  EXPECT(has_href(t, "discourse:discourse.nixos.org/t/zhf/81027"));  // ← Previous (page 1)
  EXPECT(!has_href(t, "discourse:discourse.nixos.org/t/zhf/81027?page=3"));
}

void test_lobsters() {
  Json story = parse(R"({"short_id":"spmgsd","title":"Codeberg's domain","url":"https://example.org/a",
    "score":80,"comment_count":2,"submitter_user":"mort","created_at":"2026-11-18T02:51:09.576-06:00",
    "description":"","tags":["vcs"],"comments":[
      {"short_id":"c1","parent_comment":null,"commenting_user":"krig","score":28,"is_deleted":false,
       "created_at":"2026-11-18T03:03:22.958-06:00","comment":"<p>See <a href=\"https://lobste.rs/c/c2\">below</a> and <a href=\"https://lobste.rs/s/other1/x\">this</a></p>"},
      {"short_id":"c2","parent_comment":"c1","commenting_user":"","score":1,"is_deleted":true,
       "created_at":"2026-11-18T03:10:00-06:00","comment":""}]})");
  Document d = lobsters_story_document(story, ref("lobsters:s/spmgsd"));
  const Node* top = message(d, "spmgsd");
  const Node* c1 = message(d, "c1");
  const Node* c2 = message(d, "c2");
  EXPECT(top && c1 && c2);
  if (top) EXPECT_EQ(top->summary, "2026-11-18 08:51 UTC");  // offset → UTC
  if (c1) EXPECT_EQ(c1->alt, "spmgsd");
  if (c2) {
    EXPECT_EQ(c2->alt, "c1");
    EXPECT_EQ(c2->src, "[deleted]");
  }
  EXPECT(has_href(d, "#id:c2"));
  EXPECT(has_href(d, "lobsters:s/other1"));
  EXPECT(has_href(d, "lobsters:t/vcs"));
  EXPECT(has_href(d, "https://example.org/a"));

  Json list = parse(R"([{"short_id":"a1","title":"T","url":"","score":1,"comment_count":0,
    "submitter_user":"u","created_at":"2026-11-18T00:00:00Z","tags":[]}])");
  Document l = lobsters_list_document(list, ref("lobsters:newest"));
  EXPECT(!subscription_item_keys(l).empty());
  EXPECT(has_href(l, "lobsters:s/a1"));
  EXPECT(has_href(l, "lobsters:~u/stories"));
  EXPECT(!has_href(l, "lobsters:newest?page=2"));  // fewer than 25 stories
  EXPECT(records_only(l));
  EXPECT_EQ(first_authors(l), "u<lobsters:~u/stories>");
}

void test_fourchan() {
  Json boards = parse(R"({"boards":[{"board":"g","title":"Technology","ws_board":1,
      "meta_description":"&quot;/g/&quot; is for tech"},{"board":"b","title":"Random","ws_board":0}]})");
  Document b = fourchan_boards_document(boards);
  EXPECT(has_href(b, "fourchan:g/"));
  EXPECT(has_href(b, "fourchan:b/"));
  EXPECT(all_text(b).find("Not work safe") != std::string::npos);
  // List items are leaf text blocks: the board link sits on the item itself.
  int items = 0;
  for (const Node& n : b.nodes)
    if (n.kind == NodeKind::ListItem) {
      ++items;
      EXPECT(!n.spans.empty());
      EXPECT(n.children.empty());
    }
  EXPECT_EQ(items, 2);

  Json thread = parse(R"({"posts":[
    {"no":100,"resto":0,"sub":"/ldg/ &amp; co","name":"Anonymous","time":1794963393,
     "com":"Previous: <a href=\"/g/thread/90#p90\" class=\"quotelink\">&gt;&gt;90</a><br>https://rentry.org/ldg-lazy<wbr>-guide",
     "tim":1794963393356146,"ext":".jpg","filename":"finished","fsize":575611,"w":1741,"h":1603},
    {"no":101,"resto":100,"name":"Anonymous","trip":"!!abc","time":1794963638,
     "com":"<a href=\"#p100\" class=\"quotelink\">&gt;&gt;100</a><br>thanks"},
    {"no":102,"resto":100,"name":"Anonymous","time":1794963700,
     "com":"<a href=\"#p99\" class=\"quotelink\">&gt;&gt;99</a><br>gone"},
    {"no":103,"resto":100,"name":"Anonymous","time":1794963800,
     "com":"<a href=\"#p101\" class=\"quotelink\">&gt;&gt;101</a> <a href=\"#p102\" class=\"quotelink\">&gt;&gt;102</a>"}]})");
  Document t = fourchan_thread_document(thread, ref("fourchan:g/thread/100"));
  EXPECT_EQ(t.meta.title, "/ldg/ & co");
  const Node* op = message(t, "100");
  const Node* reply = message(t, "101");
  EXPECT(op && reply);
  if (reply) {
    EXPECT_EQ(reply->src, "Anonymous !!abc");
    EXPECT_EQ(reply->spans[2].href, "#id:100");
    EXPECT_EQ(reply->summary, "2026-11-18 01:00 UTC");
  }
  // Threaded by the first quotelink to an earlier post, depth-first.
  if (op) EXPECT_EQ(op->alt, "");
  if (reply) EXPECT_EQ(reply->alt, "100");
  if (const Node* gone = message(t, "102")) EXPECT_EQ(gone->alt, "");  // >>99 not here
  if (const Node* both = message(t, "103")) EXPECT_EQ(both->alt, "101");
  std::string order;
  for (const Node& n : t.nodes)
    if (n.kind == NodeKind::Message) order += n.label + " ";
  EXPECT_EQ(order, "100 101 103 102 ");
  EXPECT(has_href(t, "#id:100"));
  EXPECT(has_href(t, "fourchan:g/thread/90#id:90"));
  EXPECT(has_href(t, "https://i.4cdn.org/g/1794963393356146.jpg"));
  EXPECT(all_text(t).find("https://rentry.org/ldg-lazy-guide") != std::string::npos);
  bool thumb = false;
  for (const Node& n : t.nodes)
    thumb |= n.kind == NodeKind::Image && n.src == "https://i.4cdn.org/g/1794963393356146s.jpg";
  EXPECT(thumb);
  // A click on the thumbnail (and the gallery) shows the full file.
  bool full = false;
  for (const auto& it : gallery_items(t, INVALID_NODE))
    full |= it.thumb == "https://i.4cdn.org/g/1794963393356146s.jpg" &&
            it.src == "https://i.4cdn.org/g/1794963393356146.jpg";
  EXPECT(full);

  Json catalog = parse(R"([{"page":1,"threads":[{"no":5,"com":"no subject here","replies":2,
      "images":1,"time":1794963393}]}])");
  Document c = fourchan_catalog_document(catalog, ref("fourchan:g/"));
  EXPECT(has_href(c, "fourchan:g/thread/5"));
  EXPECT(all_text(c).find("no subject here") != std::string::npos);
}

void test_stackexchange() {
  const ForumRef r = ref("stackexchange:stackoverflow.com/questions/1");
  Json q = parse(R"({"items":[{"question_id":1,"title":"Why &quot;x&quot;?","score":5,
      "answer_count":1,"view_count":10,"tags":["c++"],"creation_date":1340805096,
      "owner":{"display_name":"G&amp;G","link":"https://stackoverflow.com/users/1/g"},
      "body":"<p>Q <a href=\"https://stackoverflow.com/questions/2/other\">other</a></p>"}]})");
  Json a = parse(R"({"has_more":true,"items":[{"answer_id":3,"question_id":1,"score":9,
      "is_accepted":true,"creation_date":1340805402,"owner":{"display_name":"M"},
      "body":"<p>A, see <a href=\"https://stackoverflow.com/questions/1/why/3#3\">here</a></p>"}]})");
  Json c = parse(R"({"items":[{"comment_id":7,"post_id":3,"score":2,"creation_date":1340806000,
      "owner":{"display_name":"P"},"body":"nice"}]})");
  Document d = se_question_document(q, a, &c, r);
  EXPECT_EQ(d.meta.title, "Why \"x\"?");
  const Node* qm = message(d, "1");
  const Node* am = message(d, "3");
  const Node* cm = message(d, "c7");
  EXPECT(qm && am && cm);
  if (qm) EXPECT_EQ(qm->src, "G&G");
  if (am) EXPECT_EQ(am->spans[2].text, "9 votes · accepted");
  if (cm) {
    EXPECT_EQ(cm->alt, "3");
    EXPECT_EQ(cm->spans[3].text, "2 votes");
  }
  EXPECT(has_href(d, "stackexchange:stackoverflow.com/questions/2"));
  EXPECT(has_href(d, "#id:3"));
  EXPECT(has_href(d, "stackexchange:stackoverflow.com/questions/tagged/c++"));
  EXPECT(has_href(d, "stackexchange:stackoverflow.com/questions/1?page=2"));
  // Without the comments reply the page still builds.
  Document nc = se_question_document(q, a, nullptr, r);
  EXPECT(message(nc, "c7") == nullptr);
  EXPECT(message(nc, "3") != nullptr);
  // Authors on this site link to their native user page.
  EXPECT(has_href(d, "stackexchange:stackoverflow.com/users/1"));

  const ForumRef ur = ref("stackexchange:serverfault.com/users/42502");
  Json user = parse(R"({"items":[{"user_id":42502,"display_name":"andy&amp;co",
      "reputation":1112,"creation_date":1273246097,"location":"Milwaukee, WI",
      "website_url":"http://example.org"}]})");
  Json posts = parse(R"({"has_more":true,"items":[
      {"post_type":"answer","post_id":160399,"score":15,"creation_date":1279126848,
       "title":"Listing &quot;smb&quot; shares","link":"https://serverfault.com/a/160399"},
      {"post_type":"question","post_id":320590,"score":9,"creation_date":1318000000,
       "title":"Create one partition","link":"https://serverfault.com/q/320590"},
      {"post_type":"answer","post_id":5,"score":1,"title":"Elsewhere",
       "link":"https://serverfault.com/a/5"}]})");
  Json answers = parse(R"({"items":[{"answer_id":160399,"question_id":160000}]})");
  Document u = se_user_document(user, posts, &answers, ur);
  EXPECT_EQ(u.meta.title, "andy&co — serverfault.com");
  EXPECT(all_text(u).find("1112 reputation") != std::string::npos);
  EXPECT(all_text(u).find("Listing \"smb\" shares") != std::string::npos);
  EXPECT(has_href(u, "stackexchange:serverfault.com/questions/160000#id:160399"));
  EXPECT(has_href(u, "stackexchange:serverfault.com/questions/320590"));
  EXPECT(has_href(u, "https://serverfault.com/a/5"));  // question unknown
  EXPECT(has_href(u, "stackexchange:serverfault.com/users/42502?page=2"));
  Document none = se_user_document(parse(R"({"items":[]})"), posts, nullptr, ur);
  EXPECT(all_text(none).find("No such user.") != std::string::npos);
}

void test_bluesky() {
  // "héllo @bob x.org": é is two bytes, so the facets' byte offsets differ
  // from character offsets.
  Json thread = parse(R"({"thread":{"$type":"app.bsky.feed.defs#threadViewPost",
    "parent":{"$type":"app.bsky.feed.defs#threadViewPost","post":{
      "uri":"at://did:plc:p/app.bsky.feed.post/root","author":{"did":"did:plc:p","handle":"pat.example"},
      "record":{"text":"root post","createdAt":"2026-11-13T21:00:00Z"},"likeCount":1}},
    "post":{"uri":"at://did:plc:a/app.bsky.feed.post/3k","author":{"did":"did:plc:a",
        "handle":"alice.example","displayName":"Alice"},
      "record":{"text":"héllo @bob x.org","createdAt":"2026-11-13T22:03:00Z",
        "facets":[{"index":{"byteStart":7,"byteEnd":11},"features":[{"$type":"app.bsky.richtext.facet#mention","did":"did:plc:b"}]},
                  {"index":{"byteStart":12,"byteEnd":17},"features":[{"$type":"app.bsky.richtext.facet#link","uri":"https://x.org/"}]}]},
      "embed":{"$type":"app.bsky.embed.images#view","images":[{"thumb":"https://cdn.example/t.jpg","fullsize":"https://cdn.bsky.app/img/feed_fullsize/plain/did:plc:a/bafkrei","alt":"a cat"}]},
      "likeCount":5,"replyCount":1},
    "replies":[{"$type":"app.bsky.feed.defs#threadViewPost","post":{
        "uri":"at://did:plc:c/app.bsky.feed.post/r1","author":{"did":"did:plc:c","handle":"carl.example"},
        "record":{"text":"see https://bsky.app/profile/alice.example/post/3k","createdAt":"2026-11-13T22:10:00Z",
          "facets":[{"index":{"byteStart":4,"byteEnd":50},"features":[{"$type":"app.bsky.richtext.facet#link","uri":"https://bsky.app/profile/alice.example/post/3k"}]}]}}},
      {"$type":"app.bsky.feed.defs#notFoundPost","uri":"at://x/y/z"}]}})");
  Document d = bsky_thread_document(thread, ref("bsky:alice.example/post/3k"));
  const Node* root = message(d, "root");
  const Node* post = message(d, "3k");
  const Node* reply = message(d, "r1");
  EXPECT(root && post && reply);
  if (post) {
    EXPECT_EQ(post->src, "Alice (@alice.example)");
    EXPECT_EQ(post->spans[2].href, "#id:root");  // answers the parent shown above
    EXPECT(post->alt.empty());
    EXPECT_EQ(post->spans[3].text, "5 likes · 1 reply");
  }
  if (reply) EXPECT_EQ(reply->alt, "3k");
  const auto pics = gallery_items(d, INVALID_NODE);
  EXPECT(pics.size() == 1 && pics[0].thumb == "https://cdn.example/t.jpg" &&
         pics[0].src == "https://cdn.bsky.app/img/feed_fullsize/plain/did:plc:a/bafkrei");
  // Parent first, then the post, then replies.
  if (root && post && reply) EXPECT(root->id < post->id && post->id < reply->id);
  std::string mention, link, mention_rel, link_rel = "?";
  for (const Node& n : d.nodes)
    for (const InlineSpan& s : n.spans) {
      if (s.href == "bsky:did:plc:b") mention = s.text, mention_rel = s.rel;
      if (s.href == "https://x.org/") link = s.text, link_rel = s.rel;
    }
  EXPECT_EQ(mention, "@bob");
  EXPECT_EQ(mention_rel, "mention");
  EXPECT_EQ(link, "x.org");
  EXPECT_EQ(link_rel, "");
  EXPECT(has_href(d, "bsky:alice.example/post/3k"));  // bsky.app link made native
  bool image = false;
  for (const Node& n : d.nodes)
    image |= n.kind == NodeKind::Image && n.src == "https://cdn.example/t.jpg" && n.alt == "a cat";
  EXPECT(image);

  Json missing = parse(R"({"thread":{"$type":"app.bsky.feed.defs#notFoundPost"}})");
  Document m = bsky_thread_document(missing, ref("bsky:alice.example/post/gone"));
  EXPECT(all_text(m).find("not found") != std::string::npos);

  Json feed = parse(R"({"cursor":"2026-11-03T16:06:41.753Z","feed":[{"post":{
      "uri":"at://did:plc:a/app.bsky.feed.post/p1","author":{"did":"did:plc:a","handle":"alice.example"},
      "record":{"text":"one\n\ntwo","createdAt":"2026-11-13T22:03:00Z"},
      "embed":{"$type":"app.bsky.embed.record#view","record":{"$type":"app.bsky.embed.record#viewRecord",
        "uri":"at://did:plc:q/app.bsky.feed.post/q1","author":{"did":"did:plc:q","handle":"quinn.example"},
        "value":{"text":"quoted words"}}}},
      "reason":{"$type":"app.bsky.feed.defs#reasonRepost","by":{"handle":"bob.example"}}}]})");
  Document f = bsky_feed_document(feed, ref("bsky:bob.example"));
  EXPECT(!subscription_item_keys(f).empty());
  EXPECT(has_href(f, "bsky:bob.example?cursor=2026-11-03T16%3A06%3A41.753Z"));
  EXPECT(has_href(f, "bsky:bob.example"));  // reposted by
  // Replies are behind a classic comments link at the bottom of each post.
  bool discuss = false;
  for (const Node& n : f.nodes)
    for (const InlineSpan& s : n.spans)
      discuss |= s.text == "discuss" && s.href == "bsky:alice.example/post/p1";
  EXPECT(discuss);
  const Node* p1 = message(f, "p1");
  size_t paras = 0;
  if (p1)
    for (NodeId c : p1->children) paras += f.get(c).kind == NodeKind::Paragraph;
  EXPECT_EQ(paras, 2u);
  // Quotes are leaf blocks: the quoted text sits in a BlockQuote's spans.
  bool quoted = false, by = false;
  for (const Node& n : f.nodes)
    if (n.kind == NodeKind::BlockQuote)
      for (const InlineSpan& s : n.spans) {
        quoted |= s.text == "quoted words";
        by |= s.href == "bsky:quinn.example/post/q1";
      }
  EXPECT(quoted);
  EXPECT(by);

  // The profile heads an author feed.
  Json profile = parse(R"({"did":"did:plc:b","handle":"bob.example","displayName":"Bob",
      "description":"Writes things.","followersCount":12,"followsCount":1,"postsCount":3})");
  Document fp = bsky_feed_document(feed, ref("bsky:bob.example"), &profile);
  EXPECT_EQ(fp.meta.title, "Bluesky — Bob (@bob.example)");
  EXPECT(all_text(fp).find("Writes things.") != std::string::npos);
  EXPECT(all_text(fp).find("12 followers") != std::string::npos);
  EXPECT(!has_href(fp, "bsky:bob.example/replies"));  // tabs: on the strip
  EXPECT(bar_has("bsky:bob.example", "bsky:bob.example/replies"));
  EXPECT(bar_has("bsky:bob.example", "bsky:bob.example/feeds"));
  EXPECT_EQ(bar_current("bsky:bob.example/media"), "Media|");
  EXPECT(service_bar("bsky:bob.example/post/3k")->rows.empty());
  Json big = parse(R"({"did":"did:plc:b","handle":"b.example","followersCount":35814333,
      "followsCount":1234,"postsCount":999})");
  const std::string bt = all_text(bsky_feed_document(feed, ref("bsky:b.example/media"), &big));
  EXPECT(bt.find("35.8M followers") != std::string::npos);
  EXPECT(bt.find("1.2K follows") != std::string::npos);
  EXPECT(bt.find("999 posts") != std::string::npos);
  EXPECT_EQ(forum_web_url(ref("bsky:b.example/media")), "https://bsky.app/profile/b.example");
  EXPECT_EQ(forum_up_ref(ref("bsky:b.example/feeds")), "bsky:b.example");
  Json feeds = parse(R"({"feeds":[{"uri":"at://did:plc:b/app.bsky.feed.generator/sci",
      "displayName":"Sci","description":"Science","likeCount":2500,
      "creator":{"did":"did:plc:b","handle":"b.example"}}]})");
  Document fl = bsky_feed_document(feeds, ref("bsky:b.example/feeds"));
  EXPECT(has_href(fl, "bsky:b.example/feed/sci"));
  EXPECT(all_text(fl).find("2.5K likes") != std::string::npos);
  EXPECT(all_text(bsky_feed_document(parse(R"({"feeds":[]})"), ref("bsky:b.example/feeds")))
             .find("No custom feeds.") != std::string::npos);

  // A custom feed under its generator's name; searchPosts (a hashtag) lists
  // bare posts with tag facets kept native.
  Json gen = parse(R"({"displayName":"Discover","description":"Trending","likeCount":5,
      "creator":{"did":"did:plc:z","handle":"bsky.app","displayName":"Bluesky"}})");
  Document g = bsky_feed_document(feed, ref("bsky:bsky.app/feed/whats-hot"), &gen);
  EXPECT_EQ(g.meta.title, "Bluesky — Discover (feed)");
  EXPECT(has_href(g, "bsky:bsky.app"));
  EXPECT(has_href(g, "bsky:bsky.app/feed/whats-hot?cursor=2026-11-03T16%3A06%3A41.753Z"));
  Json found = parse(R"({"cursor":"30","posts":[{"replyCount":4,
      "uri":"at://did:plc:a/app.bsky.feed.post/t1","author":{"did":"did:plc:a","handle":"alice.example"},
      "record":{"text":"hi #café","createdAt":"2026-11-13T22:03:00Z",
        "facets":[{"index":{"byteStart":3,"byteEnd":9},"features":[{"$type":"app.bsky.richtext.facet#tag","tag":"café"}]}]}}]})");
  Document h = bsky_feed_document(found, ref("bsky:hashtag/caf%C3%A9"));
  EXPECT_EQ(h.meta.title, "Bluesky — #café");
  EXPECT(message(h, "t1") != nullptr);
  EXPECT(has_href(h, "bsky:hashtag/caf%C3%A9"));
  bool tag = false;
  for (const Node& n : h.nodes)
    for (const InlineSpan& s : n.spans)
      tag |= s.text == "#café" && s.rel == "tag" && s.href == "bsky:hashtag/caf%C3%A9";
  EXPECT(tag);
  EXPECT(has_href(h, "bsky:hashtag/caf%C3%A9?cursor=30"));
  EXPECT(all_text(h).find("No posts.") == std::string::npos);
  EXPECT(all_text(h).find("4 replies") == std::string::npos);  // not in the header
  bool comments = false;
  for (const Node& n : h.nodes)
    for (const InlineSpan& s : n.spans)
      comments |= s.text == "4 comments" && s.href == "bsky:alice.example/post/t1";
  EXPECT(comments);
  EXPECT_EQ(bsky_feed_document(found, ref("bsky:search?query=caf%C3%A9")).meta.title,
            "Bluesky — search: café");
  EXPECT(all_text(bsky_feed_document(parse(R"({"feed":[]})"), ref("bsky:bob.example")))
             .find("No posts.") != std::string::npos);
}

void test_flarum() {
  const ForumRef r = ref("flarum:discuss.flarum.org/d/38654-awards?page=2");
  Json head = parse(R"({"data":{"type":"discussions","id":"38654","attributes":{"title":"Awards"}}})");
  Json posts = parse(R"({"links":{"next":"x"},"data":[
    {"type":"posts","id":"1","attributes":{"number":21,"createdAt":"2026-01-19T09:16:06+00:00",
      "contentType":"comment","likesCount":2,
      "contentHtml":"<p><a href=\"https://discuss.flarum.org/d/38654/3\" class=\"PostMention\">bob</a> and <a href=\"https://discuss.flarum.org/d/12-other\">x</a></p>"},
     "relationships":{"user":{"data":{"type":"users","id":"9"}}}},
    {"type":"posts","id":"2","attributes":{"number":22,"contentType":"discussionRenamed"}}],
    "included":[{"type":"users","id":"9","attributes":{"username":"ann","displayName":"Ann"}}]})");
  Document d = flarum_discussion_document(head, posts, r);
  EXPECT_EQ(d.meta.title, "Awards");
  const Node* m = message(d, "21");
  EXPECT(m != nullptr);
  EXPECT(message(d, "22") == nullptr);
  if (m) {
    EXPECT_EQ(m->src, "Ann");
    EXPECT_EQ(m->spans[0].href, "https://discuss.flarum.org/u/ann");
    EXPECT_EQ(m->spans[1].href, "flarum:discuss.flarum.org/d/38654?page=2#id:21");
  }
  EXPECT(has_href(d, "#id:3"));
  EXPECT(has_href(d, "flarum:discuss.flarum.org/d/12"));
  EXPECT(has_href(d, "flarum:discuss.flarum.org/d/38654-awards"));  // ← Previous
  EXPECT(has_href(d, "flarum:discuss.flarum.org/d/38654-awards?page=3"));

  Json list = parse(R"({"links":{},"data":[{"type":"discussions","id":"5","attributes":{
      "title":"Hi","commentCount":3,"lastPostedAt":"2026-11-18T11:00:20+00:00"},
      "relationships":{"user":{"data":{"type":"users","id":"9"}},"tags":{"data":[{"type":"tags","id":"1"}]}}}],
    "included":[{"type":"users","id":"9","attributes":{"username":"ann"}},
                {"type":"tags","id":"1","attributes":{"name":"Extensions"}}]})");
  Document l = flarum_list_document(list, ref("flarum:discuss.flarum.org"));
  EXPECT(has_href(l, "flarum:discuss.flarum.org/d/5"));
  const std::string lt = all_text(l);
  EXPECT(lt.find("2 replies") != std::string::npos);
  EXPECT(lt.find("Extensions") != std::string::npos);
  EXPECT(count_kind(l, NodeKind::Article) == 1);
  EXPECT(records_only(l));
  EXPECT_EQ(first_authors(l), "ann<https://discuss.flarum.org/u/ann>");
}


void test_lesswrong() {
  // Refs and their web forms.
  EXPECT(is_forum_ref("lesswrong:"));
  EXPECT_EQ(forum_ref_string(ref("lesswrong:search?query=rss+feed&page=2")),
            "lesswrong:search?query=rss%20feed&page=2");
  EXPECT_EQ(ref("lesswrong:search?query=a%26b").query, "a&b");
  EXPECT_EQ(forum_web_url(ref("lesswrong:posts/abc/slug#id:c1")),
            "https://www.lesswrong.com/posts/abc/slug?commentId=c1");
  EXPECT_EQ(forum_web_url(ref("lesswrong:new")), "https://www.lesswrong.com/allPosts?sortedBy=new");
  EXPECT_EQ(forum_web_url(ref("lesswrong:search?query=a%20b")),
            "https://www.lesswrong.com/search?query=a%20b");
  EXPECT_EQ(forum_up_ref(ref("lesswrong:posts/abc")), "lesswrong:");
  EXPECT_EQ(forum_ref_from_web_url("https://www.lesswrong.com/"), "lesswrong:");
  EXPECT_EQ(forum_ref_from_web_url(
                "https://www.lesswrong.com/posts/dzF8vSdDtmWjCBBDr/secrets?commentId=8iGJ9"),
            "lesswrong:posts/dzF8vSdDtmWjCBBDr/secrets#id:8iGJ9");
  EXPECT_EQ(forum_ref_from_web_url("https://lesswrong.com/users/brendan-long"),
            "lesswrong:users/brendan-long");
  EXPECT_EQ(forum_ref_from_web_url("https://www.lesswrong.com/tag/ai"), "lesswrong:w/ai");
  EXPECT_EQ(forum_ref_from_web_url("https://www.lesswrong.com/search?query=x+y"),
            "lesswrong:search?query=x%20y");
  EXPECT_EQ(forum_ref_from_web_url("https://www.lesswrong.com/library"), "");

  // A post with a reply tree (flat, best first) and links back to the site.
  Json post = parse(R"({"data":{"post":{"result":{"_id":"P1","slug":"s","title":"Secrets",
      "postedAt":"2026-02-23T20:12:06.950Z","baseScore":36,"commentCount":3,"url":null,
      "question":false,"user":{"slug":"brendan-long","displayName":"Brendan Long"},"coauthors":[],
      "tags":[{"name":"Practical","slug":"practical"}],
      "contents":{"html":"<p>See <a href=\"https://www.lesswrong.com/posts/P1/s?commentId=C2\">this</a> and <a href=\"/posts/Q9/other\">that</a>.<sup><a href=\"#fn1\">[1]</a></sup> <a href=\"https://www.lesswrong.com/posts/P1/s#section\">sec</a></p><section class=\"footnotes\"><ol><li id=\"fn1\"><p>A note. <a href=\"#fnref1\" class=\"footnote-backref\">↩</a></p></li></ol></section>"}}},
    "comments":{"results":[
      {"_id":"C1","parentCommentId":null,"postedAt":"2026-02-24T08:10:50Z","baseScore":8,"deleted":false,
       "user":{"slug":"jim","displayName":"jim"},"contents":{"html":"<p>top</p>"}},
      {"_id":"C3","parentCommentId":null,"postedAt":"2026-02-24T09:00:00Z","baseScore":2,"deleted":true,
       "user":null,"contents":{"html":""}},
      {"_id":"C2","parentCommentId":"C1","postedAt":"2026-02-24T10:00:00Z","baseScore":1,"deleted":false,
       "user":{"slug":"ann","displayName":"Ann"},"contents":{"html":"<p>reply</p>"}}]}}})");
  Document d = lesswrong_post_document(post, ref("lesswrong:posts/P1/s"));
  const Node* top = message(d, "P1");
  const Node* c1 = message(d, "C1");
  const Node* c2 = message(d, "C2");
  const Node* c3 = message(d, "C3");
  EXPECT(top && c1 && c2 && c3);
  if (c1) EXPECT_EQ(c1->alt, "P1");
  if (c2) EXPECT_EQ(c2->alt, "C1");
  if (c3) EXPECT_EQ(c3->src, "[deleted]");
  // Depth first: C2 right after its parent C1, before C3.
  std::string order;
  for (const Node& n : d.nodes)
    if (n.kind == NodeKind::Message) order += n.label + ",";
  EXPECT_EQ(order, "P1,C1,C2,C3,");
  EXPECT(has_href(d, "#id:C2"));
  EXPECT(has_href(d, "lesswrong:posts/Q9/other"));
  EXPECT(has_href(d, "lesswrong:users/brendan-long"));
  EXPECT(has_href(d, "lesswrong:w/practical"));
  EXPECT(has_href(d, "lesswrong:posts/P1/s#id:C1"));  // comment date
  EXPECT(has_href(d, "#section"));                   // same-post fragment
  EXPECT(!has_href(d, "lesswrong:"));
  EXPECT(count_kind(d, NodeKind::Footnote) == 1);
  EXPECT(find_footnote(d, "1") != INVALID_NODE);
  bool saw_fn = false;
  for (const Node& n : d.nodes)
    for (const InlineSpan& s : n.spans)
      if (s.kind == InlineKind::FootnoteRef && s.href == "1") saw_fn = true;
  EXPECT(saw_fn);
  EXPECT(all_text(d).find("A note.") != std::string::npos);
  EXPECT(all_text(d).find("36 karma") != std::string::npos);

  // Listing: one entry per post, linkpost host, no pager below a full page.
  Json list = parse(R"({"data":{"posts":{"results":[{"_id":"A","slug":"a","title":"T",
      "postedAt":"2026-11-19T14:33:52Z","baseScore":171,"commentCount":7,
      "url":"https://www.example.org/p","question":true,
      "user":{"slug":"so8res","displayName":"So8res"},"coauthors":[{"slug":"x","displayName":"X"}],
      "tags":[{"name":"AI","slug":"ai"}]}]}}})");
  Document l = lesswrong_list_document(list, ref("lesswrong:"));
  EXPECT(count_kind(l, NodeKind::Article) == 1);
  EXPECT(has_href(l, "lesswrong:posts/A/a"));
  EXPECT(has_href(l, "lesswrong:users/x"));
  EXPECT(!has_href(l, "lesswrong:?page=2"));
  const std::string lt = all_text(l);
  EXPECT(lt.find("(example.org)") != std::string::npos);
  EXPECT(lt.find("[Question] T") != std::string::npos);
  EXPECT(records_only(l));
  EXPECT_EQ(first_authors(l), "So8res<lesswrong:users/so8res>,X<lesswrong:users/x>");
  // "Frontpage · New · …" are on the service strip, not in the page.
  EXPECT(count_kind(l, NodeKind::Chrome) == 0);
  EXPECT(!has_href(l, "lesswrong:new"));
  EXPECT(bar_has("lesswrong:", "lesswrong:new"));
  EXPECT_EQ(bar_current("lesswrong:"), "Frontpage|");
  EXPECT_EQ(bar_current("lesswrong:posts/A/a"), "");

  // Search: posts, tags and users of one multi-query reply.
  Json found = parse(R"([{"hits":[{"objectID":"P1","slug":"s","title":"Secrets","url":null,
      "baseScore":36,"commentCount":6,"postedAt":"2026-02-23T20:12:06.950Z",
      "authorSlug":"brendan-long","authorDisplayName":"Brendan Long","tags":[]}],
      "nbHits":40,"nbPages":2,"page":0},
    {"hits":[{"name":"RSS","slug":"rss"}]},{"hits":[{"displayName":"Ann","slug":"ann"}]}])");
  Document f = lesswrong_search_document(found, ref("lesswrong:search?query=rss"));
  EXPECT(has_href(f, "lesswrong:posts/P1/s"));
  EXPECT(has_href(f, "lesswrong:w/rss"));
  EXPECT(has_href(f, "lesswrong:users/ann"));
  EXPECT(has_href(f, "lesswrong:search?query=rss&page=2"));
  EXPECT(all_text(f).find("40 posts found") != std::string::npos);

  // Unknown user: a note, no crash.
  Document u = lesswrong_user_document(parse(R"({"data":{"user":{"result":null}}})"), Json{},
                                       ref("lesswrong:users/nobody"));
  EXPECT(all_text(u).find("No such user.") != std::string::npos);
}

// Digg: records as the public MCP tools send them (2026-11), cut down.
void test_digg() {
  constexpr const char* kPost = "13cbc94a-13c4-4177-ad08-bdf3146cf788";
  // Refs, their web forms, and the levels up.
  EXPECT(is_forum_ref("digg:"));
  EXPECT(is_forum_ref("digg:ai/newest"));
  EXPECT(is_forum_ref("digg:ai/top/7d"));
  EXPECT(is_forum_ref("digg:ai/7xbz1s0w"));
  EXPECT(is_forum_ref("digg:search/newest?query=gemini"));
  EXPECT(is_forum_ref("digg:post/13cbc94a-13c4-4177-ad08-bdf3146cf788?page=3#id:x"));
  EXPECT(is_forum_ref("digg:post/13cbc94a-13c4-4177-ad08-bdf3146cf788/comments?cursor=abc"));
  EXPECT(!is_forum_ref("digg:nope"));
  EXPECT(!is_forum_ref("digg:ai/newest/7d"));     // ranges are for Top only
  EXPECT(!is_forum_ref("digg:all/7xbz1s0w"));     // stories live under a topic
  EXPECT(!is_forum_ref("digg:search"));           // needs a query
  EXPECT(!is_forum_ref("digg:ai?query=x"));
  EXPECT(!is_forum_ref("digg:ai?page=2"));        // feeds go by cursor
  EXPECT(!is_forum_ref("digg:post/13cbc94a?page=2"));
  EXPECT(!is_forum_ref("digg:post/13cbc94a-13c4-4177-ad08-bdf3146cf788?page=26"));
  EXPECT_EQ(forum_web_url(ref("digg:")), "https://digg.com/");
  EXPECT_EQ(forum_web_url(ref("digg:ai/top/7d")), "https://digg.com/ai?filter=top");
  EXPECT_EQ(forum_web_url(ref("digg:all/newest")), "https://digg.com/?filter=newest");
  EXPECT_EQ(forum_web_url(ref("digg:ai/7xbz1s0w")), "https://digg.com/ai/7xbz1s0w");
  EXPECT_EQ(forum_web_url(ref("digg:search?query=abc")), "");
  EXPECT_EQ(forum_ref_from_web_url("https://digg.com/"), "digg:");
  EXPECT_EQ(forum_ref_from_web_url("https://digg.com/?filter=hot"), "digg:all/hot");
  EXPECT_EQ(forum_ref_from_web_url("https://digg.com/tech?filter=top"), "digg:tech/top");
  EXPECT_EQ(forum_ref_from_web_url("https://digg.com/ai/7xbz1s0w"), "digg:ai/7xbz1s0w");
  EXPECT_EQ(forum_ref_from_web_url("https://digg.com/u/someone"), "");
  EXPECT_EQ(forum_up_ref(ref("digg:ai/top/7d")), "digg:ai/top");
  EXPECT_EQ(forum_up_ref(ref("digg:ai/7xbz1s0w")), "digg:ai");
  EXPECT_EQ(forum_up_ref(ref("digg:ai")), "digg:");
  EXPECT_EQ(forum_up_ref(ref("digg:post/13cbc94a-13c4-4177-ad08-bdf3146cf788/comments")),
            std::string("digg:post/") + kPost);

  // Tool arguments: Top has a range; long cursors survive the ref.
  const std::string cursor(2900, 'Q');
  ForumRef top = ref("digg:ai/top?cursor=a%2Bb");
  EXPECT_EQ(digg_feed_arguments(top),
            R"({"topic":"ai","view":"top","range":"today","limit":20,"cursor":"a+b"})");
  EXPECT_EQ(::ref("digg:ai?cursor=" + cursor).cursor, cursor);
  EXPECT_EQ(digg_feed_arguments(ref("digg:")),
            R"({"topic":"all","view":"trending","limit":20})");
  EXPECT_EQ(digg_search_arguments(ref("digg:search/score?query=a%20b")),
            R"({"query":"a b","sort":"score","limit":30})");
  EXPECT_EQ(digg_post_arguments(kPost, 3),
            std::string(R"({"id":")") + kPost + R"(","sourceOffset":40,"sourceLimit":20})");

  // The MCP envelope: event stream, structured content or JSON text, errors.
  auto j = digg_mcp_decode(
      "event: message\r\ndata: {\"result\":{\"content\":[{\"type\":\"text\","
      "\"text\":\"{\\\"posts\\\":[]}\"}]},\"jsonrpc\":\"2.0\",\"id\":1}\r\n\r\n");
  EXPECT(j && json_get(*j, "posts"));
  j = digg_mcp_decode(R"({"result":{"content":[],"structuredContent":{"nextCursor":null}}})");
  EXPECT(j && json_get(*j, "nextCursor"));
  std::string err;
  EXPECT(!digg_mcp_decode(R"({"result":{"isError":true,"content":[{"type":"text","text":"bad id"}]}})", &err));
  EXPECT_EQ(err, "Digg: bad id");

  // A feed: native story links, previews, pictures from the web page, More.
  const std::string feed_html =
      "<img src=\"https://cdn.digg.com/cdn-cgi/image/width=640,quality=80,format=auto/"
      "editorial-story-images/13cbc94a-13c4-4177-ad08-bdf3146cf788/0638fdc8.jpg\">"
      "{\\\"x\\\":\\\"editorial-story-images/not-a-uuid/a.jpg\\\"}";
  const DiggImages images = digg_web_images(feed_html);
  EXPECT_EQ(images.size(), 1u);
  Json feed = parse(R"({"posts":[{"id":"13cbc94a-13c4-4177-ad08-bdf3146cf788",
      "url":"https://digg.com/tech/7xbz1s0w","topic":"tech","title":"Delta lifts ground stop",
      "description":"Delta says its Atlanta ground stop has been lifted.","tldr":null,
      "feedEntryAt":"2026-11-22T18:00:00Z","publishedAt":"2026-11-22T17:51:00.123Z",
      "updatedAt":"2026-11-22T18:10:00Z"}],
      "nextCursor":"c1+/=","asOf":"2026-11-22T18:20:00Z","view":"trending","range":null,
      "unavailableCount":0})");
  Document f = digg_list_document(feed, ref("digg:"), images);
  EXPECT(records_only(f));
  EXPECT(has_href(f, std::string("digg:post/") + kPost));
  EXPECT(has_href(f, "digg:tech"));
  EXPECT(has_href(f, "https://digg.com/tech/7xbz1s0w"));
  EXPECT(has_href(f, "digg:?cursor=c1%2B%2F%3D"));
  EXPECT(bar_has("digg:", "digg:all/top"));
  EXPECT_EQ(bar_current("digg:"), "All|Trending|");
  EXPECT_EQ(count_kind(f, NodeKind::Header), 1u);  // the page title; entries are bold links
  EXPECT_EQ(count_kind(f, NodeKind::Image), 1u);
  EXPECT(all_text(f).find("cdn.digg.com/cdn-cgi/image/width=240,height=160,fit=cover,quality=85,format=jpeg/"
                          "editorial-story-images/13cbc94a") != std::string::npos);
  EXPECT(all_text(f).find("Atlanta ground stop has been lifted") != std::string::npos);
  // The Top feed offers its time windows.
  Document t = digg_list_document(Json{}, ref("digg:ai/top/7d"));
  EXPECT(bar_has("digg:ai/top/7d", "digg:ai/top/30d"));
  EXPECT_EQ(service_bar("digg:ai/top/7d")->rows.at(2).label, "From");
  EXPECT_EQ(bar_current("digg:ai/top/7d"), "AI|Top|7 days|");
  EXPECT(all_text(t).find("No stories.") != std::string::npos);
  // The static JSON feed: relative addresses, no topic.
  Json clusters = parse(R"({"clusters":[{"id":"13cbc94a-13c4-4177-ad08-bdf3146cf788",
      "short_id":"7xbz1s0w","url":"/ai/7xbz1s0w","title":"T","tldr":"Brief.",
      "story_count":83,"first_post_at":"2026-11-20T10:00:00Z"}]})");
  Document c = digg_list_document(clusters, ref("digg:ai"));
  EXPECT(has_href(c, "https://digg.com/ai/7xbz1s0w"));
  EXPECT(all_text(c).find("83 sources") != std::string::npos);
  // Search results count their matches.
  Json found = parse(R"({"posts":[{"id":"13cbc94a-13c4-4177-ad08-bdf3146cf788","title":"T",
      "topic":"ai","diggScore":71,"sourceCount":12,"uniqueAuthors":9,"firstSourceAt":null}],
      "nextCursor":null,"totalMatches":41})");
  Document s = digg_list_document(found, ref("digg:search?query=gemini"));
  EXPECT(all_text(s).find("41 stories found") != std::string::npos);
  EXPECT(all_text(s).find("9 authors") != std::string::npos);
  EXPECT(bar_has("digg:search?query=gemini", "digg:search/newest?query=gemini"));
  EXPECT_EQ(bar_current("digg:search?query=gemini"), "Relevance|");
  EXPECT(!has_href(s, "digg:search?query=gemini&cursor="));

  // A story page: the web page's id, picture and article.
  const std::string page =
      R"(<article data-cluster-id="aaaaaaaa-0000-0000-0000-000000000000"></article>)"
      R"(<div data-cluster-detail="" data-cluster-detail-url-cluster-id="7xbz1s0w" )"
      R"(data-cluster-id="13cbc94a-13c4-4177-ad08-bdf3146cf788" class="min-h-screen">)"
      R"(<img src="https://cdn.digg.com/cdn-cgi/image/width=1080/editorial-story-images/)"
      R"(13cbc94a-13c4-4177-ad08-bdf3146cf788/0638fdc8.jpg"><div>Image: @cnnbrk on X</div>)"
      R"(<section aria-label="Body" data-cluster-article-body="true" class="typeset">)"
      R"(<p>Delta says it is fine. <a href="https://example.org/a" class="text-link-always">Source</a></p>)"
      R"(<div data-article-featured-source="true"><section><iframe src="x"></iframe><p>Embed</p></section></div>)"
      R"(<h2>Why it matters</h2><p>Flights resumed.</p></section>)";
  const DiggWebStory web = digg_web_story(page);
  EXPECT_EQ(web.id, kPost);
  EXPECT_EQ(web.image, std::string(kPost) + "/0638fdc8.jpg");
  EXPECT_EQ(web.image_credit, "@cnnbrk on X");
  EXPECT(web.article_html.find("Flights resumed") != std::string::npos);
  EXPECT(web.article_html.find("Embed") == std::string::npos);
  EXPECT(digg_web_story("<p>404</p>").id.empty());

  Json post = parse(R"({"story":{"id":"13cbc94a-13c4-4177-ad08-bdf3146cf788",
      "url":"https://digg.com/tech/7xbz1s0w","topic":"tech","title":"Delta lifts ground stop",
      "description":"Delta says its ground stop was lifted.","tldr":"Flights resume.",
      "feedEntryAt":"2026-11-22T18:00:00Z","publishedAt":"2026-11-22T17:51:00Z",
      "updatedAt":"2026-11-22T19:30:00Z"},
    "follows":{"id":"6d35f561-a7db-40fb-b2d9-8256c53b0abb","url":"https://digg.com/tech/aaaaaaaa",
      "title":"Delta outage halts flights","publishedAt":"2026-11-22T12:00:00Z"},"newer":null,
    "sources":[
      {"id":"s1","kind":"x","url":"https://x.com/cnnbrk/status/1","author":"CNN Breaking News",
       "title":null,"text":"Delta lifts ground stop https://cnn.com/x","publishedAt":"2026-11-22T17:40:00Z"},
      {"id":"s2","kind":"webpage","url":"https://www.bloomberg.com/news/a","author":"Mary Schlangenstein",
       "title":"Delta Tech Outage","text":"Delta Air Lines said…","publishedAt":null}],
    "nextSourceOffset":20,"sourceLimitReached":false})");
  DiggPost extra;
  extra.web = web;
  extra.comments = parse(R"({"comments":[
      {"id":"6bf1d543-05d6-4ae1-9a23-ff391fb84322","postId":"13cbc94a-13c4-4177-ad08-bdf3146cf788",
       "parentId":null,"repliedToCommentId":null,"state":"published","body":"Finally.","gif":null,
       "author":{"username":"ann","name":"Ann","avatarUrl":null,"url":"https://digg.com/u/ann"},
       "diggCount":3,"replyCount":1,"createdAt":"2026-11-16T20:18:36.996177+00:00","editedAt":null},
      {"id":"3fbd1527-9875-4308-b73b-ac1dfd67fae5","postId":"13cbc94a-13c4-4177-ad08-bdf3146cf788",
       "parentId":null,"repliedToCommentId":null,"state":"unavailable","body":null,"gif":null,
       "author":null,"diggCount":0,"replyCount":2,"createdAt":"2026-11-16T21:00:00+00:00","editedAt":null}],
      "commentCount":4,"locked":false,"nextCursor":"n1"})");
  extra.replies.emplace("6bf1d543-05d6-4ae1-9a23-ff391fb84322", parse(R"({"replies":[
      {"id":"77777777-0000-0000-0000-000000000001","postId":"13cbc94a-13c4-4177-ad08-bdf3146cf788",
       "parentId":"6bf1d543-05d6-4ae1-9a23-ff391fb84322","repliedToCommentId":"6bf1d543-05d6-4ae1-9a23-ff391fb84322",
       "state":"published","body":"@ann Indeed.","gif":null,
       "author":{"username":"bob","name":"","avatarUrl":null,"url":"https://digg.com/u/bob"},
       "diggCount":0,"replyCount":0,"createdAt":"2026-11-16T22:00:00+00:00","editedAt":"2026-11-16T22:05:00+00:00"}],
      "replyCount":1,"nextCursor":null})"));
  Document d = digg_post_document(post, ref("digg:tech/7xbz1s0w"), extra);
  EXPECT(records_only(d));
  EXPECT_EQ(d.meta.title, "Delta lifts ground stop");
  const std::string text = all_text(d);
  EXPECT(has_href(d, "https://digg.com/tech/7xbz1s0w"));
  EXPECT(has_href(d, "digg:post/6d35f561-a7db-40fb-b2d9-8256c53b0abb"));  // earlier story
  EXPECT(text.find("updated 2026-11-22 19:30 UTC") != std::string::npos);
  EXPECT(text.find("Image: @cnnbrk on X") != std::string::npos);
  EXPECT(text.find("Flights resume.") != std::string::npos);
  EXPECT(text.find("Why it matters") != std::string::npos);
  EXPECT(has_href(d, "https://example.org/a"));
  // Comments with replies under their parent.
  EXPECT(text.find("Comments (4)") != std::string::npos);
  const Node* reply = message(d, "77777777-0000-0000-0000-000000000001");
  EXPECT(reply && reply->alt == "6bf1d543-05d6-4ae1-9a23-ff391fb84322");
  EXPECT(reply && reply->src == "bob");
  EXPECT(has_href(d, "https://digg.com/u/ann"));
  EXPECT(has_href(d, std::string("digg:post/") + kPost + "#id:6bf1d543-05d6-4ae1-9a23-ff391fb84322"));
  EXPECT(text.find("Comment not available.") != std::string::npos);
  EXPECT(text.find("edited 2026-11-16 22:05 UTC") != std::string::npos);
  EXPECT(has_href(d, std::string("digg:post/") + kPost +
                         "/comments/3fbd1527-9875-4308-b73b-ac1dfd67fae5"));
  EXPECT(has_href(d, std::string("digg:post/") + kPost + "/comments?cursor=n1"));
  // Sources: X author and handle; web page title, author and host.
  EXPECT(has_href(d, "https://x.com/cnnbrk/status/1"));
  EXPECT(text.find("CNN Breaking News|") != std::string::npos);
  EXPECT(text.find("@cnnbrk") != std::string::npos);
  EXPECT(text.find("Mary Schlangenstein") != std::string::npos);
  EXPECT(text.find("bloomberg.com") != std::string::npos);
  EXPECT(has_href(d, std::string("digg:post/") + kPost + "?page=2"));
  // Later pages: only sources.
  Document p2 = digg_post_document(post, ::ref(std::string("digg:post/") + kPost + "?page=2"));
  EXPECT(all_text(p2).find("Sources, page 2") != std::string::npos);
  EXPECT(all_text(p2).find("Delta says its ground stop") == std::string::npos);
  EXPECT(has_href(p2, std::string("digg:post/") + kPost + "?page=3"));

  // The replies to one comment.
  Document r = digg_comments_document(
      parse(R"({"replies":[],"replyCount":0,"nextCursor":null})"),
      ::ref(std::string("digg:post/") + kPost + "/comments/6bf1d543-05d6-4ae1-9a23-ff391fb84322"));
  EXPECT(all_text(r).find("No replies.") != std::string::npos);
  EXPECT(has_href(r, std::string("digg:post/") + kPost));
}
}  // namespace

// The service strip of each site, from the address alone.
void test_x() {
  // Addresses: x.com and twitter.com pages, tabs, photo links; x.com's own pages are none.
  EXPECT_EQ(forum_ref_from_web_url("https://x.com/ID_AA_Carmack"), "twitter:ID_AA_Carmack");
  EXPECT_EQ(forum_ref_from_web_url("https://twitter.com/jack/with_replies"), "twitter:jack");
  EXPECT_EQ(forum_ref_from_web_url("https://mobile.twitter.com/jack/status/20/photo/1"),
            "twitter:jack/status/20");
  EXPECT_EQ(forum_ref_from_web_url("https://x.com/i/web/status/20"), "twitter:i/status/20");
  EXPECT_EQ(forum_ref_from_web_url("https://x.com/home"), "");
  EXPECT_EQ(forum_ref_from_web_url("https://x.com/search?q=a"), "");
  EXPECT_EQ(forum_ref_from_web_url("https://x.com/jack/status/abc"), "");
  EXPECT(!parse_forum_ref("twitter:a-b"));
  EXPECT(!parse_forum_ref("twitter:jack/likes"));
  EXPECT(!parse_forum_ref("twitter:"));
  EXPECT(parse_forum_ref("fxtwitter:jack/status/20"));
  EXPECT(!parse_forum_ref("fxtwitter:jack/likes"));
  EXPECT_EQ(forum_web_url(ref("twitter:jack/status/20")), "https://x.com/jack/status/20");
  EXPECT_EQ(forum_web_url(ref("fxtwitter:jack/status/20")), "https://x.com/jack/status/20");
  EXPECT_EQ(forum_ref_from_web_url("https://xnotme.com/Ann?cursor=AB%2Bc%3D"),
            "twitter:Ann?cursor=AB%2Bc%3D");
  const std::vector<std::string> fronts = xnotme_instance_urls(
      R"(<meta http-equiv="refresh" content="3; url=https://shi.example/Ann">)"
      R"(<a href="https://xitter.example/Ann">)"
      R"(<a href="https://xnotme.com/Ann">)"
      R"(<a href="https://evil.example/other">)",
      "Ann");
  EXPECT(fronts.size() == 2);
  EXPECT(fronts.size() == 2 && fronts[0] == "https://shi.example/Ann");
  EXPECT(fronts.size() == 2 && fronts[1] == "https://xitter.example/Ann");
  EXPECT_EQ(forum_up_ref(ref("twitter:jack/status/20")), "twitter:jack");
  EXPECT_EQ(forum_up_ref(ref("twitter:jack")), "");

  // Embed timeline: escaped text, a reply mention outside the shown range,
  // a mention, a link and a photo link inside; "é" makes code points and
  // bytes differ. Older post first in the data, newest first on the page.
  Json timeline = parse(R"({"props":{"pageProps":{"timeline":{"entries":[
    {"type":"tweet","content":{"tweet":{"id_str":"1","created_at":"Sat Jul 18 16:21:05 +0000 2020",
      "full_text":"old &lt;post&gt;","display_text_range":[0,16],"entities":{},
      "favorite_count":1200,"reply_count":0,"retweet_count":0,
      "user":{"screen_name":"Ann","name":"Ann B","description":"I &amp; me",
        "followers_count":1500000,"friends_count":10,"statuses_count":3}}}},
    {"type":"tweet","content":{"tweet":{"id_str":"2","created_at":"Tue May 07 14:20:44 +0000 2024",
      "full_text":"@bob é @cat see https://t.co/a https://t.co/m","display_text_range":[5,30],
      "in_reply_to_status_id_str":"9","in_reply_to_screen_name":"bob",
      "entities":{"user_mentions":[{"screen_name":"bob","indices":[0,4]},{"screen_name":"cat","indices":[7,11]}],
        "urls":[{"url":"https://t.co/a","expanded_url":"https://example.org/page","display_url":"example.org/page","indices":[16,30]}],
        "media":[{"url":"https://t.co/m","indices":[31,45]}]},
      "extended_entities":{"media":[{"type":"photo","media_url_https":"https://pbs.twimg.com/media/P.jpg","ext_alt_text":"a dog"}]},
      "favorite_count":5,"reply_count":2,"retweet_count":1,
      "user":{"screen_name":"Ann","name":"Ann B"}}}}]}}}})");
  Document t = x_timeline_document(timeline, ref("fxtwitter:Ann"));
  const std::string tt = all_text(t);
  EXPECT(tt.find("X — Ann B (@Ann)") != std::string::npos);
  EXPECT(tt.find("I & me") != std::string::npos);
  EXPECT(tt.find("1.5M followers") != std::string::npos);
  EXPECT(tt.find("old <post>") != std::string::npos);
  EXPECT(tt.find("@bob é") == std::string::npos);  // reply mention left out
  EXPECT(tt.find("é ") != std::string::npos);
  EXPECT(tt.find("https://t.co/m") == std::string::npos);  // photo link dropped
  EXPECT(has_href(t, "fxtwitter:cat"));
  EXPECT(has_href(t, "https://example.org/page"));
  EXPECT(tt.find("example.org/page|") != std::string::npos);
  EXPECT(has_href(t, "fxtwitter:bob/status/9"));  // "Reply to @bob"
  EXPECT(has_href(t, "fxtwitter:Ann/status/2"));
  EXPECT(tt.find("2 replies") != std::string::npos);
  EXPECT(tt.find("discuss") != std::string::npos);
  const Node* newer = message(t, "2");
  const Node* older = message(t, "1");
  EXPECT(newer && older && newer->id < older->id);
  bool photo = false;
  for (const Node& n : t.nodes)
    photo |= n.kind == NodeKind::Image && n.src == "https://pbs.twimg.com/media/P.jpg?name=medium" &&
             n.alt == "a dog" && !n.spans.empty() &&
             n.spans[0].href == "https://pbs.twimg.com/media/P.jpg?name=orig";
  EXPECT(photo);

  Json none = parse(R"({"props":{"pageProps":{"hasResults":false}}})");
  EXPECT(all_text(x_timeline_document(none, ref("fxtwitter:nobody"))).find("No posts") !=
         std::string::npos);
  EXPECT(x_next_data(R"(<html><script id="__NEXT_DATA__" type="application/json">{"a":1}</script>)")
             .has_value());
  EXPECT(!x_next_data("<html></html>"));

  // FxTwitter conversation: thread above, the post, replies to it and to a
  // reply, a cursor for more.
  Json conv = parse(R"({"code":200,
    "status":{"id":"20","created_timestamp":1700000000,"author":{"screen_name":"ann","name":"Ann"},
      "raw_text":{"text":"@zed héllo #tag https://t.co/x","display_text_range":[5,30],"facets":[
        {"type":"mention","indices":[0,4],"original":"zed"},
        {"type":"hashtag","indices":[11,15],"original":"tag"},
        {"type":"url","indices":[16,30],"original":"https://t.co/x","replacement":"https://x.com/bob/status/7","display":"x.com/bob/status/7"}]},
      "likes":3,"replies":2,"reposts":0,"replying_to":{"screen_name":"zed","status":"10"},
      "media":{"all":[{"type":"video","url":"https://video.twimg.com/v.mp4","thumbnail_url":"https://pbs.twimg.com/v.jpg","duration":56.2}]}},
    "thread":[{"id":"10","created_timestamp":1699990000,"author":{"screen_name":"zed","name":"Zed"},"text":"first"}],
    "replies":[{"id":"21","created_timestamp":1700000100,"author":{"screen_name":"cy"},"text":"a reply",
                "replying_to":{"screen_name":"ann","status":"20"}},
               {"id":"22","created_timestamp":1700000200,"author":{"screen_name":"di"},"text":"deeper",
                "replying_to":{"screen_name":"cy","status":"21"}}],
    "cursor":{"bottom":"AB+c="}})");
  Document c = x_conversation_document(conv, ref("fxtwitter:ann/status/20"));
  const std::string ct = all_text(c);
  const Node* first = message(c, "10");
  const Node* post = message(c, "20");
  const Node* r1 = message(c, "21");
  const Node* r2 = message(c, "22");
  EXPECT(first && post && r1 && r2);
  if (first && post && r1 && r2) {
    EXPECT(first->id < post->id && post->id < r1->id && r1->id < r2->id);
    EXPECT_EQ(r1->alt, "20");
    EXPECT_EQ(r2->alt, "21");
  }
  EXPECT(ct.find("héllo") != std::string::npos);
  EXPECT(ct.find("@zed héllo") == std::string::npos);
  EXPECT(has_href(c, "https://x.com/hashtag/tag"));
  EXPECT(has_href(c, "twitter:bob/status/7"));  // x.com link made native
  EXPECT(has_href(c, "https://video.twimg.com/v.mp4"));
  EXPECT(ct.find("Video (0:56)") != std::string::npos);
  EXPECT(ct.find("3 likes · 2 replies") != std::string::npos);
  EXPECT(has_href(c, "fxtwitter:ann/status/20?cursor=AB%2Bc%3D"));
  EXPECT(parse_forum_ref("twitter:ann/status/20?cursor=AB%2Bc%3D")->cursor == "AB%2Bc%3D");

  Json gone = parse(R"({"code":404,"message":"NOT_FOUND"})");
  EXPECT(all_text(x_conversation_document(gone, ref("fxtwitter:ann/status/5"))).find("not found") !=
         std::string::npos);

  // X's embed card, when FxTwitter fails: a long post cut short, its parent.
  Json card = parse(R"({"__typename":"Tweet","id_str":"20","created_at":"2024-05-07T14:20:44.000Z",
    "text":"start of a long post","display_text_range":[0,20],"entities":{},
    "user":{"screen_name":"ann","name":"Ann"},"favorite_count":4,"conversation_count":2,
    "in_reply_to_status_id_str":"10","in_reply_to_screen_name":"zed","note_tweet":{"id":"N"},
    "parent":{"id_str":"10","text":"first","user":{"screen_name":"zed"}}})");
  Document k = x_tweet_document(card, ref("fxtwitter:ann/status/20"), "HTTP 500");
  const std::string kt = all_text(k);
  EXPECT(kt.find("start of a long post…") != std::string::npos);
  EXPECT(kt.find("Only the start") != std::string::npos);
  const Node* kp = message(k, "10");
  const Node* km = message(k, "20");
  EXPECT(kp && km && kp->id < km->id && km->spans.size() > 2);
  Json tomb = parse(R"({"__typename":"TweetTombstone","tombstone":{"text":{"text":"This Post is from a suspended account."}}})");
  EXPECT(all_text(x_tweet_document(tomb, ref("fxtwitter:i/status/5"))).find("suspended") !=
         std::string::npos);
  EXPECT(service_bar("twitter:ann").has_value());
  EXPECT(service_bar("fxtwitter:ann").has_value());

  // A frontend RSS feed (teapawt or FxTwitter) becomes the same post thread.
  const char* rss = R"(<?xml version="1.0"?>
    <rss version="2.0"><channel>
      <title>Ann B / @Ann</title>
      <description>A bio | Twitter feed for: @Ann</description>
      <item>
        <title>Hello</title>
        <link>https://xitter.example/Ann/status/20</link>
        <dc:creator>@Ann</dc:creator>
        <pubDate>Fri, 04 Dec 2026 16:48:18 GMT</pubDate>
        <guid isPermaLink="false">20</guid>
        <description><![CDATA[<p>Hello &amp; welcome</p>
          <blockquote><a href="https://x.com/bob/status/9">quoted</a></blockquote>]]></description>
        <enclosure url="https://pbs.twimg.com/media/P.jpg" type="image/jpeg"/>
      </item>
      <item>
        <title>Knuth</title>
        <link>https://xitter.example/Ann/status/21</link>
        <dc:creator>@Ann</dc:creator>
        <pubDate>Fri, 04 Dec 2026 16:48:18 GMT</pubDate>
        <guid isPermaLink="false">21</guid>
        <description><![CDATA[<p>Knuth at 88 is an inspiration!</p><hr/>
<blockquote>
<b>Perry E. Metzger (@perrymetzger)</b>
<p>
<p>Donald Knuth's annual Christmas lecture.<br>
<br>
https://xitter.example/t.co/E2ZAgyo5oC</p><img src="https://pbs.twimg.com/card_img/1/x?format=jpg&name=800x320_1" alt="Stanford Lecture"/>
</p>
<footer>
— <cite><a href="https://xitter.example/perrymetzger/status/2128653928103387140">https://xitter.example/perrymetzger/status/2128653928103387140</a>
</footer>
</blockquote>
<img src="https://pbs.twimg.com/media/Own.jpg"/>]]></description>
      </item>
    </channel></rss>)";
  auto feed = x_rss_document(rss, ref("twitter:Ann"));
  EXPECT(feed.has_value());
  if (feed) {
    const std::string ft = all_text(*feed);
    EXPECT(ft.find("X — Ann B / @Ann") != std::string::npos);
    EXPECT(ft.find("A bio") != std::string::npos);
    EXPECT(ft.find("Twitter feed") == std::string::npos);
    EXPECT(ft.find("Hello & welcome") != std::string::npos);
    EXPECT(ft.find("quoted") != std::string::npos);
    EXPECT(ft.find("Perry E. Metzger (@perrymetzger)") != std::string::npos);
    EXPECT(ft.find("Donald Knuth's annual Christmas lecture.") != std::string::npos);
    EXPECT(ft.find("Stanford Lecture") != std::string::npos);
    EXPECT(ft.find("t.co") == std::string::npos);
    EXPECT(ft.find("xitter.example/perrymetzger") == std::string::npos);
    EXPECT(ft.find("Latest posts from a public frontend") != std::string::npos);
    EXPECT(has_href(*feed, "twitter:Ann/status/20"));
    EXPECT(has_href(*feed, "twitter:bob/status/9"));
    EXPECT(has_href(*feed, "twitter:perrymetzger/status/2128653928103387140"));
    EXPECT(!has_href(*feed, "fxtwitter:Ann"));
    bool card = false, own = false;
    for (const Node& n : feed->nodes) {
      if (n.kind != NodeKind::Image) continue;
      card |= n.src.find("card_img") != std::string::npos;
      own |= n.src == "https://pbs.twimg.com/media/Own.jpg";
    }
    EXPECT(!card);
    EXPECT(own);
    // One BlockQuote for the whole quoted post, not one per line.
    bool whole = false;
    size_t quotes = 0;
    for (const Node& n : feed->nodes) {
      if (n.kind != NodeKind::BlockQuote) continue;
      ++quotes;
      bool author = false, body = false;
      for (NodeId c : n.children) {
        for (const InlineSpan& s : feed->get(c).spans) {
          author |= s.text.find("Perry E. Metzger") != std::string::npos;
          body |= s.text.find("Donald Knuth") != std::string::npos;
        }
      }
      whole |= author && body && n.children.size() >= 2;
    }
    EXPECT(whole);
    EXPECT_EQ(quotes, 2u);
  }
  EXPECT(!x_rss_document("<html>no</html>", ref("twitter:Ann")));
}

void test_service_bars() {
  EXPECT(!service_bar("https://example.org/"));
  EXPECT(!service_bar("file:/tmp/x.md"));
  EXPECT(!service_bar(""));

  auto hn = service_bar("https://news.ycombinator.com/newest");
  EXPECT(hn.has_value());
  EXPECT_EQ(hn->id, "hn");
  EXPECT_EQ(hn->name, "Hacker News");
  EXPECT_EQ(hn->color, 0xff6600u);
  EXPECT_EQ(hn->rows.size(), 1u);
  EXPECT_EQ(hn->rows[0].links.size(), 5u);
  EXPECT_EQ(bar_current("https://news.ycombinator.com/newest"), "New|");
  EXPECT_EQ(bar_current("https://news.ycombinator.com/"), "Top|");
  EXPECT_EQ(bar_current("https://news.ycombinator.com/item?id=1"), "");
  EXPECT(bar_has("https://news.ycombinator.com/item?id=1",
                 "https://news.ycombinator.com/show"));

  // The native hn: form has the same strip; its links stay native.
  EXPECT_EQ(service_bar("hn:")->id, "hn");
  EXPECT_EQ(bar_current("hn:"), "Top|");
  EXPECT_EQ(bar_current("hn:newest"), "New|");
  EXPECT(bar_has("hn:item?id=1", "hn:show"));
  EXPECT(!bar_has("hn:item?id=1", "https://news.ycombinator.com/show"));
  EXPECT_EQ(service_bar("hn:")->home, "hn:");

  // Wikipedia, native and on the web. The language combo opens the same
  // title in another language; English omits its code.
  EXPECT_EQ(service_bar("wikipedia:Main_Page")->name, "Wikipedia");
  EXPECT_EQ(bar_current("wikipedia:Main_Page"), "Main page|");
  EXPECT_EQ(service_bar("wikipedia:de:Berlin")->name, "Wikipedia");
  EXPECT_EQ(service_bar("wikipedia:de:Berlin")->id, "wikipedia:de");
  EXPECT_EQ(service_bar("wikipedia:de:Berlin")->home, "wikipedia:de:Main_Page");
  EXPECT_EQ(service_bar("https://en.wikipedia.org/wiki/Rust")->id, "wikipedia");
  EXPECT(bar_has("https://en.wikipedia.org/wiki/Rust",
                 "https://en.wikipedia.org/wiki/Main_Page"));
  EXPECT(service_bar("hn:")->languages.empty());
  {
    const auto de = service_bar("wikipedia:de:Berlin#Geschichte");
    EXPECT(de.has_value());
    int current = 0;
    const ServiceLanguage* en = nullptr;
    const ServiceLanguage* fr = nullptr;
    const ServiceLanguage* ger = nullptr;
    std::string prev_name;
    if (de) {
      for (const ServiceLanguage& l : de->languages) {
        const std::string name = ascii_lower(language_english_name(l.code));
        EXPECT(prev_name <= name);
        prev_name = name;
        if (l.current) ++current;
        if (l.code == "en") en = &l;
        if (l.code == "fr") fr = &l;
        if (l.code == "de") ger = &l;
      }
    }
    EXPECT_EQ(current, 1);
    EXPECT(en && !en->current);
    EXPECT(en && en->ref == "wikipedia:Berlin#Geschichte");
    EXPECT(fr && fr->ref == "wikipedia:fr:Berlin#Geschichte");
    EXPECT(ger && ger->current);
    EXPECT(ger && ger->ref == "wikipedia:de:Berlin#Geschichte");
  }
  {
    const auto sco = service_bar("wikipedia:sco:Berlin");
    EXPECT(sco.has_value());
    bool saw_sco = false, saw_en = false;
    if (sco) {
      for (const ServiceLanguage& l : sco->languages) {
        if (l.code == "sco") {
          saw_sco = true;
          EXPECT(l.current);
          EXPECT_EQ(l.ref, "wikipedia:sco:Berlin");
        }
        if (l.code == "en") saw_en = true;
      }
    }
    EXPECT(saw_sco);
    EXPECT(saw_en);
  }
  {
    const auto web = service_bar("https://de.wikipedia.org/wiki/Berlin");
    EXPECT(web.has_value());
    if (web) {
      for (const ServiceLanguage& l : web->languages) {
        if (l.code == "en")
          EXPECT_EQ(l.ref, "https://en.wikipedia.org/wiki/Berlin");
        if (l.code == "fr")
          EXPECT_EQ(l.ref, "https://fr.wikipedia.org/wiki/Berlin");
        if (l.code == "de") {
          EXPECT(l.current);
          EXPECT_EQ(l.ref, "https://de.wikipedia.org/wiki/Berlin");
        }
      }
    }
    const auto simple = service_bar("https://simple.wikipedia.org/wiki/Cat");
    EXPECT(simple.has_value());
    bool simple_current = false;
    if (simple) {
      for (const ServiceLanguage& l : simple->languages)
        if (l.code == "simple") {
          simple_current = l.current;
          EXPECT_EQ(l.ref, "https://simple.wikipedia.org/wiki/Cat");
        }
    }
    EXPECT(simple_current);
  }

  // Reddit: a subreddit's sorts.
  EXPECT_EQ(bar_current("reddit:r/popular/"), "Popular|Hot|");
  EXPECT_EQ(bar_current("reddit:r/rust/"), "Hot|");
  EXPECT_EQ(bar_current("reddit:r/rust/new/"), "New|");
  EXPECT(bar_has("reddit:r/rust/comments/x/y/", "reddit:r/rust/top/"));
  EXPECT_EQ(bar_current("reddit:r/rust/comments/x/y/"), "");
  EXPECT(service_bar("https://www.reddit.com/r/rust/").has_value());

  EXPECT_EQ(service_bar("lemmy:lemmy.world/c/rust")->name, "lemmy.world");
  EXPECT_EQ(bar_current("lemmy:lemmy.world/c/rust"), "c/rust|");
  EXPECT_EQ(service_bar("youtube:@GoogleDevelopers")->name, "YouTube");
  EXPECT_EQ(service_bar("mediaccc:")->name, "media.ccc.de");
  EXPECT_EQ(service_bar("ia:")->home, "ia:");
  EXPECT(service_bar("ia:prelinger").has_value());
  EXPECT(service_bar("ia:prelinger")->rows.empty());
  EXPECT_EQ(service_bar("search:archive:metal")->id, "ia");
  EXPECT_EQ(bar_current("search:archive:metal"), "Relevance|All|Anywhere|");
  EXPECT(bar_has("search:archive:metal", "search:archive:metal?sort=downloads"));
  EXPECT(bar_has("search:archive:Heavy+Metal?sort=downloads&field=title",
                 "search:archive:Heavy+Metal?sort=downloads&type=texts&field=title"));
  {
    const auto fielded = service_bar("search:archive:creator%3A%22Doe%22");
    EXPECT(fielded && fielded->rows.size() == 3);
    EXPECT(fielded && fielded->rows[1].label == "Sort" &&
           fielded->rows[2].label == "Type");
  }
  EXPECT_EQ(service_bar("github:")->home, "github:");
  EXPECT_EQ(service_bar("gitlab:")->home, "gitlab:");
  EXPECT_EQ(service_bar("gemini://geminiprotocol.net/docs/")->home,
            "gemini://geminiprotocol.net/");
  EXPECT(service_bar("gemini://a.example/")->color != 0u);

  // Matrix: the homeserver's room directory; event pages link their room.
  EXPECT_EQ(service_bar("matrix:r/matrix:matrix.org")->name, "Matrix");
  EXPECT_EQ(service_bar("matrix:r/rust:mozilla.org")->home,
            "matrix:directory/mozilla.org");
  EXPECT_EQ(bar_current("matrix:directory/matrix.org"), "Rooms on matrix.org|");
  EXPECT(bar_has("matrix:roomid/abc:x.org/e/ev", "matrix:roomid/abc:x.org"));
  EXPECT_EQ(service_bar("https://matrix.to/#/#matrix:matrix.org")->id, "matrix");

  // Nostr: recent notes and group discovery.
  EXPECT_EQ(service_bar("nostr:recent")->name, "Nostr");
  EXPECT_EQ(bar_current("nostr:recent"), "Recent|");
  EXPECT_EQ(bar_current("nostr:groups"), "Groups|");
  EXPECT(bar_has("nostr:group@wss://relay.example#6162", "nostr:groups@wss://relay.example"));
  EXPECT_EQ(bar_current("nostr:groups@wss://relay.example"), "Groups on relay.example|");
  EXPECT_EQ(service_bar("npub1xyz")->id, "nostr");
  EXPECT_EQ(bar_current("nostr:npub1xyz"), "");

  EXPECT_EQ(bar_current("lobsters:newest"), "Newest|");
  EXPECT_EQ(service_bar("lobsters:s/abc")->home, "lobsters:");
  // A forum's own web pages get its strip as well, with web links.
  EXPECT_EQ(service_bar("https://lobste.rs/newest")->id, "lobsters");
  EXPECT_EQ(bar_current("https://lobste.rs/newest"), "Newest|");

  auto d = service_bar("discourse:forum.example/top");
  EXPECT(d.has_value());
  EXPECT_EQ(d->name, "forum.example");
  EXPECT_EQ(d->id, "discourse:forum.example");
  EXPECT(d->color != 0u);
  EXPECT_EQ(d->color, service_color_for("discourse:forum.example"));
  EXPECT_EQ(bar_current("discourse:forum.example/top"), "Top|");

  EXPECT_EQ(bar_current("fourchan:g/"), "/g/|");
  EXPECT_EQ(bar_current("fourchan:g/thread/1"), "");
  EXPECT(bar_has("fourchan:g/thread/1", "fourchan:g/"));
  EXPECT_EQ(bar_current("fourchan:"), "Boards|");

  // Geometry: one row at least; Digg's Top feed has three.
  EXPECT_EQ(service_bar_height(*hn, 1.f),
            static_cast<int>(service_bar_row_h(1.f) + 2 * kServiceBarPadY));
  EXPECT(service_bar_height(*service_bar("digg:ai/top/7d"), 1.f) >
         2 * service_bar_height(*hn, 1.f));
}

// The Wayback Machine strip: on refs, loaded snapshots and captures lists.
void test_wayback_bar() {
  const std::string url = "https://example.com/a";
  // A loaded snapshot (its web.archive.org address) keeps the strip.
  const std::string snap = "https://web.archive.org/web/20150315123456id_/" + url;
  auto bar = service_bar(snap);
  EXPECT(bar.has_value());
  EXPECT_EQ(bar->id, "wayback");
  EXPECT_EQ(bar->snapshot_url, url);
  EXPECT_EQ(bar->home, "wayback:*/" + url);
  EXPECT_EQ(bar_current(snap), "2015-03-15 12:34|");
  EXPECT(bar_has(snap, "wayback:20150215123456/" + url));  // ‹ Month
  EXPECT(bar_has(snap, "wayback:20140315123456/" + url));  // « Year
  EXPECT(bar_has(snap, "wayback:20150415123456/" + url));  // Month ›
  EXPECT(bar_has(snap, "wayback:2015*/" + url));
  EXPECT(bar_has(snap, "wayback:" + url));
  EXPECT(bar_has(snap, url));
  // Typed refs: the label as precise as the address; the newest has no steps.
  EXPECT_EQ(bar_current("wayback:201503/" + url), "2015-03|");
  EXPECT_EQ(bar_current("wayback:" + url), "Newest|");
  EXPECT(!bar_has("wayback:" + url, "wayback:2015*/" + url));
  // Captures lists.
  EXPECT_EQ(bar_current("wayback:*/" + url), "All years|");
  EXPECT_EQ(bar_current("wayback:2015*/" + url), "2015|");
  EXPECT(bar_has("wayback:2015*/" + url, "wayback:2014*/" + url));
  EXPECT(bar_has("wayback:2015*/" + url, "wayback:2016*/" + url));
  EXPECT(bar_has("https://web.archive.org/web/2015*/" + url, "wayback:*/" + url));
  // The archive's other pages have no strip.
  EXPECT(!service_bar("https://web.archive.org/"));
}

static void test_git_refs() {
  const auto github = parse_git_ref(
      "git:github.com/owner/repo.git?path=docs/a%20b%23%26.md&ref=refs%2Ftags%2Fv1");
  EXPECT(github.has_value());
  if (github) {
    EXPECT_EQ(github->filename, "a b#&.md");
    EXPECT_EQ(github->url,
              "https://raw.githubusercontent.com/owner/repo/refs%2Ftags%2Fv1/docs/a%20b%23%26.md");
  }
  EXPECT_EQ(web_url_for("git:github.com/owner/repo?path=README.md"),
            "https://raw.githubusercontent.com/owner/repo/HEAD/README.md");
  EXPECT_EQ(web_url_for("git:gitlab.com/group/sub/project?ref=0123abcd&path=doc/README.md"),
            "https://gitlab.com/api/v4/projects/group%2Fsub%2Fproject/repository/files/"
            "doc%2FREADME.md/raw?ref=0123abcd");
  EXPECT_EQ(web_url_for("git:radicle/seed.radicle.dev/rad:z3gqcJUoA1n9HaHKufZs5FCSGazv5"
                        "?path=systemd/radicle-httpd.service"
                        "&ref=570a7eb141b6ba001713c46345d79b6fead1ca15"),
            "https://seed.radicle.dev/raw/rad:z3gqcJUoA1n9HaHKufZs5FCSGazv5/"
            "570a7eb141b6ba001713c46345d79b6fead1ca15/systemd/radicle-httpd.service");
  EXPECT(!parse_git_ref("git:radicle/seed.example/rad:zabc?path=README.md&ref=HEAD"));
  EXPECT(!parse_git_ref("git:radicle/user@seed.example/rad:zabc?path=README.md"
                        "&ref=570a7eb141b6ba001713c46345d79b6fead1ca15"));
  EXPECT(!parse_git_ref("git:github.com/owner/repo?ref=main"));
  EXPECT(!parse_git_ref("git:github.com/owner/repo?path=doc/%2e%2e/test"));
  EXPECT(!parse_git_ref("git:github.com/owner/repo?path=a&path=b"));
  EXPECT(!parse_git_ref("git:gitlab.com/group/repo?path=file%00"));
  EXPECT(!parse_git_ref("git:unknown.example/owner/repo?path=README.md"));
}

static void test_git_blob_refs() {
  const auto github = parse_git_ref(
      "git:github.com/git/git.git?blob=665CE5F5A83647619FBA9157FA9B0141AE8B228B");
  EXPECT(github.has_value());
  if (github) {
    EXPECT_EQ(github->filename, "665ce5f5a83647619fba9157fa9b0141ae8b228b");
    EXPECT_EQ(github->url, "https://api.github.com/repos/git/git/git/blobs/"
                           "665ce5f5a83647619fba9157fa9b0141ae8b228b");
    EXPECT_EQ(github->request_headers, "Accept: application/vnd.github.raw+json\r\n");
  }
  EXPECT(web_url_for("git:github.com/git/git?blob=665ce5f5a83647619fba9157fa9b0141ae8b228b")
             .empty());
  EXPECT_EQ(web_url_for("git:gitlab.com/group/sub/project?blob=b0400317536e10b7c8895572f5b850693a113f16"),
            "https://gitlab.com/api/v4/projects/group%2Fsub%2Fproject/repository/blobs/"
            "b0400317536e10b7c8895572f5b850693a113f16/raw");
  EXPECT(!parse_git_ref("git:github.com/owner/repo?blob="));
  EXPECT(!parse_git_ref("git:github.com/owner/repo?blob=665ce5f"));
  EXPECT(!parse_git_ref("git:github.com/owner/repo?blob=665ce5f5a83647619fba9157fa9b0141ae8b228z"));
  EXPECT(!parse_git_ref("git:github.com/owner/repo?blob=665ce5f5a83647619fba9157fa9b0141ae8b228b&ref=HEAD"));
  EXPECT(!parse_git_ref("git:gitlab.com/group/repo?path=README.md&blob=b0400317536e10b7c8895572f5b850693a113f16"));
  EXPECT(!parse_git_ref("git:gitlab.com/group/repo?blob=b0400317536e10b7c8895572f5b850693a113f16&blob=HEAD"));
  EXPECT(!parse_git_ref("git:radicle/seed.example/rad:zabc?blob=b0400317536e10b7c8895572f5b850693a113f16"));
}

static void test_forge_refs() {
  const auto& engines = builtin_engines();
  EXPECT_EQ(engine_for_address("github:owner/repo", engines), "github");
  EXPECT_EQ(engine_for_address("gitlab:group/subgroup/project", engines), "gitlab");
  const auto search = search_target(search_ref("github", "C++ # & /"), engines);
  EXPECT_EQ(search, "github:search?q=C%2B%2B%20%23%20%26%20%2F");
  const auto result = parse_forge_ref(search + "&page=2");
  EXPECT(result && result->view == ForgeView::Search && result->query == "C++ # & /");
  EXPECT(result && forge_ref_string(*result) == search + "&page=2");
  EXPECT_EQ(up_url(search + "&page=2"), search);
  EXPECT_EQ(up_url(search), "github:");
  EXPECT_EQ(search_target(search_ref("gitlab", "render tools"), engines),
            "gitlab:search?q=render%20tools");
  EXPECT(service_bar(search).has_value());
  EXPECT(!parse_forge_ref("gitlab:search?q=%20"));
  EXPECT(!parse_forge_ref("github:search?q=project%00"));
  const std::string about = "github:owner/repo/about";
  EXPECT_EQ(web_url_for(about), "https://github.com/owner/repo");
  EXPECT_EQ(web_url_for("github:owner/repo"), "https://github.com/owner/repo");
  EXPECT_EQ(up_url(about), "github:owner/repo");
  const auto about_bar = service_bar(about);
  EXPECT(about_bar && about_bar->rows[0].links[1].current);
  EXPECT(about_bar && about_bar->rows[0].links[1].ref == "github:owner/repo");
  EXPECT(about_bar && about_bar->rows[0].links[0].ref == "github:owner/repo/tree");
  const auto home_bar = service_bar("gitlab:group/project");
  EXPECT(home_bar && home_bar->rows[0].links[1].current);
  EXPECT(home_bar && !home_bar->rows[0].links[0].current);
  EXPECT(home_bar && home_bar->rows[0].links[0].ref == "gitlab:group/project/-/tree");
  const auto rev_bar = service_bar("github:owner/repo?ref=topic");
  EXPECT(rev_bar && rev_bar->rows[0].links[0].current);
  EXPECT(rev_bar && rev_bar->rows[0].links[0].ref == "github:owner/repo/tree?ref=topic");
  EXPECT(!parse_forge_ref(about + "?page=2"));
  EXPECT_EQ(native_url_for("https://github.com/owner/repo/tags"), "github:owner/repo/tags");
  EXPECT_EQ(up_url("github:owner/repo/releases?page=2"), "github:owner/repo/releases");
  const std::string releases = "gitlab:group/subgroup/project/-/releases";
  const auto releases_page = parse_forge_ref(releases + "?after=Mg");
  EXPECT(releases_page && releases_page->view == ForgeView::Releases);
  EXPECT(releases_page && forge_ref_string(*releases_page) == releases + "?after=Mg");
  EXPECT_EQ(up_url(releases + "?after=Mg"), releases);
  EXPECT_EQ(native_url_for(web_url_for(releases)), releases);
  EXPECT(!parse_forge_ref(releases + "?page=2"));
  EXPECT(!parse_forge_ref("gitlab:group/subgroup/project/-/tags?after=Mg"));
  const std::string file = "github:owner/repo/blob/dir/a%20%23%25.cpp?ref=topic%2Fbranch";
  const auto gh = parse_forge_ref(file);
  EXPECT(gh.has_value());
  if (gh) {
    EXPECT_EQ(gh->view, ForgeView::Blob);
    EXPECT_EQ(gh->path, "dir/a #%.cpp");
    EXPECT_EQ(forge_ref_string(*gh), file);
    EXPECT_EQ(forge_filename(*gh), "a #%.cpp");
    EXPECT_EQ(forge_raw_url(*gh),
              "https://raw.githubusercontent.com/owner/repo/topic%2Fbranch/dir/a%20%23%25.cpp");
    EXPECT_EQ(forge_ref_from_web(forge_web_url(*gh)), file);
    EXPECT_EQ(up_url(file), "github:owner/repo/tree/dir?ref=topic%2Fbranch");
  }

  const auto raw = parse_forge_ref("gitlab:group/subgroup/project/-/raw/doc/manual.pdf");
  EXPECT(raw.has_value());
  if (raw) {
    EXPECT_EQ(raw->project, "group/subgroup/project");
    EXPECT_EQ(forge_filename(*raw), "manual.pdf");
    EXPECT_EQ(forge_raw_url(*raw),
              "https://gitlab.com/api/v4/projects/group%2Fsubgroup%2Fproject/"
              "repository/files/doc%2Fmanual.pdf/raw?ref=HEAD");
  }
  const std::string discussion = "gitlab:group/subgroup/project/-/merge_requests/42";
  EXPECT_EQ(native_url_for(web_url_for(discussion)), discussion);
  EXPECT_EQ(up_url(discussion + "?after=Mg"), discussion);
  const auto cursor = parse_forge_ref(discussion + "?before=Mg%3D%3D");
  EXPECT(cursor && forge_ref_string(*cursor) == discussion + "?before=Mg%3D%3D");
  EXPECT(!parse_forge_ref(discussion + "?before=Mg&after=Mw"));
  EXPECT_EQ(up_url(discussion), "gitlab:group/subgroup/project/-/merge_requests");

  const std::string review = "github:owner/repo/pull/3/files";
  EXPECT_EQ(native_url_for(web_url_for(review)), review);
  EXPECT_EQ(up_url(review), "github:owner/repo/pull/3");
  const auto bar = service_bar(review);
  EXPECT(bar && bar->rows.size() == 2 && bar->rows[1].links[2].current);
  EXPECT(!parse_forge_ref("github:owner/repo/blob/%2e%2e/file"));
  EXPECT(!parse_forge_ref("gitlab:group/project/-/blob/file?ref=%0d%0a"));
  EXPECT(!parse_forge_ref("github:owner/repo/issues/3/extra"));
  EXPECT(!parse_forge_ref("gitlab:group/project/-/issues?page=0"));
  EXPECT(forge_ref_from_web("https://gitlab.com.evil.test/group/project").empty());
}

void test_forums(int& passed, int& failed) {
  test_refs();
  test_discourse();
  test_lobsters();
  test_fourchan();
  test_stackexchange();
  test_bluesky();
  test_flarum();
  test_lesswrong();
  test_digg();
  test_x();
  test_service_bars();
  test_wayback_bar();
  test_forge_refs();
  test_git_refs();
  test_git_blob_refs();
  passed += g_passed;
  failed += g_failed;
}
