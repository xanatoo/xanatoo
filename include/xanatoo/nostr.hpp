// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

#include "xanatoo/nostr_sign.hpp"
#include "xanatoo/types.hpp"

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace xanatoo {

// Detect Nostr identifiers / URLs that xanatoo can open:
//   note1…  nevent1…  nostr:note1…  nostr:nevent1…
//   nostr:<64-hex>  (raw event id)
//   npub1…  nprofile1…  nostr:npub1…  (an author's recent notes)
//   nostr:recent  (live kind-1 sample from public relays)
//   nostr:groups, nostr:groups@wss://relay.example (NIP-29 discovery)
//   nostr:group@wss://relay.example#<hex encoded group ID> (group timeline)
bool is_nostr_ref(std::string_view s);

// Internal, lossless relay-scoped group address (not an official NIP-19 code).
// Never use a bare group ID as a globally unique identity.
std::string nostr_group_ref(std::string_view relay, std::string_view group_id);

// Decode NIP-19 note1/nevent1 (or 64-hex) to a 64-char lowercase hex event id.
// Optionally collect relay hints from nevent TLVs into *relays.
std::optional<std::string> nostr_decode_event_id(std::string_view ref,
                                                 std::vector<std::string>* relays = nullptr);

// Decode NIP-19 npub1/nprofile1 to a 64-char lowercase hex pubkey.
// Optionally collect relay hints from nprofile TLVs into *relays.
std::optional<std::string> nostr_decode_pubkey(std::string_view ref,
                                               std::vector<std::string>* relays = nullptr);

// Bech32-encode a 64-hex id with the given prefix ("npub", "note");
// empty if hex is not 64 hex digits.
std::string nostr_bech32(std::string_view hrp, std::string_view hex);

// The "tags" array of an event's JSON: one string vector per tag.
std::vector<std::vector<std::string>> nostr_event_tags(std::string_view event_json);

// Note text → blocks under `parent`. Blank lines split paragraphs; http(s)
// URLs, nostr:npub/nprofile/note/nevent refs and NIP-08 "#[n]" become Link
// spans (mentions as "@name" from `names`, hex pubkey → display name).
// Media URLs (NIP-92 imeta "m" type, else file extension) read "[image]" /
// "[video]" / "[audio]"; images also get an Image node after their paragraph.
void nostr_append_content(Document& doc, NodeId parent, std::string_view content,
                          const std::vector<std::vector<std::string>>& tags,
                          const std::map<std::string, std::string>& names);

// Hex pubkeys of the nostr:npub1… / nostr:nprofile1… mentions in a note.
std::vector<std::string> nostr_mentioned_pubkeys(std::string_view content);

// NIP-10 tags for a kind-1 reply to the event (`parent_id`, by
// `parent_pubkey`, with `parent_tags`): marked "root" / "reply" e tags (the
// root from the parent's own root tag, else its first e tag, else the parent
// itself) and p tags for the parent's author and everyone it tagged, without
// `self`. `relay_hint` is where the parent was seen (may be empty).
std::vector<std::vector<std::string>> nostr_reply_tags(
    std::string_view parent_id, std::string_view parent_pubkey,
    const std::vector<std::vector<std::string>>& parent_tags,
    std::string_view relay_hint = {}, std::string_view self = {});

// How to answer an event: the reply's kind and tags, or why it cannot be
// answered. Kind 1 → kind 1 (NIP-10, nostr_reply_tags); kind 9 group / chat
// message → kind 9 with a `q` tag and the parent's `h` group (NIP-C7,
// NIP-29); a kind-1111 comment → kind 1111 under the same root; any other
// content event (kind 11 threads, articles, pictures, …) → a NIP-22 kind-1111
// comment rooted at it (`A` for addressable events). Profiles, lists,
// reactions, reposts, deletions, DMs and ephemeral events are refused.
struct NostrReplyPlan {
  int kind = 0;  // 0: refused, see error
  std::vector<std::vector<std::string>> tags;
  std::string error;
};
NostrReplyPlan nostr_reply_plan(
    int parent_kind, std::string_view parent_id, std::string_view parent_pubkey,
    const std::vector<std::vector<std::string>>& parent_tags,
    std::string_view relay_hint = {}, std::string_view self = {});

// The relay URLs of a kind-10050 DM inbox list's "relay" tags (ws/wss
// only, deduplicated, at most five).
std::vector<std::string> nostr_dm_relay_tags(
    const std::vector<std::vector<std::string>>& tags);

// `nostr:messages`: the active account's received direct messages
// (NIP-17). Only the app can load it: it needs the unlocked key.
bool is_nostr_messages_ref(std::string_view s);

// Direct messages of one conversation: NIP-17 calls the set of everyone
// in it (sender and "p" recipients) the room. `peers` is that set without
// `me` (just `me` for notes to self), sorted; messages oldest first, one
// per rumor id. Conversations come newest first.
struct NostrDmConversation {
  std::vector<std::string> peers;
  std::vector<NostrDm> messages;
  int64_t last = 0;  // created_at of the newest message
};
std::vector<NostrDmConversation> nostr_dm_conversations(std::string_view me_hex,
                                                        std::vector<NostrDm> dms);

// What one relay said to a published event (nostr_publish).
struct NostrPublishResult {
  std::string relay;
  bool accepted = false;
  std::string message;  // the relay's reason, or the connection error
};

#if defined(XANATOO_NOSTR) && XANATOO_NOSTR
// Fetch a root note and kind-1 replies from public relays (blocking, short
// timeout), or for npub/nprofile refs the author's profile and recent notes.
// Builds a Document with Thread + Message nodes for the existing layout path;
// author names link to nostr:npub1…, dates to nostr:note1….
// On failure returns nullopt and sets *err.
std::optional<Document> nostr_fetch_thread(std::string_view ref,
                                           std::string* err = nullptr);

// Publishes a kind-10050 DM inbox list for `secret_hex`'s account (the
// first three publish relays) unless it already has one, which is never
// replaced: then nothing is sent and *err names its relays.
std::vector<NostrPublishResult> nostr_publish_dm_inbox(const std::string& secret_hex,
                                                       std::string* err = nullptr);

// The direct messages sent to `secret_hex`'s account (blocking): kind-1059
// gift wraps for it from its kind-10050 inbox relays (else the publish
// relays), opened with nostr_dm_unwrap and grouped into one Thread per
// conversation. Nothing decrypted is cached.
std::optional<Document> nostr_fetch_messages(const std::string& secret_hex,
                                             std::string* err = nullptr);

// Send a signed event to relays (default: nostr_publish_relays()) in
// parallel and collect their NIP-01 OK answers (blocking, ~10 s at most).
// An accepted event is also cached locally.
std::vector<std::string> nostr_publish_relays();
std::vector<NostrPublishResult> nostr_publish(std::string_view event_json,
                                              std::vector<std::string> relays = {});

// A NIP-17 direct message (blocking): finds the recipient's inbox relays
// (kind 10050; none → nothing is sent, *err says why), wraps the text
// (nostr_dm_wrap) and publishes their copy there and ours to our inbox.
// The results are the recipient's relays'.
std::vector<NostrPublishResult> nostr_send_dm(std::string_view recipient_hex,
                                              std::string_view text,
                                              const std::string& secret_hex,
                                              std::string* err);

// A reply to event `parent_id` as `secret_hex` (blocking): finds the
// parent in the cache or on relays, plans it (nostr_reply_plan plus `p`
// tags for the text's mentions), signs and publishes. `page` is the address
// the parent was shown on: a NIP-29 group page sends to the group's relay
// only. Empty results with *err set when it never got as far as the relays;
// *event_id gets the reply's id.
std::vector<NostrPublishResult> nostr_reply(std::string_view parent_id,
                                            std::string_view text,
                                            const std::string& secret_hex,
                                            std::string_view page,
                                            std::string* event_id,
                                            std::string* err);
#endif

}  // namespace xanatoo
