// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
// MEGA public links: refs, page Markdown, and (XANATOO_MEGA) the client-side
// decryption. The network side is mega_fetch.cpp. See docs/MEGA.md.
#include "xanatoo/mega.hpp"

#include "xanatoo/json_dom.hpp"
#include "xanatoo/util.hpp"

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <map>

#if defined(XANATOO_MEGA) && XANATOO_MEGA
#include "xanatoo/aes.hpp"

#include <cstring>
#endif

namespace xanatoo {

namespace {

constexpr std::string_view kPrefix = "mega:";

bool b64_char(char c) {
  return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
         (c >= '0' && c <= '9') || c == '-' || c == '_';
}

bool b64_word(std::string_view s, size_t min_len, size_t max_len) {
  if (s.size() < min_len || s.size() > max_len) return false;
  return std::all_of(s.begin(), s.end(), b64_char);
}

// Link and node handles are 8 base64url characters (some slack allowed);
// keys are 22 (folder, 16 bytes) or 43 (file, 32 bytes).
bool valid_handle(std::string_view s) { return b64_word(s, 6, 16); }
bool valid_key(std::string_view s, bool folder) {
  return folder ? b64_word(s, 22, 22) : b64_word(s, 43, 43);
}

// Markdown running text on one line: specials escaped, line-start markers too.
std::string esc(std::string_view text) {
  std::string out;
  for (char c : text) {
    const bool start = out.empty();
    if (c == '\n' || c == '\r' || c == '\t') c = ' ';
    if (c == '\\' || c == '`' || c == '*' || c == '_' || c == '[' || c == ']' ||
        c == '<' || c == '>' || c == '|' ||
        ((c == '#' || c == '-' || c == '+') && start))
      out += '\\';
    out += c;
  }
  return out;
}

// Link text is literal in our parser: only brackets end it early.
std::string link(std::string_view text, std::string_view url) {
  std::string t;
  for (char c : text) {
    if (c == '[') c = '(';
    else if (c == ']') c = ')';
    else if (c == '\n' || c == '\r' || c == '\t') c = ' ';
    t += c;
  }
  if (t.empty()) t = "(unnamed)";
  return "[" + t + "](" + std::string(url) + ")";
}

std::string human_size(long long n) {
  char b[32];
  if (n >= (1LL << 30)) std::snprintf(b, sizeof b, "%.1f GB", n / double(1LL << 30));
  else if (n >= (1LL << 20)) std::snprintf(b, sizeof b, "%.1f MB", n / double(1LL << 20));
  else if (n >= (1LL << 10)) std::snprintf(b, sizeof b, "%.1f KB", n / double(1LL << 10));
  else std::snprintf(b, sizeof b, "%lld bytes", n);
  return b;
}

std::string utc_date(long long unix_time) {
  if (unix_time <= 0) return {};
  const std::time_t t = static_cast<std::time_t>(unix_time);
  std::tm tm{};
#ifdef _WIN32
  gmtime_s(&tm, &t);
#else
  gmtime_r(&t, &tm);
#endif
  char b[16];
  std::strftime(b, sizeof b, "%Y-%m-%d", &tm);
  return b;
}

std::string node_ref(const MegaRef& link_ref, std::string_view node, bool file) {
  MegaRef r;
  r.folder = true;
  r.handle = link_ref.handle;
  r.key = link_ref.key;
  r.node = std::string(node);
  r.node_file = file;
  return mega_ref_string(r);
}

const MegaNode* find_node(const std::vector<MegaNode>& nodes,
                          std::string_view handle) {
  if (handle.empty()) return nullptr;
  for (const auto& n : nodes)
    if (n.handle == handle) return &n;
  return nullptr;
}

std::string display_name(const MegaNode& n) {
  return n.name.empty() ? "(undecryptable " + n.handle + ")" : n.name;
}

// "Root / Sub / Sub2" with links to every ancestor of `n` (not `n` itself).
std::string path_line(const std::vector<MegaNode>& nodes, const MegaNode& n,
                      const MegaRef& link_ref) {
  std::vector<const MegaNode*> chain;
  const MegaNode* cur = find_node(nodes, n.parent);
  for (int guard = 0; cur && guard < 256; ++guard) {
    chain.push_back(cur);
    cur = find_node(nodes, cur->parent);
  }
  std::string out;
  for (auto it = chain.rbegin(); it != chain.rend(); ++it) {
    if (!out.empty()) out += " / ";
    const bool root = !find_node(nodes, (*it)->parent);
    out += link(display_name(**it),
                node_ref(link_ref, root ? std::string() : (*it)->handle, false));
  }
  return out;
}

}  // namespace

// ---------------------------------------------------------------------------
// Refs
// ---------------------------------------------------------------------------

std::optional<MegaRef> parse_mega_ref(std::string_view ref) {
  trim_ascii(ref);
  if (!starts_with_ci(ref, kPrefix)) return std::nullopt;
  std::string_view s = ref.substr(kPrefix.size());
  MegaRef r;
  if (const size_t q = s.find('?'); q != std::string_view::npos) {
    if (s.substr(q + 1) != "download") return std::nullopt;
    r.download = true;
    s = s.substr(0, q);
  }
  if (starts_with(s, "file/")) {
    s.remove_prefix(5);
  } else if (starts_with(s, "folder/")) {
    s.remove_prefix(7);
    r.folder = true;
  } else {
    return std::nullopt;
  }
  const size_t bang = s.find('!');
  if (bang == std::string_view::npos) return std::nullopt;
  r.handle = std::string(s.substr(0, bang));
  s = s.substr(bang + 1);
  const size_t slash = s.find('/');
  r.key = std::string(s.substr(0, slash));
  if (!valid_handle(r.handle) || !valid_key(r.key, r.folder)) return std::nullopt;
  if (slash != std::string_view::npos) {
    if (!r.folder) return std::nullopt;
    std::string_view rest = s.substr(slash + 1);
    if (starts_with(rest, "file/")) {
      r.node_file = true;
      rest.remove_prefix(5);
    } else if (starts_with(rest, "folder/")) {
      rest.remove_prefix(7);
    } else {
      return std::nullopt;
    }
    if (!valid_handle(rest)) return std::nullopt;
    r.node = std::string(rest);
  }
  // Only files download; the root of a folder link is a folder.
  if (r.download && r.folder && r.node.empty()) return std::nullopt;
  return r;
}

bool is_mega_ref(std::string_view ref) { return parse_mega_ref(ref).has_value(); }

std::string mega_ref_string(const MegaRef& r) {
  std::string out(kPrefix);
  out += r.folder ? "folder/" : "file/";
  out += r.handle + "!" + r.key;
  if (r.folder && !r.node.empty())
    out += (r.node_file ? "/file/" : "/folder/") + r.node;
  if (r.download) out += "?download";
  return out;
}

std::string mega_web_url(const MegaRef& r) {
  std::string out = "https://mega.nz/";
  out += r.folder ? "folder/" : "file/";
  out += r.handle + "#" + r.key;
  if (r.folder && !r.node.empty())
    out += (r.node_file ? "/file/" : "/folder/") + r.node;
  return out;
}

std::string mega_ref_from_web_url(std::string_view url) {
  trim_ascii(url);
  std::string_view s = url;
  if (starts_with_ci(s, "https://")) s.remove_prefix(8);
  else if (starts_with_ci(s, "http://")) s.remove_prefix(7);
  else return {};
  const size_t host_end = s.find_first_of("/#");
  if (host_end == std::string_view::npos) return {};
  const std::string host = ascii_lower(s.substr(0, host_end));
  if (host != "mega.nz" && host != "www.mega.nz" && host != "mega.co.nz" &&
      host != "www.mega.co.nz")
    return {};
  s = s.substr(host_end);
  if (!s.empty() && s[0] == '/') s.remove_prefix(1);
  const size_t hash = s.find('#');
  if (hash == std::string_view::npos) return {};
  const std::string_view path = s.substr(0, hash);
  std::string_view frag = s.substr(hash + 1);
  MegaRef r;
  if (path.empty()) {
    // Legacy: #!H!K (file), #F!H!K or #F!H!K!N (folder, node of any kind).
    if (starts_with(frag, "F!")) {
      r.folder = true;
      frag.remove_prefix(2);
    } else if (starts_with(frag, "!")) {
      frag.remove_prefix(1);
    } else {
      return {};
    }
    const size_t b1 = frag.find('!');
    if (b1 == std::string_view::npos) return {};
    r.handle = std::string(frag.substr(0, b1));
    frag = frag.substr(b1 + 1);
    const size_t b2 = frag.find('!');
    r.key = std::string(frag.substr(0, b2));
    if (b2 != std::string_view::npos) {
      if (!r.folder) return {};
      r.node = std::string(frag.substr(b2 + 1));
    }
  } else {
    std::string_view p = path;
    if (starts_with(p, "file/")) p.remove_prefix(5);
    else if (starts_with(p, "embed/")) p.remove_prefix(6);
    else if (starts_with(p, "folder/")) {
      p.remove_prefix(7);
      r.folder = true;
    } else {
      return {};
    }
    while (!p.empty() && p.back() == '/') p.remove_suffix(1);
    r.handle = std::string(p);
    // A folder fragment may name a node: KEY/file/N or KEY/folder/N.
    const size_t fs = frag.find('/');
    r.key = std::string(frag.substr(0, fs));
    if (fs != std::string_view::npos && r.folder) {
      std::string_view rest = frag.substr(fs + 1);
      if (starts_with(rest, "file/")) {
        r.node_file = true;
        rest.remove_prefix(5);
      } else if (starts_with(rest, "folder/")) {
        rest.remove_prefix(7);
      } else {
        rest = {};
      }
      r.node = std::string(rest);
    }
  }
  if (!valid_handle(r.handle) || !valid_key(r.key, r.folder)) return {};
  if (!r.node.empty() && !valid_handle(r.node)) return {};
  return mega_ref_string(r);
}

std::string mega_error_text(long long code) {
  switch (code) {
    case -2: return "MEGA rejected the request (invalid arguments)";
    case -3: return "MEGA is busy; try again";
    case -4: return "MEGA rate limit reached; try again later";
    case -6: return "Too many requests to MEGA; try again later";
    case -8: return "This MEGA link has expired";
    case -9: return "Not found: the MEGA link was removed or its key is wrong";
    case -11: return "Access to this MEGA link is denied";
    case -16: return "MEGA blocked this link (taken down)";
    case -17: return "MEGA transfer quota exceeded; it recovers after a few hours";
    case -18: return "This MEGA link is temporarily unavailable";
    case -19: return "Too many connections to MEGA";
    case -401: return "The owner of this MEGA link is over their transfer quota";
    default: return "MEGA error " + std::to_string(code);
  }
}

std::string mega_b64_encode(std::string_view bytes) {
  static const char* tab =
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_";
  std::string out;
  unsigned acc = 0;
  int bits = 0;
  for (char c : bytes) {
    acc = (acc << 8) | uint8_t(c);
    bits += 8;
    while (bits >= 6) {
      bits -= 6;
      out += tab[(acc >> bits) & 63];
    }
  }
  if (bits > 0) out += tab[(acc << (6 - bits)) & 63];
  return out;
}

std::optional<std::string> mega_b64_decode(std::string_view text) {
  auto val = [](char c) -> int {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '-' || c == '+') return 62;
    if (c == '_' || c == '/') return 63;
    return -1;
  };
  while (!text.empty() && text.back() == '=') text.remove_suffix(1);
  if (text.size() % 4 == 1) return std::nullopt;
  std::string out;
  unsigned acc = 0;
  int bits = 0;
  for (char c : text) {
    const int v = val(c);
    if (v < 0) return std::nullopt;
    acc = (acc << 6) | unsigned(v);
    bits += 6;
    if (bits >= 8) {
      bits -= 8;
      out += char((acc >> bits) & 0xff);
    }
  }
  return out;
}

