// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

// Nostr signing keys: BIP-340 Schnorr signatures over secp256k1, NIP-19
// nsec, NIP-49 password-encrypted ncryptsec, and signed NIP-01 events.
// Needs the OpenSSL crypto backend (XANATOO_NOSTR_VERIFY_OPENSSL); other
// builds return failures and nostr_signing_available() is false.
// No files here: the key store is nostr_keys.hpp.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace xanatoo {

bool nostr_signing_available();

// A fresh secret key from the system CSPRNG: 64 lower-case hex digits
// (1 ≤ key < curve order). Empty on failure.
std::string nostr_generate_secret();

// x-only public key (64 hex) of a secret key; empty if the key is invalid.
std::string nostr_pubkey_of(std::string_view secret_hex);

// BIP-340 signature (128 hex) of a 32-byte message (64 hex) with 32 bytes of
// auxiliary randomness (64 hex; empty = fresh random bytes). Empty on
// failure; the signature is verified before it is returned.
std::string nostr_sign_bip340(std::string_view secret_hex,
                              std::string_view msg_hex,
                              std::string_view aux_hex = {});

// NIP-19 nsec1… of a secret key, and back (also accepts "nostr:nsec1…").
std::string nostr_nsec(std::string_view secret_hex);
std::optional<std::string> nostr_decode_nsec(std::string_view nsec);

// NIP-49: the secret key encrypted with `password` (scrypt with 2^log_n
// rounds, XChaCha20-Poly1305). key_security: 0 = the key was handled
// insecurely (seen as plain nsec), 1 = not known to have been, 2 = not
// tracked. The password is used as given: NIP-49 asks for NFKC, which is
// the same bytes for ASCII and for the precomposed text keyboards produce.
// Empty on failure.
std::string nostr_ncryptsec_encrypt(std::string_view secret_hex,
                                    std::string_view password,
                                    int log_n = 16, int key_security = 2);
// The secret key (64 hex), or nullopt with *err ("wrong password", …).
std::optional<std::string> nostr_ncryptsec_decrypt(std::string_view ncryptsec,
                                                   std::string_view password,
                                                   std::string* err = nullptr);
bool is_ncryptsec(std::string_view s);

// A complete signed NIP-01 event as JSON ({"id",…,"sig"}). Empty on failure.
std::string nostr_sign_event(std::string_view secret_hex, int kind,
                             std::string_view content,
                             const std::vector<std::vector<std::string>>& tags,
                             int64_t created_at);

// Overwrite a secret held in a string before dropping it.
// NIP-44 v2 encryption (the payload of NIP-17 seals and gift wraps).
// The conversation key (hex) of our secret and their x-only public key —
// the same from either side — or empty (bad key, no crypto backend).
std::string nostr_nip44_conversation_key(std::string_view secret_hex,
                                         std::string_view pubkey_hex);
// The base64 payload of 1..65535 bytes of `plaintext`, or empty. The
// nonce (32 bytes hex) is random unless given (test vectors).
std::string nostr_nip44_encrypt(std::string_view conversation_key_hex,
                                std::string_view plaintext,
                                std::string_view nonce_hex = {});
std::optional<std::string> nostr_nip44_decrypt(std::string_view conversation_key_hex,
                                               std::string_view payload,
                                               std::string* err = nullptr);
// The padded plaintext size for `len` bytes (NIP-44 calc_padded_len).
size_t nostr_nip44_padded_len(size_t len);

// NIP-17 direct messages: a kind-14 rumor sealed (NIP-59 kind 13, signed
// by us) and gift-wrapped (kind 1059, a throwaway key) once for the
// recipient and once for our own copy. Publish each wrap to its
// `pubkey`'s inbox relays (kind 10050). Empty on failure.
struct NostrGiftWrap {
  std::string pubkey;    // who can open it (hex)
  std::string event;     // the kind-1059 event JSON
  std::string rumor_id;  // the message's id, the same in every copy
};
std::vector<NostrGiftWrap> nostr_dm_wrap(std::string_view secret_hex,
                                         std::string_view recipient_hex,
                                         std::string_view text, int64_t now,
                                         std::string_view subject = {});

// A direct message opened from a gift wrap addressed to us: both
// signatures checked, the seal's signer is the sender.
struct NostrDm {
  std::string id, sender, content, subject, reply_to;
  std::vector<std::string> recipients;  // "p" tags (hex)
  int64_t created_at = 0;
  int kind = 14;  // 15: a file message
};
std::optional<NostrDm> nostr_dm_unwrap(std::string_view secret_hex,
                                       std::string_view wrap_json,
                                       std::string* err = nullptr);

void nostr_wipe(std::string& secret);

}  // namespace xanatoo
