// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/version.hpp"

#include "xanatoo/build_version.hpp"

namespace xanatoo {

const char* version_string() { return XANATOO_VERSION; }

const char* revision_date() { return XANATOO_REVISION_DATE; }

std::string user_agent(std::string_view purpose) {
  return "xanatoo/" + std::string(XANATOO_VERSION) + " (" +
         std::string(purpose) + "; +https://github.com/xanatoo/xanatoo)";
}

}  // namespace xanatoo
