// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/archive.hpp"
#include "xanatoo/http_status.hpp"

#include "xanatoo/html_min.hpp"
#include "xanatoo/json_dom.hpp"
#include "xanatoo/native.hpp"
#include "xanatoo/parse.hpp"
#include "xanatoo/search.hpp"
#include "xanatoo/util.hpp"
#include "xanatoo/version.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <functional>
#include <initializer_list>
#include <map>

#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
#include "xanatoo/https.hpp"
#include "xanatoo/media.hpp"  // is_playable_url
#endif

namespace xanatoo {

namespace {

constexpr std::string_view kPrefix = "ia:";

// An uploader address: an e-mail address, kept to characters that need no
// quoting in a ref, a Markdown link or the search query.
bool valid_uploader(std::string_view u) {
  if (u.empty() || u.size() > 200 || u.find('@') == std::string_view::npos) return false;
  for (char c : u) {
    const unsigned char x = static_cast<unsigned char>(c);
    if (!(std::isalnum(x) || c == '_' || c == '-' || c == '.' || c == '+' || c == '@')) return false;
  }
  return true;
}

bool valid_id(std::string_view id) {
  if (id.empty() || id.size() > 200) return false;
  for (char c : id) {
    const unsigned char u = static_cast<unsigned char>(c);
    if (!(std::isalnum(u) || c == '_' || c == '-' || c == '.')) return false;
  }
  return true;
}

std::string percent_encode(std::string_view s) {
  static const char* hex = "0123456789ABCDEF";
  std::string out;
  for (char c : s) {
    const unsigned char u = static_cast<unsigned char>(c);
    if (std::isalnum(u) || c == '-' || c == '_' || c == '.' || c == '~' || c == '/')
      out += c;
    else {
      out += '%';
      out += hex[u >> 4];
      out += hex[u & 15];
    }
  }
  return out;
}

// Running text on one line, blanks collapsed.
std::string one_line(std::string_view s) {
  std::string out;
  bool blank = false;
  for (char c : s) {
    if (c == ' ' || c == '\n' || c == '\r' || c == '\t') {
      blank = true;
      continue;
    }
    if (blank && !out.empty()) out += ' ';
    blank = false;
    out += c;
  }
  return out;
}

// Markdown running text: specials escaped, line-start markers too.
std::string esc(std::string_view text) {
  std::string out;
  for (size_t i = 0; i < text.size(); ++i) {
    const char c = text[i];
    const bool start = out.empty() || out.back() == '\n';
    if (c == '\\' || c == '`' || c == '*' || c == '_' || c == '[' || c == ']' ||
        c == '<' || c == '>' || ((c == '#' || c == '-' || c == '+') && start))
      out += '\\';
    out += c;
  }
  return out;
}

// Link text is literal in our parser: only brackets end it early.
std::string link(std::string_view text, std::string_view url) {
  std::string t = one_line(text);
  for (char& c : t)
    if (c == '[') c = '(';
    else if (c == ']') c = ')';
  std::string u;
  for (char c : url) {
    if (c == '(') u += "%28";
    else if (c == ')') u += "%29";
    else if (c == ' ') u += "%20";
    else if (c == '<') u += "%3C";
    else if (c == '>') u += "%3E";
    else u += c;
  }
  return "[" + t + "](" + u + ")";
}

// A metadata value is a string or an array of strings (or numbers).
std::vector<std::string> values(const Json* v) {
  std::vector<std::string> out;
  if (!v) return out;
  auto one = [&](const Json& j) {
    if (j.type == Json::Type::String) out.push_back(j.s);
    else if (j.type == Json::Type::Number) out.push_back(std::to_string(static_cast<long long>(j.n)));
  };
  if (v->type == Json::Type::Array)
    for (const Json& j : v->items) one(j);
  else
    one(*v);
  return out;
}

std::string joined(const std::vector<std::string>& v, const char* sep, size_t max = 12) {
  std::string out;
  for (size_t i = 0; i < v.size() && i < max; ++i) {
    if (i) out += sep;
    out += esc(one_line(v[i]));
  }
  if (v.size() > max) out += sep + std::string("…");
  return out;
}

// A metadata value linked to everything with the same value in `field`: a
// phrase search of the "archive" engine. Quotes and backslashes would end or
// break the phrase; the index ignores punctuation anyway.
std::string search_link(std::string_view field, std::string_view value) {
  std::string phrase;
  for (char c : value) phrase += c == '"' || c == '\\' ? ' ' : c;
  phrase = one_line(phrase);
  if (phrase.empty()) return esc(one_line(value));
  return link(value, search_ref("archive", std::string(field) + ":\"" + phrase + "\""));
}

// "1997", "1997-03" or "1997-03-04", with or without a time behind it → the
// year, month or day search; anything else ("[19--?]") stays text.
std::string date_link(std::string_view value) {
  const std::string shown = one_line(value);
  const size_t n = std::min(shown.find_first_of("T "), shown.size());
  bool ok = n == 4 || n == 7 || n == 10;
  for (size_t i = 0; ok && i < n; ++i)
    ok = i == 4 || i == 7 ? shown[i] == '-' : shown[i] >= '0' && shown[i] <= '9';
  if (!ok) return esc(shown);
  return link(shown, search_ref("archive", "date:" + shown.substr(0, n)));
}

std::string search_links(std::string_view field, const std::vector<std::string>& v,
                         const char* sep, size_t max = 12) {
  std::string out;
  for (size_t i = 0; i < v.size() && i < max; ++i)
    out += (i ? sep : "") + search_link(field, v[i]);
  if (v.size() > max) out += sep + std::string("…");
  return out;
}

std::string human_size(long long n) {
  char b[32];
  if (n >= (1LL << 30)) std::snprintf(b, sizeof b, "%.1f GB", n / double(1LL << 30));
  else if (n >= (1LL << 20)) std::snprintf(b, sizeof b, "%.1f MB", n / double(1LL << 20));
  else if (n >= (1LL << 10)) std::snprintf(b, sizeof b, "%.1f KB", n / double(1LL << 10));
  else std::snprintf(b, sizeof b, "%lld bytes", n);
  return b;
}

// A media length: seconds ("245.3") or already "m:ss" / "h:mm:ss".
std::string duration(const std::string& v) {
  if (v.empty() || v.find(':') != std::string::npos) return v;
  char* end = nullptr;
  const double sec = std::strtod(v.c_str(), &end);
  if (end == v.c_str() || sec <= 0) return {};
  const long long t = static_cast<long long>(sec + 0.5);
  char b[32];
  if (t >= 3600) std::snprintf(b, sizeof b, "%lld:%02lld:%02lld", t / 3600, t / 60 % 60, t % 60);
  else std::snprintf(b, sizeof b, "%lld:%02lld", t / 60, t % 60);
  return b;
}

std::string utc_date(long long unix_time) {
  if (unix_time <= 0) return {};
  const std::time_t t = static_cast<std::time_t>(unix_time);
  std::tm tm{};
#ifdef _WIN32
  gmtime_s(&tm, &t);
#else
  gmtime_r(&t, &tm);
#endif
  char b[16];
  std::strftime(b, sizeof b, "%Y-%m-%d", &tm);
  return b;
}

// Stands for the description in the Markdown (ia_insert_description).
constexpr std::string_view kDescriptionSlot = "ia-description-slot";

// Descriptions are HTML, plain text or a mix (uploaders type into a box that
// keeps newlines): a blank line becomes a paragraph break and, when there are
// no block tags at all, a newline a line break. Lists, tables and <pre> keep
// their whitespace.
std::string description_html(std::string_view in) {
  auto is_one_of = [](std::string_view t, std::initializer_list<std::string_view> set) {
    return std::find(set.begin(), set.end(), t) != set.end();
  };
  // Calls tag(name, closing, text) and text(c) over the source.
  auto scan = [&](auto&& tag, auto&& text) {
    for (size_t i = 0; i < in.size();) {
      const char n = in[i] == '<' && i + 1 < in.size() ? in[i + 1] : '\0';
      if (n == '!' || n == '/' || std::isalpha(static_cast<unsigned char>(n))) {
        const bool comment = in.substr(i, 4) == "<!--";
        size_t e = comment ? in.find("-->", i + 4) : html_tag_end(in, i);
        e = e == std::string_view::npos ? in.size() : e + (comment ? 3 : 1);
        const bool closing = n == '/';
        size_t a = i + 1 + closing, z = a;
        while (z < e && std::isalnum(static_cast<unsigned char>(in[z]))) ++z;
        tag(ascii_lower(in.substr(a, z - a)), closing, in.substr(i, e - i));
        i = e;
      } else {
        i = text(i);
      }
    }
  };
  bool blocks = false;
  scan(
      [&](const std::string& t, bool, std::string_view) {
        blocks |= is_one_of(t, {"p", "br", "div", "ul", "ol", "li", "dl", "table", "pre",
                                "blockquote", "hr", "h1", "h2", "h3", "h4", "h5", "h6"});
      },
      [](size_t i) { return i + 1; });
  std::string out;
  int depth = 0;
  scan(
      [&](const std::string& t, bool closing, std::string_view src) {
        if (is_one_of(t, {"pre", "ul", "ol", "dl", "table"}))
          depth = std::max(0, depth + (closing ? -1 : 1));
        out += src;
      },
      [&](size_t i) {
        if (in[i] != '\n' && in[i] != '\r') {
          out += in[i];
          return i + 1;
        }
        size_t e = i, lines = 0;
        while (e < in.size() && (in[e] == '\n' || in[e] == '\r' || in[e] == ' ' || in[e] == '\t')) {
          lines += in[e] == '\n' || (in[e] == '\r' && (e + 1 == in.size() || in[e + 1] != '\n'));
          ++e;
        }
        if (depth > 0) out += in.substr(i, e - i);
        else if (lines > 1) out += "<p>";
        else out += blocks ? "\n" : "<br>";
        return e;
      });
  return out;
}

// Where a link of a description leads: archive.org's own searches (which need
// JavaScript) to the search page here, ordinary addresses as they are, "" for
// anything else ("external:", "javascript:", …).
std::string description_href(const std::string& href) {
  for (std::string_view p : {"https://archive.org/", "http://archive.org/",
                             "https://www.archive.org/", "http://www.archive.org/"}) {
    if (!starts_with_ci(href, p)) continue;
    const std::string_view rest = std::string_view(href).substr(p.size());
    for (std::string_view d : {"search.php?", "search?"}) {
      if (!starts_with(rest, d)) continue;
      std::string_view q = rest.substr(d.size());
      q = q.substr(0, q.find('#'));
      while (!q.empty()) {
        const size_t e = std::min(q.find('&'), q.size());
        if (starts_with(q, "query="))
          if (std::string r = search_ref("archive", search_decode(q.substr(6, e - 6))); !r.empty())
            return r;
        q.remove_prefix(std::min(e + 1, q.size()));
      }
    }
  }
  for (std::string_view p : {"https://", "http://", "mailto:", "ftp://"})
    if (starts_with_ci(href, p)) return href;
  return {};
}

// Plain text (reviews) → Markdown: blank lines end paragraphs, single
// newlines stay line breaks ("  \n"), every line escaped on its own.
std::string text_md(std::string_view text) {
  std::string out, para;
  auto flush = [&] {
    if (!para.empty()) out += para + "\n\n";
    para.clear();
  };
  size_t i = 0;
  while (i <= text.size()) {
    const size_t e = text.find('\n', i);
    const std::string t = one_line(text.substr(i, e == std::string_view::npos ? e : e - i));
    if (t.empty()) {
      flush();
    } else {
      std::string l = esc(t);
      if (l[0] == '|' || l[0] == '!') l.insert(0, 1, '\\');  // table row / image
      size_t d = 0;                                          // "1. " list item
      while (d < l.size() && l[d] >= '0' && l[d] <= '9') ++d;
      if (d > 0 && d < l.size() && (l[d] == '.' || l[d] == ')')) l.insert(d, 1, '\\');
      para += (para.empty() ? "" : "  \n") + l;
    }
    if (e == std::string_view::npos) break;
    i = e + 1;
  }
  flush();
  return out;
}

bool playable_format(std::string_view f) {
  return f == "MPEG4" || f == "h.264" || f == "h.264 IA" || f == "512Kb MPEG4" ||
         f == "Ogg Video" || f == "Matroska" || f == "VBR MP3" || f == "MP3" ||
         f == "128Kbps MP3" || f == "64Kbps MP3" || f == "Ogg Vorbis" || f == "Flac";
}

// Files worth offering, originals first; bookkeeping files are left out.
bool hidden_file(const std::string& name, const std::string& format) {
  if (format == "Metadata" || format == "Archive BitTorrent" || format == "Item Tile")
    return true;
  if (ends_with(name, "_meta.xml") || ends_with(name, "_files.xml") ||
      ends_with(name, "_meta.sqlite") || ends_with(name, "_meta.txt") ||
      ends_with(name, "_reviews.xml") || ends_with(name, "_archive.torrent"))
    return true;
  return false;
}

std::string members_md(std::string_view members_json, const IaRef& ref) {
  auto reply = json_parse(members_json);
  if (!reply) return {};
  const Json* resp = json_get(*reply, "response");
  const Json* docs = resp ? json_get(*resp, "docs") : nullptr;
  if (!docs || docs->items.empty())
    return ref.uploader.empty() ? "This collection has no items.\n" : "No public items.\n";
  const long long total = json_number(json_get(*resp, "numFound"));
  std::string md = ref.uploader.empty() ? "## Items\n\n" : "";
  if (total > 0)
    md += std::to_string(total) + (total == 1 ? " item" : " items") +
          ", the most downloaded first.\n\n";
  for (const Json& d : docs->items) {
    const std::string id = json_string(json_get(d, "identifier"));
    if (!valid_id(id)) continue;
    const auto ts = values(json_get(d, "title"));
    md += "- " + link(ts.empty() ? id : ts[0], "ia:" + id);
    std::string meta = json_string(json_get(d, "mediatype"));
    const auto by = values(json_get(d, "creator"));
    if (!by.empty()) meta += (meta.empty() ? "" : " · ") + one_line(by[0]);
    if (!meta.empty()) md += " — " + esc(meta);
    md += "\n";
  }
  md += "\n";
  const long long shown = static_cast<long long>(ref.page) * kIaPageRows;
  if (ref.page > 1)
    md += link("Previous page", ia_ref_string({ref.id, ref.page - 1, ref.uploader})) + "  ";
  if (shown < total)
    md += link("Next page", ia_ref_string({ref.id, ref.page + 1, ref.uploader}));
  md += "\n";
  return md;
}

}  // namespace

std::optional<IaRef> parse_ia_ref(std::string_view ref) {
  if (!starts_with_ci(ref, kPrefix)) return std::nullopt;
  std::string_view rest = ref.substr(kPrefix.size());
  IaRef r;
  if (const size_t q = rest.find('?'); q != std::string_view::npos) {
    std::string_view query = rest.substr(q + 1);
    rest = rest.substr(0, q);
    while (!query.empty()) {
      const size_t amp = query.find('&');
      const std::string_view kv = query.substr(0, amp);
      if (starts_with(kv, "page=")) r.page = std::max(1, std::atoi(std::string(kv.substr(5)).c_str()));
      query = amp == std::string_view::npos ? std::string_view() : query.substr(amp + 1);
    }
  }
  if (const size_t h = rest.find('#'); h != std::string_view::npos) rest = rest.substr(0, h);
  while (starts_with(rest, "/")) rest.remove_prefix(1);
  if (rest.empty()) return r;
  if (starts_with(rest, "uploader:")) {
    rest.remove_prefix(9);
    if (!valid_uploader(rest)) return std::nullopt;
    r.uploader = std::string(rest);
    return r;
  }
  for (std::string_view p : {"details/", "download/", "stream/", "embed/"})
    if (starts_with(rest, p)) rest.remove_prefix(p.size());
  if (const size_t s = rest.find('/'); s != std::string_view::npos) rest = rest.substr(0, s);
  if (!valid_id(rest)) return std::nullopt;
  r.id = std::string(rest);
  return r;
}

bool is_ia_ref(std::string_view ref) { return parse_ia_ref(ref).has_value(); }

std::string ia_ref_string(const IaRef& r) {
  std::string s = r.uploader.empty() ? "ia:" + r.id : "ia:uploader:" + r.uploader;
  if (r.page > 1) s += "?page=" + std::to_string(r.page);
  return s;
}

std::string ia_web_url(const IaRef& r) {
  if (!r.uploader.empty())
    return "https://archive.org/search?query=" + percent_encode("uploader:\"" + r.uploader + "\"");
  if (r.id.empty()) return "https://archive.org/";
  return "https://archive.org/details/" + r.id;
}

std::string ia_ref_from_web_url(std::string_view url) {
  for (std::string_view p : {"https://archive.org/", "http://archive.org/",
                             "https://www.archive.org/", "http://www.archive.org/"}) {
    if (!starts_with_ci(url, p)) continue;
    std::string_view rest = url.substr(p.size());
    // download/ID is the item. download/ID/FILE is the file (mp3, pdf,
    // video): rewriting it to ia:ID drops the file the click asked for.
    const size_t cut = rest.find_first_of("?#");
    const std::string_view path = cut == std::string_view::npos ? rest : rest.substr(0, cut);
    if (starts_with(path, "download/")) {
      const std::string_view after = path.substr(9);
      if (after.find('/') != std::string_view::npos && !ends_with(after, "/")) return {};
    }
    for (std::string_view d : {"details/", "download/", "stream/", "embed/"})
      if (starts_with(rest, d)) {
        auto r = parse_ia_ref(std::string("ia:") + std::string(rest));
        return r ? ia_ref_string({r->id, 1, {}}) : std::string();
      }
  }
  return {};
}

std::string ia_metadata_url(const IaRef& r) {
  return "https://archive.org/metadata/" + percent_encode(r.id);
}

std::string ia_members_url(const IaRef& r) {
  const std::string q = r.uploader.empty() ? "collection:" + r.id : "uploader:\"" + r.uploader + "\"";
  return "https://archive.org/advancedsearch.php?q=" + percent_encode(q) +
         "&fl%5B%5D=identifier&fl%5B%5D=title&fl%5B%5D=mediatype&fl%5B%5D=creator"
         "&sort%5B%5D=downloads+desc&rows=" + std::to_string(kIaPageRows) +
         "&page=" + std::to_string(r.page) + "&output=json";
}

namespace {

// id "" is the default. `extra` is the page_production sort, the Lucene
// clause, or the field name. `note` is the result-page clause (sorts and
// types); fields use it as "in the …".
struct SearchOpt {
  const char* id;
  const char* label;
  const char* extra;
  const char* note;
};

constexpr SearchOpt kSorts[] = {
    {"", "Relevance", "", "the best matches first"},
    {"downloads", "Most downloaded", "downloads:desc", "the most downloaded first"},
    {"week", "This week", "week:desc", "the most downloaded this week first"},
    {"added", "Date added", "addeddate:desc", "the most recently added first"},
    {"published", "Date published", "date:desc", "the newest publication date first"},
    {"title", "Title", "titleSorter:asc", "in title order"},
    {"creator", "Creator", "creatorSorter:asc", "by creator"},
};

constexpr SearchOpt kTypes[] = {
    {"", "All", "", ""},
    {"texts", "Texts", "mediatype:texts", "texts only"},
    {"movies", "Video", "mediatype:movies", "video only"},
    {"audio", "Audio", "mediatype:audio", "audio only"},
    {"software", "Software", "mediatype:software", "software only"},
    {"image", "Images", "mediatype:image", "images only"},
    {"etree", "Live music", "mediatype:etree", "live music only"},
    {"collection", "Collections", "mediatype:collection", "collections only"},
    {"data", "Data", "mediatype:data", "data only"},
    {"radio", "Radio", "collection:radio", "radio only"},
    {"tv", "TV", "collection:tvarchive", "TV only"},
};

constexpr SearchOpt kFields[] = {
    {"", "Anywhere", "", ""},
    {"title", "Title", "title", "in the title"},
    {"creator", "Creator", "creator", "in the creator"},
    {"subject", "Subject", "subject", "in the subject"},
    {"description", "Description", "description", "in the description"},
};

template <size_t N>
const SearchOpt* find_opt(const SearchOpt (&opts)[N], std::string_view id) {
  for (const SearchOpt& o : opts)
    if (id == o.id) return &o;
  return &opts[0];
}

template <size_t N>
bool known_opt(const SearchOpt (&opts)[N], std::string_view id) {
  if (id.empty()) return false;
  for (const SearchOpt& o : opts)
    if (id == o.id) return true;
  return false;
}

// A field limit wraps the words as title:(…). A query that is already
// fielded or grouped is left as the user wrote it.
bool can_limit_field(std::string_view q) {
  if (q.empty()) return false;
  for (char c : q)
    if (c == ':' || c == '(' || c == ')' || c == '"') return false;
  return true;
}

std::string_view query_param(std::string_view url, std::string_view key) {
  const std::string pat = std::string(key) + "=";
  for (size_t from = 0; from < url.size();) {
    const size_t at = url.find(pat, from);
    if (at == std::string_view::npos) return {};
    if (at == 0 || url[at - 1] == '?' || url[at - 1] == '&') {
      const size_t b = at + pat.size();
      const size_t e = url.find('&', b);
      return url.substr(b, e == std::string_view::npos ? e : e - b);
    }
    from = at + pat.size();
  }
  return {};
}

std::string percent_decode(std::string_view s) {
  std::string out;
  for (size_t i = 0; i < s.size(); ++i) {
    if (s[i] == '%' && i + 2 < s.size() &&
        std::isxdigit(static_cast<unsigned char>(s[i + 1])) &&
        std::isxdigit(static_cast<unsigned char>(s[i + 2]))) {
      out += static_cast<char>(std::stoi(std::string(s.substr(i + 1, 2)), nullptr, 16));
      i += 2;
    } else if (s[i] == '+') {
      out += ' ';
    } else {
      out += s[i];
    }
  }
  return out;
}

ArchiveSearchOpts effective_opts(const ArchiveSearch& s) {
  ArchiveSearchOpts o = s.opts;
  o.sort = find_opt(kSorts, o.sort)->id;
  o.type = find_opt(kTypes, o.type)->id;
  o.field = find_opt(kFields, o.field)->id;
  if (!can_limit_field(s.query)) o.field.clear();
  return o;
}

ServiceRow option_row(const char* label, const SearchOpt* first, const SearchOpt* last,
                      std::string_view query, const ArchiveSearchOpts& base,
                      std::string ArchiveSearchOpts::* member) {
  ServiceRow row;
  row.label = label;
  for (const SearchOpt* o = first; o != last; ++o) {
    ArchiveSearchOpts n = base;
    n.*member = o->id;
    const bool current = n.*member == base.*member;
    row.links.push_back({o->label, archive_search_ref(query, n), current});
  }
  return row;
}

}  // namespace

ArchiveSearch parse_archive_search(std::string_view raw_query) {
  ArchiveSearch s;
  const size_t cut = raw_query.find('?');
  s.query = search_decode(cut == std::string_view::npos ? raw_query : raw_query.substr(0, cut));
  if (cut == std::string_view::npos) return s;
  std::string_view opt = raw_query.substr(cut + 1);
  while (!opt.empty()) {
    const size_t amp = opt.find('&');
    const std::string_view part = opt.substr(0, amp);
    const size_t eq = part.find('=');
    if (eq != std::string_view::npos) {
      const std::string_view key = part.substr(0, eq);
      const std::string_view val = part.substr(eq + 1);
      if (key == "sort" && known_opt(kSorts, val)) s.opts.sort = std::string(val);
      else if (key == "type" && known_opt(kTypes, val)) s.opts.type = std::string(val);
      else if (key == "field" && known_opt(kFields, val)) s.opts.field = std::string(val);
    }
    if (amp == std::string_view::npos) break;
    opt.remove_prefix(amp + 1);
  }
  return s;
}

std::string archive_search_ref(std::string_view query, const ArchiveSearchOpts& opts) {
  std::string addr = search_ref("archive", query);
  if (addr.empty()) return {};
  auto add = [&](const char* key, const std::string& val) {
    if (val.empty()) return;
    addr += (addr.find('?') == std::string::npos) ? '?' : '&';
    addr += key;
    addr += '=';
    addr += val;
  };
  add("sort", opts.sort);
  add("type", opts.type);
  add("field", opts.field);
  return addr;
}

std::string archive_search_url(const ArchiveSearch& search) {
  const ArchiveSearchOpts o = effective_opts(search);
  std::string user = search.query;
  if (const SearchOpt* field = find_opt(kFields, o.field); field->extra[0])
    user = std::string(field->extra) + ":(" + search.query + ")";
  if (const SearchOpt* type = find_opt(kTypes, o.type); type->extra[0]) {
    if (!user.empty()) user = "(" + user + ") AND ";
    user += type->extra;
  }
  std::string url =
      "https://archive.org/services/search/beta/page_production/?user_query=" +
      percent_encode(user) +
      "&hits_per_page=40&page=1"
      "&fields=identifier,title,description,mediatype,creator,downloads,date";
  if (const SearchOpt* sort = find_opt(kSorts, o.sort); sort->extra[0])
    url += "&sort=" + percent_encode(sort->extra);
  return url;
}

std::string archive_search_note(std::string_view fetch_url) {
  std::string phrase = "the best matches first";
  if (fetch_url.find("sort%5B%5D=downloads") != std::string_view::npos ||
      fetch_url.find("sort[]=downloads") != std::string_view::npos) {
    phrase = "the most downloaded first";
  } else if (const std::string_view sort = query_param(fetch_url, "sort"); !sort.empty()) {
    const std::string decoded = percent_decode(sort);
    for (const SearchOpt& o : kSorts)
      if (o.extra[0] && decoded == o.extra) phrase = o.note;
  }
  const std::string user = percent_decode(query_param(fetch_url, "user_query"));
  for (const SearchOpt& o : kFields) {
    if (!o.extra[0]) continue;
    if (user.find(std::string(o.extra) + ":(") != std::string::npos) {
      phrase += ", ";
      phrase += o.note;
      break;
    }
  }
  for (const SearchOpt& o : kTypes) {
    if (!o.extra[0]) continue;
    if (user.find(o.extra) != std::string::npos) {
      phrase += ", ";
      phrase += o.note;
      break;
    }
  }
  return phrase;
}

std::optional<ServiceBar> archive_search_bar(std::string_view address) {
  trim_ascii(address);
  constexpr std::string_view kPrefix = "search:archive:";
  if (!starts_with(address, kPrefix)) return std::nullopt;
  const ArchiveSearch s = parse_archive_search(address.substr(kPrefix.size()));
  if (s.query.empty()) return std::nullopt;
  const ArchiveSearchOpts shown = effective_opts(s);
  ServiceBar bar;
  bar.id = "ia";
  bar.name = "Internet Archive";
  bar.home = "ia:";
  bar.color = 0x3b6ea5;
  bar.rows.push_back({});
  bar.rows.push_back(option_row("Sort", std::begin(kSorts), std::end(kSorts), s.query,
                                shown, &ArchiveSearchOpts::sort));
  bar.rows.push_back(option_row("Type", std::begin(kTypes), std::end(kTypes), s.query,
                                shown, &ArchiveSearchOpts::type));
  if (can_limit_field(s.query))
    bar.rows.push_back(option_row("In", std::begin(kFields), std::end(kFields), s.query,
                                  shown, &ArchiveSearchOpts::field));
  return bar;
}

std::string ia_mediatype(std::string_view metadata_json) {
  auto j = json_parse(metadata_json);
  if (!j) return {};
  return json_string(json_path(*j, "metadata/mediatype"));
}

std::string ia_markdown(std::string_view metadata_json, std::string_view members_json,
                        const IaRef& ref, bool (*playable)(std::string_view)) {
  auto reply = json_parse(metadata_json);
  const Json* meta = reply ? json_get(*reply, "metadata") : nullptr;
  if (!meta || meta->type != Json::Type::Object) {
    return "# Not found: " + esc(ref.id) + "\n\nThe Internet Archive has no public item `" +
           ref.id + "`, or it is not available.\n\n" +
           link("Open on archive.org", "external:" + ia_web_url(ref)) + "\n";
  }
  auto field = [&](const char* k) { return values(json_get(*meta, k)); };
  const std::string type = json_string(json_get(*meta, "mediatype"));
  const auto titles = field("title");
  std::string md = "# " + esc(titles.empty() ? ref.id : one_line(titles[0])) + "\n\n";

  if (ref.page <= 1 || type != "collection") {
    md += ":::infobox\n![](https://archive.org/services/img/" + ref.id + ")\n\n";
    std::string facts;
    auto add = [&](const char* label, const std::string& v) {
      if (!v.empty())
        facts += ":::property\n:::name " + std::string(label) + "\n:::value " + one_line(v) + "\n:::\n";
    };
    add("Creator", search_links("creator", field("creator"), "; "));
    if (const auto date = field("date"); !date.empty()) add("Date", date_link(date[0]));
    add("Publisher", joined(field("publisher"), "; ", 3));
    add("Language", search_links("language", field("language"), ", ", 5));
    add("Type", esc(type));
    std::string colls;
    for (const std::string& c : field("collection"))
      if (valid_id(c)) colls += (colls.empty() ? "" : ", ") + link(c, "ia:" + c);
    add("Collections", colls);
    const auto subj = field("subject");
    add("Subjects", joined(subj, "; "));
    {
      const auto rights = field("rights");
      if (!rights.empty()) add("Rights", esc(one_line(html_to_plain(rights[0]))));
    }
    const auto lic = field("licenseurl");
    if (!lic.empty() && (starts_with(lic[0], "http://") || starts_with(lic[0], "https://")))
      add("License", link(lic[0], lic[0]));
    const auto src = field("source");
    if (!src.empty() && (starts_with(src[0], "http://") || starts_with(src[0], "https://")))
      add("Source", link(src[0], src[0]));
    // Books: catalogue numbers and the scan.
    add("Volume", joined(field("volume"), "; ", 1));
    add("Pages", joined(field("imagecount"), "", 1));
    add("ISBN", joined(field("isbn"), ", ", 4));
    add("LCCN", joined(field("lccn"), ", ", 2));
    {
      std::string oclc;
      for (const std::string& n : field("oclc-id"))
        if (!n.empty() && n.size() < 20 && std::all_of(n.begin(), n.end(), [](char c) { return c >= '0' && c <= '9'; }))
          oclc += (oclc.empty() ? "" : ", ") + link(n, "https://search.worldcat.org/title/" + n);
      add("OCLC", oclc);
      std::string ol;
      for (const std::string& e : field("openlibrary_edition"))
        if (valid_id(e)) ol += (ol.empty() ? "" : ", ") + link(e, "https://openlibrary.org/books/" + e);
      for (const std::string& w : field("openlibrary_work"))
        if (valid_id(w)) ol += (ol.empty() ? "" : ", ") + link(w, "https://openlibrary.org/works/" + w);
      add("Open Library", ol);
    }
    add("Call number", joined(field("call_number"), "; ", 2));
    add("Contributor", search_links("contributor", field("contributor"), "; ", 3));
    add("Sponsor", joined(field("sponsor"), "; ", 3));
    {
      std::string scan = joined(field("scanningcenter"), "; ", 1);
      const std::string ppi = joined(field("ppi"), "", 1);
      if (!ppi.empty()) scan += (scan.empty() ? "" : ", ") + ppi + " ppi";
      add("Scanned", scan);
    }
    add("OCR", joined(field("ocr"), "; ", 1));
    // Films and recordings.
    add("Runtime", joined(field("runtime"), "; ", 1));
    add("Sound", joined(field("sound"), "; ", 1));
    add("Color", joined(field("color"), "; ", 1));
    {
      const auto restricted = field("access-restricted-item");
      if (!restricted.empty() && restricted[0] == "true")
        add("Access", "lending library; most files only open when borrowed on archive.org");
    }
    {
      const auto added = field("addeddate");
      if (!added.empty()) add("Added", esc(added[0].substr(0, 10)));
      add("Updated", utc_date(json_number(json_get(*reply, "item_last_updated"))));
      const long long size = json_number(json_get(*reply, "item_size"));
      const long long count = json_number(json_get(*reply, "files_count"));
      if (size > 0)
        add("Size", human_size(size) +
                        (count > 0 ? " in " + std::to_string(count) + (count == 1 ? " file" : " files")
                                   : std::string()));
    }
    add("Notes", joined(field("notes"), "; ", 3));
    {
      std::string up;
      for (const std::string& u : field("uploader"))
        up += (up.empty() ? "" : ", ") +
              (valid_uploader(u) ? link(u, "ia:uploader:" + u) : esc(one_line(u)));
      add("Uploader", up);
    }
    if (!facts.empty()) md += ":::properties\n" + facts + ":::\n";
    md += ":::\n\n";

    const auto desc = field("description");
    if (!desc.empty()) md += std::string(kDescriptionSlot) + "\n\n";

    // Files.
    const Json* files = json_get(*reply, "files");
    // `source` is "original" (uploaded), "derivative" (made by archive.org
    // from the file(s) in `original`) or "metadata".
    struct F {
      std::string name, format, source;
      std::vector<std::string> from;
      long long size;
      std::string length, title, track, width, height;
    };
    std::vector<F> list;
    if (files && type != "collection")  // a collection's files are its own icons
      for (const Json& f : files->items) {
        auto str = [&](const char* k) {
          const auto v = values(json_get(f, k));
          return v.empty() ? std::string() : v[0];
        };
        F x{str("name"), str("format"), str("source"), values(json_get(f, "original")),
            json_number(json_get(f, "size")), str("length"), str("title"), str("track"),
            str("width"), str("height")};
        if (x.name.empty() || hidden_file(x.name, x.format)) continue;
        list.push_back(std::move(x));
      }
    std::stable_sort(list.begin(), list.end(), [](const F& a, const F& b) {
      return (a.source == "original") > (b.source == "original");
    });
    const std::string base = "https://archive.org/download/" + ref.id + "/";
    if (type == "movies" || type == "audio" || type == "etree") {
      // The first file the Media panel takes plays there; mpv gets the
      // first media file of any kind.
      std::string here, mpv;
      for (const F& f : list) {
        if (!playable_format(f.format)) continue;
        if (mpv.empty()) mpv = base + percent_encode(f.name);
        if (here.empty() && playable && playable(f.name)) here = base + percent_encode(f.name);
      }
      if (!here.empty()) md += link("\xE2\x96\xB6 Play", here) + (mpv.empty() ? "\n\n" : " \xC2\xB7 ");
      if (!mpv.empty()) md += link("Watch / listen with mpv", "external:mpv:" + mpv) + "\n\n";
    }
    if (!list.empty()) {
      // The metadata reply already lists every file, so show them all:
      // each original with the files derived from it nested below.
      std::map<std::string, size_t> by_name;
      for (size_t i = 0; i < list.size(); ++i) by_name.emplace(list[i].name, i);
      std::vector<std::vector<size_t>> derived(list.size());
      std::vector<bool> placed(list.size(), false);
      for (size_t i = 0; i < list.size(); ++i) {
        if (list[i].source != "derivative") continue;
        for (const std::string& o : list[i].from) {
          const auto it = by_name.find(o);
          if (it != by_name.end() && it->second != i) {
            derived[it->second].push_back(i);
            break;
          }
        }
      }
      // A derived track repeats its original's title: `parent_title` drops it.
      auto line = [&](const F& f, size_t depth, bool folded, bool show_from,
                      const std::string& parent_title) {
        std::string l(depth * 2, ' ');
        l += folded ? "- [+] " : "- ";
        l += link(f.name, base + percent_encode(f.name));
        std::string info = f.format;
        auto more = [&](const std::string& v) {
          if (!v.empty()) info += (info.empty() ? "" : ", ") + v;
        };
        if (f.size > 0) more(human_size(f.size));
        more(duration(f.length));
        if (!f.width.empty() && !f.height.empty() && f.width != "0") more(f.width + "×" + f.height);
        if (!info.empty()) l += " — " + esc(info);
        if (!f.title.empty() && f.title != parent_title)
          l += " · " + (f.track.empty() ? "" : esc(f.track) + ". ") + "“" + esc(one_line(f.title)) + "”";
        if (show_from && !f.from.empty()) l += " (from " + esc(f.from[0]) + ")";
        return l + "\n";
      };
      // Depth-first; `placed` also breaks cycles in odd `original` chains.
      std::function<void(std::string&, size_t, size_t, bool, const std::string&)> emit =
          [&](std::string& out, size_t i, size_t depth, bool from, const std::string& parent_title) {
            placed[i] = true;
            const size_t child_depth = std::min<size_t>(depth + 1, 4);
            const bool folded = child_depth > depth &&
                std::any_of(derived[i].begin(), derived[i].end(),
                            [&](size_t c) { return !placed[c]; });
            out += line(list[i], depth, folded, from, parent_title);
            const std::string& title = list[i].title.empty() ? parent_title : list[i].title;
            for (size_t c : derived[i])
              if (!placed[c]) emit(out, c, child_depth, false, title);
          };
      size_t originals = 0, derivatives = 0;
      for (const F& f : list) {
        originals += f.source == "original";
        derivatives += f.source == "derivative";
      }
      if (originals > 0) {
        md += "## Original files\n\n";
        if (derivatives > 0)
          md += "As uploaded; the files archive.org derived from each (other formats, "
                "OCR text, thumbnails, …) are folded under it. Expand a file to show them.\n\n";
        for (size_t i = 0; i < list.size(); ++i)
          if (list[i].source == "original" && !placed[i]) emit(md, i, 0, false, {});
        md += "\n";
      }
      // Derived files whose original is not listed, then the rest
      // ("metadata" files, or a reply without `source`).
      std::string orphans, rest;
      for (size_t i = 0; i < list.size(); ++i)
        if (!placed[i] && list[i].source == "derivative") emit(orphans, i, 0, true, {});
      for (size_t i = 0; i < list.size(); ++i)
        if (!placed[i]) emit(rest, i, 0, false, {});
      if (!orphans.empty())
        md += (originals > 0 ? "## Other derived files\n\n" : "## Derived files\n\n") + orphans + "\n";
      if (!rest.empty())
        md += (originals + derivatives > 0 ? "## Other files\n\n" : "## Files\n\n") + rest + "\n";
    }

    // Reviews (part of the metadata reply).
    if (const Json* reviews = json_get(*reply, "reviews");
        reviews && reviews->type == Json::Type::Array && !reviews->items.empty()) {
      md += "## Reviews\n\n";
      for (const Json& r : reviews->items) {
        const auto rv = [&](const char* k) {
          const auto v = values(json_get(r, k));
          return v.empty() ? std::string() : one_line(v[0]);
        };
        const std::string title = rv("reviewtitle"), who = rv("reviewer"),
                          when = rv("reviewdate");
        const long long stars = std::clamp(json_number(json_get(r, "stars")), 0LL, 5LL);
        std::string head;
        if (stars > 0) {
          for (long long k = 0; k < 5; ++k) head += k < stars ? "\xE2\x98\x85" : "\xE2\x98\x86";
          head += " ";
        }
        if (!title.empty()) head += "**" + esc(title) + "**";
        std::string by = who.empty() ? std::string() : esc(who);
        if (!when.empty()) by += (by.empty() ? "" : ", ") + esc(when.substr(0, 10));
        if (!by.empty()) head += (head.empty() ? "" : " — ") + by;
        if (!head.empty()) md += head + "\n\n";
        if (const auto b = values(json_get(r, "reviewbody")); !b.empty()) md += text_md(b[0]);
      }
    }
  }
  if (type == "collection" && !members_json.empty()) md += members_md(members_json, ref) + "\n";
  md += link("Open on archive.org", "external:" + ia_web_url(ref)) + "\n";
  return md;
}

void ia_insert_description(Document& doc, std::string_view metadata_json, const IaRef& ref) {
  const auto reply = json_parse(metadata_json);
  const Json* meta = reply ? json_get(*reply, "metadata") : nullptr;
  if (!meta || meta->type != Json::Type::Object) return;
  const auto parts = values(json_get(*meta, "description"));
  if (parts.empty()) return;

  // Nothing before the slot can be a paragraph of exactly this text: there
  // is only the title and the infobox with the cover and property list.
  NodeId slot = INVALID_NODE;
  for (const Node& n : doc.nodes)
    if (n.kind == NodeKind::Paragraph && n.spans.size() == 1 &&
        n.spans[0].text == kDescriptionSlot) {
      slot = n.id;
      break;
    }
  if (slot == INVALID_NODE) return;
  const NodeId parent = doc.get(slot).parent;

  HtmlOptions opt;
  opt.base_url = ia_web_url(ref);
  opt.images = true;
  const size_t first_new = doc.nodes.size();
  const size_t before = doc.get(parent).children.size();
  for (const std::string& part : parts)
    html_append_blocks(doc, parent, description_html(part), opt);
  for (size_t i = first_new; i < doc.nodes.size(); ++i)
    for (InlineSpan& s : doc.nodes[i].spans) {
      if (s.href.empty() || (s.kind != InlineKind::Link && s.kind != InlineKind::Image)) continue;
      s.href = description_href(s.href);
      if (s.href.empty() && s.kind == InlineKind::Link) s.kind = InlineKind::Text;
    }

  // The new blocks came last: move them to where the slot is.
  auto& kids = doc.get(parent).children;
  std::rotate(std::find(kids.begin(), kids.end(), slot),
              kids.begin() + static_cast<std::ptrdiff_t>(before), kids.end());
  kids.erase(std::find(kids.begin(), kids.end(), slot));
  doc.get(slot).parent = INVALID_NODE;
}

std::string ia_uploads_markdown(std::string_view members_json, const IaRef& ref) {
  std::string md = "# Uploads by " + esc(ref.uploader) + "\n\n";
  const std::string list = members_md(members_json, ref);
  md += list.empty() ? "The Internet Archive did not answer the search.\n" : list;
  md += "\n";
  md += link("Search on archive.org", "external:" + ia_web_url(ref)) + "\n";
  return md;
}

#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
namespace {
std::optional<std::string> get(const std::string& url, std::string* err) {
  static const std::string ua = user_agent("archive");
  auto r = https_get_follow(url, ua, err);
  if (!r) return std::nullopt;
  if (r->status != 200) {
    if (err) *err = http_status_error(r->status, "archive.org");
    return std::nullopt;
  }
  return std::move(r->body);
}
}  // namespace

std::optional<Document> ia_fetch(std::string_view ref, std::string* err) {
  const auto r = parse_ia_ref(ref);
  if (!r) {
    if (err) *err = "Not an Internet Archive ref: " + std::string(ref);
    return std::nullopt;
  }
  if (r->id.empty() && r->uploader.empty())
    return service_guide("docs/services/archive.md", err);
  if (!r->uploader.empty()) {
    auto members = get(ia_members_url(*r), err);
    if (!members) return std::nullopt;
    return parse_document(ia_uploads_markdown(*members, *r), "archive.md");
  }
  auto meta = get(ia_metadata_url(*r), err);
  if (!meta) return std::nullopt;
  std::string members;
  if (ia_mediatype(*meta) == "collection") {
    std::string ignored;
    if (auto m = get(ia_members_url(*r), &ignored)) members = std::move(*m);
  }
  Document doc = parse_document(ia_markdown(*meta, members, *r, &is_playable_url), "archive.md");
  ia_insert_description(doc, *meta, *r);
  return doc;
}
#endif

}  // namespace xanatoo
