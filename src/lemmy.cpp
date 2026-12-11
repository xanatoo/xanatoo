// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// Read-only Lemmy client via HTTP API v3 (JSON). PieFed servers speak a
// Lemmy-shaped API under /api/alpha/ instead; see lemmy_fetch.
// Maps posts/comments into Thread + Message document nodes.

#include "xanatoo/lemmy.hpp"
#include "xanatoo/http_status.hpp"
#include "xanatoo/lemmy_directory.hpp"
#include "xanatoo/markdown_body.hpp"
#include "xanatoo/native.hpp"
#include "xanatoo/util.hpp"

#include "xanatoo/https.hpp"
#include "xanatoo/json_min.hpp"
#include "xanatoo/version.hpp"

#include <algorithm>
#include <cctype>
#include <charconv>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

#if defined(XANATOO_LEMMY) && XANATOO_LEMMY
// HTTPS via xanatoo/https.hpp (TlsStream)
#endif

namespace xanatoo {

namespace {




// Path looks like Lemmy UI or API.
bool path_looks_lemmy(std::string_view path) {
  if (path.empty()) return false;
  // strip query
  size_t q = path.find('?');
  if (q != std::string_view::npos) path = path.substr(0, q);
  size_t h = path.find('#');
  if (h != std::string_view::npos) path = path.substr(0, h);
  std::string low = ascii_lower(path);
  if (low.rfind("/c/", 0) == 0 || low.find("/c/") != std::string::npos)
    return true;
  if (low.rfind("/post/", 0) == 0 || low.find("/post/") != std::string::npos)
    return true;
  if (low.find("/api/v3/") != std::string::npos) return true;
  if (low.find("/api/alpha/") != std::string::npos) return true;  // PieFed
  // /u/name is used by many non-Lemmy sites. Explicit lemmy: refs can open
  // profiles, but don't convert arbitrary web profile URLs into Lemmy refs.
  return false;
}

}  // namespace

bool is_lemmy_url(std::string_view s) {
  trim_ascii(s);
  if (s.empty()) return false;
  std::string_view rest = s;
  if (starts_with_ci(rest, "https://")) rest.remove_prefix(8);
  else if (starts_with_ci(rest, "http://")) rest.remove_prefix(7);
  else return false;  // require scheme to avoid eating random paths

  size_t slash = rest.find('/');
  if (slash == std::string_view::npos) return false;
  std::string_view path = rest.substr(slash);
  return path_looks_lemmy(path);
}

std::string lemmy_alpha_api_url(std::string_view url) {
  std::string out(url);
  size_t p = out.find("/api/v3/");
  if (p != std::string::npos) out.replace(p, 8, "/api/alpha/");
  return out;
}

namespace {

std::string format_time_iso(std::string_view iso) {
  // "2024-01-15T12:34:56.789Z" → "2024-01-15 12:34 UTC"
  if (iso.size() < 16) return std::string(iso);
  std::string o;
  o.append(iso.substr(0, 10));
  o += " ";
  o.append(iso.substr(11, 5));
  o += " UTC";
  return o;
}

struct LemmyPost {
  int64_t id = 0;
  std::string title;
  std::string body;
  std::string url;           // external link URL (link posts)
  std::string ap_id;         // ActivityPub id, usually https://host/post/N
  std::string author;
  std::string author_actor; // remote creator actor_id, for profile links
  std::string community;
  std::string community_url; // https://host/c/name when known
  std::string published;
  int64_t score = 0;
  int64_t comments = 0;
  bool is_comment = false;
  bool featured = false;     // pinned in its community or on the instance
  int64_t source_post_id = 0; // post containing this comment
  int64_t parent_id = 0;  // parent comment id (0 = under post)
  std::string path;      // Lemmy comment path for sort/order
};

LemmyPost parse_post_view(std::string_view view_json) {
  LemmyPost p;
  std::string_view post = json_object_after_key(view_json, "post");
  std::string_view creator = json_object_after_key(view_json, "creator");
  std::string_view community = json_object_after_key(view_json, "community");
  std::string_view counts = json_object_after_key(view_json, "counts");
  if (post.empty()) post = view_json;
  p.id = json_int_field(post, "id");
  p.title = json_str_field(post, "name");
  if (p.title.empty()) p.title = json_str_field(post, "title");  // PieFed
  p.body = json_str_field(post, "body");
  p.url = json_str_field(post, "url");
  p.ap_id = json_str_field(post, "ap_id");
  p.published = json_str_field(post, "published");
  p.author = json_str_field(creator, "name");
  if (p.author.empty()) p.author = json_str_field(creator, "user_name");
  p.author_actor = json_str_field(creator, "actor_id");
  p.community = json_str_field(community, "name");
  if (p.community.empty()) p.community = json_str_field(community, "title");
  p.community_url = json_str_field(community, "actor_id");
  p.score = json_int_field(counts, "score");
  p.comments = json_int_field(counts, "comments");
  p.featured = json_bool_field(post, "featured_community") ||
               json_bool_field(post, "featured_local") ||
               json_bool_field(post, "sticky");  // PieFed
  return p;
}

LemmyPost parse_comment_view(std::string_view view_json) {
  LemmyPost p;
  p.is_comment = true;
  std::string_view comment = json_object_after_key(view_json, "comment");
  std::string_view creator = json_object_after_key(view_json, "creator");
  std::string_view counts = json_object_after_key(view_json, "counts");
  if (comment.empty()) comment = view_json;
  p.id = json_int_field(comment, "id");
  p.source_post_id = json_int_field(comment, "post_id");
  p.body = json_str_field(comment, "content");
  if (p.body.empty()) p.body = json_str_field(comment, "body");  // PieFed
  p.published = json_str_field(comment, "published");
  p.author = json_str_field(creator, "name");
  if (p.author.empty()) p.author = json_str_field(creator, "user_name");
  p.author_actor = json_str_field(creator, "actor_id");
  p.score = json_int_field(counts, "score");
  // Lemmy path: "0.<id>" (top-level) or "0.<parent>.….<id>" (nested).
  // parent_id = immediate parent comment id, or 0 if top-level under the post.
  p.path = json_str_field(comment, "path");
  if (!p.path.empty()) {
    std::vector<int64_t> segs;
    size_t i = 0;
    while (i < p.path.size()) {
      while (i < p.path.size() && p.path[i] == '.') ++i;
      if (i >= p.path.size()) break;
      char* end = nullptr;
      long long v = std::strtoll(p.path.c_str() + i, &end, 10);
      if (end == p.path.c_str() + i) break;
      segs.push_back(static_cast<int64_t>(v));
      i = static_cast<size_t>(end - p.path.c_str());
    }
    // segs[0] is usually 0 (root); last is this comment id.
    if (segs.size() >= 3)
      p.parent_id = segs[segs.size() - 2];
    else
      p.parent_id = 0;
  }
  return p;
}

// Post IDs from the API are local to the serving instance.
std::string post_permalink(const LemmyPost& post, const std::string& origin) {
  if (post.id > 0 && !origin.empty())
    return origin + "/post/" + std::to_string(post.id);
  if (starts_with_ci(post.ap_id, "https://") ||
      starts_with_ci(post.ap_id, "http://"))
    return post.ap_id;
  return {};
}

// A Message whose header carries the semantic fields: author (slot 0, a
// profile link), date (slot 1, with the ISO instant for hovers) and the
// vote score as a metadata field. Posts add a heading (title linking to the
// post page) and a caption with the community and comment links.
void append_message(Document& doc, NodeId thread, const LemmyPost& post,
                    const std::string& origin, int64_t root_post_id = 0) {
  NodeId msg = doc.create(NodeKind::Message, thread);
  Node& n = doc.get(msg);
  n.label = std::to_string(post.id);
  n.src = post.author.empty() ? "[deleted]" : post.author;
  n.summary = format_time_iso(post.published);

  const std::string permalink = post_permalink(post, origin);
  // Post and community links stay in the native view (lemmy: refs).
  auto native = [](const std::string& url) {
    std::string ref = lemmy_ref_from_url(url);
    return ref.empty() ? url : ref;
  };

  // Slots are positional; a Strong placeholder keeps slot 1 in place when
  // there is no profile link (an empty plain span would not survive XML).
  InlineSpan author;
  author.kind = InlineKind::Strong;
  author.text = n.src;
  if (!post.author.empty()) {
    const std::string home = lemmy_instance_host(origin);
    std::string actor = lemmy_instance_host(post.author_actor);
    std::string name = post.author;
    if (!actor.empty() && actor != home && name.find('@') == std::string::npos)
      name += "@" + actor;
    if (!home.empty() && name.find_first_of("/?#&") == std::string::npos) {
      author.kind = InlineKind::Link;
      author.href = "lemmy:" + home + "/u/" + name;
    }
  }
  n.spans.push_back(std::move(author));
  if (!post.published.empty()) {
    InlineSpan date;
    date.text = n.summary;
    date.datetime = post.published;
    if (!post.is_comment && !permalink.empty()) {
      date.kind = InlineKind::Link;
      date.href = native(permalink);
    }
    n.spans.push_back(std::move(date));
  }
  {
    InlineSpan score;
    score.role = InlineRole::Metadata;
    score.rel = "score";
    score.text = std::to_string(post.score) +
                 (post.score == 1 || post.score == -1 ? " point" : " points");
    n.spans.push_back(std::move(score));
  }
  if (post.featured) {
    InlineSpan pin;
    pin.role = InlineRole::Metadata;
    pin.rel = std::string(kRelPinned);
    pin.text = "pinned";
    n.spans.push_back(std::move(pin));
  }

  // Threading: Message layout walks alt → parent Message.label for indent.
  if (post.is_comment) {
    if (root_post_id > 0 && post.parent_id > 0)
      n.alt = std::to_string(post.parent_id);
    else if (root_post_id > 0)
      n.alt = std::to_string(root_post_id);
  }

  auto metadata_link = [](std::string text, std::string href) {
    InlineSpan s;
    s.kind = InlineKind::Link;
    s.role = InlineRole::Metadata;
    s.text = std::move(text);
    s.href = std::move(href);
    return s;
  };
  auto separator = [&](NodeId at) {
    if (!doc.get(at).spans.empty()) doc.append_text(at, " · ");
  };

  if (!post.is_comment && !post.title.empty()) {
    NodeId title = doc.create(NodeKind::Header, msg);
    InlineSpan hs;
    // Title is a link to the post page so a click loads comments in-pane.
    hs.kind = permalink.empty() ? InlineKind::Strong : InlineKind::Link;
    hs.text = post.title;
    if (!permalink.empty()) hs.href = native(permalink);
    doc.get(title).spans.push_back(std::move(hs));
  }

  if (!post.body.empty())
    append_foreign_markdown(doc, msg, post.body,
                            origin.empty() ? std::string() : origin + "/");
  // Link posts: show external URL (may open in browser if not Lemmy).
  if (!post.is_comment && !post.url.empty() && post.url != permalink &&
      post.url != post.ap_id) {
    NodeId para = doc.create(NodeKind::Paragraph, msg);
    InlineSpan link;
    link.kind = InlineKind::Link;
    link.text = post.url;
    link.href = post.url;
    doc.get(para).spans.push_back(std::move(link));
  }

  // A profile lists comments across unrelated posts, without a single root
  // thread. Link each comment back to its discussion for context.
  if (post.is_comment && root_post_id == 0 && post.source_post_id > 0) {
    NodeId foot = doc.create(NodeKind::Caption, msg);
    doc.get(foot).spans.push_back(metadata_link(
        "View discussion", "lemmy:" + lemmy_instance_host(origin) + "/post/" +
                               std::to_string(post.source_post_id)));
  }

  // Caption: community + comments links (in-app Lemmy navigation).
  if (!post.is_comment && (!post.community.empty() || !permalink.empty())) {
    NodeId foot = doc.create(NodeKind::Caption, msg);
    if (!post.community.empty()) {
      std::string href;
      if (!post.community_url.empty()) href = native(post.community_url);
      else if (!origin.empty()) href = native(origin + "/c/" + post.community);
      if (href.empty()) {
        InlineSpan c;
        c.role = InlineRole::Metadata;
        c.text = "c/" + post.community;
        doc.get(foot).spans.push_back(std::move(c));
      } else {
        doc.get(foot).spans.push_back(
            metadata_link("c/" + post.community, std::move(href)));
      }
    }
    if (!permalink.empty()) {
      separator(foot);
      std::string text =
          post.comments > 0
              ? std::to_string(post.comments) +
                    (post.comments == 1 ? " comment" : " comments")
              : "comments";
      doc.get(foot).spans.push_back(
          metadata_link(std::move(text), native(permalink)));
    }
  }
}

Document build_document(const std::string& title,
                        const std::vector<LemmyPost>& posts,
                        std::vector<LemmyPost> comments,
                        const std::string& origin,
                        bool profile = false) {
  Document doc;
  NodeId root = doc.create(NodeKind::Document);
  NodeId thread = doc.create(NodeKind::Thread, root);
  set_thread_title(doc, thread, title.empty() ? "Lemmy" : title);
  doc.get(thread).label = "lemmy";

  int64_t root_post_id = posts.empty() || profile ? 0 : posts.front().id;

  for (const auto& p : posts) append_message(doc, thread, p, origin, 0);

  if (!profile && posts.size() == 1 && !comments.empty()) {
    const auto count = std::max(posts.front().comments,
                                static_cast<int64_t>(comments.size()));
    NodeId heading = doc.create(NodeKind::Header, thread);
    doc.append_text(heading, std::to_string(count) +
                                (count == 1 ? " comment" : " comments"));
  }

  // Tree order: Lemmy path sorts parents before children.
  std::sort(comments.begin(), comments.end(),
            [](const LemmyPost& a, const LemmyPost& b) {
              if (a.path != b.path) return a.path < b.path;
              return a.id < b.id;
            });
  for (const auto& c : comments)
    append_message(doc, thread, c, origin, root_post_id);

  if (doc.get(thread).children.empty()) {
    NodeId msg = doc.create(NodeKind::Message, thread);
    doc.get(msg).src = "xanatoo";
    NodeId body = doc.create(NodeKind::Paragraph, msg);
    doc.append_text(body, "No posts returned from Lemmy.");
  }

  NodeId foot = doc.create(NodeKind::Paragraph, root);
  doc.append_text(foot,
                  "Lemmy · read-only · Ctrl+L to open another community or post");
  return doc;
}

}  // namespace

Document lemmy_post_document(std::string_view post_json,
                             std::string_view comments_json,
                             std::string_view origin) {
  std::vector<LemmyPost> posts;
  std::vector<LemmyPost> comments;
  std::string_view post_view = json_object_after_key(post_json, "post_view");
  if (!post_view.empty()) posts.push_back(parse_post_view(post_view));
  for (const auto& cv : json_object_array_after_key(comments_json, "comments"))
    comments.push_back(parse_comment_view(cv));
  const std::string title = posts.empty() ? "Lemmy" : posts.front().title;
  return build_document(title, posts, std::move(comments),
                        std::string(origin));
}

#if defined(XANATOO_LEMMY) && XANATOO_LEMMY

namespace {

std::string lemmy_user_agent() {
  const char* env = std::getenv("XANATOO_LEMMY_USER_AGENT");
  if (env && env[0]) return env;
  return user_agent("read-only Lemmy client; by grumbel");
}

struct ParsedUrl {
  std::string origin;       // https://host
  std::string community;    // from /c/name
  std::string person;       // from /u/name[@remote.host]
  int64_t post_id = 0;      // from /post/id
  std::string api_path;     // if already /api/v3/... or /api/alpha/...
  bool front_page = false;  // "/" alone: the instance's post listing
  std::string listing_type; // ?listingType=All|Local|Subscribed (Lemmy UI)
};

ParsedUrl parse_lemmy_url(std::string_view s) {
  ParsedUrl out;
  trim_ascii(s);
  std::string url(s);
  if (starts_with_ci(url, "http://"))
    url = "https://" + url.substr(7);
  size_t scheme = url.find("://");
  if (scheme == std::string::npos) return out;
  size_t host_begin = scheme + 3;
  size_t path_start = url.find('/', host_begin);
  std::string host = (path_start == std::string::npos)
                         ? url.substr(host_begin)
                         : url.substr(host_begin, path_start - host_begin);
  size_t colon = host.rfind(':');
  if (colon != std::string::npos) host = host.substr(0, colon);
  out.origin = "https://" + host;
  std::string path = (path_start == std::string::npos) ? "/" : url.substr(path_start);
  size_t hash = path.find('#');
  if (hash != std::string::npos) path = path.substr(0, hash);
  size_t qmark = path.find('?');
  std::string query;
  if (qmark != std::string::npos) {
    query = path.substr(qmark);
    path = path.substr(0, qmark);
  }

  std::string low = ascii_lower(path);
  if (low.find("/api/v3/") != std::string::npos ||
      low.find("/api/alpha/") != std::string::npos) {
    out.api_path = path + query;
    return out;
  }

  // /c/community or /c/community@other
  size_t cpos = low.find("/c/");
  if (cpos != std::string::npos) {
    size_t s0 = cpos + 3;
    size_t s1 = s0;
    while (s1 < path.size() && path[s1] != '/' && path[s1] != '?' &&
           path[s1] != '#')
      ++s1;
    out.community = path.substr(s0, s1 - s0);
  }

  if (low.rfind("/u/", 0) == 0) {
    size_t stop = path.find('/', 3);
    out.person = path.substr(3, stop == std::string::npos ? stop : stop - 3);
  }

  size_t ppos = low.find("/post/");
  if (ppos != std::string::npos) {
    size_t s0 = ppos + 6;
    out.post_id = std::strtoll(path.c_str() + s0, nullptr, 10);
  } else if (starts_with(low, "/c/") && !out.community.empty()) {
    // PieFed post permalinks use /c/community/p/id[/slug].
    std::string_view suffix = std::string_view(low).substr(3 + out.community.size());
    if (starts_with(suffix, "/p/")) {
      suffix.remove_prefix(3);
      const auto id = suffix.substr(0, suffix.find('/'));
      int64_t post_id = 0;
      const auto [end, ec] = std::from_chars(id.data(), id.data() + id.size(),
                                             post_id);
      if (ec == std::errc{} && end == id.data() + id.size() && post_id > 0)
        out.post_id = post_id;
    }
  }

  out.front_page = path == "/" || path.empty();
  // Lemmy UI spells the feed choice ?listingType=All; the API calls it type_.
  for (size_t i = 0; i < query.size();) {
    size_t amp = query.find('&', i + 1);
    std::string_view kv = std::string_view(query).substr(
        i + 1, (amp == std::string::npos ? query.size() : amp) - i - 1);
    if (starts_with_ci(kv, "listingType=")) {
      std::string v(kv.substr(12));
      const std::string lv = ascii_lower(v);
      if (lv == "all") out.listing_type = "All";
      else if (lv == "local") out.listing_type = "Local";
      else if (lv == "subscribed") out.listing_type = "Subscribed";
    }
    if (amp == std::string::npos) break;
    i = amp;
  }
  return out;
}

}  // namespace

std::optional<Document> lemmy_fetch(std::string_view url_in, std::string* err) {
  ParsedUrl pu = parse_lemmy_url(url_in);
  // The bare instance ("/") is accepted here but not by is_lemmy_url: only
  // an explicit lemmy: ref reaches this, never an arbitrary site's root.
  if (pu.origin.empty() ||
      (!is_lemmy_url(url_in) && pu.person.empty() && !pu.front_page)) {
    if (err) *err = "not a Lemmy community/post/profile/API URL";
    return std::nullopt;
  }

  std::string api_url;
  if (!pu.api_path.empty()) {
    api_url = pu.origin + pu.api_path;
  } else if (pu.post_id > 0) {
    api_url = pu.origin + "/api/v3/post?id=" + std::to_string(pu.post_id);
  } else if (!pu.community.empty()) {
    api_url = pu.origin + "/api/v3/post/list?community_name=" +
              lemmy_query_escape(pu.community) +
              "&limit=25&sort=Hot";
  } else if (!pu.person.empty()) {
    api_url = pu.origin + "/api/v3/user?username=" +
              lemmy_query_escape(pu.person) + "&limit=25&sort=New";
  } else {
    api_url = pu.origin + "/api/v3/post/list?limit=25&sort=Hot";
    if (!pu.listing_type.empty()) api_url += "&type_=" + pu.listing_type;
  }

  auto get_following = [&](std::string current,
                           std::string* req_err) -> std::optional<HttpResult> {
    std::optional<HttpResult> r;
    for (int hop = 0; hop < 4; ++hop) {
      std::cerr << "Lemmy: GET " << current << "\n";
      r = https_get(current, lemmy_user_agent(), req_err);
      if (!r) return r;
      if (r->status >= 300 && r->status < 400 && !r->location.empty()) {
        std::string loc = r->location;
        if (loc.rfind("http", 0) != 0) {
          if (!loc.empty() && loc[0] == '/')
            loc = pu.origin + loc;
          else
            loc = pu.origin + "/" + loc;
        }
        current = loc;
        continue;
      }
      break;
    }
    return r;
  };

  std::string req_err;
  std::optional<HttpResult> resp = get_following(api_url, &req_err);
  // PieFed has no /api/v3; it serves the Lemmy-shaped API under /api/alpha.
  std::string api_prefix = "/api/v3/";
  if (resp && resp->status == 404) {
    std::string alt = lemmy_alpha_api_url(api_url);
    if (alt != api_url) {
      std::string alt_err;
      auto alt_resp = get_following(alt, &alt_err);
      if (alt_resp && alt_resp->status == 200) {
        resp = std::move(alt_resp);
        api_prefix = "/api/alpha/";
      }
    }
  } else if (ascii_lower(api_url).find("/api/alpha/") != std::string::npos) {
    api_prefix = "/api/alpha/";
  }
  if (!resp) {
    if (err) *err = req_err.empty() ? "request failed" : req_err;
    return std::nullopt;
  }

  if (resp->status != 200) {
    if (err)
      *err = http_status_error(resp->status) +
             (resp->status == 403 ? " (instance blocked this client)" : "");
    return std::nullopt;
  }

  std::string& body = resp->body;
  size_t start = 0;
  while (start < body.size() &&
         std::isspace(static_cast<unsigned char>(body[start])))
    ++start;
  std::string_view json(body.data() + start, body.size() - start);
  const std::string instance = lemmy_instance_host(pu.origin);
  lemmy_directory_observe(instance, json);

  // Dedicated explorer actions use the same authenticated-free API endpoint
  // as the regular reader, but display directory links instead of attempting
  // to interpret a list of communities/peers as a list of posts.
  const auto directory_entries = lemmy_discover_payload(instance, json);
  auto make_directory_document = [&](std::string_view heading,
                                      bool communities_only,
                                      bool instances_only) {
    Document doc;
    NodeId root = doc.create(NodeKind::Document);
    doc.meta.title = std::string(heading);
    NodeId header = doc.create(NodeKind::Heading, root);
    doc.get(header).level = 1;
    doc.append_text(header, std::string(heading));
    std::set<std::string> seen;
    int count = 0;
    for (const auto& item : directory_entries) {
      if ((communities_only && item.kind != LemmyEntryKind::Community) ||
          (instances_only && item.kind != LemmyEntryKind::Instance) ||
          (!communities_only && !instances_only &&
           item.kind == LemmyEntryKind::Instance)) continue;
      if (instances_only && item.name == instance) continue;
      if (!seen.insert(item.ref).second || ++count > 200) continue;
      NodeId row = doc.create(NodeKind::Paragraph, root);
      InlineSpan link;
      link.kind = InlineKind::Link;
      link.text = item.title;
      link.href = item.ref;
      doc.get(row).spans.push_back(std::move(link));
      if (item.title != item.name || item.score) {
        std::string detail = " · " + item.name;
        if (item.score) detail += " · " + std::to_string(item.score);
        doc.append_text(row, detail);
      }
    }
    if (count == 0) {
      NodeId row = doc.create(NodeKind::Paragraph, root);
      doc.append_text(row, "No public entries returned by this server.");
    }
    return doc;
  };
  if (pu.api_path.find("/community/list") != std::string::npos)
    return make_directory_document("Lemmy communities · " + instance, true, false);
  if (pu.api_path.find("/federated_instances") != std::string::npos)
    return make_directory_document("Lemmy federated servers · " + instance, false, true);
  if (pu.api_path.find("/search") != std::string::npos)
    return make_directory_document("Lemmy search · " + instance, false, false);

  std::vector<LemmyPost> posts;
  std::vector<LemmyPost> comments;
  std::string title;

  // Listing: { "posts": [ post_view, ... ] }
  // Single post (newer Lemmy): { "post_view": ... } without embedded comments —
  // comments come from GET /api/v3/comment/list?post_id=…
  std::string_view post_view = json_object_after_key(json, "post_view");
  if (!post_view.empty()) {
    LemmyPost p = parse_post_view(post_view);
    posts.push_back(p);
    if (!p.title.empty()) title = p.title;
    else if (!p.community.empty()) title = "c/" + p.community;
    // Legacy: comments array on the same payload (older instances).
    auto comment_views = json_object_array_after_key(json, "comments");
    for (const auto& cv : comment_views)
      comments.push_back(parse_comment_view(cv));
  } else {
    auto post_views = json_object_array_after_key(json, "posts");
    for (const auto& pv : post_views)
      posts.push_back(parse_post_view(pv));
    if (!pu.person.empty()) {
      // GetPersonDetails includes both the person's submissions and comments.
      for (const auto& cv : json_object_array_after_key(json, "comments"))
        comments.push_back(parse_comment_view(cv));
    }
    if (!pu.person.empty())
      title = "u/" + pu.person;
    else if (!pu.community.empty())
      title = "c/" + pu.community;
    else if (!pu.api_path.empty())
      title = "Lemmy · " + instance;
    else if (pu.front_page)
      title = "Lemmy · " + instance +
              (pu.listing_type.empty() ? "" : " · " + pu.listing_type);
    else if (!posts.empty() && !posts.front().community.empty())
      title = "c/" + posts.front().community;
    else
      title = "Lemmy";
  }

  // Fetch comments for a single post when the post endpoint omitted them.
  int64_t need_comments_for = 0;
  if (comments.empty() && pu.person.empty()) {
    if (pu.post_id > 0)
      need_comments_for = pu.post_id;
    else if (posts.size() == 1 && posts.front().id > 0)
      need_comments_for = posts.front().id;
  }
  if (need_comments_for > 0) {
    // type_=All: without it anonymous requests use the instance's default
    // listing type (often Local), which drops comments from federated users
    // and can return an empty list for a post showing "24 comments".
    std::string curl =
        pu.origin + api_prefix + "comment/list?post_id=" +
        std::to_string(need_comments_for) +
        "&limit=80&max_depth=8&sort=Hot&type_=All";
    std::cerr << "Lemmy: GET " << curl << "\n";
    std::string cerr;
    auto cresp = https_get(curl, lemmy_user_agent(), &cerr);
    if (cresp && cresp->status == 200 && !cresp->body.empty()) {
      size_t cs = 0;
      while (cs < cresp->body.size() &&
             std::isspace(static_cast<unsigned char>(cresp->body[cs])))
        ++cs;
      std::string_view cjson(cresp->body.data() + cs,
                             cresp->body.size() - cs);
      auto comment_views = json_object_array_after_key(cjson, "comments");
      lemmy_directory_observe(instance, cjson);
      for (const auto& cv : comment_views)
        comments.push_back(parse_comment_view(cv));
    } else {
      std::cerr << "Lemmy: comment list failed"
                << (cerr.empty() ? "" : (": " + cerr)) << "\n";
    }
  }

  std::cerr << "Lemmy: " << posts.size() << " post(s), " << comments.size()
            << " comment(s)\n";
  return build_document(title, posts, comments, pu.origin, !pu.person.empty());
}

#endif  // XANATOO_LEMMY

}  // namespace xanatoo
