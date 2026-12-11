// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/icalendar.hpp"
#include "xanatoo/html_page.hpp"

#include "xanatoo/attribution.hpp"
#include "xanatoo/bot_wall.hpp"
#include "xanatoo/code_highlight.hpp"
#include "xanatoo/feed.hpp"
#include "xanatoo/fixed_layout.hpp"
#include "xanatoo/html_footnotes.hpp"
#include "xanatoo/html_min.hpp"
#include "xanatoo/mastodon.hpp"
#include "xanatoo/media.hpp"
#include "xanatoo/native.hpp"
#include "xanatoo/parse.hpp"
#include "xanatoo/site_hints.hpp"
#include "xanatoo/util.hpp"
#include "xanatoo/gallery.hpp"
#include "xanatoo/url_cache.hpp"

#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
#include "xanatoo/https.hpp"
#include "xanatoo/http_cookies.hpp"
#include "xanatoo/version.hpp"
#include "xanatoo/transfer_meter.hpp"
#include "xanatoo/paths.hpp"
#include "xanatoo/jats.hpp"
#endif

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <charconv>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <mutex>
#include <random>
#include <unordered_map>
#include <unordered_set>
#include <thread>

namespace xanatoo {

namespace {

// One opening tag found by scan_tags.
struct TagRef {
  size_t lt = 0;   // '<'
  size_t gt = 0;   // '>'
  std::string name;
  std::string_view attrs;
};

std::string lower_name(std::string_view s) {
  size_t e = 0;
  while (e < s.size() &&
         (std::isalnum(static_cast<unsigned char>(s[e])) || s[e] == '-' ||
          s[e] == ':'))
    ++e;
  return ascii_lower(std::string(s.substr(0, e)));
}

// Visit opening tags in order (comments and script / style bodies
// skipped) until `fn` returns true; returns that tag.
template <typename Fn>
std::optional<TagRef> scan_tags(std::string_view html, Fn fn) {
  size_t i = 0;
  while ((i = html.find('<', i)) != std::string_view::npos) {
    if (html.compare(i, 4, "<!--") == 0) {
      size_t e = html.find("-->", i + 4);
      if (e == std::string_view::npos) break;
      i = e + 3;
      continue;
    }
    if (i + 1 >= html.size() ||
        !std::isalpha(static_cast<unsigned char>(html[i + 1]))) {
      ++i;
      continue;
    }
    size_t gt = html_tag_end(html, i);
    if (gt == std::string_view::npos) break;
    TagRef t;
    t.lt = i;
    t.gt = gt;
    t.name = lower_name(html.substr(i + 1));
    t.attrs = html.substr(i + 1 + t.name.size(), gt - i - 1 - t.name.size());
    if (fn(t)) return t;
    if (t.name == "script" || t.name == "style") {
      i = html_element_end(html, gt + 1, t.name);
      continue;
    }
    i = gt + 1;
  }
  return std::nullopt;
}

std::string_view element_inner(std::string_view html, const TagRef& t) {
  size_t end = html_element_end(html, t.gt + 1, t.name);
  return html.substr(t.gt + 1, end - t.gt - 1);
}

std::string_view body_content(std::string_view html) {
  if (auto b = scan_tags(html, [](const TagRef& t) { return t.name == "body"; }))
    return element_inner(html, *b);
  return html;
}

// <main> or role="main", else the only <article>, else <body>.
std::string_view main_content(std::string_view html) {
  if (auto m = scan_tags(html, [](const TagRef& t) {
        return t.name == "main" ||
               ascii_lower(html_attr(t.attrs, "role")) == "main";
      }))
    return element_inner(html, *m);
  int articles = 0;
  std::optional<TagRef> first;
  scan_tags(html, [&](const TagRef& t) {
    if (t.name == "article" && articles++ == 0) first = t;
    return false;
  });
  if (articles == 1) return element_inner(html, *first);
  return body_content(html);
}

bool is_remote(std::string_view url) {
  return starts_with_ci(url, "https://") || starts_with_ci(url, "http://");
}

std::string url_host(std::string_view url) {
  size_t s = url.find("://");
  if (s == std::string_view::npos) return {};
  s += 3;
  size_t e = url.find_first_of("/?#", s);
  std::string host(url.substr(s, e == std::string_view::npos ? e : e - s));
  if (starts_with(host, "www.")) host.erase(0, 4);
  return host;
}

InlineSpan span(InlineKind kind, std::string text, std::string href = {}) {
  InlineSpan s;
  s.kind = kind;
  s.text = std::move(text);
  s.href = std::move(href);
  return s;
}

bool heading_tag(std::string_view tag) {
  return tag.size() == 2 && tag[0] == 'h' && tag[1] >= '1' && tag[1] <= '6';
}

using PageTags = std::unordered_map<const char*, HtmlPageTag>;

void recover_headline_links(PageTags& tags, std::string_view html,
                            std::string_view base,
                            const std::vector<HtmlElem>& elements) {
  struct Candidate {
    int index;
    int heading;
  };
  std::vector<int> cards(elements.size(), -1);
  std::vector<int> headings(elements.size(), -1);
  std::vector<bool> linked(elements.size(), false);
  std::unordered_map<int, std::vector<Candidate>> titles;
  std::vector<int> overlays;
  for (int i = 0; i < std::ssize(elements); ++i) {
    const auto& el = elements[i];
    const int p = el.parent;
    if (p >= 0) {
      cards[i] = cards[p];
      headings[i] = headings[p];
      linked[i] = linked[p] || elements[p].tag == "a";
    }
    if (el.tag == "article" || el.tag == "li") {
      cards[i] = i;
      headings[i] = -1;
    }
    if (heading_tag(el.tag)) headings[i] = i;
    if (cards[i] >= 0 && headings[i] >= 0 && !linked[i] &&
        el.close > el.open && el.close < el.end &&
        (heading_tag(el.tag) || el.tag == "span" || el.tag == "strong"))
      titles[cards[i]].push_back({i, headings[i]});
    if (el.tag == "a" && !linked[i] && cards[i] >= 0 && el.close < el.end &&
        html_has_attr(el.attrs, "aria-label")) {
      auto inner = html.substr(el.open, el.close - el.open);
      trim_ascii(inner);
      if (inner.empty()) overlays.push_back(i);
    }
  }

  // A named, empty card overlay supplies a link only when one visible
  // heading matches. A child of the heading can match when it has a kicker.
  std::unordered_map<int, std::string> recovered;
  for (int i : overlays) {
    const auto& overlay = elements[i];
    const std::string label = html_attr(overlay.attrs, "aria-label");
    const std::string href = html_attr(overlay.attrs, "href");
    if (label.empty() || href.empty() || href.starts_with('#')) continue;
    const std::string url = resolve_url(base, href);
    if (!starts_with_ci(url, "https://") && !starts_with_ci(url, "http://"))
      continue;
    const auto found = titles.find(cards[i]);
    if (found == titles.end()) continue;
    int match = -1;
    int heading = -1;
    for (const auto& candidate : found->second) {
      if (candidate.heading == heading) continue;
      const auto& target = elements[candidate.index];
      const auto& title = elements[candidate.heading];
      if (html_to_plain(html.substr(target.open, target.close - target.open)) !=
          label)
        continue;
      // An explicitly linked headline takes precedence.
      const auto first = elements.begin() + candidate.heading + 1;
      const auto last = std::lower_bound(first, elements.end(), title.close,
                                         [](const HtmlElem& child, size_t stop) {
                                           return child.lt < stop;
                                         });
      if (std::any_of(first, last, [](const HtmlElem& child) {
            return child.tag == "a" && html_has_attr(child.attrs, "href");
          }))
        continue;
      if (match >= 0) {
        match = -1;
        break;
      }
      match = candidate.index;
      heading = candidate.heading;
    }
    if (match < 0) continue;
    auto [it, inserted] = recovered.try_emplace(match, url);
    if (!inserted && it->second != url) it->second.clear();
  }

  for (auto& [i, url] : recovered) {
    if (url.empty()) continue;
    const auto& el = elements[i];
    auto& tag = tags[html.data() + el.lt];
    tag.href = std::move(url);
    tag.close = html.data() + el.close;
  }
}

void map_wordpress_blocks(PageTags& tags, std::string_view html,
                          const std::vector<HtmlElem>& elements) {
  const auto rename = [&](const HtmlElem& el, std::string_view name) {
    tags[html.data() + el.lt].name = name;
    tags[html.data() + el.close].name = name;
  };
  std::unordered_map<int, std::vector<int>> post_templates;
  for (int i = 0; i < std::ssize(elements); ++i) {
    const auto& el = elements[i];
    if (el.tag == "ul" && el.close < el.end &&
        html_has_class(el.attrs, "wp-block-post-template"))
      post_templates.try_emplace(i);
    if (auto it = post_templates.find(el.parent); it != post_templates.end())
      it->second.push_back(i);
  }
  // A core Query Loop is a list of post cards. Make each entry an Article
  // so its title and metadata can use their normal block layout.
  for (const auto& [list, items] : post_templates) {
    if (items.empty() || !std::all_of(items.begin(), items.end(), [&](int i) {
          const auto& el = elements[i];
          return el.tag == "li" && el.close < el.end &&
                 html_has_class(el.attrs, "wp-block-post");
        }))
      continue;
    rename(elements[list], "div");
    for (int i : items) rename(elements[i], "article");
  }
  std::vector<bool> inside_article(elements.size(), false);
  for (int i = 0; i < std::ssize(elements); ++i) {
    const auto& el = elements[i];
    const auto mapped = tags.find(html.data() + el.lt);
    inside_article[i] = el.tag == "article" ||
                        (mapped != tags.end() && mapped->second.name == "article") ||
                        (el.parent >= 0 && inside_article[el.parent]);
    if (!inside_article[i] || el.close >= el.end ||
        (el.tag != "div" && el.tag != "p"))
      continue;
    if (!html_has_class(el.attrs, "wp-block-post-date") &&
        !html_has_class(el.attrs, "wp-block-post-terms") &&
        !html_has_class(el.attrs, "wp-block-post-author-name"))
      continue;
    // Some themes wrap fields and their labels in one byline group.
    const auto& parent = elements[el.parent];
    if (parent.tag == "div" && parent.close < parent.end &&
        html_has_class(parent.attrs, "wp-block-group") &&
        html_has_class(parent.attrs, "entry-meta"))
      rename(parent, "metadata");
    else
      rename(el, "metadata");
  }
}

// A byline outside WordPress blocks: the short block around a marked
// author link or publication date (`rel="author"`, `p-author`,
// `dt-published`, …) becomes a <metadata> record, grown to the largest
// enclosing wrapper that is still only fields (no paragraphs, headings,
// lists, media), so "author" and "date" divs of one byline stay together.
// Besides the fields a byline holds only glue ("By", "on", "·", "5 min
// read"); an author box with a biography is mostly prose and stays so.
void map_marked_bylines(PageTags& tags, std::string_view html,
                        const std::vector<HtmlElem>& elements) {
  constexpr size_t kMaxByline = 200;
  constexpr size_t kMaxGlue = 60;  // text outside the marked fields
  const int n = static_cast<int>(elements.size());
  std::vector<bool> taken(elements.size(), false);  // inside a record
  for (int i = 0; i < n; ++i) {
    const auto& el = elements[i];
    const auto it = tags.find(html.data() + el.lt);
    taken[i] = el.tag == "metadata" ||
               (it != tags.end() && it->second.name == "metadata") ||
               (el.parent >= 0 && taken[el.parent]);
  }
  const auto subtree_end = [&](int i) {
    int j = i + 1;
    while (j < n && elements[j].lt < elements[i].end) ++j;
    return j;
  };
  const auto marked = [&](const HtmlElem& el) {
    return (el.tag == "a" && html_social_rel(el.attrs) == kRelAuthor) ||
           (el.tag == "time" && !html_time_rel(el.attrs).empty());
  };
  const auto plain_size = [&](const HtmlElem& el) {
    return html_to_plain(html.substr(el.open, el.close - el.open)).size();
  };
  const auto fields_only = [&](int b) {
    const auto& el = elements[b];
    if (el.close >= el.end || el.close <= el.open) return false;
    static constexpr std::array<std::string_view, 19> kProse = {
        "p", "h1", "h2", "h3", "h4", "h5", "h6", "ul", "ol", "dl", "li",
        "blockquote", "pre", "table", "img", "picture", "video", "figure",
        "article"};
    size_t fields = 0;
    for (int j = b + 1, e = subtree_end(b); j < e; ++j) {
      if (std::find(kProse.begin(), kProse.end(), elements[j].tag) != kProse.end())
        return false;
      if (marked(elements[j]) && elements[j].close < elements[j].end) {
        fields += plain_size(elements[j]);
        j = subtree_end(j) - 1;
      }
    }
    const size_t all = plain_size(el);
    return all <= kMaxByline && all - std::min(all, fields) <= kMaxGlue;
  };
  const auto wrapper = [](std::string_view tag) {
    return tag == "div" || tag == "p" || tag == "header" || tag == "footer" ||
           tag == "address";
  };
  for (int i = 0; i < n; ++i) {
    const auto& el = elements[i];
    if (taken[i]) continue;
    if (!marked(el)) continue;
    int b = el.parent;
    while (b >= 0 && !wrapper(elements[b].tag)) {
      // Inline wrappers (span, em, …) on the way up are fine; anything
      // else means the marker sits in prose or a heading.
      const auto& t = elements[b].tag;
      if (t != "span" && t != "small" && t != "em" && t != "strong" &&
          t != "b" && t != "i" && t != "time")
        b = -1;
      else
        b = elements[b].parent;
    }
    if (b < 0 || taken[b] || !fields_only(b)) continue;
    while (elements[b].parent >= 0 && wrapper(elements[elements[b].parent].tag) &&
           !taken[elements[b].parent] && elements[b].tag != "p" &&
           fields_only(elements[b].parent))
      b = elements[b].parent;
    tags[html.data() + elements[b].lt].name = "metadata";
    tags[html.data() + elements[b].close].name = "metadata";
    for (int j = b, e = subtree_end(b); j < e; ++j) taken[j] = true;
  }
}

}  // namespace

bool path_uses_html(std::string_view path) {
  return path_ends_with_ci(path, ".html") || path_ends_with_ci(path, ".htm") ||
         path_ends_with_ci(path, ".xhtml");
}

bool is_web_url(std::string_view s) {
  // Every http(s) address, whatever its name ends in: the *response* MIME
  // (or Content-Disposition) decides between a page, a picture (image/*,
  // shown in the image viewer) and a download, even for .jpg / .pdf / .zip
  // links. "/wiki/File:X.jpg" is a web page.
  return is_remote(s);
}

std::string html_page_title(std::string_view html) {
  std::string title;
  scan_tags(html, [&](const TagRef& t) {
    if (t.name == "meta" &&
        ascii_lower(html_attr(t.attrs, "property")) == "og:title") {
      title = html_to_plain(html_attr(t.attrs, "content"));
      return !title.empty();
    }
    if (t.name == "title" && title.empty()) {
      size_t e = html.find("</", t.gt + 1);
      title = html_to_plain(html.substr(t.gt + 1, e == std::string_view::npos
                                                      ? 0
                                                      : e - t.gt - 1));
    }
    return t.name == "body";  // og:title lives in <head>
  });
  return title;
}

namespace {

// Text of the first <h1>…<h6> in `html`; empty when there is none.
std::string first_heading_text(std::string_view html) {
  auto h = scan_tags(html, [](const TagRef& t) {
    return t.name.size() == 2 && t.name[0] == 'h' && t.name[1] >= '1' &&
           t.name[1] <= '6';
  });
  if (!h) return {};
  const size_t e = html.find("</" + h->name, h->gt + 1);
  if (e == std::string_view::npos) return {};
  return html_to_plain(html.substr(h->gt + 1, e - h->gt - 1));
}

// Letters and digits, lower-cased, every other run one space.
std::string title_key(std::string_view s) {
  std::string k;
  bool gap = false;
  for (unsigned char c : s) {
    if (std::isalnum(c) || c >= 0x80) {
      if (gap && !k.empty()) k.push_back(' ');
      gap = false;
      k.push_back(static_cast<char>(c < 0x80 ? std::tolower(c) : c));
    } else {
      gap = true;
    }
  }
  return k;
}

}  // namespace

bool html_heading_repeats_title(std::string_view heading,
                                std::string_view title) {
  const std::string h = title_key(heading);
  const std::string t = title_key(title);
  if (h.empty()) return false;
  if (h == t) return true;
  // "Article – Site" / "Site | Article": the heading is the title without
  // the site's name. Short headings ("News", "About") must match whole.
  if (h.size() < 12 || h.size() >= t.size()) return false;
  return (starts_with(t, h) && t[h.size()] == ' ') ||
         (ends_with(t, h) && t[t.size() - h.size() - 1] == ' ');
}

std::string html_page_author(std::string_view html) {
  std::string author;
  scan_tags(html, [&](const TagRef& t) {
    if (t.name == "meta" && ascii_lower(html_attr(t.attrs, "name")) == "author") {
      author = html_to_plain(html_attr(t.attrs, "content"));
      std::string_view a = author;
      trim_ascii(a);
      author = is_remote(a) ? std::string() : std::string(a);
      return !author.empty();
    }
    return t.name == "body";
  });
  return author;
}

Document parse_html_page(std::string_view html, std::string_view page_url,
                         bool keep_chrome) {
  std::shared_ptr<const SiteHints> hints;
  if (is_remote(page_url)) hints = site_hints_for_host(url_host(page_url));
  return parse_html_page(html, page_url, keep_chrome, hints.get());
}

Document parse_html_page(std::string_view html, std::string_view page_url,
                         bool keep_chrome, const SiteHints* hints) {
  Document doc;
  NodeId root = doc.create(NodeKind::Document);

  HtmlOptions opt;
  opt.base_url = std::string(page_url);
  opt.page_url = std::string(page_url);
  if (auto b = scan_tags(html, [](const TagRef& t) {
        return t.name == "base" || t.name == "body";
      });
      b && b->name == "base") {
    std::string href = html_attr(b->attrs, "href");
    if (!href.empty()) opt.base_url = resolve_url(page_url, href);
  }
  opt.sections = true;
  opt.anchors = true;
  opt.drop_chrome = true;
  opt.chrome_nodes = keep_chrome;
  opt.images = true;

  std::string native_ref;
  if (is_remote(page_url)) {
    native_ref = native_url_for(page_url);
    if (native_ref.empty()) {
      const std::string candidate = mastodon_ref_from_web_url(page_url, true);
      if (!candidate.empty() && scan_tags(html, [](const TagRef& tag) {
            return tag.name == "div" && html_attr(tag.attrs, "id") == "mastodon" &&
                   !html_attr(tag.attrs, "data-props").empty();
          })) {
        doc.meta.native_view_url = candidate;
        native_ref = candidate;
      }
    }
  }

  // Site hints (site_hints.hpp): per-element rules, and the main content
  // as one or more elements (whole, start tag included, so rules on them
  // apply), the rest of the body as chrome.
  PageHints page;
  std::vector<std::string_view> parts;
  if (hints) {
    page = bind_site_hints(*hints, html);
    attach_page_hints(opt, page);
    for (int m : page.main)
      parts.push_back(html.substr(page.els[m].lt,
                                  page.els[m].end - page.els[m].lt));
  }
  PageTags tags;
  const bool named_links = html.find("aria-label") != std::string_view::npos;
  const bool wordpress_blocks = html.find("wp-block-post-") != std::string_view::npos;
  const bool marked_bylines = html.find("author") != std::string_view::npos ||
                              html.find("published") != std::string_view::npos ||
                              html.find("pubdate") != std::string_view::npos;
  if (named_links || wordpress_blocks || marked_bylines) {
    const auto inferred = hints ? std::vector<HtmlElem>{} : html_elements(html);
    const auto& elements = hints ? page.els : inferred;
    if (named_links) recover_headline_links(tags, html, opt.base_url, elements);
    if (wordpress_blocks) map_wordpress_blocks(tags, html, elements);
    if (marked_bylines) map_marked_bylines(tags, html, elements);
  }
  // (heading N …) hints: the element reads as <hN>, start and end tag.
  bool hinted_h1 = false;
  if (hints) {
    static constexpr std::string_view kRanked[] = {"h1", "h2", "h3",
                                                   "h4", "h5", "h6"};
    for (const auto& [e, level] : page_hint_headings(page)) {
      const std::string_view name = kRanked[level - 1];
      tags[html.data() + page.els[e].lt].name = name;
      tags[html.data() + page.els[e].close].name = name;
      hinted_h1 = hinted_h1 || level == 1;
    }
  }
  if (!tags.empty()) {
    opt.page_tag = [&tags](const char* lt) -> const HtmlPageTag* {
      const auto it = tags.find(lt);
      return it == tags.end() ? nullptr : &it->second;
    };
  }
  const bool hinted_main = !parts.empty();
  if (!hinted_main) parts.push_back(main_content(html));
  const std::string_view all = body_content(html);
  const auto inside_all = [&](std::string_view v) {
    return v.data() >= all.data() &&
           v.data() + v.size() <= all.data() + all.size();
  };
  // Around <main> / the article: the page's header and footer; between
  // hinted parts, what lies between them.
  std::string_view before, after;
  std::vector<std::string_view> gaps(parts.size());
  if (keep_chrome && std::all_of(parts.begin(), parts.end(), inside_all)) {
    before = all.substr(0, static_cast<size_t>(parts[0].data() - all.data()));
    const char* tail = parts.back().data() + parts.back().size();
    after = all.substr(static_cast<size_t>(tail - all.data()));
    for (size_t k = 1; k < parts.size(); ++k) {
      const char* from = parts[k - 1].data() + parts[k - 1].size();
      if (parts[k].data() > from)
        gaps[k] = std::string_view(
            from, static_cast<size_t>(parts[k].data() - from));
    }
  }
  if (!before.empty()) html_append_chrome(doc, root, "page header", before, opt);
  const bool has_h1 =
      hinted_h1 ||
      std::any_of(parts.begin(), parts.end(), [](std::string_view b) {
        return scan_tags(b, [](const TagRef& t) {
                 return t.name == "h1";
               }).has_value();
      });
  NodeId parent = root;
  doc.meta.title = html_page_title(html);
  doc.meta.author = html_page_author(html);
  if (std::string title = doc.meta.title;
      !title.empty() && !has_h1 &&
      !html_heading_repeats_title(first_heading_text(parts[0]), title)) {
    parent = doc.create(NodeKind::Section, root);
    doc.get(parent).level = 1;
    NodeId h = doc.create(NodeKind::Header, parent);
    doc.get(h).level = 1;
    doc.get(h).spans.push_back(span(InlineKind::Text, std::move(title)));
  }
  const size_t before_nodes = doc.nodes.size();
  // Inside <main> / the article an <aside> is part of the text (a box
  // beside it); around it, or on a page without either, a sidebar.
  HtmlOptions body_opt = opt;
  body_opt.asides = hinted_main || parts[0].data() != all.data();
  for (size_t k = 0; k < parts.size(); ++k) {
    if (!gaps[k].empty()) html_append_chrome(doc, parent, "page", gaps[k], opt);
    html_append_blocks(doc, parent, parts[k], body_opt);
  }
  if (doc.nodes.size() == before_nodes) {
    NodeId p = doc.create(NodeKind::Paragraph, parent);
    auto& spans = doc.get(p).spans;
    spans.push_back(span(
        InlineKind::Emphasis,
        "No readable content (the page may need JavaScript)."));
    if (!native_ref.empty()) {
      spans.push_back(span(InlineKind::Text, " "));
      spans.push_back(span(InlineKind::Link, "Open as native view", native_ref));
      spans.push_back(span(InlineKind::Text, " instead."));
    }
  }
  if (!after.empty()) html_append_chrome(doc, root, "page footer", after, opt);
  html_link_footnotes(doc);
  return doc;
}

Document plain_text_document(std::string_view text) {
  Document doc;
  doc.meta.lines = true;
  NodeId root = doc.create(NodeKind::Document);
  // Blank-line separated chunks: small blocks keep layout virtualised.
  std::string chunk;
  auto flush = [&] {
    while (!chunk.empty() && chunk.back() == '\n') chunk.pop_back();
    if (!chunk.empty()) {
      NodeId n = doc.create(NodeKind::CodeBlock, root);
      doc.get(n).spans.push_back(span(InlineKind::Text, std::move(chunk)));
    }
    chunk.clear();
  };
  size_t i = 0;
  while (i < text.size()) {
    size_t eol = text.find('\n', i);
    if (eol == std::string_view::npos) eol = text.size();
    std::string_view line = text.substr(i, eol - i);
    while (!line.empty() && (line.back() == '\r' || line.back() == '\f'))
      line.remove_suffix(1);
    if (line.find_first_not_of(" \t\f") == std::string_view::npos) {
      flush();
    } else {
      chunk.append(line);
      chunk.push_back('\n');
    }
    i = eol + 1;
  }
  flush();
  return doc;
}

#if defined(XANATOO_HTTPS) && XANATOO_HTTPS

namespace {

// Why a server refused or gutted the answer: bot checks, rate limits and
// script-only pages leave traces in headers and body. Empty when unknown.
std::string refusal_hint(const HttpStreamHeaders& h, std::string_view body) {
  const std::string low = ascii_lower(body.substr(0, 64 * 1024));
  auto has = [&](const char* s) { return low.find(s) != std::string::npos; };
  std::string out;
  auto add = [&](const std::string& s) {
    if (!out.empty()) out += "; ";
    out += s;
  };
  if (!h.cf_mitigated.empty())
    add("Cloudflare bot check (cf-mitigated: " + h.cf_mitigated + ")");
  else if (has("cf-challenge") || has("challenge-platform") ||
           has("just a moment..."))
    add("Cloudflare bot-check page (needs JavaScript)");
  if (const std::string vendor = bot_wall_vendor(h.status, h.server, h.cf_mitigated, body);
      !vendor.empty() && vendor != "Cloudflare")
    add(vendor + " bot check (needs a full browser)");
  if (has("captcha") || has("unusual traffic") || has("are you a robot") ||
      has("verify you are human"))
    add("CAPTCHA / bot check");
  if (has("enable javascript") || has("requires javascript") ||
      has("javascript is required") || has("javascript is disabled"))
    add("page requires JavaScript");
  if (!h.retry_after.empty()) add("Retry-After: " + h.retry_after);
  if (!out.empty() && !h.server.empty()) add("Server: " + h.server);
  return out;
}

// cache_dir()/documents/<FNV-1a of url> (no extension); empty without a
// cache directory.
std::string pages_cache_stem(std::string_view url) {
  const std::string cache = cache_dir();
  if (cache.empty()) return {};
  uint64_t h = 1469598103934665603ull;
  for (unsigned char c : url) {
    h ^= c;
    h *= 1099511628211ull;
  }
  char hex[32];
  std::snprintf(hex, sizeof(hex), "%016llx", static_cast<unsigned long long>(h));
  return (std::filesystem::path(cache) / "documents" / hex).string();
}

// The finished copy of `url` from an earlier fetch (this run or a past
// one): its "<stem>.name" names the document, "<stem><ext>" holds it.
bool cached_pages(std::string_view url, WebPagesFile& pages) {
  const std::string stem = pages_cache_stem(url);
  if (stem.empty()) return false;
  std::ifstream in(stem + ".name", std::ios::binary);
  std::string name((std::istreambuf_iterator<char>(in)),
                   std::istreambuf_iterator<char>());
  const size_t dot = name.rfind('.');
  if (name.empty() || dot == std::string::npos || !fixed_layout_supported(name))
    return false;
  const std::string path = stem + name.substr(dot);
  std::error_code ec;
  if (std::filesystem::file_size(path, ec) == 0 || ec) return false;
  // Recently used: prune_cache_dir drops the oldest files first.
  std::filesystem::last_write_time(
      path, std::filesystem::file_time_type::clock::now(), ec);
  pages.path = path;
  pages.name = std::move(name);
  return true;
}

// URLs whose pages copy is being written in this process: a second fetch
// of one (the Context panel's preview next to the view) waits for it
// instead of downloading the same file again.
struct PagesInFlight {
  std::mutex mutex;
  std::condition_variable done;
  std::unordered_set<std::string> urls;
};
PagesInFlight& pages_in_flight() {
  static PagesInFlight state;
  return state;
}

// Wait until no fetch of `url` writes its pages copy; false when `stop`
// or the transfer was cancelled first.
bool wait_pages_in_flight(const std::string& url,
                          const std::atomic<bool>* stop) {
  PagesInFlight& f = pages_in_flight();
  std::unique_lock lock(f.mutex);
  while (f.urls.count(url)) {
    if ((stop && stop->load(std::memory_order_relaxed)) || transfer_cancelled())
      return false;
    f.done.wait_for(lock, std::chrono::milliseconds(100));
  }
  return true;
}

// A PDF / DjVu / comic answer streamed into cache_dir()/documents/, one
// file per URL (FNV-1a, like remote images), so a page opened again (also
// after a restart: cached_pages) reuses it, and thumtoo finds its sizes and
// tiles already cached.
struct PagesCopy {
  static constexpr uint64_t kMaxBytes = 2ull * 1024 * 1024 * 1024;
  bool active = false;
  bool failed = false;
  bool busy = false;  // another fetch is writing this URL's copy
  uint64_t size = 0;
  std::string url, name, path, part;
  std::ofstream out;

