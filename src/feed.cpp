// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// RSS 2.0 / RSS 1.0 / Atom reader. A small tolerant XML reader builds an
// element tree (names lower-cased, prefixes kept: "content:encoded");
// a feed of titled entries becomes a Section of Article + Header + Caption
// nodes (real headings for the outline); one without titles (micro-blogs)
// a Thread of Message cards. Entry HTML goes through html_min.

#include "xanatoo/attribution.hpp"
#include "xanatoo/feed.hpp"
#include "xanatoo/http_status.hpp"
#include "xanatoo/icalendar.hpp"
#include "xanatoo/media.hpp"  // is_playable_type
#include "xanatoo/util.hpp"

#include "xanatoo/html_min.hpp"
#include "xanatoo/https.hpp"
#include "xanatoo/jats.hpp"
#include "xanatoo/version.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

namespace xanatoo {

namespace {

// --- XML ------------------------------------------------------------------

struct XmlNode {
  std::string name;   // lower case, prefix kept
  std::string attrs;  // raw attribute text, read with html_attr
  std::vector<size_t> kids;
  std::string text;   // direct text + CDATA, entities decoded
  size_t inner_begin = 0;
  size_t inner_end = 0;  // raw markup between start and end tag
};

using XmlTree = std::vector<XmlNode>;  // [0] = document node

size_t xml_tag_end(std::string_view s, size_t lt) {
  char quote = 0;
  for (size_t i = lt + 1; i < s.size(); ++i) {
    char c = s[i];
    if (quote) {
      if (c == quote) quote = 0;
    } else if (c == '"' || c == '\'') {
      quote = c;
    } else if (c == '>') {
      return i;
    }
  }
  return std::string_view::npos;
}

std::string xml_name(std::string_view s) {
  size_t e = 0;
  while (e < s.size() && !std::isspace(static_cast<unsigned char>(s[e])) &&
         s[e] != '/' && s[e] != '>')
    ++e;
  return ascii_lower(s.substr(0, e));
}

// Skip "<!…>" (a DOCTYPE may carry a [ … ] internal subset).
size_t skip_decl(std::string_view s, size_t i) {
  int depth = 0;
  for (size_t k = i + 2; k < s.size(); ++k) {
    if (s[k] == '[') ++depth;
    else if (s[k] == ']') --depth;
    else if (s[k] == '>' && depth <= 0) return k + 1;
  }
  return s.size();
}

XmlTree parse_xml(std::string_view s) {
  XmlTree t(1);
  std::vector<size_t> stack{0};
  size_t i = 0;
  while (i < s.size()) {
    if (s[i] != '<') {
      size_t lt = s.find('<', i);
      if (lt == std::string_view::npos) lt = s.size();
      t[stack.back()].text += html_decode_entities(s.substr(i, lt - i));
      i = lt;
      continue;
    }
    std::string_view rest = s.substr(i);
    if (starts_with(rest, "<!--")) {
      size_t e = s.find("-->", i + 4);
      i = e == std::string_view::npos ? s.size() : e + 3;
    } else if (starts_with(rest, "<![CDATA[")) {
      size_t e = s.find("]]>", i + 9);
      size_t end = e == std::string_view::npos ? s.size() : e;
      t[stack.back()].text.append(s.substr(i + 9, end - i - 9));
      i = e == std::string_view::npos ? s.size() : e + 3;
    } else if (starts_with(rest, "<!")) {
      i = skip_decl(s, i);
    } else if (starts_with(rest, "<?")) {
      size_t e = s.find("?>", i + 2);
      i = e == std::string_view::npos ? s.size() : e + 2;
    } else if (starts_with(rest, "</")) {
      size_t e = xml_tag_end(s, i);
      if (e == std::string_view::npos) break;
      std::string name = xml_name(s.substr(i + 2));
      for (size_t k = stack.size(); k-- > 1;) {
        if (t[stack[k]].name != name) continue;
        t[stack[k]].inner_end = i;
        while (stack.size() > k) {
          if (t[stack.back()].inner_end == 0) t[stack.back()].inner_end = i;
          stack.pop_back();
        }
        break;
      }
      i = e + 1;
    } else {
      size_t e = xml_tag_end(s, i);
      if (e == std::string_view::npos) break;
      std::string_view inside = s.substr(i + 1, e - i - 1);
      const bool self_close = !inside.empty() && inside.back() == '/';
      if (self_close) inside.remove_suffix(1);
      XmlNode n;
      n.name = xml_name(inside);
      n.attrs = std::string(inside.substr(std::min(inside.size(), n.name.size())));
      n.inner_begin = n.inner_end = e + 1;
      const size_t id = t.size();
      t[stack.back()].kids.push_back(id);
      t.push_back(std::move(n));
      if (!self_close) {
        t[id].inner_end = 0;
        stack.push_back(id);
      }
      i = e + 1;
    }
  }
  for (size_t k = 1; k < stack.size(); ++k)
    if (t[stack[k]].inner_end == 0) t[stack[k]].inner_end = s.size();
  return t;
}

const XmlNode* child(const XmlTree& t, const XmlNode& n, std::string_view name) {
  for (size_t k : n.kids)
    if (t[k].name == name) return &t[k];
  return nullptr;
}

std::vector<const XmlNode*> children(const XmlTree& t, const XmlNode& n,
                                     std::string_view name) {
  std::vector<const XmlNode*> out;
  for (size_t k : n.kids)
    if (t[k].name == name) out.push_back(&t[k]);
  return out;
}

// Whitespace runs (newlines and indentation from pretty-printed XML)
// collapsed to one space, ends trimmed.
std::string trimmed(std::string_view s) {
  std::string out;
  bool space = false;
  for (char c : s) {
    if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
      space = !out.empty();
      continue;
    }
    if (space) out.push_back(' ');
    space = false;
    out.push_back(c);
  }
  return out;
}

std::string child_text(const XmlTree& t, const XmlNode& n, std::string_view name) {
  const XmlNode* c = child(t, n, name);
  return c ? trimmed(c->text) : std::string{};
}

std::string_view inner_markup(std::string_view src, const XmlNode& n) {
  if (n.inner_end <= n.inner_begin || n.inner_end > src.size()) return {};
  return src.substr(n.inner_begin, n.inner_end - n.inner_begin);
}

// Root element of a document, skipping prolog / comments.
std::string root_name(std::string_view s) {
  size_t i = 0;
  while (i < s.size()) {
    size_t lt = s.find('<', i);
    if (lt == std::string_view::npos) return {};
    std::string_view rest = s.substr(lt);
    if (starts_with(rest, "<?")) {
      size_t e = s.find("?>", lt);
      if (e == std::string_view::npos) return {};
      i = e + 2;
    } else if (starts_with(rest, "<!--")) {
      size_t e = s.find("-->", lt);
      if (e == std::string_view::npos) return {};
      i = e + 3;
    } else if (starts_with(rest, "<!")) {
      i = skip_decl(s, lt);
    } else {
      return xml_name(rest.substr(1));
    }
  }
  return {};
}

// --- feed mapping ----------------------------------------------------------

// "2026-10-27T10:00:00Z" / "Mon, 27 Oct 2026 10:00:00 +0000" → "2026-10-27 10:00 UTC".
std::string format_date(std::string_view raw) {
  const std::string clean = trimmed(raw);
  std::string_view d = clean;
  if (d.size() >= 16 && d[4] == '-' && d[7] == '-' && (d[10] == 'T' || d[10] == ' ')) {
    std::string zone(d.substr(16));
    if (size_t z = zone.find_first_of("Z+-"); z != std::string::npos)
      zone = zone.substr(z);
    else
      zone.clear();
    std::string out = std::string(d.substr(0, 10)) + " " + std::string(d.substr(11, 5));
    if (zone == "Z" || zone == "+00:00") out += " UTC";
    else if (!zone.empty()) out += " " + zone;
    return out;
  }
  std::string_view r = d;
  if (size_t comma = r.find(','); comma != std::string_view::npos && comma < 5)
    r.remove_prefix(comma + 1);
  std::istringstream in{std::string(r)};
  std::string day, mon, year, time, zone;
  in >> day >> mon >> year >> time >> zone;
  static const char* kMonths[] = {"jan", "feb", "mar", "apr", "may", "jun",
                                  "jul", "aug", "sep", "oct", "nov", "dec"};
  int m = 0;
  for (int k = 0; k < 12; ++k)
    if (ascii_lower(mon).rfind(kMonths[k], 0) == 0) m = k + 1;
  if (m == 0 || year.size() != 4 || day.empty() || day.size() > 2 ||
      time.size() < 5)
    return std::string(d);
  char buf[32];
  std::snprintf(buf, sizeof(buf), "%s-%02d-%02d %s", year.c_str(), m,
                std::atoi(day.c_str()), time.substr(0, 5).c_str());
  std::string out = buf;
  if (zone == "+0000" || zone == "GMT" || zone == "UT" || zone == "UTC" || zone == "Z")
    out += " UTC";
  else if (!zone.empty())
    out += " " + zone;
  return out;
}

// The entry date as ISO 8601 for a datetime attribute: Atom dates as
// given, RSS (RFC 822) dates converted; "" when not recognised.
std::string iso_datetime(std::string_view raw) {
  const std::string clean = trimmed(raw);
  std::string_view d = clean;
  if (d.size() >= 10 && d[4] == '-' && d[7] == '-') return clean;
  std::string_view r = d;
  if (size_t comma = r.find(','); comma != std::string_view::npos && comma < 5)
    r.remove_prefix(comma + 1);
  std::istringstream in{std::string(r)};
  std::string day, mon, year, time, zone;
  in >> day >> mon >> year >> time >> zone;
  static const char* kMonths[] = {"jan", "feb", "mar", "apr", "may", "jun",
                                  "jul", "aug", "sep", "oct", "nov", "dec"};
  int m = 0;
  for (int k = 0; k < 12; ++k)
    if (ascii_lower(mon).rfind(kMonths[k], 0) == 0) m = k + 1;
  if (m == 0 || year.size() != 4 || day.empty() || day.size() > 2 ||
      time.size() < 5)
    return {};
  if (time.size() == 5) time += ":00";
  char buf[40];
  std::snprintf(buf, sizeof(buf), "%s-%02d-%02dT%s", year.c_str(), m,
                std::atoi(day.c_str()), time.substr(0, 8).c_str());
  std::string out = buf;
  if (zone == "+0000" || zone == "GMT" || zone == "UT" || zone == "UTC" || zone == "Z")
    out += "Z";
  else if (zone.size() == 5 && (zone[0] == '+' || zone[0] == '-'))
    out += zone.substr(0, 3) + ":" + zone.substr(3);
  return out;
}

// Atom text construct (title / subtitle): type text, html or xhtml.
std::string text_construct(std::string_view src, const XmlNode* n) {
  if (!n) return {};
  std::string type = ascii_lower(html_attr(n->attrs, "type"));
  if (type == "xhtml") return html_to_plain(inner_markup(src, *n));
  // RSS titles are often HTML-escaped as well; decoding them is harmless.
  return html_to_plain(n->text);
}

void append_plain_paragraphs(Document& doc, NodeId parent, std::string_view text) {
  std::string para;
  auto flush = [&] {
    std::string_view p = para;
    trim_ascii(p);
    if (!p.empty()) doc.append_text(doc.create(NodeKind::Paragraph, parent), std::string(p));
    para.clear();
  };
  size_t i = 0;
  while (i <= text.size()) {
    size_t e = text.find('\n', i);
    if (e == std::string_view::npos) e = text.size();
    std::string_view line = text.substr(i, e - i);
    trim_ascii(line);
    if (line.empty()) {
      flush();
    } else {
      if (!para.empty()) para.push_back('\n');
      para.append(line);
    }
    i = e + 1;
  }
  flush();
}

// Entry body: html / xhtml / text content, or a link for out-of-line content.
void append_content(Document& doc, NodeId msg, std::string_view src,
                    const XmlNode& n, const std::string& base, bool default_html) {
  std::string type = ascii_lower(html_attr(n.attrs, "type"));
  std::string out_of_line = html_attr(n.attrs, "src");
  HtmlOptions opt;
  opt.base_url = base;
  opt.images = true;
  if (!out_of_line.empty()) {
    NodeId p = doc.create(NodeKind::Paragraph, msg);
    InlineSpan s;
    s.kind = InlineKind::Link;
    s.text = "Full content";
    s.href = resolve_url(base, out_of_line);
    doc.get(p).spans.push_back(std::move(s));
  } else if (type == "xhtml") {
    html_append_blocks(doc, msg, inner_markup(src, n), opt);
  } else if (type == "html" || type == "text/html" ||
             (type.empty() && default_html)) {
    html_append_blocks(doc, msg, n.text, opt);
  } else if (type.empty() || type == "text" || type == "text/plain") {
    append_plain_paragraphs(doc, msg, n.text);
  }
}

void append_link_para(Document& doc, NodeId parent, std::string text,
                      std::string href, InlineKind fallback = InlineKind::Text) {
  NodeId p = doc.create(NodeKind::Paragraph, parent);
  InlineSpan s;
  s.kind = href.empty() ? fallback : InlineKind::Link;
  s.text = std::move(text);
  s.href = std::move(href);
  doc.get(p).spans.push_back(std::move(s));
}

std::string human_size(const std::string& bytes) {
  double n = std::atof(bytes.c_str());
  if (n <= 0) return {};
  char buf[32];
  if (n >= 1e6) std::snprintf(buf, sizeof(buf), "%.1f MB", n / 1e6);
  else std::snprintf(buf, sizeof(buf), "%.0f kB", n / 1e3);
  return buf;
}

void append_enclosure(Document& doc, NodeId msg, const std::string& url,
                      const std::string& type, const std::string& length) {
  if (url.empty()) return;
  // Lemmy and others mark the linked article itself as an enclosure.
  if (starts_with(type, "text/html")) {
    append_link_para(doc, msg, "Link", url);
    return;
  }
  // Sound / video the Media panel plays (podcast episodes): say so.
  const bool plays = !type.empty() ? is_playable_type(type) : is_playable_url(url);
  std::string label = plays ? "\xE2\x96\xB6 Play" : "Enclosure";
  if (!type.empty()) label += ": " + type;
  if (std::string sz = human_size(length); !sz.empty()) label += " (" + sz + ")";
  append_link_para(doc, msg, label, url);
}

// "jane@example.org (Jane Doe)" → "Jane Doe".
std::string rss_author(std::string a) {
  size_t open = a.find('(');
  size_t close = a.rfind(')');
  if (open != std::string::npos && close != std::string::npos && close > open)
    return a.substr(open + 1, close - open - 1);
  return a;
}

struct Entry {
  std::string title, link, author, date;
  const XmlNode* body = nullptr;
  const XmlNode* summary = nullptr;  // shorter text besides `body`
  bool body_html = false;  // untyped body is HTML (RSS) rather than text
  std::vector<const XmlNode*> enclosures;  // RSS <enclosure> / Atom rel=enclosure
  // Media RSS (<media:group>, YouTube): thumbnail, statistics, rating.
  std::string thumb;                // media:thumbnail url
  std::string views;                // media:statistics views
  std::string rating_avg, rating_count;  // media:starRating
  std::string video_id, channel_id;      // yt:videoId / yt:channelId
};

// Media RSS elements live in <media:group> (YouTube) or directly in the item.
void read_media(const XmlTree& t, const XmlNode& e, Entry& en) {
  const XmlNode* g = child(t, e, "media:group");
  for (const XmlNode* scope : {g, &e}) {
    if (!scope) continue;
    if (en.thumb.empty())
      if (const XmlNode* th = child(t, *scope, "media:thumbnail"))
        en.thumb = html_attr(th->attrs, "url");
    if (const XmlNode* c = child(t, *scope, "media:community")) {
      if (const XmlNode* st = child(t, *c, "media:starrating")) {
        if (en.rating_avg.empty()) en.rating_avg = html_attr(st->attrs, "average");
        if (en.rating_count.empty()) en.rating_count = html_attr(st->attrs, "count");
      }
      if (const XmlNode* v = child(t, *c, "media:statistics"))
        if (en.views.empty()) en.views = html_attr(v->attrs, "views");
    }
  }
  en.video_id = child_text(t, e, "yt:videoid");
  en.channel_id = child_text(t, e, "yt:channelid");
}

// 1234567 → "1,234,567".
std::string group_digits(const std::string& n) {
  if (n.empty() || n.find_first_not_of("0123456789") != std::string::npos) return n;
  std::string out;
  for (size_t i = 0; i < n.size(); ++i) {
    if (i && (n.size() - i) % 3 == 0) out += ',';
    out += n[i];
  }
  return out;
}

std::string media_stats_line(const Entry& e) {
  std::string out;
  auto add = [&](const std::string& s) {
    if (!out.empty()) out += " · ";
    out += s;
  };
  if (!e.views.empty()) add(group_digits(e.views) + " views");
  if (!e.rating_avg.empty()) {
    std::string r = e.rating_avg;
    if (double v = std::atof(r.c_str()); v > 0) {
      char buf[16];
      std::snprintf(buf, sizeof(buf), "%.2f", v);
      r = buf;
    }
    add("★ " + r + "/5");
    if (!e.rating_count.empty()) out += " (" + group_digits(e.rating_count) + " ratings)";
  }
  return out;
}

struct FeedInfo {
  std::string title, subtitle, link, author;
  std::vector<Entry> entries;
};

void read_atom(const XmlTree& t, std::string_view src, const XmlNode& feed,
               const std::string& url, FeedInfo& out) {
  out.title = text_construct(src, child(t, feed, "title"));
  out.subtitle = text_construct(src, child(t, feed, "subtitle"));
  if (const XmlNode* a = child(t, feed, "author")) out.author = child_text(t, *a, "name");
  for (const XmlNode* l : children(t, feed, "link")) {
    std::string rel = html_attr(l->attrs, "rel");
    if (rel.empty() || rel == "alternate") {
      out.link = resolve_url(url, html_attr(l->attrs, "href"));
      break;
    }
  }
  for (const XmlNode* e : children(t, feed, "entry")) {
    Entry en;
    en.title = text_construct(src, child(t, *e, "title"));
    for (const XmlNode* l : children(t, *e, "link")) {
      std::string rel = html_attr(l->attrs, "rel");
      if (rel == "enclosure") en.enclosures.push_back(l);
      else if (en.link.empty() && (rel.empty() || rel == "alternate"))
        en.link = resolve_url(url, html_attr(l->attrs, "href"));
    }
    if (const XmlNode* a = child(t, *e, "author")) en.author = child_text(t, *a, "name");
    en.date = child_text(t, *e, "published");
    if (en.date.empty()) en.date = child_text(t, *e, "updated");
    en.body = child(t, *e, "content");
    if (const XmlNode* sum = child(t, *e, "summary"))
      (en.body ? en.summary : en.body) = sum;
    if (!en.body)  // YouTube: <media:group><media:description>
      if (const XmlNode* g = child(t, *e, "media:group"))
        en.body = child(t, *g, "media:description");
    read_media(t, *e, en);
    out.entries.push_back(std::move(en));
  }
}

void read_rss(const XmlTree& t, const XmlNode& channel,
              const std::vector<const XmlNode*>& items, const std::string& url,
              FeedInfo& out) {
  out.title = html_to_plain(child_text(t, channel, "title"));
  out.subtitle = html_to_plain(child_text(t, channel, "description"));
  out.link = resolve_url(url, child_text(t, channel, "link"));
  for (const XmlNode* it : items) {
    Entry en;
    en.title = html_to_plain(child_text(t, *it, "title"));
    en.link = child_text(t, *it, "link");
    if (en.link.empty()) {
      const XmlNode* g = child(t, *it, "guid");
      if (g && html_attr(g->attrs, "ispermalink") != "false" &&
          starts_with_ci(trimmed(g->text), "http"))
        en.link = trimmed(g->text);
    }
    if (en.link.empty()) en.link = html_attr(it->attrs, "rdf:about");
    en.link = resolve_url(url, en.link);
    en.author = child_text(t, *it, "dc:creator");
    if (en.author.empty()) en.author = rss_author(child_text(t, *it, "author"));
    en.date = child_text(t, *it, "pubdate");
    if (en.date.empty()) en.date = child_text(t, *it, "dc:date");
    en.body = child(t, *it, "content:encoded");
    const XmlNode* desc = child(t, *it, "description");
    if (!en.body || trimmed(en.body->text).empty()) en.body = desc;
    else en.summary = desc;
    en.body_html = true;
    en.enclosures = children(t, *it, "enclosure");
    read_media(t, *it, en);
    out.entries.push_back(std::move(en));
  }
}

// The entry's own headings sit below its title: the shallowest becomes
// level `top` (feed = 1, entry = 2), the rest keep their distance to it.
void demote_headings(Document& doc, NodeId first_new, int top) {
  int shallowest = 0;
  for (NodeId id = first_new; id < doc.next_id; ++id) {
    const Node& n = doc.get(id);
    if (n.id == id && n.kind == NodeKind::Heading && n.level > 0 &&
        (shallowest == 0 || n.level < shallowest))
      shallowest = n.level;
  }
  if (shallowest == 0 || shallowest >= top) return;
  for (NodeId id = first_new; id < doc.next_id; ++id) {
    Node& n = doc.get(id);
    if (n.id == id && n.kind == NodeKind::Heading && n.level > 0)
      n.level = std::min(6, n.level + top - shallowest);
  }
}

// Address of an image file without what only picks its size: the scheme, the
// query and WordPress' "-800x445" before the extension. Addresses that do not
// name an image file (image.php?id=7) are kept whole.
std::string image_identity(std::string_view url) {
  url = url.substr(0, url.find('#'));
  std::string_view path = url.substr(0, url.find('?'));
  const size_t dot = path.rfind('.');
  if (dot == std::string_view::npos) return std::string(url);
  const std::string ext = ascii_lower(path.substr(dot));
  if (ext != ".jpg" && ext != ".jpeg" && ext != ".png" && ext != ".gif" &&
      ext != ".webp" && ext != ".avif")
    return std::string(url);
  std::string_view stem = path.substr(0, dot);
  if (const size_t colon = stem.find("://"); colon != std::string_view::npos)
    stem.remove_prefix(colon + 3);
  auto digits = [](std::string_view d) {
    return !d.empty() && d.find_first_not_of("0123456789") == std::string_view::npos;
  };
  if (const size_t dash = stem.rfind('-'); dash != std::string_view::npos) {
    const std::string_view size = stem.substr(dash + 1);
    const size_t x = size.find('x');
    if (x != std::string_view::npos && digits(size.substr(0, x)) &&
        digits(size.substr(x + 1)))
      stem = stem.substr(0, dash);
  }
  return std::string(stem) + ext;
}

// True when a node created since `first_new` shows the image `url`, in
// whatever size.
bool shows_image(const Document& doc, NodeId first_new, const std::string& url) {
  const std::string want = image_identity(url);
  for (NodeId id = first_new; id < doc.next_id; ++id) {
    const Node& n = doc.get(id);
    if (n.kind == NodeKind::Image && image_identity(n.src) == want) return true;
    for (const InlineSpan& s : n.spans)
      if (s.kind == InlineKind::Image && image_identity(s.src) == want) return true;
  }
  return false;
}

// Text of a feed element for comparing lengths.
std::string content_plain(std::string_view src, const XmlNode& n,
                          bool default_html) {
  if (!html_attr(n.attrs, "src").empty()) return {};
  const std::string type = ascii_lower(html_attr(n.attrs, "type"));
  if (type == "xhtml") return html_to_plain(inner_markup(src, n));
  if (type == "html" || type == "text/html" || (type.empty() && default_html))
    return html_to_plain(n.text);
  return trimmed(n.text);
}

// Whether the summary is worth its own state: a real text, clearly shorter
// than the full one (feeds often repeat the body in the description).
bool summarizes(const Entry& e, std::string_view src) {
  if (!e.summary || !e.body) return false;
  constexpr size_t kMinSummary = 20, kMinSaved = 200;
  auto length = [&](const XmlNode& n) {
    const std::string text = content_plain(src, n, e.body_html);
    return static_cast<size_t>(std::count_if(
        text.begin(), text.end(),
        [](unsigned char c) { return (c & 0xC0) != 0x80; }));
  };
  const size_t brief = length(*e.summary), full = length(*e.body);
  return brief >= kMinSummary && full >= brief + kMinSaved;
}

// "…read more", "Continue reading →", "[…]": the way a blog's excerpt ends.
bool is_read_more(std::string_view text) {
  std::string low = ascii_lower(text);
  for (std::string_view mark : {"…", "→", "»", "›", "&hellip;", "[", "]", "(",
                                ")", ".", ":", ">", "\xC2\xA0"})
    for (size_t at; (at = low.find(mark)) != std::string::npos;)
      low.replace(at, mark.size(), " ");
  low = trimmed(low);
  if (low.empty()) return true;
  for (std::string_view start :
       {"read more", "read the rest", "read the full", "read full",
        "continue reading", "more", "weiterlesen", "lire la suite"})
    if (low == start || (start != "more" && starts_with(low, start)))
      return true;
  return false;
}

// Drop the excerpt's own link to the full text and WordPress' "The post …
// appeared first on …"; the fold marker takes their place. A cut sentence
// ends in "…".
void trim_summary(Document& doc, NodeId summary) {
  auto last = [&]() -> Node* {
    auto& kids = doc.get(summary).children;
    if (kids.empty()) return nullptr;
    Node& n = doc.get(kids.back());
    return n.kind == NodeKind::Paragraph ? &n : nullptr;
  };
  if (Node* p = last()) {
    const std::string text = plain_text(doc, p->id);
    if (starts_with(text, "The post ") &&
        text.find(" appeared first on ") != std::string::npos)
      doc.get(summary).children.pop_back();
  }
  Node* p = last();
  if (!p) return;
  auto rtrim = [](std::string& t) {
    for (;;) {
      if (!t.empty() && std::isspace(static_cast<unsigned char>(t.back())))
        t.pop_back();
      else if (ends_with(t, "\xC2\xA0"))
        t.resize(t.size() - 2);
      else
        return;
    }
  };
  bool cut = false;
  while (!p->spans.empty()) {
    InlineSpan& s = p->spans.back();
    rtrim(s.text);
    if (s.kind == InlineKind::Image || s.kind == InlineKind::Math) break;
    const bool more = s.kind == InlineKind::Link && is_read_more(s.text);
    if (!more && !s.text.empty() && !(cut && is_read_more(s.text))) break;
    cut = cut || more;
    p->spans.pop_back();
  }
  if (p->spans.empty()) {
    doc.get(summary).children.pop_back();
    return;
  }
  InlineSpan& s = p->spans.back();
  if (s.kind == InlineKind::Image || s.kind == InlineKind::Math) return;
  // "[…]" / "[...]": the same cut in brackets.
  for (std::string_view tail : {"[…]", "[...]"})
    if (ends_with(s.text, tail)) {
      s.text.resize(s.text.size() - tail.size());
      rtrim(s.text);
      cut = true;
      break;
    }
  for (std::string_view end : {".", "!", "?", "…", "\"", "”", ")", ":"})
    if (ends_with(s.text, end)) return;
  if (!cut || s.text.empty()) return;
  if (s.kind == InlineKind::Text) {
    s.text += "…";
  } else {
    InlineSpan dots;
    dots.text = "…";
    p->spans.push_back(std::move(dots));
  }
}

// The picture a block consists of, "" for anything else.
std::string sole_image(const Node& n) {
  if (n.kind == NodeKind::Image) return n.src;
  if (n.kind != NodeKind::Paragraph) return {};
  std::string src;
  for (const InlineSpan& s : n.spans) {
    if (s.kind == InlineKind::Image && src.empty()) src = s.src;
    else if (!trimmed(s.text).empty()) return {};
  }
  return src;
}

void insert_thumb(Document& doc, NodeId parent, size_t at, std::string src) {
  const NodeId im = doc.create(NodeKind::Image);
  Node& n = doc.get(im);
  n.parent = parent;
  n.src = std::move(src);
  n.float_side = "left";  // text and stats run beside it
  auto& kids = doc.get(parent).children;
  kids.insert(kids.begin() + static_cast<std::ptrdiff_t>(at), im);
}

// Thumbnail, statistics, body and enclosures of an entry. An entry with a
// summary besides its full text is stretchtext showing the summary first.
// The thumbnail is left out where the text shows the same image.
void append_entry_body(Document& doc, NodeId parent, const Entry& e,
                       std::string_view src, const std::string& url) {
  const std::string base = e.link.empty() ? url : e.link;
  const std::string thumb =
      e.thumb.empty() ? std::string{} : resolve_url(url, e.thumb);
  size_t thumb_at = doc.get(parent).children.size();
  if (std::string stats = media_stats_line(e); !stats.empty()) {
    NodeId sp = doc.create(NodeKind::Paragraph, parent);
    InlineSpan ss;
    ss.text = std::move(stats);
    ss.role = InlineRole::Metadata;
    doc.get(sp).spans.push_back(std::move(ss));
  }
  NodeId body = parent;
  if (summarizes(e, src)) {
    body = doc.create(NodeKind::Stretch, parent);
    doc.get(body).expanded = false;
    const NodeId sum = doc.create(NodeKind::Summary, body);
    const NodeId first_new = doc.next_id;
    append_content(doc, sum, src, *e.summary, base, e.body_html);
    demote_headings(doc, first_new, 3);
    trim_summary(doc, sum);
    // The lead picture is the summary's thumbnail, whatever its size.
    std::string lead;
    if (auto& kids = doc.get(sum).children; !kids.empty())
      if (lead = sole_image(doc.get(kids.front())); !lead.empty())
        kids.erase(kids.begin());
    if (lead.empty() && !thumb.empty() && !shows_image(doc, first_new, thumb))
      lead = thumb;
    if (!lead.empty()) insert_thumb(doc, sum, 0, std::move(lead));
    thumb_at = doc.get(body).children.size();
  }
  const NodeId first_new = doc.next_id;
  if (e.body) {
    append_content(doc, body, src, *e.body, base, e.body_html);
    demote_headings(doc, first_new, 3);
  }
  if (!thumb.empty() && !shows_image(doc, first_new, thumb))
    insert_thumb(doc, body, thumb_at, thumb);
  for (const XmlNode* enc : e.enclosures) {
    std::string href = html_attr(enc->attrs, "url");
    if (href.empty()) href = html_attr(enc->attrs, "href");
    append_enclosure(doc, parent, resolve_url(url, href),
                     html_attr(enc->attrs, "type"),
                     html_attr(enc->attrs, "length"));
  }
}

// A feed of articles: the feed is a section headed by its title, each entry
// an article headed by its title, with author and date as its caption.
void build_articles(Document& doc, NodeId root, const FeedInfo& f,
                    std::string_view src, const std::string& url,
                    const std::string& title) {
  NodeId feed = doc.create(NodeKind::Section, root);
  doc.get(feed).label = "feed";
  {
    NodeId head = doc.create(NodeKind::Header, feed);
    InlineSpan ts;
    ts.kind = f.link.empty() ? InlineKind::Text : InlineKind::Link;
    ts.text = title;
    ts.href = f.link;
    doc.get(head).spans.push_back(std::move(ts));
  }
  if (!f.subtitle.empty() && f.subtitle != title)
    doc.append_text(doc.create(NodeKind::Paragraph, feed), f.subtitle,
                    InlineKind::Emphasis);
  int n = 0;
  for (const Entry& e : f.entries) {
    NodeId art = doc.create(NodeKind::Article, feed);
    doc.get(art).label = "e" + std::to_string(++n);
    NodeId head = doc.create(NodeKind::Header, art);
    InlineSpan ts;
    ts.kind = e.link.empty() ? InlineKind::Text : InlineKind::Link;
    ts.text = e.title.empty() ? "(untitled)" : e.title;
    ts.href = e.link;
    doc.get(head).spans.push_back(std::move(ts));
    const std::string& author = !e.author.empty() ? e.author : f.author;
    const std::string date = format_date(e.date);
    if (!author.empty() || !date.empty()) {
      // A record (docs/AUTHORS.md): the layout writes "by" and " · ".
      NodeId cap = doc.create(NodeKind::Metadata, art);
      if (!author.empty()) {
        InlineSpan as;
        as.role = InlineRole::Metadata;
        as.text = author;
        as.rel = std::string(kRelAuthor);
        doc.get(cap).spans.push_back(std::move(as));
      }
      if (!date.empty()) {
        InlineSpan ds;
        ds.role = InlineRole::Metadata;
        ds.text = date;
        ds.datetime = iso_datetime(e.date);
        ds.rel = std::string(kRelPublished);
        doc.get(cap).spans.push_back(std::move(ds));
      }
    }
    append_entry_body(doc, art, e, src, url);
  }
  if (f.entries.empty())
    doc.append_text(doc.create(NodeKind::Paragraph, feed),
                    "This feed has no entries.");
}

// A feed of untitled posts (micro-blogs): message cards in a thread.
void build_thread(Document& doc, NodeId root, const FeedInfo& f,
                  std::string_view src, const std::string& url,
                  const std::string& title) {
  // The thread's title is the feed's (linked to its site), then its subtitle.
  NodeId thread = doc.create(NodeKind::Thread, root);
  doc.get(thread).label = "feed";
  const NodeId head = set_thread_title(doc, thread, title);
  if (!f.link.empty()) {
    InlineSpan& ts = doc.get(head).spans.front();
    ts.kind = InlineKind::Link;
    ts.href = f.link;
  }
  if (!f.subtitle.empty() && f.subtitle != title)
    doc.append_text(doc.create(NodeKind::Paragraph, thread), f.subtitle,
                    InlineKind::Emphasis);
  int n = 0;
  for (const Entry& e : f.entries) {
    NodeId msg = doc.create(NodeKind::Message, thread);
    Node& m = doc.get(msg);
    m.label = "e" + std::to_string(++n);
    m.src = !e.author.empty() ? e.author : !f.author.empty() ? f.author : title;
    m.summary = format_date(e.date);
    append_entry_body(doc, msg, e, src, url);
    // Keep a way to the original.
    if (!e.link.empty()) append_link_para(doc, msg, "Permalink", e.link);
  }
  if (f.entries.empty()) {
    NodeId msg = doc.create(NodeKind::Message, thread);
    doc.get(msg).src = "xanatoo";
    doc.append_text(doc.create(NodeKind::Paragraph, msg), "This feed has no entries.");
  }
}

Document build_document(const FeedInfo& f, std::string_view src,
                        const std::string& url) {
  Document doc;
  NodeId root = doc.create(NodeKind::Document);
  const std::string title = f.title.empty() ? url : f.title;
  doc.meta.title = title;
  bool titled = f.entries.empty();
  for (const Entry& e : f.entries)
    if (!e.title.empty()) titled = true;
  if (titled)
    build_articles(doc, root, f, src, url, title);
  else
    build_thread(doc, root, f, src, url, title);
  NodeId foot = doc.create(NodeKind::Paragraph, root);
  doc.append_text(foot, std::to_string(f.entries.size()) + " entries · ");
  InlineSpan fs;
  fs.kind = InlineKind::Link;
  fs.text = url;
  fs.href = url;
  doc.get(foot).spans.push_back(std::move(fs));
  return doc;
}

struct SplitPath {
  std::string path;   // lower case, no trailing '/'
  std::string query;  // lower case
};

std::optional<SplitPath> http_path(std::string_view s) {
  trim_ascii(s);
  if (starts_with_ci(s, "https://")) s.remove_prefix(8);
  else if (starts_with_ci(s, "http://")) s.remove_prefix(7);
  else return std::nullopt;
  s = s.substr(0, s.find('#'));
  size_t slash = s.find_first_of("/?");
  if (slash == std::string_view::npos) return SplitPath{};
  std::string rest = ascii_lower(s.substr(slash));
  SplitPath out;
  size_t q = rest.find('?');
  out.path = rest.substr(0, q);
  if (q != std::string::npos) out.query = rest.substr(q + 1);
  while (!out.path.empty() && out.path.back() == '/') out.path.pop_back();
  return out;
}

}  // namespace

