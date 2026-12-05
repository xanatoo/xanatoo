// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// Read-only Nostr client: NIP-19 decode + WebSocket REQ for kind 1 notes,
// mapped into Thread / Message document nodes.

#include "xanatoo/nostr.hpp"
#include "xanatoo/bech32.hpp"
#include "xanatoo/nostr_sign.hpp"
#include "xanatoo/http_status.hpp"
#include "xanatoo/nostr_relays.hpp"
#include "xanatoo/nostr_nip11.hpp"
#include "xanatoo/nostr_store.hpp"
#include "xanatoo/nostr_verify.hpp"
#include "xanatoo/util.hpp"

#include "xanatoo/https.hpp"
#include "xanatoo/tls.hpp"
#include "xanatoo/json_min.hpp"
#include "xanatoo/version.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <ctime>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <thread>
#include <vector>

#if defined(XANATOO_NOSTR) && XANATOO_NOSTR
#include "xanatoo/net_address.hpp"
#include <arpa/inet.h>
#include <fcntl.h>
#include <poll.h>
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#if defined(__EMSCRIPTEN__)
// Browser build: relays are reached through the browser's WebSocket
// (TLS by the browser; no CORS for WebSockets). See ws_connect below.
#include <emscripten/websocket.h>
#include <condition_variable>
#include <deque>
#include <mutex>
#endif

#endif

namespace xanatoo {
namespace {

constexpr std::size_t kNip19MaxLength = 5000;

bool is_hex64(std::string_view s) {
  if (s.size() != 64) return false;
  for (char c : s) {
    if (!std::isxdigit(static_cast<unsigned char>(c))) return false;
  }
  return true;
}

std::string strip_nostr_prefix(std::string_view s) {
  while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front())))
    s.remove_prefix(1);
  while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back())))
    s.remove_suffix(1);
  if (s.size() >= 6 && ascii_lower(s.substr(0, 6)) == "nostr:")
    s.remove_prefix(6);
  return std::string(s);
}

std::string bytes_to_hex(const uint8_t* p, size_t n) {
  static const char* hexd = "0123456789abcdef";
  std::string o;
  o.resize(n * 2);
  for (size_t i = 0; i < n; ++i) {
    o[i * 2] = hexd[p[i] >> 4];
    o[i * 2 + 1] = hexd[p[i] & 0xf];
  }
  return o;
}

// NIP-19 TLV (nevent / nprofile): type (1) + length (1) + value;
// type 0 = 32-byte event id or pubkey, type 1 = relay hint.
bool parse_nip19_tlvs(const std::vector<uint8_t>& bytes, std::string& event_hex,
                       std::vector<std::string>* relays) {
  size_t i = 0;
  event_hex.clear();
  while (i + 2 <= bytes.size()) {
    uint8_t t = bytes[i++];
    uint8_t len = bytes[i++];
    if (i + len > bytes.size()) return false;
    if (t == 0 && len == 32) {
      event_hex = bytes_to_hex(bytes.data() + i, 32);
    } else if (t == 1 && relays) {
      relays->emplace_back(reinterpret_cast<const char*>(bytes.data() + i), len);
    }
    i += len;
  }
  return !event_hex.empty();
}

}  // namespace

bool is_nostr_ref(std::string_view s) {
  std::string t = strip_nostr_prefix(s);
  if (t.empty()) return false;
  if (is_hex64(t)) return true;
  std::string low = ascii_lower(t);
  if (low == "recent" || low == "firehose" || low == "latest") return true;
  if (low == "messages") return true;
  if (low == "groups" || low.rfind("groups@", 0) == 0 ||
      low.rfind("group@", 0) == 0) return true;
  return low.rfind("note1", 0) == 0 || low.rfind("nevent1", 0) == 0 ||
         low.rfind("npub1", 0) == 0 || low.rfind("nprofile1", 0) == 0 ||
         low.rfind("naddr1", 0) == 0;
}

bool is_nostr_messages_ref(std::string_view s) {
  return ascii_lower(strip_nostr_prefix(s)) == "messages";
}

std::string nostr_group_ref(std::string_view relay, std::string_view group_id) {
  if (relay.rfind("wss://", 0) != 0 || relay.size() > 512 ||
      group_id.empty() || group_id.size() > 256) return {};
  constexpr char hex[] = "0123456789abcdef";
  // Both parts are opaque: '#' would be consumed as an anchor by Locator,
  // and leaving a relay URL embedded here would expose its '//' selectors.
  std::string out = "nostr:group@";
  for (unsigned char c : relay) {
    out.push_back(hex[c >> 4]);
    out.push_back(hex[c & 15]);
  }
  out.push_back('.');
  for (unsigned char c : group_id) {
    if (c < 0x20 || c == 0x7f) return {};
    out.push_back(hex[c >> 4]);
    out.push_back(hex[c & 15]);
  }
  return out;
}

std::optional<std::string> nostr_decode_event_id(
    std::string_view ref, std::vector<std::string>* relays) {
  std::string t = strip_nostr_prefix(ref);
  if (is_hex64(t)) return ascii_lower(t);

  std::string hrp;
  std::vector<uint8_t> data8;
  if (!bech32_decode_bytes(t, hrp, data8, kNip19MaxLength)) return std::nullopt;

  if (hrp == "note") {
    if (data8.size() != 32) return std::nullopt;
    return bytes_to_hex(data8.data(), 32);
  }
  if (hrp == "nevent") {
    std::string hex;
    if (!parse_nip19_tlvs(data8, hex, relays)) return std::nullopt;
    return hex;
  }
  return std::nullopt;
}

std::optional<std::string> nostr_decode_pubkey(
    std::string_view ref, std::vector<std::string>* relays) {
  std::string t = strip_nostr_prefix(ref);
  std::string hrp;
  std::vector<uint8_t> data8;
  if (!bech32_decode_bytes(t, hrp, data8, kNip19MaxLength)) return std::nullopt;

  if (hrp == "npub") {
    if (data8.size() != 32) return std::nullopt;
    return bytes_to_hex(data8.data(), 32);
  }
  if (hrp == "nprofile") {
    std::string hex;
    if (!parse_nip19_tlvs(data8, hex, relays)) return std::nullopt;
    return hex;
  }
  return std::nullopt;
}

std::string nostr_bech32(std::string_view hrp, std::string_view hex) {
  if (!is_hex64(hex)) return {};
  std::vector<uint8_t> raw(32);
  for (size_t i = 0; i < 32; ++i) {
    char pair[3] = {hex[i * 2], hex[i * 2 + 1], 0};
    raw[i] = static_cast<uint8_t>(std::strtoul(pair, nullptr, 16));
  }
  return bech32_encode_bytes(hrp, raw);
}


namespace {

std::string short_npub(const std::string& pubkey_hex) {
  std::string npub = nostr_bech32("npub", pubkey_hex);
  if (npub.empty()) return pubkey_hex;
  if (npub.size() > 16) return npub.substr(0, 12) + "…";
  return npub;
}

// Index just past a JSON string starting at s[i] == '"', unescaped into *out.
size_t read_json_string(std::string_view s, size_t i, std::string* out) {
  size_t j = i + 1;
  while (j < s.size() && s[j] != '"') j += (s[j] == '\\') ? 2 : 1;
  if (out) *out = json_unescape(s.substr(i + 1, std::min(j, s.size()) - i - 1));
  return j + 1;
}

enum class MediaKind { None, Image, Video, Audio };

MediaKind media_kind(std::string_view url, std::string_view mime) {
  if (starts_with(mime, "image/")) return MediaKind::Image;
  if (starts_with(mime, "video/")) return MediaKind::Video;
  if (starts_with(mime, "audio/")) return MediaKind::Audio;
  std::string_view path = url.substr(0, url.find_first_of("?#"));
  const size_t dot = path.rfind('.');
  if (dot == std::string_view::npos || path.find('/', dot) != std::string_view::npos)
    return MediaKind::None;
  const std::string ext = ascii_lower(path.substr(dot + 1));
  for (const char* e : {"jpg", "jpeg", "png", "gif", "webp", "avif", "bmp", "svg"})
    if (ext == e) return MediaKind::Image;
  for (const char* e : {"mp4", "webm", "mov", "m4v", "ogv", "m3u8"})
    if (ext == e) return MediaKind::Video;
  for (const char* e : {"mp3", "ogg", "oga", "m4a", "wav", "flac", "opus"})
    if (ext == e) return MediaKind::Audio;
  return MediaKind::None;
}

// "https://host/very/long/path" → "host/very/long/pa…" for link text.
std::string short_url(std::string_view url) {
  if (starts_with(url, "https://")) url.remove_prefix(8);
  else if (starts_with(url, "http://")) url.remove_prefix(7);
  if (url.size() <= 48) return std::string(url);
  // Cut on a UTF-8 boundary.
  size_t cut = 44;
  while (cut > 0 && (static_cast<unsigned char>(url[cut]) & 0xc0) == 0x80) --cut;
  return std::string(url.substr(0, cut)) + "…";
}

// End of a URL starting at `i`: up to whitespace / quote / angle bracket,
// minus trailing punctuation and an unbalanced closing parenthesis.
size_t url_end(std::string_view s, size_t i) {
  size_t j = i;
  int parens = 0;
  while (j < s.size()) {
    const unsigned char c = static_cast<unsigned char>(s[j]);
    if (std::isspace(c) || c == '"' || c == '<' || c == '>') break;
    if (c == '(') ++parens;
    if (c == ')' && --parens < 0) break;
    ++j;
  }
  while (j > i && std::strchr(".,;:!?'", s[j - 1])) --j;
  return j;
}

bool is_bech32_char(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
         (c >= '0' && c <= '9');
}

struct NoteLinker {
  Document& doc;
  NodeId parent;
  const std::vector<std::vector<std::string>>& tags;
  const std::map<std::string, std::string>& names;
  std::map<std::string, std::string> media_mime, media_alt;  // by URL (imeta)

  NodeId para = INVALID_NODE;
  std::vector<std::pair<std::string, std::string>> images;  // url, alt

  void text(std::string_view t) {
    if (t.empty()) return;
    if (para == INVALID_NODE) para = doc.create(NodeKind::Paragraph, parent);
    Node& n = doc.get(para);
    if (!n.spans.empty() && n.spans.back().kind == InlineKind::Text)
      n.spans.back().text += t;
    else
      doc.append_text(para, std::string(t));
  }

  void link(std::string label, std::string href, std::string_view rel = {}) {
    if (para == INVALID_NODE) para = doc.create(NodeKind::Paragraph, parent);
    InlineSpan l;
    l.kind = InlineKind::Link;
    l.text = std::move(label);
    l.href = std::move(href);
    l.rel = std::string(rel);
    doc.get(para).spans.push_back(std::move(l));
  }

  // Close the current paragraph; its images follow it.
  void flush() {
    if (para != INVALID_NODE) {
      // Drop the whitespace a removed paragraph break leaves at the ends.
      auto& spans = doc.get(para).spans;
      if (!spans.empty() && spans.back().kind == InlineKind::Text) {
        std::string& t = spans.back().text;
        while (!t.empty() && std::isspace(static_cast<unsigned char>(t.back())))
          t.pop_back();
      }
    }
    for (auto& [url, alt] : images) {
      NodeId im = doc.create(NodeKind::Image, parent);
      doc.get(im).src = url;
      doc.get(im).alt = alt;
    }
    images.clear();
    para = INVALID_NODE;
  }

  void url(std::string_view u) {
    const std::string us(u);
    auto mi = media_mime.find(us);
    auto ai = media_alt.find(us);
    const std::string alt = ai != media_alt.end() ? ai->second : std::string();
    switch (media_kind(u, mi != media_mime.end() ? mi->second : std::string())) {
      case MediaKind::Image:
        link("[image]", us);  // alt text goes under the image
        images.emplace_back(us, alt);
        break;
      case MediaKind::Video:
        link(alt.empty() ? "[video]" : "[video: " + alt + "]", us);
        break;
      case MediaKind::Audio:
        link(alt.empty() ? "[audio]" : "[audio: " + alt + "]", us);
        break;
      case MediaKind::None:
        link(short_url(u), us);
        break;
    }
  }

