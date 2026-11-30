// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

#include <atomic>
#include <cstdint>
#include <string>
#include <vector>

namespace xanatoo {

std::vector<uint8_t> synthesize_speech(const std::string& text,
                                       const std::atomic<bool>& cancel,
                                       std::string& error);

}
