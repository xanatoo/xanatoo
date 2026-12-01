// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
// Offline tests for MEGA refs, pages and decryption. The encrypting side
// (what MEGA's uploader does) is written out here independently.
#include "xanatoo/aes.hpp"
#include "xanatoo/mega.hpp"

#include <cassert>
#include <cstdio>
#include <string>
#include <vector>

using namespace xanatoo;

static bool has(const std::string& s, const std::string& part) {
  return s.find(part) != std::string::npos;
}

static AesBlock block_of(const std::string& s, size_t at = 0) {
  AesBlock b{};
  for (size_t i = 0; i < 16 && at + i < s.size(); ++i) b[i] = uint8_t(s[at + i]);
  return b;
}

static std::string str_of(const AesBlock& b) {
  return std::string(reinterpret_cast<const char*>(b.data()), 16);
}

static std::string hex(const AesBlock& b) {
  std::string out;
  char t[3];
  for (uint8_t c : b) {
    std::snprintf(t, sizeof t, "%02x", c);
    out += t;
  }
  return out;
}

static std::string bytes(size_t n, unsigned seed) {
  std::string s(n, '\0');
  for (size_t i = 0; i < n; ++i) {
    seed = seed * 1103515245u + 12345u;
    s[i] = char(seed >> 16);
  }
  return s;
}

static AesBlock aes_key_of(const std::string& node_key) {
  AesBlock k = block_of(node_key);
  if (node_key.size() >= 32)
    for (int i = 0; i < 16; ++i) k[i] ^= uint8_t(node_key[16 + i]);
  return k;
}

// ECB-encrypt a node key under the folder key, base64url.
static std::string wrap_key(const std::string& key, const std::string& folder_key) {
  const Aes128 aes(block_of(folder_key));
  std::string out;
  for (size_t i = 0; i < key.size(); i += 16) {
    AesBlock b = block_of(key, i);
    aes.encrypt(b);
    out += str_of(b);
  }
  return mega_b64_encode(out);
}

// "MEGA{json}" zero padded, AES-CBC (zero IV) with the node's AES key.
static std::string attrs(const std::string& json, const std::string& node_key) {
  std::string plain = "MEGA" + json;
  plain.resize((plain.size() + 15) / 16 * 16, '\0');
  const Aes128 aes(aes_key_of(node_key));
  AesBlock prev{};
  std::string out;
  for (size_t i = 0; i < plain.size(); i += 16) {
    AesBlock b = block_of(plain, i);
    for (int j = 0; j < 16; ++j) b[j] ^= prev[j];
    aes.encrypt(b);
    out += str_of(b);
    prev = b;
  }
  return mega_b64_encode(out);
}

// Upload side: encrypt `plain` with a fresh 32-byte file key (AES key K,
// nonce N), compute the chunk MACs, and store the condensed MAC in the key.
static std::string encrypt_file(const std::string& plain, std::string& cipher) {
  const std::string k = bytes(16, 7), nonce = bytes(8, 9);
  const Aes128 aes(block_of(k));
  cipher = plain;
  for (size_t i = 0; i < plain.size(); ++i) {
    AesBlock ctr{};
    for (int j = 0; j < 8; ++j) ctr[j] = uint8_t(nonce[j]);
    const uint64_t n = i / 16;
    for (int j = 0; j < 8; ++j) ctr[8 + j] = uint8_t(n >> (56 - 8 * j));
    aes.encrypt(ctr);
    cipher[i] = char(uint8_t(plain[i]) ^ ctr[i % 16]);
  }
  // Chunk bounds: 128K, 256K, … 1M, then 1M steps.
  std::vector<size_t> starts{0};
  for (size_t step = 131072, at = 0;;) {
    at += step;
    if (at >= plain.size()) break;
    starts.push_back(at);
    if (step < 1048576) step += 131072;
  }
  AesBlock file_mac{};
  for (size_t c = 0; c < starts.size(); ++c) {
    const size_t end = c + 1 < starts.size() ? starts[c + 1] : plain.size();
    AesBlock mac;
    for (int j = 0; j < 16; ++j) mac[j] = uint8_t(nonce[j % 8]);
    for (size_t i = starts[c]; i < end; i += 16) {
      AesBlock b{};
      for (size_t j = 0; j < 16 && i + j < end; ++j) b[j] = uint8_t(plain[i + j]);
      for (int j = 0; j < 16; ++j) mac[j] ^= b[j];
      aes.encrypt(mac);
    }
    for (int j = 0; j < 16; ++j) file_mac[j] ^= mac[j];
    aes.encrypt(file_mac);
  }
  std::string meta(8, '\0');
  for (int i = 0; i < 4; ++i) {
    meta[i] = char(file_mac[i] ^ file_mac[4 + i]);
    meta[4 + i] = char(file_mac[8 + i] ^ file_mac[12 + i]);
  }
  // Stored key: (K xor (N, MAC)) followed by (N, MAC).
  const std::string tail = nonce + meta;
  std::string key(32, '\0');
  for (int i = 0; i < 16; ++i) {
    key[i] = char(uint8_t(k[i]) ^ uint8_t(tail[i]));
    key[16 + i] = tail[i];
  }
  return key;
}

