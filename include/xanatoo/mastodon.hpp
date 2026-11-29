// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

#include "xanatoo/json_dom.hpp"
#include "xanatoo/types.hpp"

namespace xanatoo {

struct MastodonRef {
  std::string instance;
  std::string account;
  std::string status;
  std::string tag;
  bool explore = false;
};

std::optional<MastodonRef> parse_mastodon_ref(std::string_view address);
std::string mastodon_ref_string(const MastodonRef& ref);
// A recognized instance may also be identified by its HTML web app.
std::string mastodon_ref_from_web_url(std::string_view address,
                                      bool mastodon_page = false);
std::string mastodon_web_url(const MastodonRef& ref);

Document mastodon_document(const MastodonRef& ref, const Json& profile_or_status,
                           const Json& posts_or_context);

#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
std::optional<Document> mastodon_fetch(const MastodonRef& ref, std::string* err);
#endif

}  // namespace xanatoo