// ---------------------------------------------------------------------------
// Pages
// ---------------------------------------------------------------------------

std::string mega_folder_markdown(const std::vector<MegaNode>& nodes,
                                 const MegaRef& ref) {
  const MegaNode* dir = nullptr;
  if (ref.node.empty()) {
    for (const auto& n : nodes)
      if (n.folder && !find_node(nodes, n.parent)) {
        dir = &n;
        break;
      }
  } else {
    dir = find_node(nodes, ref.node);
  }
  if (!dir || !dir->folder)
    return "# Not found\n\nThis folder is not part of the MEGA folder link.\n";
  std::string md = "# " + esc(display_name(*dir)) + "\n\n";
  if (std::string path = path_line(nodes, *dir, ref); !path.empty())
    md += "In " + path + "\n\n";
  std::vector<const MegaNode*> folders, files;
  for (const auto& n : nodes) {
    if (n.parent != dir->handle) continue;
    (n.folder ? folders : files).push_back(&n);
  }
  auto by_name = [](const MegaNode* a, const MegaNode* b) {
    const std::string la = ascii_lower(a->name), lb = ascii_lower(b->name);
    return la != lb ? la < lb : a->handle < b->handle;
  };
  std::sort(folders.begin(), folders.end(), by_name);
  std::sort(files.begin(), files.end(), by_name);
  // File counts and sizes of whole subtrees.
  std::map<std::string, std::pair<long long, long long>> sub;
  for (const auto& n : nodes) {
    if (n.folder) continue;
    const MegaNode* cur = find_node(nodes, n.parent);
    for (int guard = 0; cur && guard < 256; ++guard) {
      auto& s = sub[cur->handle];
      s.first += 1;
      s.second += n.size;
      cur = find_node(nodes, cur->parent);
    }
  }
  auto count = [](long long n) {
    return std::to_string(n) + (n == 1 ? " file" : " files");
  };
  const auto total = sub[dir->handle];
  md += count(total.first) + ", " + human_size(total.second) + "\n\n";
  if (folders.empty() && files.empty()) md += "This folder is empty.\n";
  if (!folders.empty()) {
    md += "## Folders\n\n";
    for (const MegaNode* f : folders) {
      const auto s = sub[f->handle];
      md += "- " + link(display_name(*f) + "/", node_ref(ref, f->handle, false)) +
            " · " + count(s.first) + ", " + human_size(s.second) + "\n";
    }
    md += "\n";
  }
  if (!files.empty()) {
    md += "## Files\n\n";
    for (const MegaNode* f : files) {
      md += "- " + link(display_name(*f), node_ref(ref, f->handle, true)) + " · " +
            human_size(f->size);
      if (std::string d = utc_date(f->time); !d.empty()) md += " · " + d;
      md += "\n";
    }
  }
  return md;
}

