// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// Which service an address belongs to, and its strip (service_bar.hpp).
// Services with sections of their own describe them next to their parser:
// hn_service_bar (hackernews.cpp), forum_service_bar (forums.cpp and
// forum_*.cpp), nntp_service_bar (nntp.cpp). The others are small enough
// to live here.

#include "xanatoo/forge.hpp"

#include "xanatoo/service_bar.hpp"

#include "xanatoo/archive.hpp"
#include "xanatoo/mega.hpp"
#include "xanatoo/forums.hpp"
#include "xanatoo/hackernews.hpp"
#include "xanatoo/matrix.hpp"
#include "xanatoo/mastodon.hpp"
#include "xanatoo/federated.hpp"
#include "xanatoo/native.hpp"
#include "xanatoo/nntp.hpp"
#include "xanatoo/nostr.hpp"
#include "xanatoo/page_links.hpp"
#include "xanatoo/util.hpp"
#include "xanatoo/video_sites.hpp"
#include "xanatoo/pmc.hpp"
#include "xanatoo/wayback.hpp"
#include "xanatoo/wikipedia.hpp"
#include "xanatoo/youtube.hpp"

#include <algorithm>
#include <cmath>

namespace xanatoo {

namespace {

bool is_web(std::string_view a) {
  return starts_with_ci(a, "https://") || starts_with_ci(a, "http://");
}

// "a/b/c?q" → {"a", "b", "c"} (query and fragment dropped).
std::vector<std::string_view> path_parts(std::string_view path) {
  path = path.substr(0, path.find_first_of("?#"));
  std::vector<std::string_view> out;
  while (!path.empty()) {
    const size_t slash = path.find('/');
    if (slash != 0) out.push_back(path.substr(0, slash));
    if (slash == std::string_view::npos) break;
    path.remove_prefix(slash + 1);
  }
  return out;
}

// Languages in the Wikipedia strip. The menu sorts them by English name.
// A page in some other language adds that code.
constexpr std::string_view kWikipediaLanguages[] = {
    "ar", "bg", "ca", "cs", "da", "de", "el", "en", "eo", "es", "fa",
    "fi", "fr", "he", "hi", "hu", "id", "it", "ja", "ko", "nb", "nl",
    "nn", "pl", "pt", "ro", "ru", "simple", "sv", "th", "tr", "uk", "vi",
    "zh",
};

std::vector<ServiceLanguage> wikipedia_languages(const WikipediaRef& r) {
  std::vector<std::string> codes;
  codes.reserve(std::size(kWikipediaLanguages) + 1);
  bool have = false;
  for (const std::string_view code : kWikipediaLanguages) {
    if (code == r.lang) have = true;
    codes.emplace_back(code);
  }
  if (!have) codes.emplace_back(r.lang);
  std::sort(codes.begin(), codes.end(),
            [](const std::string& a, const std::string& b) {
              const std::string ea = ascii_lower(language_english_name(a));
              const std::string eb = ascii_lower(language_english_name(b));
              if (ea != eb) return ea < eb;
              return a < b;
            });
  std::vector<ServiceLanguage> out;
  out.reserve(codes.size());
  for (const std::string& code : codes) {
    WikipediaRef p = r;
    p.lang = code;
    out.push_back({code, wikipedia_ref_string(p), code == r.lang});
  }
  return out;
}

std::optional<ServiceBar> wikipedia_bar(const WikipediaRef& r) {
  ServiceBar bar;
  bar.id = r.lang == "en" ? "wikipedia" : "wikipedia:" + r.lang;
  bar.name = "Wikipedia";
  bar.color = 0x3366cc;
  auto page = [&](const char* title) {
    WikipediaRef p;
    p.lang = r.lang;
    p.title = title;
    return wikipedia_ref_string(p);
  };
  bar.home = page("Main_Page");
  bar.rows.push_back({"", {{"Main page", bar.home, r.title == "Main_Page"},
                           {"Current events", page("Portal:Current_events"),
                            r.title == "Portal:Current_events"}}});
  bar.languages = wikipedia_languages(r);
  return bar;
}

std::optional<ServiceBar> reddit_bar(std::string_view ref) {
  // reddit:r/NAME[/SORT]/…, reddit:user/NAME, reddit:r/NAME/comments/…
  const auto parts = path_parts(ref.substr(ref.find(':') + 1));
  ServiceBar bar;
  bar.id = "reddit";
  bar.name = "Reddit";
  bar.color = 0xff4500;
  bar.home = "reddit:r/popular/";
  std::string sub;
  std::string sort;
  bool listing = false;
  if (parts.size() >= 2 && parts[0] == "r") {
    sub = std::string(parts[1]);
    listing = parts.size() == 2 ||
              (parts.size() == 3 && parts[2] != "comments" && parts[2] != "wiki");
    if (parts.size() == 3 && listing) sort = std::string(parts[2]);
  }
  ServiceRow& row = bar.rows.emplace_back();
  row.links.push_back({"Popular", "reddit:r/popular/", listing && sub == "popular"});
  row.links.push_back({"All", "reddit:r/all/", listing && sub == "all"});
  if (!sub.empty() && sub != "popular" && sub != "all")
    row.links.push_back({"r/" + sub, "reddit:r/" + sub + "/", false});
  if (!sub.empty()) {
    static const char* const kSorts[][2] = {
        {"", "Hot"}, {"new", "New"}, {"top", "Top"}, {"rising", "Rising"}};
    for (const auto& s : kSorts)
      row.links.push_back(
          {s[1], "reddit:r/" + sub + "/" + (s[0][0] ? std::string(s[0]) + "/" : ""),
           listing && (sort == s[0] || (sort == "hot" && !s[0][0]))});
  }
  return bar;
}

std::optional<ServiceBar> lemmy_bar(std::string_view ref) {
  // lemmy:HOST/path
  std::string_view rest = ref.substr(ref.find(':') + 1);
  const size_t slash = rest.find('/');
  const std::string host(rest.substr(0, slash));
  if (host.empty()) return std::nullopt;
  const auto parts = path_parts(
      slash == std::string_view::npos ? std::string_view{} : rest.substr(slash + 1));
  ServiceBar bar;
  bar.id = "lemmy:" + host;
  bar.name = host;
  bar.color = 0x14854f;
  bar.home = "lemmy:" + host + "/";
  ServiceRow& row = bar.rows.emplace_back();
  row.links.push_back({"Front page", bar.home, parts.empty()});
  if (parts.size() >= 2 && parts[0] == "c")
    row.links.push_back({"c/" + std::string(parts[1]),
                         bar.home + "c/" + std::string(parts[1]),
                         parts.size() == 2});
  return bar;
}

std::optional<ServiceBar> youtube_bar(const YtRef& r) {
  ServiceBar bar;
  bar.id = "youtube";
  bar.name = "YouTube";
  bar.color = 0xff0000;
  if (r.kind == YtRef::Kind::Video && r.replies.empty()) {
    YtRef top = r, newest = r;
    top.page = newest.page = 1;
    top.newest = false;
    newest.newest = true;
    bar.rows.push_back({"", {{"Top comments", youtube_ref_string(top), !r.newest},
                             {"Newest comments", youtube_ref_string(newest),
                              r.newest}}});
  }
  return bar;
}

std::optional<ServiceBar> video_site_bar(const VsRef& r) {
  ServiceBar bar;
  VsRef home;
  home.site = r.site;
  home.host = r.host;
  bar.home = video_site_ref_string(home);
  bar.name = video_site_name(r.site);
  switch (r.site) {
    case VideoSite::PeerTube:
      bar.id = "peertube:" + r.host;
      if (!r.host.empty()) bar.name = r.host;
      bar.color = 0xf1680d;
      break;
    case VideoSite::Odysee: bar.id = "odysee"; bar.color = 0xe50054; break;
    case VideoSite::Dailymotion: bar.id = "dailymotion"; bar.color = 0x0066dc; break;
    case VideoSite::MediaCCC: bar.id = "mediaccc"; bar.color = 0x3a8f3a; break;
  }
  ServiceRow& row = bar.rows.emplace_back();
  row.links.push_back({"Home", bar.home, r.kind == VsRef::Kind::Home});
  if (r.site == VideoSite::MediaCCC) {
    VsRef index = home;
    index.kind = VsRef::Kind::Index;
    row.links.push_back({"Conferences", video_site_ref_string(index),
                         r.kind == VsRef::Kind::Index});
  }
  return bar;
}

// Matrix: the room directory of the page's homeserver, and the room of an
// event page.
std::optional<ServiceBar> matrix_bar(const MatrixRef& r) {
  ServiceBar bar;
  bar.id = "matrix";
  bar.name = "Matrix";
  bar.color = 0x0dbd8b;
  std::string server = r.kind == MatrixRefKind::Directory ? r.id : matrix_id_server(r.id);
  if (server.empty() && !r.via.empty()) server = matrix_server_name(r.via.front());
  if (server.empty()) server = "matrix.org";
  MatrixRef dir;
  dir.kind = MatrixRefKind::Directory;
  dir.id = server;
  bar.home = format_matrix_ref(dir);
  ServiceRow& row = bar.rows.emplace_back();
  row.links.push_back({"Rooms on " + server, bar.home,
                       r.kind == MatrixRefKind::Directory && r.query.empty()});
  if (server != "matrix.org") {
    dir.id = "matrix.org";
    row.links.push_back({"matrix.org", format_matrix_ref(dir), false});
  }
  if (r.kind != MatrixRefKind::Directory && r.kind != MatrixRefKind::User &&
      !r.event.empty()) {
    MatrixRef room = r;
    room.event.clear();
    room.from.clear();
    row.links.push_back({"Room", format_matrix_ref(room), false});
  }
  return bar;
}

// Nostr: the public sample and NIP-29 group discovery (on the page's relay
// for group pages).
std::optional<ServiceBar> nostr_bar(std::string_view ref) {
  std::string_view t = ref;
  if (starts_with_ci(t, "nostr:")) t.remove_prefix(6);
  const std::string low = ascii_lower(t);
  ServiceBar bar;
  bar.id = "nostr";
  bar.name = "Nostr";
  bar.color = 0x8e30eb;
  bar.home = "nostr:recent";
  ServiceRow& row = bar.rows.emplace_back();
  row.links.push_back({"Recent", "nostr:recent",
                       low == "recent" || low == "firehose" || low == "latest"});
  row.links.push_back({"Groups", "nostr:groups", low == "groups"});
  std::string relay;
  if (starts_with(low, "groups@")) relay = std::string(t.substr(7));
  else if (starts_with(low, "group@")) relay = std::string(t.substr(6, t.find('#') - 6));
  if (!relay.empty()) {
    const size_t sep = relay.find("://");
    const std::string host = sep == std::string::npos ? relay : relay.substr(sep + 3);
    row.links.push_back({"Groups on " + host, "nostr:groups@" + relay,
                         starts_with(low, "groups@")});
  }
  return bar;
}

// Gemini, Gopher, Spartan, Nex, Finger: one strip per host, in a colour of
// its own, so capsules are told apart at a glance.
std::optional<ServiceBar> small_net_bar(std::string_view address) {
  static constexpr const char* kSchemes[] = {"gemini://", "gopher://",
                                             "spartan://", "nex://", "finger://"};
  for (const char* scheme : kSchemes) {
    if (!starts_with_ci(address, scheme)) continue;
    std::string_view rest = address.substr(std::string_view(scheme).size());
    const std::string host = ascii_lower(rest.substr(0, rest.find_first_of("/?#")));
    if (host.empty()) return std::nullopt;
    ServiceBar bar;
    bar.id = std::string(scheme) + host;
    bar.name = host;
    bar.home = std::string(scheme) + host + "/";
    if (std::string_view(scheme) == "gopher://") bar.home += "1/";
    return bar;
  }
  return std::nullopt;
}

// The strip of a native ref or non-web address (no forms mixed).
// The Wayback Machine's strip for a snapshot or a captures list: steps
// through time, the year's and all captures, the newest copy, the live page.
ServiceBar wayback_bar(const WaybackRef& r) {
  ServiceBar bar;
  bar.id = "wayback";
  bar.name = "Wayback Machine";
  bar.color = 0xab2e33;
  bar.home = wayback_captures_ref(r.url);
  bar.snapshot_url = r.url;
  const std::string& url = r.url;
  const std::string newest = wayback_ref_string({"", url, false});
  std::vector<ServiceLink> links;
  if (r.captures) {
    if (!r.timestamp.empty()) {
      const int y = std::stoi(r.timestamp);
      const std::string prev = std::to_string(y - 1), next = std::to_string(y + 1);
      links.push_back({"\xE2\x80\xB9 " + prev, wayback_captures_ref(url, prev)});
      links.push_back({r.timestamp, "", true});
      links.push_back({next + " \xE2\x80\xBA", wayback_captures_ref(url, next)});
    }
    links.push_back({"All years", r.timestamp.empty() ? "" : bar.home,
                     r.timestamp.empty()});
    links.push_back({"Newest", newest});
  } else {
    if (!r.timestamp.empty()) {
      auto step = [&](const char* text, int months) {
        links.push_back({text, wayback_ref_string(
                                   {wayback_shift_months(r.timestamp, months), url, false})});
      };
      // As precise as the address: "2015", "2015-03", "2015-03-01 12:30".
      std::string label = wayback_timestamp_label(r.timestamp);
      const size_t n = r.timestamp.size();
      label = label.substr(0, n <= 4 ? 4 : n <= 6 ? 7 : n <= 8 ? 10 : 16);
      step("\xC2\xAB Year", -12);
      step("\xE2\x80\xB9 Month", -1);
      links.push_back({label, "", true});
      step("Month \xE2\x80\xBA", 1);
      step("Year \xC2\xBB", 12);
      const std::string year = r.timestamp.substr(0, 4);
      links.push_back({"All of " + year, wayback_captures_ref(url, year)});
    }
    links.push_back({"All years", bar.home});
    links.push_back({"Newest", r.timestamp.empty() ? "" : newest, r.timestamp.empty()});
  }
  links.push_back({"Live page", url});
  bar.rows.push_back({"", std::move(links)});
  return bar;
}

std::optional<ServiceBar> ref_bar(std::string_view a) {
  if (is_forge_ref(a)) return forge_service_bar(a);
  if (is_hn_ref(a)) return hn_service_bar(web_url_for(a));
  if (auto r = parse_forum_ref(a)) return forum_service_bar(*r);
  if (auto r = parse_nntp_url(a)) return nntp_service_bar(*r);
  if (auto r = parse_wikipedia_ref(a)) return wikipedia_bar(*r);
  if (is_reddit_ref(a)) return reddit_bar(a);
  if (is_lemmy_ref(a)) return lemmy_bar(a);
  if (auto r = parse_mastodon_ref(a)) {
    const bool profile = r->status.empty();
    r->status.clear();
    ServiceBar bar;
    bar.id = "mastodon:" + r->instance;
    bar.name = r->instance;
    bar.color = 0x6364ff;
    bar.home = mastodon_ref_string(*r);
    const std::string label = r->explore ? "Explore" :
        (r->tag.empty() ? "@" + r->account : "#" + r->tag);
    bar.rows.emplace_back().links.push_back({label, bar.home, profile});
    return bar;
  }
  if (auto r = parse_federated_ref(a)) {
    const bool threads = r->kind != FederatedRef::Kind::ActivityPub;
    ServiceBar bar;
    bar.id = threads ? "threads:" : "activitypub:";
    bar.name = threads ? "Threads" : "ActivityPub";
    bar.home = threads ? "datadir:docs/services/threads.md"
                       : "datadir:docs/services/activitypub.md";
    return bar;
  }
  if (auto r = parse_matrix_ref(a)) return matrix_bar(*r);
  // Bare npub1… / note1… open Nostr views too; a bare 64-hex string is
  // too ambiguous to claim.
  if (is_nostr_ref(a) && (starts_with_ci(a, "nostr:") || a.size() != 64))
    return nostr_bar(a);
  if (auto r = parse_youtube_ref(a)) return youtube_bar(*r);
  if (auto r = parse_video_site_ref(a)) return video_site_bar(*r);
  if (parse_ia_ref(a)) {
    ServiceBar bar;
    bar.id = "ia";
    bar.name = "Internet Archive";
    bar.home = "ia:";
    bar.color = 0x3b6ea5;
    return bar;
  }
  if (parse_pmc_ref(a)) {
    ServiceBar bar;
    bar.id = "pmc";
    bar.name = "PubMed Central";
    bar.color = 0x20558a;
    return bar;
  }
  if (auto r = parse_mega_ref(a)) {
    ServiceBar bar;
    bar.id = "mega";
    bar.name = "MEGA";
    bar.color = 0xd9272e;
    return bar;
  }
  if (auto r = parse_wayback_ref(a)) return wayback_bar(*r);
  return small_net_bar(a);
}

}  // namespace

std::optional<ServiceBar> service_bar(std::string_view address) {
  trim_ascii(address);
  if (address.empty()) return std::nullopt;
  // A search:archive: address carries its own strip (Sort / Type / In).
  // Returned before keep_form so those search: links stay search: links.
  // An item page (ia:ID) keeps the plain strip from ref_bar.
  if (auto search = archive_search_bar(address)) return search;
  std::optional<ServiceBar> bar;
  const bool web = is_web(address);
  if (auto snap = wayback_ref_from_snapshot_url(address)) {
    // A loaded snapshot's address is its web.archive.org URL; its links are
    // wayback: refs in either form.
    bar = wayback_bar(*snap);
    return bar;
  }
  if (web) {
    // The web page of a service ("https://news.ycombinator.com/newest",
    // "https://en.wikipedia.org/wiki/X") has its native form's strip.
    const std::string ref = native_url_for(address);
    if (ref.empty()) return std::nullopt;
    bar = ref_bar(ref);
  } else {
    bar = ref_bar(address);
  }
  if (!bar) return std::nullopt;
  // Links keep the form of the page: web pages lead to web pages, native
  // views to native views.
  auto keep_form = [&](std::string& ref) {
    if (ref.empty()) return;
    if (web) {
      if (!is_web(ref))
        if (std::string url = web_url_for(ref); !url.empty()) ref = std::move(url);
    } else if (is_web(ref)) {
      if (std::string native = native_url_for(ref); !native.empty())
        ref = std::move(native);
    }
  };
  if (bar->id != "wayback") {
    keep_form(bar->home);
    for (ServiceRow& row : bar->rows)
      for (ServiceLink& l : row.links) keep_form(l.ref);
    for (ServiceLanguage& l : bar->languages) keep_form(l.ref);
  }
  if (!bar->color) bar->color = service_color_for(bar->id);
  return bar;
}

std::vector<ServiceRow> service_navigation(std::string_view address) {
  const auto r = parse_wikipedia_ref(address);
  if (!r) return {};

  const std::string host = "https://" + r->lang + ".wikipedia.org";
  const bool english = r->lang == "en";
  return {{english ? "Wikipedia" : "Wikipedia (" + r->lang + ")",
           {{"Main page", english ? "wikipedia:Main_Page" : host + "/"},
            {"Random article", host + "/wiki/Special:Random"},
            {"Recent changes", host + "/wiki/Special:RecentChanges"}}}};
}

uint32_t service_color_for(std::string_view id) {
  // FNV-1a → hue; fixed saturation and value keep text on the tint legible.
  uint32_t h = 2166136261u;
  for (unsigned char c : id) h = (h ^ c) * 16777619u;
  const float hue = static_cast<float>(h % 360u) / 60.f;
  const float v = 0.62f, s = 0.70f;
  const float c = v * s;
  const float x = c * (1.f - std::abs(std::fmod(hue, 2.f) - 1.f));
  float r = 0, g = 0, b = 0;
  switch (static_cast<int>(hue)) {
    case 0: r = c; g = x; break;
    case 1: r = x; g = c; break;
    case 2: g = c; b = x; break;
    case 3: g = x; b = c; break;
    case 4: r = x; b = c; break;
    default: r = c; b = x; break;
  }
  const float m = v - c;
  auto byte = [&](float f) { return static_cast<uint32_t>(std::lround((f + m) * 255.f)); };
  return byte(r) << 16 | byte(g) << 8 | byte(b);
}

}  // namespace xanatoo
