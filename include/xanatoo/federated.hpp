// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

#include "xanatoo/json_dom.hpp"
#include "xanatoo/types.hpp"

namespace xanatoo {

struct FederatedRef {
  enum class Kind { ActivityPub, ThreadsProfile, ThreadsSearch };
  Kind kind;
  std::string target;  // HTTPS object URL, username, or decoded search text
};

std::optional<FederatedRef> parse_federated_ref(std::string_view address);
std::string federated_web_url(const FederatedRef& ref);
Document activitypub_document(const Json& object, const Json& page,
                              const std::string& source);
Document threads_document(const FederatedRef& ref, const Json& response);

#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
std::optional<Document> federated_fetch(const FederatedRef& ref, std::string* err);
#endif

}  // namespace xanatoo