std::string mega_file_markdown(std::string_view name, long long size,
                               long long time, const MegaRef& ref,
                               const std::vector<MegaNode>& in_folder) {
  std::string md = "# " + esc(name.empty() ? "(unnamed)" : name) + "\n\n";
  if (const MegaNode* n = find_node(in_folder, ref.node))
    if (std::string path = path_line(in_folder, *n, ref); !path.empty())
      md += "In " + path + "\n\n";
  md += "- Size: " + human_size(size) + "\n";
  if (std::string d = utc_date(time); !d.empty()) md += "- Uploaded: " + d + "\n";
  MegaRef dl = ref;
  dl.download = true;
  if (dl.folder) dl.node_file = true;
  md += "\n" + link("Download", mega_ref_string(dl)) +
        " (decrypted here; MEGA limits anonymous transfers per day)\n";
  return md;
}

#if defined(XANATOO_MEGA) && XANATOO_MEGA

// ---------------------------------------------------------------------------
// Decryption
// ---------------------------------------------------------------------------

namespace {

AesBlock block_of(std::string_view s, size_t at = 0) {
  AesBlock b{};
  for (size_t i = 0; i < 16 && at + i < s.size(); ++i) b[i] = uint8_t(s[at + i]);
  return b;
}

// The AES key of a node key: a file key's two halves XORed, a folder key as is.
AesBlock aes_key_of(std::string_view node_key) {
  AesBlock k = block_of(node_key, 0);
  if (node_key.size() >= 32)
    for (size_t i = 0; i < 16; ++i) k[i] ^= uint8_t(node_key[16 + i]);
  return k;
}

// AES-CBC with a zero IV, no padding; `data` is whole blocks.
std::string cbc_decrypt(const Aes128& aes, std::string_view data) {
  std::string out;
  AesBlock prev{};
  for (size_t i = 0; i + 16 <= data.size(); i += 16) {
    const AesBlock c = block_of(data, i);
    AesBlock p = c;
    aes.decrypt(p);
    for (size_t j = 0; j < 16; ++j) out += char(p[j] ^ prev[j]);
    prev = c;
  }
  return out;
}

}  // namespace

