// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

// Read-only Internet Archive pages (archive.org needs JavaScript, so its own
// pages cannot be shown). Public JSON APIs only; no account, no posting.
// See docs/ARCHIVE.md.
//
//   ia:                    the guide (docs/services/archive.md), address unchanged
//   ia:ID                  item (book, video, audio, …): details, description,
//                          files to download; a collection lists its members
//   ia:ID?page=N           page N of a collection's members
//
// The pure parts (ref parsing, JSON → Markdown) are tested offline in
// tests/archive_tests.cpp; only ia_fetch touches the network.

#include "xanatoo/service_bar.hpp"
#include "xanatoo/types.hpp"

#include <optional>
#include <string>
#include <string_view>

namespace xanatoo {

// "ia:ID" (item or collection) or "ia:uploader:ADDRESS" (everything one
// account uploaded; `id` is empty then), both with an optional "?page=N".
struct IaRef {
  std::string id;        // item identifier
  int page = 1;          // member page of a collection / the uploads
  std::string uploader{};  // the uploader's address (an e-mail address)
};

std::optional<IaRef> parse_ia_ref(std::string_view ref);
bool is_ia_ref(std::string_view ref);
std::string ia_ref_string(const IaRef& r);
// https://archive.org/details/ID
std::string ia_web_url(const IaRef& r);
// archive.org/details/ID (or /download/ID, /stream/ID, /embed/ID) → "ia:ID";
// "" for anything else (search, account and wayback pages stay web pages).
std::string ia_ref_from_web_url(std::string_view url);

constexpr int kIaPageRows = 50;

// Items listed per member page: the advancedsearch URL for a collection's
// members, or an uploader's items. Those lists stay in download order.
std::string ia_members_url(const IaRef& r);

// Options on a search:archive: address, after the encoded words:
//   search:archive:Heavy+Metal?sort=downloads&type=texts&field=title
// An empty string is the default: relevance, every media type, any field.
// Relevance is archive.org's own ranking (title matches first).
struct ArchiveSearchOpts {
  std::string sort;   // downloads, week, added, published, title, creator
  std::string type;   // texts, movies, audio, software, image, etree, …
  std::string field;  // title, creator, subject, description
};

struct ArchiveSearch {
  std::string query;  // the words, decoded, options removed
  ArchiveSearchOpts opts;
};

// `raw_query` is the encoded query of the address, options included.
ArchiveSearch parse_archive_search(std::string_view raw_query);
// Address for these words and options. Empty when the words are blank.
std::string archive_search_ref(std::string_view query, const ArchiveSearchOpts& opts);
// The page_production URL the search engine fetches.
std::string archive_search_url(const ArchiveSearch& search);
// Clause after the result count: "the best matches first, texts only".
std::string archive_search_note(std::string_view fetch_url);
// Strip for a search:archive: address, with the current options marked.
// nullopt for any other address (an item page keeps the plain strip).
std::optional<ServiceBar> archive_search_bar(std::string_view address);
std::string ia_metadata_url(const IaRef& r);

// "texts" / "movies" / "audio" / "collection" … of a /metadata reply; "" when
// the reply is empty (unknown or hidden item).
std::string ia_mediatype(std::string_view metadata_json);

// Markdown of a /metadata/ID reply. `members_json` is the advancedsearch
// reply for a collection's members (may be empty). Pure; an empty or
// malformed reply gives a short "not found" page. `playable` (a file name
// the Media panel takes in this build, is_playable_url) picks the "Play"
// link of movies and audio; none without it. The description is only a
// placeholder paragraph: ia_insert_description fills it in.
std::string ia_markdown(std::string_view metadata_json,
                        std::string_view members_json, const IaRef& ref,
                        bool (*playable)(std::string_view) = nullptr);

// Replaces the placeholder paragraph of `doc` (the parsed ia_markdown of the
// same reply) by the item's description, which is HTML. Links to archive.org
// searches become search:archive: refs. Pure.
void ia_insert_description(Document& doc, std::string_view metadata_json,
                           const IaRef& ref);

// Markdown of an uploader's items (`ref.uploader` set): the advancedsearch
// reply for ia_members_url(ref). Pure.
std::string ia_uploads_markdown(std::string_view members_json, const IaRef& ref);

#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
std::optional<Document> ia_fetch(std::string_view ref, std::string* err = nullptr);
#endif

}  // namespace xanatoo
