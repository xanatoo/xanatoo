// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

#include <string>
#include <string_view>

#include "xanatoo/types.hpp"

namespace xanatoo {

// JATS (NISO Z39.96, the NLM journal article XML of PubMed Central,
// Europe PMC, PLOS, eLife, MDPI, …) and its relatives BITS / STS read as
// documents: a JATS article is rewritten into HTML and read by the HTML
// importer. Read-only, like every foreign format. docs/dev/CONTENT.md "JATS articles".

// `.nxml` (PMC packages) or `.jats`: JATS by name alone.
bool path_uses_jats(std::string_view path);
// An XML body whose root element is a JATS <article> (with <front> or a
// JATS / NLM DOCTYPE), whatever its name or Content-Type says.
bool looks_like_jats(std::string_view body);

// The article as an HTML page: title, authors, affiliations, journal line
// and abstracts from <front>, then <body>, <back> (acknowledgements,
// notes, references) and <floats-group>. Graphics and links resolve
// against `base_url` later, in the HTML importer.
std::string jats_to_html(std::string_view xml);
// jats_to_html read by parse_html_page.
Document jats_document(std::string_view xml, std::string_view base_url = {});

}  // namespace xanatoo
