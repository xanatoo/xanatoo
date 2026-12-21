// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// Read-only Hacker News client. Ranked story lists come from the official
// Firebase API (ids only); titles / scores and whole comment trees come
// from the Algolia HN API, which returns a nested thread in one request.
// Maps ranked stories into Thread + Article entries, and comment trees into
// Thread + Message nodes.

#include "xanatoo/attribution.hpp"
#include "xanatoo/hackernews.hpp"
#include "xanatoo/http_status.hpp"
#include "xanatoo/html_min.hpp"
#include "xanatoo/util.hpp"

#include "xanatoo/https.hpp"
#include "xanatoo/json_dom.hpp"
#include "xanatoo/json_min.hpp"
#include "xanatoo/version.hpp"

#include <algorithm>
#include <charconv>
#include <ctime>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace xanatoo {

namespace {

constexpr int kStoriesPerPage = 30;
constexpr int kActivityPerPage = 20;

// The user pages share the profile and differ in their activity filter.
struct UserView {
  std::string_view path;
  const char* title;
  const char* tags;
};
constexpr UserView kUserViews[] = {
    {"/user", "Activity", "(story,poll,job,comment)"},
    {"/submitted", "Submissions", "(story,poll,job)"},
    {"/threads", "Comments", "comment"}};

struct HnUrl {
  std::string list;  // "top" / "new" / "best" / "ask" / "show"; empty = item or user
  int64_t item = 0;
  std::string user;
  const UserView* view = nullptr;
  int page = 1;
};

// Value of `key=` in a query string ("id=123&p=2"), or empty.
std::string query_param(std::string_view query, std::string_view key) {
  size_t p = 0;
  while (p < query.size()) {
    size_t amp = query.find('&', p);
    std::string_view kv = query.substr(
        p, amp == std::string_view::npos ? std::string_view::npos : amp - p);
    if (kv.size() > key.size() && kv.substr(0, key.size()) == key &&
        kv[key.size()] == '=')
      return std::string(kv.substr(key.size() + 1));
    if (amp == std::string_view::npos) break;
    p = amp + 1;
  }
  return {};
}

std::optional<HnUrl> parse_hn_url(std::string_view s) {
  trim_ascii(s);
  if (starts_with_ci(s, "https://")) s.remove_prefix(8);
  else if (starts_with_ci(s, "http://")) s.remove_prefix(7);
  else return std::nullopt;
  size_t slash = s.find_first_of("/?#");
  std::string host = ascii_lower(s.substr(0, slash));
  if (host != "news.ycombinator.com") return std::nullopt;
  std::string_view path =
      slash == std::string_view::npos ? std::string_view{} : s.substr(slash);
  if (size_t h = path.find('#'); h != std::string_view::npos)
    path = path.substr(0, h);
  std::string_view query;
  if (size_t q = path.find('?'); q != std::string_view::npos) {
    query = path.substr(q + 1);
    path = path.substr(0, q);
  }
  HnUrl out;
  if (path.empty() || path == "/" || path == "/news") out.list = "top";
  else if (path == "/newest") out.list = "new";
  else if (path == "/best") out.list = "best";
  else if (path == "/ask") out.list = "ask";
  else if (path == "/show") out.list = "show";
  else if (path == "/item") {
    out.item = std::strtoll(query_param(query, "id").c_str(), nullptr, 10);
    if (out.item <= 0) return std::nullopt;
    return out;
  } else {
    for (const auto& view : kUserViews)
      if (path == view.path) out.view = &view;
    if (!out.view) return std::nullopt;
    out.user = query_param(query, "id");
    if (out.user.empty() ||
        !std::all_of(out.user.begin(), out.user.end(), [](unsigned char c) {
          return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                 (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.';
        }))
      return std::nullopt;
  }
  const std::string page = query_param(query, "p");
  if (!page.empty()) {
    const auto [end, ec] =
        std::from_chars(page.data(), page.data() + page.size(), out.page);
    if (ec != std::errc{} || end != page.data() + page.size() || out.page < 1)
      return std::nullopt;
  }
  return out;
}

std::string user_url(std::string_view id, const UserView& view = kUserViews[0],
                     int page = 1) {
  std::string url = "https://news.ycombinator.com";
  url += view.path;
  url += "?id=";
  url += id;
  if (page > 1) url += "&p=" + std::to_string(page);
  return url;
}

}  // namespace

bool is_hn_url(std::string_view s) { return parse_hn_url(s).has_value(); }

namespace {

// The ranked lists: HnUrl::list, title, path on news.ycombinator.com.
constexpr const char* kLists[][3] = {{"top", "Top", "news"},
                                     {"new", "New", "newest"},
                                     {"best", "Best", "best"},
                                     {"ask", "Ask HN", "ask"},
                                     {"show", "Show HN", "show"}};

}  // namespace

std::optional<ServiceBar> hn_service_bar(std::string_view url) {
  const auto u = parse_hn_url(url);
  if (!u) return std::nullopt;
  ServiceBar bar;
  bar.id = "hn";
  bar.name = "Hacker News";
  bar.home = "https://news.ycombinator.com/news";
  bar.color = 0xff6600;
  ServiceRow& row = bar.rows.emplace_back();
  for (const auto& l : kLists)
    row.links.push_back({l[1], std::string("https://news.ycombinator.com/") + l[2],
                         u->list == l[0]});
  if (u->view) {
    ServiceRow& profile = bar.rows.emplace_back();
    profile.label = u->user;
    for (const auto& view : kUserViews)
      profile.links.push_back({view.title, user_url(u->user, view), u->view == &view});
  }
  return bar;
}

void hn_append_html(Document& doc, NodeId parent, std::string_view html) {
  HtmlOptions opt;
  opt.base_url = "https://news.ycombinator.com/";
  opt.gt_quotes = true;  // HN has no quote markup; "> text" is the convention
  html_append_blocks(doc, parent, html, opt);
}

namespace {

const char* list_title(const std::string& list) {
  for (const auto& l : kLists)
    if (list == l[0]) return l[1];
  return "Top";
}

const char* list_path(const std::string& list) {
  for (const auto& l : kLists)
    if (list == l[0]) return l[2];
  return "news";
}


std::string format_time_iso(std::string_view iso) {
  // "2024-01-15T12:34:56.000Z" → "2024-01-15 12:34 UTC"
  if (iso.size() < 16) return std::string(iso);
  return std::string(iso.substr(0, 10)) + " " + std::string(iso.substr(11, 5)) +
         " UTC";
}

std::string item_url(int64_t id) {
  return "https://news.ycombinator.com/item?id=" + std::to_string(id);
}

// Message header slots 0=author, 1=date, 2=reply. The layout reconstructs
// their visible text, but retains the link targets and timestamp annotation.
void link_message_header(Node& msg, std::string_view author,
                         std::string_view created, int64_t id,
                         int64_t parent = 0) {
  msg.spans.resize(parent > 0 ? 3 : 2);
  if (!author.empty()) {
    msg.spans[0].kind = InlineKind::Link;
    msg.spans[0].href = user_url(author);
  }
  if (!created.empty()) {
    msg.spans[1].kind = InlineKind::Link;
    msg.spans[1].href = item_url(id);
    msg.spans[1].datetime = created;
  }
  if (parent > 0) {
    msg.spans[2].kind = InlineKind::Link;
    msg.spans[2].href = "#id:" + std::to_string(parent);
  }
}

struct HnItem {
  int64_t id = 0;
  int64_t parent = 0;  // 0 for the story
  std::string author;
  std::string created;
  std::string title;
  std::string url;
  std::string text;  // HTML
  int64_t points = 0;
  int64_t comments = 0;
  std::vector<HnItem> children;
};

#if defined(XANATOO_HN) && XANATOO_HN
std::optional<std::string> get_json(const std::string& url, std::string* err) {
  static const std::string kUserAgent = user_agent("read-only Hacker News client");
  std::cerr << "HN: GET " << url << "\n";
  auto resp = https_get_follow(url, kUserAgent, err);
  if (!resp) return std::nullopt;
  if (resp->status != 200) {
    if (err) *err = http_status_error(resp->status, url);
    return std::nullopt;
  }
  return std::move(resp->body);
}
#endif

// "[1,2,3]" → ids.
std::vector<int64_t> parse_id_list(std::string_view json) {
  std::vector<int64_t> ids;
  std::string s(json);
  const char* p = s.c_str();
  while (*p) {
    if (*p >= '0' && *p <= '9') {
      char* end = nullptr;
      ids.push_back(std::strtoll(p, &end, 10));
      p = end;
    } else {
      ++p;
    }
  }
  return ids;
}

// The "children" array of `obj` itself (not of a nested object).
std::vector<std::string> own_children(std::string_view obj) {
  int depth = 0;
  for (size_t i = 0; i < obj.size(); ++i) {
    char c = obj[i];
    if (c == '"') {
      size_t start = i++;
      while (i < obj.size() && obj[i] != '"') i += (obj[i] == '\\') ? 2 : 1;
      if (depth == 1 && obj.substr(start, i - start + 1) == "\"children\"")
        return json_object_array_after_key(obj.substr(start), "children");
      continue;
    }
    if (c == '{' || c == '[') ++depth;
    else if (c == '}' || c == ']') --depth;
  }
  return {};
}

HnItem parse_item(std::string_view obj) {
  const std::string top = json_top_level(obj);
  HnItem it;
  it.id = json_int_field(top, "id");
  if (it.id == 0) it.id = std::atoll(json_str_field(top, "objectID").c_str());
  it.parent = json_int_field(top, "parent_id");
  it.author = json_str_field(top, "author");
  it.created = json_str_field(top, "created_at");
  it.title = json_str_field(top, "title");
  it.url = json_str_field(top, "url");
  it.text = json_str_field(top, "text");
  if (it.text.empty()) it.text = json_str_field(top, "story_text");
  it.points = json_int_field(top, "points");
  it.comments = json_int_field(top, "num_comments");
  for (const auto& c : own_children(obj)) it.children.push_back(parse_item(c));
  return it;
}

int64_t count_comments(const HnItem& it) {
  int64_t n = 0;
  for (const auto& c : it.children) n += 1 + count_comments(c);
  return n;
}

std::string url_host(const std::string& url) {
  size_t s = url.find("://");
  if (s == std::string::npos) return {};
  s += 3;
  size_t e = url.find_first_of("/?#", s);
  std::string h = url.substr(s, e == std::string::npos ? std::string::npos : e - s);
  if (starts_with(h, "www.")) h.erase(0, 4);
  return h;
}

void append_link(Document& doc, NodeId para, std::string text, std::string href,
                 std::string_view rel = {}) {
  InlineSpan s;
  s.kind = InlineKind::Link;
  s.text = std::move(text);
  s.href = std::move(href);
  s.rel = rel;
  doc.get(para).spans.push_back(std::move(s));
}

// A story is an article in a ranked list, and a message when opened with its
// comments. Both use a heading for the story and a metadata block beneath it.
// The source hostname is part of the heading, but is semantically metadata
// so the style sheet can make it small without changing the story link.
NodeId append_story(Document& doc, NodeId thread, const HnItem& st,
                    const std::string& rank, bool with_text) {
  NodeId entry = doc.create(with_text ? NodeKind::Message : NodeKind::Article,
                            thread);
  Node& n = doc.get(entry);
  n.label = std::to_string(st.id);
  if (with_text) {
    n.src = st.author.empty() ? "[deleted]" : st.author;
    n.summary = format_time_iso(st.created);
    link_message_header(n, st.author, st.created, st.id);
  }

  NodeId title = doc.create(NodeKind::Header, entry);
  if (!st.url.empty()) {
    append_link(doc, title, st.title.empty() ? "(untitled)" : st.title, st.url);
  } else {
    InlineSpan s;
    s.kind = with_text ? InlineKind::Strong : InlineKind::Link;
    s.text = st.title.empty() ? "(untitled)" : st.title;
    if (!with_text) s.href = item_url(st.id);
    doc.get(title).spans.push_back(std::move(s));
  }
  if (std::string host = url_host(st.url); !host.empty()) {
    InlineSpan source;
    source.role = InlineRole::Metadata;
    source.text = " (" + host + ")";
    doc.get(title).spans.push_back(std::move(source));
  }

  // A record of fields (docs/AUTHORS.md): the layout writes "by" and the
  // separators.
  NodeId foot = doc.create(NodeKind::Metadata, entry);
  auto field = [&](std::string text, std::string_view rel) {
    InlineSpan f;
    f.role = InlineRole::Metadata;
    f.text = std::move(text);
    f.rel = std::string(rel);
    doc.get(foot).spans.push_back(std::move(f));
  };
  if (!rank.empty()) field(rank, "rank");
  field(std::to_string(st.points) + (st.points == 1 ? " point" : " points"),
        kRelScore);
  if (!with_text) {
    // A missing account has no author field (not "[deleted]").
    if (!st.author.empty()) {
      InlineSpan user;
      user.kind = InlineKind::Link;
      user.role = InlineRole::Metadata;
      user.text = st.author;
      user.href = user_url(st.author);
      user.rel = std::string(kRelAuthor);
      doc.get(foot).spans.push_back(std::move(user));
    }
    if (!st.created.empty()) {
      InlineSpan date;
      date.kind = InlineKind::Link;
      date.role = InlineRole::Metadata;
      date.text = format_time_iso(st.created);
      date.href = item_url(st.id);
      date.datetime = st.created;
      date.rel = std::string(kRelPublished);
      doc.get(foot).spans.push_back(std::move(date));
    }
  }
  InlineSpan discussion;
  discussion.role = InlineRole::Metadata;
  discussion.kind = InlineKind::Link;
  discussion.text = st.comments > 0
                        ? std::to_string(st.comments) +
                              (st.comments == 1 ? " comment" : " comments")
                        : "discuss";
  discussion.href = item_url(st.id);
  doc.get(foot).spans.push_back(std::move(discussion));
  if (with_text && !st.text.empty()) hn_append_html(doc, entry, st.text);
  return entry;
}

// Comments depth-first; threading via alt → parent Message.label.
void append_comments(Document& doc, NodeId thread, const HnItem& parent) {
  for (const HnItem& c : parent.children) {
    const bool gone = c.author.empty() && c.text.empty();
    if (gone && c.children.empty()) continue;
    NodeId msg = doc.create(NodeKind::Message, thread);
    Node& n = doc.get(msg);
    n.label = std::to_string(c.id);
    n.alt = std::to_string(parent.id);
    n.src = c.author.empty() ? "[deleted]" : c.author;
    n.summary = format_time_iso(c.created);
    link_message_header(n, c.author, c.created, c.id, parent.id);
    if (gone) {
      NodeId p = doc.create(NodeKind::Paragraph, msg);
      doc.append_text(p, "[deleted]", InlineKind::Emphasis);
    } else {
      hn_append_html(doc, msg, c.text);
    }
    append_comments(doc, thread, c);
  }
}

std::optional<Document> fetch_list(const HnUrl& u, const HnGet& get,
                                   std::string* err) {
  auto ids_json = get(
      "https://hacker-news.firebaseio.com/v0/" + u.list + "stories.json", err);
  if (!ids_json) return std::nullopt;
  std::vector<int64_t> ids = parse_id_list(*ids_json);
  const size_t first = static_cast<size_t>(u.page - 1) * kStoriesPerPage;
  if (first < ids.size())
    ids = std::vector<int64_t>(
        ids.begin() + static_cast<std::ptrdiff_t>(first),
        ids.begin() + static_cast<std::ptrdiff_t>(
                          std::min(ids.size(), first + kStoriesPerPage)));
  else
    ids.clear();

  std::unordered_map<int64_t, HnItem> by_id;
  if (!ids.empty()) {
    std::string tags = "(story,job,poll),(";
    for (size_t i = 0; i < ids.size(); ++i) {
      if (i) tags += ",";
      tags += "story_" + std::to_string(ids[i]);
    }
    tags += ")";
    auto hits_json = get(
        "https://hn.algolia.com/api/v1/search?tags=" + tags +
            "&hitsPerPage=" + std::to_string(ids.size()) +
            "&attributesToRetrieve=title,url,author,points,num_comments,"
            "created_at&attributesToHighlight=none",
        err);
    if (!hits_json) return std::nullopt;
    for (const auto& h : json_object_array_after_key(*hits_json, "hits")) {
      HnItem it = parse_item(h);
      by_id[it.id] = std::move(it);
    }
  }

  Document doc;
  NodeId root = doc.create(NodeKind::Document);
  NodeId thread = doc.create(NodeKind::Thread, root);
  // The strip names the service and the list; no heading repeats it.
  doc.meta.title = std::string("Hacker News — ") + list_title(u.list);
  for (size_t i = 0; i < ids.size(); ++i) {
    auto it = by_id.find(ids[i]);
    if (it == by_id.end()) continue;  // not indexed by Algolia yet
    append_story(doc, thread, it->second,
                 "#" + std::to_string(first + i + 1), false);
  }
  if (doc.get(thread).children.empty()) {
    NodeId msg = doc.create(NodeKind::Message, thread);
    doc.get(msg).src = "xanatoo";
    doc.append_text(doc.create(NodeKind::Paragraph, msg),
                    "No stories returned from Hacker News.");
  }
  if (u.page < std::numeric_limits<int>::max()) {
    NodeId more = doc.create(NodeKind::Paragraph, root);
    append_link(doc, more, "More →",
                std::string("https://news.ycombinator.com/") + list_path(u.list) +
                    "?p=" + std::to_string(u.page + 1));
  }
  std::cerr << "HN: " << by_id.size() << " stories\n";
  return doc;
}

std::optional<Document> fetch_item(const HnUrl& u, const HnGet& get,
                                   std::string* err) {
  auto json = get(
      "https://hn.algolia.com/api/v1/items/" + std::to_string(u.item), err);
  if (!json) return std::nullopt;
  HnItem root_item = parse_item(*json);
  if (root_item.id == 0) {
    if (err) *err = "item " + std::to_string(u.item) + " not found";
    return std::nullopt;
  }

  // Algolia returns children by age; HN ranks them. The official item's
  // "kids" are in display order — apply that to the top level (best effort).
  std::string kids_err;
  if (auto fb = get("https://hacker-news.firebaseio.com/v0/item/" +
                        std::to_string(u.item) + ".json",
                    &kids_err)) {
    std::string_view kv = *fb;
    if (size_t k = kv.find("\"kids\""); k != std::string_view::npos) {
      size_t e = kv.find(']', k);
      std::vector<int64_t> kids = parse_id_list(kv.substr(k + 6, e - k - 6));
      std::unordered_map<int64_t, size_t> rank;
      for (size_t i = 0; i < kids.size(); ++i) rank[kids[i]] = i;
      std::stable_sort(root_item.children.begin(), root_item.children.end(),
                       [&](const HnItem& a, const HnItem& b) {
                         auto ra = rank.find(a.id), rb = rank.find(b.id);
                         size_t xa = ra == rank.end() ? kids.size() : ra->second;
                         size_t xb = rb == rank.end() ? kids.size() : rb->second;
                         return xa < xb;
                       });
    }
  }

  Document doc;
  NodeId root = doc.create(NodeKind::Document);
  NodeId thread = doc.create(NodeKind::Thread, root);
  root_item.comments = count_comments(root_item);
  if (root_item.title.empty()) {
    // A comment permalink: show it as the head of its own subtree.
    doc.meta.title = "Hacker News comment";
    NodeId msg = doc.create(NodeKind::Message, thread);
    Node& n = doc.get(msg);
    n.label = std::to_string(root_item.id);
    n.src = root_item.author.empty() ? "[deleted]" : root_item.author;
    n.summary = format_time_iso(root_item.created);
    // Parent is outside this view: link directly to its item page below.
    link_message_header(n, root_item.author, root_item.created, root_item.id);
    hn_append_html(doc, msg, root_item.text);
    if (root_item.parent > 0) {
      NodeId up = doc.create(NodeKind::Paragraph, msg);
      append_link(doc, up, "parent", item_url(root_item.parent));
    }
  } else {
    doc.meta.title = root_item.title;
    append_story(doc, thread, root_item, {}, true);
  }
  const int64_t count = root_item.comments;
  if (count > 0) {
    NodeId heading = doc.create(NodeKind::Header, thread);
    doc.append_text(heading, std::to_string(count) +
                                (count == 1 ? " comment" : " comments"));
  }
  append_comments(doc, thread, root_item);
  std::cerr << "HN: item " << root_item.id << ", "
            << count << " comment(s)\n";
  return doc;
}

// A user's comments are independent entries. Their parents belong to
// other threads, so offer direct links instead of local reply anchors.
void append_activity_comment(Document& doc, NodeId thread, const HnItem& item,
                             const Json& hit) {
  NodeId msg = doc.create(NodeKind::Message, thread);
  Node& n = doc.get(msg);
  n.label = std::to_string(item.id);
  n.src = item.author;
  n.summary = format_time_iso(item.created);
  link_message_header(n, item.author, item.created, item.id);

  const int64_t story = json_number(json_get(hit, "story_id"));
  const std::string title = json_string(json_get(hit, "story_title"));
  NodeId context = doc.create(NodeKind::Caption, msg);
  if (story > 0) {
    doc.append_text(context, "On ");
    append_link(doc, context, title.empty() ? "discussion" : title, item_url(story));
    doc.append_text(context, " · ");
  }
  append_link(doc, context, "permalink", item_url(item.id));
  if (item.parent > 0 && item.parent != story) {
    doc.append_text(context, " · ");
    append_link(doc, context, "parent", item_url(item.parent));
  }
  hn_append_html(doc, msg, item.text);
}

void append_activity(Document& doc, NodeId root, const HnUrl& u,
                     std::string_view json) {
  const auto data = json_parse(json);
  const Json* hits = data ? json_get(*data, "hits") : nullptr;
  const bool available = hits && hits->type == Json::Type::Array;
  const int64_t pages = available ? json_number(json_get(*data, "nbPages")) : 0;
  const int64_t total = available ? json_number(json_get(*data, "nbHits")) : 0;
  NodeId thread = doc.create(NodeKind::Thread, root);
  std::string title = u.view->title;
  if (total > 0) title += " (" + std::to_string(total) + ")";
  if (u.page > 1) title += " · Page " + std::to_string(u.page);
  set_thread_title(doc, thread, title);

  int shown = 0;
  if (available) {
    for (const Json& hit : hits->items) {
      HnItem item;
      item.id = json_number(json_get(hit, "objectID"));
      item.author = json_string(json_get(hit, "author"));
      if (item.id <= 0 || item.author != u.user) continue;
      item.created = json_string(json_get(hit, "created_at"));
      item.title = json_string(json_get(hit, "title"));
      if (!item.title.empty()) {
        item.url = json_string(json_get(hit, "url"));
        item.text = json_string(json_get(hit, "story_text"));
        item.points = json_number(json_get(hit, "points"));
        item.comments = json_number(json_get(hit, "num_comments"));
        append_story(doc, thread, item, {}, true);
      } else {
        item.text = json_string(json_get(hit, "comment_text"));
        if (item.text.empty()) continue;
        item.parent = json_number(json_get(hit, "parent_id"));
        append_activity_comment(doc, thread, item, hit);
      }
      ++shown;
    }
  }
  if (!shown) {
    NodeId note = doc.create(NodeKind::Paragraph, root);
    doc.append_text(note, available ? "No public activity on this page."
                                    : "Activity is temporarily unavailable.");
  }
  const bool older = u.page < pages && u.page < std::numeric_limits<int>::max();
  if (u.page > 1 || older) {
    NodeId nav = doc.create(NodeKind::Paragraph, root);
    if (u.page > 1)
      append_link(doc, nav, "← Newer", user_url(u.user, *u.view, u.page - 1));
    if (u.page > 1 && older) doc.append_text(nav, " · ");
    if (older)
      append_link(doc, nav, "Older →", user_url(u.user, *u.view, u.page + 1));
  }
}

std::optional<Document> fetch_user(const HnUrl& u, const HnGet& get,
                                   std::string* err) {
  auto json = get("https://hacker-news.firebaseio.com/v0/user/" +
                      u.user + ".json", err);
  if (!json) return std::nullopt;
  const std::string data = json_top_level(*json);
  const std::string name = json_str_field(data, "id");
  if (name != u.user) {
    if (err) *err = "HN user " + u.user + " not found";
    return std::nullopt;
  }
  Document doc;
  NodeId root = doc.create(NodeKind::Document);
  doc.meta.title = name + " — " + u.view->title + " — Hacker News";
  NodeId title = doc.create(NodeKind::Header, root);
  doc.append_text(title, name, InlineKind::Strong);
  NodeId details = doc.create(NodeKind::Paragraph, root);
  doc.append_text(details, "Karma: " +
                            std::to_string(json_int_field(data, "karma")));
  int64_t created = json_int_field(data, "created");
  if (created > 0) {
    doc.append_text(details, " · Joined: ");
    // Firebase supplies Unix seconds. Convert without assuming the machine's
    // timezone; the resulting <time>-like span is interpreted by the engine.
    std::time_t raw = static_cast<std::time_t>(created);
    std::tm utc{};
#if defined(_WIN32)
    bool valid = gmtime_s(&utc, &raw) == 0;
#else
    bool valid = gmtime_r(&raw, &utc) != nullptr;
#endif
    if (valid) {
      char iso[32];
      if (std::strftime(iso, sizeof(iso), "%Y-%m-%dT%H:%M:%SZ", &utc)) {
        InlineSpan date;
        date.text = format_time_iso(iso);
        date.datetime = iso;
        doc.get(details).spans.push_back(std::move(date));
      }
    }
  }
  const std::string about = json_str_field(data, "about");
  if (!about.empty()) hn_append_html(doc, root, about);
  NodeId footer = doc.create(NodeKind::Paragraph, root);
  append_link(doc, footer, "View profile on Hacker News (web)", user_url(name),
              "external");
  doc.append_text(footer, " · ");
  append_link(doc, footer, "Favorites (web)",
              "https://news.ycombinator.com/favorites?id=" + name, "external");

  // Firebase's submitted array only gives IDs. One author query supplies
  // a page of entries with discussion context, even for prolific accounts.
  auto activity = get(
      "https://hn.algolia.com/api/v1/search_by_date?tags=author_" + name +
          "," + u.view->tags + "&page=" + std::to_string(u.page - 1) +
          "&hitsPerPage=" + std::to_string(kActivityPerPage) +
          "&attributesToRetrieve=author,created_at,title,url,story_text,points,"
          "num_comments,comment_text,parent_id,story_id,story_title"
          "&attributesToHighlight=none",
      nullptr);
  append_activity(doc, root, u, activity ? std::string_view(*activity)
                                         : std::string_view{});
  return doc;
}

}  // namespace

std::optional<Document> hn_load(std::string_view url, const HnGet& get,
                                std::string* err) {
  auto u = parse_hn_url(url);
  if (!u) {
    if (err) *err = "not a Hacker News list, item or user URL";
    return std::nullopt;
  }
  if (u->view) return fetch_user(*u, get, err);
  return u->list.empty() ? fetch_item(*u, get, err) : fetch_list(*u, get, err);
}

#if defined(XANATOO_HN) && XANATOO_HN
std::optional<Document> hn_fetch(std::string_view url, std::string* err) {
  return hn_load(url, get_json, err);
}
#endif  // XANATOO_HN

}  // namespace xanatoo
