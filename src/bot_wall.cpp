// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#include "xanatoo/bot_wall.hpp"

#include "xanatoo/http_url.hpp"
#include "xanatoo/json_dom.hpp"
#include "xanatoo/util.hpp"

namespace xanatoo {

namespace {

constexpr std::string_view kHeadlessPrefix = "headless:";

bool is_http(std::string_view url) {
  return starts_with_ci(url, "http://") || starts_with_ci(url, "https://");
}

// Host without a leading "www.", lower case; "" for non-http(s).
std::string bare_host(std::string_view url) {
  const auto u = parse_http_url(url);
  if (!u) return {};
  std::string h = ascii_lower(u->host);
  if (h.starts_with("www.")) h.erase(0, 4);
  return h;
}

bool is_digit(char c) { return c >= '0' && c <= '9'; }

// "10.NNNN/suffix" at the start of `s` (4–9 digit registrant, non-empty
// suffix): the DOI's length, else 0.
size_t doi_length(std::string_view s) {
  if (!s.starts_with("10.")) return 0;
  size_t i = 3;
  while (i < s.size() && is_digit(s[i])) ++i;
  // Registrants may have sub-parts ("10.1000.10/x").
  while (i < s.size() && s[i] == '.') {
    ++i;
    while (i < s.size() && is_digit(s[i])) ++i;
  }
  const size_t digits = s.find_first_not_of("0123456789", 3);
  if (digits == std::string_view::npos || digits - 3 < 4 || digits - 3 > 9) return 0;
  if (i >= s.size() || s[i] != '/') return 0;
  const size_t end = s.find_first_of("?#", i + 1);
  const size_t len = end == std::string_view::npos ? s.size() : end;
  return len > i + 1 ? len : 0;
}

}  // namespace

std::string bot_wall_vendor(int status, std::string_view server,
                            std::string_view cf_mitigated, std::string_view body) {
  if (status < 400 && status != 202) return {};  // AWS WAF challenges with 202
  const std::string low = ascii_lower(std::string(body.substr(0, 64 * 1024)));
  const std::string srv = ascii_lower(std::string(server));
  auto has = [&](std::string_view s) { return low.find(s) != std::string::npos; };
  if (!cf_mitigated.empty() || has("/cdn-cgi/challenge-platform/") ||
      has("cf-chl") || (srv == "cloudflare" && has("<title>just a moment")))
    return "Cloudflare";
  if (srv == "datadome" || has("captcha-delivery.com")) return "DataDome";
  if (has("px-captcha") || has("_pxappid") || has("perimeterx")) return "PerimeterX";
  if (has("_incapsula_resource") || has("incapsula incident id")) return "Imperva";
  if (has("awswaf") || has("aws-waf-token")) return "AWS WAF";
  if (srv.starts_with("akamaighost") &&
      (has("errors.edgesuite.net") || has("access denied")))
    return "Akamai";
  return {};
}

std::string doi_in_url(std::string_view url) {
  if (!is_http(url)) return {};
  const auto u = parse_http_url(url);
  if (!u) return {};
  std::string path = u->target.substr(0, u->target.find_first_of("?#"));
  // Some sites escape the DOI's slash.
  for (size_t p; (p = ascii_lower(path).find("%2f")) != std::string::npos;)
    path.replace(p, 3, "/");
  for (size_t seg = 0; seg < path.size();) {
    seg = path.find('/', seg);
    if (seg == std::string::npos) break;
    ++seg;
    const std::string_view rest = std::string_view(path).substr(seg);
    if (const size_t n = doi_length(rest)) {
      std::string doi(rest.substr(0, n));
      while (doi.ends_with('/')) doi.pop_back();
      return doi;
    }
  }
  return {};
}

std::string openalex_work_url(std::string_view doi) {
  std::string out = "https://api.openalex.org/works/doi:";
  for (const char c : doi) {
    // The DOI goes in the path as is, except what would end the path.
    if (c == '?' || c == '#' || c == '%' || c == ' ' || static_cast<unsigned char>(c) < 0x20) {
      static const char* kHex = "0123456789ABCDEF";
      out += '%';
      out += kHex[(static_cast<unsigned char>(c) >> 4) & 15];
      out += kHex[static_cast<unsigned char>(c) & 15];
    } else {
      out += c;
    }
  }
  return out + "?select=open_access,best_oa_location,locations";
}

std::string openalex_open_copy(std::string_view json, std::string_view blocked_host) {
  const auto root = json_parse(json);
  if (!root || root->type != Json::Type::Object) return {};
  std::string blocked(blocked_host);
  blocked = ascii_lower(blocked);
  if (blocked.starts_with("www.")) blocked.erase(0, 4);
  auto usable = [&](const std::string& u) {
    if (!is_http(u)) return false;
    const std::string h = bare_host(u);
    return !h.empty() && h != blocked && h != "doi.org" && h != "dx.doi.org";
  };
  // PDF first, then the landing page, of one location.
  auto pick = [&](const Json* loc) -> std::string {
    if (!loc || loc->type != Json::Type::Object) return {};
    if (const Json* oa = json_get(*loc, "is_oa"); oa && oa->type == Json::Type::Bool && !oa->b)
      return {};
    for (const char* key : {"pdf_url", "landing_page_url"}) {
      const std::string u = json_string(json_get(*loc, key));
      if (usable(u)) return u;
    }
    return {};
  };
  if (std::string u = pick(json_get(*root, "best_oa_location")); !u.empty()) return u;
  if (const Json* locs = json_get(*root, "locations"); locs && locs->type == Json::Type::Array)
    for (const Json& loc : locs->items)
      if (std::string u = pick(&loc); !u.empty()) return u;
  // Only on the blocked site: its open copy may still not be walled (a PDF
  // path often is not).
  const Json* oa = json_get(*root, "open_access");
  std::string u = oa ? json_string(json_get(*oa, "oa_url")) : std::string();
  return is_http(u) ? u : std::string();
}

std::optional<std::string> parse_headless_ref(std::string_view ref) {
  if (!ref.starts_with(kHeadlessPrefix)) return std::nullopt;
  const std::string_view url = ref.substr(kHeadlessPrefix.size());
  if (!is_http(url) || !parse_http_url(url)) return std::nullopt;
  return std::string(url);
}

bool is_headless_ref(std::string_view ref) { return parse_headless_ref(ref).has_value(); }

std::string headless_ref(std::string_view url) {
  if (!is_http(url) || !parse_http_url(url)) return {};
  return std::string(kHeadlessPrefix) + std::string(url.substr(0, url.find('#')));
}

std::vector<std::string> headless_browser_args(std::string_view browser,
                                               std::string_view profile_dir,
                                               std::string_view url) {
  // Headless Chromium otherwise sends "HeadlessChrome" in the User-Agent
  // (and sites key on that token). This is the reduced agent a windowed
  // Chromium of the same generation sends; the major tracks current stable
  // Chrome (158, 2026-12). Platform matches the host so it does not disagree
  // with the rest of the browser.
#if defined(__APPLE__)
  constexpr std::string_view kAgent =
      "Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/537.36 "
      "(KHTML, like Gecko) Chrome/158.0.0.0 Safari/537.36";
#elif defined(_WIN32)
  constexpr std::string_view kAgent =
      "Mozilla/5.0 (Windows NT 10.0; Win64; x64) AppleWebKit/537.36 "
      "(KHTML, like Gecko) Chrome/158.0.0.0 Safari/537.36";
#elif defined(__aarch64__) || defined(_M_ARM64)
  constexpr std::string_view kAgent =
      "Mozilla/5.0 (X11; Linux aarch64) AppleWebKit/537.36 "
      "(KHTML, like Gecko) Chrome/158.0.0.0 Safari/537.36";
#else
  constexpr std::string_view kAgent =
      "Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 "
      "(KHTML, like Gecko) Chrome/158.0.0.0 Safari/537.36";
#endif
  return {std::string(browser),
          "--headless=new",
          "--disable-gpu",
          "--no-first-run",
          "--no-default-browser-check",
          "--disable-extensions",
          "--mute-audio",
          "--user-agent=" + std::string(kAgent),
          "--user-data-dir=" + std::string(profile_dir),
          // Let scripts (and a bot check's wait) run before the DOM is taken.
          "--virtual-time-budget=10000",
          "--dump-dom",
          std::string(url)};
}

}  // namespace xanatoo
