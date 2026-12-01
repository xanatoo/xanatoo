// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
// Aes128 on Mbed TLS's AES module (the Android build).
#include "xanatoo/aes.hpp"

#include <mbedtls/aes.h>

namespace xanatoo {

struct Aes128::Impl {
  mbedtls_aes_context enc;
  mbedtls_aes_context dec;
  Impl() {
    mbedtls_aes_init(&enc);
    mbedtls_aes_init(&dec);
  }
  ~Impl() {
    mbedtls_aes_free(&enc);
    mbedtls_aes_free(&dec);
  }
};

Aes128::Aes128(const AesBlock& key) : impl_(std::make_unique<Impl>()) {
  mbedtls_aes_setkey_enc(&impl_->enc, key.data(), 128);
  mbedtls_aes_setkey_dec(&impl_->dec, key.data(), 128);
}
Aes128::~Aes128() = default;
Aes128::Aes128(Aes128&&) noexcept = default;
Aes128& Aes128::operator=(Aes128&&) noexcept = default;

void Aes128::encrypt(AesBlock& block) const {
  AesBlock out{};
  mbedtls_aes_crypt_ecb(&impl_->enc, MBEDTLS_AES_ENCRYPT, block.data(), out.data());
  block = out;
}

void Aes128::decrypt(AesBlock& block) const {
  AesBlock out{};
  mbedtls_aes_crypt_ecb(&impl_->dec, MBEDTLS_AES_DECRYPT, block.data(), out.data());
  block = out;
}

}  // namespace xanatoo
