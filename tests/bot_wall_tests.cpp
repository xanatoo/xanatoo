// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// Offline tests for bot-wall detection, DOI extraction, the OpenAlex reply
// and headless: refs (bot_wall.hpp). Part of xanatoo_tests (test_bot_wall is
// called from unit_tests.cpp).

#include "xanatoo/bot_wall.hpp"

#include <algorithm>
#include <cstdio>
#include <string>

namespace {
int g_passed = 0;
int g_failed = 0;
void expect(bool cond, const char* expr, const char* file, int line) {
  if (cond) {
    ++g_passed;
    return;
  }
  ++g_failed;
  std::fprintf(stderr, "FAIL %s:%d: %s\n", file, line, expr);
}
}  // namespace

#define EXPECT(c) expect(!!(c), #c, __FILE__, __LINE__)
#define EXPECT_EQ(a, b) expect((a) == (b), #a " == " #b, __FILE__, __LINE__)

void test_bot_wall(int& passed, int& failed) {
  using namespace xanatoo;

  // Vendors, by the markers their 403 answers carry.
  EXPECT_EQ(bot_wall_vendor(403, "cloudflare", "challenge", ""), "Cloudflare");
  EXPECT_EQ(bot_wall_vendor(403, "cloudflare", "",
                            "<script src=\"/cdn-cgi/challenge-platform/h/b/orchestrate\">"),
            "Cloudflare");
  EXPECT_EQ(bot_wall_vendor(403, "cloudflare", "", "<title>Just a moment...</title>"),
            "Cloudflare");
  EXPECT_EQ(bot_wall_vendor(403, "DataDome", "", ""), "DataDome");
  EXPECT_EQ(bot_wall_vendor(401, "CloudFront", "",
                            "<script src=\"https://ct.captcha-delivery.com/c.js\">"),
            "DataDome");
  EXPECT_EQ(bot_wall_vendor(403, "CloudFront", "",
                            "<div id=\"px-captcha\"></div><script>window._pxAppId='PX1'"),
            "PerimeterX");
  EXPECT_EQ(bot_wall_vendor(403, "", "", "Incapsula incident ID: 123"), "Imperva");
  EXPECT_EQ(bot_wall_vendor(403, "AkamaiGHost", "",
                            "<H1>Access Denied</H1> Reference #18.1 errors.edgesuite.net"),
            "Akamai");
  // Not a wall: a plain 403, a 404, a good answer that mentions captchas.
  EXPECT(bot_wall_vendor(403, "nginx", "", "<h1>403 Forbidden</h1>").empty());
  EXPECT(bot_wall_vendor(404, "cloudflare", "", "<title>Not found</title>").empty());
  EXPECT(bot_wall_vendor(200, "", "", "how px-captcha works").empty());
  EXPECT(bot_wall_vendor(403, "AkamaiGHost", "", "<h1>Forbidden</h1>").empty());

  // DOIs in publisher URLs.
  EXPECT_EQ(doi_in_url("https://www.tandfonline.com/doi/full/10.1080/09515089.2020.1755939"),
            "10.1080/09515089.2020.1755939");
  EXPECT_EQ(doi_in_url("https://onlinelibrary.wiley.com/doi/abs/10.1111/phc3.12345?af=R"),
            "10.1111/phc3.12345");
  EXPECT_EQ(doi_in_url("https://www.science.org/doi/10.1126/science.abc1234#sec-1"),
            "10.1126/science.abc1234");
  EXPECT_EQ(doi_in_url("https://doi.org/10.1038/s41586-021-03819-2"),
            "10.1038/s41586-021-03819-2");
  EXPECT_EQ(doi_in_url("https://link.springer.com/article/10.1007/s11023-020-09548-1/"),
            "10.1007/s11023-020-09548-1");
  EXPECT_EQ(doi_in_url("https://example.org/doi/10.1000%2Fxyz"), "10.1000/xyz");
  EXPECT(doi_in_url("https://www.sciencedirect.com/science/article/pii/S0004370221000862")
             .empty());
  EXPECT(doi_in_url("https://example.org/v/10.1/x").empty());     // too short a prefix
  EXPECT(doi_in_url("https://example.org/doi/10.1234/").empty());  // no suffix
  EXPECT(doi_in_url("doi:10.1234/abc").empty());                   // not a URL

  EXPECT_EQ(openalex_work_url("10.1038/s41586-021-03819-2"),
            "https://api.openalex.org/works/doi:10.1038/s41586-021-03819-2"
            "?select=open_access,best_oa_location,locations");
  EXPECT_EQ(openalex_work_url("10.1000/a?b#c"),
            "https://api.openalex.org/works/doi:10.1000/a%3Fb%23c"
            "?select=open_access,best_oa_location,locations");

  // OpenAlex replies: an open copy off the blocked site wins.
  const std::string reply = R"({
    "open_access": {"is_oa": true, "oa_url": "https://www.tandfonline.com/doi/pdf/10.1/x"},
    "best_oa_location": {"is_oa": true, "landing_page_url": "https://doi.org/10.1/x",
                         "pdf_url": "https://www.tandfonline.com/doi/pdf/10.1/x"},
    "locations": [
      {"is_oa": false, "landing_page_url": "https://elsewhere.example/closed"},
      {"is_oa": true, "landing_page_url": "https://philpapers.org/rec/X",
       "pdf_url": null},
      {"is_oa": true, "pdf_url": "https://arxiv.org/pdf/2001.00001"}
    ]})";
  EXPECT_EQ(openalex_open_copy(reply, "www.tandfonline.com"), "https://philpapers.org/rec/X");
  EXPECT_EQ(openalex_open_copy(reply, "philpapers.org"),
            "https://www.tandfonline.com/doi/pdf/10.1/x");  // best location, off host
  // Only on the blocked site: still worth a try.
  EXPECT_EQ(openalex_open_copy(R"({"open_access": {"oa_url": "https://pub.example/x.pdf"},
                                    "best_oa_location": {"is_oa": true,
                                      "pdf_url": "https://pub.example/x.pdf"},
                                    "locations": []})",
                               "pub.example"),
            "https://pub.example/x.pdf");
  EXPECT(openalex_open_copy(R"({"open_access": {"is_oa": false, "oa_url": null},
                                 "best_oa_location": null, "locations": []})",
                            "pub.example")
             .empty());
  EXPECT(openalex_open_copy("not json", "x").empty());
  EXPECT(openalex_open_copy(R"j({"open_access": {"oa_url": "javascript:alert(1)"}})j", "x")
             .empty());

  // headless: refs.
  EXPECT_EQ(headless_ref("https://medium.com/p/abc#top"), "headless:https://medium.com/p/abc");
  EXPECT(headless_ref("file:///etc/passwd").empty());
  EXPECT(headless_ref("wayback:https://x.org/").empty());
  EXPECT_EQ(parse_headless_ref("headless:https://medium.com/p/abc").value_or(""),
            "https://medium.com/p/abc");
  EXPECT(!parse_headless_ref("headless:file:///etc/passwd"));
  EXPECT(!parse_headless_ref("headless:--remote-debugging-port=9222"));
  EXPECT(!parse_headless_ref("https://medium.com/"));
  EXPECT(is_headless_ref("headless:http://example.org/"));

  // The browser's command line: the URL is last, after --dump-dom.
  const auto args = headless_browser_args("/bin/chromium", "/c/headless-chromium",
                                          "https://example.org/");
  EXPECT_EQ(args.front(), "/bin/chromium");
  EXPECT_EQ(args.back(), "https://example.org/");
  EXPECT_EQ(args[args.size() - 2], "--dump-dom");
  EXPECT(std::find(args.begin(), args.end(), "--user-data-dir=/c/headless-chromium") !=
         args.end());
  EXPECT(std::find(args.begin(), args.end(), "--headless=new") != args.end());
  const auto agent = std::find_if(args.begin(), args.end(), [](const std::string& a) {
    return a.starts_with("--user-agent=");
  });
  EXPECT(agent != args.end());
  if (agent != args.end()) {
    EXPECT(agent->find("Chrome/") != std::string::npos);
    EXPECT(agent->find("HeadlessChrome") == std::string::npos);
    EXPECT(agent->find("xanatoo") == std::string::npos);
  }

  passed += g_passed;
  failed += g_failed;
}
