// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/attribution.hpp"

#include "xanatoo/editor.hpp"
#include "xanatoo/matrix.hpp"
#include "xanatoo/nostr.hpp"
#include "xanatoo/util.hpp"

#include <cctype>

namespace xanatoo {

namespace {

bool whitespace_only(std::string_view s) {
  for (char c : s)
    if (c != ' ' && c != '\t' && c != '\n' && c != '\r') return false;
  return true;
}

// The Message header's fields: [0] author link, [1] date link; spans with
// role=metadata and text are extra fields (layout.cpp, types.hpp).
bool message_header_field(const InlineSpan& s) {
  return s.role == InlineRole::Metadata && !s.text.empty();
}

void add_agent(Attribution& out, Agent a) {
  a.ref = canonical_agent_ref(a.ref);
  if (a.ref.empty() && is_placeholder_author(a.name)) return;
  if (a.ref.empty() && a.name.empty()) return;
  for (const Agent& b : out.authors)
    if (agent_key(b) == agent_key(a)) return;
  out.authors.push_back(std::move(a));
}

void read_byline(const Node& meta, Attribution& out) {
  for (const InlineSpan& s : meta.spans) {
    if (is_author_span(s)) {
      std::string_view name = s.text;
      trim_ascii(name);
      add_agent(out, {s.kind == InlineKind::Link ? s.href : std::string(),
                      std::string(name)});
    } else if (rel_has(s.rel, kRelPublished) && out.published.empty()) {
      out.published = s.datetime;
    } else if (rel_has(s.rel, kRelUpdated) && out.updated.empty()) {
      out.updated = s.datetime;
    }
  }
}

bool is_boundary(NodeKind k) {
  return k == NodeKind::Article || k == NodeKind::Message ||
         k == NodeKind::BlockQuote;
}

}  // namespace

bool is_author_span(const InlineSpan& s) {
  return (s.kind == InlineKind::Link || s.kind == InlineKind::Text) &&
         rel_has(s.rel, kRelAuthor);
}

bool is_date_field_span(const InlineSpan& s) {
  return (s.kind == InlineKind::Link || s.kind == InlineKind::Text) &&
         (rel_has(s.rel, kRelPublished) || rel_has(s.rel, kRelUpdated));
}

bool is_metadata_field(const InlineSpan& s) {
  if (is_author_span(s) || is_date_field_span(s)) return true;
  if (s.kind == InlineKind::Link) return true;
  return s.kind == InlineKind::Text && s.role == InlineRole::Metadata &&
         !s.rel.empty();
}

bool metadata_is_record(const Node& metadata) {
  if (metadata.kind != NodeKind::Metadata) return false;
  bool any = false;
  for (const InlineSpan& s : metadata.spans) {
    if (is_metadata_field(s)) {
      any = true;
    } else if (s.kind != InlineKind::Text || s.marks != 0 ||
               !whitespace_only(s.text)) {
      return false;
    }
  }
  return any;
}

RecordGlue record_glue(const Node& metadata) {
  RecordGlue out;
  if (!metadata_is_record(metadata)) return out;
  out.before.resize(metadata.spans.size());
  out.shown.resize(metadata.spans.size());
  bool any = false, prev_author = false;
  for (size_t i = 0; i < metadata.spans.size(); ++i) {
    const InlineSpan& sp = metadata.spans[i];
    if (!is_metadata_field(sp)) continue;
    const bool author = is_author_span(sp);
    if (author && prev_author) out.before[i] = ", ";
    else if (author) out.before[i] = any ? " by " : "by ";
    else if (any) out.before[i] = " \u00b7 ";
    out.shown[i] = true;
    any = true;
    prev_author = author;
  }
  return out;
}

std::string record_text(const Node& metadata) {
  const RecordGlue g = record_glue(metadata);
  std::string out;
  for (size_t i = 0; i < metadata.spans.size(); ++i) {
    if (!g.shown.empty() && !g.shown[i]) continue;
    if (!g.before.empty()) out += g.before[i];
    out += metadata.spans[i].text;
  }
  return out;
}

bool is_placeholder_author(std::string_view name) {
  trim_ascii(name);
  return name.empty() || name == "[deleted]" || name == "[removed]" ||
         name == "[dead]" || name == "(unknown)" || name == "Anonymous" ||
         name == "anonymous";
}

Attribution own_attribution(const Document& doc, NodeId id) {
  Attribution out;
  const Node& node = doc.get(id);
  if (node.kind == NodeKind::Message) {
    const bool linked = !node.spans.empty() &&
                        !message_header_field(node.spans[0]) &&
                        node.spans[0].kind == InlineKind::Link;
    Agent a = agent_from_mail_name(node.src);
    if (linked) a.ref = node.spans[0].href;
    add_agent(out, std::move(a));
    if (node.spans.size() > 1 && !message_header_field(node.spans[1]))
      out.published = node.spans[1].datetime;
    // `summary` is the shown date: only an ISO one is a datetime.
    if (out.published.empty() && node.summary.size() >= 4 &&
        std::isdigit(static_cast<unsigned char>(node.summary[0])) &&
        std::isdigit(static_cast<unsigned char>(node.summary[3])))
      out.published = node.summary;
  }
  for (NodeId c : node.children) {
    const Node& ch = doc.get(c);
    if (ch.kind == NodeKind::Metadata) read_byline(ch, out);
  }
  if (node.kind == NodeKind::Document && out.authors.empty())
    add_agent(out, {{}, doc.meta.author});
  if (!out.authors.empty()) out.source = id;
  if (!out.published.empty() || !out.updated.empty()) out.date_source = id;
  return out;
}

Attribution attribution_of(const Document& doc, NodeId id, const IncludeLoader& load) {
  // Includes of includes: follow a few levels, never a cycle.
  for (int depth = 0; depth < 8 && id != INVALID_NODE &&
                      doc.get(id).kind == NodeKind::Transclude; ++depth) {
    const std::string& src = doc.get(id).src;
    const size_t hash = src.find('#');
    const NodeId local = resolve_transclude_local(doc, src);
    if (local == INVALID_NODE && !src.empty() && hash != 0) {
      // Another file: its passage keeps its own provenance.
      const Document* other = load ? load(src.substr(0, hash)) : nullptr;
      if (!other || other->root == INVALID_NODE) return {};
      const NodeId target = hash == std::string::npos ? other->root :
          transclude_text_node(*other, find_anchor_node(*other, src.substr(hash)));
      if (target == INVALID_NODE) return {};
      // Its own includes are relative to it: not followed further.
      Attribution out = attribution_of(*other, target);
      if (out.source != INVALID_NODE) out.source = id;
      if (out.date_source != INVALID_NODE) out.date_source = id;
      return out;
    }
    if (local == INVALID_NODE || local == id) break;
    id = local;
  }
  Attribution out;
  bool dates = false;
  for (NodeId cur = id; cur != INVALID_NODE;) {
    const Node& n = doc.get(cur);
    const Attribution own = own_attribution(doc, cur);
    if (!dates && own.date_source != INVALID_NODE) {
      out.published = own.published;
      out.updated = own.updated;
      out.date_source = cur;
      dates = true;
    }
    if (own.known()) {
      out.authors = own.authors;
      out.source = cur;
      return out;
    }
    if (n.kind == NodeKind::BlockQuote) out.quoted = true;
    if (is_boundary(n.kind)) return out;
    cur = n.parent;
  }
  return out;
}

namespace {

template <class Cmp>
Attribution attribution_in_links(const Document& doc, const Caret& at,
                                 const std::vector<QuoteLink>& links,
                                 const IncludeLoader& load, Cmp cmp) {
  // The innermost linked quote around the position.
  const QuoteLink* best = nullptr;
  for (const QuoteLink& l : links) {
    if (cmp(l.quote.anchor, at) > 0 || cmp(at, l.quote.focus) > 0) continue;
    if (!best || cmp(best->quote.anchor, l.quote.anchor) <= 0) best = &l;
  }
  if (!best) return attribution_of(doc, at.node, load);
  Attribution out;
  if (!best->via_quote) out = attribution_of(doc, best->source_msg);
  out.quoted = true;
  return out;
}

}  // namespace

Attribution attribution_at(const Document& doc, const Caret& at,
                           const std::vector<QuoteLink>& links, const IncludeLoader& load) {
  return attribution_in_links(doc, at, links, load, [&](const Caret& a, const Caret& b) {
    return caret_cmp(doc, a, b);
  });
}

Attribution attribution_at(const Document& doc, const TextOrder& order,
                           const Caret& at, const std::vector<QuoteLink>& links,
                           const IncludeLoader& load) {
  return attribution_in_links(doc, at, links, load, [&](const Caret& a, const Caret& b) {
    return caret_cmp(order, a, b);
  });
}

Attribution speaker_attribution(const Document& doc, NodeId node, Attribution by) {
  NodeId cur = node;
  while (!by.known() && by.quoted && cur != INVALID_NODE) {
    while (cur != INVALID_NODE && doc.get(cur).kind != NodeKind::BlockQuote)
      cur = doc.get(cur).parent;
    if (cur == INVALID_NODE) {
      // A "> " line quote inside a paragraph: the paragraph's author.
      by = attribution_of(doc, node);
      by.quoted = false;
      break;
    }
    cur = doc.get(cur).parent;
    if (cur == INVALID_NODE) break;
    by = attribution_of(doc, cur);
  }
  return by;
}

std::string canonical_agent_ref(std::string_view ref) {
  std::string_view r = ref;
  trim_ascii(r);
  // Hacker News: the web profile and the native ref are one account.
  for (std::string_view p : {"https://news.ycombinator.com/user?id=",
                             "http://news.ycombinator.com/user?id="}) {
    if (starts_with(r, p)) return "hn:user?id=" + std::string(r.substr(p.size()));
  }
  // Nostr: one key, whatever encoding or relay hints.
  if (starts_with_ci(r, "nostr:") || starts_with(r, "npub1") ||
      starts_with(r, "nprofile1")) {
    std::string body(starts_with_ci(r, "nostr:") ? r.substr(6) : r);
    std::string hex;
    if (body.size() == 64) {
      hex = ascii_lower(body);
    } else if (auto k = nostr_decode_pubkey(body)) {
      hex = *k;
    }
    const std::string npub = hex.empty() ? std::string() : nostr_bech32("npub", hex);
    if (!npub.empty()) return "nostr:" + npub;
    return std::string(r);
  }
  // Reddit: user names are case-insensitive.
  for (std::string_view p :
       {"https://www.reddit.com/user/", "https://reddit.com/user/",
        "https://old.reddit.com/user/", "https://www.reddit.com/u/",
        "https://reddit.com/u/", "https://old.reddit.com/u/"}) {
    if (!starts_with_ci(r, p)) continue;
    std::string_view name = r.substr(p.size());
    const size_t end = name.find_first_of("/?#");
    if (end != std::string_view::npos) name = name.substr(0, end);
    if (name.empty()) break;
    return "https://www.reddit.com/user/" + ascii_lower(name);
  }
  // Mail: the domain is case-insensitive, the local part is not.
  if (starts_with_ci(r, "mailto:")) {
    std::string addr(r.substr(7));
    const size_t at = addr.rfind('@');
    if (at != std::string::npos)
      addr = addr.substr(0, at + 1) + ascii_lower(std::string_view(addr).substr(at + 1));
    return "mailto:" + addr;
  }
  return std::string(r);
}

std::string agent_key(const Agent& a) {
  if (!a.ref.empty()) return canonical_agent_ref(a.ref);
  std::string_view n = a.name;
  trim_ascii(n);
  return "name:" + std::string(n);
}

std::vector<NodeId> nodes_by_agent(const Document& doc, const std::string& key) {
  std::vector<NodeId> out;
  if (key.empty() || doc.root == INVALID_NODE) return out;
  std::vector<NodeId> stack{doc.root};
  while (!stack.empty()) {
    const NodeId id = stack.back();
    stack.pop_back();
    const Node& n = doc.get(id);
    for (const Agent& a : own_attribution(doc, id).authors)
      if (agent_key(a) == key) {
        out.push_back(id);
        break;
      }
    for (auto it = n.children.rbegin(); it != n.children.rend(); ++it)
      stack.push_back(*it);
  }
  return out;
}

std::vector<NodeId> text_nodes_by_agent(const Document& doc, const std::string& key) {
  std::vector<NodeId> out;
  if (key.empty() || doc.root == INVALID_NODE) return out;
  // Top down, the same rule as attribution_of bottom up: an own byline
  // decides, a boundary without one is nobody's, else the parent's.
  std::vector<std::pair<NodeId, bool>> stack{{doc.root, false}};
  while (!stack.empty()) {
    const auto [id, inherited] = stack.back();
    stack.pop_back();
    const Node& n = doc.get(id);
    const Attribution own = own_attribution(doc, id);
    bool by = false;
    if (own.known()) {
      for (const Agent& a : own.authors)
        if (agent_key(a) == key) {
          by = true;
          break;
        }
    } else if (!is_boundary(n.kind)) {
      by = inherited;
    }
    if (by && is_text_node_kind(n.kind)) out.push_back(id);
    for (auto it = n.children.rbegin(); it != n.children.rend(); ++it)
      stack.push_back({*it, by});
  }
  return out;
}

Agent agent_from_mail_name(std::string_view from) {
  std::string_view f = from;
  trim_ascii(f);
  Agent a;
  const size_t lt = f.rfind('<');
  if (lt != std::string_view::npos && !f.empty() && f.back() == '>') {
    std::string_view addr = f.substr(lt + 1, f.size() - lt - 2);
    if (addr.find('@') != std::string_view::npos &&
        addr.find(' ') == std::string_view::npos) {
      std::string_view name = f.substr(0, lt);
      trim_ascii(name);
      if (name.size() >= 2 && name.front() == '"' && name.back() == '"')
        name = name.substr(1, name.size() - 2);
      a.name = std::string(name.empty() ? addr : name);
      a.ref = "mailto:" + std::string(addr);
      return a;
    }
  }
  a.name = std::string(f);
  return a;
}

std::string agent_message_url(const Agent& a) {
  if (starts_with_ci(a.ref, "mailto:"))
    return a.ref.find('@') != std::string::npos ? a.ref : std::string();
  if (auto ref = parse_matrix_ref(a.ref); ref && ref->kind == MatrixRefKind::User)
    return matrix_to_url(a.ref);
  return {};
}

}  // namespace xanatoo
