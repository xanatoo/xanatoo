// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

// Background page fetches: remote documents are fetched and parsed on a
// detached worker thread; the frame loop picks up finished jobs.

#include "xanatoo/icalendar.hpp"
#include "xanatoo/forge.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <iostream>
#include <string_view>
#include <thread>
#include <ctime>
#include <utility>

#include "xanatoo/app.hpp"
#include "xanatoo/snapshot.hpp"
#include "xanatoo/subscriptions.hpp"
#include "xanatoo/fixed_layout.hpp"
#include "xanatoo/ebooks.hpp"
#include "xanatoo/feed.hpp"
#include "xanatoo/gemini.hpp"
#include "xanatoo/download.hpp"
#include "xanatoo/gopher.hpp"
#include "xanatoo/spartan.hpp"
#include "xanatoo/nex.hpp"
#include "xanatoo/finger.hpp"
#include "xanatoo/hackernews.hpp"
#include "xanatoo/html_page.hpp"
#include "xanatoo/http_url.hpp"
#include "xanatoo/https.hpp"
#include "xanatoo/sitemap.hpp"
#include "xanatoo/wayback.hpp"
#include "xanatoo/bot_wall.hpp"
#include "xanatoo/wikipedia.hpp"
#include "xanatoo/lemmy.hpp"
#include "xanatoo/forums.hpp"
#include "xanatoo/nntp.hpp"
#include "xanatoo/matrix.hpp"
#include "xanatoo/video_sites.hpp"
#include "xanatoo/archive.hpp"
#include "xanatoo/jats.hpp"
#include "xanatoo/pmc.hpp"
#include "xanatoo/mega.hpp"
#include "xanatoo/audio.hpp"
#include "xanatoo/youtube.hpp"
#include "xanatoo/mastodon.hpp"
#include "xanatoo/federated.hpp"
#include "xanatoo/native.hpp"
#include "xanatoo/nostr.hpp"
#include "xanatoo/parse.hpp"
#include "xanatoo/reddit.hpp"
#include "xanatoo/search_results.hpp"
#include "xanatoo/text_escape.hpp"
#include "xanatoo/theme.hpp"
#include "xanatoo/util.hpp"
#include "xanatoo/version.hpp"
#include "xanatoo/url_cache.hpp"