  // NIP-19 entity (no "nostr:" prefix) → mention / note link, or false.
  bool entity(std::string_view ref) {
    if (auto pk = nostr_decode_pubkey(ref)) {
      if (starts_with_ci(ref, "nprofile1"))
        return mention(*pk, "nostr:" + std::string(ref));
      return mention(*pk);
    }
    if (auto id = nostr_decode_event_id(ref)) return note(*id);
    return false;
  }

  bool mention(const std::string& pk, std::string href = {}) {
    if (href.empty()) href = "nostr:" + nostr_bech32("npub", pk);
    auto it = names.find(pk);
    link("@" + (it != names.end() ? it->second : short_npub(pk)),
         std::move(href), kRelMention);
    return true;
  }

  bool note(const std::string& id) {
    std::string note = nostr_bech32("note", id);
    link(note.substr(0, 14) + "…", "nostr:" + note);
    return true;
  }

  // NIP-08 "#[n]": index into the event's tags.
  bool tag_ref(size_t n) {
    if (n >= tags.size() || tags[n].size() < 2) return false;
    const std::string& v = tags[n][1];
    if (!is_hex64(v)) return false;
    if (tags[n][0] == "p") return mention(ascii_lower(v));
    if (tags[n][0] == "e") return note(ascii_lower(v));
    return false;
  }
};

}  // namespace

std::vector<std::vector<std::string>> nostr_event_tags(std::string_view json) {
  std::vector<std::vector<std::string>> out;
  // "tags" as a key: content strings escape their quotes, so no false hit.
  size_t p = json.find("\"tags\"");
  if (p == std::string_view::npos) return out;
  p = json.find_first_not_of(" \t\r\n", p + 6);
  if (p == std::string_view::npos || json[p] != ':') return out;
  p = json.find_first_not_of(" \t\r\n", p + 1);
  if (p == std::string_view::npos || json[p] != '[') return out;
  ++p;
  std::vector<std::string>* tag = nullptr;
  while (p < json.size()) {
    const char c = json[p];
    if (c == '"') {
      std::string v;
      p = read_json_string(json, p, &v);
      if (tag) tag->push_back(std::move(v));
    } else if (c == '[') {
      tag = &out.emplace_back();
      ++p;
    } else if (c == ']') {
      if (!tag) break;  // end of the tags array
      tag = nullptr;
      ++p;
    } else {
      ++p;
    }
  }
  return out;
}

void nostr_append_content(Document& doc, NodeId parent, std::string_view content,
                          const std::vector<std::vector<std::string>>& tags,
                          const std::map<std::string, std::string>& names) {
  NoteLinker nl{doc, parent, tags, names, {}, {}, INVALID_NODE, {}};
  // NIP-92: ["imeta", "url https://…", "m image/jpeg", "alt …", …]
  for (const auto& t : tags) {
    if (t.empty() || t[0] != "imeta") continue;
    std::string url, mime, alt;
    for (size_t i = 1; i < t.size(); ++i) {
      std::string_view kv = t[i];
      const size_t sp = kv.find(' ');
      if (sp == std::string_view::npos) continue;
      std::string_view k = kv.substr(0, sp), v = kv.substr(sp + 1);
      if (k == "url") url = v;
      else if (k == "m") mime = v;
      else if (k == "alt") alt = v;
    }
    if (url.empty()) continue;
    if (!mime.empty()) nl.media_mime[url] = mime;
    if (!alt.empty()) nl.media_alt[url] = alt;
  }

  size_t i = 0, run = 0;  // [run, i) is plain text not yet emitted
  auto emit_run = [&] { nl.text(content.substr(run, i - run)); };
  while (i < content.size()) {
    const std::string_view rest = content.substr(i);
    const bool word_start =
        i == 0 || !std::isalnum(static_cast<unsigned char>(content[i - 1]));
    if (rest[0] == '\n' && rest.size() > 1 && rest[1] == '\n') {
      emit_run();
      nl.flush();
      while (i < content.size() &&
             std::isspace(static_cast<unsigned char>(content[i])))
        ++i;
      run = i;
      continue;
    }
    if (word_start && (starts_with_ci(rest, "https://") ||
                       starts_with_ci(rest, "http://"))) {
      const size_t end = url_end(content, i);
      if (end > i + 8) {
        emit_run();
        nl.url(content.substr(i, end - i));
        i = run = end;
        continue;
      }
    }
    if (word_start && starts_with_ci(rest, "nostr:")) {
      size_t end = i + 6;
      while (end < content.size() && is_bech32_char(content[end])) ++end;
      emit_run();
      run = i;
      if (nl.entity(content.substr(i + 6, end - i - 6))) {
        i = run = end;
        continue;
      }
    }
    if (starts_with(rest, "#[")) {
      size_t end = i + 2;
      while (end < content.size() && std::isdigit(static_cast<unsigned char>(content[end])))
        ++end;
      if (end > i + 2 && end < content.size() && content[end] == ']') {
        emit_run();
        if (nl.tag_ref(std::stoul(std::string(content.substr(i + 2, end - i - 2))))) {
          i = run = end + 1;
          continue;
        }
      }
    }
    ++i;
  }
  emit_run();
  nl.flush();
}

std::vector<std::string> nostr_mentioned_pubkeys(std::string_view content) {
  std::vector<std::string> out;
  size_t p = 0;
  while ((p = content.find("nostr:", p)) != std::string_view::npos) {
    size_t end = p + 6;
    while (end < content.size() && is_bech32_char(content[end])) ++end;
    if (auto pk = nostr_decode_pubkey(content.substr(p + 6, end - p - 6)))
      out.push_back(*pk);
    p = end;
  }
  return out;
}

std::vector<std::vector<std::string>> nostr_reply_tags(
    std::string_view parent_id, std::string_view parent_pubkey,
    const std::vector<std::vector<std::string>>& parent_tags,
    std::string_view relay_hint, std::string_view self) {
  std::vector<std::vector<std::string>> out;
  const std::string parent = ascii_lower(parent_id);
  const std::string author = ascii_lower(parent_pubkey);
  if (!is_hex64(parent)) return out;
  // The thread root: the parent's marked root, else its first e tag
  // (deprecated positional NIP-10), else the parent starts the thread.
  std::string root, first_e;
  for (const auto& t : parent_tags) {
    if (t.size() < 2 || t[0] != "e" || !is_hex64(ascii_lower(t[1]))) continue;
    if (first_e.empty()) first_e = ascii_lower(t[1]);
    if (t.size() >= 4 && t[3] == "root") root = ascii_lower(t[1]);
  }
  if (root.empty()) root = first_e;
  const std::string hint(relay_hint);
  if (root.empty() || root == parent) {
    out.push_back({"e", parent, hint, "root", author});
  } else {
    out.push_back({"e", root, "", "root"});
    out.push_back({"e", parent, hint, "reply", author});
  }
  std::vector<std::string> people;
  auto add = [&](std::string pk) {
    pk = ascii_lower(pk);
    if (is_hex64(pk) && pk != self &&
        std::find(people.begin(), people.end(), pk) == people.end())
      people.push_back(std::move(pk));
  };
  add(author);
  for (const auto& t : parent_tags)
    if (t.size() >= 2 && t[0] == "p") add(t[1]);
  for (auto& pk : people) out.push_back({"p", std::move(pk)});
  return out;
}

namespace {

std::string kind_name(int kind) {
  switch (kind) {
    case 0: return "profiles";
    case 3: return "follow lists";
    case 4: case 13: case 14: case 1059: return "private messages";
    case 5: return "deletion requests";
    case 6: case 16: return "reposts";
    case 7: return "reactions";
    case 9734: case 9735: return "zaps";
    default: break;
  }
  if (kind >= 10000 && kind < 20000) return "lists";
  if (kind >= 20000 && kind < 30000) return "ephemeral events";
  return {};
}

const std::vector<std::string>* first_tag(
    const std::vector<std::vector<std::string>>& tags, std::string_view name) {
  for (const auto& t : tags)
    if (t.size() >= 2 && t[0] == name) return &t;
  return nullptr;
}

}  // namespace

NostrReplyPlan nostr_reply_plan(
    int parent_kind, std::string_view parent_id, std::string_view parent_pubkey,
    const std::vector<std::vector<std::string>>& parent_tags,
    std::string_view relay_hint, std::string_view self) {
  NostrReplyPlan plan;
  const std::string id = ascii_lower(parent_id);
  const std::string author = ascii_lower(parent_pubkey);
  const std::string hint(relay_hint);
  if (!is_hex64(id) || !is_hex64(author)) {
    plan.error = "not a Nostr event";
    return plan;
  }
  if (parent_kind == 1) {
    plan.kind = 1;
    plan.tags = nostr_reply_tags(id, author, parent_tags, relay_hint, self);
    return plan;
  }
  if (const std::string what = kind_name(parent_kind); !what.empty()) {
    plan.error = "replies to " + what + " are not possible";
    return plan;
  }
  const auto* group = first_tag(parent_tags, "h");
  if (parent_kind == 9) {
    // NIP-C7 chat reply: quote the parent; stay in its NIP-29 group.
    plan.kind = 9;
    if (group) plan.tags.push_back({"h", (*group)[1]});
    plan.tags.push_back({"q", id, hint, author});
    if (author != self) plan.tags.push_back({"p", author});
    return plan;
  }
  // NIP-22 comment: uppercase tags name the root, lowercase the parent.
  plan.kind = 1111;
  const std::string kind = std::to_string(parent_kind);
  if (parent_kind == 1111) {
    for (const auto& t : parent_tags)
      if (t.size() >= 2 && t[0].size() == 1 &&
          std::string_view("AEIKP").find(t[0][0]) != std::string_view::npos)
        plan.tags.push_back(t);
    if (!first_tag(plan.tags, "K")) {
      plan.kind = 0;
      plan.error = "the comment does not name what it comments on";
      plan.tags.clear();
      return plan;
    }
  }
  std::string address;  // kind:pubkey:d for addressable events
  if (parent_kind >= 30000 && parent_kind < 40000) {
    const auto* d = first_tag(parent_tags, "d");
    address = kind + ":" + author + ":" + (d ? (*d)[1] : std::string());
  }
  if (parent_kind != 1111) {
    if (!address.empty())
      plan.tags.push_back({"A", address, hint});
    else
      plan.tags.push_back({"E", id, hint, author});
    plan.tags.push_back({"K", kind});
    plan.tags.push_back({"P", author, hint});
  }
  if (!address.empty()) plan.tags.push_back({"a", address, hint});
  plan.tags.push_back({"e", id, hint, author});
  plan.tags.push_back({"k", kind});
  plan.tags.push_back({"p", author, hint});
  if (group) plan.tags.push_back({"h", (*group)[1]});
  return plan;
}

#if defined(XANATOO_NOSTR) && XANATOO_NOSTR

