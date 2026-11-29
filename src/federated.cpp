// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/federated.hpp"

#include "forum_common.hpp"
#include "xanatoo/http_url.hpp"
#include "xanatoo/text_escape.hpp"
#include "xanatoo/util.hpp"

#include <algorithm>

#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
#include "xanatoo/http_status.hpp"
#include "xanatoo/https.hpp"
#include "xanatoo/mastodon.hpp"
#include "xanatoo/version.hpp"

#include <cstdlib>
#endif

namespace xanatoo {

namespace {

using Kind = FederatedRef::Kind;
using namespace forum;

constexpr std::string_view kActivityPub = "activitypub:";
constexpr std::string_view kThreads = "threads:";
constexpr std::string_view kSearch = "search?q=";
constexpr std::string_view kThreadsWeb = "https://www.threads.com/";

bool username(std::string_view name) {
  return !name.empty() && name.size() <= 30 && name != "." && name != ".." &&
         name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.")
             == name.npos;
}

std::string activitypub_ref(std::string_view url) {
  const auto parsed = parse_http_url(url);
  if (!parsed || !parsed->secure) return {};
  return std::string(kActivityPub) + parsed->authority + parsed->target;
}

std::string link_value(const Json* value) {
  if (!value) return {};
  if (value->type == Json::Type::Array) {
    for (const auto& item : value->items) {
      if (item.type == Json::Type::Array) continue;
      if (auto link = link_value(&item); !link.empty()) return link;
    }
    return {};
  }
  for (const auto key : {"href", "id", "url"}) {
    if (auto link = str(*value, key); parse_http_url(link)) return link;
  }
  const auto link = json_string(value);
  return parse_http_url(link) ? link : std::string{};
}

bool is_collection(const Json& object) {
  const auto type = str(object, "type");
  return type == "OrderedCollection" || type == "OrderedCollectionPage" ||
         type == "Collection" || type == "CollectionPage";
}

bool is_actor(const Json& object) {
  const auto type = str(object, "type");
  return json_get(object, "outbox") || type == "Person" || type == "Group" ||
         type == "Service" || type == "Organization" || type == "Application";
}

void add_web_fallback(Document& doc, NodeId thread, const std::string& url) {
  if (parse_http_url(url))
    add_link(doc, doc.create(NodeKind::Paragraph, thread), "Open in browser",
             "external:" + url);
}

bool append_activity(Document& doc, NodeId thread, const Json& activity,
                     const Json& actor, const std::string& source) {
  const auto type = str(activity, "type");
  const Json* object = &activity;
  if (type == "Create" || type == "Announce") object = json_get(activity, "object");
  if (!object) return false;
  const auto id = link_value(object);
  const auto url = link_value(json_get(*object, "url"));
  const auto href = activitypub_ref(id);
  if (object->type == Json::Type::String && !href.empty()) {
    add_link(doc, doc.create(NodeKind::Paragraph, thread), "Read linked post", href);
    return true;
  }
  const auto content = str(*object, "content");
  const auto title = str(*object, "name");
  const auto summary = str(*object, "summary");
  const auto& attachments = arr(*object, "attachment");
  if (content.empty() && title.empty() && summary.empty() && attachments.empty())
    return false;

  MsgHead head;
  head.author = str(actor, "name");
  if (head.author.empty()) head.author = str(actor, "preferredUsername");
  auto attributed = link_value(json_get(*object, "attributedTo"));
  if (attributed.empty()) attributed = link_value(&actor);
  if (!attributed.empty() && (head.author.empty() || attributed != link_value(&actor))) {
    if (const auto author = parse_http_url(attributed)) head.author = author->host;
  }
  head.author_href = activitypub_ref(attributed);
  head.iso = str(*object, "published");
  head.permalink = href;
  const auto message = add_message(doc, thread, head);
  if (!title.empty())
    add_text(doc, doc.create(NodeKind::Paragraph, message), title, InlineKind::Strong);
  if (!summary.empty()) append_html(doc, message, summary, source);
  append_html(doc, message, content, !url.empty() ? url : (!id.empty() ? id : source));
  for (const auto& attachment : attachments) {
    const auto link = link_value(json_get(attachment, "url"));
    if (!link.empty()) {
      const auto label = str(attachment, "name");
      add_link(doc, doc.create(NodeKind::Caption, message),
               label.empty() ? "Open attachment" : label, link);
    }
  }
  return true;
}

#if defined(XANATOO_HTTPS) && XANATOO_HTTPS

std::optional<Json> read_json(std::string url, std::string_view service,
                             const std::string& headers, bool redirect, std::string* err) {
  const HttpRequestSecurity security{.public_only = true, .require_https = true};
  for (int i = 0; i < 5; ++i) {
    auto response = https_request("GET", url, user_agent(service), headers, {}, err, security);
    if (!response) return std::nullopt;
    if (redirect && response->status >= 300 && response->status < 400) {
      auto next = resolve_http_redirect(url, response->location);
      if (next && !response->location.empty()) {
        url = std::move(*next);
        continue;
      }
    }
    if (response->status != 200) {
      if (err) *err = http_status_error(response->status);
      return std::nullopt;
    }
    auto data = json_parse(response->body);
    if (data && data->type == Json::Type::Object) return data;
    if (err) *err = "Expected a JSON object from " + std::string(service);
    return std::nullopt;
  }
  if (err) *err = "Too many ActivityPub redirects";
  return std::nullopt;
}

std::optional<Json> read_activity(const std::string& url, std::string* err) {
  return read_json(url, "ActivityPub",
      "Accept: application/activity+json, application/ld+json; "
      "profile=\"https://www.w3.org/ns/activitystreams\"\r\n", true, err);
}

std::optional<Document> activitypub_fetch(const FederatedRef& ref, std::string* err) {
  auto object = read_activity(ref.target, err);
  if (!object) return std::nullopt;

  const bool actor = is_actor(*object);
  if (!actor && !is_collection(*object) && !json_get(*object, "type")) {
    if (err) *err = "The server did not return an ActivityPub object.";
    return std::nullopt;
  }
  std::optional<Json> outbox;
  const auto* collection = is_collection(*object) ? &*object : nullptr;
  if (actor) {
    const auto outbox_url = link_value(json_get(*object, "outbox"));
    if (!outbox_url.empty()) outbox = read_activity(outbox_url, nullptr);
    if (outbox) collection = &*outbox;
  }

  std::optional<Json> page;
  if (collection) {
    if (const auto* first = json_get(*collection, "first")) {
      if (is_collection(*first)) collection = first;
      else if (auto url = link_value(first); !url.empty()) {
        page = read_activity(url, nullptr);
        if (page) collection = &*page;
      }
    }
  }
  const Json empty;
  return activitypub_document(*object, collection ? *collection : empty, ref.target);
}

std::optional<Document> threads_fetch(const FederatedRef& ref, std::string* err) {
  const bool profile = ref.kind == Kind::ThreadsProfile;
  const char* token = std::getenv("XANATOO_THREADS_ACCESS_TOKEN");
  std::string api_error;
  if (token && *token && std::string_view(token).find_first_of("\r\n") == std::string_view::npos) {
    const std::string query = profile ? "/profile_posts?username=" : "/keyword_search?search_type=TOP&q=";
    const auto data = read_json("https://graph.threads.net/v1.0" + query + url_encode(ref.target) +
        "&fields=id,username,text,timestamp,permalink,media_url,topic_tag&limit=20",
        "Threads", "Authorization: Bearer " + std::string(token) + "\r\n", false, &api_error);
    if (data) {
      const auto* posts = json_get(*data, "data");
      if (posts && posts->type == Json::Type::Array) return threads_document(ref, *data);
      api_error = "Unexpected Threads API response.";
    }
  }

  if (profile) {
    // A public Mastodon server can show the Threads posts it has received.
    // Threads' original federation handle domain remains threads.net.
    const MastodonRef account{"mastodon.social", ref.target + "@threads.net", {}, {}};
    if (auto doc = mastodon_fetch(account, nullptr)) {
      add_note(*doc, doc->root, "Posts available through mastodon.social.");
      if (std::none_of(doc->nodes.begin(), doc->nodes.end(), [](const Node& node) {
            return node.kind == NodeKind::Message;
          }))
        add_web_fallback(*doc, doc->root, federated_web_url(ref));
      return doc;
    }
  }
  if (err) {
    *err = !api_error.empty() ? "Threads API: " + api_error :
        (profile ? "The federated profile is unavailable. Set XANATOO_THREADS_ACCESS_TOKEN "
                   "with profile discovery access to read through the Threads API." :
                   "Threads search requires XANATOO_THREADS_ACCESS_TOKEN with keyword search access.");
  }
  return std::nullopt;
}

#endif

}  // namespace

std::optional<FederatedRef> parse_federated_ref(std::string_view address) {
  trim_ascii(address);
  if (starts_with_ci(address, kActivityPub)) {
    const auto url = "https://" + std::string(address.substr(kActivityPub.size()));
    if (address.find('#') == address.npos && parse_http_url(url))
      return FederatedRef{Kind::ActivityPub, url};
    return std::nullopt;
  }
  if (!starts_with_ci(address, kThreads)) return std::nullopt;
  address.remove_prefix(kThreads.size());
  if (starts_with(address, "@") && username(address.substr(1)))
    return FederatedRef{Kind::ThreadsProfile, std::string(address.substr(1))};
  if (starts_with(address, kSearch) && address.find_first_of("&#") == address.npos) {
    auto query = percent_decode(address.substr(kSearch.size()));
    if (!query.empty() && query.size() <= 256 && is_valid_utf8(query) &&
        std::none_of(query.begin(), query.end(), [](unsigned char ch) {
          return ch < 32 || ch == 127;
        }))
      return FederatedRef{Kind::ThreadsSearch, std::move(query)};
  }
  return std::nullopt;
}

std::string federated_web_url(const FederatedRef& ref) {
  if (ref.kind == Kind::ActivityPub) return ref.target;
  return std::string(kThreadsWeb) + (ref.kind == Kind::ThreadsProfile
      ? "@" + ref.target : std::string(kSearch) + url_encode(ref.target));
}

Document activitypub_document(const Json& object, const Json& page, const std::string& source) {
  Document doc;
  std::string title = str(object, "name");
  if (title.empty()) title = str(object, "preferredUsername");
  if (title.empty()) title = "ActivityPub";
  const auto thread = start_document(doc, title, "activitypub");
  const bool actor = is_actor(object);
  const Json empty;
  if (actor) append_html(doc, thread, str(object, "summary"), source);
  bool any = false;
  if (actor || is_collection(object)) {
    const auto& ordered = arr(page, "orderedItems");
    const auto& items = ordered.empty() ? arr(page, "items") : ordered;
    for (size_t i = 0; i < items.size() && i < 40; ++i)
      any = append_activity(doc, thread, items[i], actor ? object : empty, source) || any;
    if (const auto next = activitypub_ref(link_value(json_get(page, "next"))); !next.empty())
      add_link(doc, doc.create(NodeKind::Paragraph, thread), "Older posts", next);
  } else {
    any = append_activity(doc, thread, object, {}, source);
  }
  if (!any) {
    add_note(doc, thread, "No readable public posts were returned.");
    const auto web = link_value(json_get(object, "url"));
    add_web_fallback(doc, thread, web.empty() ? source : web);
  }
  return doc;
}

Document threads_document(const FederatedRef& ref, const Json& response) {
  Document doc;
  const auto thread = start_document(doc, ref.kind == Kind::ThreadsProfile
      ? "@" + ref.target + " on Threads" : "Threads search for " + ref.target, "threads");
  const auto& posts = arr(response, "data");
  if (posts.empty()) {
    add_note(doc, thread, "No posts returned by the Threads API.");
    add_web_fallback(doc, thread, federated_web_url(ref));
  }
  for (const auto& post : posts) {
    MsgHead head;
    head.label = str(post, "id");
    head.author = str(post, "username");
    if (username(head.author)) head.author_href = "threads:@" + head.author;
    head.iso = str(post, "timestamp");
    head.permalink = link_value(json_get(post, "permalink"));
    const auto message = add_message(doc, thread, head);
    append_plain(doc, message, str(post, "text"));
    const auto topic = str(post, "topic_tag");
    if (!topic.empty())
      add_link(doc, doc.create(NodeKind::Caption, message), topic,
               "threads:search?q=" + url_encode(topic));
    const auto media = link_value(json_get(post, "media_url"));
    if (!media.empty()) add_link(doc, doc.create(NodeKind::Caption, message), "Open media", media);
  }
  return doc;
}

#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
std::optional<Document> federated_fetch(const FederatedRef& ref, std::string* err) {
  return ref.kind == Kind::ActivityPub ? activitypub_fetch(ref, err) : threads_fetch(ref, err);
}
#endif

}  // namespace xanatoo
