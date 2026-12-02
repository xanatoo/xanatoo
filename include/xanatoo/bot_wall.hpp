// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

// Bot walls: a 403 / 429 / 503 page sent by a bot-protection service
// (Cloudflare, DataDome, PerimeterX, …) instead of the page asked for.
// See docs/BOT_WALLS.md.
//
// When one answers, the error page offers ways around it:
//   - an open-access copy of a paper found by its DOI (OpenAlex),
//   - the Wayback Machine,
//   - headless:URL — the page as a local headless Chromium renders it,
//   - the system browser (external:URL).
//
// The functions up to the fetch section are pure (tests/bot_wall_tests.cpp).

#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace xanatoo {

// The bot-protection service that answered instead of the page: "Cloudflare",
// "DataDome", "PerimeterX", "Akamai", "Imperva", "AWS WAF"; "" when the answer
// is no recognised bot wall (or no error at all). `body` is the page text.
std::string bot_wall_vendor(int status, std::string_view server,
                            std::string_view cf_mitigated, std::string_view body);

// The DOI in a publisher or doi.org URL ("10.1080/0951…"), "" if none:
// any path segment that starts a DOI (/doi/10.…, /doi/abs/10.…, /article/10.…).
std::string doi_in_url(std::string_view url);

// OpenAlex's record of a work, open-access locations only.
std::string openalex_work_url(std::string_view doi);
// From that reply: the best open-access copy that is not on `blocked_host`
// (nor doi.org, which leads back there); failing that, any open copy;
// "" when there is none. PDF links win over landing pages.
std::string openalex_open_copy(std::string_view json, std::string_view blocked_host);

// headless:https://example.com/page — the page as a headless browser renders it.
std::optional<std::string> parse_headless_ref(std::string_view ref);
bool is_headless_ref(std::string_view ref);
std::string headless_ref(std::string_view url);  // "" for non-http(s) URLs

// Command line that prints the page's DOM after its scripts ran. The agent is
// a normal Chrome one (`--user-agent`), because headless mode's
// "HeadlessChrome" token is what many bot checks refuse on.
std::vector<std::string> headless_browser_args(std::string_view browser,
                                               std::string_view profile_dir,
                                               std::string_view url);

// --- fetch (src/bot_wall_fetch.cpp; network / processes) -----------------

// Asks OpenAlex for an open-access copy of `doi`; "" when none or offline.
std::string open_access_lookup(std::string_view doi, std::string_view blocked_host);

// A Chromium-family browser on PATH ("" = none, or no headless support in
// this build: Linux / macOS desktop only).
std::string find_headless_browser();

// Runs that browser on `url` (http(s) only) and returns the rendered HTML.
// One run at a time (they share a profile under cache_dir()); stops on
// Stop / tab close (transfer_cancelled) and after a minute.
std::optional<std::string> headless_fetch(std::string_view url, std::string* err);

}  // namespace xanatoo
