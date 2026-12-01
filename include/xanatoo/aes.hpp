// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

// AES-128 single-block encryption and decryption, from the TLS backend's
// crypto library (src/aes_openssl.cpp or src/aes_mbedtls.cpp; not in the
// browser build). Modes (ECB, CBC, CTR, CBC-MAC) are built on top by the
// callers: MEGA (mega.cpp) needs all of them on one key.

#include <array>
#include <cstdint>
#include <memory>

namespace xanatoo {

using AesBlock = std::array<uint8_t, 16>;

class Aes128 {
public:
  explicit Aes128(const AesBlock& key);
  ~Aes128();
  Aes128(Aes128&&) noexcept;
  Aes128& operator=(Aes128&&) noexcept;
  Aes128(const Aes128&) = delete;
  Aes128& operator=(const Aes128&) = delete;

  // One 16-byte block in place.
  void encrypt(AesBlock& block) const;
  void decrypt(AesBlock& block) const;

private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace xanatoo