int main() {
  // AES-128 known answer (FIPS-197 C.1).
  {
    AesBlock key, pt;
    for (int i = 0; i < 16; ++i) {
      key[i] = uint8_t(i);
      pt[i] = uint8_t(i * 0x11);
    }
    const Aes128 aes(key);
    AesBlock b = pt;
    aes.encrypt(b);
    assert(hex(b) == "69c4e0d86a7b0430d8cdb78070b4c55a");
    aes.decrypt(b);
    assert(b == pt);
  }

  // base64url.
  for (size_t n = 0; n < 40; ++n) {
    const std::string s = bytes(n, unsigned(n));
    assert(*mega_b64_decode(mega_b64_encode(s)) == s);
  }
  assert(mega_b64_encode("\xfb\xff") == "-_8");
  assert(!mega_b64_decode("a*b"));

  // Refs.
  const std::string fkey(43, 'A'), dkey = "abcdefghij-_ABCDEFGHIJ";
  {
    const auto r = parse_mega_ref("mega:file/AbCd1234!" + fkey);
    assert(r && !r->folder && r->handle == "AbCd1234" && r->key == fkey && !r->download);
    assert(mega_ref_string(*r) == "mega:file/AbCd1234!" + fkey);
    assert(mega_web_url(*r) == "https://mega.nz/file/AbCd1234#" + fkey);
    assert(parse_mega_ref("mega:file/AbCd1234!" + fkey + "?download")->download);
    assert(!parse_mega_ref("mega:file/AbCd1234!" + dkey));       // folder-size key
    assert(!parse_mega_ref("mega:file/AbCd1234!" + fkey + "/file/x1234567"));
    assert(!parse_mega_ref("mega:file/AbCd1234!" + fkey + "?page=2"));
    assert(!parse_mega_ref("mega:file/AbCd1234"));
    assert(!parse_mega_ref("mega:folder/AbCd1234!" + dkey + "?download"));
    const auto f = parse_mega_ref("mega:folder/F0ld3r00!" + dkey + "/file/N0de0001?download");
    assert(f && f->folder && f->node == "N0de0001" && f->node_file && f->download);
    assert(mega_web_url(*f) == "https://mega.nz/folder/F0ld3r00#" + dkey + "/file/N0de0001");
    assert(is_mega_ref("mega:folder/F0ld3r00!" + dkey + "/folder/N0de0002"));
    assert(!is_mega_ref("https://mega.nz/folder/F0ld3r00#" + dkey));
  }
  {
    assert(mega_ref_from_web_url("https://mega.nz/file/AbCd1234#" + fkey) ==
           "mega:file/AbCd1234!" + fkey);
    assert(mega_ref_from_web_url("https://mega.nz/embed/AbCd1234#" + fkey) ==
           "mega:file/AbCd1234!" + fkey);
    assert(mega_ref_from_web_url("https://mega.co.nz/#!AbCd1234!" + fkey) ==
           "mega:file/AbCd1234!" + fkey);
    assert(mega_ref_from_web_url("https://mega.nz/folder/F0ld3r00#" + dkey) ==
           "mega:folder/F0ld3r00!" + dkey);
    assert(mega_ref_from_web_url("https://mega.nz/folder/F0ld3r00#" + dkey + "/file/N0de0001") ==
           "mega:folder/F0ld3r00!" + dkey + "/file/N0de0001");
    assert(mega_ref_from_web_url("https://mega.nz/#F!F0ld3r00!" + dkey + "!N0de0002") ==
           "mega:folder/F0ld3r00!" + dkey + "/folder/N0de0002");
    assert(mega_ref_from_web_url("https://mega.nz/file/AbCd1234").empty());  // no key
    assert(mega_ref_from_web_url("https://example.com/file/AbCd1234#" + fkey).empty());
    assert(mega_ref_from_web_url("https://mega.nz/pro").empty());
  }
  assert(has(mega_error_text(-9), "Not found"));
  assert(has(mega_error_text(-17), "quota"));

  // A folder link with a subfolder and two files, built like MEGA builds it.
  const std::string folder_key = bytes(16, 1);
  const std::string root_key = bytes(16, 2), sub_key = bytes(16, 3);
  const std::string file_key = bytes(32, 4), other_key = bytes(32, 5);
  const std::string reply =
      R"([{"f":[)"
      R"({"h":"R00t0000","p":"Own3r000","u":"x","t":1,"a":")" +
      attrs(R"({"n":"Photos"})", root_key) + R"(","k":"R00t0000:)" +
      wrap_key(root_key, folder_key) + R"(","ts":1700000000},)"
      R"({"h":"Sub00000","p":"R00t0000","u":"x","t":1,"a":")" +
      attrs(R"({"n":"2024 [trip]"})", sub_key) + R"(","k":"R00t0000:)" +
      wrap_key(sub_key, folder_key) + R"(","ts":1700000000},)"
      R"({"h":"F1le0000","p":"Sub00000","u":"x","t":0,"s":2048,"a":")" +
      attrs(R"({"n":"beach.jpg","c":"x"})", file_key) + R"(","k":"R00t0000:)" +
      wrap_key(file_key, folder_key) + R"(","ts":1704067200},)"
      R"({"h":"F1le0001","p":"R00t0000","u":"x","t":0,"s":5,"a":")" +
      attrs(R"({"n":"readme.txt"})", other_key) + R"(","k":"Other000:AAAA/R00t0000:)" +
      wrap_key(other_key, folder_key) + R"(","ts":0},)"
      R"({"h":"Bad00000","p":"R00t0000","u":"x","t":0,"s":1,"a":"AAAAAAAAAAAAAAAAAAAAAA","k":"R00t0000:)" +
      wrap_key(other_key, bytes(16, 99)) + R"("}]}])";
  {
    std::string err;
    const auto nodes = mega_folder_nodes(reply, folder_key, &err);
    assert(err.empty() && nodes.size() == 5);
    assert(nodes[0].name == "Photos" && nodes[0].folder && nodes[0].key == root_key);
    assert(nodes[1].name == "2024 [trip]");
    assert(nodes[2].name == "beach.jpg" && nodes[2].size == 2048 && nodes[2].key == file_key);
    assert(nodes[3].name == "readme.txt");  // the last of several "k" pairs
    assert(nodes[4].name.empty() && nodes[4].key.empty());

    MegaRef link;
    link.folder = true;
    link.handle = "F0ld3r00";
    link.key = mega_b64_encode(folder_key);
    const std::string root = mega_folder_markdown(nodes, link);
    assert(has(root, "# Photos"));
    assert(has(root, "3 files, 2.0 KB"));
    assert(has(root, "[2024 (trip)/](mega:folder/F0ld3r00!" + link.key + "/folder/Sub00000) · 1 file, 2.0 KB"));
    assert(has(root, "[readme.txt](mega:folder/F0ld3r00!" + link.key + "/file/F1le0001) · 5 bytes\n"));
    assert(has(root, "(undecryptable Bad00000)"));
    assert(root.find("## Folders") < root.find("## Files"));

    link.node = "Sub00000";
    const std::string sub = mega_folder_markdown(nodes, link);
    assert(has(sub, "# 2024 \\[trip\\]"));
    assert(has(sub, "In [Photos](mega:folder/F0ld3r00!" + link.key + ")"));
    assert(has(sub, "· 2.0 KB · 2024-01-01"));
    link.node = "Nope0000";
    assert(has(mega_folder_markdown(nodes, link), "# Not found"));

    link.node = "F1le0000";
    link.node_file = true;
    const std::string file = mega_file_markdown("beach.jpg", 2048, 1704067200, link, nodes);
    assert(has(file, "# beach.jpg"));
    assert(has(file, "In [Photos](mega:folder/F0ld3r00!" + link.key + ") / [2024 (trip)]("));
    assert(has(file, "[Download](mega:folder/F0ld3r00!" + link.key + "/file/F1le0000?download)"));
    assert(parse_mega_ref("mega:folder/F0ld3r00!" + link.key + "/file/F1le0000?download"));
  }
  {
    std::string err;
    assert(mega_folder_nodes("[-9]", folder_key, &err).empty() && has(err, "Not found"));
    assert(mega_folder_nodes("-9", folder_key, &err).empty() && has(err, "Not found"));
    assert(mega_folder_nodes("{\"e\":-16}", folder_key, &err).empty() && has(err, "blocked"));
  }

  // Attributes of a public file.
  assert(*mega_attr_name(attrs(R"({"n":"a.bin"})", file_key), file_key) == "a.bin");
  assert(!mega_attr_name(attrs(R"({"n":"a.bin"})", file_key), other_key));

  // Streaming decryption and MAC over chunk boundaries, in odd pieces.
  for (size_t size : {size_t(1), size_t(16), size_t(100), size_t(131072),
                      size_t(131072 + 262144), size_t(131072 + 17),
                      size_t(4 * 1048576 + 12345)}) {
    const std::string plain = bytes(size, unsigned(size));
    std::string cipher;
    const std::string key = encrypt_file(plain, cipher);
    for (size_t piece : {size_t(1000), size_t(16384), size_t(65536 + 7)}) {
      MegaDecryptor dec(key);
      std::string out;
      for (size_t at = 0; at < cipher.size(); at += piece) {
        std::string part = cipher.substr(at, piece);
        dec.update(part);
        out += part;
      }
      assert(out == plain);
      assert(dec.mac_ok());
    }
    std::string bad = cipher;
    bad[bad.size() / 2] ^= 1;
    MegaDecryptor dec(key);
    dec.update(bad);
    assert(!dec.mac_ok());
  }

  std::puts("mega_tests: ok");
  return 0;
}