std::string mega_api_error(const Json& v) {
  if (v.type == Json::Type::Number && v.n < 0) return mega_error_text((long long)v.n);
  if (v.type == Json::Type::Array && !v.items.empty())
    return mega_api_error(v.items[0]);
  if (const Json* e = json_get(v, "e"); e && e->type == Json::Type::Number && e->n < 0)
    return mega_error_text((long long)e->n);
  return {};
}

std::optional<std::string> mega_attr_name(std::string_view at_b64,
                                          std::string_view node_key) {
  const auto at = mega_b64_decode(at_b64);
  if (!at || at->empty() || at->size() % 16 != 0 || node_key.size() < 16)
    return std::nullopt;
  const Aes128 aes(aes_key_of(node_key));
  std::string plain = cbc_decrypt(aes, *at);
  if (const size_t nul = plain.find('\0'); nul != std::string::npos) plain.resize(nul);
  if (!starts_with(plain, "MEGA{\"")) return std::nullopt;
  const auto json = json_parse(std::string_view(plain).substr(4));
  if (!json) return std::nullopt;
  return json_string(json_get(*json, "n"));
}

std::vector<MegaNode> mega_folder_nodes(std::string_view f_json,
                                        std::string_view folder_key,
                                        std::string* err) {
  std::vector<MegaNode> out;
  const auto json = json_parse(f_json);
  if (!json) {
    if (err) *err = "MEGA sent an unreadable folder listing";
    return out;
  }
  const Json* reply = json->type == Json::Type::Array ? json_at(*json, 0) : &*json;
  if (!reply) reply = &*json;
  if (std::string e = mega_api_error(*reply); !e.empty()) {
    if (err) *err = e;
    return out;
  }
  const Json* f = json_get(*reply, "f");
  if (!f || f->type != Json::Type::Array) {
    if (err) *err = "MEGA sent no folder listing";
    return out;
  }
  const Aes128 aes(block_of(folder_key));
  for (const Json& item : f->items) {
    MegaNode n;
    n.handle = json_string(json_get(item, "h"));
    n.parent = json_string(json_get(item, "p"));
    const long long t = json_number(json_get(item, "t"));
    if (n.handle.empty() || (t != 0 && t != 1)) continue;  // account roots
    n.folder = t == 1;
    n.size = json_number(json_get(item, "s"));
    n.time = json_number(json_get(item, "ts"));
    // "k" holds "id:key" pairs separated by "/"; the last one first.
    const std::string k = json_string(json_get(item, "k"));
    std::vector<std::string_view> parts;
    for (size_t pos = 0; pos < k.size();) {
      const size_t slash = std::min(k.find('/', pos), k.size());
      parts.emplace_back(std::string_view(k).substr(pos, slash - pos));
      pos = slash + 1;
    }
    const std::string at = json_string(json_get(item, "a"));
    const size_t want = n.folder ? 16 : 32;
    for (auto it = parts.rbegin(); it != parts.rend() && n.key.empty(); ++it) {
      const size_t colon = it->find(':');
      if (colon == std::string_view::npos) continue;
      const auto enc = mega_b64_decode(it->substr(colon + 1));
      if (!enc || enc->size() != want) continue;  // longer: RSA (accounts only)
      std::string key;
      for (size_t i = 0; i < want; i += 16) {
        AesBlock b = block_of(*enc, i);
        aes.decrypt(b);
        key.append(reinterpret_cast<const char*>(b.data()), 16);
      }
      if (auto name = mega_attr_name(at, key)) {
        n.name = std::move(*name);
        n.key = std::move(key);
      }
    }
    out.push_back(std::move(n));
  }
  return out;
}

