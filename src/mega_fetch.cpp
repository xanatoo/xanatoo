// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
// MEGA network side: the JSON command API (g.api.mega.co.nz/cs) for public
// links, and the streamed, decrypted file download. Anonymous; no account.
#include "xanatoo/mega.hpp"

#include "xanatoo/http_status.hpp"
#include "xanatoo/https.hpp"
#include "xanatoo/json_dom.hpp"
#include "xanatoo/parse.hpp"
#include "xanatoo/transfer_meter.hpp"
#include "xanatoo/util.hpp"
#include "xanatoo/version.hpp"

#include <atomic>
#include <chrono>
#include <ctime>
#include <thread>

namespace xanatoo {

namespace {

constexpr const char* kApi = "https://g.api.mega.co.nz/cs";

std::string api_url(std::string_view folder) {
  static std::atomic<unsigned> seq{static_cast<unsigned>(std::time(nullptr))};
  std::string url = std::string(kApi) + "?id=" + std::to_string(seq++);
  if (!folder.empty()) url += "&n=" + std::string(folder);
  return url;
}

// POSTs one command; "busy" (-3, HTTP 500/503) is retried a few times with
// growing pauses. Returns the raw reply text of a 200 answer.
std::optional<std::string> api_post(const std::string& command, std::string_view folder,
                                    std::string* err, size_t max_bytes) {
  const std::string agent = user_agent("mega");
  for (int attempt = 0; attempt < 4; ++attempt) {
    for (int i = 0; attempt > 0 && i < (10 << attempt); ++i) {
      if (transfer_cancelled()) {
        if (err) *err = transfer_cancelled_error();
        return std::nullopt;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    HttpRequestSecurity sec;
    sec.require_https = true;
    sec.max_response_bytes = max_bytes;
    auto r = https_request("POST", api_url(folder), agent,
                           "Content-Type: application/json\r\n",
                           "[" + command + "]", err, sec, /*replay_safe=*/true);
    if (!r) return std::nullopt;
    if (r->status == 500 || r->status == 503 || r->body == "-3" || r->body == "[-3]")
      continue;
    if (r->status != 200) {
      if (err) *err = http_status_error(r->status, "MEGA");
      return std::nullopt;
    }
    return std::move(r->body);
  }
  if (err) *err = mega_error_text(-3);
  return std::nullopt;
}

// One command whose reply is a small object: its first element, or nullopt
// with the API error.
std::optional<Json> api_call(const std::string& command, std::string_view folder,
                             std::string* err) {
  auto body = api_post(command, folder, err, 1u << 20);
  if (!body) return std::nullopt;
  auto json = json_parse(*body);
  if (!json) {
    if (err) *err = "MEGA sent an unreadable reply";
    return std::nullopt;
  }
  Json v = json->type == Json::Type::Array && !json->items.empty()
               ? std::move(json->items[0])
               : std::move(*json);
  if (std::string e = mega_api_error(v); !e.empty()) {
    if (err) *err = e;
    return std::nullopt;
  }
  return v;
}

std::optional<std::string> link_key(const MegaRef& r, std::string* err) {
  auto key = mega_b64_decode(r.key);
  if (!key || key->size() != (r.folder ? 16u : 32u)) {
    if (err) *err = "The MEGA link's key is malformed";
    return std::nullopt;
  }
  return key;
}

// The whole tree of a folder link, decrypted. Big folders give big replies
// (one entry per node).
std::optional<std::vector<MegaNode>> folder_tree(const MegaRef& r, std::string* err) {
  const auto key = link_key(r, err);
  if (!key) return std::nullopt;
  auto body = api_post(R"({"a":"f","c":1,"r":1,"ca":1})", r.handle, err, 128u << 20);
  if (!body) return std::nullopt;
  std::string e;
  auto nodes = mega_folder_nodes(*body, *key, &e);
  if (!e.empty()) {
    if (err) *err = e;
    return std::nullopt;
  }
  if (nodes.empty()) {
    if (err) *err = mega_error_text(-9);
    return std::nullopt;
  }
  return nodes;
}

const MegaNode* node_in(const std::vector<MegaNode>& nodes, std::string_view h) {
  for (const auto& n : nodes)
    if (n.handle == h) return &n;
  return nullptr;
}

}  // namespace

std::optional<MegaFileInfo> mega_file_info(const MegaRef& ref, std::string* err) {
  MegaFileInfo info;
  std::optional<Json> reply;
  if (ref.folder) {
    auto nodes = folder_tree(ref, err);
    if (!nodes) return std::nullopt;
    const MegaNode* n = node_in(*nodes, ref.node);
    if (!n || n->folder) {
      if (err) *err = "This file is not part of the MEGA folder link";
      return std::nullopt;
    }
    if (n->key.empty()) {
      if (err) *err = "The MEGA folder link's key does not decrypt this file";
      return std::nullopt;
    }
    info.name = n->name;
    info.size = n->size;
    info.key = n->key;
    reply = api_call(R"({"a":"g","g":1,"ssl":2,"n":")" + ref.node + "\"}",
                     ref.handle, err);
    if (!reply) return std::nullopt;
  } else {
    auto key = link_key(ref, err);
    if (!key) return std::nullopt;
    info.key = std::move(*key);
    reply = api_call(R"({"a":"g","g":1,"ssl":2,"p":")" + ref.handle + "\"}", {}, err);
    if (!reply) return std::nullopt;
    auto name = mega_attr_name(json_string(json_get(*reply, "at")), info.key);
    if (!name) {
      if (err) *err = "The MEGA link's key does not decrypt this file";
      return std::nullopt;
    }
    info.name = std::move(*name);
    info.size = json_number(json_get(*reply, "s"));
  }
  info.url = json_string(json_get(*reply, "g"));
  if (starts_with(info.url, "http://")) info.url.replace(0, 7, "https://");
  if (!starts_with(info.url, "https://")) {
    // No address when this IP's transfer quota is used up.
    if (err) *err = "MEGA gave no download address (transfer quota or rate limit)";
    return std::nullopt;
  }
  return info;
}

bool mega_download(const MegaFileInfo& info,
                   const std::function<bool(std::string_view)>& on_data,
                   std::string* err) {
  MegaDecryptor dec(info.key);
  const std::string agent = user_agent("mega");
  int status = 0;
  bool stopped = false;
  std::string buf;
  const bool ok = https_get_follow_stream(
      info.url, agent,
      [&](const HttpStreamHeaders& h) {
        status = h.status;
        return h.status == 200;
      },
      [&](std::string_view bytes) {
        buf.assign(bytes);
        dec.update(buf);
        if (!on_data(buf)) {
          stopped = true;
          return false;
        }
        return true;
      },
      err);
  if (stopped) {
    if (err && err->empty()) *err = transfer_cancelled_error();
    return false;
  }
  if (status == 509) {
    if (err) *err = mega_error_text(-17);
    return false;
  }
  if (status != 0 && status != 200) {
    if (err) *err = http_status_error(status, "MEGA storage");
    return false;
  }
  if (!ok) return false;
  if (!dec.mac_ok()) {
    if (err) *err = "MEGA download failed its integrity check (MAC mismatch)";
    return false;
  }
  return true;
}

std::optional<Document> mega_fetch(std::string_view ref_text, std::string* err) {
  const auto ref = parse_mega_ref(ref_text);
  if (!ref) {
    if (err) *err = "Not a MEGA link: " + std::string(ref_text);
    return std::nullopt;
  }
  if (ref->folder) {
    auto nodes = folder_tree(*ref, err);
    if (!nodes) return std::nullopt;
    // A node named as a folder may be a file (legacy #F!H!K!N links).
    if (const MegaNode* n = node_in(*nodes, ref->node); n && !n->folder) {
      MegaRef file = *ref;
      file.node_file = true;
      return parse_document(
          mega_file_markdown(n->name, n->size, n->time, file, *nodes), "mega.md");
    }
    return parse_document(mega_folder_markdown(*nodes, *ref), "mega.md");
  }
  // A public file link: its attributes only, no download address.
  auto key = link_key(*ref, err);
  if (!key) return std::nullopt;
  auto reply = api_call(R"({"a":"g","p":")" + ref->handle + "\"}", {}, err);
  if (!reply) return std::nullopt;
  auto name = mega_attr_name(json_string(json_get(*reply, "at")), *key);
  if (!name) {
    if (err) *err = "The MEGA link's key does not decrypt this file";
    return std::nullopt;
  }
  return parse_document(
      mega_file_markdown(*name, json_number(json_get(*reply, "s")), 0, *ref),
      "mega.md");
}

}  // namespace xanatoo