namespace {

struct NostrEvent {
  std::string id;
  std::string pubkey;
  int64_t created_at = 0;
  int kind = 0;
  std::string content;
  std::string reply_to;  // parent event id (hex), empty if root
  std::vector<std::vector<std::string>> tags;
};

bool parse_event_json(std::string_view json, NostrEvent& ev) {
  ev.id = ascii_lower(json_str_field(json, "id"));
  ev.pubkey = ascii_lower(json_str_field(json, "pubkey"));
  ev.content = json_str_field(json, "content");
  ev.created_at = json_int_field(json, "created_at");
  ev.kind = static_cast<int>(json_int_field(json, "kind"));
  if (!is_hex64(ev.id)) return false;
  ev.tags = nostr_event_tags(json);
  // NIP-10: the "e" tag marked "reply", else the last "e" tag.
  std::string marked_reply;
  for (const auto& t : ev.tags) {
    if (t.size() < 2 || t[0] != "e" || !is_hex64(t[1])) continue;
    ev.reply_to = ascii_lower(t[1]);
    if (std::find(t.begin() + 2, t.end(), "reply") != t.end())
      marked_reply = ev.reply_to;
  }
  if (!marked_reply.empty()) ev.reply_to = marked_reply;
  // NIP-C7 chat replies quote their parent instead.
  if (ev.kind == 9 && ev.reply_to.empty())
    for (const auto& t : ev.tags)
      if (t.size() >= 2 && t[0] == "q" && is_hex64(t[1])) {
        ev.reply_to = ascii_lower(t[1]);
        break;
      }
  return true;
}

#if !defined(__EMSCRIPTEN__)
struct WsConn {
  TlsStream tls;      // owns the socket once connected
  std::string carry;  // bytes after HTTP upgrade + partial WS frames

  void close() { tls.close(); }

  bool write_all(const void* data, size_t n) { return tls.write_all(data, n); }

  bool read_some(std::string& buf, size_t max_add) {
    char tmp[4096];
    size_t got = 0;
    while (got < max_add) {
      int r = tls.read(tmp, std::min(sizeof(tmp), max_add - got));
      if (r <= 0) return got > 0;
      buf.append(tmp, static_cast<size_t>(r));
      got += static_cast<size_t>(r);
      if (!tls.pending()) break;
    }
    return true;
  }
};
#else
// Browser WebSocket: the browser runs the callbacks on the main thread; the
// worker that owns the connection waits for them on `cv`.
struct WsShared {
  std::mutex m;
  std::condition_variable cv;
  std::deque<std::string> msgs;
  bool open = false;
  bool closed = false;  // error or close
};

struct WsConn {
  EMSCRIPTEN_WEBSOCKET_T ws = 0;
  std::unique_ptr<WsShared> st = std::make_unique<WsShared>();
  std::string carry;  // unused: the browser delivers whole messages

  WsConn() = default;
  WsConn(const WsConn&) = delete;
  WsConn& operator=(const WsConn&) = delete;
  ~WsConn() { close(); }

  void close() {
    if (ws <= 0) return;
    emscripten_websocket_close(ws, 1000, "");
    // Runs synchronously on the main thread and detaches the callbacks,
    // so none of them can reach `st` afterwards.
    emscripten_websocket_delete(ws);
    ws = 0;
  }
};
#endif

bool parse_wss_url(std::string_view url, std::string& host, std::string& path,
                   int& port) {
  host.clear();
  path = "/";
  port = 443;
  std::string u(url);
  if (u.rfind("wss://", 0) == 0)
    u = u.substr(6);
  else
    return false;
  size_t slash = u.find('/');
  std::string authority = slash == std::string::npos ? u : u.substr(0, slash);
  if (slash != std::string::npos) path = u.substr(slash);
  size_t colon = authority.rfind(':');
  if (colon != std::string::npos && authority.find(']') == std::string::npos) {
    host = authority.substr(0, colon);
    port = std::atoi(authority.substr(colon + 1).c_str());
    if (port <= 0) port = 443;
  } else {
    host = authority;
  }
  return !host.empty();
}

#if !defined(__EMSCRIPTEN__)
bool tcp_connect_timeout(int fd, const sockaddr* addr, socklen_t len,
                         int timeout_ms) {
  int flags = fcntl(fd, F_GETFL, 0);
  if (flags < 0) return false;
  if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0) return false;
  int rc = ::connect(fd, addr, len);
  if (rc == 0) {
    fcntl(fd, F_SETFL, flags);
    return true;
  }
  if (errno != EINPROGRESS) {
    fcntl(fd, F_SETFL, flags);
    return false;
  }
  pollfd pfd{};
  pfd.fd = fd;
  pfd.events = POLLOUT;
  rc = ::poll(&pfd, 1, timeout_ms);
  if (rc <= 0) {
    fcntl(fd, F_SETFL, flags);
    return false;
  }
  int soerr = 0;
  socklen_t sl = sizeof(soerr);
  if (getsockopt(fd, SOL_SOCKET, SO_ERROR, &soerr, &sl) < 0 || soerr != 0) {
    fcntl(fd, F_SETFL, flags);
    return false;
  }
  fcntl(fd, F_SETFL, flags);
  return true;
}
#endif

std::string normalize_relay_url(std::string r) {
  return nostr_normalize_relay(r);
}

#if !defined(__EMSCRIPTEN__)
// Automatically discovered relay hints come from other users' NIP-51 lists.
// Never let an untrusted hint connect us to loopback, LAN or special addresses.
bool ws_connect(WsConn& c, const std::string& url, std::string* err,
                bool public_only = false) {
  std::string host, path;
  int port = 443;
  if (!parse_wss_url(url, host, path, port)) {
    if (err) *err = "bad relay URL (need wss://)";
    return false;
  }
  if (path.empty()) path = "/";

  addrinfo hints{};
  hints.ai_socktype = SOCK_STREAM;
  // Prefer IPv4 first: many handheld networks mishandle AAAA for relays.
  hints.ai_family = AF_INET;
  addrinfo* res = nullptr;
  std::string port_s = std::to_string(port);
  int gai = getaddrinfo(host.c_str(), port_s.c_str(), &hints, &res);
  if (gai != 0) {
    hints.ai_family = AF_UNSPEC;
    gai = getaddrinfo(host.c_str(), port_s.c_str(), &hints, &res);
  }
  if (gai != 0) {
    if (err) *err = "DNS failed for " + host;
    return false;
  }

  int fd = -1;
  bool attempted = false;
  for (addrinfo* p = res; p; p = p->ai_next) {
    if (public_only && !public_ip_address(p->ai_addr)) continue;
    attempted = true;
    fd = ::socket(p->ai_family, p->ai_socktype, p->ai_protocol);
    if (fd < 0) continue;
    timeval tv{};
    tv.tv_sec = 5;
    tv.tv_usec = 0;
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
    if (tcp_connect_timeout(fd, p->ai_addr, p->ai_addrlen, 4000)) break;
    ::close(fd);
    fd = -1;
  }
  freeaddrinfo(res);
  if (fd < 0) {
    if (err) *err = attempted ? "connect failed " + host :
                    "automatic discovery skips private/local relay " + host;
    return false;
  }
  if (!c.tls.connect(fd, host, err, true)) return false;

  std::string key = "dGhlIHNhbXBsZSBub25jZQ==";
  std::ostringstream req;
  req << "GET " << path << " HTTP/1.1\r\n"
      << "Host: " << host;
  if (port != 443) req << ":" << port;
  req << "\r\n"
      << "Upgrade: websocket\r\n"
      << "Connection: Upgrade\r\n"
      << "Sec-WebSocket-Key: " << key << "\r\n"
      << "Sec-WebSocket-Version: 13\r\n"
      << "User-Agent: xanatoo/" << version_string() << "\r\n"
      << "\r\n";
  std::string reqs = req.str();
  if (!c.write_all(reqs.data(), reqs.size())) {
    if (err) *err = "WS handshake write failed";
    return false;
  }
  std::string resp;
  for (int i = 0; i < 40 && resp.find("\r\n\r\n") == std::string::npos; ++i) {
    if (!c.read_some(resp, 8192)) break;
  }
  if (resp.find("101") == std::string::npos) {
    if (err) {
      std::string line = resp.substr(0, resp.find('\n'));
      if (line.size() > 80) line.resize(80);
      *err = "WS upgrade rejected by " + host + (line.empty() ? "" : (": " + line));
    }
    return false;
  }
  // Keep any bytes after the HTTP headers — first WS frames may already be here.
  size_t hdr_end = resp.find("\r\n\r\n");
  if (hdr_end != std::string::npos && hdr_end + 4 < resp.size())
    c.carry.assign(resp, hdr_end + 4, std::string::npos);
  return true;
}

bool ws_send_text(WsConn& c, std::string_view text) {
  std::vector<uint8_t> frame;
  frame.push_back(0x81);
  size_t n = text.size();
  if (n < 126) {
    frame.push_back(static_cast<uint8_t>(0x80 | n));
  } else if (n <= 0xffff) {
    frame.push_back(0x80 | 126);
    frame.push_back(static_cast<uint8_t>((n >> 8) & 0xff));
    frame.push_back(static_cast<uint8_t>(n & 0xff));
  } else {
    return false;
  }
  uint8_t mask[4] = {0x12, 0x34, 0x56, 0x78};
  frame.insert(frame.end(), mask, mask + 4);
  for (size_t i = 0; i < n; ++i)
    frame.push_back(static_cast<uint8_t>(text[i] ^ mask[i % 4]));
  return c.write_all(frame.data(), frame.size());
}

bool ws_read_text(WsConn& c, std::string& out, std::string& carry) {
  out.clear();
  for (int attempts = 0; attempts < 64; ++attempts) {
    if (carry.size() < 2) {
      if (!c.read_some(carry, 65536)) return false;
      if (carry.size() < 2) continue;
    }
    uint8_t b0 = static_cast<uint8_t>(carry[0]);
    uint8_t b1 = static_cast<uint8_t>(carry[1]);
    bool fin = (b0 & 0x80) != 0;
    int opcode = b0 & 0x0f;
    bool masked = (b1 & 0x80) != 0;
    uint64_t plen = b1 & 0x7f;
    size_t hdr = 2;
    if (plen == 126) {
      if (carry.size() < 4) {
        if (!c.read_some(carry, 65536)) return false;
        continue;
      }
      plen = (static_cast<uint8_t>(carry[2]) << 8) |
             static_cast<uint8_t>(carry[3]);
      hdr = 4;
    } else if (plen == 127) {
      return false;
    }
    size_t need = hdr + (masked ? 4 : 0) + static_cast<size_t>(plen);
    while (carry.size() < need) {
      if (!c.read_some(carry, 65536)) return false;
    }
    size_t payload_off = hdr;
    uint8_t mask[4] = {};
    if (masked) {
      for (int i = 0; i < 4; ++i)
        mask[i] = static_cast<uint8_t>(carry[hdr + i]);
      payload_off = hdr + 4;
    }
    std::string payload = carry.substr(payload_off, static_cast<size_t>(plen));
    if (masked) {
      for (size_t i = 0; i < payload.size(); ++i)
        payload[i] = static_cast<char>(payload[i] ^ mask[i % 4]);
    }
    carry.erase(0, need);

    if (opcode == 0x8) return false;
    if (opcode == 0x9) continue;
    if (opcode == 0x1 || opcode == 0x0) {
      out += payload;
      if (fin) return true;
      continue;
    }
  }
  return false;
}
#else
// The browser resolves relay names itself, so automatic discovery can only
// refuse hosts that are visibly local: IP literals in private ranges and
// local-only names.
bool public_relay_host(std::string h) {
  h = ascii_lower(h);
  if (h.size() >= 2 && h.front() == '[' && h.back() == ']') h = h.substr(1, h.size() - 2);
  sockaddr_in a4{};
  if (inet_pton(AF_INET, h.c_str(), &a4.sin_addr) == 1) {
    a4.sin_family = AF_INET;
    return public_ip_address(reinterpret_cast<const sockaddr*>(&a4));
  }
  sockaddr_in6 a6{};
  if (inet_pton(AF_INET6, h.c_str(), &a6.sin6_addr) == 1) {
    a6.sin6_family = AF_INET6;
    return public_ip_address(reinterpret_cast<const sockaddr*>(&a6));
  }
  if (h.find('.') == std::string::npos) return false;  // "localhost", "router"
  for (const char* suffix : {".localhost", ".local", ".lan", ".internal", ".home.arpa"})
    if (ends_with(h, suffix)) return false;
  return true;
}