bool is_feed_url(std::string_view s) {
  trim_ascii(s);
  if (starts_with_ci(s, "feed:")) return true;
  auto u = http_path(s);
  if (!u) return false;
  const std::string& p = u->path;
  if (path_uses_icalendar(p)) return false;
  if (ends_with(p, ".rss") || ends_with(p, ".atom") || ends_with(p, ".rdf"))
    return true;
  if (ends_with(p, ".xml")) return p.find("sitemap") == std::string::npos;
  std::string last = p.substr(p.rfind('/') + 1);
  if (last == "feed" || last == "rss" || last == "atom" || last == "rss2")
    return true;
  if (p.find("/feeds/") != std::string::npos || p.find("/feed/") != std::string::npos)
    return true;
  const std::string& q = u->query;
  return q.find("feed=rss") != std::string::npos ||
         q.find("feed=atom") != std::string::npos ||
         q.find("format=rss") != std::string::npos ||
         q.find("format=atom") != std::string::npos ||
         q.find("feedformat=") != std::string::npos;
}

std::string feed_http_url(std::string_view s) {
  trim_ascii(s);
  if (starts_with_ci(s, "feed:")) {
    s.remove_prefix(5);
    if (starts_with(s, "//")) s.remove_prefix(2);  // feed://host/…
  }
  if (starts_with_ci(s, "https://")) return std::string(s);
  if (starts_with_ci(s, "http://")) return std::string(s);
  return "https://" + std::string(s);
}

