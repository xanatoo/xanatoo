// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

// Read-only MEGA (mega.nz) public file and folder links, decrypted on the
// client like MEGA's own web client does. No account. See docs/MEGA.md.
//
//   mega:file/HANDLE!KEY                    a public file link
//   mega:folder/HANDLE!KEY                  a public folder link (its root)
//   mega:folder/HANDLE!KEY/folder/NODE      a folder inside it
//   mega:folder/HANDLE!KEY/file/NODE        a file inside it
//   …?download                              the file's (decrypted) bytes
//
// The web links keep the key in the URL fragment (mega.nz/file/H#K), which
// addresses use for passages, so navigation turns them into mega: refs
// before the fragment is cut off (mega_ref_from_web_url).
//
// Ref handling and the page Markdown are pure and always built; decryption
// and fetching need XANATOO_MEGA (native TLS backend: OpenSSL or Mbed TLS).

#include "xanatoo/types.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace xanatoo {

struct MegaRef {
  bool folder = false;    // folder link (else a public file link)
  std::string handle;     // public link handle
  std::string key;        // base64url key from the link
  std::string node;       // node inside a folder link; empty: the root
  bool node_file = false; // `node` is a file (a hint; the tree decides)
  bool download = false;  // "?download": the file's bytes
};

std::optional<MegaRef> parse_mega_ref(std::string_view ref);
bool is_mega_ref(std::string_view ref);
std::string mega_ref_string(const MegaRef& r);
// https://mega.nz/file/H#K, …/folder/H#K/file/N
std::string mega_web_url(const MegaRef& r);
// mega.nz / mega.co.nz file, folder and embed links, new and legacy
// (#!H!K, #F!H!K, #F!H!K!N) forms → mega: ref; "" without a key or for
// any other URL.
std::string mega_ref_from_web_url(std::string_view url);

// Text for a negative API error code ("-9" → not found, …).
std::string mega_error_text(long long code);

// base64url without padding (MEGA's encoding of keys, handles, attributes).
std::string mega_b64_encode(std::string_view bytes);
std::optional<std::string> mega_b64_decode(std::string_view text);

// One node of a public folder tree, decrypted.
struct MegaNode {
  std::string handle;
  std::string parent;
  std::string name;     // "" when the key did not fit
  bool folder = false;
  long long size = 0;
  long long time = 0;   // upload time (unix)
  std::string key;      // decrypted node key: 32 bytes (file) / 16 (folder)
};

// Page Markdown of folder `node` (empty: the root) of a folder link's tree.
// Pure; an unknown node gives a "not found" page.
std::string mega_folder_markdown(const std::vector<MegaNode>& nodes,
                                 const MegaRef& ref);
// Page Markdown of one file: `in_folder` lists the tree for the path links
// (empty for a public file link). Pure.
std::string mega_file_markdown(std::string_view name, long long size,
                               long long time, const MegaRef& ref,
                               const std::vector<MegaNode>& in_folder = {});

#if defined(XANATOO_MEGA) && XANATOO_MEGA
struct Json;
// The error of an API reply (a negative number, [number] or {"e":number}),
// "" when it is none.
std::string mega_api_error(const Json& reply);

// Decrypts an attribute blob (`at`) with a node key (32 bytes for a file,
// 16 for a folder) and returns its "n" (name); nullopt when the key is wrong.
std::optional<std::string> mega_attr_name(std::string_view at_b64,
                                          std::string_view node_key);

// The nodes of an "f" reply of a folder link (`folder_key`: the 16 key
// bytes of the link). Nodes whose key does not decrypt keep an empty name.
std::vector<MegaNode> mega_folder_nodes(std::string_view f_json,
                                        std::string_view folder_key,
                                        std::string* err = nullptr);

// Streaming AES-CTR decryption of a file's bytes with its 32-byte node key,
// plus MEGA's chunked CBC-MAC over the plain text (checked by mac_ok after
// the whole file went through update).
class MegaDecryptor {
public:
  explicit MegaDecryptor(std::string_view file_key);
  ~MegaDecryptor();
  MegaDecryptor(const MegaDecryptor&) = delete;
  MegaDecryptor& operator=(const MegaDecryptor&) = delete;
  // Decrypts `data` in place (any chunk sizes, in file order).
  void update(std::string& data);
  // The condensed MAC of everything so far matches the key's.
  bool mac_ok();

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

// The page of a mega: ref (folder listing or file details).
std::optional<Document> mega_fetch(std::string_view ref,
                                   std::string* err = nullptr);

struct MegaFileInfo {
  std::string name;
  long long size = 0;
  std::string url;  // temporary download address (encrypted bytes)
  std::string key;  // 32-byte node key
};
// Name, size and download address of a file ref (public file or a file in
// a folder link).
std::optional<MegaFileInfo> mega_file_info(const MegaRef& ref,
                                           std::string* err = nullptr);
// Streams the decrypted file to `on_data` and checks its MAC at the end
// (a mismatch fails the download). `on_data` returning false stops.
bool mega_download(const MegaFileInfo& info,
                   const std::function<bool(std::string_view)>& on_data,
                   std::string* err = nullptr);
#endif

}  // namespace xanatoo
