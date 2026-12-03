// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/pmc.hpp"

#include "xanatoo/util.hpp"

#include <algorithm>
#include <cctype>
#include <string>

namespace xanatoo {

namespace {

constexpr std::string_view kBucket = "https://pmc-oa-opendata.s3.amazonaws.com/";

bool all_digits(std::string_view s) {
  if (s.empty() || s.size() > 9) return false;
  return std::all_of(s.begin(), s.end(),
                     [](char c) { return std::isdigit(static_cast<unsigned char>(c)); });
}

// "PMC123" / "pmc123" / "123", with an optional ".N" version.
std::optional<PmcRef> parse_id(std::string_view s) {
  PmcRef r;
  if (starts_with_ci(s, "PMC")) s.remove_prefix(3);
  std::string_view num = s;
  if (auto dot = s.find('.'); dot != std::string_view::npos) {
    num = s.substr(0, dot);
    const std::string_view ver = s.substr(dot + 1);
    if (!all_digits(ver)) return std::nullopt;
    r.version = std::stoi(std::string(ver));
    if (r.version <= 0) return std::nullopt;
  }
  if (!all_digits(num)) return std::nullopt;
  r.id = "PMC" + std::string(num);
  return r;
}

// Host and path of an http(s) URL, the path without query and fragment.
bool web_path(std::string_view url, std::string& host, std::string_view& path) {
  if (starts_with_ci(url, "https://")) url.remove_prefix(8);
  else if (starts_with_ci(url, "http://")) url.remove_prefix(7);
  else return false;
  const auto slash = url.find('/');
  host = ascii_lower(url.substr(0, slash));
  path = slash == std::string_view::npos ? std::string_view{} : url.substr(slash);
  if (auto q = path.find_first_of("?#"); q != std::string_view::npos)
    path = path.substr(0, q);
  return true;
}

// The ID segment of `path` = `prefix` ID [ "/" ] [ `suffix` ]; "" otherwise.
std::string_view id_in(std::string_view path, std::string_view prefix,
                       std::string_view suffix = {}) {
  if (!starts_with(path, prefix)) return {};
  path.remove_prefix(prefix.size());
  const auto slash = path.find('/');
  const std::string_view id = path.substr(0, slash);
  std::string_view rest = slash == std::string_view::npos ? std::string_view{}
                                                          : path.substr(slash);
  if (!suffix.empty()) return rest == suffix ? id : std::string_view{};
  return rest.empty() || rest == "/" ? id : std::string_view{};
}

// A DOI: "10." registrant "/" suffix, printable ASCII without blanks.
bool plausible_doi(std::string_view s) {
  if (!starts_with(s, "10.") || s.size() > 300) return false;
  const auto slash = s.find('/');
  if (slash == std::string_view::npos || slash < 4 || slash + 1 == s.size()) return false;
  return std::all_of(s.begin(), s.end(), [](char c) {
    const auto u = static_cast<unsigned char>(c);
    return u > 0x20 && u < 0x7f && c != '"' && c != '<' && c != '>' && c != '\\';
  });
}

std::string query_escape(std::string_view s) {
  static constexpr char kHex[] = "0123456789ABCDEF";
  std::string out;
  for (char ch : s) {
    const auto c = static_cast<unsigned char>(ch);
    if (std::isalnum(c) || c == '-' || c == '.' || c == '_' || c == '~' || c == '/') {
      out += ch;
    } else {
      out += '%';
      out += kHex[c >> 4];
      out += kHex[c & 15];
    }
  }
  return out;
}

}  // namespace

std::optional<PmcRef> parse_pmc_ref(std::string_view ref) {
  trim_ascii(ref);
  if (!starts_with_ci(ref, "pmc:")) return std::nullopt;
  ref.remove_prefix(4);
  // A DOI may hold '/', '?' and '#': taken whole (the address layer has
  // already cut any //selector or #fragment).
  if (starts_with_ci(ref, "doi:") || starts_with(ref, "10.")) {
    if (starts_with_ci(ref, "doi:")) ref.remove_prefix(4);
    if (!plausible_doi(ref)) return std::nullopt;
    PmcRef r;
    r.doi = std::string(ref);
    return r;
  }
  if (starts_with_ci(ref, "pmid:")) {
    ref.remove_prefix(5);
    if (ends_with(ref, "/")) ref.remove_suffix(1);
    if (!all_digits(ref) || ref.find_first_not_of('0') == std::string_view::npos)
      return std::nullopt;
    PmcRef r;
    r.pmid = std::string(ref);
    return r;
  }
  if (auto end = ref.find_first_of("/?#"); end != std::string_view::npos)
    ref = ref.substr(0, end);
  return parse_id(ref);
}

bool is_pmc_ref(std::string_view ref) { return parse_pmc_ref(ref).has_value(); }

std::string pmc_ref_string(const PmcRef& r) {
  if (r.id.empty() && !r.pmid.empty()) return "pmc:pmid:" + r.pmid;
  if (r.id.empty() && !r.doi.empty()) return "pmc:doi:" + r.doi;
  std::string s = "pmc:" + r.id;
  if (r.version > 0) s += "." + std::to_string(r.version);
  return s;
}

std::string pmc_web_url(const PmcRef& r) {
  if (r.id.empty() && !r.pmid.empty())
    return "https://pubmed.ncbi.nlm.nih.gov/" + r.pmid + "/";
  if (r.id.empty() && !r.doi.empty()) return "https://doi.org/" + r.doi;
  return "https://pmc.ncbi.nlm.nih.gov/articles/" + r.id + "/";
}

std::string pmc_ref_from_web_url(std::string_view url) {
  std::string host;
  std::string_view path, id;
  if (!web_path(url, host, path)) return {};
  // Only the article page itself; PMC's /pdf/ and /bin/ files stay files.
  if (host == "pmc.ncbi.nlm.nih.gov")
    id = id_in(path, "/articles/");
  else if (host == "www.ncbi.nlm.nih.gov" || host == "ncbi.nlm.nih.gov")
    id = id_in(path, "/pmc/articles/");
  else if (host == "europepmc.org" || host == "www.europepmc.org") {
    id = id_in(path, "/article/PMC/");
    if (id.empty()) id = id_in(path, "/articles/");
  } else if (host == "www.ebi.ac.uk" || host == "ebi.ac.uk")
    id = id_in(path, "/europepmc/webservices/rest/", "/fullTextXML");
  if (id.empty()) return {};
  auto r = parse_id(id);
  if (!r || r->version) return {};
  return pmc_ref_string(*r);
}

std::string pmc_versions_url(const PmcRef& r) {
  return std::string(kBucket) + "?list-type=2&delimiter=/&prefix=" + r.id + ".";
}

int pmc_latest_version(std::string_view xml) {
  int best = 0;
  std::size_t at = 0;
  static constexpr std::string_view kOpen = "<Prefix>";
  while ((at = xml.find(kOpen, at)) != std::string_view::npos) {
    at += kOpen.size();
    const auto end = xml.find('<', at);
    if (end == std::string_view::npos) break;
    std::string_view p = xml.substr(at, end - at);  // "PMC123.4/"
    if (!ends_with(p, "/")) continue;
    p.remove_suffix(1);
    const auto dot = p.rfind('.');
    if (dot == std::string_view::npos || !all_digits(p.substr(dot + 1))) continue;
    best = std::max(best, std::stoi(std::string(p.substr(dot + 1))));
  }
  return best;
}

std::string pmc_idconv_url(const PmcRef& r) {
  const std::string& id = r.pmid.empty() ? r.doi : r.pmid;
  if (id.empty()) return {};
  // A generic tool name; NCBI also asks for an e-mail, which stays out.
  return "https://pmc.ncbi.nlm.nih.gov/tools/idconv/api/v1/articles/"
         "?tool=xanatoo&format=json&ids=" + query_escape(id);
}

std::string pmc_idconv_pmcid(std::string_view json) {
  static constexpr std::string_view kKey = "\"pmcid\"";
  auto at = json.find(kKey);
  if (at == std::string_view::npos) return {};
  at = json.find('"', json.find(':', at + kKey.size()));
  if (at == std::string_view::npos) return {};
  const auto end = json.find('"', at + 1);
  if (end == std::string_view::npos) return {};
  auto r = parse_id(json.substr(at + 1, end - at - 1));
  if (!r || r->version) return {};
  return r->id;
}

std::string pmc_xml_url(std::string_view id, int version) {
  const std::string v = std::string(id) + "." + std::to_string(version);
  return std::string(kBucket) + v + "/" + v + ".xml";
}

std::string europepmc_xml_url(std::string_view id) {
  return "https://www.ebi.ac.uk/europepmc/webservices/rest/" + std::string(id) +
         "/fullTextXML";
}

}  // namespace xanatoo