void ws_mark(WsShared* st, bool open, bool closed) {
  {
    std::lock_guard<std::mutex> lock(st->m);
    if (open) st->open = true;
    if (closed) st->closed = true;
  }
  st->cv.notify_all();
}

EM_BOOL ws_on_open(int, const EmscriptenWebSocketOpenEvent*, void* user) {
  ws_mark(static_cast<WsShared*>(user), true, false);
  return EM_TRUE;
}

EM_BOOL ws_on_error(int, const EmscriptenWebSocketErrorEvent*, void* user) {
  ws_mark(static_cast<WsShared*>(user), false, true);
  return EM_TRUE;
}

EM_BOOL ws_on_close(int, const EmscriptenWebSocketCloseEvent*, void* user) {
  ws_mark(static_cast<WsShared*>(user), false, true);
  return EM_TRUE;
}

EM_BOOL ws_on_message(int, const EmscriptenWebSocketMessageEvent* e, void* user) {
  if (!e->isText || !e->data) return EM_TRUE;  // relays speak text frames only
  auto* st = static_cast<WsShared*>(user);
  // Text arrives as UTF-8 with its NUL terminator counted in numBytes.
  const size_t n = e->numBytes > 0 ? static_cast<size_t>(e->numBytes) - 1 : 0;
  {
    std::lock_guard<std::mutex> lock(st->m);
    st->msgs.emplace_back(reinterpret_cast<const char*>(e->data), n);
  }
  st->cv.notify_all();
  return EM_TRUE;
}

bool ws_connect(WsConn& c, const std::string& url, std::string* err,
                bool public_only = false) {
  std::string host, path;
  int port = 443;
  if (!parse_wss_url(url, host, path, port)) {
    if (err) *err = "bad relay URL (need wss://)";
    return false;
  }
  if (public_only && !public_relay_host(host)) {
    if (err) *err = "automatic discovery skips private/local relay " + host;
    return false;
  }
  EmscriptenWebSocketCreateAttributes attr;
  emscripten_websocket_init_create_attributes(&attr);
  attr.url = url.c_str();
  attr.protocols = nullptr;
  attr.createOnMainThread = EM_TRUE;
  const EMSCRIPTEN_WEBSOCKET_T ws = emscripten_websocket_new(&attr);
  if (ws <= 0) {
    if (err) *err = "WebSocket could not start for " + host;
    return false;
  }
  c.ws = ws;
  WsShared* st = c.st.get();
  const pthread_t kMain = EM_CALLBACK_THREAD_CONTEXT_MAIN_RUNTIME_THREAD;
  emscripten_websocket_set_onopen_callback_on_thread(ws, st, ws_on_open, kMain);
  emscripten_websocket_set_onerror_callback_on_thread(ws, st, ws_on_error, kMain);
  emscripten_websocket_set_onclose_callback_on_thread(ws, st, ws_on_close, kMain);
  emscripten_websocket_set_onmessage_callback_on_thread(ws, st, ws_on_message, kMain);
  // Each call above is a separate trip to the main thread; the socket may
  // have opened (or failed) before its callback was attached.
  unsigned short state = 0;
  if (emscripten_websocket_get_ready_state(ws, &state) == EMSCRIPTEN_RESULT_SUCCESS)
    ws_mark(st, state == 1, state >= 2);
  std::unique_lock<std::mutex> lock(st->m);
  st->cv.wait_for(lock, std::chrono::seconds(8), [st] { return st->open || st->closed; });
  if (st->open && !st->closed) return true;
  lock.unlock();
  // The browser does not say why (DNS, TLS, refused upgrade look alike).
  if (err) *err = "connect failed " + host;
  c.close();
  return false;
}

bool ws_send_text(WsConn& c, std::string_view text) {
  if (c.ws <= 0) return false;
  {
    std::lock_guard<std::mutex> lock(c.st->m);
    if (c.st->closed) return false;
  }
  const std::string s(text);
  return emscripten_websocket_send_utf8_text(c.ws, s.c_str()) ==
         EMSCRIPTEN_RESULT_SUCCESS;
}

// One text message; false after 5 s of silence (the native SO_RCVTIMEO) or
// once the connection is closed and drained.
bool ws_read_text(WsConn& c, std::string& out, std::string& /*carry*/) {
  out.clear();
  if (c.ws <= 0) return false;
  WsShared* st = c.st.get();
  std::unique_lock<std::mutex> lock(st->m);
  st->cv.wait_for(lock, std::chrono::seconds(5),
                  [st] { return !st->msgs.empty() || st->closed; });
  if (st->msgs.empty()) return false;
  out = std::move(st->msgs.front());
  st->msgs.pop_front();
  return true;
}
#endif  // __EMSCRIPTEN__

std::string profile_display_name(std::string_view content,
                                 const std::string& pubkey_hex) {
  std::string name = json_str_field(content, "display_name");
  if (name.empty()) name = json_str_field(content, "displayName");
  if (name.empty()) name = json_str_field(content, "name");
  if (!name.empty()) return name;
  return short_npub(pubkey_hex);
}

