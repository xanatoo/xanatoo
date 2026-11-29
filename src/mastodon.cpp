// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/mastodon.hpp"

#include "forum_common.hpp"
#include "xanatoo/http_url.hpp"
#include "xanatoo/text_escape.hpp"
#include "xanatoo/util.hpp"

#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
#include "xanatoo/http_status.hpp"
#include "xanatoo/https.hpp"
#include "xanatoo/version.hpp"
#endif

#include <algorithm>
#include <iterator>
#include <set>

namespace xanatoo {

namespace {

using namespace forum;

constexpr std::string_view kScheme = "mastodon:";

bool status_id(std::string_view id) {
  return !id.empty() && id.find_first_not_of("0123456789") == id.npos;
}

bool account_name(std::string_view acct) {
  const size_t at = acct.find('@');
  const auto user = acct.substr(0, at);
  if (user.empty() || user.find_first_not_of(
          "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-") != user.npos ||
      user == "." || user == "..") return false;
  if (at == acct.npos) return true;
  const auto domain = acct.substr(at + 1);
  return !domain.empty() && domain.find_first_not_of(
      "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-") == domain.npos &&
      domain.front() != '.' && domain.back() != '.';
}

bool hashtag(std::string_view tag) {
  return !tag.empty() && is_valid_utf8(tag) &&
         std::all_of(tag.begin(), tag.end(), [](unsigned char ch) {
           return ch >= 128 || ch == '_' || (ch >= '0' && ch <= '9') ||
                  (ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z');
         });
}

std::string web_path(const MastodonRef& ref) {
  if (ref.explore) return "/explore";
  if (!ref.tag.empty()) return "/tags/" + url_encode(ref.tag);
  std::string path = "/@" + ref.account;
  if (!ref.status.empty()) path += "/" + ref.status;
  return path;
}

std::string profile_ref(const Json& account, const MastodonRef& ref) {
  const std::string acct = str(account, "acct");
  if (!account_name(acct)) return {};
  return mastodon_ref_string({ref.instance, acct, {}, {}});
}

const Json& member(const Json& object, std::string_view key) {
  static const Json empty;
  const Json* value = json_get(object, key);
  return value ? *value : empty;
}

std::string display_name(const Json& account) {
  std::string name = str(account, "display_name");
  if (name.empty()) {
    const std::string acct = str(account, "acct");
    if (!acct.empty()) name = "@" + acct;
  }
  return name;
}

void append_status(Document& doc, NodeId thread, const Json& status,
                   const MastodonRef& ref, bool conversation,
                   std::set<std::string>& seen) {
  const std::string id = str(status, "id");
  if (!status_id(id) || !seen.insert(id).second) return;

  const Json& booster = member(status, "account");
  const Json& reblog = member(status, "reblog");
  const bool boosted = reblog.type == Json::Type::Object;
  const Json& post = boosted ? reblog : status;
  const Json& account = member(post, "account");

  MsgHead head;
  head.label = id;
  head.author = display_name(account);
  head.author_href = profile_ref(account, ref);
  head.iso = str(post, "created_at");
  const std::string post_id = str(post, "id");
  if (!head.author_href.empty() && status_id(post_id))
    head.permalink = head.author_href + "/" + post_id;
  if (conversation) {
    const std::string parent = str(status, "in_reply_to_id");
    if (parent != id && seen.contains(parent)) {
      head.reply_to = parent;
      head.indent = true;
    }
  }

  const NodeId message = add_message(doc, thread, head);
  if (boosted) {
    const NodeId caption = doc.create(NodeKind::Caption, message);
    add_text(doc, caption, "Boosted by ");
    add_link(doc, caption, display_name(booster), profile_ref(booster, ref));
  }

  const std::string warning = str(post, "spoiler_text");
  if (!warning.empty())
    add_text(doc, doc.create(NodeKind::Paragraph, message),
             "Content warning: " + warning, InlineKind::Strong);

  std::string base = str(post, "url");
  if (!parse_http_url(base)) base = mastodon_web_url(ref);
  const auto first_node = doc.nodes.size();
  append_html(doc, message, str(post, "content"), base);
  for (size_t i = first_node; i < doc.nodes.size(); ++i) {
    for (auto& span : doc.nodes[i].spans) {
      if (span.rel != kRelTag) continue;
      const auto url = parse_http_url(span.href);
      if (!url || !starts_with(url->target, "/tags/")) continue;
      const auto tag = parse_mastodon_ref("mastodon:" + ref.instance + url->target);
      if (tag) span.href = mastodon_ref_string(*tag);
    }
  }

  for (const Json& media : arr(post, "media_attachments")) {
    const std::string url = str(media, "url");
    if (!parse_http_url(url)) continue;
    std::string label = str(media, "description");
    if (label.empty()) label = "Open " + str(media, "type") + " attachment";
    add_link(doc, doc.create(NodeKind::Caption, message), label, url);
  }
}

#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
std::optional<Json> fetch_json(const std::string& url, std::string* err) {
  auto response = https_get_follow(url, user_agent("Mastodon"), err);
  if (!response) return std::nullopt;
  if (response->status != 200) {
    if (err) *err = http_status_error(response->status);
    return std::nullopt;
  }
  auto json = json_parse(response->body);
  if (!json && err) *err = "Invalid JSON from Mastodon";
  return json;
}
#endif

}  // namespace

std::optional<MastodonRef> parse_mastodon_ref(std::string_view address) {
  trim_ascii(address);
  if (!starts_with_ci(address, kScheme)) return std::nullopt;
  const auto url = parse_http_url("https://" + std::string(address.substr(kScheme.size())));
  if (!url) return std::nullopt;

  std::string_view path = url->target;
  if (path.find('?') != path.npos) return std::nullopt;
  const std::string instance = ascii_lower(url->authority);
  if (path == "/explore" || path == "/explore/") return MastodonRef{instance, {}, {}, {}, true};
  if (starts_with(path, "/tags/")) {
    auto tag = path.substr(6);
    if (ends_with(tag, "/")) tag.remove_suffix(1);
    const auto decoded = percent_decode(tag);
    if (!hashtag(decoded)) return std::nullopt;
    return MastodonRef{instance, {}, {}, ascii_lower(decoded)};
  }
  if (!starts_with(path, "/@")) return std::nullopt;
  path.remove_prefix(2);
  if (ends_with(path, "/")) path.remove_suffix(1);
  const size_t slash = path.find('/');
  const auto acct = path.substr(0, slash);
  if (!account_name(acct)) return std::nullopt;
  const auto id = slash == path.npos ? std::string_view{} : path.substr(slash + 1);
  if (slash != path.npos && !status_id(id)) return std::nullopt;
  return MastodonRef{ascii_lower(url->authority), std::string(acct), std::string(id), {}};
}

std::string mastodon_ref_string(const MastodonRef& ref) {
  return std::string(kScheme) + ref.instance + web_path(ref);
}

std::string mastodon_ref_from_web_url(std::string_view address, bool mastodon_page) {
  trim_ascii(address);
  const auto url = parse_http_url(address);
  if (!url) return {};
  // Instances linked by the bundled guides, for URL-only discovery.
  constexpr std::string_view hosts[] = {
      "chaos.social", "fedi.simonwillison.net", "fosstodon.org", "framapiaf.org",
      "hachyderm.io", "mamot.fr", "mastodon.social", "mastodon.world",
      "newsie.social", "social.jvns.ca", "social.vivaldi.net", "wikis.world"};
  const std::string authority = ascii_lower(url->authority);
  if (!mastodon_page &&
      std::none_of(std::begin(hosts), std::end(hosts), [&](std::string_view host) {
        return authority == host;
      }))
    return {};
  const auto path = url->target.substr(0, url->target.find('?'));
  if (path_ends_with_ci(path, ".rss")) return {};
  const auto ref = parse_mastodon_ref("mastodon:" + url->authority + path);
  return ref ? mastodon_ref_string(*ref) : std::string{};
}

std::string mastodon_web_url(const MastodonRef& ref) {
  return "https://" + ref.instance + web_path(ref);
}

Document mastodon_document(const MastodonRef& ref, const Json& profile_or_status,
                           const Json& posts_or_context) {
  Document doc;
  const bool conversation = !ref.status.empty();
  std::string title = conversation ? "Mastodon conversation" : display_name(profile_or_status);
  if (ref.explore) title = "Trending hashtags on " + ref.instance;
  else if (!ref.tag.empty()) title = "#" + ref.tag + " on " + ref.instance;
  else if (title.empty()) title = "@" + ref.account;
  const NodeId thread = start_document(doc, title, "mastodon");
  std::set<std::string> seen;
  if (ref.explore) {
    bool any = false;
    for (const Json& item : posts_or_context.items) {
      const std::string name = str(item, "name");
      if (hashtag(name)) {
        any = true;
        add_link(doc, doc.create(NodeKind::Paragraph, thread), "#" + name,
                 mastodon_ref_string({ref.instance, {}, {}, ascii_lower(name)}));
      }
    }
    if (!any) add_note(doc, thread, "No trending hashtags.");
  } else if (conversation) {
    for (const Json& post : arr(posts_or_context, "ancestors"))
      append_status(doc, thread, post, ref, true, seen);
    append_status(doc, thread, profile_or_status, ref, true, seen);
    for (const Json& post : arr(posts_or_context, "descendants"))
      append_status(doc, thread, post, ref, true, seen);
  } else {
    append_html(doc, thread, str(profile_or_status, "note"), mastodon_web_url(ref));
    for (const Json& post : posts_or_context.items)
      append_status(doc, thread, post, ref, false, seen);
    if (seen.empty()) add_note(doc, thread, "No public posts.");
  }
  return doc;
}

#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
std::optional<Document> mastodon_fetch(const MastodonRef& ref, std::string* err) {
  const std::string api = "https://" + ref.instance + "/api/v1/";
  const bool conversation = !ref.status.empty();
  if (ref.explore || !ref.tag.empty()) {
    auto posts = fetch_json(api + (ref.explore ? "trends/tags" : "timelines/tag/" + url_encode(ref.tag))
                            + "?limit=20", err);
    if (!posts) return std::nullopt;
    if (posts->type != Json::Type::Array) {
      if (err) *err = "Unexpected Mastodon timeline response";
      return std::nullopt;
    }
    return mastodon_document(ref, {}, *posts);
  }
  const std::string status_url = api + "statuses/" + ref.status;
  auto primary = fetch_json(conversation ? status_url :
      api + "accounts/lookup?acct=" + url_encode(ref.account), err);
  if (!primary) return std::nullopt;
  const std::string id = str(*primary, "id");
  if (!status_id(id) || (conversation && id != ref.status)) {
    if (err) *err = "Missing or unexpected ID in Mastodon response";
    return std::nullopt;
  }

  auto secondary = fetch_json(conversation ? status_url + "/context" :
      api + "accounts/" + id + "/statuses?limit=20", err);
  if (!secondary) return std::nullopt;
  const bool valid = conversation
      ? member(*secondary, "ancestors").type == Json::Type::Array &&
        member(*secondary, "descendants").type == Json::Type::Array
      : secondary->type == Json::Type::Array;
  if (!valid) {
    if (err) *err = "Unexpected Mastodon posts or conversation response";
    return std::nullopt;
  }
  return mastodon_document(ref, *primary, *secondary);
}
#endif

}  // namespace xanatoo
