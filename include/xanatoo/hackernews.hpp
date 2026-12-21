// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

#include "xanatoo/service_bar.hpp"
#include "xanatoo/types.hpp"

#include <functional>
#include <optional>
#include <string>
#include <string_view>

namespace xanatoo {

// Hacker News pages that open in-app, e.g.:
//   https://news.ycombinator.com/            (front page, also /news)
//   https://news.ycombinator.com/newest      (/best, /ask, /show; ?p=2)
//   https://news.ycombinator.com/item?id=1   (story + comment tree)
//   https://news.ycombinator.com/user?id=pg  (also /submitted, /threads)
bool is_hn_url(std::string_view s);
// The service strip of a Hacker News address (service_bar.hpp).
std::optional<ServiceBar> hn_service_bar(std::string_view url);

// Map HN comment HTML (<p>, <a>, <i>, <pre><code>, "> quote" paragraphs)
// to Paragraph / BlockQuote / CodeBlock children of `parent`.
void hn_append_html(Document& doc, NodeId parent, std::string_view html);

// Supply JSON responses directly for offline use and tests.
using HnGet = std::function<std::optional<std::string>(const std::string& url,
                                                       std::string* err)>;
std::optional<Document> hn_load(std::string_view url, const HnGet& get,
                                std::string* err = nullptr);

#if defined(XANATOO_HN) && XANATOO_HN
// Listings: Firebase story ids (ranked) + one Algolia search for the
// metadata. Items: the whole comment tree in one Algolia request.
// Builds a read-only Document: ranked lists use Thread + Article entries;
// item pages use Thread + Message for comments.
std::optional<Document> hn_fetch(std::string_view url,
                                 std::string* err = nullptr);
#endif

}  // namespace xanatoo