std::string format_time(int64_t ts) {
  if (ts <= 0) return {};
  time_t t = static_cast<time_t>(ts);
  char buf[64];
  struct tm tm {};
#if defined(_WIN32)
  gmtime_s(&tm, &t);
#else
  gmtime_r(&t, &tm);
#endif
  if (std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M UTC", &tm) == 0)
    return {};
  return buf;
}

// Kinds shown as messages: notes, group chat (9), threads (11) and NIP-22
// comments (1111).
bool shown_kind(int kind) {
  return kind == 1 || kind == 9 || kind == 11 || kind == 1111;
}

// One kind-1 note → Message. Its spans link the header: author name →
// nostr:npub1… (the author's notes), date → nostr:note1… (the note's thread).
void add_note_message(Document& doc, NodeId thread, const NostrEvent& e,
                      const std::map<std::string, std::string>& profiles,
                      bool with_reply) {
  NodeId msg = doc.create(NodeKind::Message, thread);
  {
    Node& n = doc.get(msg);
    n.label = e.id;
    auto pit = profiles.find(e.pubkey);
    n.src = (pit != profiles.end()) ? pit->second : short_npub(e.pubkey);
    n.summary = format_time(e.created_at);
    // Only mark real in-reply-to chains; do not invent a parent for
    // independent firehose notes (that made every line say "reply to #root").
    if (with_reply && !e.reply_to.empty())
      n.alt = e.reply_to;
    std::string npub = nostr_bech32("npub", e.pubkey);
    std::string note = nostr_bech32("note", e.id);
    if (!npub.empty()) {
      InlineSpan a;
      a.kind = InlineKind::Link;
      a.text = n.src;
      a.href = "nostr:" + npub;
      n.spans.push_back(std::move(a));
      if (!note.empty() && !n.summary.empty()) {
        InlineSpan d;
        d.kind = InlineKind::Link;
        d.text = n.summary;
        d.href = "nostr:" + note;
        n.spans.push_back(std::move(d));
        // "parent" (header field 2): the parent's card when it is on
        // the page, else its thread (link_reply_targets decides).
        if (!n.alt.empty()) {
          InlineSpan r;
          r.kind = InlineKind::Link;
          r.href = "#id:" + n.alt;
          n.spans.push_back(std::move(r));
        }
      }
    }
  }
  // Body blocks are children — Message layout/serialize only walk children;
  // the Message's own spans are just the header links above.
  nostr_append_content(doc, msg, e.content.empty() ? "(empty)" : e.content,
                       e.tags, profiles);
}

// Points "parent" links whose parent is not on the page at the parent's
// own thread instead of a dead in-page anchor.
void link_reply_targets(Document& doc, NodeId thread) {
  std::set<std::string> on_page;
  for (NodeId c : doc.get(thread).children) on_page.insert(doc.get(c).label);
  for (NodeId c : doc.get(thread).children) {
    Node& m = doc.get(c);
    if (m.spans.size() < 3 || m.alt.empty() || on_page.count(m.alt)) continue;
    const std::string note = nostr_bech32("note", m.alt);
    if (!note.empty()) m.spans[2].href = "nostr:" + note;
  }
}

Document events_to_document(const std::string& root_id,
                            std::vector<NostrEvent>& events,
                            const std::map<std::string, std::string>& profiles) {
  Document doc;
  NodeId root = doc.create(NodeKind::Document);
  NodeId thread = doc.create(NodeKind::Thread, root);
  doc.get(thread).label = root_id.substr(0, 12);
  set_thread_title(doc, thread, "Nostr discussion");

  for (const auto& e : events) {
    if (e.id == root_id && shown_kind(e.kind)) {
      std::string sub = e.content;
      if (sub.size() > 72) {
        sub.resize(72);
        sub += "…";
      }
      for (char& c : sub)
        if (c == '\n' || c == '\r') c = ' ';
      set_thread_title(doc, thread, sub.empty() ? "Nostr note" : sub);
      break;
    }
  }

  std::sort(events.begin(), events.end(),
            [](const NostrEvent& a, const NostrEvent& b) {
              if (a.created_at != b.created_at)
                return a.created_at < b.created_at;
              return a.id < b.id;
            });

  for (const auto& e : events)
    if (shown_kind(e.kind))
      add_note_message(doc, thread, e, profiles, true);
  link_reply_targets(doc, thread);

  if (doc.get(thread).children.empty()) {
    NodeId msg = doc.create(NodeKind::Message, thread);
    doc.get(msg).src = "xanatoo";
    NodeId body = doc.create(NodeKind::Paragraph, msg);
    doc.append_text(body,
                    "No events returned from relays for this id.\n"
                    "The note may be rare, or relays may be unreachable.");
  }

  NodeId foot = doc.create(NodeKind::Paragraph, root);
  doc.append_text(foot,
                  "Nostr · read-only · Ctrl+L to open another note1/nevent1/npub1");
  return doc;
}

// An author's recent notes, newest first, under their profile.
Document author_feed_document(const std::string& pubkey,
                              std::vector<NostrEvent>& events,
                              std::map<std::string, std::string> profiles) {
  const NostrEvent* profile = nullptr;
  for (const auto& e : events)
    if (e.kind == 0 && e.pubkey == pubkey &&
        (!profile || e.created_at > profile->created_at))
      profile = &e;
  std::string about, nip05;
  if (profile) {
    profiles[pubkey] = profile_display_name(profile->content, pubkey);
    about = json_str_field(profile->content, "about");
    nip05 = json_str_field(profile->content, "nip05");
    // NIP-05: "_@domain" is the domain's root identifier.
    if (starts_with(nip05, "_@")) nip05.erase(0, 2);
  }
  const std::string name =
      profile ? profiles[pubkey] : short_npub(pubkey);

  Document doc;
  NodeId root = doc.create(NodeKind::Document);
  doc.meta.title = name;
  NodeId intro = doc.create(NodeKind::Paragraph, root);
  std::string line = nostr_bech32("npub", pubkey);
  if (!nip05.empty()) line = nip05 + "  ·  " + line;
  doc.append_text(intro, line);
  if (!about.empty()) {
    NodeId p = doc.create(NodeKind::Paragraph, root);
    doc.append_text(p, about);
  }

  NodeId thread = doc.create(NodeKind::Thread, root);
  set_thread_title(doc, thread, "Notes by " + name);

  std::sort(events.begin(), events.end(),
            [](const NostrEvent& a, const NostrEvent& b) {
              if (a.created_at != b.created_at)
                return a.created_at > b.created_at;
              return a.id < b.id;
            });
  // Parents of replies are not in the feed; the date link opens the thread.
  for (const auto& e : events)
    if (e.kind == 1 && e.pubkey == pubkey)
      add_note_message(doc, thread, e, profiles, false);

  if (doc.get(thread).children.empty()) {
    NodeId msg = doc.create(NodeKind::Message, thread);
    doc.get(msg).src = "xanatoo";
    NodeId body = doc.create(NodeKind::Paragraph, msg);
    doc.append_text(body, "No notes returned from relays for this author.");
  }

  NodeId foot = doc.create(NodeKind::Paragraph, root);
  doc.append_text(foot,
                  "Nostr · read-only · Ctrl+L to open another note1/nevent1/npub1");
  return doc;
}

std::vector<std::string> default_relays() {
  // Ordered by general reliability; flaky hosts last (or omitted).
  return {
      "wss://nos.lol",
      "wss://relay.damus.io",
      "wss://relay.primal.net",
      "wss://nostr.bitcoiner.social",
      "wss://relay.snort.social",
      "wss://nostr.wine",
      // nostr.band often refuses or times out from some networks — try late
      "wss://relay.nostr.band",
  };
}

void collect_ws_events(WsConn& c, std::map<std::string, NostrEvent>& by_id,
                       int timeout_sec, std::string_view relay,
                       std::string_view verified_relay_self = {}) {
  // Seed from any bytes left after the HTTP upgrade (first WS frames).
  std::string carry = std::move(c.carry);
  std::vector<std::string> downloaded;
  auto deadline =
      std::chrono::steady_clock::now() + std::chrono::seconds(timeout_sec);
  while (std::chrono::steady_clock::now() < deadline) {
    std::string msg;
    if (!ws_read_text(c, msg, carry)) break;
    if (msg.find("\"EOSE\"") != std::string::npos) break;
    if (msg.find("\"EVENT\"") == std::string::npos) continue;
    size_t brace = msg.find('{');
    if (brace == std::string::npos) continue;
    size_t endb = msg.rfind('}');
    if (endb == std::string::npos || endb <= brace) continue;
    const std::string raw = msg.substr(brace, endb - brace + 1);
    if (nostr_verify_event(raw) == NostrVerification::Invalid) continue;
    NostrEvent ev;
    if (!parse_event_json(raw, ev)) continue;
    downloaded.push_back(raw);
    by_id.insert_or_assign(ev.id, std::move(ev));
  }
  // Persist every received event kind, including profile events and duplicates
  // from different relays (the DB deduplicates by id and records source).
  nostr_cache_events(downloaded, relay, verified_relay_self);
}

// A NIP-11 response is authoritative only when its HTTPS certificate chain
// AND hostname were verified. The ordinary WSS transport currently does not
// validate certificates; the event's independent BIP-340 signature supplies
// the second check required for relay-issued group metadata.
struct RelayNip11Probe {
  std::string verified_self;
  std::string status;
};

RelayNip11Probe probe_relay_nip11(std::string_view relay, bool public_only) {
  RelayNip11Probe probe;
  const std::string url = nostr_nip11_url(relay);
  if (url.empty()) {
    probe.status = "invalid HTTPS NIP-11 URL";
    return probe;
  }
  std::string err;
  const auto response = https_request("GET", url, "Xanatoo/0.1 (NIP-11)",
      "Accept: application/nostr+json\r\n", {}, &err,
      HttpRequestSecurity{.verify_tls = true, .public_only = public_only,
                          .require_https = true,
                          .max_response_bytes = 256 * 1024});
  if (!response) {
    probe.status = "NIP-11 unavailable (" + err + ")";
    return probe;
  }
  if (response->status != 200) {
    probe.status = "NIP-11 " + http_status_error(response->status);
    return probe;
  }
  auto info = nostr_parse_nip11(response->body);
  if (!info) {
    probe.status = "NIP-11 returned invalid relay JSON";
    return probe;
  }
  probe.verified_self = info->relay_self;
  probe.status = info->advertises_nip29 ? "NIP-29 advertised" :
                                            "NIP-29 not advertised";
  probe.status += probe.verified_self.empty() ? "; no valid NIP-11 self key" :
                                                "; verified NIP-11 self key";
  return probe;
}

void query_relay(const std::string& relay, const std::string& event_id,
                 std::map<std::string, NostrEvent>& by_id, std::string* last_err) {
  WsConn c;
  std::string err;
  if (!ws_connect(c, relay, &err)) {
    if (last_err) *last_err = err;
    return;
  }
  std::string sub = "xanatoo";
  std::string req =
      std::string("[\"REQ\",\"") + sub + "\"," +
      "{\"ids\":[\"" + event_id + "\"]}," +
      "{\"kinds\":[1,9,11,1111],\"#e\":[\"" + event_id + "\"],\"limit\":80}," +
      "{\"kinds\":[1111],\"#E\":[\"" + event_id + "\"],\"limit\":80}," +
      "{\"kinds\":[9],\"#q\":[\"" + event_id + "\"],\"limit\":40}]";
  if (!ws_send_text(c, req)) {
    if (last_err) *last_err = "WS send failed";
    return;
  }
  collect_ws_events(c, by_id, 5, relay);
  ws_send_text(c, std::string("[\"CLOSE\",\"") + sub + "\"]");
}

void query_recent(const std::string& relay,
                  std::map<std::string, NostrEvent>& by_id, std::string* last_err) {
  WsConn c;
  std::string err;
  if (!ws_connect(c, relay, &err)) {
    if (last_err) *last_err = err;
    return;
  }
  std::string sub = "recent";
  // Newest kind-1 notes from this relay (firehose sample for nostr:recent).
  std::string req = std::string("[\"REQ\",\"") + sub +
                    "\",{\"kinds\":[1],\"limit\":25}]";
  if (!ws_send_text(c, req)) {
    if (last_err) *last_err = "WS send failed";
    return;
  }
  collect_ws_events(c, by_id, 6, relay);
  ws_send_text(c, std::string("[\"CLOSE\",\"") + sub + "\"]");
}

// JSON-quote untrusted group IDs before putting them into NIP-01 REQ filters.
std::string quote_nostr_filter(std::string_view s) {
  constexpr char hex[] = "0123456789abcdef";
  std::string out = "\"";
  for (unsigned char c : s) {
    if (c == '"' || c == '\\') {
      out.push_back('\\');
      out.push_back(static_cast<char>(c));
    } else if (c < 0x20) {
      out += "\\u00";
      out.push_back(hex[c >> 4]);
      out.push_back(hex[c & 15]);
    } else {
      out.push_back(static_cast<char>(c));
    }
  }
  return out + '"';
}

void query_group_metadata(const std::string& relay,
                          std::map<std::string, NostrEvent>& by_id,
                          std::string* last_err, std::string_view relay_self,
                          bool public_only = false) {
  WsConn c;
  std::string err;
  if (!ws_connect(c, relay, &err, public_only)) {
    if (last_err) *last_err = err;
    return;
  }
  const std::string req =
      "[\"REQ\",\"xanatoo-groups\",{\"kinds\":[39000],\"limit\":250}]";
  if (!ws_send_text(c, req)) {
    if (last_err) *last_err = "WS send failed";
    return;
  }
  collect_ws_events(c, by_id, 7, relay, relay_self);
  ws_send_text(c, "[\"CLOSE\",\"xanatoo-groups\"]");
}

void query_group_lists(const std::string& relay,
                       std::map<std::string, NostrEvent>& by_id,
                       std::string* last_err) {
  WsConn c;
  std::string err;
  if (!ws_connect(c, relay, &err)) {
    if (last_err) *last_err = err;
    return;
  }
  // These are voluntarily published public NIP-51 lists. They help find
  // group *hosts*, not group membership or authoritative group metadata.
  if (!ws_send_text(c,
      "[\"REQ\",\"xanatoo-group-lists\",{\"kinds\":[10009],\"limit\":100}]")) {
    if (last_err) *last_err = "WS send failed";
    return;
  }
  collect_ws_events(c, by_id, 4, relay);
  ws_send_text(c, "[\"CLOSE\",\"xanatoo-group-lists\"]");
}

void query_group_timeline(const std::string& relay, std::string_view group_id,
                          std::map<std::string, NostrEvent>& by_id,
                          std::string* last_err, std::string_view relay_self) {
  WsConn c;
  std::string err;
  if (!ws_connect(c, relay, &err)) {
    if (last_err) *last_err = err;
    return;
  }
  const std::string gid = quote_nostr_filter(group_id);
  const std::string req = "[\"REQ\",\"xanatoo-group\","
      "{\"kinds\":[39000],\"#d\":[" + gid + "],\"limit\":5},"
      "{\"kinds\":[1,9,11,1111],\"#h\":[" + gid + "],\"limit\":100}]";
  if (!ws_send_text(c, req)) {
    if (last_err) *last_err = "WS send failed";
    return;
  }
  collect_ws_events(c, by_id, 7, relay, relay_self);
  ws_send_text(c, "[\"CLOSE\",\"xanatoo-group\"]");
}

void query_author(const std::string& relay, const std::string& pubkey,
                  std::map<std::string, NostrEvent>& by_id, std::string* last_err) {
  WsConn c;
  std::string err;
  if (!ws_connect(c, relay, &err)) {
    if (last_err) *last_err = err;
    return;
  }
  std::string sub = "author";
  // Profile (kind 0) + newest notes (kind 1) of one pubkey.
  std::string req = std::string("[\"REQ\",\"") + sub + "\"," +
                    "{\"kinds\":[0],\"authors\":[\"" + pubkey + "\"],\"limit\":1}," +
                    "{\"kinds\":[1],\"authors\":[\"" + pubkey + "\"],\"limit\":40}]";
  if (!ws_send_text(c, req)) {
    if (last_err) *last_err = "WS send failed";
    return;
  }
  collect_ws_events(c, by_id, 6, relay);
  ws_send_text(c, std::string("[\"CLOSE\",\"") + sub + "\"]");
}

void query_profiles(const std::string& relay,
                    const std::vector<std::string>& pubkeys,
                    std::map<std::string, std::string>& profiles,
                    std::string* last_err) {
  if (pubkeys.empty()) return;
  WsConn c;
  std::string err;
  if (!ws_connect(c, relay, &err)) {
    if (last_err) *last_err = err;
    return;
  }
  std::string authors;
  for (size_t i = 0; i < pubkeys.size() && i < 40; ++i) {
    if (i) authors += ",";
    authors += "\"" + pubkeys[i] + "\"";
  }
  std::string sub = "prof";
  std::string req = std::string("[\"REQ\",\"") + sub +
                    "\",{\"kinds\":[0],\"authors\":[" + authors +
                    "],\"limit\":40}]";
  if (!ws_send_text(c, req)) return;
  std::map<std::string, NostrEvent> tmp;
  collect_ws_events(c, tmp, 4, relay);
  ws_send_text(c, std::string("[\"CLOSE\",\"") + sub + "\"]");
  for (auto& kv : tmp) {
    if (kv.second.kind != 0) continue;
    profiles[kv.second.pubkey] =
        profile_display_name(kv.second.content, kv.second.pubkey);
  }
}

bool parse_group_address(std::string_view addr, std::string& relay,
                         std::string& group_id) {
  if (addr.substr(0, 6) != "group@") return false;
  addr.remove_prefix(6);
  const size_t pos = addr.find('.');
  if (pos == std::string_view::npos || pos == 0 ||
      pos > 1024 || pos % 2 != 0 ||
      addr.size() - pos - 1 == 0 || addr.size() - pos - 1 > 512 ||
      (addr.size() - pos - 1) % 2 != 0) return false;
  const auto decode_hex = [](std::string_view encoded,
                             std::string& decoded) -> bool {
    decoded.clear();
    for (size_t i = 0; i < encoded.size(); i += 2) {
      const auto digit = [](unsigned char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return -1;
      };
      const int hi = digit(encoded[i]), lo = digit(encoded[i + 1]);
      if (hi < 0 || lo < 0) return false;
      const unsigned char c = static_cast<unsigned char>(hi * 16 + lo);
      if (c < 0x20 || c == 0x7f) return false;
      decoded.push_back(static_cast<char>(c));
    }
    return true;
  };
  std::string decoded_relay;
  if (!decode_hex(addr.substr(0, pos), decoded_relay) ||
      !decode_hex(addr.substr(pos + 1), group_id)) return false;
  relay = normalize_relay_url(decoded_relay);
  return relay.rfind("wss://", 0) == 0 && relay.size() <= 512 &&
         !group_id.empty();
}

struct GroupRelayProbe {
  std::string relay;
  std::string result;
};

Document group_directory_document(std::string_view relay_filter,
                                  const std::vector<GroupRelayProbe>& probes,
                                  std::string_view list_lookup) {
  Document doc;
  NodeId root = doc.create(NodeKind::Document);
  doc.meta.title = "Nostr groups (observed)";
  const auto groups = nostr_cached_groups(relay_filter, 500);
  NodeId intro = doc.create(NodeKind::Paragraph, root);
  doc.append_text(intro,
      "NIP-29 relay-based groups from the local cache. A group is identified "
      "by its hosting relay AND group ID. [relay] means a verified event "
      "signature matches the master key advertised by the relay over "
      "certificate-checked NIP-11 HTTPS. [sig] alone does not prove relay "
      "authorship; [hash] only checks event integrity.");
  if (!list_lookup.empty()) {
    NodeId p = doc.create(NodeKind::Paragraph, root);
    doc.append_text(p, std::string("Public NIP-51 list lookup: ") +
                      std::string(list_lookup));
  }
  if (!probes.empty()) {
    NodeId report = doc.create(NodeKind::Paragraph, root);
    doc.append_text(report, "Discovery searched " +
        std::to_string(probes.size()) + " relay(s). Individual results:");
    for (const auto& probe : probes) {
      NodeId p = doc.create(NodeKind::Paragraph, root);
      doc.append_text(p, probe.relay + " · " + probe.result);
    }
  }
  int shown = 0;
  for (const auto& group : groups) {
    if (!relay_filter.empty() && group.relay != relay_filter) continue;
    const std::string href = nostr_group_ref(group.relay, group.group_id);
    if (href.empty()) continue;
    NodeId p = doc.create(NodeKind::Paragraph, root);
    InlineSpan link;
    link.kind = InlineKind::Link;
    link.href = href;
    link.text = group.name.empty() ? group.group_id : group.name;
    doc.get(p).spans.push_back(std::move(link));
    doc.append_text(p, std::string(group.relay_master_verified ? " [relay]" :
        group.metadata_verification == 2 ? " [sig]" :
        group.metadata_verification == 1 ? " [hash]" : " [?]") +
                    " · " + group.relay + " · " +
                    std::to_string(group.message_count) + " observed messages");
    ++shown;
  }
  if (!shown) {
    NodeId p = doc.create(NodeKind::Paragraph, root);
    doc.append_text(p,
        "No group metadata found in the local cache. This relay may not support "
        "NIP-29, may hide groups, or may be unreachable.");
  }
  return doc;
}

Document group_timeline_document(std::string_view relay, std::string_view group_id,
                                 std::map<std::string, NostrEvent>& by_id) {
  Document doc;
  NodeId root = doc.create(NodeKind::Document);
  std::string name(group_id);
  std::string metadata_status = "no relay-authenticated metadata in cache";
  for (const auto& group : nostr_cached_groups({}, 500)) {
    if (group.relay == relay && group.group_id == group_id) {
      if (!group.name.empty()) name = group.name;
      metadata_status = group.relay_master_verified ?
          "metadata signed by HTTPS NIP-11 relay master" :
          "metadata not authenticated against the relay master";
      break;
    }
  }
  doc.meta.title = name;
  NodeId intro = doc.create(NodeKind::Paragraph, root);
  doc.append_text(intro, "NIP-29 group " + std::string(group_id) +
                  " · hosted by " + std::string(relay) +
                  " · " + metadata_status +
                  ". Membership and moderation still belong to the relay.");
  NodeId thread = doc.create(NodeKind::Thread, root);
  set_thread_title(doc, thread, name + " · observed group messages");
  std::vector<NostrEvent> events;
  for (auto& kv : by_id) {
    auto& e = kv.second;
    if (!shown_kind(e.kind)) continue;
    const auto h = std::find_if(e.tags.begin(), e.tags.end(), [&](const auto& t) {
      return t.size() > 1 && t[0] == "h" && t[1] == group_id;
    });
    if (h != e.tags.end()) events.push_back(e);
  }
  std::sort(events.begin(), events.end(), [](const auto& a, const auto& b) {
    return a.created_at == b.created_at ? a.id < b.id :
           a.created_at < b.created_at;
  });
  const std::map<std::string, std::string> no_profiles;
  for (const auto& e : events)
    add_note_message(doc, thread, e, no_profiles, true);
  link_reply_targets(doc, thread);
  if (events.empty()) {
    NodeId p = doc.create(NodeKind::Paragraph, root);
    doc.append_text(p,
        "No locally observed public messages for this group. The relay may "
        "restrict access or its messages may not have been retrieved yet.");
  }
  return doc;
}

}  // namespace