struct MegaDecryptor::Impl {
  explicit Impl(const AesBlock& key) : aes(key) {}
  Aes128 aes;
  uint8_t nonce[8]{};
  uint8_t want_mac[8]{};
  uint64_t pos = 0;
  AesBlock keystream{};
  AesBlock plain{};  // the current plain text block (for the MAC)
  AesBlock chunk_mac{};
  AesBlock file_mac{};
  uint64_t chunk_start = 0;
  uint64_t chunk_end = 131072;
  uint64_t chunk_step = 131072;

  void reset_chunk() {
    for (int i = 0; i < 16; ++i) chunk_mac[i] = nonce[i % 8];
  }
  void mac_block() {
    for (int i = 0; i < 16; ++i) chunk_mac[i] ^= plain[i];
    aes.encrypt(chunk_mac);
    plain = {};
  }
  void fold_chunk() {
    for (int i = 0; i < 16; ++i) file_mac[i] ^= chunk_mac[i];
    aes.encrypt(file_mac);
  }
};

MegaDecryptor::MegaDecryptor(std::string_view file_key)
    : impl_(std::make_unique<Impl>(aes_key_of(file_key))) {
  for (size_t i = 0; i < 8 && 16 + i < file_key.size(); ++i)
    impl_->nonce[i] = uint8_t(file_key[16 + i]);
  for (size_t i = 0; i < 8 && 24 + i < file_key.size(); ++i)
    impl_->want_mac[i] = uint8_t(file_key[24 + i]);
  impl_->reset_chunk();
}
MegaDecryptor::~MegaDecryptor() = default;

