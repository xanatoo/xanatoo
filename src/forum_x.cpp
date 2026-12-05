// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// X (Twitter) without an account. x.com itself is a script that draws the
// page, so there is nothing to style; three JSON sources stand in:
//
// - the embed timeline (syndication.twitter.com/srv/timeline-profile): a
//   page whose __NEXT_DATA__ holds about 100 of an account's popular posts
//   in API v1.1 form. X gives logged-out readers no latest-first list.
// - FxTwitter's API (api.fxtwitter.com/2/conversation/ID): a post with the
//   posts above it, the whole text of long posts and the replies, paged.
// - the embed card (cdn.syndication.twimg.com/tweet-result): one post and
//   the one it answers, long posts cut short; used when FxTwitter fails.
//
// Both forms of post become an XPost first, then one set of builders draws
// it. Text indices count code points; v1.1 text is HTML-escaped and the
// indices count the escaped text.

#include "forum_common.hpp"
#include "xanatoo/html_min.hpp"
#include "xanatoo/text_escape.hpp"
#include "xanatoo/time.hpp"
#include "xanatoo/util.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <unordered_set>

namespace xanatoo {

using namespace forum;

namespace {

std::string x_ref(std::string path, std::string cursor = {}) {
  ForumRef r;
  r.site = ForumSite::FxTwitter;
  r.path = std::move(path);
  r.cursor = std::move(cursor);
  return forum_ref_string(r);
}

// A link over code points [start, end) whose text must read `expect`
// (case aside; "" = unchecked) — a guard against indices that do not fit
// the text (FxTwitter sometimes points past a link it already removed).
struct Facet {
  size_t start = 0, end = 0;
  std::string expect;
  TextLink link;
};

struct XMedia {
  bool video = false;
  std::string image;  // photo, or a video's poster
  std::string full;   // photo original
  std::string play;   // video: an MP4
  std::string label;  // "Video (0:56)", "GIF"
  std::string alt;
};

struct XPost {
  std::string id, handle, name, iso;
  std::string text;  // HTML-escaped
  size_t range_start = 0, range_end = std::string::npos;  // code points shown
  std::vector<Facet> facets;
  long long likes = 0, reposts = 0, replies = 0, quotes = 0;
  std::string reply_to_id, reply_to_handle;
  std::vector<XMedia> media;
  std::string card_title, card_text, card_href;
  std::vector<std::pair<std::string, long long>> poll;
  std::vector<XPost> quote;  // zero or one
  bool cut = false;          // a long post whose rest the source left out
  bool metrics = true;       // RSS items have no counts
};

// "Tue May 07 14:20:44 +0000 2024" (v1.1) → "2024-05-07T14:20:44Z"; ISO
// instants pass through.
std::string twitter_time(const std::string& s) {
  char wd[4], mon[4], zone[6];
  int day, h, m, sec, year;
  if (std::sscanf(s.c_str(), "%3s %3s %d %d:%d:%d %5s %d", wd, mon, &day, &h, &m, &sec, zone,
                  &year) != 8)
    return s;
  static const char* kMonths[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                  "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  int mi = 0;
  while (mi < 12 && std::string_view(mon) != kMonths[mi]) ++mi;
  if (mi == 12) return s;
  const std::string_view z(zone);
  const std::string offset =
      z == "+0000" ? "Z" : std::string(z.substr(0, 3)) + ":" + std::string(z.substr(3));
  char buf[40];
  std::snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:%02d%s", year, mi + 1, day, h, m,
                sec, offset.c_str());
  return buf;
}

std::string display_name(const XPost& p) {
  if (p.name.empty()) return "@" + p.handle;
  return p.name + " (@" + p.handle + ")";
}

std::string status_ref(const std::string& handle, const std::string& id) {
  return x_ref((handle.empty() ? std::string("i") : handle) + "/status/" + id);
}

// "https://pbs.twimg.com/media/X.jpg?name=orig" → the same at `size`.
std::string pbs_sized(std::string_view url, std::string_view size) {
  url = url.substr(0, url.find('?'));
  if (!starts_with(url, "https://pbs.twimg.com/media/")) return std::string(url);
  return std::string(url) + "?name=" + std::string(size);
}

std::string duration(long long ms) {
  if (ms <= 0) return {};
  const long long s = (ms + 500) / 1000;
  char buf[24];
  std::snprintf(buf, sizeof(buf), "%lld:%02lld", s / 60, s % 60);
  return buf;
}

XMedia video_media(bool gif, std::string poster, std::string play, long long ms) {
  XMedia m;
  m.video = true;
  m.image = std::move(poster);
  m.play = std::move(play);
  m.label = gif ? "GIF" : "Video";
  if (const std::string d = duration(ms); !gif && !d.empty()) m.label += " (" + d + ")";
  return m;
}

// ---- API v1.1 form: the embed timeline and tweet-result ----

void add_v1_facets(XPost& p, const Json& entities) {
  auto indices = [](const Json& e, Facet& f) {
    const Json* idx = json_get(e, "indices");
    const Json* a = idx ? json_at(*idx, 0) : nullptr;
    const Json* b = idx ? json_at(*idx, 1) : nullptr;
    if (!a || !b) return false;
    f.start = static_cast<size_t>(std::max(0LL, json_number(a)));
    f.end = static_cast<size_t>(std::max(0LL, json_number(b)));
    return f.end > f.start;
  };
  for (const Json& u : arr(entities, "urls")) {
    Facet f;
    if (!indices(u, f)) continue;
    f.expect = str(u, "url");
    f.link.href = str(u, "expanded_url");
    f.link.text = str(u, "display_url");
    if (f.link.href.empty()) f.link.href = f.expect;
    p.facets.push_back(std::move(f));
  }
  for (const Json& u : arr(entities, "user_mentions")) {
    Facet f;
    const std::string name = str(u, "screen_name");
    if (!indices(u, f) || name.empty()) continue;
    f.expect = "@" + name;
    f.link.href = x_ref(name);
    f.link.rel = kRelMention;
    p.facets.push_back(std::move(f));
  }
  for (const auto& [key, sigil] : {std::pair<const char*, const char*>{"hashtags", "#"},
                                   {"symbols", "$"}}) {
    for (const Json& t : arr(entities, key)) {
      Facet f;
      const std::string tag = str(t, "text");
      if (!indices(t, f) || tag.empty()) continue;
      f.expect = sigil + tag;
      f.link.href = *sigil == '#' ? "https://x.com/hashtag/" + url_encode(tag)
                                  : "https://x.com/search?q=" + url_encode(f.expect);
      f.link.rel = kRelTag;
      p.facets.push_back(std::move(f));
    }
  }
  for (const Json& m : arr(entities, "media")) {
    Facet f;
    if (!indices(m, f)) continue;
    f.expect = str(m, "url");
    f.link.drop = true;
    p.facets.push_back(std::move(f));
  }
}

void add_v1_media(XPost& p, const std::vector<Json>& media) {
  for (const Json& m : media) {
    const std::string type = str(m, "type");
    const std::string src = str(m, "media_url_https");
    if (src.empty()) continue;
    if (type == "photo") {
      XMedia x;
      x.image = pbs_sized(src, "medium");
      x.full = pbs_sized(src, "orig");
      x.alt = str(m, "ext_alt_text");
      p.media.push_back(std::move(x));
      continue;
    }
    // video / animated_gif: the MP4 with the highest bit rate.
    std::string play;
    long long best = -1;
    const Json* info = json_get(m, "video_info");
    if (info)
      for (const Json& v : arr(*info, "variants"))
        if (str(v, "content_type") == "video/mp4" && num(v, "bitrate") > best) {
          best = num(v, "bitrate");
          play = str(v, "url");
        }
    XMedia x = video_media(type == "animated_gif", src, play,
                           info ? num(*info, "duration_millis") : 0);
    x.alt = str(m, "ext_alt_text");
    p.media.push_back(std::move(x));
  }
}

// Cards: a link preview (title, description, its address) or a poll.
void add_v1_card(XPost& p, const Json& card, const Json* entities) {
  const Json* values = json_get(card, "binding_values");
  if (!values) return;
  auto value = [&](const std::string& key) {
    const Json* v = json_get(*values, key);
    return v ? str(*v, "string_value") : std::string();
  };
  if (starts_with(str(card, "name"), "poll")) {
    for (int i = 1; i <= 4; ++i) {
      const std::string label = value("choice" + std::to_string(i) + "_label");
      if (label.empty()) break;
      p.poll.emplace_back(label,
                          std::atoll(value("choice" + std::to_string(i) + "_count").c_str()));
    }
    return;
  }
  p.card_title = value("title");
  p.card_text = value("description");
  const std::string tco = value("card_url").empty() ? str(card, "url") : value("card_url");
  p.card_href = tco;
  if (entities)
    for (const Json& u : arr(*entities, "urls"))
      if (str(u, "url") == tco && !str(u, "expanded_url").empty()) p.card_href = str(u, "expanded_url");
  if (!starts_with(p.card_href, "https://") && !starts_with(p.card_href, "http://"))
    p.card_href.clear();
}

XPost from_v1(const Json& t) {
  XPost p;
  p.id = str(t, "id_str");
  if (const Json* u = json_get(t, "user")) {
    p.handle = str(*u, "screen_name");
    p.name = str(*u, "name");
  }
  p.iso = twitter_time(str(t, "created_at"));
  p.text = str(t, "full_text");
  if (p.text.empty()) p.text = str(t, "text");
  if (const Json* r = json_get(t, "display_text_range")) {
    p.range_start = static_cast<size_t>(std::max(0LL, json_number(json_at(*r, 0))));
    if (const Json* e = json_at(*r, 1)) p.range_end = static_cast<size_t>(json_number(e));
  }
  const Json* entities = json_get(t, "entities");
  if (entities) add_v1_facets(p, *entities);
  p.likes = num(t, "favorite_count");
  p.reposts = num(t, "retweet_count");
  p.replies = json_get(t, "reply_count") ? num(t, "reply_count") : num(t, "conversation_count");
  p.quotes = num(t, "quote_count");
  p.reply_to_id = str(t, "in_reply_to_status_id_str");
  p.reply_to_handle = str(t, "in_reply_to_screen_name");
  if (const Json* ext = json_get(t, "extended_entities")) add_v1_media(p, arr(*ext, "media"));
  else add_v1_media(p, arr(t, "mediaDetails"));
  if (const Json* card = json_get(t, "card")) add_v1_card(p, *card, entities);
  const Json* q = json_get(t, "quoted_status");
  if (!q) q = json_get(t, "quoted_tweet");
  if (q && !str(*q, "id_str").empty()) p.quote.push_back(from_v1(*q));
  p.cut = json_get(t, "note_tweet") != nullptr;
  return p;
}

// ---- FxTwitter form ----

XPost from_fx(const Json& s) {
  XPost p;
  p.id = str(s, "id");
  if (const Json* a = json_get(s, "author")) {
    p.handle = str(*a, "screen_name");
    p.name = str(*a, "name");
  }
  p.iso = num(s, "created_timestamp") > 0 ? iso_from_unix(num(s, "created_timestamp"))
                                          : twitter_time(str(s, "created_at"));
  if (const Json* raw = json_get(s, "raw_text")) {
    p.text = str(*raw, "text");
    if (const Json* r = json_get(*raw, "display_text_range")) {
      p.range_start = static_cast<size_t>(std::max(0LL, json_number(json_at(*r, 0))));
      if (const Json* e = json_at(*r, 1)) p.range_end = static_cast<size_t>(json_number(e));
    }
    for (const Json& fc : arr(*raw, "facets")) {
      const Json* idx = json_get(fc, "indices");
      if (!idx) continue;
      Facet f;
      f.start = static_cast<size_t>(std::max(0LL, json_number(json_at(*idx, 0))));
      f.end = static_cast<size_t>(std::max(0LL, json_number(json_at(*idx, 1))));
      const std::string type = str(fc, "type");
      const std::string original = str(fc, "original");
      if (type == "url") {
        f.expect = original;
        f.link.href = str(fc, "replacement");
        f.link.text = str(fc, "display");
      } else if (type == "mention") {
        f.expect = "@" + original;
        f.link.href = x_ref(original);
        f.link.rel = kRelMention;
      } else if (type == "hashtag") {
        f.expect = "#" + original;
        f.link.href = "https://x.com/hashtag/" + url_encode(original);
        f.link.rel = kRelTag;
      } else if (type == "symbol") {
        f.expect = "$" + original;
        f.link.href = "https://x.com/search?q=" + url_encode(f.expect);
        f.link.rel = kRelTag;
      } else if (type == "media") {
        f.expect = original;
        f.link.drop = true;
      } else {
        continue;
      }
      p.facets.push_back(std::move(f));
    }
  } else {
    p.text = str(s, "text");
  }
  p.likes = num(s, "likes");
  p.reposts = num(s, "reposts");
  p.replies = num(s, "replies");
  p.quotes = num(s, "quotes");
  if (const Json* r = json_get(s, "replying_to")) {
    p.reply_to_id = str(*r, "status");
    p.reply_to_handle = str(*r, "screen_name");
  }
  if (const Json* media = json_get(s, "media"))
    for (const Json& m : arr(*media, "all")) {
      const std::string type = str(m, "type");
      if (type == "photo") {
        XMedia x;
        x.image = pbs_sized(str(m, "url"), "medium");
        x.full = pbs_sized(str(m, "url"), "orig");
        x.alt = str(m, "altText");
        if (!x.image.empty()) p.media.push_back(std::move(x));
      } else if (type == "video" || type == "gif") {
        const Json* d = json_get(m, "duration");
        XMedia x = video_media(type == "gif", str(m, "thumbnail_url"), str(m, "url"),
                               d ? static_cast<long long>(d->n * 1000) : 0);
        x.alt = str(m, "altText");
        if (!x.image.empty() || !x.play.empty()) p.media.push_back(std::move(x));
      }
    }
  if (const Json* q = json_get(s, "quote"); q && !str(*q, "id").empty())
    p.quote.push_back(from_fx(*q));
  return p;
}

// ---- drawing ----

// Byte offset of each code point of `s`, and s.size() after the last.
std::vector<size_t> code_points(std::string_view s) {
  std::vector<size_t> at;
  for (size_t i = 0; i < s.size(); ++i)
    if ((static_cast<unsigned char>(s[i]) & 0xC0) != 0x80) at.push_back(i);
  at.push_back(s.size());
  return at;
}

void add_post_text(Document& doc, NodeId parent, const XPost& p,
                   NodeKind kind = NodeKind::Paragraph) {
  const std::vector<size_t> cp = code_points(p.text);
  auto byte = [&](size_t i) { return i < cp.size() ? cp[i] : p.text.size(); };
  size_t from = byte(p.range_start);
  size_t to = std::max(from, byte(std::min(p.range_end, cp.size() - 1)));
  // Reply mentions before the range, media links after it; then blanks.
  while (from < to && (p.text[from] == ' ' || p.text[from] == '\n')) ++from;
  while (to > from && (p.text[to - 1] == ' ' || p.text[to - 1] == '\n')) --to;
  std::vector<TextLink> links;
  for (const Facet& f : p.facets) {
    const size_t a = byte(f.start), b = byte(f.end);
    if (a < from || b > to || b <= a) continue;
    if (!f.expect.empty() &&
        ascii_lower(std::string_view(p.text).substr(a, b - a)) != ascii_lower(f.expect))
      continue;
    TextLink l = f.link;
    l.start = a - from;
    l.end = b - from;
    links.push_back(std::move(l));
  }
  std::string text = p.text.substr(from, to - from);
  if (p.cut) text += "…";
  add_linked_text(doc, parent, text, std::move(links), kind, true);
}

void add_media(Document& doc, NodeId parent, const XPost& p) {
  for (const XMedia& m : p.media) {
    if (!m.image.empty()) {
      NodeId im = doc.create(NodeKind::Image, parent);
      doc.get(im).src = m.image;
      doc.get(im).alt = m.alt;
      if (!m.full.empty() && m.full != m.image) {
        InlineSpan link;
        link.kind = InlineKind::Link;
        link.href = m.full;
        doc.get(im).spans.push_back(std::move(link));
      }
    }
    if (m.video && !m.play.empty())
      add_link(doc, doc.create(NodeKind::Caption, parent), m.label, m.play, InlineRole::Metadata);
  }
  if (!p.poll.empty()) {
    NodeId para = doc.create(NodeKind::Paragraph, parent);
    add_meta(doc, para, "Poll: ");
    for (size_t i = 0; i < p.poll.size(); ++i) {
      if (i) add_meta(doc, para, " · ");
      doc.append_text(para, p.poll[i].first);
      add_meta(doc, para, " (" + compact_count(p.poll[i].second, "vote", "votes") + ")");
    }
  }
  if (!p.card_href.empty()) {
    NodeId card = doc.create(NodeKind::Paragraph, parent);
    add_link(doc, card, p.card_title.empty() ? p.card_href : p.card_title, p.card_href);
    if (!p.card_text.empty()) add_meta(doc, card, " — " + p.card_text);
  }
}

// One quoted post: a single BlockQuote whose children are the author line,
// the body paragraphs and any media. The bar is drawn around all of them.
void add_quoted(Document& doc, NodeId parent, const XPost& q) {
  NodeId quote = doc.create(NodeKind::BlockQuote, parent);
  NodeId by = doc.create(NodeKind::Paragraph, quote);
  add_link(doc, by, display_name(q), status_ref(q.handle, q.id), InlineRole::Metadata);
  add_post_text(doc, quote, q);
  add_media(doc, quote, q);
}

// One post as a Message. `reply_to`: the label of the post it answers when
// that one is in the document. `listed`: in a list, where the replies are
// behind a link to the post's page.
NodeId add_post(Document& doc, NodeId thread, const XPost& p, const std::string& reply_to,
                bool indent, bool listed) {
  MsgHead h;
  h.label = p.id;
  h.author = display_name(p);
  if (!p.handle.empty()) h.author_href = x_ref(p.handle);
  h.iso = p.iso;
  h.permalink = status_ref(p.handle, p.id);
  h.reply_to = reply_to;
  h.indent = indent;
  if (p.metrics) {
    std::string score = compact_count(p.likes, "like", "likes");
    if (p.replies > 0 && !listed) score += " · " + compact_count(p.replies, "reply", "replies");
    if (p.reposts > 0) score += " · " + compact_count(p.reposts, "repost", "reposts");
    if (p.quotes > 0) score += " · " + compact_count(p.quotes, "quote", "quotes");
    h.score = score;
  }
  NodeId msg = add_message(doc, thread, h);
  if (reply_to.empty() && !p.reply_to_id.empty()) {
    NodeId cap = doc.create(NodeKind::Caption, msg);
    add_meta(doc, cap, "Reply to ");
    add_link(doc, cap, "@" + p.reply_to_handle, status_ref(p.reply_to_handle, p.reply_to_id),
             InlineRole::Metadata);
  }
  add_post_text(doc, msg, p);
  add_media(doc, msg, p);
  for (const XPost& q : p.quote) add_quoted(doc, msg, q);
  if (listed)
    add_link(doc, doc.create(NodeKind::Caption, msg),
             p.cut ? "whole post" + std::string(p.replies > 0 ? " · " : "") +
                         (p.replies > 0 ? compact_count(p.replies, "reply", "replies") : "")
                   : p.replies > 0 ? compact_count(p.replies, "reply", "replies") : "discuss",
             status_ref(p.handle, p.id), InlineRole::Metadata);
  return msg;
}

// x.com and twitter.com links in posts stay native.
void native_links(Document& doc) {
  map_links(doc, [](std::string& href) {
    if (std::string r = forum_ref_from_web_url(href); starts_with(r, "twitter:")) href = r;
  });
}

std::string handle_of(const ForumRef& ref) { return ref.path.substr(0, ref.path.find('/')); }

}  // namespace

std::optional<Json> x_next_data(std::string_view html) {
  const size_t id = html.find("id=\"__NEXT_DATA__\"");
  if (id == std::string_view::npos) return std::nullopt;
  const size_t open = html.find('>', id);
  if (open == std::string_view::npos) return std::nullopt;
  const size_t close = html.find("</script>", open);
  if (close == std::string_view::npos) return std::nullopt;
  return json_parse(html.substr(open + 1, close - open - 1));
}

namespace {

// https URL in `html` at `at` (the 'h'), running to the next quote or
// whitespace. Empty when it is not an https URL.
std::string https_url_at(std::string_view html, size_t at) {
  if (!starts_with(html.substr(at), "https://")) return {};
  size_t end = at;
  while (end < html.size() && html[end] != '"' && html[end] != '\'' &&
         html[end] != ' ' && html[end] != '<' && html[end] != '>')
    ++end;
  return std::string(html.substr(at, end - at));
}

bool url_path_is(std::string_view url, std::string_view path) {
  const size_t scheme = url.find("://");
  if (scheme == std::string_view::npos) return false;
  std::string_view rest = url.substr(scheme + 3);
  const size_t slash = rest.find('/');
  if (slash == std::string_view::npos) return path.empty();
  rest = rest.substr(slash + 1);
  const size_t cut = rest.find_first_of("?#");
  if (cut != std::string_view::npos) rest = rest.substr(0, cut);
  while (!rest.empty() && rest.back() == '/') rest.remove_suffix(1);
  return rest == path;
}

void add_instance(std::vector<std::string>& out, const std::string& url,
                  std::string_view path) {
  if (url.empty() || !url_path_is(url, path)) return;
  const size_t slash = url.find('/', 8);
  const std::string host =
      ascii_lower(url.substr(8, slash == std::string::npos ? std::string::npos : slash - 8));
  if (host == "xnotme.com" || host == "www.xnotme.com" ||
      starts_with(host, "xnotme.com:"))
    return;
  if (std::find(out.begin(), out.end(), url) == out.end()) out.push_back(url);
}

}  // namespace

std::vector<std::string> xnotme_instance_urls(std::string_view html,
                                             std::string_view path) {
  std::vector<std::string> out;
  const std::string lower = ascii_lower(html);
  // The auto-selected instance is a meta refresh; the rest are plain links.
  if (size_t eq = lower.find("http-equiv=\"refresh\""); eq != std::string::npos) {
    const size_t url = lower.find("url=", eq);
    const size_t tag = lower.find('>', eq);
    if (url != std::string::npos && (tag == std::string::npos || url < tag))
      add_instance(out, https_url_at(html, url + 4), path);
  }
  for (size_t at = 0; (at = lower.find("https://", at)) != std::string::npos; ++at)
    add_instance(out, https_url_at(html, at), path);
  return out;
}

Document x_timeline_document(const Json& data, const ForumRef& ref) {
  Document doc;
  const std::string handle = handle_of(ref);
  std::vector<XPost> posts;
  const Json* owner = nullptr;
  if (const Json* entries = json_path(data, "props/pageProps/timeline/entries"))
    for (const Json& e : entries->items) {
      const Json* t = json_path(e, "content/tweet");
      if (str(e, "type") != "tweet" || !t || str(*t, "id_str").empty()) continue;
      posts.push_back(from_v1(*t));
      const Json* u = json_get(*t, "user");
      if (!owner && u && ascii_lower(str(*u, "screen_name")) == ascii_lower(handle)) owner = u;
    }
  std::string title = "@" + handle;
  if (owner) {
    XPost who;
    who.handle = str(*owner, "screen_name");
    who.name = str(*owner, "name");
    title = display_name(who);
  }
  NodeId thread = start_document(doc, "X — " + title);
  if (owner) {
    if (const std::string bio = html_decode_entities(str(*owner, "description")); !bio.empty())
      append_plain(doc, thread, bio);
    NodeId stats = doc.create(NodeKind::Paragraph, thread);
    add_meta(doc, stats, compact_count(num(*owner, "followers_count"), "follower", "followers"));
    add_sep(doc, stats);
    add_meta(doc, stats, compact(num(*owner, "friends_count")) + " following");
    add_sep(doc, stats);
    add_meta(doc, stats, compact_count(num(*owner, "statuses_count"), "post", "posts"));
    if (const std::string where = str(*owner, "location"); !where.empty()) {
      add_sep(doc, stats);
      add_meta(doc, stats, where);
    }
  }
  if (posts.empty()) {
    add_note(doc, doc.root,
             "No posts: the account does not exist, is protected, or X shows its posts to "
             "no one without an account.");
  } else {
    add_note(doc, thread,
             "X shows readers without an account " + std::to_string(posts.size()) +
                 " of an account's popular posts, not its latest ones. Newest first.");
    std::stable_sort(posts.begin(), posts.end(),
                     [](const XPost& a, const XPost& b) { return a.iso > b.iso; });
    for (const XPost& p : posts) add_post(doc, thread, p, {}, false, true);
  }
  native_links(doc);
  add_web_link(doc, doc.root, ref);
  return doc;
}

Document x_conversation_document(const Json& reply, const ForumRef& ref) {
  Document doc;
  const Json* status = json_get(reply, "status");
  if (!status || str(*status, "id").empty()) {
    start_document(doc, "X");
    add_note(doc, doc.root, "Post not found (deleted, protected or hidden from logged-out readers).");
    add_web_link(doc, doc.root, ref);
    return doc;
  }
  const XPost main = from_fx(*status);
  NodeId thread = start_document(doc, "X — " + display_name(main));
  // The posts above it (and the post), oldest first.
  std::vector<XPost> above;
  for (const Json& t : arr(reply, "thread"))
    if (!str(t, "id").empty()) above.push_back(from_fx(t));
  if (std::none_of(above.begin(), above.end(), [&](const XPost& p) { return p.id == main.id; }))
    above.push_back(main);
  std::unordered_set<std::string> shown;
  for (const XPost& p : above) {
    add_post(doc, thread, p.id == main.id ? main : p,
             shown.count(p.reply_to_id) ? p.reply_to_id : std::string(), false, false);
    shown.insert(p.id);
  }
  size_t replies = 0;
  for (const Json& r : arr(reply, "replies")) {
    if (str(r, "id").empty()) continue;
    const XPost p = from_fx(r);
    const bool known = shown.count(p.reply_to_id) > 0;
    add_post(doc, thread, p, known ? p.reply_to_id : std::string(), known, false);
    shown.insert(p.id);
    ++replies;
  }
  if (const std::string cursor = json_string(json_path(reply, "cursor/bottom"));
      !cursor.empty() && replies > 0)
    add_link(doc, doc.create(NodeKind::Paragraph, doc.root), "More replies →",
             x_ref(ref.path, url_encode(cursor)));
  native_links(doc);
  add_web_link(doc, doc.root, ref);
  return doc;
}

Document x_tweet_document(const Json& reply, const ForumRef& ref, const std::string& why) {
  Document doc;
  if (str(reply, "__typename") != "Tweet" || str(reply, "id_str").empty()) {
    start_document(doc, "X");
    std::string text = json_string(json_path(reply, "tombstone/text/text"));
    add_note(doc, doc.root, text.empty() ? "Post not available." : text);
    add_web_link(doc, doc.root, ref);
    return doc;
  }
  const XPost main = from_v1(reply);
  NodeId thread = start_document(doc, "X — " + display_name(main));
  std::string above;
  if (const Json* parent = json_get(reply, "parent"); parent && !str(*parent, "id_str").empty()) {
    const XPost p = from_v1(*parent);
    add_post(doc, thread, p, {}, false, false);
    if (p.id == main.reply_to_id) above = p.id;
  }
  add_post(doc, thread, main, above, false, false);
  add_note(doc, doc.root,
           std::string(main.cut ? "Only the start of this long post, and no replies"
                                : "No replies") +
               ": FxTwitter (api.fxtwitter.com) did not answer" +
               (why.empty() ? std::string(".") : " (" + why + ")."));
  native_links(doc);
  add_web_link(doc, doc.root, ref);
  return doc;
}

namespace {

// Text of the first `<tag …>…</tag>` in `xml`, CDATA unwrapped. "" when absent.
std::string xml_elem(std::string_view xml, std::string_view tag) {
  const std::string open = "<" + std::string(tag);
  size_t at = 0;
  while ((at = xml.find(open, at)) != std::string_view::npos) {
    const char after = at + open.size() < xml.size() ? xml[at + open.size()] : '>';
    if (after != '>' && after != ' ' && after != '\t' && after != '\n' && after != '/') {
      at += open.size();
      continue;
    }
    if (after == '/') return {};
    const size_t gt = xml.find('>', at);
    if (gt == std::string_view::npos) return {};
    const std::string close = "</" + std::string(tag) + ">";
    const size_t end = xml.find(close, gt);
    if (end == std::string_view::npos) return {};
    std::string_view body = xml.substr(gt + 1, end - gt - 1);
    if (starts_with(body, "<![CDATA[")) {
      body.remove_prefix(9);
      if (ends_with(body, "]]>")) body.remove_suffix(3);
    }
    return std::string(body);
  }
  return {};
}

std::string xml_attr(std::string_view xml, std::string_view attr) {
  const std::string key = std::string(attr) + "=\"";
  const size_t at = xml.find(key);
  if (at == std::string_view::npos) return {};
  const size_t start = at + key.size();
  const size_t end = xml.find('"', start);
  if (end == std::string_view::npos) return {};
  return std::string(xml.substr(start, end - start));
}

// "Fri, 04 Dec 2026 16:48:18 GMT" → ISO-8601. Other forms pass through.
std::string rss_time(std::string_view s) {
  trim_ascii(s);
  int day, year, h, m, sec;
  char mon[8] = {};
  if (std::sscanf(std::string(s).c_str(), "%*s %d %7s %d %d:%d:%d", &day, mon, &year, &h, &m,
                  &sec) != 6)
    return std::string(s);
  static const char* kMonths[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                  "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  int mi = 0;
  while (mi < 12 && std::string_view(mon) != kMonths[mi]) ++mi;
  if (mi == 12) return std::string(s);
  char buf[40];
  std::snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:%02dZ", year, mi + 1, day, h, m, sec);
  return buf;
}

// "https://host/Handle/status/ID…" → handle and id. False otherwise.
bool status_in_url(std::string_view url, std::string& handle, std::string& id) {
  const size_t scheme = url.find("://");
  std::string_view path = scheme == std::string_view::npos ? url : url.substr(scheme + 3);
  const size_t slash = path.find('/');
  if (slash == std::string_view::npos) return false;
  path.remove_prefix(slash + 1);
  const size_t st = path.find("/status/");
  if (st == std::string_view::npos || st == 0) return false;
  handle = std::string(path.substr(0, st));
  std::string_view rest = path.substr(st + 8);
  size_t n = 0;
  while (n < rest.size() && rest[n] >= '0' && rest[n] <= '9') ++n;
  if (n == 0) return false;
  id = std::string(rest.substr(0, n));
  return true;
}

// Plain text stored the way the JSON readers store it: entities escaped,
// so add_post_text can decode them.
std::string as_escaped(std::string_view plain) {
  std::string out;
  out.reserve(plain.size());
  for (char c : plain) {
    if (c == '&') out += "&amp;";
    else if (c == '<') out += "&lt;";
    else if (c == '>') out += "&gt;";
    else out += c;
  }
  return out;
}

// A teapawt/Nitter quote is one <blockquote> whose markup does not nest:
// an author line, a paragraph that contains another paragraph, a card
// <img>, and an unclosed <footer> with the status link. The readable
// quote is the paragraph text; the card image is a link preview, not a
// photo of the quoting post.
void erase_region(std::string& html, std::string_view open, std::string_view close) {
  size_t at = 0;
  while ((at = html.find(open, at)) != std::string::npos) {
    const size_t end = html.find(close, at + open.size());
    if (end == std::string::npos) {
      html.erase(at);
      return;
    }
    html.erase(at, end + close.size() - at);
  }
}

void erase_open_tags(std::string& html, std::string_view name) {
  const std::string open = "<" + std::string(name);
  size_t at = 0;
  while ((at = html.find(open, at)) != std::string::npos) {
    const size_t gt = html.find('>', at);
    if (gt == std::string::npos) {
      html.erase(at);
      return;
    }
    html.erase(at, gt + 1 - at);
  }
}

// "https://instance/t.co/ID" is a frontend rewrite of a t.co link, not
// the address the post linked.
bool frontend_tco(std::string_view line) {
  if (!starts_with(line, "https://") && !starts_with(line, "http://")) return false;
  const size_t slash = line.find('/', line.find("://") + 3);
  return slash != std::string_view::npos && starts_with(line.substr(slash), "/t.co/");
}

std::string quote_plain(std::string_view html) {
  std::string raw;
  raw.reserve(html.size());
  for (size_t i = 0; i < html.size(); ++i) {
    const bool tag = html[i] == '<' && i + 1 < html.size() &&
                     (std::isalpha(static_cast<unsigned char>(html[i + 1])) ||
                      html[i + 1] == '/' || html[i + 1] == '!');
    if (!tag) {
      raw.push_back(html[i]);
      continue;
    }
    const size_t e = html_tag_end(html, i);
    if (e == std::string_view::npos) break;
    size_t n = i + 1 + (html[i + 1] == '/');
    size_t ne = n;
    while (ne < html.size() && std::isalnum(static_cast<unsigned char>(html[ne]))) ++ne;
    const std::string name = ascii_lower(html.substr(n, ne - n));
    if (name == "br" || name == "p") raw.push_back('\n');
    i = e;
  }
  const std::string decoded = html_decode_entities(raw);
  std::string out;
  size_t at = 0;
  while (at < decoded.size()) {
    const size_t nl = decoded.find('\n', at);
    const size_t end = nl == std::string::npos ? decoded.size() : nl;
    // A view into `decoded`, not substr's temporary string.
    std::string_view line(decoded.data() + at, end - at);
    trim_ascii(line);
    std::string one;
    bool space = false;
    for (char c : line) {
      if (c == ' ' || c == '\t' || c == '\r') {
        space = !one.empty();
        continue;
      }
      if (space) one.push_back(' ');
      space = false;
      one.push_back(c);
    }
    if (!one.empty() && !frontend_tco(one)) {
      if (!out.empty()) out += "\n\n";
      out += one;
    }
    if (nl == std::string::npos) break;
    at = nl + 1;
  }
  return out;
}

// One quoted post from a description's <blockquote>…</blockquote>.
XPost quote_from_html(std::string_view quote) {
  XPost q;
  q.metrics = false;
  // The first "https://…" in the quote is often a rewritten t.co link.
  // The status address is the /status/ path itself.
  for (size_t at = 0; (at = quote.find("/status/", at)) != std::string_view::npos; at += 8) {
    size_t h = at;
    while (h > 0 && quote[h - 1] != '/' && quote[h - 1] != '"' && quote[h - 1] != '\'' &&
           quote[h - 1] != '>')
      --h;
    std::string_view hv(quote.data() + h, at - h);
    if (hv.empty() || hv.find(':') != std::string_view::npos) continue;
    size_t n = 0;
    const size_t digits = at + 8;
    while (digits + n < quote.size() && quote[digits + n] >= '0' && quote[digits + n] <= '9') ++n;
    if (n == 0) continue;
    q.handle = std::string(hv);
    q.id = std::string(quote.substr(digits, n));
    break;
  }
  const size_t b = quote.find("<b>");
  const size_t be = b == std::string_view::npos ? std::string_view::npos : quote.find("</b>", b);
  if (b != std::string_view::npos && be != std::string_view::npos) {
    const std::string bold = html_to_plain(quote.substr(b + 3, be - b - 3));
    const size_t at = bold.rfind("(@");
    const size_t end = at == std::string::npos ? std::string::npos : bold.find(')', at);
    if (at != std::string::npos && end != std::string::npos) {
      if (q.handle.empty()) q.handle = bold.substr(at + 2, end - at - 2);
      std::string_view name = std::string_view(bold).substr(0, at);
      trim_ascii(name);
      q.name = std::string(name);
    }
  }
  size_t img = 0;
  while ((img = quote.find("<img", img)) != std::string_view::npos) {
    const size_t gt = quote.find('>', img);
    const std::string_view tag =
        quote.substr(img, gt == std::string_view::npos ? std::string_view::npos : gt - img);
    const std::string src = xml_attr(tag, "src");
    if (src.find("card_img") != std::string::npos || src.find("/card_") != std::string::npos) {
      q.card_title = html_decode_entities(xml_attr(tag, "alt"));
    }
    if (gt == std::string_view::npos) break;
    img = gt;
  }
  std::string body(quote);
  erase_region(body, "<footer", "</footer>");
  erase_region(body, "<b>", "</b>");
  erase_open_tags(body, "img");
  q.text = as_escaped(quote_plain(body));
  if (!q.card_title.empty() && q.text.find(q.card_title) == std::string::npos) {
    if (!q.text.empty()) q.text += "\n\n";
    q.text += as_escaped(q.card_title);
  }
  return q;
}

std::string first_p(std::string_view html) {
  const size_t open = html.find("<p");
  if (open == std::string_view::npos) return html_to_plain(html);
  const size_t gt = html.find('>', open);
  const size_t end = html.find("</p>", gt == std::string_view::npos ? open : gt);
  if (gt == std::string_view::npos || end == std::string_view::npos)
    return html_to_plain(html);
  return html_to_plain(html.substr(gt + 1, end - gt - 1));
}

XPost post_from_item(std::string_view item) {
  XPost p;
  p.metrics = false;
  const std::string link = xml_elem(item, "link");
  const std::string guid = xml_elem(item, "guid");
  std::string from_link_handle, from_link_id;
  status_in_url(link, from_link_handle, from_link_id);
  if (guid.find_first_not_of("0123456789") == std::string::npos && !guid.empty()) p.id = guid;
  else p.id = from_link_id;
  p.handle = from_link_handle;
  std::string creator = xml_elem(item, "dc:creator");
  if (creator.empty()) creator = xml_elem(item, "creator");
  if (starts_with(creator, "@")) creator.erase(0, 1);
  if (!creator.empty() && creator.find(' ') == std::string::npos) p.handle = creator;
  p.iso = rss_time(xml_elem(item, "pubDate"));
  if (p.iso.empty()) p.iso = rss_time(xml_elem(item, "pubdate"));
  const std::string desc = xml_elem(item, "description");
  p.text = as_escaped(first_p(desc));
  std::vector<std::pair<size_t, size_t>> quotes;
  for (size_t bq = 0; (bq = desc.find("<blockquote", bq)) != std::string::npos;) {
    const size_t bq_end = desc.find("</blockquote>", bq);
    const size_t end = bq_end == std::string::npos ? desc.size() : bq_end + 13;
    quotes.emplace_back(bq, end);
    XPost q = quote_from_html(desc.substr(bq, end - bq));
    bq = end;
    if (!q.id.empty() && !q.text.empty()) p.quote.push_back(std::move(q));
  }
  const std::string enc = xml_attr(item, "url");
  auto add_image = [&](const std::string& src) {
    if (!starts_with(src, "https://")) return;
    if (src.find("pbs.twimg.com") == std::string::npos && src.find("/media/") == std::string::npos)
      return;
    XMedia m;
    m.image = src;
    m.full = src;
    p.media.push_back(std::move(m));
  };
  if (item.find("<enclosure") != std::string_view::npos) add_image(enc);
  size_t img = 0;
  while ((img = desc.find("<img", img)) != std::string::npos) {
    const size_t end = desc.find('>', img);
    const bool in_quote = std::any_of(quotes.begin(), quotes.end(), [&](const auto& span) {
      return img >= span.first && img < span.second;
    });
    if (!in_quote)
      add_image(xml_attr(desc.substr(img, end == std::string::npos ? std::string::npos : end - img),
                         "src"));
    if (end == std::string::npos) break;
    img = end;
  }
  return p;
}

void to_twitter_refs(Document& doc) {
  for (Node& n : doc.nodes)
    for (InlineSpan& s : n.spans)
      if (starts_with(s.href, "fxtwitter:")) s.href.replace(0, 10, "twitter:");
}

}  // namespace

std::optional<Document> x_rss_document(std::string_view xml, const ForumRef& ref) {
  if (xml.find("<rss") == std::string_view::npos && xml.find("<RSS") == std::string_view::npos)
    return std::nullopt;
  const size_t channel_at = xml.find("<channel");
  if (channel_at == std::string_view::npos) return std::nullopt;
  std::vector<XPost> posts;
  size_t at = channel_at;
  while ((at = xml.find("<item", at)) != std::string_view::npos) {
    const size_t end = xml.find("</item>", at);
    if (end == std::string_view::npos) break;
    XPost p = post_from_item(xml.substr(at, end - at));
    at = end + 7;
    if (p.id.empty() || p.text.empty()) continue;
    posts.push_back(std::move(p));
  }
  if (posts.empty()) return std::nullopt;
  const std::string channel(xml.substr(channel_at, xml.find("<item", channel_at) - channel_at));
  std::string title = html_to_plain(xml_elem(channel, "title"));
  if (title.empty()) title = "@" + handle_of(ref);
  Document doc;
  NodeId thread = start_document(doc, "X — " + title);
  std::string bio = html_to_plain(xml_elem(channel, "description"));
  if (size_t bar = bio.find(" | "); bar != std::string::npos) bio.resize(bar);
  if (!bio.empty() && ref.path.find('/') == std::string::npos) append_plain(doc, thread, bio);
  add_note(doc, thread,
           ref.path.find("/status/") == std::string::npos
               ? "Latest posts from a public frontend, not X's selection of popular posts."
               : "This post, from a public frontend.");
  for (const XPost& p : posts) add_post(doc, thread, p, {}, false, true);
  native_links(doc);
  to_twitter_refs(doc);
  add_web_link(doc, doc.root, ref);
  return doc;
}

}  // namespace xanatoo