bool looks_like_feed(std::string_view body) {
  std::string r = root_name(body.substr(0, 4096));
  return r == "rss" || r == "feed" || r == "rdf:rdf" || r == "atom:feed";
}

std::vector<FeedLink> feed_links(std::string_view html, std::string_view page_url) {
  std::vector<FeedLink> out;
  std::string low = ascii_lower(html);
  // The links are in <head>; <body> text may quote "<link" in examples.
  if (size_t b = low.find("<body"); b != std::string::npos) {
    low.resize(b);
    html = html.substr(0, b);
  }
  for (size_t p = low.find("<link"); p != std::string::npos;
       p = low.find("<link", p + 5)) {
    size_t e = xml_tag_end(html, p);
    if (e == std::string_view::npos) break;
    std::string_view attrs = html.substr(p + 5, e - p - 5);
    std::string rel = ascii_lower(html_attr(attrs, "rel"));
    std::string type = ascii_lower(html_attr(attrs, "type"));
    bool alternate = false;
    for (std::string_view r = rel; !r.empty();) {
      size_t sp = r.find_first_of(" \t\r\n");
      if (r.substr(0, sp) == "alternate") alternate = true;
      if (sp == std::string_view::npos) break;
      r.remove_prefix(sp + 1);
    }
    if (!alternate) continue;
    FeedLink f;
    if (type.find("rss+xml") != std::string::npos ||
        type.find("rdf+xml") != std::string::npos)
      f.type = "RSS";
    else if (type.find("atom+xml") != std::string::npos)
      f.type = "Atom";
    else
      continue;
    std::string href = html_attr(attrs, "href");
    std::string_view h = href;
    trim_ascii(h);
    if (h.empty()) continue;
    f.url = resolve_url(page_url, h);
    std::string title = html_attr(attrs, "title");
    std::string_view t = title;
    trim_ascii(t);
    f.title = std::string(t);
    bool dup = false;
    for (const FeedLink& o : out) dup = dup || o.url == f.url;
    if (!dup) out.push_back(std::move(f));
  }
  return out;
}