  bool begin(std::string_view url_in, std::string_view type,
             std::string_view disposition, std::string* err) {
    name = fixed_layout_response_name(url_in, type, disposition);
    if (name.empty() || !fixed_layout_supported(name)) return false;
    const std::string stem = pages_cache_stem(url_in);
    if (stem.empty()) return false;  // no cache: plain download instead
    {
      PagesInFlight& f = pages_in_flight();
      std::lock_guard lock(f.mutex);
      if (!f.urls.insert(std::string(url_in)).second) {
        busy = true;
        return false;
      }
    }
    url = url_in;
    ensure_dir(std::filesystem::path(stem).parent_path().string());
    path = stem + name.substr(name.rfind('.'));
    // A partial file per process and download: another xanatoo may fetch
    // the same URL at once, and a shared ".part" made the second rename
    // fail with "No such file or directory".
    static const uint64_t salt = std::random_device{}();
    static std::atomic<uint64_t> serial{0};
    part = path + ".part" + std::to_string(salt) + "-" +
           std::to_string(serial.fetch_add(1));
    out.open(part, std::ios::binary | std::ios::trunc);
    if (!out) {
      failed = true;
      if (err) *err = "cannot write " + part;
      return false;
    }
    active = true;
    return true;
  }
  bool append(std::string_view bytes, std::string* err) {
    size += bytes.size();
    if (size > kMaxBytes) {
      if (err) *err = "document exceeds 2 GiB";
      return false;
    }
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    if (!out && err) *err = "cannot write " + part;
    return static_cast<bool>(out);
  }
  bool finish(std::string* err) {
    out.close();
    std::error_code ec;
    if (out.fail() || size == 0) {
      if (err) *err = size == 0 ? "empty document" : "cannot write " + part;
      return false;
    }
    std::filesystem::rename(part, path, ec);
    if (ec && err) *err = "cannot write " + path + ": " + ec.message();
    // The name last: it marks the copy complete for cached_pages.
    if (!ec) write_file_atomic(path.substr(0, path.rfind('.')) + ".name", name);
    return !ec;
  }
  ~PagesCopy() {
    if (out.is_open()) out.close();
    std::error_code ec;
    if (!part.empty()) std::filesystem::remove(part, ec);
    if (!url.empty()) {
      PagesInFlight& f = pages_in_flight();
      {
        std::lock_guard lock(f.mutex);
        f.urls.erase(url);
      }
      f.done.notify_all();
    }
  }
};

}  // namespace

namespace {

constexpr std::string_view kMarginaliaOrigin = "https://marginalia-search.com";

struct MarginaliaWait {
  std::chrono::seconds duration;
  std::string url;
};

std::optional<MarginaliaWait> marginalia_wait(std::string_view html) {
  if (html.find("The search engine is currently seeing a lot of fairly aggressive bot activity.") ==
      std::string_view::npos)
    return std::nullopt;
  const auto countdown = scan_tags(html, [](const TagRef& tag) {
    return tag.name == "span" && html_attr(tag.attrs, "id") == "countdown";
  });
  if (!countdown) return std::nullopt;

  const auto duration = html_attr(countdown->attrs, "data-tr");
  int seconds = 0;
  const auto end = duration.data() + duration.size();
  const auto parsed = std::from_chars(duration.data(), end, seconds);
  if (parsed.ec != std::errc{} || parsed.ptr != end || seconds < 1 || seconds > 30)
    return std::nullopt;

  const auto manual = scan_tags(html.substr(countdown->gt + 1),
                                [](const TagRef& tag) { return tag.name == "noscript"; });
  if (!manual) return std::nullopt;
  const auto inner = element_inner(html.substr(countdown->gt + 1), *manual);
  const auto link = scan_tags(inner, [](const TagRef& tag) { return tag.name == "a"; });
  if (!link) return std::nullopt;

  const auto href = html_attr(link->attrs, "href");
  if (!href.starts_with("/search?") ||
      href.find_first_of(" \r\n\t\\#") != std::string::npos)
    return std::nullopt;
  return MarginaliaWait{std::chrono::seconds(seconds),
                        std::string(kMarginaliaOrigin) + href};
}

}  // namespace

std::optional<Document> web_fetch(std::string_view url_in, std::string* err,
                                  std::string* final_url, int* http_status,
                                  std::string* raw_source,
                                  DownloadProgress* download,
                                  WebPagesFile* pages,
                                  bool force_download,
                                  HttpStreamHeaders* response,
                                  std::string_view download_name,
                                  std::string_view request_headers,
                                  std::string* html_change_key,
                                  bool follow_marginalia_wait) {
  if (html_change_key) html_change_key->clear();
  // No "+https://…" contact URL here, unlike user_agent() for APIs: bot
  // filters (MDPI's, for one) read a URL in the agent as "crawler" and
  // answer 403. docs/BOT_WALLS.md.
  static const std::string kUserAgent =
      std::string("Mozilla/5.0 (compatible; xanatoo/") + version_string() + ")";
  std::string url(url_in.substr(0, url_in.find('#')));
  const bool marginalia = url.starts_with("https://marginalia-search.com/search?");
  // A PDF / DjVu / comic fetched before: its copy, no transfer.
  if (pages && !force_download && cached_pages(url, *pages)) {
    std::cerr << "Web: " << url << ": cached copy " << pages->path << "\n";
    return std::nullopt;
  }
  // The search continuation may carry an upstream token in its query.
  std::cerr << "Web: GET " << (marginalia ? url.substr(0, url.find('?')) : url)
            << "\n";
  std::string fin;
  HttpStreamHeaders headers;
  std::string body_bytes;
  DownloadFile file;
  bool downloading = false;
  PagesCopy copy;
  bool image = false;  // a picture: shown, not offered as a download
  const bool ok = https_get_follow_stream(url, kUserAgent,
      [&](const HttpStreamHeaders& h) {
        headers = h;
        if (h.status == 200 && !force_download &&
            !ascii_lower(h.content_disposition).starts_with("attachment") &&
            content_type_is_image(h.content_type)) {
          image = true;
          return true;
        }
        // PDF / DjVu / comic: shown as pages, not saved to Downloads.
        if (h.status == 200 && pages && !force_download &&
            copy.begin(url, h.content_type, h.content_disposition, err))
          return true;
        if (copy.failed || copy.busy) return false;
        // Sound / video: the player streams it from the address itself.
        if (h.status == 200 && download && !force_download &&
            !ascii_lower(h.content_disposition).starts_with("attachment") &&
            is_playable_type(h.content_type)) {
          download->mime = h.content_type;
          if (!h.content_disposition.empty())  // its file name, for the title
            download->name = download_filename(url, h.content_disposition);
          download->playable.store(true, std::memory_order_release);
          return false;
        }
        if (h.status == 200 && !download &&
            download_response(url, h.content_type, h.content_disposition)) {
          if (err) *err = "preview unavailable for " + h.content_type;
          return false;
        }
        // Auto-download only for explicit Download purpose (force_download).
        // Navigate/Tab attachments are offered to the user instead.
        if (h.status == 200 && download && !force_download &&
            download_response(url, h.content_type, h.content_disposition)) {
          download->name = download_filename(url, h.content_disposition);
          download->mime = h.content_type;
          download->offered.store(true, std::memory_order_release);
          // Stop the body; confirm dialog will re-fetch if the user accepts.
          return false;
        }
        downloading = h.status == 200 && download && force_download;
        if (!downloading) return true;
        const std::string name = download_name.empty() ?
            download_filename(url, h.content_disposition) : std::string(download_name);
        download->name = name;
        download->mime = h.content_type;
        if (!file.begin(name, err, download->dest_dir)) return false;
        download->total.store(h.content_length, std::memory_order_relaxed);
        download->phase.store(DownloadPhase::Active, std::memory_order_release);
        return true;
      },
      [&](std::string_view bytes) {
        if (download && download->cancel.load(std::memory_order_relaxed)) {
          if (err) *err = "download cancelled";
          return false;
        }
        if (copy.active) {
          if (pages->stop && pages->stop->load(std::memory_order_relaxed)) {
            if (err) *err = "cancelled";
            return false;
          }
          return copy.append(bytes, err);
        }
        if (downloading) {
          if (!file.append(bytes, err)) return false;
          download->received.fetch_add(bytes.size(), std::memory_order_relaxed);
        } else {
          if (body_bytes.size() + bytes.size() > 12 * 1024 * 1024) {
            if (err)
              *err = image ? "image exceeds 12 MiB"
                           : "page exceeds 12 MiB text limit";
            return false;
          }
          body_bytes.append(bytes);
        }
        return true;
      }, err, &fin, request_headers, /*accept_gzip=*/!force_download);
  if (copy.busy) {
    // Another fetch is writing this document: take its copy when done,
    // or fetch it after all when that one gave up.
    if (err) err->clear();
    if (!wait_pages_in_flight(url, pages->stop)) {
      if (err) *err = "cancelled";
      return std::nullopt;
    }
    if (cached_pages(url, *pages)) return std::nullopt;
    return web_fetch(url, err, final_url, http_status, raw_source, download,
                     pages, force_download, response, download_name,
                     request_headers, html_change_key, follow_marginalia_wait);
  }
  if (!ok) {
    if (download && downloading) {
      download->error = err ? *err : "download failed";
      download->phase.store(
          download->cancel.load(std::memory_order_relaxed)
              ? DownloadPhase::Cancelled : DownloadPhase::Failed,
          std::memory_order_release);
    }
    return std::nullopt;
  }
  if (follow_marginalia_wait && marginalia && headers.status == 200 &&
      fin.starts_with("https://marginalia-search.com/search?")) {
    if (const auto wait = marginalia_wait(body_bytes); wait && wait->url != fin) {
      using namespace std::chrono_literals;
      const auto deadline = std::chrono::steady_clock::now() + wait->duration;
      for (auto now = std::chrono::steady_clock::now(); now < deadline;
           now = std::chrono::steady_clock::now()) {
        if (transfer_cancelled()) {
          if (err) *err = transfer_cancelled_error();
          return std::nullopt;
        }
        std::this_thread::sleep_until(std::min(deadline, now + 50ms));
      }
      if (transfer_cancelled()) {
        if (err) *err = transfer_cancelled_error();
        return std::nullopt;
      }
      return web_fetch(wait->url, err, final_url, http_status, raw_source,
                       download, pages, force_download, response, download_name,
                       request_headers, html_change_key);
    }
  }
  if (final_url) *final_url = fin;
  if (response) *response = headers;
  // What the address served, kept across runs (url_cache.hpp): the body
  // too unless it went to a file of its own (pages, download). Foreground
  // images need that copy for the image viewer; signed-in text does not.
#if XANATOO_HTTP_COOKIES
  if (image || !http_cookies_sent())
#endif
  {
    UrlCacheEntry seen{url, fin, headers.status, headers.content_type,
                       headers.etag, headers.last_modified};
    const std::string_view bytes = body_bytes;
    url_cache_put(std::move(seen),
                  copy.active || downloading ? nullptr : &bytes);
  }
  if (image) {
    // The image viewer reads the bytes from the URL cache just written.
    if (http_status) *http_status = 0;
    return image_url_document(url);
  }
  if (copy.active) {
    if (!copy.finish(err)) return std::nullopt;
    pages->path = copy.path;
    pages->name = copy.name;
    return std::nullopt;  // the caller opens the pages
  }
  if (downloading) {
    if (download->cancel.load(std::memory_order_relaxed) ||
        !file.finish(err)) {
      download->error = err ? *err : "download cancelled";
      download->phase.store(
          download->cancel.load(std::memory_order_relaxed)
              ? DownloadPhase::Cancelled : DownloadPhase::Failed,
          std::memory_order_release);
    } else {
      download->path = file.path();
      download->final_name = file.filename();
      download->phase.store(DownloadPhase::Complete, std::memory_order_release);
    }
    return std::nullopt; // download, not a displayable document
  }
  const bool failed = headers.status != 200;
  if (http_status) *http_status = failed ? headers.status : 0;
  if (failed) {
    if (err) {
      *err = http_status_error(headers.status);
      const std::string hint = refusal_hint(headers, body_bytes);
      if (!hint.empty()) *err += " (" + hint + ")";
      else if (!headers.server.empty()) *err += " (Server: " + headers.server + ")";
    }
    // 4xx / 5xx pages are content too (a site's own 404 page); anything
    // else without a usable body is just an error.
    if (headers.status < 400 || headers.status > 599) return std::nullopt;
  }
  std::string type = ascii_lower(headers.content_type);
  type = type.substr(0, type.find(';'));
  std::string_view tv = type;
  trim_ascii(tv);
  type = std::string(tv);
  const std::string charset = detect_charset(headers.content_type, body_bytes);
  std::string body = to_utf8(std::move(body_bytes), charset);
  if (raw_source) *raw_source = body;  // decoded text, before semantic parsing

  if (type == "text/calendar" || looks_like_icalendar(body)) {
    if (failed) return std::nullopt;
    return parse_icalendar(body, fin, err, icalendar_today());
  }
  if (!failed && looks_like_feed(body)) return parse_feed(body, fin, err);
  if (!failed && looks_like_jats(body)) return jats_document(body, fin);
  if (type.empty() || type == "text/html" || type == "application/xhtml+xml") {
    Document doc = parse_html_page(body, fin, html_change_key == nullptr);
    if (!failed && html_change_key)
      *html_change_key = "html-xml:" + sha256_hex(serialize_stored_document(doc));
    return doc;
  }
  if (type == "text/markdown" || type == "text/x-markdown")
    return parse_document(body, "remote.md");
  if (type == "text/gemini") return parse_gemtext(body);
  if (starts_with(type, "text/") || type == "application/json" ||
      type == "application/javascript" || type == "application/x-sh") {
    // Source files by the URL's file name (raw GitHub files are text/plain).
    std::string lang = source_language(fin, body);
    if (lang.empty() && type == "application/json") lang = "json";
    if (!lang.empty()) return source_code_document(body, lang);
    return plain_text_document(body);
  }
  if (failed) return std::nullopt;  // keep the HTTP error text
  if (err) *err = "cannot show " + type + " (" + std::to_string(body.size()) + " bytes)";
  return std::nullopt;
}

#endif  // XANATOO_HTTPS

}  // namespace xanatoo
