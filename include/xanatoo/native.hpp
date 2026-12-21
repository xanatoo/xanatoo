// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

#include "xanatoo/types.hpp"

#include <string>
#include <string_view>

namespace xanatoo {

// Service refs name a page in its native (Thread + Message / article) view;
// the plain https:// URL of the same page is its web page. Followed links and
// typed addresses open in the native form (app: prefer_native_view).
//   hn:                      front page        (hn:newest, hn:ask, hn:?p=2)
//   hn:item?id=123           story + comments
//   reddit:r/linux           subreddit         (reddit: = front page)
//   reddit:r/linux/comments/abc/title/
//   lemmy:lemmy.world/c/technology
//   lemmy:lemmy.world/post/123
// The part after the prefix mirrors the web URL's path (Lemmy: host/path).
bool is_hn_ref(std::string_view s);
bool is_reddit_ref(std::string_view s);
bool is_lemmy_ref(std::string_view s);
// youtube:@handle, youtube:watch?v=ID, … (youtube.hpp).
bool is_youtube_ref(std::string_view s);

// Web URL → ref ("" when the URL is not a page of that service).
std::string hn_ref_from_url(std::string_view url);
std::string reddit_ref_from_url(std::string_view url);
std::string lemmy_ref_from_url(std::string_view url);

// Ref (hn: / reddit: / lemmy: / wikipedia:) → https web URL, "" otherwise.
std::string web_url_for(std::string_view ref);

// The http(s) address a browser opens for a page with another address:
// web_url_for plus feed:, wayback: (the snapshot) and sitemap: (the site's
// front page). "" for http(s) pages themselves and pages not on the web.
std::string page_web_url(std::string_view page);

// Native form of a web page URL ("" when there is none).
std::string native_url_for(std::string_view url);
// The native form a followed link or typed web address opens as, unless
// native views are off (ViewSettings::native_views): native_url_for, but
// Lemmy paths only on instances in the Lemmy directory.
// An explicit rel=external link keeps the web form.
std::string preferred_native_url(std::string_view url, std::string_view rel = {});

// The other view of the same page: web URL → native ref, ref → web URL.
// "" when the page has only one form.
std::string alternate_view_url(std::string_view url);

// A scheme typed with nothing after it (`twitter:`, `gemini://`, `news:`).
// Schemes whose empty form already loads (`hn:`, `reddit:`, `github:`,
// `gitlab:`, `ia:`, …) return "". `github:`, `gitlab:` and `ia:` show
// their guide through `service_guide` without changing the address.
// The others open a live home (trending, front page, recent notes) or
// the bundled guide for that service.
std::string bare_service_address(std::string_view address);

// The installed Markdown guide (`docs/services/github.md`, …) as a document.
// Relative links stay inside the installed pages. The address that showed
// the guide is unchanged, so its service strip stays.
std::optional<Document> service_guide(std::string_view relative,
                                      std::string* err = nullptr);

// One level up the page hierarchy, "" at the top or when there is none:
//   /a/b/c.md → /a/b/ → /a/ → /      (absolute local paths, dirs end in '/')
//   https://h/a/b?q#f → https://h/a/ → https://h/   (also gemini:// etc.)
//   reddit:r/x/comments/id/t/ → reddit:r/x/ → reddit:
//   hn:item?id=1 → hn:          lemmy:h/c/x, lemmy:h/post/1 → https://h/
// Other refs (wikipedia:, nostr:, feed:, …) have no parent.
std::string up_url(std::string_view url);

// In a fetched native view, turn links to other pages of the same service
// (by the ref's prefix: "hn:" / "reddit:") into refs so they stay native.
// Lemmy views get refs from lemmy.cpp directly.
void native_rewrite_links(Document& doc, std::string_view ref);

}  // namespace xanatoo