std::string feed_autodiscover(std::string_view html, std::string_view page_url) {
  std::vector<FeedLink> all = feed_links(html, page_url);
  return all.empty() ? std::string{} : std::move(all.front().url);
}

std::optional<Document> parse_feed(std::string_view xml, std::string_view feed_url,
                                   std::string* err) {
  if (starts_with(xml, "\xEF\xBB\xBF")) xml.remove_prefix(3);  // UTF-8 BOM
  XmlTree t = parse_xml(xml);
  const XmlNode* root = nullptr;
  for (size_t k : t[0].kids) {
    root = &t[k];
    break;
  }
  if (!root) {
    if (err) *err = "empty feed";
    return std::nullopt;
  }
  // "atom:feed" with a prefixed namespace: drop the prefix everywhere.
  if (root->name == "atom:feed")
    for (XmlNode& n : t)
      if (starts_with(n.name, "atom:")) n.name.erase(0, 5);
  root = &t[t[0].kids.front()];

  const std::string url(feed_url);
  FeedInfo info;
  if (root->name == "feed") {
    read_atom(t, xml, *root, url, info);
  } else if (root->name == "rss" || root->name == "rdf:rdf") {
    const XmlNode* channel = child(t, *root, "channel");
    std::vector<const XmlNode*> items = children(t, *root, "item");  // RSS 1.0
    if (channel)
      for (const XmlNode* it : children(t, *channel, "item")) items.push_back(it);
    read_rss(t, channel ? *channel : *root, items, url, info);
  } else {
    if (err) *err = "not an RSS / Atom feed (root <" + root->name + ">)";
    return std::nullopt;
  }
  return build_document(info, xml, url);
}

