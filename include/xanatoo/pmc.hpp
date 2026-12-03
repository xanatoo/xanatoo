// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

// PubMed Central articles as `pmc:` refs, read from the PMC Open Access
// bucket on AWS (public, no account): the JATS XML and the figures of one
// article version sit side by side under `PMCID.VERSION/`, so the article's
// relative graphics resolve. Articles outside the Open Access set fall back
// to Europe PMC's full-text XML (without images). docs/dev/SERVICES.md "PMC".
//
//   pmc:PMC3257301       latest version
//   pmc:PMC3257301.2     that version
//
// Pure (tests/jats_tests.cpp); app_fetch.cpp fetches the URLs through
// web_fetch, which reads JATS by content.

#include <optional>
#include <string>
#include <string_view>

namespace xanatoo {

struct PmcRef {
  std::string id;   // "PMC3257301"
  int version = 0;  // 0: the latest
};

// "pmc:PMC123", "pmc:123", "pmc:pmc123.2" (any case).
std::optional<PmcRef> parse_pmc_ref(std::string_view ref);
bool is_pmc_ref(std::string_view ref);
std::string pmc_ref_string(const PmcRef& r);
// https://pmc.ncbi.nlm.nih.gov/articles/PMC123/
std::string pmc_web_url(const PmcRef& r);
// PMC and Europe PMC article pages and Europe PMC's fullTextXML → "pmc:PMC…";
// "" for anything else.
std::string pmc_ref_from_web_url(std::string_view url);

// S3 listing of the article's versions; the highest version in its reply
// (0 when the article is not in the bucket).
std::string pmc_versions_url(const PmcRef& r);
int pmc_latest_version(std::string_view list_xml);
// The JATS XML of one version (images live next to it).
std::string pmc_xml_url(std::string_view id, int version);
// Europe PMC's full text (no images), for articles outside the bucket.
std::string europepmc_xml_url(std::string_view id);

}  // namespace xanatoo