std::optional<Document> nostr_fetch_thread(std::string_view ref,
                                           std::string* err) {
  std::string stripped = strip_nostr_prefix(ref);
  std::string low = ascii_lower(stripped);
  if (starts_with(low, "naddr1")) {
    if (err) *err = "Nostr addressable events (naddr) are unsupported";
    return std::nullopt;
  }
  if (low == "messages") {
    if (err) *err = "Unlock the active Nostr account (Identities → Nostr) to read its messages";
    return std::nullopt;
  }
  const bool groups_mode = low == "groups" || low.rfind("groups@", 0) == 0;
  const bool group_mode = low.rfind("group@", 0) == 0;
  if (groups_mode || group_mode) {
    std::string group_relay, group_id;
    if (group_mode) {
      if (!parse_group_address(stripped, group_relay, group_id)) {
        if (err) *err = "invalid relay-scoped NIP-29 group address";
        return std::nullopt;
      }
    } else if (low.rfind("groups@", 0) == 0) {
      group_relay = normalize_relay_url(stripped.substr(7));
      if (group_relay.empty() && !stripped.substr(7).empty()) {
        if (err) *err = "Invalid Nostr relay address (enter a hostname or wss:// URL)";
        return std::nullopt;
      }
    }
    std::vector<std::string> relays;
    std::string list_lookup;
    constexpr size_t kMaxAutoGroupRelays = 5;
    const auto add_relay = [&](std::string_view hint) {
      if (relays.size() >= kMaxAutoGroupRelays) return;
      const std::string normalized = normalize_relay_url(std::string(hint));
      if (!normalized.empty() &&
          std::find(relays.begin(), relays.end(), normalized) == relays.end())
        relays.push_back(normalized);
    };
    if (!group_relay.empty()) {
      add_relay(group_relay);
    } else {
      // Prefer hosts already seen serving groups. On a fresh installation,
      // bootstrap with real NIP-29 relay implementations (not general relays).
      for (const auto& known : nostr_cached_group_relays(2)) add_relay(known);
      add_relay("wss://relay.groups.nip29.com");
      add_relay("wss://public.obelisk.ar");

      const auto collect_hints = [&](const NostrEvent& event) {
        if (event.kind != 10009) return;
        for (const auto& hint : nostr_group_list_relay_hints(event.tags))
          add_relay(hint);
      };
      for (const auto& raw : nostr_cached_group_lists_json()) {
        if (nostr_verify_event(raw) == NostrVerification::Invalid) continue;
        NostrEvent ev;
        if (parse_event_json(raw, ev)) collect_hints(ev);
      }
      if (relays.size() < kMaxAutoGroupRelays) {
        // A single public list query can reveal group relay addresses that
        // we would never find by asking ordinary relays for kind:39000.
        std::map<std::string, NostrEvent> lists;
        std::string list_err;
        query_group_lists(default_relays().front(), lists, &list_err);
        if (!list_err.empty())
          std::cerr << "Nostr group-list discovery: " << list_err << "\n";
        list_lookup = default_relays().front() + " · " +
            (list_err.empty() ? std::to_string(lists.size()) +
             " validated public lists" : "failed: " + list_err);
        for (const auto& [id, event] : lists) collect_hints(event);
      }
    }
    std::map<std::string, NostrEvent> observed;
    std::vector<GroupRelayProbe> probes;
    for (const auto& relay : relays) {
      if (probes.size() >= (group_relay.empty() ? kMaxAutoGroupRelays : 1)) break;
      std::string one_err;
      const bool public_only = group_relay.empty();
      const auto nip11 = probe_relay_nip11(relay, public_only);
      const size_t before = observed.size();
      if (group_mode)
        query_group_timeline(relay, group_id, observed, &one_err,
                             nip11.verified_self);
      else
        query_group_metadata(relay, observed, &one_err,
                             nip11.verified_self, public_only);
      if (!one_err.empty()) std::cerr << "Nostr group: " << one_err << "\n";
      probes.push_back({relay, (one_err.empty() ?
          std::to_string(observed.size() - before) + " new validated events" :
          "failed: " + one_err) + " · " + nip11.status});
      // For group timelines, messages are scoped to exactly one relay.
      if (group_mode) break;
    }
    if (group_mode) {
      for (const auto& raw : nostr_cached_group_json(group_relay, group_id)) {
        if (nostr_verify_event(raw) == NostrVerification::Invalid) continue;
        NostrEvent ev;
        if (parse_event_json(raw, ev)) observed.try_emplace(ev.id, std::move(ev));
      }
      return group_timeline_document(group_relay, group_id, observed);
    }
    // This document is also usable offline; the Explorer provides richer
    // searching, per-relay counts and a click-through to a group timeline.
    return group_directory_document(group_relay, probes, list_lookup);
  }
  const bool recent_mode =
      (low == "recent" || low == "firehose" || low == "latest");

  std::vector<std::string> hint_relays;
  std::optional<std::string> id;
  std::optional<std::string> author;
  if (!recent_mode) {
    author = nostr_decode_pubkey(ref, &hint_relays);
    if (!author) id = nostr_decode_event_id(ref, &hint_relays);
    if (!author && !id) {
      if (err)
        *err = "Expected a note1, nevent1, npub1, nprofile1, hex event ID, or nostr:recent";
      return std::nullopt;
    }
  }

  std::vector<std::string> relays;
  auto add_relay = [&](std::string r) {
    r = normalize_relay_url(std::move(r));
    if (r.empty()) return;
    if (std::find(relays.begin(), relays.end(), r) == relays.end())
      relays.push_back(std::move(r));
  };
  for (const auto& r : hint_relays) add_relay(r);
  for (const auto& r : default_relays()) add_relay(r);

  std::map<std::string, NostrEvent> by_id;
  std::vector<std::string> failures;
  int tried = 0;
  for (const auto& r : relays) {
    if (tried >= 5) break;
    ++tried;
    std::string one_err;
    size_t before = by_id.size();
    if (recent_mode)
      query_recent(r, by_id, &one_err);
    else if (author)
      query_author(r, *author, by_id, &one_err);
    else
      query_relay(r, *id, by_id, &one_err);
    if (by_id.size() > before) {
      std::cerr << "Nostr: got " << (by_id.size() - before)
                << " event(s) from " << r << "\n";
    } else if (!one_err.empty()) {
      failures.push_back(one_err);
      std::cerr << "Nostr: " << one_err << "\n";
    }
    if (recent_mode && by_id.size() >= 15) break;
    if (author && by_id.size() >= 20) break;
    if (!recent_mode && id && by_id.count(*id) && by_id.size() >= 3) break;
  }

  // Local-first history is useful even when a relay has pruned old events.
  // On total network failure it is also an offline fallback. The source is
  // explicitly a *cache*, never a proof of event signature or identity.
  const bool got_live_events = !by_id.empty();
  std::vector<std::string> cached = recent_mode ? nostr_cached_recent_json() :
      author ? nostr_cached_author_json(*author) :
      nostr_cached_thread_json(*id);
  if (!recent_mode || by_id.empty()) {
    for (const std::string& raw : cached) {
      if (nostr_verify_event(raw) == NostrVerification::Invalid) continue;
      NostrEvent e;
      if (parse_event_json(raw, e)) by_id.try_emplace(e.id, std::move(e));
    }
  }

  if (by_id.empty()) {
    if (err) {
      if (recent_mode) {
        *err = "no recent notes from " + std::to_string(tried) + " relay(s)";
      } else if (author) {
        *err = "no notes or profile for this author on " +
               std::to_string(tried) + " relay(s)";
      } else {
        *err = "note not found on " + std::to_string(tried) +
               " relay(s) (id may be old or rare — try nostr:recent)";
      }
      if (!failures.empty()) {
        *err += " — ";
        *err += failures.front();
        if (failures.size() > 1)
          *err += " (+" + std::to_string(failures.size() - 1) + " more)";
      }
    }
    return std::nullopt;
  }

  std::string root_id =
      (recent_mode || author) ? by_id.begin()->second.id : *id;
  if (recent_mode) {
    // Prefer the newest event as the "thread" root for the firehose view.
    int64_t best_t = -1;
    for (const auto& kv : by_id) {
      if (kv.second.kind == 1 && kv.second.created_at >= best_t) {
        best_t = kv.second.created_at;
        root_id = kv.second.id;
      }
    }
  }

  // Names for note authors and for users mentioned in the notes; an author
  // feed already carries its author's profile.
  std::vector<std::string> pubkeys;
  std::set<std::string> seen_pk;
  if (author) seen_pk.insert(*author);
  for (const auto& kv : by_id) {
    if (seen_pk.insert(kv.second.pubkey).second)
      pubkeys.push_back(kv.second.pubkey);
    for (auto& pk : nostr_mentioned_pubkeys(kv.second.content))
      if (seen_pk.insert(pk).second) pubkeys.push_back(std::move(pk));
  }
  std::map<std::string, std::string> profiles;
  for (const auto& pk : pubkeys) {
    const auto local = nostr_cached_people(pk, 1);
    if (!local.empty() && local[0].pubkey == pk && !local[0].name.empty())
      profiles[pk] = local[0].name;
  }
  std::string prof_err;
  if (got_live_events) {
    for (const auto& r : relays) {
      if (r.rfind("wss://", 0) != 0) continue;
      query_profiles(r, pubkeys, profiles, &prof_err);
      if (profiles.size() >= pubkeys.size()) break;
    }
  }

  std::vector<NostrEvent> events;
  events.reserve(by_id.size());
  for (auto& kv : by_id) events.push_back(std::move(kv.second));

  if (author) return author_feed_document(*author, events, profiles);
  Document doc = events_to_document(root_id, events, profiles);
  if (recent_mode) {
    // Clarify this is a sample firehose, not a single conversation.
    NodeId root = doc.root;
    if (root != INVALID_NODE) {
      for (NodeId c : doc.get(root).children) {
        if (doc.get(c).kind == NodeKind::Thread) {
          set_thread_title(doc, c, "Recent public notes (firehose sample)");
          doc.get(c).label = "recent";
          break;
        }
      }
    }
  }
  return doc;
}