void MegaDecryptor::update(std::string& data) {
  Impl& d = *impl_;
  for (char& c : data) {
    const unsigned off = unsigned(d.pos % 16);
    if (off == 0) {
      // Counter block: the 8-byte nonce, then the block number (big-endian).
      const uint64_t n = d.pos / 16;
      for (int i = 0; i < 8; ++i) d.keystream[i] = d.nonce[i];
      for (int i = 0; i < 8; ++i) d.keystream[8 + i] = uint8_t(n >> (56 - 8 * i));
      d.aes.encrypt(d.keystream);
    }
    c = char(uint8_t(c) ^ d.keystream[off]);
    d.plain[off] = uint8_t(c);
    ++d.pos;
    if (d.pos % 16 == 0) {
      d.mac_block();
      // Chunks of 128 KiB, 256 KiB, … 1 MiB, then 1 MiB each.
      if (d.pos == d.chunk_end) {
        d.fold_chunk();
        d.reset_chunk();
        d.chunk_start = d.pos;
        if (d.chunk_step < 1048576) d.chunk_step += 131072;
        d.chunk_end += d.chunk_step;
      }
    }
  }
}

bool MegaDecryptor::mac_ok() {
  Impl& d = *impl_;
  // The open chunk, its partial last block zero padded; never an empty one.
  if (d.pos % 16 != 0) d.mac_block();
  if (d.pos > d.chunk_start) {
    d.fold_chunk();
    d.reset_chunk();
    d.chunk_start = d.pos;
  }
  uint8_t got[8];
  for (int i = 0; i < 4; ++i) {
    got[i] = d.file_mac[i] ^ d.file_mac[4 + i];
    got[4 + i] = d.file_mac[8 + i] ^ d.file_mac[12 + i];
  }
  return std::memcmp(got, d.want_mac, 8) == 0;
}

#endif  // XANATOO_MEGA

}  // namespace xanatoo
