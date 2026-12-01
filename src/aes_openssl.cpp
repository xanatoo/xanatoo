// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
// Aes128 on OpenSSL's EVP interface (1.1 and 3.x: the R36S sysroot has 1.1).
#include "xanatoo/aes.hpp"

#include <openssl/evp.h>

#include <cstdlib>

namespace xanatoo {

namespace {
EVP_CIPHER_CTX* make_ctx(const AesBlock& key, bool enc) {
  EVP_CIPHER_CTX* ctx = EVP_CIPHER_CTX_new();
  if (!ctx ||
      EVP_CipherInit_ex(ctx, EVP_aes_128_ecb(), nullptr, key.data(), nullptr,
                        enc ? 1 : 0) != 1)
    std::abort();  // out of memory or a broken libcrypto
  EVP_CIPHER_CTX_set_padding(ctx, 0);
  return ctx;
}

void run(EVP_CIPHER_CTX* ctx, AesBlock& block) {
  int len = 0;
  AesBlock out{};
  if (EVP_CipherUpdate(ctx, out.data(), &len, block.data(), 16) != 1 || len != 16)
    std::abort();
  block = out;
}
}  // namespace

struct Aes128::Impl {
  EVP_CIPHER_CTX* enc = nullptr;
  EVP_CIPHER_CTX* dec = nullptr;
  ~Impl() {
    EVP_CIPHER_CTX_free(enc);
    EVP_CIPHER_CTX_free(dec);
  }
};

Aes128::Aes128(const AesBlock& key) : impl_(std::make_unique<Impl>()) {
  impl_->enc = make_ctx(key, true);
  impl_->dec = make_ctx(key, false);
}
Aes128::~Aes128() = default;
Aes128::Aes128(Aes128&&) noexcept = default;
Aes128& Aes128::operator=(Aes128&&) noexcept = default;

void Aes128::encrypt(AesBlock& block) const { run(impl_->enc, block); }
void Aes128::decrypt(AesBlock& block) const { run(impl_->dec, block); }

}  // namespace xanatoo