namespace xanatoo::app {

void trim_page_cache(std::vector<CachedPage>& pages);

constexpr size_t kPageCacheMax = 16;
constexpr size_t kHeldPageCacheMax = 64;
constexpr Uint32 kPageCacheTtl = 5 * 60 * 1000;

namespace {

// The page of an address that turned out to be sound or video (in place of
// the startup "Loading…" stand-in).
xanatoo::Document media_page(App& app, const std::string& url) {
  const std::string title = app.audio.url == url && !app.audio.title.empty()
                                ? app.audio.title
                                : xanatoo::audio_name_of(url);
  return xanatoo::parse_document("# " + xanatoo::markdown_escape_inline(title) +
                                     "\n\nPlays in the Media panel.\n\n`" + url + "`\n",
                                 {});
}

// A small-net answer that is a picture (by its bytes, whatever the MIME type
// or item type says) goes into the remote image cache, so the page is that
// image like an http one. False: not a picture, show it otherwise.
[[maybe_unused]] bool show_fetched_image(const std::string& url,
                                         std::string_view body,
                                         FetchShared& out) {
  if (!xanatoo::looks_like_image(body)) return false;
  if (xanatoo::store_remote_image(url, body)) {
    out.doc = xanatoo::image_url_document(url);
  } else {
    out.error = "cannot cache image " + url;
  }
  out.raw_source.reset();
  return true;
}

#if defined(XANATOO_GEMINI) && XANATOO_GEMINI
void fetch_gemini(const std::string& url, FetchShared& out) {
  out.service = "Gemini";
  xanatoo::GeminiCertificateChange changed;
  xanatoo::GeminiPeer peer;
  auto resp = xanatoo::gemini_fetch(url, &out.error, &changed, &peer);
  if (!changed.host.empty()) out.gemini_change = std::move(changed);
  if (!peer.host.empty()) out.gemini_peer = std::move(peer);
  if (!resp) return;
  out.final_url = resp->final_url;
  out.identity_name = resp->identity_name;
  if (resp->status >= 60 && resp->status <= 62) {
    out.identity_status = resp->status;
    out.identity_meta = resp->meta;
    out.error = "status " + std::to_string(resp->status) + " " + resp->meta;
    return;
  }
  if (resp->status == 10 || resp->status == 11) {
    out.input_status = resp->status;
    out.input_meta = resp->meta;
    out.error = "input requested: " + resp->meta;
    return;
  }
  if (resp->status < 20 || resp->status >= 30) {
    out.error = "status " + std::to_string(resp->status) + " " + resp->meta;
    return;
  }
  out.raw_source = resp->body;
  std::string mime = resp->meta;
  for (char& c : mime)
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  // Drop parameters: "text/gemini; charset=utf-8"
  if (size_t semi = mime.find(';'); semi != std::string::npos) mime.resize(semi);
  while (!mime.empty() && mime.back() == ' ') mime.pop_back();
  if (mime.find("text/markdown") != std::string::npos ||
      mime.find("text/x-markdown") != std::string::npos) {
    out.doc = xanatoo::parse_document(resp->body, "remote.md");
  } else if (mime.empty() || mime.find("text/gemini") != std::string::npos ||
             mime.find("text/plain") != std::string::npos) {
    out.doc = xanatoo::parse_gemtext(resp->body);
  } else if (show_fetched_image(resp->final_url, resp->body, out)) {
  } else {
    // Binary or unknown — show a short notice instead of mojibake.
    out.doc = xanatoo::parse_gemtext(
        "# Unsupported media\n\nGemini returned MIME type `" + resp->meta +
        "` (" + std::to_string(resp->body.size()) +
        " bytes). Only text/gemini, text/plain, and text/markdown are "
        "rendered in-pane.\n");
  }
}
#endif

#if defined(XANATOO_GOPHER) && XANATOO_GOPHER
// File name for a saved Gopher binary item: the last selector segment, with
// a leading item-type letter dropped.
std::string gopher_download_name(const std::string& url) {
  std::string name = xanatoo::download_filename(url, {});
  if (!name.empty() && name != "download") return name;
  size_t slash = url.rfind('/');
  name = (slash == std::string::npos) ? "gopher-item" : url.substr(slash + 1);
  if (name.empty() || name.size() < 2) name = "gopher-item";
  if (name.size() > 1 &&
      (name[0] == '9' || name[0] == 'g' || name[0] == 'I' ||
       name[0] == 's' || name[0] == 'd'))
    name = name.substr(1);
  if (name.empty()) name = "gopher-item";
  return name;
}

void fetch_gopher(const std::string& url, FetchShared& out) {
  out.service = "Gopher";
  const auto parsed = xanatoo::parse_gopher_url(url);
  const bool binary = parsed && xanatoo::gopher_type_is_binary(parsed->type);
  const std::string item_url = parsed ? parsed->canonical : url;
  auto& dl = out.download;
  if (binary && dl) {
    dl->url = item_url;
    dl->name = gopher_download_name(item_url);
  }
  // Download: stream straight into the file, with progress and cancel.
  // Navigate / Tab: the first bytes tell an image (shown) from any other
  // binary, which is offered at once instead of read in full twice.
  const bool saving = binary && out.force_download && dl;
  xanatoo::DownloadFile file;
  bool file_open = false;
  bool offer = false;
  std::string head;
  constexpr size_t kSniff = 512;  // looks_like_image reads up to 512
  xanatoo::GopherReadHooks hooks;
  hooks.stream_binary = saving;
  hooks.chunk = [&](std::string_view bytes) {
    // Stop / Esc is checked by gopher_fetch itself (transfer_cancelled).
    if (dl && dl->cancel.load(std::memory_order_relaxed)) {
      out.error = "download cancelled";
      return xanatoo::GopherRead::Cancel;
    }
    if (!binary) return xanatoo::GopherRead::More;
    if (saving) {
      if (!file_open) {
        if (!file.begin(dl->name, &out.error, dl->dest_dir))
          return xanatoo::GopherRead::Cancel;
        file_open = true;
        dl->phase.store(xanatoo::DownloadPhase::Active,
                        std::memory_order_release);
      }
      if (!file.append(bytes, &out.error)) return xanatoo::GopherRead::Cancel;
      dl->received.fetch_add(bytes.size(), std::memory_order_relaxed);
      return xanatoo::GopherRead::More;
    }
    if (head.size() >= kSniff) return xanatoo::GopherRead::More;
    head.append(bytes.substr(0, kSniff - head.size()));
    if (head.size() < kSniff || xanatoo::looks_like_image(head))
      return xanatoo::GopherRead::More;
    offer = true;
    return xanatoo::GopherRead::Enough;
  };
  auto resp = xanatoo::gopher_fetch(url, &out.error, &hooks);
  if (!resp) {
    if (saving) {
      if (out.error.empty()) out.error = "gopher download failed";
      dl->error = out.error;
      dl->phase.store(dl->cancel.load(std::memory_order_relaxed)
                          ? xanatoo::DownloadPhase::Cancelled
                          : xanatoo::DownloadPhase::Failed,
                      std::memory_order_release);
    }
    return;
  }
  out.final_url = resp->final_url;
  if (resp->needs_input) {
    out.input_status = 10;
    out.input_meta = resp->input_prompt.empty() ? "Gopher search"
                                                : resp->input_prompt;
    return;
  }
  // Image items (I / g, or any binary that is a picture) open in the image
  // viewer; an explicit download still saves them.
  if (resp->is_binary && !out.force_download && !offer &&
      show_fetched_image(resp->final_url, resp->body, out))
    return;
  if (resp->is_binary) {
    if (!dl) dl = std::make_shared<xanatoo::DownloadProgress>();
    dl->url = resp->final_url;
    dl->mime = resp->mime_hint;
    if (dl->name.empty()) dl->name = gopher_download_name(resp->final_url);
    if (!out.force_download) {
      // Navigate/Tab: offer, do not save until the user confirms.
      dl->offered.store(true, std::memory_order_release);
      return;
    }
    std::string err;
    const bool ok =
        (file_open || file.begin(dl->name, &err, dl->dest_dir)) &&
        (saving || file.append(resp->body, &err)) && file.finish(&err);
    if (!ok) {
      dl->error = err.empty() ? "gopher binary save failed" : err;
      dl->phase.store(xanatoo::DownloadPhase::Failed);
      out.error = dl->error;
      return;
    }
    const uint64_t size =
        saving ? dl->received.load() : static_cast<uint64_t>(resp->body.size());
    dl->path = file.path();
    dl->final_name = file.filename();
    dl->received.store(size);
    dl->total.store(static_cast<int64_t>(size));
    dl->phase.store(xanatoo::DownloadPhase::Complete);
    out.raw_source.reset();
    return;
  }
  out.raw_source = resp->body;
  if (resp->is_menu || resp->mime_hint.find("gopher-menu") != std::string::npos) {
    out.doc = xanatoo::parse_document(resp->body, "remote.md");
  } else if (resp->mime_hint.find("html") != std::string::npos) {
    out.doc = xanatoo::parse_document(resp->body, "remote.html");
  } else {
    out.doc = xanatoo::parse_document(resp->body, "remote.txt");
  }
}
#endif

#if defined(XANATOO_MEGA) && XANATOO_MEGA
// MEGA: folder and file pages, or (…?download) the decrypted file. Like a
// git: file, a download is first offered and streams after confirmation.
static void fetch_mega(const std::string& url, FetchShared& out,
                       bool allow_download) {
  out.service = "MEGA";
  const auto ref = xanatoo::parse_mega_ref(url);
  if (!ref || !ref->download) {
    out.doc = xanatoo::mega_fetch(url, &out.error);
    return;
  }
  auto& dl = out.download;
  if (!allow_download || !dl) {
    out.error = "Open the MEGA file as a download.";
    return;
  }
  auto info = xanatoo::mega_file_info(*ref, &out.error);
  if (!info) return;
  dl->url = url;
  dl->name = info->name.empty() ? ref->handle : info->name;
  dl->total.store(info->size, std::memory_order_relaxed);
  if (!out.force_download) {
    dl->offered.store(true, std::memory_order_release);
    return;
  }
  xanatoo::DownloadFile file;
  std::string err;
  bool ok = file.begin(dl->name, &err, dl->dest_dir);
  if (ok) {
    dl->phase.store(xanatoo::DownloadPhase::Active, std::memory_order_release);
    ok = xanatoo::mega_download(*info, [&](std::string_view bytes) {
      if (dl->cancel.load(std::memory_order_relaxed)) {
        err = "download cancelled";
        return false;
      }
      if (!file.append(bytes, &err)) return false;
      dl->received.fetch_add(bytes.size(), std::memory_order_relaxed);
      return true;
    }, &err) && file.finish(&err);
  }
  if (!ok) {
    file.abort();
    dl->error = err.empty() ? "MEGA download failed" : err;
    out.error = dl->error;
    dl->phase.store(dl->cancel.load(std::memory_order_relaxed)
                        ? xanatoo::DownloadPhase::Cancelled
                        : xanatoo::DownloadPhase::Failed,
                    std::memory_order_release);
    return;
  }
  dl->path = file.path();
  dl->final_name = file.filename();
  dl->total.store(static_cast<int64_t>(dl->received.load()));
  dl->phase.store(xanatoo::DownloadPhase::Complete, std::memory_order_release);
}
#endif

#if defined(XANATOO_SPARTAN) && XANATOO_SPARTAN
// Turn Spartan "=:" prompt lines into gemtext links ending with '?' so the
// existing input flow (URL bar) can collect the query / upload data.
static std::string spartan_rewrite_prompts(std::string_view body,
                                           std::string_view final_url) {
  std::string out;
  out.reserve(body.size() + 64);
  size_t pos = 0;
  auto base = xanatoo::parse_spartan_url(final_url);
  while (pos < body.size()) {
    size_t eol = body.find('\n', pos);
    std::string_view line =
        (eol == std::string_view::npos) ? body.substr(pos)
                                        : body.substr(pos, eol - pos);
    pos = (eol == std::string_view::npos) ? body.size() : eol + 1;
    bool cr = !line.empty() && line.back() == '\r';
    if (cr) line.remove_suffix(1);
    if (line.size() >= 2 && line[0] == '=' && line[1] == ':') {
      std::string_view rest = line.substr(2);
      while (!rest.empty() && rest.front() == ' ') rest.remove_prefix(1);
      size_t sp = rest.find(' ');
      std::string_view path =
          (sp == std::string_view::npos) ? rest : rest.substr(0, sp);
      std::string_view label =
          (sp == std::string_view::npos) ? std::string_view{"Input"}
                                         : rest.substr(sp + 1);
      while (!label.empty() && label.front() == ' ') label.remove_prefix(1);
      std::string href;
      if (base && !path.empty() && path.front() == '/') {
        href = "spartan://" + base->host;
        if (base->port != 300) href += ":" + std::to_string(base->port);
        href += std::string(path) + "?";
      } else if (base) {
        href = std::string(final_url);
        if (href.back() != '?') href.push_back('?');
      } else {
        href = std::string(path) + "?";
      }
      out += "=> ";
      out += href;
      out += ' ';
      out += label.empty() ? "Input" : std::string(label);
      out += '\n';
    } else {
      out.append(line.begin(), line.end());
      out += '\n';
    }
  }
  return out;
}

void fetch_spartan(const std::string& url, FetchShared& out) {
  out.service = "Spartan";
  // A "=:" prompt link ("path?", see spartan_rewrite_prompts): ask for the
  // input first, like a Gemini status 10; the URL bar appends the query.
  if (auto u = xanatoo::parse_spartan_url(url); u && u->prompt) {
    out.final_url = u->canonical;
    out.input_status = 10;
    out.input_meta = "Spartan input";
    return;
  }
  auto resp = xanatoo::spartan_fetch(url, &out.error);
  if (!resp) return;
  out.final_url = resp->final_url;
  if (resp->status != 2) {
    out.error = "status " + std::to_string(resp->status) + " " + resp->meta;
    return;
  }
  std::string body = spartan_rewrite_prompts(resp->body, resp->final_url);
  out.raw_source = body;
  std::string mime = resp->meta;
  for (char& c : mime)
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  if (size_t semi = mime.find(';'); semi != std::string::npos) mime.resize(semi);
  while (!mime.empty() && mime.back() == ' ') mime.pop_back();
  if (mime.find("text/markdown") != std::string::npos) {
    out.doc = xanatoo::parse_document(body, "remote.md");
  } else if (mime.empty() || mime.find("text/gemini") != std::string::npos) {
    out.doc = xanatoo::parse_gemtext(body);
  } else if (mime.find("text/plain") != std::string::npos) {
    out.doc = xanatoo::parse_document(resp->body, "remote.txt");
  } else if (show_fetched_image(resp->final_url, resp->body, out)) {
  } else {
    out.doc = xanatoo::parse_gemtext(
        "# Unsupported media\n\nSpartan returned MIME type `" + resp->meta +
        "` (" + std::to_string(resp->body.size()) + " bytes).\n");
  }
}
#endif

#if defined(XANATOO_NEX) && XANATOO_NEX
void fetch_nex(const std::string& url, FetchShared& out) {
  out.service = "Nex";
  auto resp = xanatoo::nex_fetch(url, &out.error);
  if (!resp) return;
  out.final_url = resp->final_url;
  // Nex sends no MIME type: a picture is known by its bytes.
  if (!resp->is_directory && show_fetched_image(resp->final_url, resp->body, out))
    return;
  out.raw_source = resp->body;
  if (resp->is_directory) {
    out.doc = xanatoo::parse_document(resp->body, "remote.md");
  } else {
    out.doc = xanatoo::parse_document(resp->body, "remote.txt");
  }
}
#endif

#if defined(XANATOO_FINGER) && XANATOO_FINGER
void fetch_finger(const std::string& url, FetchShared& out) {
  out.service = "Finger";
  auto resp = xanatoo::finger_fetch(url, &out.error);
  if (!resp) return;
  out.final_url = resp->final_url;
  out.raw_source = resp->body;
  out.doc = xanatoo::parse_document(resp->body, "remote.md");
}
#endif


// Worker thread body: everything here must stay off App.
#if defined(XANATOO_WEB) && XANATOO_WEB
void note_response(FetchShared& out, const xanatoo::HttpStreamHeaders& h) {
  out.observed.status = h.status;
  out.observed.content_type = h.content_type;
  out.observed.etag = h.etag;
  out.observed.last_modified = h.last_modified;
}
#endif

// What changed since `before` (the page's newest snapshot ahead of this
// fetch, if any): new collection items and the times for the status line.
void note_changes(xanatoo::PageObservation& o, const xanatoo::Document& doc,
                  const std::vector<xanatoo::SnapshotInfo>& before) {
  if (before.empty() || o.snapshot.empty()) return;
  const xanatoo::SnapshotInfo& prev = before.front();
  o.prev_seen = prev.last_seen;
  if (prev.id == o.snapshot) {
    o.same_since = prev.first_seen;
    return;
  }
  o.same_since = o.time;
  if (auto old = xanatoo::snapshot_load(prev.id))
    o.fresh_items = xanatoo::fresh_items(old->doc, doc);
}

// Worker side, once per fetch: what the page was (docs/HISTORY.md "D"),
// hashed here rather than on the main thread, then hand over.
void finish_fetch(FetchShared& out) {
  if (out.doc && !out.subscription_check) {
    xanatoo::PageObservation& o = out.observed;
    o.url = out.final_url;
    o.time = xanatoo::now_epoch_ms();
    if (out.http_status) o.status = out.http_status;
    if (out.raw_source) {
      o.raw_hash = "sha256:" + xanatoo::sha256_hex(*out.raw_source);
      o.size = static_cast<int64_t>(out.raw_source->size());
    }
    o.text_hash = xanatoo::document_text_hash(*out.doc);
    // Keep the page as shown (snapshot.hpp, docs/HISTORY.md "E"): remote
    // pages that answered with content, not error bodies, not one shown
    // from a local file (pages of a PDF), not one that is a snapshot.
    const bool http_ok = out.http_status == 0 || out.http_status == 200;
    if (out.keep_snapshot && !out.sent_http_cookies && out.snapshot_time == 0 && http_ok &&
        out.error.empty() && out.content_path.empty() &&
        is_in_app_remote_url(out.final_url) &&
        !xanatoo::is_snapshot_ref(out.final_url)) {
      // The copy shown last time, before this one updates its sighting.
      const auto before = xanatoo::snapshots_of(out.final_url, 1);
      o.snapshot = xanatoo::snapshot_store(
          out.final_url, *out.doc,
          out.raw_source ? &*out.raw_source : nullptr, o.content_type,
          out.service ? out.service : "");
      note_changes(o, *out.doc, before);
    }
  }
  out.done.store(true, std::memory_order_release);
}

// Show snapshot `id` of `url` (live address) instead of loading it; false
// when it is gone (evicted, never stored), and the page loads live.
bool load_snapshot(const std::string& id, const std::string& url,
                   FetchShared& out) {
  auto snap = xanatoo::snapshot_load(id);
  if (!snap) return false;
  // A snap: ref names its page; any other address in it (a picture the
  // page showed) is not this snapshot.
  if (!url.empty() && snap->info.url != url) return false;
  out.service = "Snapshot";
  out.final_url = snap->info.url;
  out.doc = std::move(snap->doc);
  out.raw_source = std::move(snap->raw);
  out.snapshot_time = snap->info.first_seen;
  out.observed.content_type = snap->info.content_type;
  out.observed.snapshot = snap->info.id;
  return true;
}

void fetch_page(std::string url, std::shared_ptr<FetchShared> out,
                bool allow_download, std::string search_address = {},
                bool follow_marginalia_wait = false) {
  // Page snapshots: an immutable snap: address, or Back / Forward /
  // History asking for the page as it was seen. Gone: the live page.
  if (auto ref = xanatoo::parse_snapshot_ref(url)) {
    if (load_snapshot(ref->id, ref->url, *out)) {
      finish_fetch(*out);
      return;
    }
    out->snapshot_missing = true;
    url = ref->url;
  } else if (!out->open_snapshot.empty()) {
    const std::string id = std::exchange(out->open_snapshot, {});
    if (load_snapshot(id, {}, *out)) {
      // The address stays the one asked for (Back restores its position).
      out->final_url = url;
      finish_fetch(*out);
      return;
    }
    out->snapshot_missing = true;
  }
  out->final_url = search_address.empty() ? url : search_address;
  // Local PDF / DjVu / comic: thumtoo sizes every page on this worker.
  if (xanatoo::is_fixed_layout_path(url)) {
    out->service = "Pages";
    if (auto src = xanatoo::read_fixed_layout(url, &out->error))
      out->doc = xanatoo::fixed_layout_document(*src);
    finish_fetch(*out);
    return;
  }
  // A search is its expanded URL, fetched like any page; the address stays.
  if (xanatoo::is_search_ref(url)) {
    const std::string shown = url;
    const auto plan = xanatoo::search_plan(url, xanatoo::load_engines());
    if (!plan) {
      out->error = "Unknown search engine: " + shown;
      finish_fetch(*out);
      return;
    }
    if (xanatoo::is_json_search_kind(plan->kind)) {
#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
      out->service = "Search";
      out->doc = xanatoo::search_fetch(*plan, &out->error);
#endif
      if (!out->doc && out->error.empty()) out->error = "no client for " + shown;
      finish_fetch(*out);
      return;
    }
    const auto ref = xanatoo::parse_search_ref(url);
    fetch_page(xanatoo::search_target(url, xanatoo::load_engines()), out,
               allow_download, shown, ref && ref->engine == "marginalia");
    return;
  }
  if (xanatoo::is_media_ref(url)) {
    const auto plan = xanatoo::media_plan(url);
    if (!plan) {
      out->error = "Invalid media record: " + url;
    } else {
#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
      out->service = "Media";
      out->doc = xanatoo::media_fetch(*plan, &out->error);
#else
      out->error = "Media records require HTTPS support";
#endif
    }
    finish_fetch(*out);
    return;
  }
  // Feeds first: /.rss, /feeds/… and /rss on Reddit / Lemmy / HN are feeds.
  if (xanatoo::is_webcal_url(url)) {
#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
    out->service = "Calendar";
    out->doc = xanatoo::calendar_fetch(url, &out->error);
#endif
  } else if (xanatoo::is_feed_url(url)) {
#if defined(XANATOO_FEEDS) && XANATOO_FEEDS
    out->service = "Feed";
    out->doc = xanatoo::feed_fetch(url, &out->error);
#endif
  } else if (xanatoo::is_gemini_url(url)) {
#if defined(XANATOO_GEMINI) && XANATOO_GEMINI
    fetch_gemini(url, *out);
#endif
  } else if (xanatoo::is_gopher_url(url)) {
#if defined(XANATOO_GOPHER) && XANATOO_GOPHER
    fetch_gopher(url, *out);
#endif
  } else if (xanatoo::is_spartan_url(url)) {
#if defined(XANATOO_SPARTAN) && XANATOO_SPARTAN
    fetch_spartan(url, *out);
#endif
  } else if (xanatoo::is_nex_url(url)) {
#if defined(XANATOO_NEX) && XANATOO_NEX
    fetch_nex(url, *out);
#endif
  } else if (xanatoo::is_finger_url(url)) {
#if defined(XANATOO_FINGER) && XANATOO_FINGER
    fetch_finger(url, *out);
#endif
  } else if (xanatoo::is_nntp_url(url)) {
#if defined(XANATOO_NNTP) && XANATOO_NNTP
    out->service = "Usenet";
    out->doc = xanatoo::nntp_fetch(url, &out->error);
#endif
  } else if (xanatoo::is_nostr_ref(url)) {
#if defined(XANATOO_NOSTR) && XANATOO_NOSTR
    out->service = "Nostr";
    if (xanatoo::is_nostr_messages_ref(url) && !out->nostr_secret.empty()) {
      out->doc = xanatoo::nostr_fetch_messages(out->nostr_secret, &out->error);
      xanatoo::nostr_wipe(out->nostr_secret);
    } else {
      out->doc = xanatoo::nostr_fetch_thread(url, &out->error);
    }
#endif
  } else if (xanatoo::is_reddit_ref(url)) {
#if defined(XANATOO_REDDIT) && XANATOO_REDDIT
    out->service = "Reddit";
    out->doc = xanatoo::reddit_fetch(xanatoo::web_url_for(url), &out->error);
    if (out->doc) xanatoo::native_rewrite_links(*out->doc, url);
#endif
  } else if (xanatoo::is_lemmy_ref(url)) {
#if defined(XANATOO_LEMMY) && XANATOO_LEMMY
    out->service = "Lemmy";
    out->doc = xanatoo::lemmy_fetch(xanatoo::web_url_for(url), &out->error);
    if (out->doc) xanatoo::native_rewrite_links(*out->doc, url);
#endif
  } else if (auto r = xanatoo::parse_mastodon_ref(url)) {
#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
    out->service = "Mastodon";
    out->doc = xanatoo::mastodon_fetch(*r, &out->error);
#endif
  } else if (auto r = xanatoo::parse_federated_ref(url)) {
#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
    out->service = r->kind == xanatoo::FederatedRef::Kind::ActivityPub ? "ActivityPub" : "Threads";
    out->doc = xanatoo::federated_fetch(*r, &out->error);
#endif
  } else if (xanatoo::is_matrix_ref(url)) {
#if defined(XANATOO_MATRIX) && XANATOO_MATRIX
    out->service = "Matrix";
    out->doc = xanatoo::matrix_fetch(url, &out->error);
#endif
  } else if (xanatoo::is_youtube_ref(url)) {
#if defined(XANATOO_YOUTUBE) && XANATOO_YOUTUBE
    out->service = "YouTube";
    out->doc = xanatoo::youtube_fetch(url, &out->error);
#endif
  } else if (xanatoo::is_git_ref(url) || xanatoo::is_forge_ref(url)) {
#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
    const auto ref = xanatoo::parse_forge_ref(url);
    std::optional<xanatoo::GitFile> file;
    if (xanatoo::is_git_ref(url)) {
      out->service = "Git";
      file = xanatoo::parse_git_ref(url);
      if (!file) out->error = "Invalid Git file address. See Repositories in the Services directory.";
    } else if (ref) {
      out->service = ref->github ? "GitHub" : "GitLab";
      if (ref->view == xanatoo::ForgeView::Raw)
        file = xanatoo::GitFile{xanatoo::forge_raw_url(*ref), xanatoo::forge_filename(*ref)};
      else
        out->doc = xanatoo::forge_fetch(*ref, &out->error);
    } else {
      out->error = "Invalid repository address";
    }
    if (file) {
      if (!allow_download || !out->download) {
        out->error = "Open the raw file as a download.";
      } else if (out->force_download) {
        xanatoo::web_fetch(file->url, &out->error, nullptr, nullptr, nullptr,
                          out->download.get(), nullptr, true, nullptr, file->filename,
                          file->request_headers);
      } else {
        out->download->name = file->filename;
        out->download->offered.store(true, std::memory_order_release);
      }
    }
#endif
  } else if (xanatoo::is_mega_ref(url)) {
#if defined(XANATOO_MEGA) && XANATOO_MEGA
    fetch_mega(url, *out, allow_download);
#endif
  } else if (xanatoo::is_ia_ref(url)) {
#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
    out->service = "Internet Archive";
    out->doc = xanatoo::ia_fetch(url, &out->error);
#endif
  } else if (xanatoo::is_video_site_ref(url)) {
#if defined(XANATOO_VIDEO) && XANATOO_VIDEO
    out->service = xanatoo::video_site_name(xanatoo::parse_video_site_ref(url)->site);
    out->doc = xanatoo::video_site_fetch(url, &out->error);
#endif
  } else if (auto forum = xanatoo::parse_forum_ref(url)) {
#if defined(XANATOO_FORUMS) && XANATOO_FORUMS
    out->service = xanatoo::forum_site_name(forum->site);
    out->doc = xanatoo::forum_fetch(url, &out->error);
#else
    (void)forum;
#endif
  } else if (xanatoo::is_hn_ref(url)) {
#if defined(XANATOO_HN) && XANATOO_HN
    out->service = "Hacker News";
    out->doc = xanatoo::hn_fetch(xanatoo::web_url_for(url), &out->error);
    if (out->doc) xanatoo::native_rewrite_links(*out->doc, url);
#endif
  } else if (xanatoo::is_ebook_url(url)) {
#if defined(XANATOO_EBOOKS) && XANATOO_EBOOKS
    out->service = "Ebooks";
    // The book keeps its URL as address; it is read from the imported
    // Markdown, so images resolve there (DocBuffer::content_path).
    out->doc = xanatoo::ebook_fetch(url, &out->error, &out->content_path);
#endif
  } else if (xanatoo::is_sitemap_ref(url)) {
#if defined(XANATOO_WEB) && XANATOO_WEB
    out->service = "Site map";
    out->doc = xanatoo::sitemap_fetch(url, &out->error);
#endif
  } else if (xanatoo::is_wikipedia_ref(url)) {
#if defined(XANATOO_WIKIPEDIA) && XANATOO_WIKIPEDIA
    out->service = "Wikipedia";
    out->doc = xanatoo::wikipedia_fetch(url, &out->error, &out->final_url);
#endif
  } else if (auto pmc = xanatoo::parse_pmc_ref(url)) {
#if defined(XANATOO_WEB) && XANATOO_WEB
    // The Open Access bucket's copy (its figures lie next to it), else
    // Europe PMC's full text without figures. The address stays the ref.
    out->service = "PubMed Central";
    std::string body, ignored;
    bool in_pmc = true;
    if (pmc->id.empty()) {
      // pmc:pmid: / pmc:doi: → the PMCID (then shown as pmc:PMC…). Not in
      // PMC: a note with the PubMed / DOI page (PubMed walls off non-browsers).
      (void)xanatoo::web_fetch(xanatoo::pmc_idconv_url(*pmc), &ignored, nullptr,
                               nullptr, &body);
      pmc->id = xanatoo::pmc_idconv_pmcid(body);
      in_pmc = !pmc->id.empty();
      if (!in_pmc && body.find("\"records\"") == std::string::npos) {
        out->error = "NCBI's ID converter did not answer" +
                     (ignored.empty() ? std::string{} : " (" + ignored + ")");
      } else if (!in_pmc) {
        const std::string page = xanatoo::percent_encode_path(xanatoo::pmc_web_url(*pmc));
        const std::string what = pmc->pmid.empty() ? "DOI " + pmc->doi : "PMID " + pmc->pmid;
        std::string md = "# " + xanatoo::search_md_escape(what) +
                         " is not in PubMed Central\n\nThere is no free full text "
                         "to read here.\n\n- [Open in browser](" +
                         std::string(xanatoo::kExternalPrefix) + page + ")\n";
        if (!pmc->doi.empty()) md += "- [Follow the DOI](" + page + ")\n";
        out->doc = xanatoo::parse_document(md, "pmc.md");
      } else {
        out->final_url = xanatoo::pmc_ref_string(*pmc);
      }
    }
    if (in_pmc) {
    int version = pmc->version;
    if (!version) {
      // The bare listing reads as an empty page; only its source matters.
      (void)xanatoo::web_fetch(xanatoo::pmc_versions_url(*pmc), &ignored, nullptr,
                               nullptr, &body);
      version = xanatoo::pmc_latest_version(body);
    }
    std::vector<std::string> sources;
    if (version) sources.push_back(xanatoo::pmc_xml_url(pmc->id, version));
    if (!pmc->version) sources.push_back(xanatoo::europepmc_xml_url(pmc->id));
    for (const std::string& src : sources) {
      body.clear();
      out->error.clear();
      out->doc = xanatoo::web_fetch(src, &out->error, nullptr, &out->http_status, &body);
      if (out->doc && xanatoo::looks_like_jats(body)) {
        out->raw_source = std::move(body);
        break;
      }
      out->doc.reset();
    }
    if (!out->doc && !version)
      out->error = pmc->id + " is not in the PMC Open Access set" +
                   (out->error.empty() ? std::string{} : " (" + out->error + ")");
    }
#endif
  } else if (xanatoo::is_wayback_ref(url)) {
#if defined(XANATOO_WEB) && XANATOO_WEB
    out->service = "Wayback Machine";
    const auto ref = *xanatoo::parse_wayback_ref(url);
    if (ref.captures) {
      // The list of captures: the CDX API's plain text answer.
      auto r = xanatoo::https_get_follow(xanatoo::wayback_cdx_url(ref),
                                         xanatoo::user_agent("wayback"), &out->error);
      if (r && r->status != 200) {
        out->http_status = r->status;
        out->error = xanatoo::http_status_error(r->status, "web.archive.org");
      } else if (r) {
        out->doc = xanatoo::parse_document(
            xanatoo::wayback_captures_markdown(ref, xanatoo::parse_wayback_cdx(r->body)),
            "wayback.md");
      }
    } else {
      // The snapshot is an ordinary page; the address becomes its snapshot
      // URL (the redirect carries the actual capture time).
      std::string body;
      xanatoo::HttpStreamHeaders response;
      out->doc = xanatoo::web_fetch(
          xanatoo::wayback_snapshot_url(ref),
          &out->error, &out->final_url, &out->http_status, &body, nullptr,
          nullptr, false, &response);
      if (out->doc) {
        out->raw_source = std::move(body);
        note_response(*out, response);
      }
    }
#endif
  } else if (auto target = xanatoo::parse_headless_ref(url)) {
#if defined(XANATOO_WEB) && XANATOO_WEB
    // The page as a local headless browser renders it (scripts run); its
    // links lead back to ordinary fetches.
    out->service = "Headless browser";
    if (auto html = xanatoo::headless_fetch(*target, &out->error)) {
      out->doc = xanatoo::parse_html_page(*html, *target);
      out->raw_source = std::move(*html);
    }
#else
    (void)target;
#endif
  } else if (xanatoo::is_web_url(url)) {
#if defined(XANATOO_WEB) && XANATOO_WEB
    out->service = "Web";
    std::string body;
    xanatoo::WebPagesFile pages;
    pages.stop = &out->abandoned;
    // `pages` only where a PDF / DjVu / comic may be shown (allow_pages):
    // other previews and subscriptions must not transfer whole files.
    xanatoo::HttpStreamHeaders response;
    out->doc = xanatoo::web_fetch(url, &out->error, &out->final_url,
                                  &out->http_status,
                                  out->subscription_check ? nullptr : &body,
                                  allow_download ? out->download.get() : nullptr,
                                  out->allow_pages ? &pages : nullptr,
                                  out->force_download, &response, {}, {},
                                  out->subscription_check ? &out->html_change_key
                                                          : nullptr,
                                  follow_marginalia_wait);
    // A bot wall instead of the page: look for an open copy of a paper
    // (the error page offers it with the other ways round, docs/BOT_WALLS.md).
    if (out->http_status >= 400 && !out->subscription_check) {
      out->bot_wall = xanatoo::bot_wall_vendor(out->http_status, response.server,
                                               response.cf_mitigated, body);
      const std::string page = out->final_url.empty() ? url : out->final_url;
      if (!out->bot_wall.empty())
        if (const std::string doi = xanatoo::doi_in_url(page); !doi.empty()) {
          const auto u = xanatoo::parse_http_url(page);
          out->open_access_url = xanatoo::open_access_lookup(doi, u ? u->host : "");
        }
    }
    if (out->doc) {
      if (!out->subscription_check) out->raw_source = std::move(body);
      note_response(*out, response);
    }
    // PDF / DjVu / comic answer: open the cached copy as pages; the
    // address stays the web URL.
    if (!out->doc && !pages.path.empty()) {
      out->service = "Pages";
      if (auto src = xanatoo::read_fixed_layout(pages.path, &out->error)) {
        src->title = pages.name;
        out->doc = xanatoo::fixed_layout_document(*src);
        out->content_path = std::move(pages.path);
      }
    }
#endif
  }
  if (!out->doc && out->error.empty() &&
      (!out->download || out->download->phase.load() !=
                             xanatoo::DownloadPhase::Complete))
    out->error = "no client for " + url;
  if (out->download && out->download->phase.load() ==
                            xanatoo::DownloadPhase::Pending)
    out->download->phase.store(xanatoo::DownloadPhase::Skipped);
  if (!search_address.empty()) out->final_url = std::move(search_address);
  finish_fetch(*out);
}

// Every fetch path (including nested searches and decoder callbacks) must
// complete its plain-data result, even when a library throws on a worker.
// Keep exceptions away from detached std::threads, which would terminate.
void fetch_page_guarded(const std::string& url,
                        const std::shared_ptr<FetchShared>& out,
                        bool allow_download) {
  try {
    fetch_page(url, out, allow_download);
    return;
  } catch (const std::exception& ex) {
    std::cerr << "fetch: " << url << ": " << ex.what() << "\n";
    out->error = std::string("Cannot load page: ") + ex.what();
  } catch (...) {
    std::cerr << "fetch: " << url << ": unknown library exception\n";
    out->error = "Cannot load page: unexpected decoder or service error";
  }
  out->doc.reset();
  if (out->download && out->download->phase.load() ==
                           xanatoo::DownloadPhase::Pending)
    out->download->phase.store(xanatoo::DownloadPhase::Skipped);
  // No hashing or conversion on the failure path; publish the error itself.
  out->done.store(true, std::memory_order_release);
}

// "page#id" → caret to the node labelled / titled "id".
void jump_to_url_fragment(App& app, int pi, const std::string& url) {
  const size_t hash = url.find('#');
  if (hash == std::string::npos || hash + 1 == url.size()) return;
  Pane& p = app.panes[pi];
  if (auto dest = xanatoo::jump_to_href(doc_of(app, p), url.substr(hash))) {
    expand_ancestors_for_node(app, dest->node);
    p.sel.focus = *dest;
    p.sel.anchor = *dest;
    scroll_caret_into_view(app, p);
  }
}

// Host (or a short prefix) of `url` for the loading label.
std::string short_target(const std::string& url) {
  size_t s = url.find("://");
  if (s == std::string::npos) return url.substr(0, 32);
  s += 3;
  size_t e = url.find('/', s);
  return url.substr(s, e == std::string::npos ? std::string::npos : e - s);
}

void cache_page(App& app, const FetchJob& job) {
  if (job.shared->sent_http_cookies) return;
  auto& c = app.page_cache;
  c.erase(std::remove_if(c.begin(), c.end(),
                         [&](const CachedPage& e) { return e.url == job.url; }),
          c.end());
  CachedPage page{job.url, job.shared->final_url, job.shared->content_path,
                  *job.shared->doc,
                  job.shared->raw_source,
                  xanatoo::sdl::ticks(), job.shared->observed,
                  job.purpose == FetchPurpose::Subscription};
  c.push_back(std::move(page));
  trim_page_cache(c);
}

xanatoo::Document load_error_doc(const FetchJob& job) {
  const bool certificate_review = job.shared->gemini_change.has_value();
  std::string md;
  if (certificate_review) {
    md = "# Server certificate changed\n\n"
         "This server presented a different certificate than on your earlier "
         "visit, so the request was not sent. Servers renew certificates, but "
         "this can also mean that someone intercepts the connection.\n";
  } else if (const int st = job.shared->identity_status; st != 0) {
    // Gemini 60/61/62: the Identity panel (opened by note_gemini_identity)
    // creates or picks the certificate; then the page reloads.
    md = st == 60 ? "# This page asks who you are\n\n" :
         st == 61 ? "# Your identity is not allowed here\n\n" :
                    "# Your identity was not accepted\n\n";
    md += "`" + job.url + "`\n\n";
    md += st == 60 ?
        "The server wants a client certificate. Gemini sites use one as "
        "your account: the server knows you by it from then on.\n" :
        st == 61 ?
        "The server knows the certificate you sent (" +
            job.shared->identity_name + ") but does not let it see this "
            "page.\n" :
        "The server did not accept the certificate you sent (" +
            job.shared->identity_name + ").\n";
    md += "\nPick or create an identity in the Identities panel "
          "(Panels → Identities); the page reloads with it.\n";
  } else {
    md = "# Could not load page\n\n`" + job.url + "`\n\n" +
         job.shared->error + "\n";
  }
  if (xanatoo::starts_with(job.url, "http://") ||
      xanatoo::starts_with(job.url, "https://")) {
    md += "\n[Open in browser](" + std::string(xanatoo::kExternalPrefix) +
          job.url + ")";
    if (const std::string native = xanatoo::native_url_for(job.url);
        !native.empty())
      md += " · [Open as native view](" + native + ")";
    md += "\n";
  }
  xanatoo::Document doc = xanatoo::parse_document(md, "error.md");
  if (xanatoo::parse_federated_ref(job.url) || xanatoo::parse_mastodon_ref(job.url)) {
    const auto paragraph = doc.create(xanatoo::NodeKind::Paragraph, doc.root);
    xanatoo::InlineSpan link;
    link.kind = xanatoo::InlineKind::Link;
    link.text = "Open in browser";
    link.href = std::string(xanatoo::kExternalPrefix) + xanatoo::web_url_for(job.url);
    doc.get(paragraph).spans.push_back(std::move(link));
  }
  if (certificate_review) {
    auto field = [&](const char* label, std::string value) {
      // Certificate names are peer-controlled. Keep them as literal text
      // spans, never interpolate into Markdown where links could be injected.
      const xanatoo::NodeId para =
          doc.create(xanatoo::NodeKind::Paragraph, doc.root);
      doc.append_text(para, std::string(label) + ": ",
                      xanatoo::InlineKind::Strong);
      doc.append_text(para, value.empty() ? "Unavailable" : std::move(value));
    };
    auto fingerprint = [](std::string_view hash) {
      // Add word-break opportunities without dropping any SHA-256 hex digits.
      std::string grouped;
      for (size_t i = 0; i < hash.size(); i += 8) {
        if (i) grouped += ' ';
        grouped.append(hash.substr(i, 8));
      }
      return grouped;
    };
    field("Requested URL", job.url);
    const auto& change = *job.shared->gemini_change;
    field("Previously trusted SHA-256", fingerprint(change.previous_sha256));
    field("Presented SHA-256", fingerprint(change.received_sha256));
    const auto& peer = job.shared->gemini_peer;
    if (peer && peer->details) {
      const auto& cert = *peer->details;
      field("Subject", cert.subject);
      field("Issuer", cert.issuer);
      field("Valid from", cert.not_before);
      field("Valid until", cert.not_after);
      if (cert.self_signed.has_value())
        field("Self-signed", *cert.self_signed ?
              "Yes (self-signature verified)" : "No");
      else
        field("Self-signed", cert.self_issued ?
              "Unknown (subject and issuer match; signature not verified)" :
              "Unknown");
    } else {
      field("Certificate metadata", "Unavailable from the TLS backend");
    }
    field("What now", "The warning icon in the address bar opens the "
          "Certificates panel: trust the new certificate and reload, or keep "
          "the old one.");
  }
  if (std::string_view(job.shared->service) == "Reddit" &&
      xanatoo::starts_with(job.shared->error, "HTTP 403")) {
    const std::string url = xanatoo::is_reddit_ref(job.url) ?
        xanatoo::web_url_for(job.url) : job.url;
    const std::string rss = xanatoo::reddit_rss_url(url);
    if (!rss.empty()) {
      // Build the link as an inline span: URLs from a user's address bar need
      // not be safe to interpolate into Markdown's (...) link syntax.
      const xanatoo::NodeId para =
          doc.create(xanatoo::NodeKind::Paragraph, doc.root);
      doc.append_text(para, "The Reddit JSON endpoint is blocked. ");
      xanatoo::InlineSpan link;
      link.kind = xanatoo::InlineKind::Link;
      link.text = "Try the Reddit RSS feed";
      link.href = rss;
      doc.get(para).spans.push_back(std::move(link));
      doc.append_text(para, " (if still available).");
    }
  }
  return doc;
}

// Error page in the pane, like a browser's: the address stays the one that
// failed. Back returns to the page before.
bool show_load_error(App& app, const FetchJob& job) {
  if (!stash_or_confirm(app, app.panes[job.pane].buf)) return false;
  show_doc_in_pane(app, job.pane, load_error_doc(job), job.url);
  if (job.record_history)
    push_nav_history(app, job.pane, pane_address(app, app.panes[job.pane]));
  return true;
}

// A site's own 4xx / 5xx page, under the official reason.
void add_http_banner(xanatoo::Document& doc, const FetchJob& job) {
  if (doc.root == xanatoo::INVALID_NODE) return;
  const xanatoo::NodeId n =
      doc.create(xanatoo::NodeKind::BlockQuote, doc.root);
  doc.append_text(n, job.shared->error, xanatoo::InlineKind::Strong);
  doc.append_text(n, " \u2014 " + job.url +
                         " could not be loaded; this is the page the server "
                         "sent instead.");
  auto link = [&doc](xanatoo::NodeId at, const std::string& text,
                     const std::string& href) {
    doc.append_text(at, text, xanatoo::InlineKind::Link);
    doc.get(at).spans.back().href = href;
  };
  const std::string& wall = job.shared->bot_wall;
  // A page that is gone may still be in the Wayback Machine.
  if (const std::string ref = xanatoo::wayback_lookup_ref(job.url);
      !ref.empty() && wall.empty() &&
      (job.shared->http_status == 404 || job.shared->http_status == 410 ||
       job.shared->http_status >= 500)) {
    doc.append_text(n, "  ");
    link(n, "Look for an old version at archive.org", ref);
  }
  auto& kids = doc.get(doc.root).children;
  std::rotate(kids.begin(), kids.end() - 1, kids.end());
  if (wall.empty()) return;

  // A bot wall: it wants a full browser. The ways round it, best first
  // (docs/BOT_WALLS.md).
  // Right under the banner (create appends; it may move the node storage).
  const xanatoo::NodeId list = doc.create(xanatoo::NodeKind::List, doc.root);
  auto& top = doc.get(doc.root).children;
  std::rotate(top.begin() + 1, top.end() - 1, top.end());
  auto item = [&]() { return doc.create(xanatoo::NodeKind::ListItem, list); };
  {
    const xanatoo::NodeId p = item();
    doc.append_text(p, "Blocked by the " + wall + " bot check, which only lets "
                    "full browsers through.");
  }
  if (!job.shared->open_access_url.empty()) {
    const xanatoo::NodeId p = item();
    link(p, "Read the open-access copy", job.shared->open_access_url);
    doc.append_text(p, " (found by OpenAlex)");
  }
  if (const std::string ref = xanatoo::wayback_lookup_ref(job.url); !ref.empty())
    link(item(), "Look for a copy at archive.org", ref);
  if (const std::string ref = xanatoo::headless_ref(job.url); !ref.empty()) {
    const xanatoo::NodeId p = item();
    if (!xanatoo::find_headless_browser().empty()) {
      link(p, "Load it with a headless browser", ref);
      doc.append_text(p, " (Chromium in the background; gets past some checks)");
    } else {
      doc.append_text(p, "Install Chromium to try loading it with a headless "
                      "browser (on NixOS: nixpkgs#chromium)");
    }
  }
  if (xanatoo::parse_http_url(job.url))
    link(item(), "Open it in your web browser", "external:" + job.url);
}

// A background tab's page arrived: fill its stand-in buffer, unless the tab
// was closed or navigated elsewhere meanwhile.
void finish_tab(App& app, const FetchJob& job) {
  FetchShared& r = *job.shared;
  DocBuffer* b = find_buf(app, job.buf);
  if (!b || (!b->placeholder && !job.left_view)) return;
  // A view's load left behind by a tab switch replaces that tab's page:
  // unsaved edits go to a draft first.
  if (job.left_view && !b->placeholder && !stash_draft(app, job.buf)) {
    flash_status(app, "Not loaded (unsaved edits in that tab): " + job.url);
    return;
  }
  if (r.download && r.download->playable.load(std::memory_order_acquire)) {
    if (b->placeholder) remove_buffer(app, job.buf);
    play_audio(app, !r.final_url.empty() ? r.final_url : job.url, r.download->mime,
               r.download->name);
    return;
  }
  if (r.download && r.download->offered.load(std::memory_order_acquire)) {
    if (b->placeholder) remove_buffer(app, job.buf);
    const std::string url =
        !r.final_url.empty() ? r.final_url : job.url;
    start_download(app, url);
    flash_status(app, "Download available: " +
                          (r.download->name.empty() ? url : r.download->name));
    return;
  }
  if (r.download && r.download->phase.load() != xanatoo::DownloadPhase::Skipped) {
    if (b->placeholder) remove_buffer(app, job.buf);
    app.downloads_panel_open = true;
    flash_status(app, "Download: " + r.download->name);
    return;
  }
  if (r.doc) cache_page(app, job);
  if (!r.doc && r.input_status != 0 && r.error.empty())
    r.error = "The page asks for input: " + r.input_meta;
  b->doc = r.doc ? std::move(*r.doc) : load_error_doc(job);
  b->raw_source = std::move(r.raw_source);
  b->observed = r.doc ? r.observed : xanatoo::PageObservation{};
  b->path = r.doc ? r.final_url : job.url;
  b->content_path = r.doc ? r.content_path : std::string();
  b->observation_id = 0;
  b->placeholder = false;
  b->blank_tab = false;
  b->dirty = false;
  if (r.doc) order_new_page(app, *b);
  const std::string path = b->path;
  attach_draft(app, job.buf);
  DocBuffer& nb = buf(app, job.buf);
  xanatoo::Selection sel;
  xanatoo::ensure_valid_caret(nb.doc, sel.focus);
  sel.anchor = sel.focus;
  nb.history.reset(nb.doc, sel);
  drop_height_hints_for_buf(app, job.buf);
  if (job.left_view) {
    xanatoo::Locator loc = job.locator;
    loc.base = path;
    note_background_navigation(app, job.buf, xanatoo::format_locator(loc),
                               job.record_history);
  } else if (nb.origin_kind) {
    finish_new_tab_history(app, job.buf);
  } else if (nb.tab_nav.entries.empty()) {
    for (int pi : live_views(app))
      if (app.panes[pi].buf == job.buf)
        push_nav_history(app, pi, pane_address(app, app.panes[pi]));
  }
  if (r.doc) note_page_seen(app, path, nb.doc);
  refresh_views_of_buf(app, job.buf, -1, true);
  app.needs_layout = true;
  update_title(app);
  flash_status(app, (r.doc ? "Loaded in tab: " : "Tab failed: ") + path);
}

// "2026-11-24 14:05" (local time) for a snapshot's time (ms).
std::string snapshot_when(int64_t ms) {
  const std::time_t t = static_cast<std::time_t>(ms / 1000);
  std::tm tm{};
#ifdef _WIN32
  localtime_s(&tm, &t);
#else
  localtime_r(&t, &tm);
#endif
  char s[32];
  return std::strftime(s, sizeof s, "%Y-%m-%d %H:%M", &tm) ? std::string(s) : "";
}

void finish_navigate(App& app, const FetchJob& job) {
  FetchShared& r = *job.shared;
  const std::string service = r.service;
  if (r.download && r.download->playable.load(std::memory_order_acquire)) {
    // The page stays; the player opens the address itself (streaming).
    NavHistory& h = view_nav(app, job.pane);
    const NavLink via = std::exchange(h.pending_link, {});
    const auto hint = std::exchange(h.pending_kind, std::nullopt);
    const int64_t from = std::exchange(h.pending_from, 0);
    const bool resume = std::exchange(h.pending_resume, false);
    h.restoring = -1;
    const std::string url = !r.final_url.empty() ? r.final_url : job.url;
    if (play_audio(app, url, r.download->mime, r.download->name))
      record_media_visit(app, job.pane, url, hint, from, via, resume);
    // A stand-in page (the address given at startup) has nothing to keep:
    // a page about what plays takes its place.
    if (const DocBuffer* b = find_buf(app, app.panes[job.pane].buf); b && b->placeholder)
      show_doc_in_pane(app, job.pane, media_page(app, url), url);
    return;
  }
  if (r.download && r.download->offered.load(std::memory_order_acquire)) {
    view_nav(app, job.pane).pending_link = {};
    view_nav(app, job.pane).pending_kind.reset();
    view_nav(app, job.pane).restoring = -1;
    const std::string url =
        !r.final_url.empty() ? r.final_url : job.url;
    start_download(app, url);
    flash_status(app, "Download available: " +
                          (r.download->name.empty() ? url : r.download->name));
    return;  // keep the previous page; user confirms in the dialog
  }
  if (r.download && r.download->phase.load() != xanatoo::DownloadPhase::Skipped) {
    view_nav(app, job.pane).pending_link = {};
    view_nav(app, job.pane).pending_kind.reset();
    view_nav(app, job.pane).restoring = -1;
    app.downloads_panel_open = true;
    flash_status(app, "Download: " + r.download->name);
    return;  // keep the page visible; no navigation to a binary file
  }
  if (r.input_status != 0) {
    view_nav(app, job.pane).pending_link = {};
    view_nav(app, job.pane).pending_kind.reset();
    view_nav(app, job.pane).restoring = -1;
    // Input request — open URL bar with query for the user to complete.
    std::string q = r.final_url;
    if (!q.empty() && q.back() != '?') q.push_back('?');
    focus_view(app, job.pane);
    open_prompt(app, PromptKind::UrlBar, std::move(q));
    flash_status(app, std::string(r.input_status == 11 ? "Sensitive input: "
                                                       : "Input: ") +
                          r.input_meta);
    return;
  }
  if (!r.doc) {
    view_nav(app, job.pane).pending_link = {};
    view_nav(app, job.pane).pending_kind.reset();
    view_nav(app, job.pane).restoring = -1;
    flash_status(app, service + " failed: " + r.error);
    std::cerr << service << ": " << r.error << "\n";
    // A changed Gemini certificate: the page explains, the Certificates
    // panel (opened by note_gemini_peer) decides. No URL was sent.
    show_load_error(app, job);
    return;
  }
  const bool http_error = r.http_status != 0;
  const bool from_snapshot = r.snapshot_time != 0;
  if (http_error) {
    add_http_banner(*r.doc, job);
    r.final_url = job.url;  // the address stays the one that failed
  } else if (!from_snapshot) {
    cache_page(app, job);  // a snapshot is no answer of the live page
  }
  show_doc_in_pane(app, job.pane, std::move(*r.doc), r.final_url,
                   std::move(r.raw_source), r.content_path, r.observed);
  // Redirected: the sitemap lists the requested URL.
  if (job.url != r.final_url)
    note_page_seen(app, job.url, buf(app, app.panes[job.pane].buf).doc);
  jump_to_url_fragment(app, job.pane, job.url);
  xanatoo::Locator loc = job.locator;
  // An image/* answer (an address that did not look like one, or was not
  // known to be one yet): that image in its one-image gallery, as
  // navigate_pane shows a known image address.
  if (!http_error && !loc.has_selectors() &&
      xanatoo::content_type_is_image(r.observed.content_type))
    loc.pipes = {{xanatoo::SelectorKind::Gallery, {}},
                 {xanatoo::SelectorKind::Item, xanatoo::gallery_item_value(0)}};
  if (loc.has_selectors())
    apply_locator(app, job.pane, loc);
  if (xanatoo::is_gemini_url(r.final_url)) {
    app.gemini_current_url = r.final_url;
  }
  if (job.record_history) {
    push_nav_history(app, job.pane,
                     pane_address(app, app.panes[job.pane]));
  } else if (view_nav(app, job.pane).pending_kind ==
             xanatoo::VisitKind::Reload) {
    view_nav(app, job.pane).pending_kind.reset();
    record_reload_visit(app, job.pane);
  }
  note_entry_snapshot(app, job.pane);  // Reload: the entry shows the new one
  char secs[32];
  std::snprintf(secs, sizeof(secs), "  (%.1f s)",
                static_cast<double>(xanatoo::sdl::ticks() - job.started) / 1000.0);
  if (from_snapshot)
    flash_status(app, "As seen " + snapshot_when(r.snapshot_time) + ": " +
                          r.final_url + "  (Reload shows the page now)");
  else if (r.snapshot_missing && !http_error)
    flash_status(app, "Snapshot no longer kept, loaded the page now: " +
                          r.final_url + secs);
  else if (http_error)
    flash_status(app, service + ": " + r.error);
  else if (const size_t n = r.observed.fresh_items.size(); n > 0)
    flash_status(app, "Opened " + r.final_url + secs + "  ·  " +
                          freshness_label(r.observed));
  else
    flash_status(app, "Opened " + r.final_url + secs);
}

}  // namespace

bool remote_fetch_supported(std::string_view url, std::string* why) {
  auto no = [&](const char* msg) {
    if (why) *why = msg;
    return false;
  };
  // A snapshot needs no network (and when it is gone, the live page is
  // tried, which reports its own error).
  if (xanatoo::is_snapshot_ref(url)) return true;
  if (xanatoo::is_search_ref(url)) {
    const auto plan = xanatoo::search_plan(url, xanatoo::load_engines());
    if (!plan) return no("unknown search engine");
    if (xanatoo::is_json_search_kind(plan->kind)) {
#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
      return true;
#else
      return no("this search needs HTTPS (build with a network feature)");
#endif
    }
    return remote_fetch_supported(xanatoo::search_target(url, xanatoo::load_engines()),
                                  why);
  }
  if (xanatoo::is_media_ref(url)) {
    if (!xanatoo::media_plan(url)) return no("invalid media record");
#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
    return true;
#else
    return no("media records require HTTPS support");
#endif
  }
  if (xanatoo::is_webcal_url(url)) {
#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
    return true;
#else
    return no("webcal:// calendars need HTTPS support");
#endif
  }
  if (xanatoo::is_feed_url(url)) {
#if defined(XANATOO_FEEDS) && XANATOO_FEEDS
    return true;
#else
    return no("RSS / Atom feeds need build with -DXANATOO_FEEDS=ON");
#endif
  }
  if (xanatoo::is_gemini_url(url)) {
#if defined(XANATOO_GEMINI) && XANATOO_GEMINI
    return true;
#else
    return no("gemini:// needs TLS (build with -DXANATOO_GEMINI=ON)");
#endif
  }
  if (xanatoo::is_gopher_url(url)) {
#if defined(XANATOO_GOPHER) && XANATOO_GOPHER
    return true;
#else
    return no("gopher:// needs build with -DXANATOO_GOPHER=ON");
#endif
  }
  if (xanatoo::is_spartan_url(url)) {
#if defined(XANATOO_SPARTAN) && XANATOO_SPARTAN
    return true;
#else
    return no("spartan:// needs build with -DXANATOO_SPARTAN=ON");
#endif
  }
  if (xanatoo::is_nex_url(url)) {
#if defined(XANATOO_NEX) && XANATOO_NEX
    return true;
#else
    return no("nex:// needs build with -DXANATOO_NEX=ON");
#endif
  }
  if (xanatoo::is_finger_url(url)) {
#if defined(XANATOO_FINGER) && XANATOO_FINGER
    return true;
#else
    return no("finger:// needs build with -DXANATOO_FINGER=ON");
#endif
  }
  if (xanatoo::is_nntp_url(url)) {
#if defined(XANATOO_NNTP) && XANATOO_NNTP
    if (!xanatoo::parse_nntp_url(url))
      return no("not a usable news: / nntp: address");
    return true;
#else
    return no("Usenet needs build with -DXANATOO_NNTP=ON");
#endif
  }
  if (xanatoo::is_nostr_ref(url)) {
#if defined(XANATOO_NOSTR) && XANATOO_NOSTR
    return true;
#else
    return no("Nostr needs build with -DXANATOO_NOSTR=ON");
#endif
  }
  if (xanatoo::is_reddit_ref(url)) {
#if defined(XANATOO_REDDIT) && XANATOO_REDDIT
    return true;
#else
    return no("Reddit needs build with -DXANATOO_REDDIT=ON");
#endif
  }
  if (xanatoo::is_lemmy_ref(url)) {
#if defined(XANATOO_LEMMY) && XANATOO_LEMMY
    return true;
#else
    return no("Lemmy needs build with -DXANATOO_LEMMY=ON");
#endif
  }
  if (xanatoo::parse_mastodon_ref(url)) {
#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
    return true;
#else
    return no("Mastodon needs an HTTPS-enabled build");
#endif
  }
  if (xanatoo::parse_federated_ref(url)) {
#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
    return true;
#else
    return no("Threads and ActivityPub need an HTTPS-enabled build");
#endif
  }
  if (xanatoo::is_matrix_ref(url)) {
#if defined(XANATOO_MATRIX) && XANATOO_MATRIX
    return true;
#else
    return no("Matrix needs build with -DXANATOO_MATRIX=ON");
#endif
  }
  if (xanatoo::is_youtube_ref(url)) {
#if defined(XANATOO_YOUTUBE) && XANATOO_YOUTUBE
    return true;
#else
    return no("YouTube needs build with -DXANATOO_YOUTUBE=ON");
#endif
  }
  if (xanatoo::is_git_ref(url) || xanatoo::is_forge_ref(url)) {
#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
    return true;
#else
    return no("Repository services require HTTPS support");
#endif
  }
  if (xanatoo::is_mega_ref(url)) {
#if defined(XANATOO_MEGA) && XANATOO_MEGA
    return true;
#else
    return no("MEGA needs a build with a native TLS backend (OpenSSL or Mbed TLS)");
#endif
  }
  if (xanatoo::is_ia_ref(url)) {
#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
    return true;
#else
    return no("The Internet Archive needs a build with a network feature");
#endif
  }
  if (xanatoo::is_video_site_ref(url)) {
#if defined(XANATOO_VIDEO) && XANATOO_VIDEO
    return true;
#else
    return no("Video sites need build with -DXANATOO_VIDEO=ON");
#endif
  }
  if (xanatoo::is_forum_ref(url)) {
#if defined(XANATOO_FORUMS) && XANATOO_FORUMS
    return true;
#else
    return no("Forums need build with -DXANATOO_FORUMS=ON");
#endif
  }
  if (xanatoo::is_hn_ref(url)) {
#if defined(XANATOO_HN) && XANATOO_HN
    return true;
#else
    return no("Hacker News needs build with -DXANATOO_HN=ON");
#endif
  }
  if (xanatoo::is_ebook_url(url)) {
#if defined(XANATOO_EBOOKS) && XANATOO_EBOOKS
    return true;
#else
    return no("Ebook downloads need build with -DXANATOO_EBOOKS=ON");
#endif
  }
  if (xanatoo::is_sitemap_ref(url)) {
#if defined(XANATOO_WEB) && XANATOO_WEB
    return true;
#else
    return no("sitemap: needs build with -DXANATOO_WEB=ON");
#endif
  }
  if (xanatoo::is_wikipedia_ref(url)) {
#if defined(XANATOO_WIKIPEDIA) && XANATOO_WIKIPEDIA
    return true;
#else
    return no("wikipedia: needs build with -DXANATOO_WIKIPEDIA=ON");
#endif
  }
  if (xanatoo::is_pmc_ref(url)) {
#if defined(XANATOO_WEB) && XANATOO_WEB
    return true;
#else
    return no("pmc: needs build with -DXANATOO_WEB=ON");
#endif
  }
  if (xanatoo::is_wayback_ref(url)) {
#if defined(XANATOO_WEB) && XANATOO_WEB
    return true;
#else
    return no("wayback: needs build with -DXANATOO_WEB=ON");
#endif
  }
  if (xanatoo::is_headless_ref(url)) {
#if defined(XANATOO_WEB) && XANATOO_WEB
    return true;
#else
    return no("headless: needs build with -DXANATOO_WEB=ON");
#endif
  }
  if (xanatoo::is_web_url(url)) {
#if defined(XANATOO_WEB) && XANATOO_WEB
    return true;
#else
    return no("Web pages need build with -DXANATOO_WEB=ON");
#endif
  }
  return no("not a remote URL");
}

uint64_t start_fetch(App& app, FetchPurpose purpose, int pane,
                     const std::string& url, bool record_history,
                     BufferId tab_buf, bool preview_pages) {
  if (purpose == FetchPurpose::Navigate)
    cancel_fetches(app, pane);
  else if (purpose == FetchPurpose::Preview)
    cancel_preview_fetch(app);
  FetchJob job;
  job.id = app.next_fetch_id++;
  job.purpose = purpose;
  job.pane = pane;
  job.url = url;
  job.record_history = record_history;
  job.buf = purpose == FetchPurpose::Navigate && pane >= 0
                ? app.panes[pane].buf : tab_buf;
  if (job.buf != kNoBuffer) std::erase(app.deferred_tab_loads, job.buf);
  job.started = xanatoo::sdl::ticks();
  job.shared = std::make_shared<FetchShared>();
  job.shared->force_download = purpose == FetchPurpose::Download;
  job.shared->subscription_check = purpose == FetchPurpose::Subscription;
  // Snapshots: pages that are shown are kept; Back / Forward / History
  // ask for the one they showed (App::open_snapshot).
  job.shared->keep_snapshot = purpose != FetchPurpose::Subscription &&
                              purpose != FetchPurpose::Download;
  if (purpose == FetchPurpose::Navigate || purpose == FetchPurpose::Tab)
    job.shared->open_snapshot = std::exchange(app.open_snapshot, {});
#if defined(XANATOO_NOSTR) && XANATOO_NOSTR
  // Decrypted direct messages are shown, never kept on disk.
  if (xanatoo::is_nostr_messages_ref(url)) {
    job.shared->keep_snapshot = false;
    job.shared->open_snapshot.clear();
    if (purpose != FetchPurpose::Preview && purpose != FetchPurpose::Subscription) {
      const auto it = app.nostr_unlocked.find(app.nostr_active_identity);
      if (it != app.nostr_unlocked.end()) job.shared->nostr_secret = it->second;
    }
  }
#endif
  job.shared->meter.cancel = &job.shared->abandoned;
  job.shared->allow_pages =
      (purpose != FetchPurpose::Preview &&
       purpose != FetchPurpose::Subscription) ||
      (purpose == FetchPurpose::Preview && preview_pages);
  if (purpose != FetchPurpose::Preview && purpose != FetchPurpose::Subscription) {
    job.shared->download = std::make_shared<xanatoo::DownloadProgress>();
    job.shared->download->url = url;
    if (purpose == FetchPurpose::Download && !app.pending_download_dir.empty()) {
      job.shared->download->dest_dir = std::move(app.pending_download_dir);
      app.pending_download_dir.clear();
    }
    app.downloads.push_back(job.shared->download);
  }
  // The browser build without pthreads has no network services, so
  // unsupported fetches resolve synchronously. With pthreads (the build that
  // has the fetch transport) they run on workers: browsers forbid blocking
  // requests on the main thread.
#if defined(__EMSCRIPTEN__) && !defined(__EMSCRIPTEN_PTHREADS__)
  fetch_page_guarded(url, job.shared, purpose != FetchPurpose::Preview &&
                                      purpose != FetchPurpose::Subscription);
#else
  // Detached: a cancelled job just finishes into its (orphaned) shared state.
  std::thread(
      [url, shared = job.shared,
       allow = purpose != FetchPurpose::Preview &&
               purpose != FetchPurpose::Subscription] {
        xanatoo::TransferMeterScope meter(&shared->meter);
#if XANATOO_HTTP_COOKIES
        if (allow) {
          xanatoo::HttpCookieScope cookies(shared->sent_http_cookies);
          fetch_page_guarded(url, shared, allow);
          return;
        }
#endif
        fetch_page_guarded(url, shared, allow);
      })
      .detach();
#endif
  app.fetches.push_back(std::move(job));
  return app.fetches.back().id;
}

static bool downloadable_address(const std::string& url) {
#if defined(XANATOO_HTTPS) && XANATOO_HTTPS
  if (xanatoo::is_git_ref(url)) return xanatoo::parse_git_ref(url).has_value();
#endif
#if defined(XANATOO_MEGA) && XANATOO_MEGA
  if (const auto ref = xanatoo::parse_mega_ref(url)) return ref->download;
#endif
  if (const auto ref = xanatoo::parse_forge_ref(url))
    return ref->view == xanatoo::ForgeView::Raw;
  return xanatoo::starts_with_ci(url, "https://") ||
         xanatoo::starts_with_ci(url, "http://") || xanatoo::is_gopher_url(url);
}

void start_download(App& app, const std::string& url) {
  if (!downloadable_address(url)) {
    flash_status(app, "This address cannot be downloaded: " + url);
    return;
  }
  app.download_confirm.open = true;
  app.download_confirm.url = url;
}

void begin_download(App& app, const std::string& url, std::string dest_dir) {
  if (!downloadable_address(url)) {
    flash_status(app, "This address cannot be downloaded: " + url);
    return;
  }
  app.pending_download_dir = std::move(dest_dir);
  start_fetch(app, FetchPurpose::Download, -1, url, false);
  app.pending_download_dir.clear();  // in case start_fetch did not consume it
  flash_status(app, "Downloading " + url);
}

void poll_fetches(App& app) {
  for (const auto& d : app.downloads)
    if (d->phase.load(std::memory_order_acquire) !=
            xanatoo::DownloadPhase::Pending &&
        d->phase.load(std::memory_order_acquire) !=
            xanatoo::DownloadPhase::Skipped &&
        !d->announced.exchange(true))
      app.downloads_panel_open = true;
  retarget_fetches(app);
  // Collect first: finishing a job can start or cancel others.
  std::vector<FetchJob> done;
  for (auto it = app.fetches.begin(); it != app.fetches.end();) {
    if (it->shared->done.load(std::memory_order_acquire)) {
      done.push_back(std::move(*it));
      it = app.fetches.erase(it);
    } else {
      ++it;
    }
  }
  for (FetchJob& job : done) {
    // Workers may have added Nostr events and newly seen public keys. Update
    // the explorer from the main thread after the fetch, not on every frame.
    if (std::string_view(job.shared->service) == "Nostr" &&
        app.nostr_explorer_open)
      refresh_nostr_catalogue(app);
    note_gemini_peer(app, job);
    note_gemini_identity(app, job);
    if (job.shared->download && job.shared->download->phase.load() ==
                                    xanatoo::DownloadPhase::Pending)
      job.shared->download->phase.store(xanatoo::DownloadPhase::Skipped);
    if (job.purpose == FetchPurpose::Subscription) {
      if (job.shared->doc && job.shared->http_status == 0)
        cache_page(app, job);
      finish_subscription_fetch(app, job);
    } else if (job.purpose == FetchPurpose::Navigate) {
      finish_navigate(app, job);
    } else if (job.purpose == FetchPurpose::Tab) {
      finish_tab(app, job);
    } else if (job.purpose == FetchPurpose::Download) {
      // Success shows in the Downloads panel; say why when nothing came.
      const auto& d = job.shared->download;
      if (!d || d->phase.load() == xanatoo::DownloadPhase::Pending ||
          d->phase.load() == xanatoo::DownloadPhase::Skipped)
        flash_status(app, "Download failed: " +
                              (job.shared->error.empty() ? job.url
                                                         : job.shared->error));
    } else {
      if (job.shared->doc) cache_page(app, job);
      // update_split_preview shows it if the link is still hovered.
      if (app.split_preview.pending == job.url) {
        app.split_preview.pending.clear();
        if (!job.shared->doc)
          flash_status(app, std::string("Preview failed: ") +
                                job.shared->error);
      }
      // Context panel: load the fetched page when this was its pending URL.
      if (!app.context_pending_url.empty() &&
          (job.url == app.context_pending_url ||
           job.shared->final_url == app.context_pending_url)) {
        app.context_pending_url.clear();
        if (job.shared->doc) {
          app.context_doc = *job.shared->doc;
          app.context_source_key =
              "page:" + (job.shared->final_url.empty() ? job.url
                                                       : job.shared->final_url);
          app.context_address = job.shared->final_url.empty()
                                    ? job.url
                                    : job.shared->final_url;
          app.context_sel = {};
          app.context_selecting = false;
          app.context_has_doc = true;
          app.context_image_src.clear();
          app.context_image_base.clear();
          app.context_needs_layout = true;
          app.context_scroll_to = xanatoo::INVALID_NODE;
          app.context_win.scroll = 0.f;
          app.context_kind = "Page";
          app.context_title = job.shared->final_url.empty()
                                  ? job.url
                                  : job.shared->final_url;
          app.context_body.clear();
          app.context_meta.clear();
        } else {
          app.context_kind = "Page";
          app.context_title = job.url;
          app.context_body =
              "Could not load page.\n\n" +
              (job.shared->error.empty() ? job.url : job.shared->error);
          app.context_has_doc = false;
          app.context_source_key.clear();
        }
      }
    }
  }
  pump_download_publishing(app);
  app.downloads.erase(std::remove_if(app.downloads.begin(), app.downloads.end(),
      [](const auto& d) {
        return d->phase.load(std::memory_order_acquire) ==
               xanatoo::DownloadPhase::Skipped;
      }), app.downloads.end());
  bool save_history = false;
  for (const auto& d : app.downloads)
    if (d->phase.load(std::memory_order_acquire) ==
            xanatoo::DownloadPhase::Complete && !d->recorded.exchange(true))
      save_history = true;
  if (save_history) save_download_history(app);
  // Keep a bounded in-session list without losing active transfers.
  for (auto it = app.downloads.begin();
       app.downloads.size() > 200 && it != app.downloads.end();) {
    const auto phase = (*it)->phase.load(std::memory_order_acquire);
    if (phase == xanatoo::DownloadPhase::Complete ||
        phase == xanatoo::DownloadPhase::Failed ||
        phase == xanatoo::DownloadPhase::Cancelled)
      it = app.downloads.erase(it);
    else
      ++it;
  }
  if (app.deferred_tab_loads.empty()) return;
  // A restored tab brought into view starts even while another page loads.
  for (int pi : live_views(app)) {
    const BufferId id = app.panes[pi].buf;
    if (std::find(app.deferred_tab_loads.begin(), app.deferred_tab_loads.end(), id) ==
        app.deferred_tab_loads.end())
      continue;
    const DocBuffer& b = buf(app, id);
    if (b.placeholder) start_fetch(app, FetchPurpose::Tab, -1, b.path, false, id);
    else std::erase(app.deferred_tab_loads, id);
  }
  // Once the visible pages finish, load the remaining tabs one at a time.
  if (std::any_of(app.fetches.begin(), app.fetches.end(), [](const FetchJob& job) {
        return job.purpose == FetchPurpose::Navigate || job.purpose == FetchPurpose::Tab;
      }))
    return;
  while (!app.deferred_tab_loads.empty()) {
    const BufferId id = app.deferred_tab_loads.front();
    if (const DocBuffer* b = find_buf(app, id); b && b->placeholder) {
      start_fetch(app, FetchPurpose::Tab, -1, b->path, false, id);
      break;
    }
    std::erase(app.deferred_tab_loads, id);
  }
}

void retarget_fetches(App& app) {
  // A view that switched to another tab leaves its load behind: the page
  // goes to the tab it was opened from, not the one now shown.
  for (FetchJob& j : app.fetches) {
    if (j.purpose != FetchPurpose::Navigate || j.buf == kNoBuffer ||
        app.panes[j.pane].buf == j.buf)
      continue;
    j.purpose = FetchPurpose::Tab;
    j.pane = -1;
    j.left_view = true;
  }
  // Back on that tab before the page arrived: the view loads it again.
  for (FetchJob& j : app.fetches) {
    if (!j.left_view || j.purpose != FetchPurpose::Tab) continue;
    for (int pi : live_views(app)) {
      if (app.panes[pi].buf != j.buf) continue;
      const bool busy = std::any_of(
          app.fetches.begin(), app.fetches.end(), [&](const FetchJob& o) {
            return o.purpose == FetchPurpose::Navigate && o.pane == pi;
          });
      if (busy) continue;
      j.purpose = FetchPurpose::Navigate;
      j.pane = pi;
      j.left_view = false;
      break;
    }
  }
}

bool cancel_fetches(App& app, int pi) {
  const size_t before = app.fetches.size();
  app.fetches.erase(
      std::remove_if(app.fetches.begin(), app.fetches.end(),
                     [&](const FetchJob& j) {
                       const bool drop = j.purpose == FetchPurpose::Navigate &&
                                         (pi < 0 || j.pane == pi);
                       if (drop) j.shared->abandoned.store(true);
                       return drop;
                     }),
      app.fetches.end());
  return app.fetches.size() != before;
}

void cancel_preview_fetch(App& app) {
  app.fetches.erase(std::remove_if(app.fetches.begin(), app.fetches.end(),
                                   [](const FetchJob& j) {
                                     return j.purpose == FetchPurpose::Preview;
                                   }),
                    app.fetches.end());
  app.split_preview.pending.clear();
}

const FetchJob* pane_fetch(const App& app, int pi) {
  const FetchJob* preview = nullptr;
  for (const FetchJob& j : app.fetches) {
    if (j.purpose == FetchPurpose::Subscription) continue;
    if (j.pane != pi) continue;
    if (j.purpose == FetchPurpose::Navigate) return &j;
    preview = &j;
  }
  return preview;
}

void trim_page_cache(std::vector<CachedPage>& c) {
  while (c.size() > kPageCacheMax) {
    auto it = std::find_if(c.begin(), c.end(),
                           [](const CachedPage& e) { return !e.held; });
    if (it == c.end()) break;
    c.erase(it);
  }
  size_t held = 0;
  for (const CachedPage& e : c)
    if (e.held) ++held;
  while (held > kHeldPageCacheMax) {
    auto it = std::find_if(c.begin(), c.end(),
                           [](const CachedPage& e) { return e.held; });
    if (it == c.end()) break;
    c.erase(it);
    --held;
  }
}

const CachedPage* find_cached_page(App& app, const std::string& url) {
  const Uint32 now = xanatoo::sdl::ticks();
  // Asked for a snapshot: only that one will do (a live answer from a
  // moment ago may already differ).
  const std::string& want = app.open_snapshot;
  for (auto it = app.page_cache.rbegin(); it != app.page_cache.rend(); ++it) {
    if (it->url != url ||
        (!it->held && now - it->ticks >= kPageCacheTtl) ||
        (!want.empty() && it->observed.snapshot != want)) continue;
#if XANATOO_HTTP_COOKIES
    if (want.empty()) {
      const auto uses_cookies = [](const std::string& address) {
        const auto web = xanatoo::parse_http_url(address);
        return web && xanatoo::http_cookie_site_enabled(*web);
      };
      if (uses_cookies(url) || uses_cookies(it->final_url) ||
          uses_cookies(xanatoo::page_web_url(url)) ||
          (xanatoo::is_reddit_ref(url) && uses_cookies("https://old.reddit.com/")))
        return nullptr;
    }
#endif
    return &*it;
  }
  // A subscription's last kept copy (this session's check, or an earlier
  // snapshot). Signed-in pages stay off this path, same as the memory cache.
  if (!want.empty()) return nullptr;
#if XANATOO_HTTP_COOKIES
  {
    const auto uses_cookies = [](const std::string& address) {
      const auto web = xanatoo::parse_http_url(address);
      return web && xanatoo::http_cookie_site_enabled(*web);
    };
    if (uses_cookies(url) || uses_cookies(xanatoo::page_web_url(url)) ||
        (xanatoo::is_reddit_ref(url) && uses_cookies("https://old.reddit.com/")))
      return nullptr;
  }
#endif
  const bool watched = std::any_of(
      app.subscriptions.begin(), app.subscriptions.end(),
      [&](const xanatoo::Subscription& s) { return s.address == url; });
  if (!watched) return nullptr;
  const auto found = xanatoo::snapshots_of(url, 1);
  if (found.empty()) return nullptr;
  auto loaded = xanatoo::snapshot_load(found.front().id);
  if (!loaded) return nullptr;
  CachedPage page;
  page.url = url;
  page.final_url = loaded->info.url.empty() ? url : loaded->info.url;
  page.doc = std::move(loaded->doc);
  page.raw_source = std::move(loaded->raw);
  page.ticks = now;
  page.observed.url = page.final_url;
  page.observed.content_type = loaded->info.content_type;
  page.observed.snapshot = loaded->info.id;
  page.held = true;
  auto& c = app.page_cache;
  c.erase(std::remove_if(c.begin(), c.end(),
                         [&](const CachedPage& e) { return e.url == url; }),
          c.end());
  c.push_back(std::move(page));
  trim_page_cache(c);
  return &c.back();
}

void forget_cached_page(App& app, const std::string& url) {
  auto& c = app.page_cache;
  c.erase(std::remove_if(c.begin(), c.end(),
                         [&](const CachedPage& e) {
                           return e.url == url || e.final_url == url;
                         }),
          c.end());
}

void draw_load_indicator(App& app, int pi) {
  const FetchJob* job = pane_fetch(app, pi);
  if (!job) return;
  namespace th = xanatoo::theme;
  const th::Palette& pal = th::palette();
  const Pane& p = app.panes[pi];
  const Uint32 now = xanatoo::sdl::ticks();
  const float t = static_cast<float>(now - job->started) / 1000.f;
  // ImGui's tab strip (drawn last) overlaps the pane's first pixels.
  const int top = p.y + 2;
  const int w = std::max(1, p.w - sb_reserve(p));
  xanatoo::sdl::set_clip_rect(app.sdl, nullptr);
  SDL_SetRenderDrawBlendMode(app.sdl, SDL_BLENDMODE_BLEND);

  // Known size: the bar fills with the bytes received. Otherwise it is
  // indeterminate, a segment sweeping across the pane's top edge.
  const int bar_h = std::max(3, static_cast<int>(3.f * app.ui_scale));
  th::fill(app.sdl, SDL_Rect{p.x, top, w, bar_h}, pal.accent_soft, 200);
  const xanatoo::TransferMeter& meter = job->shared->meter;
  const uint64_t got = meter.received.load(std::memory_order_relaxed);
  const int64_t expected = meter.expected.load(std::memory_order_relaxed);
  if (expected > 0 && got <= static_cast<uint64_t>(expected)) {
    const int fill_w = static_cast<int>(
        static_cast<double>(w) * static_cast<double>(got) /
        static_cast<double>(expected));
    if (fill_w > 0) th::fill(app.sdl, SDL_Rect{p.x, top, fill_w, bar_h}, pal.accent);
  } else {
    const float phase = std::fmod(t * 0.8f, 1.f);
    const int seg_w = std::max(40, w / 4);
    const int seg_x = p.x - seg_w + static_cast<int>(phase * (w + seg_w));
    SDL_Rect seg{std::max(p.x, seg_x), top,
                 std::min(p.x + w, seg_x + seg_w) - std::max(p.x, seg_x), bar_h};
    if (seg.w > 0) th::fill(app.sdl, seg, pal.accent);
  }

  // Label pill below the bar, top-right of the pane.
  static const char* kSpin[] = {"◐", "◓", "◑", "◒"};
  const char* spin = kSpin[(now / 150) % 4];
  char secs[32];
  std::snprintf(secs, sizeof(secs), "  %.1f s", static_cast<double>(t));
  std::string label = std::string(spin) + "  " +
                      (job->purpose == FetchPurpose::Preview ? "Preview "
                                                             : "Loading ") +
                      short_target(job->url) + "…" + secs;
  const std::string bytes = xanatoo::transfer_label(job->shared->meter);
  if (!bytes.empty()) label += "  ·  " + bytes;
  Font& font = app.ui_font;
  const int pad = 8;
  label = fit_text(font, label, std::max(40, w - 4 * pad));
  const int lw = font.measure(label) + 2 * pad;
  const int lh = font.line_height() + 6;
  SDL_Rect pill{p.x + w - lw - pad, top + bar_h + pad, lw, lh};
  th::fill(app.sdl, pill, pal.notice, 235);
  SDL_SetRenderDrawColor(app.sdl, pal.shadow.r, pal.shadow.g, pal.shadow.b,
                         255);
  xanatoo::sdl::draw_rect(app.sdl, &pill);
  app.renderer.draw_text(font, static_cast<float>(pill.x + pad),
                         static_cast<float>(pill.y + 3 + font.ascender()),
                         label, pal.notice_text.r, pal.notice_text.g,
                         pal.notice_text.b);
}

}  // namespace xanatoo::app
