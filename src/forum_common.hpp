// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

// Shared document helpers of the forum clients (forum_*.cpp). Private to src/.

#include "xanatoo/forums.hpp"
#include "xanatoo/json_dom.hpp"
#include "xanatoo/attribution.hpp"
#include "xanatoo/service_bar.hpp"
#include "xanatoo/types.hpp"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace xanatoo::forum {

// Member `key` of `v` as text / integer ("" / 0 when absent or another type).
std::string str(const Json& v, std::string_view key);
long long num(const Json& v, std::string_view key);
// Array member (or an empty array).
const std::vector<Json>& arr(const Json& v, std::string_view key);

// Unix seconds → "2024-01-15T12:34:56Z"; "" for 0.
std::string iso_from_unix(int64_t t);
// Any ISO 8601 instant (offsets allowed) → "2024-01-15 12:34 UTC".
std::string short_time(std::string_view iso);
// "1 point" / "2 points".
std::string count(long long n, std::string_view one, std::string_view many);
// "999", "12.3K", "35.8M"; with a noun: "1.2K follows".
std::string compact(long long n);
std::string compact_count(long long n, std::string_view one, std::string_view many);
// Percent-encode a query value (unreserved characters kept).
std::string url_encode(std::string_view s);
// JSON / GraphQL string literal with quotes.
std::string json_quote(std::string_view s);

void add_text(Document& doc, NodeId node, const std::string& text,
              InlineKind kind = InlineKind::Text);
void add_link(Document& doc, NodeId node, const std::string& text,
              const std::string& href, InlineRole role = InlineRole::Normal);
void add_meta(Document& doc, NodeId node, const std::string& text);
// " · " when `node` already has spans; nothing in a Metadata record,
// whose separators the layout writes.
void add_sep(Document& doc, NodeId node);
// Byline records (docs/AUTHORS.md): a list entry's facts as fields of a
// Metadata node; the layout writes "by" and " · " between them.
// A text field: `rel` names it ("score", kRelPublished, …; never empty).
void add_field(Document& doc, NodeId record, const std::string& text,
               std::string_view rel, const std::string& datetime = {});
// The author field: a profile link (plain name without `href`).
void add_author(Document& doc, NodeId record, const std::string& name,
                const std::string& href);

// The fields of a Message header (see types.hpp, Message).
struct MsgHead {
  std::string label;     // message id (#id:LABEL)
  std::string author;    // shown name; "" → "[deleted]"
  std::string author_href;
  std::string iso;       // creation instant
  std::string permalink; // date link
  std::string reply_to;  // label of the message answered ("" = none)
  bool indent = false;   // thread under reply_to (alt), not only link it
  std::string score;     // "42 points" (extra metadata field)
  bool pinned = false;   // kept on top by the service (rel pinned field)
};
NodeId add_message(Document& doc, NodeId parent, const MsgHead& h);

// Foreign HTML → blocks under `parent`, links resolved against `base`.
void append_html(Document& doc, NodeId parent, std::string_view html,
                 const std::string& base, bool images = true);
// Plain text (paragraphs at blank lines, line breaks kept).
void append_plain(Document& doc, NodeId parent, std::string_view text);

// A link (or a cut) over bytes [start, end) of a post's text.
struct TextLink {
  size_t start = 0, end = 0;
  std::string href;      // "" with `drop`
  std::string_view rel;  // kRelMention, kRelTag or ""
  std::string text;      // shown instead of the text it covers ("" = that text)
  bool drop = false;     // leave the range out (a link to media shown below)
};
// Text with links, line breaks kept, under `parent`: one `kind` block per
// paragraph (blank lines). Overlapping links after the first are ignored,
// links are clipped to their paragraph. `html_escaped`: the text has
// &amp; &lt; &gt; (Twitter), decoded per piece after cutting.
void add_linked_text(Document& doc, NodeId parent, std::string_view text,
                     std::vector<TextLink> links, NodeKind kind = NodeKind::Paragraph,
                     bool html_escaped = false);

// Apply `fn` to every link href under the document (spans of all nodes).
void map_links(Document& doc, const std::function<void(std::string&)>& fn);

// New document: root and a Thread; returns the thread. The site's
// sections ("Hottest · Newest · Active") are not part of the page: the
// service strip shows them (<site>_service_rows, forum_service_bar).
// `title` names the tab and heads the thread.
using NavItem = ServiceLink;
NodeId start_document(Document& doc, const std::string& title);
// The same for a section listing ("Lobsters — Hottest"): `title` only
// names the tab, the thread gets no heading — the strip already says it.
NodeId start_listing(Document& doc, const std::string& title);
// Rows of each site's service strip, from the address alone.
std::vector<ServiceRow> discourse_service_rows(const ForumRef& ref);
std::vector<ServiceRow> lobsters_service_rows(const ForumRef& ref);
std::vector<ServiceRow> fourchan_service_rows(const ForumRef& ref);
std::vector<ServiceRow> se_service_rows(const ForumRef& ref);
std::vector<ServiceRow> bsky_service_rows(const ForumRef& ref);
std::vector<ServiceRow> flarum_service_rows(const ForumRef& ref);
std::vector<ServiceRow> lesswrong_service_rows(const ForumRef& ref);
std::vector<ServiceRow> digg_service_rows(const ForumRef& ref);
// "← Newer · Page N · Older →" under the root.
void add_pager(Document& doc, const ForumRef& ref, bool has_next,
               const std::string& next_word = "More");
// The ref string of `ref` on another page.
std::string with_page(ForumRef ref, int page);

// "Open on Site (web)" link line (external, never rewritten to a ref).
void add_web_link(Document& doc, NodeId parent, const ForumRef& ref);

// An empty-listing note.
void add_note(Document& doc, NodeId parent, const std::string& text);

// forum_digg.cpp: what the path of a digg: ref names.
struct DiggPath {
  enum class Kind { Invalid, Feed, Search, Post, Story, Comments, Replies };
  Kind kind = Kind::Invalid;
  // Views into the path given (or into static tables).
  std::string_view topic, view, range;  // Feed (topic: Story as well)
  std::string_view sort;                // Search
  std::string_view id;                  // UUID; Story: id of the web address
  std::string_view comment;             // Replies: UUID
};
DiggPath digg_path(std::string_view path);
bool digg_ref_ok(const ForumRef& r);
std::string digg_web_url(const ForumRef& r);
// Path and ?filter= of a digg.com page → ref ("" when there is none).
std::string digg_ref_from_web(std::string_view path, std::string_view filter);
std::string digg_up_path(std::string_view path);

#if defined(XANATOO_FORUMS) && XANATOO_FORUMS
// forum_fetch.cpp: HTTPS GET + JSON parse; the site fetchers.
std::optional<Json> get_json(const std::string& url, std::string* err);
std::optional<Document> discourse_fetch(const ForumRef& ref, std::string* err);
std::optional<Document> lobsters_fetch(const ForumRef& ref, std::string* err);
std::optional<Document> fourchan_fetch(const ForumRef& ref, std::string* err);
std::optional<Document> se_fetch(const ForumRef& ref, std::string* err);
std::optional<Document> bsky_fetch(const ForumRef& ref, std::string* err);
std::optional<Document> flarum_fetch(const ForumRef& ref, std::string* err);
std::optional<Document> lesswrong_fetch(const ForumRef& ref, std::string* err);
std::optional<Document> digg_fetch(const ForumRef& ref, std::string* err);
std::optional<Document> x_fetch(const ForumRef& ref, std::string* err);
#endif

}  // namespace xanatoo::forum