std::vector<std::string> nostr_publish_relays() {
  // The steadier general relays; each keeps its own copy.
  auto all = default_relays();
  all.resize(std::min<size_t>(all.size(), 5));
  return all;
}

namespace {

// ["OK","<id>",true|false,"<message>"] for `id`: true when it is one.
bool parse_ok(std::string_view msg, std::string_view id,
              NostrPublishResult& out) {
  size_t p = msg.find("\"OK\"");
  if (p == std::string_view::npos) return false;
  p = msg.find(id, p);
  if (p == std::string_view::npos) return false;
  p += id.size() + 1;  // closing quote
  while (p < msg.size() && (msg[p] == ',' || msg[p] == ' ')) ++p;
  out.accepted = msg.compare(p, 4, "true") == 0;
  const size_t q = msg.find('"', p);
  if (q != std::string_view::npos) {
    const size_t end = msg.rfind('"');
    if (end > q) out.message = json_unescape(msg.substr(q + 1, end - q - 1));
  }
  return true;
}

NostrPublishResult publish_to(const std::string& relay,
                              const std::string& event_json,
                              const std::string& id) {
  NostrPublishResult r;
  r.relay = relay;
  WsConn c;
  std::string err;
  if (!ws_connect(c, relay, &err)) {
    r.message = err.empty() ? "cannot connect" : err;
    return r;
  }
  if (!ws_send_text(c, "[\"EVENT\"," + event_json + "]")) {
    r.message = "send failed";
    c.close();
    return r;
  }
  std::string carry = std::move(c.carry);
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
  bool answered = false;
  while (!answered && std::chrono::steady_clock::now() < deadline) {
    std::string msg;
    if (!ws_read_text(c, msg, carry)) break;
    if (parse_ok(msg, id, r)) answered = true;
    else if (msg.find("\"NOTICE\"") != std::string::npos && r.message.empty())
      r.message = msg;
  }
  if (!answered && r.message.empty()) r.message = "no answer";
  c.close();
  return r;
}

}  // namespace

std::vector<NostrPublishResult> nostr_publish(std::string_view event_json,
                                              std::vector<std::string> relays) {
  if (relays.empty()) relays = nostr_publish_relays();
  const std::string ev(event_json);
  const std::string id = ascii_lower(json_str_field(json_top_level(ev), "id"));
  std::vector<NostrPublishResult> out(relays.size());
  std::vector<std::thread> workers;
  for (size_t i = 0; i < relays.size(); ++i)
    workers.emplace_back([&, i] {
      try {
        out[i] = publish_to(relays[i], ev, id);
      } catch (...) {
        out[i].relay = relays[i];
        out[i].message = "failed";
      }
    });
  for (auto& w : workers) w.join();
  // Our own note belongs in the local catalogue like any fetched one.
  for (const auto& r : out)
    if (r.accepted) {
      nostr_cache_events({ev}, r.relay);
      break;
    }
  return out;
}

std::vector<NostrPublishResult> nostr_reply(std::string_view parent_id,
                                            std::string_view text,
                                            const std::string& secret_hex,
                                            std::string_view page,
                                            std::string* event_id,
                                            std::string* err) {
  auto fail = [&](std::string msg) {
    if (err) *err = std::move(msg);
    return std::vector<NostrPublishResult>{};
  };
  const std::string id = ascii_lower(parent_id);
  if (!is_hex64(id)) return fail("not a Nostr event");
  // A NIP-29 group lives on its relay: look there and post only there.
  std::string group_relay, group_id;
  parse_group_address(strip_nostr_prefix(page), group_relay, group_id);
  std::vector<std::string> lookup;
  if (!group_relay.empty()) lookup.push_back(group_relay);
  for (const auto& r : default_relays())
    if (r != group_relay) lookup.push_back(r);
  NostrEvent parent;
  std::string relay = group_relay;
  bool found = false;
  const std::string cached = nostr_cached_event_json(id);
  if (!cached.empty() && parse_event_json(cached, parent) && parent.id == id) {
    found = true;
  } else {
    for (const auto& r : lookup) {
      WsConn c;
      if (!ws_connect(c, r, nullptr)) continue;
      std::map<std::string, NostrEvent> by_id;
      if (ws_send_text(c, "[\"REQ\",\"xanatoo-parent\",{\"ids\":[\"" + id +
                              "\"]}]"))
        collect_ws_events(c, by_id, 5, r);
      c.close();
      auto it = by_id.find(id);
      if (it != by_id.end()) {
        parent = it->second;
        relay = r;
        found = true;
        break;
      }
    }
  }
  if (!found) return fail("the event replied to was not found on the relays");
  const std::string self = nostr_pubkey_of(secret_hex);
  NostrReplyPlan plan =
      nostr_reply_plan(parent.kind, parent.id, parent.pubkey, parent.tags, relay, self);
  if (!plan.kind) return fail(plan.error);
  for (const auto& pk : nostr_mentioned_pubkeys(text))
    if (std::none_of(plan.tags.begin(), plan.tags.end(), [&](const auto& t) {
          return t.size() >= 2 && t[0] == "p" && t[1] == pk;
        }))
      plan.tags.push_back({"p", pk});
  const bool in_group = std::any_of(plan.tags.begin(), plan.tags.end(),
                                    [](const auto& t) { return t[0] == "h"; });
  if (in_group && relay.empty())
    return fail("the group's relay is unknown (reply from the group page)");
  const std::string ev = nostr_sign_event(
      secret_hex, plan.kind, text, plan.tags,
      static_cast<int64_t>(std::time(nullptr)));
  if (ev.empty()) return fail("the reply could not be signed");
  if (event_id) *event_id = ascii_lower(json_str_field(json_top_level(ev), "id"));
  return in_group ? nostr_publish(ev, {relay}) : nostr_publish(ev);
}

namespace {

// The newest kind-10050 list of `pubkey` among the default relays.
std::vector<std::string> dm_inbox_relays(const std::string& pubkey) {
  auto relays = default_relays();
  relays.resize(std::min<size_t>(relays.size(), 6));
  std::vector<std::map<std::string, NostrEvent>> found(relays.size());
  std::vector<std::thread> workers;
  const std::string req = "[\"REQ\",\"xanatoo-inbox\",{\"kinds\":[10050],\"authors\":[\"" +
                          pubkey + "\"],\"limit\":1}]";
  for (size_t i = 0; i < relays.size(); ++i)
    workers.emplace_back([&, i] {
      try {
        WsConn c;
        if (!ws_connect(c, relays[i], nullptr)) return;
        if (ws_send_text(c, req)) collect_ws_events(c, found[i], 5, relays[i]);
        c.close();
      } catch (...) {
      }
    });
  for (auto& w : workers) w.join();
  const NostrEvent* best = nullptr;
  for (const auto& by_id : found)
    for (const auto& [id, ev] : by_id)
      if (ev.kind == 10050 && ev.pubkey == pubkey &&
          (!best || ev.created_at > best->created_at))
        best = &ev;
  return best ? nostr_dm_relay_tags(best->tags) : std::vector<std::string>{};
}

}  // namespace

std::vector<NostrPublishResult> nostr_send_dm(std::string_view recipient_hex,
                                              std::string_view text,
                                              const std::string& secret_hex,
                                              std::string* err) {
  auto fail = [&](std::string msg) {
    if (err) *err = std::move(msg);
    return std::vector<NostrPublishResult>{};
  };
  const std::string to = ascii_lower(recipient_hex);
  if (!is_hex64(to)) return fail("not a Nostr public key");
  // NIP-17: no inbox list means their client does not read these yet.
  const auto inbox = dm_inbox_relays(to);
  if (inbox.empty())
    return fail("they publish no DM inbox relays (kind 10050), so their "
                "client would not see the message");
  const auto wraps = nostr_dm_wrap(secret_hex, to, text,
                                   static_cast<int64_t>(std::time(nullptr)));
  if (wraps.empty()) return fail("the message could not be encrypted");
  // Our own copy, for our other clients: our inbox, else the usual relays.
  std::thread own;
  if (wraps.size() > 1)
    own = std::thread([ev = wraps[1].event, self = wraps[1].pubkey] {
      try {
        auto relays = dm_inbox_relays(self);
        nostr_publish(ev, relays.empty() ? nostr_publish_relays() : relays);
      } catch (...) {
      }
    });
  auto out = nostr_publish(wraps[0].event, inbox);
  if (own.joinable()) own.join();
  return out;
}

