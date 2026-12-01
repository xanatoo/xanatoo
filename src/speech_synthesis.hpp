// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace xanatoo {

std::vector<uint8_t> synthesize_speech(const std::string& text,
                                       const std::string& voice, int rate,
                                       const std::atomic<bool>& cancel,
                                       std::string& error);

// `default_voice`, when given, receives the engine's own voice (the one
// an empty voice name speaks with; Piper's "voice"), "" if unknown.
std::vector<std::string> list_speech_voices(const std::atomic<bool>& cancel,
                                             std::string& error,
                                             std::string* default_voice = nullptr);

}  // namespace xanatoo
