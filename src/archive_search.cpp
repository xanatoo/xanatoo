// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// search:archive: addresses (sort, type, field). Separate from archive.cpp
// so a binary that links search.cpp (search_plan calls these) does not also
// link the item renderer.

#include "xanatoo/archive.hpp"

#include "xanatoo/search.hpp"
#include "xanatoo/util.hpp"

#include <cctype>
#include <cstdlib>
#include <iterator>
#include <string>

namespace xanatoo {

namespace {

// Same encoding as the item URLs in archive.cpp: unreserved plus '/'.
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

}  // namespace xanatoo