namespace {

// The strings at the start of a relay message (["AUTH","…"], ["EOSE","…"],
// ["CLOSED","sub","reason"]), up to its first non-string element.
std::vector<std::string> relay_message_strings(std::string_view msg) {
  std::vector<std::string> out;
  size_t i = msg.find('[');
  if (i == std::string_view::npos) return out;
  ++i;
  while (out.size() < 4) {
    while (i < msg.size() && (msg[i] == ' ' || msg[i] == ',' || msg[i] == '\n' ||
                              msg[i] == '\t' || msg[i] == '\r'))
      ++i;
    if (i >= msg.size() || msg[i] != '"') break;
    size_t e = i + 1;
    while (e < msg.size() && msg[e] != '"') e += msg[e] == '\\' ? 2 : 1;
    if (e >= msg.size()) break;
    out.push_back(json_unescape(msg.substr(i + 1, e - i - 1)));
    i = e + 1;
  }
  return out;
}

struct DmRelayRead {
  std::vector<std::string> wraps;  // raw kind-1059 event JSON
  std::string status;
};

// Reads the gift wraps for `me` from one relay. Inbox relays usually hand
// them only to their recipient, so a NIP-42 AUTH challenge is answered
// (kind 22242, signed by `secret_hex`) and the request sent again.
DmRelayRead read_dm_relay(const std::string& relay, const std::string& me,
                          const std::string& secret_hex) {
  DmRelayRead out;
  WsConn c;
  std::string err;
  if (!ws_connect(c, relay, &err)) {
    std::string_view why = err;
    trim_ascii(why);
    out.status = "failed: " + (why.empty() ? std::string("no connection") : std::string(why));
    return out;
  }
  const std::string req = "[\"REQ\",\"xanatoo-dm\",{\"kinds\":[1059],\"#p\":[\"" + me +
                          "\"],\"limit\":500}]";
  if (!ws_send_text(c, req)) {
    out.status = "failed: send";
    return out;
  }
  std::string carry = std::move(c.carry);
  std::string challenge;
  bool authed = false, retried = false, done = false;
  std::string closed;
  const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(8);
  while (!done && std::chrono::steady_clock::now() < deadline) {
    std::string msg;
    if (!ws_read_text(c, msg, carry)) break;
    const auto head = relay_message_strings(msg);
    if (head.empty()) continue;
    if (head[0] == "EVENT") {
      const size_t brace = msg.find('{'), endb = msg.rfind('}');
      if (brace == std::string::npos || endb == std::string::npos || endb <= brace)
        continue;
      std::string raw = msg.substr(brace, endb - brace + 1);
      if (nostr_verify_event(raw) == NostrVerification::Invalid) continue;
      out.wraps.push_back(std::move(raw));
    } else if (head[0] == "EOSE") {
      done = true;
    } else if (head[0] == "AUTH" && head.size() > 1 && !authed) {
      challenge = head[1];
      const std::string ev = nostr_sign_event(
          secret_hex, 22242, "", {{"relay", relay}, {"challenge", challenge}},
          static_cast<int64_t>(std::time(nullptr)));
      if (ev.empty() || !ws_send_text(c, "[\"AUTH\"," + ev + "]")) break;
      authed = true;
    } else if (head[0] == "OK" && authed && !retried && !closed.empty()) {
      // Authenticated after the relay refused the request: ask again.
      retried = true;
      closed.clear();
      if (!ws_send_text(c, req)) break;
    } else if (head[0] == "CLOSED") {
      closed = head.size() > 2 ? head[2] : "closed";
      if (!starts_with(closed, "auth-required") || retried) done = true;
      else if (authed && !retried) {
        retried = true;
        closed.clear();
        if (!ws_send_text(c, req)) break;
      }
    }
  }
  c.close();
  out.status = !closed.empty() ? "refused: " + closed
               : std::to_string(out.wraps.size()) + " gift wraps" +
                     (authed ? " (authenticated)" : "");
  return out;
}

}  // namespace

std::vector<NostrPublishResult> nostr_publish_dm_inbox(const std::string& secret_hex,
                                                       std::string* err) {
  const auto fail = [&](std::string msg) {
    if (err) *err = std::move(msg);
    return std::vector<NostrPublishResult>{};
  };
  const std::string me = nostr_pubkey_of(secret_hex);
  if (me.empty()) return fail("invalid Nostr key");
  const auto existing = dm_inbox_relays(me);
  if (!existing.empty()) {
    std::string list;
    for (const auto& r : existing) list += (list.empty() ? "" : ", ") + r;
    return fail("the account already has an inbox list (" + list + ")");
  }
  auto relays = nostr_publish_relays();
  if (relays.empty()) return fail("no publish relays");
  std::vector<std::vector<std::string>> tags;
  for (size_t i = 0; i < relays.size() && i < 3; ++i) tags.push_back({"relay", relays[i]});
  const std::string ev = nostr_sign_event(secret_hex, 10050, "", tags,
                                          static_cast<int64_t>(std::time(nullptr)));
  if (ev.empty()) return fail("the list could not be signed");
  return nostr_publish(ev, relays);
}

std::optional<Document> nostr_fetch_messages(const std::string& secret_hex,
                                             std::string* err) {
  const std::string me = nostr_pubkey_of(secret_hex);
  if (me.empty()) {
    if (err) *err = "invalid Nostr key";
    return std::nullopt;
  }
  auto relays = dm_inbox_relays(me);
  const bool has_inbox = !relays.empty();
  if (!has_inbox) relays = nostr_publish_relays();
  if (relays.size() > 6) relays.resize(6);
  std::vector<DmRelayRead> reads(relays.size());
  {
    std::vector<std::thread> workers;
    for (size_t i = 0; i < relays.size(); ++i)
      workers.emplace_back([&, i] {
        try {
          reads[i] = read_dm_relay(relays[i], me, secret_hex);
        } catch (...) {
          reads[i].status = "failed";
        }
      });
    for (auto& w : workers) w.join();
  }
  std::set<std::string> seen;
  std::vector<NostrDm> dms;
  size_t unreadable = 0;
  for (const auto& r : reads)
    for (const auto& raw : r.wraps) {
      if (!seen.insert(ascii_lower(json_str_field(raw, "id"))).second) continue;
      if (auto dm = nostr_dm_unwrap(secret_hex, raw)) dms.push_back(std::move(*dm));
      else ++unreadable;
    }
  const auto conversations = nostr_dm_conversations(me, std::move(dms));

  std::vector<std::string> pubkeys;
  for (const auto& conv : conversations)
    for (const auto& pk : conv.peers)
      if (std::find(pubkeys.begin(), pubkeys.end(), pk) == pubkeys.end())
        pubkeys.push_back(pk);
  std::map<std::string, std::string> profiles;
  for (const auto& pk : pubkeys) {
    const auto local = nostr_cached_people(pk, 1);
    if (!local.empty() && local[0].pubkey == pk && !local[0].name.empty())
      profiles[pk] = local[0].name;
  }
  if (profiles.size() < pubkeys.size()) {
    std::string prof_err;  // names are a nicety: one relay, no error
    query_profiles(default_relays().front(), pubkeys, profiles, &prof_err);
  }
  const auto name_of = [&](const std::string& pk) {
    const auto it = profiles.find(pk);
    return it != profiles.end() ? it->second : short_npub(pk);
  };

  Document doc;
  doc.meta.title = "Nostr messages";
  const NodeId root = doc.create(NodeKind::Document);
  {
    const NodeId h = doc.create(NodeKind::Header, root);
    doc.append_text(h, "Messages");
    const NodeId p = doc.create(NodeKind::Paragraph, root);
    std::string intro = "Private messages (NIP-17) to " + name_of(me) + ", read from ";
    for (size_t i = 0; i < relays.size(); ++i)
      intro += (i ? ", " : "") + relays[i] + " (" + reads[i].status + ")";
    intro += ".";
    if (!has_inbox)
      intro += " You publish no DM inbox list (kind 10050), so other clients "
               "do not know where to send you messages (Identities → Nostr → "
               "Publish inbox).";
    if (unreadable)
      intro += " " + std::to_string(unreadable) + " gift wraps could not be opened.";
    doc.append_text(p, intro);
  }
  for (const auto& conv : conversations) {
    const NodeId thread = doc.create(NodeKind::Thread, root);
    std::string title = "With ";
    for (size_t i = 0; i < conv.peers.size(); ++i)
      title += (i ? ", " : "") + (conv.peers[i] == me ? std::string("yourself")
                                                       : name_of(conv.peers[i]));
    for (auto it = conv.messages.rbegin(); it != conv.messages.rend(); ++it)
      if (!it->subject.empty()) {
        title += ": " + it->subject;
        break;
      }
    set_thread_title(doc, thread, title);
    doc.get(thread).label = conv.peers.empty() ? std::string() : conv.peers[0].substr(0, 12);
    std::set<std::string> ids;
    for (const auto& m : conv.messages) ids.insert(m.id);
    for (const auto& m : conv.messages) {
      NostrEvent e;
      e.id = m.id;
      e.pubkey = m.sender;
      e.created_at = m.created_at;
      e.kind = m.kind;
      e.content = m.content;
      if (ids.count(m.reply_to)) e.reply_to = m.reply_to;
      for (const auto& r : m.recipients) e.tags.push_back({"p", r});
      add_note_message(doc, thread, e, profiles, true);
      // A rumor is never published: its date has nothing to link to.
      Node& n = doc.get(doc.get(thread).children.back());
      if (n.spans.size() > 1) {
        n.spans[1].kind = InlineKind::Text;
        n.spans[1].href.clear();
      }
    }
  }
  if (conversations.empty()) {
    const NodeId p = doc.create(NodeKind::Paragraph, root);
    doc.append_text(p, "No messages.");
  }
  return doc;
}

#endif  // XANATOO_NOSTR

std::vector<std::string> nostr_dm_relay_tags(
    const std::vector<std::vector<std::string>>& tags) {
  std::vector<std::string> out;
  for (const auto& t : tags) {
    if (t.size() < 2 || t[0] != "relay") continue;
    std::string url = t[1];
    {
      std::string_view v = url;
      trim_ascii(v);
      url = std::string(v);
    }
    if (!starts_with_ci(url, "wss://") && !starts_with_ci(url, "ws://")) continue;
    while (url.size() > 6 && url.back() == '/') url.pop_back();
    if (std::find(out.begin(), out.end(), url) == out.end()) out.push_back(url);
    if (out.size() == 5) break;  // a list is meant to be short
  }
  return out;
}

std::vector<NostrDmConversation> nostr_dm_conversations(std::string_view me_hex,
                                                        std::vector<NostrDm> dms) {
  const std::string me = ascii_lower(me_hex);
  std::sort(dms.begin(), dms.end(), [](const NostrDm& a, const NostrDm& b) {
    return a.created_at != b.created_at ? a.created_at < b.created_at : a.id < b.id;
  });
  std::vector<NostrDmConversation> out;
  std::set<std::string> seen;
  for (auto& dm : dms) {
    if (dm.id.empty() || !seen.insert(dm.id).second) continue;
    std::vector<std::string> peers;
    const auto add = [&](const std::string& pk) {
      const std::string low = ascii_lower(pk);
      if (low != me && std::find(peers.begin(), peers.end(), low) == peers.end())
        peers.push_back(low);
    };
    add(dm.sender);
    for (const auto& r : dm.recipients) add(r);
    if (peers.empty()) peers.push_back(me);
    std::sort(peers.begin(), peers.end());
    auto it = std::find_if(out.begin(), out.end(),
                           [&](const auto& c) { return c.peers == peers; });
    if (it == out.end()) {
      out.push_back({std::move(peers), {}, 0});
      it = out.end() - 1;
    }
    it->last = std::max(it->last, dm.created_at);
    it->messages.push_back(std::move(dm));
  }
  std::stable_sort(out.begin(), out.end(),
                   [](const auto& a, const auto& b) { return a.last > b.last; });
  return out;
}

}  // namespace xanatoo