#if defined(XANATOO_FEEDS) && XANATOO_FEEDS

std::optional<Document> feed_fetch(std::string_view url_in, std::string* err) {
  static const std::string kUserAgent = user_agent("feed reader");
  std::string url = feed_http_url(url_in);
  for (int attempt = 0; attempt < 2; ++attempt) {
    std::cerr << "Feed: GET " << url << "\n";
    std::string final_url;
    auto resp = https_get_follow(url, kUserAgent, err, &final_url);
    if (!resp) return std::nullopt;
    if (resp->status != 200) {
      if (err) *err = http_status_error(resp->status);
      return std::nullopt;
    }
    const std::string charset = detect_charset(resp->content_type, resp->body);
    resp->body = to_utf8(std::move(resp->body), charset);
    if (looks_like_feed(resp->body)) return parse_feed(resp->body, final_url, err);
    // A `.xml` address that holds a journal article (Europe PMC, PMC OAI).
    if (looks_like_jats(resp->body)) return jats_document(resp->body, final_url);
    // An HTML page: follow its <link rel="alternate"> feed once.
    std::string alt = attempt == 0 ? feed_autodiscover(resp->body, final_url)
                                   : std::string{};
    if (alt.empty()) {
      if (err)
        *err = "not an RSS / Atom feed" +
               (resp->content_type.empty() ? std::string{}
                                           : " (" + resp->content_type + ")");
      return std::nullopt;
    }
    url = feed_http_url(alt);
  }
  return std::nullopt;
}

#endif  // XANATOO_FEEDS

}  // namespace xanatoo
