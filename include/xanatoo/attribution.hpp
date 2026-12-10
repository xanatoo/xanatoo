// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

// Authors and dates of compositions (docs/AUTHORS.md). Pure functions over
// the document: no SDL, no network.
//
// Markup: <metadata> children of a composition hold <author> / <published>
// / <updated> fields, which are ordinary inline spans with the rel tokens
// kRelAuthor / kRelPublished / kRelUpdated (an author with a ref is a Link
// whose href is the ref; a name-only author is Text). A Message's header
// (src = name, spans[0].href = ref, spans[1].datetime) counts as its own
// byline.

#include "xanatoo/quote_links.hpp"
#include "xanatoo/types.hpp"

#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace xanatoo {

inline constexpr std::string_view kRelAuthor = "author";
inline constexpr std::string_view kRelPublished = "published";
inline constexpr std::string_view kRelUpdated = "updated";

// An account or person: `ref` is the canonical profile address (may be
// empty for a name-only author), `name` the label shown when it was written.
struct Agent {
  std::string ref, name;
  bool operator==(const Agent&) const = default;
};

struct Attribution {
  std::vector<Agent> authors;   // in byline order; [0] is the primary author
  std::string published;        // ISO 8601 as stored, any precision
  std::string updated;
  NodeId source = INVALID_NODE;       // node whose byline named the authors
  NodeId date_source = INVALID_NODE;  // node whose byline gave the dates
  bool quoted = false;  // reached a quotation (BlockQuote) on the way up
  bool known() const { return !authors.empty(); }
};

// The span is an <author> / <published> / <updated> field.
bool is_author_span(const InlineSpan& s);
bool is_date_field_span(const InlineSpan& s);

// A span that is a byline field: an author or date, a metadata text span
// with a type (rel="score"), or a link. Plain text is not a field.
bool is_metadata_field(const InlineSpan& s);

// A Metadata node that holds only fields (whitespace between them aside):
// the layout writes its byline glue. Anything else is prose, shown as
// written. An empty Metadata is not a record.
bool metadata_is_record(const Node& metadata);

// The glue a record shows before each span (one entry per span of
// `metadata`): "by " / " by " before the first of a run of authors, ", "
// between authors, " · " before other fields, "" for the first field.
// Whitespace spans between fields are not shown (`shown[i]` false). Empty
// vectors when `metadata` is not a record. Layout, speech and text exports
// all write the same glue.
struct RecordGlue {
  std::vector<std::string_view> before;
  std::vector<bool> shown;
};
RecordGlue record_glue(const Node& metadata);

// A record's text as shown ("312 points by mort96 · 2026-11-30"); other
// nodes: their spans' text.
std::string record_text(const Node& metadata);

// Name strings services use for missing accounts ("[deleted]", …): not an
// agent when there is no ref either.
bool is_placeholder_author(std::string_view name);

// What `node` itself states: its own Metadata children (and for a Message
// its header, for the Document also DocumentMeta::author). source /
// date_source are `node` when it states authors / dates.
Attribution own_attribution(const Document& doc, NodeId node);

// The effective attribution: walk from `node` to the root. Authors come
// from the first node that names any; Article, Message and BlockQuote are
// boundaries (no outer author passes them; a BlockQuote also sets quoted).
// Dates come from the first node on the walk that states one, never from
// beyond the author source. A same-document Transclude node resolves at its
// target (the source passage keeps its provenance). An include of another
// file (`other.md#anchor`, `other.md`) resolves in that file through
// `load` (the path as written; nullptr when it cannot be read) at the
// anchor or the file's root; source / date_source are then the Transclude
// node. Without `load`, or when the file is missing, it is unknown — never
// the including document's author.
using IncludeLoader = std::function<const Document*(const std::string& path)>;
Attribution attribution_of(const Document& doc, NodeId node,
                           const IncludeLoader& load = {});

// attribution_of for a position, with the thread's quote links
// (find_quote_links): text inside a linked quote is by the quoted
// message's author (quoted = true); a quote whose origin is outside the
// thread (via_quote) is by nobody known (quoted = true).
Attribution attribution_at(const Document& doc, const Caret& at,
                           const std::vector<QuoteLink>& links,
                           const IncludeLoader& load = {});
// The same with the links' document order (quote_order_of), for callers
// that ask about many positions.
Attribution attribution_at(const Document& doc, const TextOrder& order,
                           const Caret& at, const std::vector<QuoteLink>& links,
                           const IncludeLoader& load = {});

// Who is speaking at `node` when it is an unattributed quotation: the
// attribution around the quote (the BlockQuote's parent, repeated for
// nested ones). Otherwise `by` unchanged. Text to speech keeps the quoting
// author's voice this way; author menus keep using `by`.
Attribution speaker_attribution(const Document& doc, NodeId node, Attribution by);

// Canonical form of an author ref, per service: Hacker News https profile
// → hn:user?id=NAME, Nostr hex / npub / nprofile → nostr:npub1…, Reddit
// profile URLs → https://www.reddit.com/user/lower-case, mailto: with a
// lower-case domain. Other refs are returned unchanged (no generic URL
// normalization).
std::string canonical_agent_ref(std::string_view ref);

// Identity key for grouping (voices, "all by author"): the canonical ref,
// or "name:" + name for a name-only agent (scoped by the caller to one
// document; never merged across documents).
std::string agent_key(const Agent& a);

// Nodes that name the agent with key `key` (agent_key) in their own
// byline (own_attribution), in document order: the passages "by" them.
std::vector<NodeId> nodes_by_agent(const Document& doc, const std::string& key);

// Text nodes the agent wrote (attribution_of names them; quotations and
// other scope boundaries without their own byline are not theirs), in
// document order: what "Highlight by Author" washes. Includes are not
// followed.
std::vector<NodeId> text_nodes_by_agent(const Document& doc, const std::string& key);

// "Name <user@host>" (mail From:) → name and "mailto:user@host"; other
// strings → the whole string as the name.
Agent agent_from_mail_name(std::string_view from);

// Where "Send Message…" hands the agent off: the ref itself for mailto:
// (the system mail client), https://matrix.to/#/@user:server for a Matrix
// user (opens a DM in the user's Matrix client); "" when the service has
// no direct message xanatoo can start (Nostr NIP-17 is not done yet).
std::string agent_message_url(const Agent& a);

}  // namespace xanatoo
