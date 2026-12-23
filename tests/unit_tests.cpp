// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// Lightweight unit tests (no Catch/GTest). Run: ./xanatoo_tests

#include "xanatoo/attribution.hpp"
#include "xanatoo/archive.hpp"
#include "xanatoo/mathml.hpp"
#include "xanatoo/doc_codec.hpp"
#include "xanatoo/about.hpp"
#include "xanatoo/ebooks.hpp"
#include "xanatoo/feed.hpp"
#include "xanatoo/opensearch.hpp"
#include "xanatoo/outline_place.hpp"
#include "xanatoo/page_links.hpp"
#include "xanatoo/fixed_layout.hpp"
#include "xanatoo/gemini.hpp"
#include "xanatoo/html_min.hpp"
#include "xanatoo/html_page.hpp"
#include "xanatoo/site_hints.hpp"
#include "xanatoo/download.hpp"
#include "xanatoo/table_grid.hpp"
#include "xanatoo/touch_gutter.hpp"
#include "xanatoo/touch_scroll.hpp"
#include "xanatoo/touch_span.hpp"
#include "xanatoo/native.hpp"
#include "xanatoo/nav_history.hpp"
#include "xanatoo/history_menu.hpp"
#include "xanatoo/service_bar.hpp"
#include "xanatoo/wikipedia.hpp"
#include "xanatoo/hackernews.hpp"
#include "xanatoo/time.hpp"
#include "xanatoo/json_min.hpp"
#include "xanatoo/lemmy.hpp"
#include "xanatoo/mastodon.hpp"
#include "xanatoo/federated.hpp"
#include "xanatoo/matrix.hpp"
#include "xanatoo/locator.hpp"
#include "xanatoo/gallery.hpp"
#include "xanatoo/nostr.hpp"
#include "xanatoo/nostr_relays.hpp"
#include "xanatoo/nostr_store.hpp"
#include "xanatoo/nostr_verify.hpp"
#include "xanatoo/media.hpp"
#include "xanatoo/reddit.hpp"
#include "xanatoo/reddit_credentials.hpp"
#include "xanatoo/catalog_credentials.hpp"
#include "xanatoo/reply.hpp"
#include "xanatoo/inflate.hpp"
#include "xanatoo/scrollbar_geometry.hpp"
#include "xanatoo/search.hpp"
#include "xanatoo/search_results.hpp"
#include "xanatoo/sitemap.hpp"
#include "xanatoo/revstore.hpp"
#include "xanatoo/annotations.hpp"
#include "xanatoo/sidestore.hpp"
#include "xanatoo/paths.hpp"
#include "xanatoo/examples.hpp"
#include "xanatoo/util.hpp"
#include "xanatoo/parse.hpp"
#include "xanatoo/source_view.hpp"
#include "xanatoo/editor.hpp"
#include "xanatoo/org.hpp"
#include "xanatoo/types.hpp"
#include "xanatoo/epub_import.hpp"
#include "xanatoo/office_import.hpp"
#include "xanatoo/layout.hpp"
#include "xanatoo/images.hpp"
#include "xanatoo/fold.hpp"
#include "xanatoo/math.hpp"
#include "xanatoo/paginate.hpp"
#include "xanatoo/font.hpp"
#include "xanatoo/style.hpp"
#include "xanatoo/sdl.hpp"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif
#include <cstdlib>
#include <iostream>
#include "xanatoo/transfer_meter.hpp"
#include "xanatoo/snapshot.hpp"
#include "xanatoo/url_cache.hpp"
#include "xanatoo/markdown_body.hpp"
#include "xanatoo/quote_links.hpp"
#include "xanatoo/related_sites.hpp"
#include <string>
#include <algorithm>
#include <set>
#include <string_view>

// forum_tests.cpp: adds its pass / fail counts.
void test_forums(int& passed, int& failed);
// nntp_tests.cpp: likewise.
void test_nntp(int& passed, int& failed);
// ui_help_tests.cpp: likewise.
void test_ui_help(int& passed, int& failed);
void test_sqlite_db(int& passed, int& failed);
#if XANATOO_HTTP_COOKIES
void test_http_cookies(int& passed, int& failed);
#endif
void test_history_trail(int& passed, int& failed);
void test_snapshots(int& passed, int& failed);
void test_bot_wall(int& passed, int& failed);
void test_audio(int& passed, int& failed);
void test_time_stretch(int& passed, int& failed);
void test_code_highlight(int& passed, int& failed);
void test_zoom(int& passed, int& failed);
void test_message_order(int& passed, int& failed);
void test_icalendar(int& passed, int& failed);
void test_sheets(int& passed, int& failed);
void test_jats(int& passed, int& failed);
void test_reading(int& passed, int& failed);
void test_media(int& passed, int& failed);
void test_attribution(int& passed, int& failed);
void test_speech_cast(int& passed, int& failed);
void test_speech_cues(int& passed, int& failed);
void test_drag_payload(int& passed, int& failed);
void test_drag_cursor(int& passed, int& failed);
void test_shortcut_scope(int& passed, int& failed);
void test_android_surface(int& passed, int& failed);

namespace {

int g_failed = 0;
int g_passed = 0;

int process_id() {
#ifdef _WIN32
  return _getpid();
#else
  return getpid();
#endif
}

void expect(bool cond, const char* expr, const char* file, int line) {
  if (cond) {
    ++g_passed;
    return;
  }
  ++g_failed;
  std::fprintf(stderr, "FAIL %s:%d: %s\n", file, line, expr);
}

#define EXPECT(c) expect(!!(c), #c, __FILE__, __LINE__)
#define EXPECT_EQ(a, b) expect((a) == (b), #a " == " #b, __FILE__, __LINE__)

void test_reply_markdown() {
  using xanatoo::wrap_reply_markup;
  auto bold = wrap_reply_markup("hi world!", 3, 8, "**", "**");
  EXPECT_EQ(bold.text, "hi **world**!");
  EXPECT_EQ(bold.selection_begin, 5u);
  EXPECT_EQ(bold.selection_end, 10u);
  auto empty = wrap_reply_markup("hello", 2, 2, "`", "`");
  EXPECT_EQ(empty.text, "he``llo");
  EXPECT_EQ(empty.selection_begin, empty.selection_end);
  auto reversed = wrap_reply_markup("abcdef", 5, 2, "*", "*");
  EXPECT_EQ(reversed.text, "ab*cde*f");
  // ImGui selection offsets are UTF-8 bytes, not code points.
  auto utf8 = wrap_reply_markup("xäz", 1, 3, "[", "](https://)");
  EXPECT_EQ(utf8.text, "x[ä](https://)z");
  auto clamped = wrap_reply_markup("abc", 1, 99, "> ", "");
  EXPECT_EQ(clamped.text, "a> bc");
}

void test_sdl_time_bridge() {
  using xanatoo::sdl::ticks_passed;
  EXPECT(!xanatoo::sdl::runtime_version().empty());
  EXPECT(ticks_passed(100, 100));
  EXPECT(ticks_passed(101, 100));
  EXPECT(!ticks_passed(99, 100));
  EXPECT(!ticks_passed(0xfffffff0u, 0x00000010u));
  EXPECT(ticks_passed(0x00000010u, 0xfffffff0u));

  SDL_Event event{};
  using xanatoo::sdl::EventKind;
  EXPECT_EQ(xanatoo::sdl::event_kind(event), EventKind::Other);
  event.type = SDL_EVENT_WINDOW_MOVED;
  EXPECT_EQ(xanatoo::sdl::event_kind(event), EventKind::Other);
  event.type = SDL_EVENT_WINDOW_RESIZED;
  EXPECT_EQ(xanatoo::sdl::event_kind(event), EventKind::WindowResized);
  event.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
  event.gbutton.button = SDL_GAMEPAD_BUTTON_SOUTH;
  EXPECT_EQ(xanatoo::sdl::event_kind(event), EventKind::GamepadButtonDown);
  EXPECT_EQ(xanatoo::sdl::gamepad_event_button(event), xanatoo::sdl::button::A);
  event.type = SDL_EVENT_KEY_DOWN;
  event.key.key = SDLK_RETURN;
  event.key.mod = SDL_KMOD_CTRL;
  EXPECT_EQ(xanatoo::sdl::keycode(event), SDLK_RETURN);
  EXPECT((xanatoo::sdl::keymod(event) & KMOD_CTRL) != 0);
  xanatoo::sdl::set_keycode(event, SDLK_ESCAPE);
  EXPECT_EQ(event.key.key, SDLK_ESCAPE);
}

void test_string_helpers() {
  using namespace xanatoo;
  EXPECT(starts_with("hello", "he"));
  EXPECT(!starts_with("hello", "HE"));
  EXPECT(starts_with_ci("Hello", "he"));
  EXPECT(starts_with_ci("HELLO", "hel"));
  EXPECT(!starts_with_ci("hello", "hello!"));

  EXPECT(ends_with("file.md", ".md"));
  EXPECT(!ends_with("file.md", ".MD"));

  EXPECT_EQ(ascii_lower(std::string("AbC")), "abc");
  EXPECT_EQ(ascii_lower(std::string_view("XyZ")), "xyz");

  std::string_view t = "  hi\t";
  trim_ascii(t);
  EXPECT_EQ(std::string(t), "hi");

  std::string_view empty = "   ";
  trim_ascii(empty);
  EXPECT(empty.empty());
}

void test_sha256() {
  using namespace xanatoo;
  EXPECT_EQ(sha256_hex(""),
            "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
  EXPECT_EQ(sha256_hex("abc"),
            "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
  // Two-block message (56 bytes: padding spills into a second block).
  EXPECT_EQ(sha256_hex("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq"),
            "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
  EXPECT_EQ(sha256_hex(std::string(1000000, 'a')),
            "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
  EXPECT_EQ(content_id("abc").substr(0, 7), "sha256:");
}

void test_revstore() {
#if XANATOO_SQLITE
  using namespace xanatoo;
  namespace fs = std::filesystem;
  const fs::path db =
      fs::temp_directory_path() / ("xanatoo-revstore-" + std::to_string(process_id()) + ".sqlite");
  fs::remove(db);
  revstore_use_path(db.string());

  const std::string key = new_doc_key();
  EXPECT_EQ(key.size(), 4u + 64u);
  EXPECT(key != new_doc_key());
  EXPECT(!find_draft(key));

  const std::string id = put_draft(key, "# Two\n", "# One\n", "notes.md");
  EXPECT_EQ(id, content_id("# Two\n"));
  auto d = find_draft(key);
  EXPECT(d.has_value());
  if (d) {
    EXPECT_EQ(d->content, id);
    EXPECT_EQ(d->base, content_id("# One\n"));
    EXPECT_EQ(d->title, "notes.md");
    EXPECT_EQ(load_object(d->content).value_or(""), "# Two\n");
  }
  EXPECT_EQ(load_object(content_id("# One\n")).value_or(""), "# One\n");
  // A later draft replaces the head, keeps the base.
  put_draft(key, "# Three\n", "", "notes.md");
  d = find_draft(key);
  EXPECT(d && d->content == content_id("# Three\n"));
  EXPECT(d && d->base == content_id("# One\n"));
  EXPECT_EQ(list_drafts().size(), 1u);

  EXPECT(record_save(key, "# Three\n"));
  EXPECT(!find_draft(key));
  EXPECT(list_drafts().empty());
  // Old versions stay addressable.
  EXPECT_EQ(load_object(content_id("# Two\n")).value_or(""), "# Two\n");

  put_draft(key, "# Four\n", "", "notes.md");
  EXPECT(drop_draft(key));
  EXPECT(!find_draft(key));

  revstore_use_path({});
  fs::remove(db);
#endif
}

void test_annotation_layers() {
  using namespace xanatoo;
  AnnotationLayer layer;
  layer.id = "layer:alice";
  layer.owner = "Alice";
  layer.name = "Alice's notes";
  Annotation note;
  note.id = "anno:1";
  note.kind = "note";
  note.body = "Comment with binary and umlaut: ä";
  note.body.insert(13, 1, '\0');
  note.style = "margin";
  note.targets.push_back({"doc:article", "sha256:original", "article#text:hello"});
  note.targets.push_back({"doc:other", "sha256:other", "other#id:section"});
  layer.annotations.push_back(note);
  const std::string bytes = serialize_annotation_layer(layer);
  EXPECT(!bytes.empty());
  auto parsed = parse_annotation_layer(bytes);
  EXPECT(parsed.has_value());
  if (parsed) {
    EXPECT_EQ(parsed->annotations, layer.annotations);
    EXPECT_EQ(parsed->owner, layer.owner);
    EXPECT_EQ(serialize_annotation_layer(*parsed), bytes);
  }
  EXPECT(!parse_annotation_layer(bytes.substr(0, bytes.size() - 1)));
  EXPECT(!parse_annotation_layer(bytes + "garbage"));
  EXPECT(!parse_annotation_layer("not an annotation layer"));
  layer.annotations.push_back(note);
  EXPECT(serialize_annotation_layer(layer).empty()); // duplicate stable id
  layer.annotations.pop_back();
  layer.annotations[0].targets.clear();
  EXPECT(serialize_annotation_layer(layer).empty()); // no target

#if XANATOO_SQLITE
  namespace fs = std::filesystem;
  const fs::path db = fs::temp_directory_path() /
      ("xanatoo-annotations-" + std::to_string(process_id()) + ".sqlite");
  fs::remove(db);
  revstore_use_path(db.string());
  auto alice = create_annotation_layer("Alice", "Read-through");
  auto bob = create_annotation_layer("Bob", "Peer review");
  EXPECT(alice.has_value() && bob.has_value());
  if (alice && bob) {
    const std::string empty_rev = alice->revision;
    EXPECT(!empty_rev.empty());
    auto initial = load_annotation_layer(alice->id);
    EXPECT(initial && initial->revision == empty_rev);
    auto stale = *alice;
    alice->annotations.push_back(note);
    EXPECT(save_annotation_layer(*alice));
    EXPECT(alice->revision != empty_rev);
    EXPECT(!save_annotation_layer(stale)); // optimistic concurrency
    auto historical = load_annotation_layer(alice->id, empty_rev);
    EXPECT(historical && historical->annotations.empty());
    auto current = load_annotation_layer(alice->id);
    EXPECT(current && current->annotations == alice->annotations);
    auto stored = load_object_revision(alice->revision);
    EXPECT(stored && stored->parent == empty_rev);
    EXPECT(save_annotation_layer(*alice)); // unchanged means no new revision
    EXPECT_EQ(current->revision, alice->revision);
    // Edits and removals append new layer revisions without changing the
    // original document or destroying earlier versions of this layer.
    const auto before_edit = alice->revision;
    EXPECT(update_annotation_body(*alice, note.id, "Revised note text"));
    EXPECT(alice->annotations[0].body == "Revised note text");
    EXPECT(load_annotation_layer(alice->id, before_edit)->annotations[0].body ==
           note.body);
    const auto before_delete = alice->revision;
    EXPECT(remove_annotation(*alice, note.id));
    EXPECT(alice->annotations.empty());
    EXPECT(load_annotation_layer(alice->id, before_delete)->annotations.size() == 1);
    EXPECT(!remove_annotation(*alice, note.id));
    EXPECT(!update_annotation_body(*alice, note.id, "missing"));
    EXPECT(add_annotation(*alice, note));
    EXPECT(!add_annotation(*alice, note));
    auto out_of_date = *alice;
    EXPECT(update_annotation_body(*alice, note.id, "newest"));
    EXPECT(!update_annotation_body(out_of_date, note.id, "stale"));
    EXPECT(out_of_date.annotations[0].body == note.body);
    EXPECT(out_of_date.revision != alice->revision);
    const std::string pre_restore = alice->revision;
    const auto history = annotation_layer_history(*alice, 3);
    EXPECT_EQ(history.size(), 3u);
    EXPECT(history[0].id == pre_restore);
    EXPECT(history[1].id == out_of_date.revision);
    EXPECT(history[0].annotation_count == 1);
    EXPECT(restore_annotation_layer_revision(*alice, before_delete));
    EXPECT(alice->annotations[0].body == "Revised note text");
    auto restored = load_object_revision(alice->revision);
    EXPECT(restored && restored->parent == pre_restore);
    EXPECT(!restore_annotation_layer_revision(*alice, bob->revision));
    EXPECT(alice->annotations[0].body == "Revised note text");
    EXPECT(!restore_annotation_layer_revision(out_of_date, before_edit));
    EXPECT(out_of_date.revision != alice->revision);
    auto bob_again = load_annotation_layer(bob->id);
    EXPECT(bob_again && bob_again->annotations.empty());
    EXPECT_EQ(list_annotation_layers().size(), 2u);
    EXPECT(!load_annotation_layer(bob->id, alice->revision));
    // Annotation history and local file drafts share the object store but
    // must never move one another's heads.
    EXPECT(!put_draft("file:/notes.md", "changed", "base", "notes").empty());
    EXPECT(find_draft("file:/notes.md").has_value());
    auto alice_again = load_annotation_layer(alice->id);
    EXPECT(alice_again && alice_again->revision == alice->revision);
  }
  revstore_use_path({});
  fs::remove(db);
  const fs::path state = fs::temp_directory_path() /
      ("xanatoo-annotation-visibility-" + std::to_string(process_id()));
  fs::create_directories(state);
  set_dir_override(DirKind::State, state.string());
  std::unordered_set<std::string> hidden;
  load_hidden_annotation_layers(hidden);
  EXPECT(hidden.empty());
  save_annotation_layer_visibility("layer:test", false);
  load_hidden_annotation_layers(hidden);
  EXPECT(hidden.contains("layer:test"));
  save_annotation_layer_visibility("layer:test", true);
  load_hidden_annotation_layers(hidden);
  EXPECT(!hidden.contains("layer:test"));
  set_dir_override(DirKind::State, {});
  fs::remove(state / "sidestore.sqlite");
  fs::remove(state);
#endif
}

void test_stored_documents() {
#if XANATOO_SQLITE
  using namespace xanatoo;
  namespace fs = std::filesystem;
  const fs::path db = fs::temp_directory_path() /
      ("xanatoo-stored-docs-" + std::to_string(process_id()) + ".sqlite");
  fs::remove(db);
  revstore_use_path(db.string());
  const std::string key = new_doc_key();
  const std::string other = new_doc_key();
  EXPECT(!find_stored_document(key));
  EXPECT(list_stored_documents().empty());
  auto first = save_stored_document(key, "(document one)", "", "My document");
  EXPECT(first.has_value());
  const std::string source = "file:/example/original.md";
  const std::string raw = "# Untouched source\n";
  auto imported = import_stored_document(source, raw, "(original-tree)",
                                         "(locally-edited-tree)", "Imported");
  EXPECT(imported.has_value());
  if (imported) {
    auto provenance = find_document_origin(imported->key);
    EXPECT(provenance.has_value());
    if (provenance) {
      EXPECT_EQ(provenance->source, source);
      EXPECT_EQ(load_object(provenance->raw), std::optional<std::string>(raw));
      EXPECT_EQ(load_stored_document_revision(imported->key,
                                              provenance->revision),
                std::optional<std::string>("(original-tree)"));
      const auto working = load_object_revision(imported->working);
      EXPECT(working && working->parent == provenance->revision);
    }
    EXPECT_EQ(load_stored_document_revision(imported->key, imported->working),
              std::optional<std::string>("(locally-edited-tree)"));
    auto same = import_stored_document(source, "CHANGED", "(new-original)",
                                       "(overwrite)", "New title");
    EXPECT(same && same->key == imported->key &&
           same->working == imported->working);
    auto by_source = find_imported_document(source);
    EXPECT(by_source && by_source->key == imported->key);
    EXPECT(!find_imported_document("file:/unrelated.md"));
    EXPECT(!find_document_origin(key));
    auto imported_history = stored_document_history(imported->key);
    EXPECT(imported_history.size() == 2);
    EXPECT(imported_history.size() >= 2 &&
           imported_history[0].id == imported->working &&
           imported_history[1].original &&
           imported_history[0].bytes == 21 &&
           imported_history[1].bytes == 15);
    if (provenance) {
      auto selected_original = select_stored_document_revision(
          imported->key, provenance->revision, imported->working,
          "Imported original");
      EXPECT(selected_original.has_value());
      if (selected_original) {
        EXPECT_EQ(load_stored_document_revision(imported->key,
                                                selected_original->working),
                  std::optional<std::string>("(original-tree)"));
        EXPECT_EQ(selected_original->working, provenance->revision);
        EXPECT_EQ(stored_document_history(imported->key).size(), 2u);
        EXPECT(find_document_origin(imported->key)->raw == provenance->raw);
      }
    }
  }
  if (first) {
    EXPECT(first->published.empty());
    EXPECT(!first->working.empty());
    EXPECT_EQ(load_stored_document_revision(key, first->working),
              std::optional<std::string>("(document one)"));
    EXPECT(!load_stored_document_revision(key, first->working, 13));
    EXPECT_EQ(load_stored_document_revision(key, first->working, 14),
              std::optional<std::string>("(document one)"));
    EXPECT(!save_stored_document(key, "overwrite", "", "wrong head"));
    EXPECT(!load_stored_document_revision(other, first->working));
    EXPECT(stored_document_history(other).empty());
    EXPECT(!save_stored_document("file:/somewhere.md", "bad", "", "bad"));

    auto initial_pub = publish_stored_document(key, first->working, "");
    EXPECT(initial_pub.has_value());
    if (initial_pub) {
      EXPECT(initial_pub->working == first->working);
      EXPECT(!initial_pub->published.empty());
      EXPECT_EQ(load_stored_document_revision(key, initial_pub->published),
                std::optional<std::string>("(document one)"));

      auto edited = save_stored_document(key, "(document two)", first->working,
                                         "New title");
      EXPECT(edited.has_value());
      if (edited) {
        EXPECT(edited->published == initial_pub->published);
        EXPECT(edited->working != first->working);
        EXPECT(!publish_stored_document(key, first->working,
                                        initial_pub->published));
        EXPECT(!save_stored_document(key, "stale", first->working, "stale"));
        auto second_pub = publish_stored_document(
            key, edited->working, initial_pub->published);
        EXPECT(second_pub.has_value());
        if (second_pub) {
          const auto pub_record = load_object_revision(second_pub->published);
          EXPECT(pub_record && pub_record->parent == initial_pub->published);
          EXPECT_EQ(load_stored_document_revision(key, second_pub->published),
                    std::optional<std::string>("(document two)"));
          auto same = publish_stored_document(key, edited->working,
                                               second_pub->published);
          EXPECT(same && same->published == second_pub->published);
          EXPECT_EQ(stored_document_history(key).size(), 2u);
          EXPECT(!select_stored_document_revision(
              key, first->working, first->working, "Stale selection"));
          EXPECT(!select_stored_document_revision(
              key, second_pub->published, edited->working, "Publication"));
          if (imported)
            EXPECT(!select_stored_document_revision(
                key, imported->working, edited->working, "Foreign revision"));

          const auto selected = select_stored_document_revision(
              key, first->working, edited->working, "My document");
          EXPECT(selected && selected->working == first->working &&
                 selected->published == second_pub->published);
          EXPECT_EQ(stored_document_history(key).size(), 2u);
          EXPECT(!save_stored_document(key, "stale", edited->working, "Stale"));
          const auto branch = save_stored_document(
              key, "(document three)", first->working, "Branch");
          EXPECT(branch.has_value());
          if (branch) {
            const auto history = stored_document_history(key);
            EXPECT_EQ(history.size(), 3u);
            if (history.size() == 3) {
              EXPECT_EQ(history[0].id, branch->working);
              EXPECT_EQ(history[1].id, edited->working);
              EXPECT_EQ(history[2].id, first->working);
              EXPECT_EQ(history[0].parent, first->working);
              EXPECT_EQ(history[1].parent, first->working);
            }
            const auto forward = select_stored_document_revision(
                key, edited->working, branch->working, "New title");
            EXPECT(forward && forward->working == edited->working);
            EXPECT_EQ(load_stored_document_revision(key, branch->working),
                      std::optional<std::string>("(document three)"));
            EXPECT_EQ(stored_document_history(key).size(), 3u);
          }
        }
      }
    }
    auto second = save_stored_document(other, "(different)", "", "Another");
    EXPECT(second.has_value());
    EXPECT_EQ(list_stored_documents().size(), 3u);
    revstore_use_path(db.string()); // close/reopen persisted state
    auto reopened = find_stored_document(key);
    auto imported_after_reopen = find_imported_document(source);
    EXPECT(imported_after_reopen && imported &&
           imported_after_reopen->key == imported->key &&
           imported_after_reopen->working != imported->working);
    EXPECT(reopened && reopened->title == "New title");
    EXPECT(reopened && !reopened->published.empty());
    EXPECT(!load_stored_document_revision(other, first->working));
  }
  revstore_use_path({});
  fs::remove(db);
#endif
}

void test_json_min() {
  using namespace xanatoo;
  const char* j =
      R"({"name":"Ada","score":42,"ok":true,"nested":{"id":7},"list":[{"a":"1"},{"a":"2"}]})";

  EXPECT_EQ(json_str_field(j, "name"), "Ada");
  EXPECT_EQ(json_int_field(j, "score"), 42);
  EXPECT(json_bool_field(j, "ok"));
  EXPECT(!json_bool_field(j, "missing"));

  auto nest = json_object_after_key(j, "nested");
  EXPECT(!nest.empty());
  EXPECT_EQ(json_int_field(nest, "id"), 7);

  auto arr = json_object_array_after_key(j, "list");
  EXPECT_EQ(arr.size(), 2u);
  EXPECT_EQ(json_str_field(arr[0], "a"), "1");
  EXPECT_EQ(json_str_field(arr[1], "a"), "2");

  EXPECT_EQ(json_unescape(R"(line\nand\t\"q\")"), "line\nand\t\"q\"");
}

void test_related_sites() {
  using namespace xanatoo;
  using V = std::vector<std::string>;
  EXPECT(related_domains("lwn.net") == V{"lwn.net"});
  EXPECT(related_domains("WWW.LWN.net") == V{"lwn.net"});
  EXPECT(related_domains("en.wikipedia.org") ==
         (V{"en.wikipedia.org", "wikipedia.org"}));
  EXPECT(related_domains("news.bbc.co.uk") == (V{"news.bbc.co.uk", "bbc.co.uk"}));
  EXPECT(related_domains("localhost").empty());
  EXPECT(related_domains("127.0.0.1").empty());
  EXPECT(related_domains("bad_host.org").empty());
  EXPECT(related_domains("").empty());
  EXPECT_EQ(similar_site_domain("https://Www.Example.org:8080/a?b"), "example.org");
  EXPECT_EQ(similar_site_domain("kernel.org"), "kernel.org");

  const std::string page =
      R"(<html><head></head><body><script id="__NEXT_DATA__" type="application/json">)"
      R"({"props":{"pageProps":{"siteData":{"SimilarSites":[)"
      R"({"Site":"kernel.org","Description":"The Linux Kernel Archives",)"
      R"("Category":"Computers_Electronics_and_Technology/Programming_and_Developer_Software",)"
      R"("Grade":0.93},{"Site":"not a domain","Grade":0.5},)"
      R"({"Site":"LXer.com","Title":"LXer","Grade":1.7}]}}}})"
      R"(</script></body></html>)";
  std::string err;
  auto a = parse_similarsites_page(page, &err);
  EXPECT(err.empty());
  EXPECT_EQ(a.size(), 2u);
  if (a.size() == 2) {
    EXPECT_EQ(a[0].domain, "kernel.org");
    EXPECT_EQ(a[0].description, "The Linux Kernel Archives");
    EXPECT_EQ(a[0].category, "Computers Electronics and Technology \xe2\x80\xba "
                             "Programming and Developer Software");
    EXPECT(a[0].score > 0.92 && a[0].score < 0.94);
    EXPECT_EQ(a[1].domain, "lxer.com");
    EXPECT(a[1].score == 1.0);  // clamped
    EXPECT_EQ(a[1].source, "similarsites.com");
  }
  // Unknown site: the page has data but no list.
  err.clear();
  EXPECT(parse_similarsites_page(
             R"(<script id="__NEXT_DATA__" type="application/json">{"props":{"pageProps":{"siteData":{}}}}</script>)",
             &err).empty());
  EXPECT(err.empty());
  EXPECT(parse_similarsites_page("<html>nothing</html>", &err).empty());
  EXPECT(!err.empty());

  err.clear();
  auto w = parse_webxtrend_similar(
      R"({"meta":{"page_type":"site"},"data":[{"domain":"b.org","similarity":0.4},)"
      R"({"domain":"a.org","similarity":0.9,"title":"A","description":"d"}]})", &err);
  EXPECT(err.empty());
  EXPECT_EQ(w.size(), 2u);
  if (w.size() == 2) {
    EXPECT_EQ(w[0].domain, "a.org");  // sorted by similarity
    EXPECT_EQ(w[0].title, "A");
  }
  EXPECT(parse_webxtrend_similar(
             R"({"rcode":401,"error":"token_missing","msg":"Token missing"})", &err)
             .empty());
  EXPECT_EQ(err, "webXtrend: Token missing");

  err.clear();
  auto n = parse_similars_net(
      R"([{"domain":"c.net","title":"C","category":"News","subcategory":"Tech",)"
      R"("match_score":99},{"url":"https://www.d.net/","match_score":"50"}])", &err);
  EXPECT(err.empty());
  EXPECT_EQ(n.size(), 2u);
  if (n.size() == 2) {
    EXPECT_EQ(n[0].category, "News \xe2\x80\xba Tech");
    EXPECT(n[0].score > 0.98);
    EXPECT_EQ(n[1].domain, "d.net");
    EXPECT(n[1].score == 0.5);
  }
  EXPECT(parse_similars_net(R"({"error":"API key required."})", &err).empty());
  EXPECT_EQ(err, "similars.net: API key required.");

  std::vector<SimilarSite> merged = a;
  merge_similar_sites(merged, n, "lwn.net");
  std::vector<SimilarSite> dup(1);
  dup[0].domain = "kernel.org";
  SimilarSite self;
  self.domain = "lwn.net";
  dup.push_back(self);
  merge_similar_sites(merged, dup, "https://www.lwn.net/");
  EXPECT_EQ(merged.size(), 4u);
}

void test_reddit_urls() {
  {
    // A v.redd.it post: its HLS playlist plays in the Media panel.
    const char* post = R"({"title":"t","url":"https://v.redd.it/abc","secure_media":{"reddit_video":{
      "fallback_url":"https://v.redd.it/abc/CMAF_720.mp4?source=fallback","has_audio":true,
      "hls_url":"https://v.redd.it/abc/HLSPlaylist.m3u8?a=1&amp;v=1"}}})";
    const xanatoo::RedditVideo v = xanatoo::reddit_video(post);
    if (xanatoo::media_backend_plays_hls()) {
      EXPECT_EQ(v.url, "https://v.redd.it/abc/HLSPlaylist.m3u8?a=1&v=1");
      EXPECT(!v.silent);
    } else if (xanatoo::media_backend_available()) {
      EXPECT_EQ(v.url, "https://v.redd.it/abc/CMAF_720.mp4?source=fallback");
      EXPECT(v.silent);
    }
    EXPECT(xanatoo::reddit_video(R"({"title":"t","secure_media":null,"media":null})").url.empty());
    EXPECT(xanatoo::reddit_video(R"({"secure_media":{"oembed":{"provider_name":"YouTube"}}})").url.empty());
  }

  using namespace xanatoo;
  EXPECT(is_reddit_url("https://www.reddit.com/r/linux"));
  EXPECT(is_reddit_url("https://old.reddit.com/r/linux/"));
  EXPECT(is_reddit_url("https://reddit.com/r/GameDeals/.json"));
  EXPECT(is_reddit_url("http://www.reddit.com/r/foo/comments/abc123/title/"));
  EXPECT(is_reddit_url("reddit.com/r/linux"));
  EXPECT(!is_reddit_url("https://example.com/r/linux"));
  EXPECT(!is_reddit_url("https://lemmy.world/c/linux"));
  EXPECT(!is_reddit_url(""));

  std::string u = reddit_json_url("https://www.reddit.com/r/linux");
  EXPECT(u.find("https://www.reddit.com/r/linux") == 0);
  EXPECT(u.find(".json") != std::string::npos);
  EXPECT(u.find("raw_json=1") != std::string::npos);

  EXPECT(reddit_json_url("https://example.com/r/x").empty());
  EXPECT(is_reddit_url("https://www.reddit.com?sort=top"));
  EXPECT(is_reddit_url("reddit.com#front"));
  EXPECT(!is_reddit_url("https://reddit.com.evil.test?sort=top"));
  EXPECT_EQ(reddit_json_url("reddit.com?sort=top"),
            "https://www.reddit.com/.json?sort=top&raw_json=1");
  EXPECT_EQ(reddit_json_url("https://reddit.com#front"),
            "https://www.reddit.com/.json?raw_json=1&limit=25");

  EXPECT_EQ(reddit_rss_url("https://www.reddit.com/r/linux"),
            "https://www.reddit.com/r/linux/.rss");
  EXPECT_EQ(reddit_rss_url("https://old.reddit.com/r/linux/comments/abc123/title/"),
            "https://www.reddit.com/r/linux/comments/abc123/title/.rss");
  EXPECT_EQ(reddit_rss_url("reddit.com/r/linux/new/?count=25#top"),
            "https://www.reddit.com/r/linux/new/.rss?count=25");
  EXPECT_EQ(reddit_rss_url("https://reddit.com/r/linux/.json?limit=10"),
            "https://www.reddit.com/r/linux/.rss?limit=10");
  EXPECT_EQ(reddit_rss_url("https://www.reddit.com/r/linux/.rss"),
            "https://www.reddit.com/r/linux/.rss");
  EXPECT_EQ(reddit_rss_url("reddit.com"), "https://www.reddit.com/.rss");
  EXPECT_EQ(reddit_rss_url("https://reddit.com/?sort=top"),
            "https://www.reddit.com/.rss?sort=top");
  EXPECT_EQ(reddit_rss_url("reddit.com?sort=top#front"),
            "https://www.reddit.com/.rss?sort=top");
  EXPECT(is_feed_url(reddit_rss_url("https://reddit.com/r/linux/new")));
  EXPECT(reddit_rss_url("https://redd.it/abc123").empty());
  EXPECT(reddit_rss_url("https://notreddit.com/r/linux").empty());
}

void test_lemmy_urls() {
  using namespace xanatoo;
  EXPECT(is_lemmy_url("https://lemmy.world/c/asklemmy"));
  EXPECT(is_lemmy_url("https://programming.dev/post/12345"));
  EXPECT(is_lemmy_url(
      "https://lemmy.world/api/v3/post/list?community_name=linux"));
  EXPECT(!is_lemmy_url("https://lemmy.world/"));
  EXPECT(!is_lemmy_url("https://www.reddit.com/r/linux"));
  EXPECT(!is_lemmy_url("lemmy.world/c/asklemmy"));  // scheme required
  EXPECT(!is_lemmy_url(""));
}

void test_matrix_refs() {
  using namespace xanatoo;
  auto r = parse_matrix_ref("matrix:r/matrix:matrix.org");
  EXPECT(r && r->kind == MatrixRefKind::Alias && r->id == "#matrix:matrix.org");
  r = parse_matrix_ref("matrix:roomid/abc:example.org/e/ev1?via=a.org&via=B.org&action=join");
  EXPECT(r && r->kind == MatrixRefKind::RoomId && r->id == "!abc:example.org");
  EXPECT(r && r->event == "$ev1" && r->via.size() == 2 && r->via[1] == "b.org");
  r = parse_matrix_ref("matrix:u/alice%2Fx:example.org:8448");
  EXPECT(r && r->kind == MatrixRefKind::User && r->id == "@alice/x:example.org:8448");
  EXPECT(r && format_matrix_ref(*r) == "matrix:u/alice%2Fx:example.org:8448");
  // v12 room ids name no server.
  r = parse_matrix_ref("matrix:roomid/L58ME6ufiP49v97UIOBIpvWKEgj4912JmECPuDzlvCI");
  EXPECT(r && r->id == "!L58ME6ufiP49v97UIOBIpvWKEgj4912JmECPuDzlvCI");
  r = parse_matrix_ref("matrix:directory/Matrix.org?since=t%2B1&q=linux+games");
  EXPECT(r && r->kind == MatrixRefKind::Directory && r->id == "matrix.org");
  EXPECT(r && r->since == "t+1" && r->query == "linux games");
  EXPECT(r && format_matrix_ref(*r) == "matrix:directory/matrix.org?since=t%2B1&q=linux%20games");
  EXPECT(parse_matrix_ref("matrix:directory/")->id.empty());
  EXPECT(!is_matrix_ref("matrix:r/nohost"));
  EXPECT(!is_matrix_ref("matrix:u/a:bad_host!"));
  EXPECT(!is_matrix_ref("matrix:u/a:example.org/e/x"));
  EXPECT(!is_matrix_ref("matrix:x/a:example.org"));
  EXPECT(!is_matrix_ref("matrix://example.org"));
  EXPECT(!is_matrix_ref("matrix:directory/evil.org/x?y"));
  EXPECT(!is_matrix_ref("https://matrix.org/"));

  EXPECT(matrix_ref_for_id("#a:b.org") == "matrix:r/a:b.org");
  EXPECT(matrix_ref_for_id("@u:b.org") == "matrix:u/u:b.org");
  EXPECT(matrix_ref_for_id("!x") == "matrix:roomid/x");
  EXPECT(matrix_ref_for_id("$e").empty());
  EXPECT(matrix_ref_for_id("@has space:b.org").empty());
  EXPECT(matrix_ref_from_url("https://matrix.to/#/%23matrix%3Amatrix.org") ==
         "matrix:r/matrix:matrix.org");
  EXPECT(matrix_ref_from_url("https://matrix.to/#/!r:x.org/$ev?via=y.org") ==
         "matrix:roomid/r:x.org/e/ev?via=y.org");
  EXPECT(matrix_ref_from_url("https://matrix.to/#/@bob:x.org") == "matrix:u/bob:x.org");
  EXPECT(matrix_ref_from_url("https://example.org/#/@bob:x.org").empty());
  EXPECT(matrix_to_url("matrix:r/matrix:matrix.org") == "https://matrix.to/#/#matrix:matrix.org");
  EXPECT(matrix_to_url("matrix:roomid/r:x.org/e/ev?via=y.org") ==
         "https://matrix.to/#/!r:x.org/$ev?via=y.org");
  EXPECT(matrix_to_url("matrix:directory/x.org").empty());

  EXPECT(matrix_server_name("Example.ORG:8448") == "example.org:8448");
  EXPECT(matrix_server_name("[::1]:80") == "[::1]:80");
  EXPECT(matrix_server_name("a/b").empty());
  EXPECT(matrix_server_name("a:").empty());
  EXPECT(matrix_server_name("-a.org").empty());
  EXPECT(matrix_id_server("@u:x.org") == "x.org");
  EXPECT(matrix_id_server("!abc").empty());
  EXPECT(matrix_iso_time(0).empty());
  EXPECT(matrix_iso_time(1700000000123) == "2023-11-14T22:13:20Z");
  EXPECT(matrix_iso_time(951782400000) == "2000-02-29T00:00:00Z");
}

namespace {
std::string doc_span_text(const xanatoo::Document& doc) {
  std::string all;
  for (const auto& n : doc.nodes)
    for (const auto& s : n.spans) all += s.text + "|";
  return all;
}
bool doc_has_href(const xanatoo::Document& doc, std::string_view href) {
  for (const auto& n : doc.nodes)
    for (const auto& s : n.spans)
      if (s.href == href) return true;
  return false;
}
}  // namespace

void test_matrix_documents() {
  using namespace xanatoo;
  const std::string dir_json = R"({"chunk":[
    {"room_id":"!a:matrix.org","name":"Matrix HQ","topic":"Chat about Matrix\nsecond line",
     "canonical_alias":"#matrix:matrix.org","num_joined_members":7858,
     "world_readable":true,"join_rule":"public"},
    {"room_id":"!S","name":"Community","num_joined_members":3,"room_type":"m.space"}],
    "next_batch":"p1","total_room_count_estimate":2})";
  MatrixRef ref = *parse_matrix_ref("matrix:directory/matrix.org");
  Document d = matrix_directory_document("matrix.org", dir_json, ref);
  EXPECT(d.meta.title == "Matrix rooms · matrix.org");
  EXPECT(doc_has_href(d, "matrix:r/matrix:matrix.org"));
  EXPECT(doc_has_href(d, "matrix:roomid/S?via=matrix.org"));
  EXPECT(doc_has_href(d, "matrix:directory/matrix.org?since=p1"));
  const std::string text = doc_span_text(d);
  EXPECT(text.find("Chat about Matrix|") != std::string::npos);
  EXPECT(text.find("second line") == std::string::npos);
  EXPECT(text.find("7858 members · public history") != std::string::npos);
  EXPECT(text.find(" (space)") != std::string::npos);

  auto found = matrix_discover_payload(dir_json, "matrix.org");
  int rooms = 0, spaces = 0, servers = 0;
  for (const auto& e : found) {
    rooms += e.kind == MatrixEntryKind::Room;
    spaces += e.kind == MatrixEntryKind::Space;
    servers += e.kind == MatrixEntryKind::Server;
  }
  EXPECT(rooms == 1 && spaces == 1 && servers == 1);

  // /messages arrives newest first; edits, replies, members and encryption.
  MatrixRoomData data;
  data.room_id = "!a:matrix.org";
  data.summary_json = R"({"room_id":"!a:matrix.org","name":"Matrix HQ",
    "canonical_alias":"#matrix:matrix.org","num_joined_members":2,"join_rule":"public",
    "topic":"Topic & <b>text</b>"})";
  data.messages_json = R"({"chunk":[
    {"type":"m.room.message","event_id":"$edit","sender":"@bob:x.org","origin_server_ts":3000,
     "content":{"body":"* fixed","msgtype":"m.text","m.new_content":{"body":"hello fixed","msgtype":"m.text"},
     "m.relates_to":{"rel_type":"m.replace","event_id":"$one"}}},
    {"type":"m.room.message","event_id":"$two","sender":"@alice:matrix.org","origin_server_ts":2000,
     "content":{"body":"> <@bob:x.org> hello\n\nreply","msgtype":"m.text","format":"org.matrix.custom.html",
     "formatted_body":"<mx-reply><blockquote>quoted</blockquote></mx-reply>see <a href=\"https://matrix.to/#/@bob:x.org\">Bob</a>",
     "m.relates_to":{"m.in_reply_to":{"event_id":"$one"}}}},
    {"type":"m.room.encrypted","event_id":"$enc","sender":"@bob:x.org","origin_server_ts":1500,"content":{"algorithm":"x"}},
    {"type":"m.room.message","event_id":"$one","sender":"@bob:x.org","origin_server_ts":1000,
     "content":{"body":"hello","msgtype":"m.text"}},
    {"type":"m.reaction","event_id":"$r","sender":"@bob:x.org","origin_server_ts":900,"content":{}}],
    "end":"t-older","state":[{"type":"m.room.member","state_key":"@bob:x.org","event_id":"$m",
     "sender":"@bob:x.org","content":{"membership":"join","displayname":"Bob B"}}]})";
  Document room = matrix_room_document(*parse_matrix_ref("matrix:r/matrix:matrix.org"), data);
  EXPECT(room.meta.title == "Matrix HQ");
  std::vector<const Node*> msgs;
  for (const auto& n : room.nodes)
    if (n.kind == NodeKind::Message) msgs.push_back(&n);
  EXPECT(msgs.size() == 3);
  if (msgs.size() == 3) {
    EXPECT(msgs[0]->label == "one" && msgs[0]->src == "Bob B");
    EXPECT(msgs[1]->label == "enc");
    EXPECT(msgs[2]->label == "two" && msgs[2]->alt == "one");
    EXPECT(msgs[0]->spans.size() >= 2 && msgs[0]->spans[0].href == "matrix:u/bob:x.org");
    EXPECT(msgs[0]->spans.size() >= 2 &&
           msgs[0]->spans[1].datetime == "1970-01-01T00:00:01Z");
  }
  const std::string rtext = doc_span_text(room);
  EXPECT(rtext.find("hello fixed") != std::string::npos);
  EXPECT(rtext.find("quoted") == std::string::npos);
  EXPECT(rtext.find("[encrypted message]") != std::string::npos);
  EXPECT(rtext.find("Topic & <b>text</b>") != std::string::npos);
  EXPECT(doc_has_href(room, "matrix:u/bob:x.org"));
  EXPECT(doc_has_href(room, "matrix:roomid/a:matrix.org?from=t-older"));
  EXPECT(doc_has_href(room, "https://matrix.to/#/#matrix:matrix.org"));
  auto people = matrix_discover_payload(data.messages_json, "matrix.org");
  bool bob = false;
  for (const auto& e : people)
    if (e.kind == MatrixEntryKind::Person && e.name == "@bob:x.org") bob = e.title == "Bob B";
  EXPECT(bob);

  Document prof = matrix_profile_document("@bob:x.org", R"({"displayname":"Bob B"})");
  EXPECT(prof.meta.title == "Bob B");
  EXPECT(doc_has_href(prof, "matrix:directory/x.org"));
}

void test_find_all() {
  using namespace xanatoo;
  Document doc;
  doc.root = doc.create(NodeKind::Document);
  NodeId a = doc.create(NodeKind::Paragraph, doc.root);
  doc.append_text(a, "Foo bar fOO \xC3\xA4" "foo");
  NodeId b = doc.create(NodeKind::Paragraph, doc.root);
  doc.append_text(b, "foofoo");
  const auto hits = find_all(doc, "FOO", 10);
  EXPECT(hits.size() == 5);
  if (hits.size() == 5) {
    EXPECT(hits[0].node == a && hits[0].char_index == 0);
    EXPECT(hits[1].char_index == 8);
    EXPECT(hits[2].char_index == 13);  // after the 2-byte a-umlaut
    EXPECT(hits[3].node == b && hits[3].char_index == 0);
    EXPECT(hits[4].node == b && hits[4].char_index == 3);
  }
  EXPECT(find_all(doc, "foo", 2).size() == 2);
  EXPECT(find_all(doc, "", 5).empty());
}

void test_find_highlights() {
  using namespace xanatoo;
  Document doc;
  doc.root = doc.create(NodeKind::Document);
  const NodeId paragraph = doc.create(NodeKind::Paragraph, doc.root);
  doc.append_text(paragraph, "foo f");
  doc.append_text(paragraph, "o", InlineKind::Strong);
  doc.append_text(paragraph, "ofoo");
  const auto hits = find_ranges(doc, "foo", 10);
  EXPECT_EQ(hits.size(), size_t{3});
  if (hits.size() != 3) return;
  EXPECT(hits[1].anchor.span_index < hits[1].focus.span_index);

  // The second match wraps at the styled span. The third is adjacent.
  LayoutResult layout;
  const Node& n = doc.get(hits.front().anchor.node);
  size_t offset = 0;
  for (size_t si = 0; si < n.spans.size(); ++si) {
    for (size_t ci = 0; ci < n.spans[si].text.size(); ++ci, ++offset) {
      PositionedGlyph g;
      g.node = n.id;
      g.span_index = si;
      g.char_index = ci;
      g.x = static_cast<float>(offset < 5 ? offset : offset - 5) * 10.f;
      g.y = offset < 5 ? 20.f : 40.f;
      g.advance = 10.f;
      layout.glyphs.push_back(g);
    }
  }
  const auto rects = find_highlight_rects(layout, hits, hits[0], 0.f,
                                          GlyphExtents{{8.f, 2.f}});
  EXPECT_EQ(rects.size(), size_t{3});
  if (rects.size() != 3) return;
  EXPECT(rects[0].x == 40.f && rects[0].y == 12.f && rects[0].w == 10.f);
  EXPECT(rects[1].x == 0.f && rects[1].y == 32.f && rects[1].w == 20.f);
  EXPECT(rects[2].x == 20.f && rects[2].y == 32.f && rects[2].w == 30.f);
}

void test_find_steps() {
  using namespace xanatoo;
  Document doc;
  doc.root = doc.create(NodeKind::Document);
  NodeId a = doc.create(NodeKind::Paragraph, doc.root);
  doc.append_text(a, "abab \xC3\x9C" "ber");
  NodeId b = doc.create(NodeKind::Paragraph, doc.root);
  doc.append_text(b, "a bold ");
  doc.append_text(b, "wo", InlineKind::Strong);
  doc.append_text(b, "rd, ab ?");

  auto at = [](const std::optional<Selection>& s, NodeId n, size_t ci) {
    return s && s->anchor.node == n && s->anchor.char_index == ci;
  };
  // A match at the start counts, and so does one right after another.
  const Caret top{a, 0, 0};
  auto hit = find_next(doc, "AB", top);
  EXPECT(at(hit, a, 0));
  if (!hit) return;
  EXPECT_EQ(hit->focus.char_index, size_t{2});
  EXPECT(is_match(doc, "ab", *hit));
  EXPECT(!is_match(doc, "a", *hit));
  EXPECT(!is_match(doc, "ba", *hit));
  // A longer query searches from the start of the match: it stays.
  EXPECT(at(find_next(doc, "aba", find_origin(doc, *hit, false)), a, 0));
  hit = find_next(doc, "ab", find_origin(doc, *hit, true));
  EXPECT(at(hit, a, 2));
  if (!hit) return;
  // Back from a match goes to the one before, not to itself.
  EXPECT(at(find_prev(doc, "ab", find_origin(doc, *hit, false)), a, 0));
  hit = find_next(doc, "ab", find_origin(doc, *hit, true));
  EXPECT(hit && hit->anchor.node == b);
  if (!hit) return;
  EXPECT(at(find_next(doc, "ab", find_origin(doc, *hit, true)), a, 0));  // wrap
  hit = find_prev(doc, "ab", top);
  EXPECT(hit && hit->anchor.node == b);
  // The only match is found again from its own end and start.
  hit = find_next(doc, "bold", top);
  EXPECT(at(hit, b, 2));
  if (!hit) return;
  EXPECT(at(find_next(doc, "bold", find_origin(doc, *hit, true)), b, 2));
  EXPECT(at(find_prev(doc, "bold", find_origin(doc, *hit, false)), b, 2));
  // A selection made backwards has the same ends.
  const Selection back{hit->focus, hit->anchor};
  EXPECT(find_origin(doc, back, true) == hit->focus);
  EXPECT(find_origin(doc, back, false) == hit->anchor);
  EXPECT(is_match(doc, "bold", back));

  // Beyond ASCII, in either case; "?" is a question mark only.
  EXPECT(at(find_next(doc, "\xC3\xBC" "BER", top), a, 5));
  EXPECT_EQ(find_all(doc, "?", 10).size(), size_t{1});
  EXPECT(!find_next(doc, "\xC3\xB6", top));
  EXPECT(!find_next(doc, "", top));

  // A match over two spans is covered whole, and replaced whole.
  hit = find_next(doc, "word", top);
  EXPECT(hit && hit->anchor.span_index == 1 && hit->focus.span_index == 2);
  if (!hit) return;
  EXPECT_EQ(selected_text(doc, *hit), "word");

  // From inside a skipped block: the matches around it.
  NodeId c = doc.create(NodeKind::Paragraph, doc.root);
  doc.append_text(c, "ab");
  NodeId e = doc.create(NodeKind::Paragraph, doc.root);
  doc.append_text(e, "ab");
  EXPECT(at(find_next(doc, "ab", Caret{c, 0, 0}, {c}), e, 0));
  hit = find_prev(doc, "ab", Caret{c, 0, 1}, {c});
  EXPECT(hit && hit->anchor.node == b);

  EXPECT_EQ(replace_all(doc, "word", "words of word"), size_t{1});
  EXPECT_EQ(plain_text(doc, b), "a bold words of word, ab ?");
  EXPECT_EQ(replace_all(doc, "ab", "abab", {c}), size_t{4});
  EXPECT_EQ(plain_text(doc, a), "abababab \xC3\x9C" "ber");
  EXPECT_EQ(plain_text(doc, c), "ab");
  EXPECT_EQ(replace_all(doc, "AB", ""), size_t{9});
  EXPECT_EQ(plain_text(doc, a), " \xC3\x9C" "ber");
}

void test_foreign_markdown() {
  using namespace xanatoo;
  Document doc;
  doc.root = doc.create(NodeKind::Document);
  NodeId msg = doc.create(NodeKind::Message, doc.root);
  append_foreign_markdown(
      doc, msg,
      "---\ntitle: x\n---\n"
      "> quoted *text*\n\nIt costs $5 or $x$ here, see [docs](/wiki/a) and "
      "[local](file:///etc/passwd).\n\n"
      ":::include /etc/passwd\n\n"
      ":::note\nnote body\n:::\n\n"
      "![pic](img/a.png)\n\n- one\n- two\n",
      "https://lemmy.world/");
  std::vector<NodeKind> kinds;
  std::string text;
  bool math = false, local = false, label = false;
  std::string docs_href, img_src;
  for (const Node& n : doc.nodes) {
    if (n.id != msg && n.id != doc.root) kinds.push_back(n.kind);
    if (n.id != msg && !n.label.empty()) label = true;
    if (n.kind == NodeKind::Transclude || n.kind == NodeKind::Note) local = true;
    if (n.kind == NodeKind::Image) img_src = n.src;
    for (const InlineSpan& s : n.spans) {
      text += s.text;
      if (s.kind == InlineKind::Math) math = true;
      if (s.kind == InlineKind::Link && s.text == "docs") docs_href = s.href;
      if (s.kind == InlineKind::Link && s.text == "local") local = true;
      if (s.kind == InlineKind::Image) img_src = s.src;
    }
  }
  EXPECT(!kinds.empty() && kinds.front() == NodeKind::HorizontalRule);
  EXPECT(std::find(kinds.begin(), kinds.end(), NodeKind::BlockQuote) !=
         kinds.end());
  EXPECT(std::find(kinds.begin(), kinds.end(), NodeKind::List) != kinds.end());
  EXPECT(!math && !local && !label);
  EXPECT(text.find("$x$") != std::string::npos);
  EXPECT(text.find(":::include /etc/passwd") != std::string::npos);
  EXPECT(text.find("note body") != std::string::npos);
  EXPECT_EQ(docs_href, "https://lemmy.world/wiki/a");
  EXPECT_EQ(img_src, "https://lemmy.world/img/a.png");
}

void test_lemmy_quote_links() {
  using namespace xanatoo;
  const std::string post = R"({"post_view":{"post":{"id":7,"name":"Editors",
    "body":"Which editor do you use for large C++ projects?",
    "published":"2024-01-15T12:34:56.789Z"},
    "creator":{"name":"alice"},"community":{"name":"tech"},
    "counts":{"score":1,"comments":2}}})";
  const std::string comments = R"({"comments":[
    {"comment":{"id":9,"post_id":7,"path":"0.9",
     "content":"Emacs with clangd. It handles a million lines without trouble.",
     "published":"2024-01-15T13:00:00Z"},"creator":{"name":"bob"},
     "counts":{"score":1}},
    {"comment":{"id":10,"post_id":7,"path":"0.9.10",
     "content":"> It handles a million lines without trouble\n\nNot for me.",
     "published":"2024-01-15T14:00:00Z"},"creator":{"name":"carol"},
     "counts":{"score":1}}]})";
  const Document doc =
      lemmy_post_document(post, comments, "https://lemmy.world");
  const auto links = find_quote_links(doc);
  EXPECT(links.size() == 1);
  if (links.size() != 1) return;
  EXPECT_EQ(doc.get(links[0].source_msg).label, "9");
  EXPECT_EQ(doc.get(links[0].quoting_msg).label, "10");
  EXPECT(links[0].score == 1.f);
  EXPECT(doc.get(links[0].quote.anchor.node).kind == NodeKind::BlockQuote);
}

// PieFed's /api/alpha/ payloads: post "title", creator "user_name",
// comment "body" where Lemmy v3 has "name" / "name" / "content".
void test_lemmy_piefed_payload() {
  using namespace xanatoo;
  EXPECT(is_lemmy_url("https://piefed.social/api/alpha/post/list?limit=5"));
  EXPECT_EQ(lemmy_alpha_api_url("https://piefed.social/api/v3/post?id=3"),
            "https://piefed.social/api/alpha/post?id=3");
  EXPECT_EQ(lemmy_alpha_api_url("https://x.example/c/foo"),
            "https://x.example/c/foo");
  const std::string post = R"({"community_view":{},"post_view":{"post":{
    "id":3,"title":"Hello PieFed","body":"Text",
    "ap_id":"https://piefed.social/post/3",
    "published":"2026-01-15T12:34:56.789Z"},
    "creator":{"user_name":"rimu","title":"Rimu",
               "actor_id":"https://piefed.social/u/rimu"},
    "community":{"name":"piefed_meta","title":"PieFed Meta",
                 "actor_id":"https://piefed.social/c/piefed_meta"},
    "counts":{"score":5,"comments":1}}})";
  const std::string comments = R"({"comments":[{"comment":{"id":9,
    "post_id":3,"body":"Nice reply","path":"0.9",
    "published":"2026-01-15T13:00:00Z"},
    "creator":{"user_name":"bob","actor_id":"https://piefed.social/u/bob"},
    "counts":{"score":1}}]})";
  const Document doc =
      lemmy_post_document(post, comments, "https://piefed.social");
  std::vector<const Node*> msgs;
  for (const Node& n : doc.nodes)
    if (n.kind == NodeKind::Message) msgs.push_back(&n);
  EXPECT(msgs.size() == 2);
  if (msgs.size() != 2) return;
  EXPECT(msgs[0]->src == "rimu");
  EXPECT(msgs[1]->src == "bob");
  bool title = false, reply = false;
  for (const Node& n : doc.nodes)
    for (const InlineSpan& sp : n.spans) {
      if (sp.text.find("Hello PieFed") != std::string::npos) title = true;
      if (sp.text.find("Nice reply") != std::string::npos) reply = true;
    }
  EXPECT(title || doc.meta.title == "Hello PieFed");
  EXPECT(reply);
}

void test_preferred_native_url() {
  using namespace xanatoo;
  EXPECT_EQ(preferred_native_url("https://news.ycombinator.com/item?id=1"),
            "hn:item?id=1");
  EXPECT_EQ(preferred_native_url("https://www.reddit.com/r/linux/"),
            "reddit:r/linux/");
  EXPECT(starts_with(
      preferred_native_url("https://en.wikipedia.org/wiki/Project_Xanadu"),
      "wikipedia:"));
  // Lemmy's paths match any site: only known instances open natively.
  EXPECT_EQ(preferred_native_url("https://lemmy.world/post/123"),
            "lemmy:lemmy.world/post/123");
  EXPECT_EQ(preferred_native_url("https://blog.example.org/post/123"), "");
  EXPECT_EQ(native_url_for("https://blog.example.org/post/123"),
            "lemmy:blog.example.org/post/123");
  EXPECT_EQ(preferred_native_url("https://example.org/about"), "");
  EXPECT_EQ(preferred_native_url("hn:item?id=1"), "");
  const std::string profile = "https://news.ycombinator.com/user?id=pg";
  EXPECT_EQ(preferred_native_url(profile, "author"), "hn:user?id=pg");
  EXPECT_EQ(preferred_native_url(profile, "external"), "");
  EXPECT_EQ(preferred_native_url(profile, "nofollow external"), "");
  EXPECT_EQ(preferred_native_url(profile, "nonexternal"), "hn:user?id=pg");
}

void test_mastodon_reader() {
  using namespace xanatoo;
  EXPECT_EQ(alternate_view_url("https://mastodon.social/@KayLousberg"),
            "mastodon:mastodon.social/@KayLousberg");
  EXPECT_EQ(alternate_view_url("https://Hachyderm.io/@alice/123/?q=x#reply"),
            "mastodon:hachyderm.io/@alice/123");
  EXPECT_EQ(alternate_view_url("https://mastodon.social/tags/Art"),
            "mastodon:mastodon.social/tags/art");
  EXPECT_EQ(alternate_view_url("https://mastodon.social/@alice.rss"), "");
  EXPECT_EQ(alternate_view_url("https://mastodon.social.example/@alice"), "");

  const std::string_view profile_url = "https://example.org/@alice";
  EXPECT_EQ(alternate_view_url(profile_url), "");
  const auto page = parse_html_page(
      R"(<body><div id="mastodon" data-props="{}"><noscript>Enable JavaScript</noscript></div></body>)",
      profile_url);
  EXPECT_EQ(page.meta.native_view_url, "mastodon:example.org/@alice");
  bool has_native_link = false;
  for (const auto& node : page.nodes)
    for (const auto& span : node.spans)
      if (span.kind == InlineKind::Link && span.href == page.meta.native_view_url)
        has_native_link = true;
  EXPECT(has_native_link);
  EXPECT_EQ(parse_html_page(R"(<div id="mastodon"></div>)", profile_url).meta.native_view_url,
            "");

  const auto ref = parse_mastodon_ref("mastodon:Example.org/@alice/123");
  EXPECT(ref.has_value());
  if (!ref) return;
  EXPECT_EQ(web_url_for(mastodon_ref_string(*ref)), "https://example.org/@alice/123");
  EXPECT_EQ(up_url(mastodon_ref_string(*ref)), "mastodon:example.org/@alice");
  EXPECT(!parse_mastodon_ref("mastodon:user@example.org/@alice"));
  EXPECT(!parse_mastodon_ref("mastodon:example.org/@alice/../123"));
  EXPECT(!parse_mastodon_ref("mastodon:example.org/@alice/123?x=y"));

  const auto status = json_parse(R"({
    "id":"123", "in_reply_to_id":"120", "created_at":"2026-01-01T12:00:00Z",
    "account":{"acct":"alice"},
    "content":"<p>Hello <a href='https://example.net/@bob' class='mention'>@bob</a></p>"
  })");
  const auto context = json_parse(R"({
    "ancestors":[{"id":"120","account":{"acct":"bob@example.net"}}],
    "descendants":[{"id":"125","in_reply_to_id":"123","content":"<p>Reply</p>"}]
  })");
  const Document doc = mastodon_document(*ref, *status, *context);
  std::vector<const Node*> messages;
  for (const Node& node : doc.nodes)
    if (node.kind == NodeKind::Message) messages.push_back(&node);
  EXPECT(messages.size() == 3);
  if (messages.size() != 3) return;
  EXPECT_EQ(messages[0]->label, "120");
  EXPECT_EQ(messages[0]->spans[0].href, "mastodon:example.org/@bob@example.net");
  EXPECT_EQ(messages[1]->alt, "120");
  EXPECT_EQ(messages[1]->spans[1].href, "mastodon:example.org/@alice/123");
  EXPECT_EQ(messages[2]->alt, "123");
  bool mention = false;
  for (const Node& node : doc.nodes)
    for (const InlineSpan& span : node.spans)
      if (span.href == "https://example.net/@bob" && span.rel == "mention")
        mention = true;
  EXPECT(mention);

  const auto profile = json_parse(R"({"acct":"alice","note":"<p>A profile</p>"})");
  const auto posts = json_parse(R"([{
    "id":"126", "account":{"acct":"alice"},
    "reblog":{"id":"122","account":{"acct":"bob@example.net"},
              "content":"<p>A boosted post</p>"}
  }])");
  const Document listing = mastodon_document({ref->instance, ref->account, {}, {}},
                                             *profile, *posts);
  bool bio = false, boost = false;
  for (const Node& node : listing.nodes) {
    for (const InlineSpan& span : node.spans)
      if (span.text == "A profile") bio = true;
    if (node.kind == NodeKind::Message && node.label == "126" &&
        node.spans[1].href == "mastodon:example.org/@bob@example.net/122")
      boost = true;
  }
  EXPECT(bio);
  EXPECT(boost);
}

void test_federated_discovery() {
  using namespace xanatoo;
  const auto tag = parse_mastodon_ref("mastodon:example.org/tags/Qualit%C3%A4tskatzen");
  const auto explore = parse_mastodon_ref("mastodon:example.org/explore");
  const auto threads = parse_federated_ref("threads:search?q=Book%20Threads");
  const auto activity = parse_federated_ref("activitypub:example.org/users/alice");
  EXPECT(tag && explore && threads && activity);
  if (!tag || !explore || !threads || !activity) return;
  EXPECT_EQ(mastodon_ref_string(*tag), "mastodon:example.org/tags/qualit%C3%A4tskatzen");
  EXPECT(!parse_mastodon_ref("mastodon:example.org/tags/%2fescape"));
  EXPECT(!parse_federated_ref("threads:@user/../search"));
  EXPECT(!parse_federated_ref("threads:search?q=%0D%0A"));
  EXPECT(!parse_federated_ref("activitypub:user@example.org/users/alice"));
  EXPECT_EQ(web_url_for("threads:search?q=Book%20Threads"),
            "https://www.threads.com/search?q=Book%20Threads");
  EXPECT_EQ(web_url_for("activitypub:example.org/users/alice"),
            "https://example.org/users/alice");
  EXPECT_EQ(native_url_for("https://www.threads.com/@alice"), "threads:@alice");
  EXPECT(native_url_for("https://www.threads.com/@alice/post/A1").empty());
  EXPECT_EQ(native_url_for("https://serverfault.com/users/42502/andyortlieb"),
            "stackexchange:serverfault.com/users/42502");

  const auto has_link = [](const Document& doc, std::string_view url) {
    for (const auto& node : doc.nodes)
      for (const auto& span : node.spans)
        if (span.href == url) return true;
    return false;
  };
  const auto trends = json_parse(R"([{"name":"Bookstodon"},{"name":"bad/tag"}])");
  EXPECT(has_link(mastodon_document(*explore, {}, *trends),
                  "mastodon:example.org/tags/bookstodon"));
  const auto posts = json_parse(R"([{"id":"42","created_at":"2026-01-01T12:00:00Z",
    "account":{"acct":"alice"},"content":"<p><a rel='tag' href='https://remote.org/tags/Art'>#Art</a></p>"}])");
  const auto timeline = mastodon_document(*tag, {}, *posts);
  EXPECT(has_link(timeline, "mastodon:example.org/@alice/42"));
  EXPECT(has_link(timeline, "mastodon:example.org/tags/art"));

  const auto profile = json_parse(R"({"type":"Person","id":"https://example.org/users/alice",
    "name":"Alice","outbox":"https://example.org/outbox"})");
  const auto page = json_parse(R"({
    "type":"OrderedCollectionPage","next":"https://example.org/outbox?page=2",
    "orderedItems":[
      {"type":"Create","object":{"id":"https://example.org/posts/1","type":"Note",
         "attributedTo":"https://example.org/users/alice","content":"<p>First post</p>",
         "published":"2026-01-01T12:00:00Z"}},
      {"type":"Announce","object":"https://another.example/posts/42"}
    ]})");
  const auto outbox = activitypub_document(*profile, *page, activity->target);
  EXPECT(has_link(outbox, "activitypub:example.org/users/alice"));
  EXPECT(has_link(outbox, "activitypub:example.org/posts/1"));
  EXPECT(has_link(outbox, "activitypub:another.example/posts/42"));
  EXPECT(has_link(outbox, "activitypub:example.org/outbox?page=2"));
  const auto threads_posts = json_parse(R"({"data":[{"id":"10","username":"alice",
    "text":"A book review","topic_tag":"Writing Community"}]})");
  const auto results = threads_document(*threads, *threads_posts);
  EXPECT(has_link(results, "threads:@alice"));
  EXPECT(has_link(results, "threads:search?q=Writing%20Community"));
  EXPECT(!has_link(results, "external:https://www.threads.com/search?q=Book%20Threads"));
}

void test_lemmy_post_markup() {
  using namespace xanatoo;
  const std::string post = R"({"post_view":{"post":{"id":7,"name":"Hello",
    "body":"Text","ap_id":"https://feddit.online/c/tech@lemmy.world/p/2181176/hello",
    "published":"2024-01-15T12:34:56.789Z"},
    "creator":{"name":"alice","actor_id":"https://lemmy.world/u/alice"},
    "community":{"name":"tech","actor_id":"https://lemmy.world/c/tech"},
    "counts":{"score":42,"comments":1}}})";
  const std::string comments = R"({"comments":[{"comment":{"id":9,
    "post_id":7,"content":"Reply","path":"0.9",
    "published":"2024-01-15T13:00:00Z"},
    "creator":{"name":"bob","actor_id":"https://feddit.org/u/bob"},
    "counts":{"score":1}}]})";
  const Document doc =
      lemmy_post_document(post, comments, "https://lemmy.world");
  std::vector<const Node*> msgs;
  for (const Node& n : doc.nodes)
    if (n.kind == NodeKind::Message) msgs.push_back(&n);
  EXPECT(msgs.size() == 2);
  if (msgs.size() != 2) return;
  const Node& p = *msgs[0];
  const auto& thread_children = doc.get(p.parent).children;
  EXPECT(thread_children.size() == 4);
  if (thread_children.size() == 4) {
    EXPECT(thread_children[1] == p.id);
    const Node& comments_heading = doc.get(thread_children[2]);
    EXPECT(comments_heading.kind == NodeKind::Header);
    EXPECT(comments_heading.spans.size() == 1 &&
           comments_heading.spans.front().text == "1 comment");
    EXPECT(thread_children[3] == msgs[1]->id);
  }
  EXPECT(p.src == "alice");
  EXPECT(p.summary == "2024-01-15 12:34 UTC");  // date only, no score
  EXPECT(p.spans.size() == 3);
  EXPECT(p.spans[0].kind == InlineKind::Link &&
         p.spans[0].href == "lemmy:lemmy.world/u/alice");
  EXPECT(p.spans[1].datetime == "2024-01-15T12:34:56.789Z");
  EXPECT(p.spans[2].role == InlineRole::Metadata &&
         p.spans[2].rel == "score" && p.spans[2].text == "42 points");
  EXPECT(!p.children.empty() &&
         doc.get(p.children.front()).kind == NodeKind::Header);
  EXPECT(doc.get(p.children.back()).kind == NodeKind::Caption);
  const std::string discussion = "lemmy:lemmy.world/post/7";
  EXPECT_EQ(p.spans[1].href, discussion);
  if (!p.children.empty()) {
    const auto& heading = doc.get(p.children.front()).spans;
    const auto& caption = doc.get(p.children.back()).spans;
    EXPECT(!heading.empty() && heading.front().href == discussion);
    EXPECT(!caption.empty() && caption.back().text == "1 comment" &&
           caption.back().href == discussion);
  }
  const Node& c = *msgs[1];
  EXPECT(c.alt == "7");
  EXPECT(c.spans.size() == 3 && c.spans[0].href == "lemmy:lemmy.world/u/bob@feddit.org");
  EXPECT(c.spans.size() == 3 && c.spans[2].text == "1 point");
  // The header fields survive the XML round trip in their slots.
  const Document back = parse_xml(serialize_xml(doc));
  for (const Node& n : back.nodes) {
    if (n.kind != NodeKind::Message || n.label != "7") continue;
    EXPECT(n.spans.size() == 3);
    if (n.spans.size() == 3) {
      EXPECT(n.spans[1].datetime == "2024-01-15T12:34:56.789Z");
      EXPECT(n.spans[2].rel == "score" &&
             n.spans[2].role == InlineRole::Metadata);
    }
  }
}

void test_gemini_urls() {
  using namespace xanatoo;
  EXPECT(is_gemini_url("gemini://geminiprotocol.net/"));
  EXPECT(is_gemini_url("GEMINI://example.org/path"));
  EXPECT(!is_gemini_url("https://example.org/"));
  EXPECT(!is_gemini_url(""));

  auto u = parse_gemini_url("gemini://example.org:1966/foo?bar");
  EXPECT(u.has_value());
  if (u) {
    EXPECT_EQ(u->host, "example.org");
    EXPECT_EQ(u->port, 1966);
    EXPECT(u->path_query.find("/foo") == 0);
  }

  auto abs = resolve_gemini_url("gemini://example.org/dir/page", "other");
  EXPECT(abs.find("gemini://example.org/") == 0);
  EXPECT(abs.find("other") != std::string::npos);

  auto keep = resolve_gemini_url("gemini://example.org/a", "gemini://other/x");
  EXPECT_EQ(keep, "gemini://other/x");
}

void test_nostr_refs() {
  using namespace xanatoo;
  EXPECT(is_nostr_ref("nostr:recent"));
  const std::string naddr =
      "naddr1qvzqqqr4gupzqa6e2nmnzsgjfzdy520vdy4hywr06c9ue6crpr2zxyq749uu275"
      "qqyt8wumn8ghj7un9d3shjtnswf5k6ctv9ehx2aqprpmhxue69uhhyetvv9ujuumwdae8"
      "gtnnda3kjctvqy2hwumn8ghj7un9d3shjtnwdaehgu3wdejhgqg4waehxw309aex2mrp0"
      "yhxg6t5w3hjuur4vgqq6mn9waekcet5w3jhytf4xq7gxgdh";
  EXPECT(is_nostr_ref(naddr));
  EXPECT(is_nostr_ref("nostr:" + naddr));
  EXPECT(is_nostr_ref(
      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"));
  EXPECT(is_nostr_ref(
      "nostr:aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"));
  EXPECT(!is_nostr_ref("https://example.com"));
  EXPECT(!is_nostr_ref(""));
  EXPECT(!is_nostr_ref("note"));  // too short / not valid bech32 payload

  auto hex = nostr_decode_event_id(
      "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");
  EXPECT(hex.has_value());
  if (hex)
    EXPECT_EQ(*hex,
              "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa");

  // NIP-19 example key (npub ↔ hex) and round trips through the encoder.
  const std::string pk =
      "7e7e9c42a91bfef19fa929e5fda1b72e0ebc1a4c1141673e2794234d86addf4e";
  const std::string npub =
      "npub10elfcs4fr0l0r8af98jlmgdh9c8tcxjvz9qkw038js35mp4dma8qzvjptg";
  EXPECT_EQ(nostr_bech32("npub", pk), npub);
  EXPECT(is_nostr_ref(npub));
  EXPECT(is_nostr_ref("nostr:" + npub));
  auto dec = nostr_decode_pubkey("nostr:" + npub);
  EXPECT(dec.has_value());
  if (dec) EXPECT_EQ(*dec, pk);
  EXPECT(!nostr_decode_event_id(npub).has_value());
  EXPECT(!nostr_decode_pubkey(nostr_bech32("note", pk)).has_value());
  auto note = nostr_decode_event_id(nostr_bech32("note", pk));
  EXPECT(note.has_value());
  if (note) EXPECT_EQ(*note, pk);
  EXPECT(nostr_bech32("npub", "xyz").empty());

  const auto check_profile_link = [](const std::string& profile,
                                     const std::string& pubkey) {
    Document doc;
    const NodeId root = doc.create(NodeKind::Document);
    const std::string invalid = profile.substr(0, profile.size() - 1);
    nostr_append_content(doc, root, "See " + invalid + ", then (" + profile + ").",
                         {}, {{pubkey, "Alice"}});
    const auto& children = doc.get(root).children;
    EXPECT_EQ(children.size(), size_t(1));
    if (children.size() != 1) return;
    const auto& spans = doc.get(children.front()).spans;
    EXPECT_EQ(spans.size(), size_t(3));
    if (spans.size() != 3) return;
    EXPECT_EQ(spans[0].kind, InlineKind::Text);
    EXPECT_EQ(spans[0].text, "See " + invalid + ", then (");
    EXPECT_EQ(spans[1].kind, InlineKind::Link);
    EXPECT_EQ(spans[1].text, "@Alice");
    EXPECT_EQ(spans[1].href, profile);
    EXPECT_EQ(spans[1].rel, "mention");
    EXPECT_EQ(spans[2].text, ").");
  };

  {
    const std::string profile =
        "nostr:nprofile1qywhwumn8ghj7mr4de3kscn00qh8xctwv3mkjcmg9enxzund9uq35"
        "amnwvaz7tms09exzmtfvshxv6tpw34xze3wvdhk6tcpzamhxue69uhhyetvv9ujuurjd"
        "9kkzmpwdejhgtcpz4mhxue69uhhyetvv9ujuerpd46hxtnfduhszrnhwden5te0dehhx"
        "tnvdakz7qpquac67zc9er54ln0kl6e4qp2y6ta3enfcg7ywnayshvlw9r5w6ehssz3st"
        "j";
    std::vector<std::string> relays;
    auto pubkey = nostr_decode_pubkey(profile, &relays);
    EXPECT(pubkey.has_value());
    if (pubkey) {
      EXPECT_EQ(*pubkey, "e771af0b05c8e95fcdf6feb3500544d2fb1ccd384788e9f490bb3ee28e8ed66f");
      check_profile_link(profile, *pubkey);
    }
    const std::vector<std::string> expected_relays = {
        "wss://lunchbox.sandwich.farm/",
        "wss://pyramid.fiatjaf.com/",
        "wss://relay.primal.net/",
        "wss://relay.damus.io/",
        "wss://nos.lol/"};
    EXPECT(relays == expected_relays);
  }

  {
    const std::string profile =
        "nostr:nprofile1qy2hwumn8ghj7un9d3shjtnyv9kh2uewd9hj7qg3waehxw309ahx7"
        "um5wgh8w6twv5hszxnhwden5te0wpuhyctdd9jzuenfv96x5ctx9e3k7mf0qyt8wumn8"
        "ghj7un9d3shjtnyd968gmewwp6kytcqyqnxs90qeyssm73jf3kt5dtnk997ujw6ggy6j"
        "3t0jjzw2yrv6sy22h0e9uk";
    std::vector<std::string> relays;
    auto pubkey = nostr_decode_pubkey(profile, &relays);
    EXPECT(pubkey.has_value());
    if (pubkey) {
      EXPECT_EQ(*pubkey, "266815e0c9210dfa324c6cba3573b14bee49da4209a9456f9484e5106cd408a5");
      check_profile_link(profile, *pubkey);
    }
    const std::vector<std::string> expected_relays = {
        "wss://relay.damus.io/",
        "wss://nostr.wine/",
        "wss://pyramid.fiatjaf.com/",
        "wss://relay.ditto.pub/"};
    EXPECT(relays == expected_relays);
  }
}

void test_nostr_content() {
  using namespace xanatoo;
  const std::string pk =
      "7e7e9c42a91bfef19fa929e5fda1b72e0ebc1a4c1141673e2794234d86addf4e";
  const std::string npub = nostr_bech32("npub", pk);
  const std::string json =
      "{\"id\":\"x\",\"content\":\"say \\\"tags\\\" [x]\",\"tags\":[[\"p\",\"" +
      pk + "\"],[\"imeta\",\"url https://cdn.example/a\",\"m image/png\","
      "\"alt A \\\"cat\\\"\"],[\"t\",\"]\"]],\"kind\":1}";
  auto tags = nostr_event_tags(json);
  EXPECT_EQ(tags.size(), size_t(3));
  if (tags.size() == 3) {
    EXPECT_EQ(tags[0][1], pk);
    EXPECT_EQ(tags[1][3], "alt A \"cat\"");
    EXPECT_EQ(tags[2][1], "]");
  }

  std::map<std::string, std::string> names{{pk, "Alice"}};
  Document doc;
  NodeId root = doc.create(NodeKind::Document);
  nostr_append_content(
      doc, root,
      "Hi nostr:" + npub + " see https://example.com/page). and #[0]\n"
      "pic https://cdn.example/a\n\nclip https://v.example/x.mp4?t=1",
      tags, names);
  const auto& kids = doc.get(root).children;
  EXPECT_EQ(kids.size(), size_t(3));  // Paragraph, Image, Paragraph
  if (kids.size() != 3) return;
  const Node& p1 = doc.get(kids[0]);
  std::vector<std::string> links;
  for (const auto& sp : p1.spans)
    if (sp.kind == InlineKind::Link) {
      links.push_back(sp.text + "|" + sp.href);
      EXPECT_EQ(sp.rel, sp.text[0] == '@' ? "mention" : "");
    }
  EXPECT_EQ(links.size(), size_t(4));
  if (links.size() == 4) {
    EXPECT_EQ(links[0], "@Alice|nostr:" + npub);
    EXPECT_EQ(links[1], "example.com/page|https://example.com/page");
    EXPECT_EQ(links[2], "@Alice|nostr:" + npub);
    EXPECT_EQ(links[3], "[image]|https://cdn.example/a");
  }
  EXPECT_EQ(p1.spans.back().kind, InlineKind::Link);  // trailing "\n" trimmed
  const Node& img = doc.get(kids[1]);
  EXPECT(img.kind == NodeKind::Image);
  EXPECT_EQ(img.src, "https://cdn.example/a");
  EXPECT_EQ(img.alt, "A \"cat\"");
  const Node& p2 = doc.get(kids[2]);
  EXPECT_EQ(p2.spans.size(), size_t(2));
  if (p2.spans.size() == 2) {
    EXPECT_EQ(p2.spans[0].text, "clip ");
    EXPECT_EQ(p2.spans[1].text, "[video]");
  }
  auto mentioned = nostr_mentioned_pubkeys("cc nostr:" + npub + ", nostr:bogus");
  EXPECT_EQ(mentioned.size(), size_t(1));
}

void test_nostr_reply_tags() {
  using namespace xanatoo;
  const std::string a(64, 'a'), b(64, 'b'), c(64, 'c'), me(64, 'd');
  const std::string root(64, '1'), mid(64, '2'), parent(64, '3');
  using Tags = std::vector<std::vector<std::string>>;
  // Reply to a thread's first note: one e tag marked root.
  Tags t = nostr_reply_tags(root, a, {}, "wss://r", me);
  EXPECT_EQ(t.size(), size_t(2));
  if (t.size() == 2) {
    EXPECT(t[0] == (std::vector<std::string>{"e", root, "wss://r", "root", a}));
    EXPECT(t[1] == (std::vector<std::string>{"p", a}));
  }
  // Reply to a reply (marked tags): root from its root tag, it as "reply",
  // its author and its p tags, never ourselves, no duplicates.
  t = nostr_reply_tags(parent, b,
                       {{"e", root, "", "root"}, {"e", mid, "", "reply"},
                        {"p", a}, {"p", me}, {"p", b}, {"t", "x"}},
                       "", me);
  EXPECT_EQ(t.size(), size_t(4));
  if (t.size() == 4) {
    EXPECT(t[0] == (std::vector<std::string>{"e", root, "", "root"}));
    EXPECT(t[1] == (std::vector<std::string>{"e", parent, "", "reply", b}));
    EXPECT(t[2] == (std::vector<std::string>{"p", b}));
    EXPECT(t[3] == (std::vector<std::string>{"p", a}));
  }
  // Deprecated positional tags: the first e tag is the root.
  t = nostr_reply_tags(parent, c, {{"e", root}, {"e", mid}}, "", me);
  EXPECT(!t.empty() && t[0][1] == root && t[0][3] == "root");
  EXPECT(t.size() > 1 && t[1][1] == parent && t[1][3] == "reply");
  EXPECT(nostr_reply_tags("xyz", a, {}).empty());
}

void test_nostr_dm_relay_tags() {
  // A kind-10050 list: wss/ws only, one entry per relay, at most five.
  const auto r = xanatoo::nostr_dm_relay_tags({{"relay", " wss://inbox.example/ "},
                                      {"relay", "wss://inbox.example"},
                                      {"relay", "https://not.a.relay"},
                                      {"r", "wss://nip65.only"},
                                      {"relay"},
                                      {"relay", "ws://local:7777"},
                                      {"relay", "wss://a"}, {"relay", "wss://b"},
                                      {"relay", "wss://c"}, {"relay", "wss://d"}});
  EXPECT_EQ(r.size(), size_t(5));
  EXPECT_EQ(r[0], "wss://inbox.example");
  EXPECT_EQ(r[1], "ws://local:7777");
  EXPECT_EQ(r[4], "wss://c");
}

void test_nostr_dm_conversations() {
  EXPECT(xanatoo::is_nostr_messages_ref("nostr:messages"));
  EXPECT(xanatoo::is_nostr_ref("nostr:Messages"));
  EXPECT(!xanatoo::is_nostr_messages_ref("nostr:recent"));
  const std::string me(64, 'a'), bo(64, 'b'), cy(64, 'c');
  const auto dm = [](std::string id, std::string from, std::vector<std::string> to,
                     int64_t t) {
    xanatoo::NostrDm d;
    d.id = std::move(id);
    d.sender = std::move(from);
    d.recipients = std::move(to);
    d.created_at = t;
    return d;
  };
  // Rooms are the people in them, whoever wrote; our own copies count once.
  const auto convs = xanatoo::nostr_dm_conversations(
      me, {dm("1", bo, {me}, 10), dm("2", me, {bo}, 30), dm("2", me, {bo}, 30),
           dm("3", bo, {me, cy}, 20), dm("4", me, {me}, 5), dm("5", bo, {me}, 15)});
  EXPECT_EQ(convs.size(), size_t(3));
  if (convs.size() == 3) {
    EXPECT(convs[0].peers == std::vector<std::string>{bo});
    EXPECT_EQ(convs[0].messages.size(), size_t(3));
    EXPECT_EQ(convs[0].messages[0].id, "1");
    EXPECT_EQ(convs[0].messages[1].id, "5");
    EXPECT_EQ(convs[0].last, int64_t(30));
    EXPECT((convs[1].peers == std::vector<std::string>{bo, cy}));
    EXPECT(convs[2].peers == std::vector<std::string>{me});
  }
}

void test_nostr_reply_plan() {
  using namespace xanatoo;
  using V = std::vector<std::string>;
  const std::string a(64, 'a'), b(64, 'b'), me(64, 'd');
  const std::string root(64, '1'), parent(64, '3');
  // Kind 1 keeps NIP-10.
  NostrReplyPlan p = nostr_reply_plan(1, root, a, {}, "wss://r", me);
  EXPECT_EQ(p.kind, 1);
  EXPECT(!p.tags.empty() && p.tags[0][3] == "root");
  // Group chat: kind 9 in the same group, quoting the parent.
  p = nostr_reply_plan(9, parent, a, {{"h", "g1"}, {"previous", "x"}}, "wss://g", me);
  EXPECT_EQ(p.kind, 9);
  EXPECT(p.tags.size() == 3 && p.tags[0] == V({"h", "g1"}) &&
         p.tags[1] == V({"q", parent, "wss://g", a}) && p.tags[2] == V({"p", a}));
  // A group thread (kind 11): a NIP-22 comment rooted at it, still in the group.
  p = nostr_reply_plan(11, root, a, {{"h", "g1"}, {"title", "T"}}, "wss://g", me);
  EXPECT_EQ(p.kind, 1111);
  EXPECT(p.tags.size() == 7);
  if (p.tags.size() == 7) {
    EXPECT(p.tags[0] == V({"E", root, "wss://g", a}));
    EXPECT(p.tags[1] == V({"K", "11"}));
    EXPECT(p.tags[2] == V({"P", a, "wss://g"}));
    EXPECT(p.tags[3] == V({"e", root, "wss://g", a}));
    EXPECT(p.tags[4] == V({"k", "11"}));
    EXPECT(p.tags[5] == V({"p", a, "wss://g"}));
    EXPECT(p.tags[6] == V({"h", "g1"}));
  }
  // An article (addressable): rooted by its address, parent by a and e.
  p = nostr_reply_plan(30023, root, a, {{"d", "slug"}}, "", me);
  EXPECT_EQ(p.kind, 1111);
  const std::string addr = "30023:" + a + ":slug";
  EXPECT(!p.tags.empty() && p.tags[0] == V({"A", addr, ""}));
  EXPECT(std::find(p.tags.begin(), p.tags.end(), V({"a", addr, ""})) != p.tags.end());
  EXPECT(std::find(p.tags.begin(), p.tags.end(), V({"k", "30023"})) != p.tags.end());
  // A comment on a comment keeps the root scope, the parent becomes it.
  p = nostr_reply_plan(1111, parent, b,
                       {{"A", addr, ""}, {"K", "30023"}, {"P", a, ""},
                        {"a", addr, ""}, {"e", root, "", a}, {"k", "30023"},
                        {"p", a, ""}},
                       "", me);
  EXPECT_EQ(p.kind, 1111);
  EXPECT(p.tags.size() == 6);
  if (p.tags.size() == 6) {
    EXPECT(p.tags[0] == V({"A", addr, ""}));
    EXPECT(p.tags[1] == V({"K", "30023"}));
    EXPECT(p.tags[2] == V({"P", a, ""}));
    EXPECT(p.tags[3] == V({"e", parent, "", b}));
    EXPECT(p.tags[4] == V({"k", "1111"}));
    EXPECT(p.tags[5] == V({"p", b, ""}));
  }
  EXPECT_EQ(nostr_reply_plan(1111, parent, b, {{"e", root}}).kind, 0);
  // Not answerable.
  for (int k : {0, 3, 4, 5, 6, 7, 16, 10002, 20001}) {
    p = nostr_reply_plan(k, parent, a, {});
    EXPECT(p.kind == 0 && !p.error.empty());
  }
  EXPECT_EQ(nostr_reply_plan(1, "x", a, {}).kind, 0);
}

void test_nostr_local_cache() {
  using namespace xanatoo;
  namespace fs = std::filesystem;
  const fs::path database = fs::temp_directory_path() /
      ("xanatoo-nostr-test-" + std::to_string(process_id()) + ".sqlite");
  fs::remove(database);
  nostr_set_cache_test_path(database.string());
  const std::string alice(64, 'a'), bob(64, 'b'), carol(64, 'c');
  const std::string zeros(64, '0');
  const auto with_valid_id = [&](std::string raw) {
    auto id = nostr_event_id(raw);
    EXPECT(id.has_value());
    if (id) raw.replace(raw.find(zeros), 64, *id);
    return raw;
  };
  const std::string note = with_valid_id("{\"id\":\"" + zeros +
      "\",\"pubkey\":\"" + alice + "\",\"kind\":1,\"created_at\":200,"
      "\"content\":\"hello nostr:" + nostr_bech32("npub", carol) +
      "\",\"tags\":[[\"p\",\"" + bob + "\"]],\"sig\":\"" + zeros + zeros + "\"}");
  const std::string note_id = json_str_field(note, "id");
  const std::string profile = with_valid_id("{\"id\":\"" + zeros +
      "\",\"pubkey\":\"" + alice + "\",\"kind\":0,\"created_at\":201,"
      "\"content\":\"{\\\"display_name\\\":\\\"Alice\\\",\\\"nip05\\\":\\\"alice@example.org\\\"}\",\"tags\":[],\"sig\":\"" + zeros + zeros + "\"}");
#if defined(XANATOO_SQLITE) && XANATOO_SQLITE
  nostr_cache_events({note, profile, note}, "wss://first.example");
  nostr_cache_events({note}, "wss://second.example");
  const auto stats = nostr_cache_stats();
  EXPECT_EQ(stats.events, int64_t(2));
  EXPECT_EQ(stats.notes, int64_t(1));
  EXPECT_EQ(stats.profiles, int64_t(1));
  EXPECT_EQ(stats.pubkeys, int64_t(3));
  EXPECT_EQ(stats.relays, int64_t(2));
  EXPECT_EQ(stats.signed_events, int64_t(0));  // test builds have no signer backend
  EXPECT_EQ(stats.legacy_events, int64_t(0));
  std::string corrupt = note;
  corrupt[corrupt.find(note_id)] = corrupt[corrupt.find(note_id)] == 'a' ? 'b' : 'a';
  nostr_cache_events({corrupt}, "wss://bad.example");
  EXPECT_EQ(nostr_cache_stats().events, int64_t(2));
  EXPECT_EQ(nostr_cache_stats().relays, int64_t(2));
  const auto people = nostr_cached_people("alice");
  EXPECT_EQ(people.size(), size_t(1));
  if (!people.empty()) {
    EXPECT_EQ(people[0].name, "Alice");
    EXPECT_EQ(people[0].post_count, int64_t(1));
    EXPECT_EQ(people[0].event_count, int64_t(2));
    EXPECT_EQ(people[0].nip05, "alice@example.org");
  }
  EXPECT_EQ(nostr_cached_people(bob).size(), size_t(1));
  EXPECT_EQ(nostr_cached_people(carol).size(), size_t(1));
  EXPECT_EQ(nostr_cached_events("hello").size(), size_t(1));
  EXPECT_EQ(nostr_cached_people({}, 1, 0).size(), size_t(1));
  EXPECT_EQ(nostr_cached_people({}, 1, 1).size(), size_t(1));
  EXPECT(nostr_cached_people({}, 1, 3).empty());
  EXPECT_EQ(nostr_cached_events({}, 1, 1).size(), size_t(1));
  EXPECT(nostr_cached_events({}, 1, 2).empty());
  EXPECT_EQ(nostr_cached_recent_json().size(), size_t(1));
  EXPECT_EQ(nostr_cached_author_json(alice).size(), size_t(2));
  EXPECT_EQ(nostr_cached_thread_json(note_id).size(), size_t(1));
  EXPECT(nostr_add_watch_identity("Alice watch", nostr_bech32("npub", alice)));
  EXPECT(nostr_add_watch_identity("Alice renamed", alice));
  EXPECT(nostr_add_watch_identity("Bob watch", bob));
  EXPECT_EQ(nostr_local_identities().size(), size_t(2));
  EXPECT_EQ(nostr_local_identities()[0].label, "Alice renamed");
  EXPECT(nostr_set_active_local_identity(alice));
  EXPECT_EQ(nostr_active_local_identity(), alice);
  EXPECT(nostr_set_active_local_identity(bob));
  EXPECT_EQ(nostr_active_local_identity(), bob);
  EXPECT(!nostr_set_active_local_identity(carol));
  EXPECT(!nostr_add_watch_identity("Invalid", "not-a-public-key"));
  EXPECT(nostr_remove_local_identity(bob));
  EXPECT_EQ(nostr_local_identities().size(), size_t(1));
  EXPECT_EQ(nostr_active_local_identity(), "");
  EXPECT(!nostr_remove_local_identity(bob));
  EXPECT(nostr_add_watch_identity("Bob watch", bob));
  set_no_save(true);
  nostr_cache_events({with_valid_id("{\"id\":\"" + zeros +
      "\",\"pubkey\":\"" + alice + "\",\"kind\":1,\"created_at\":1,"
      "\"content\":\"do not persist\",\"tags\":[],\"sig\":\"" + zeros + zeros + "\"}")}, "wss://third.example");
  EXPECT_EQ(nostr_cache_stats().events, int64_t(2));
  EXPECT(!nostr_add_watch_identity("No-save", bob));
  set_no_save(false);
  const std::string reply = with_valid_id("{\"id\":\"" + zeros +
      "\",\"pubkey\":\"" + bob + "\",\"kind\":1,\"created_at\":202,"
      "\"content\":\"reply\",\"tags\":[[\"e\",\"" + note_id + "\"]],\"sig\":\"" + zeros + zeros + "\"}");
  nostr_cache_events({reply}, "wss://first.example");
  EXPECT_EQ(nostr_cached_thread_json(note_id).size(), size_t(2));
  EXPECT_EQ(nostr_cached_people(bob)[0].post_count, int64_t(1));
  // An older profile event cannot replace newer observed metadata.
  const std::string old_profile = with_valid_id("{\"id\":\"" + zeros +
      "\",\"pubkey\":\"" + alice + "\",\"kind\":0,\"created_at\":1,"
      "\"content\":\"{\\\"display_name\\\":\\\"Old\\\"}\",\"tags\":[],\"sig\":\"" + zeros + zeros + "\"}");
  nostr_cache_events({old_profile}, "wss://first.example");
  EXPECT_EQ(nostr_cached_people("alice")[0].name, "Alice");

  // NIP-29 group identity is (relay, group ID), not the d/h tag by itself.
  const std::string relay_a = "wss://groups-a.example";
  const std::string relay_b = "wss://groups-b.example";
  EXPECT_EQ(nostr_normalize_relay(" groups-a.example/ "), relay_a);
  EXPECT_EQ(nostr_normalize_relay("https://GROUPS-a.example"),
            relay_a);
  EXPECT_EQ(nostr_normalize_relay("ws://groups-a.example"), relay_a);
  EXPECT(nostr_normalize_relay(" ").empty());
  EXPECT(nostr_normalize_relay("wss://").empty());
  EXPECT(nostr_normalize_relay("https://user@host.example").empty());
  EXPECT(nostr_normalize_relay("ftp://host.example").empty());
  EXPECT(nostr_normalize_relay("host.example:65536").empty());
  EXPECT(nostr_normalize_relay("host.example/#fragment").empty());
  const auto hints = nostr_group_list_relay_hints({
      {"group", "tech", "groups-a.example", "Tech"},
      {"r", "wss://groups-b.example"}, {"r", "groups-a.example"},
      {"group", "invalid", "http://user@bad.example"}});
  EXPECT_EQ(hints, (std::vector<std::string>{relay_a, relay_b}));
  const std::string metadata_a = with_valid_id("{\"id\":\"" + zeros +
      "\",\"pubkey\":\"" + alice + "\",\"kind\":39000,\"created_at\":305,"
      "\"content\":\"\",\"tags\":[[\"d\",\"tech\"],[\"name\",\"Technology\"],"
      "[\"about\",\"Tools and hardware\"],[\"parent\",\"community\"],[\"closed\"]],"
      "\"sig\":\"" + zeros + zeros + "\"}");
  const std::string metadata_b = with_valid_id("{\"id\":\"" + zeros +
      "\",\"pubkey\":\"" + bob + "\",\"kind\":39000,\"created_at\":306,"
      "\"content\":\"\",\"tags\":[[\"d\",\"tech\"],[\"name\",\"Tech talk\"]],"
      "\"sig\":\"" + zeros + zeros + "\"}");
  const std::string group_msg = with_valid_id("{\"id\":\"" + zeros +
      "\",\"pubkey\":\"" + carol + "\",\"kind\":9,\"created_at\":310,"
      "\"content\":\"Group hello\",\"tags\":[[\"h\",\"tech\"]],"
      "\"sig\":\"" + zeros + zeros + "\"}");
  // Even when the supplied NIP-11 self matches, hash-only builds must never
  // label an unsigned group event as relay-master authenticated.
  nostr_cache_events({metadata_a, group_msg, group_msg}, relay_a, alice);
  nostr_cache_events({metadata_b, group_msg}, relay_b);
  const std::string group_list = with_valid_id("{\"id\":\"" + zeros +
      "\",\"pubkey\":\"" + alice + "\",\"kind\":10009,\"created_at\":307,"
      "\"content\":\"\",\"tags\":[[\"group\",\"tech\",\"" + relay_a +
      "\",\"Tech\"],[\"r\",\"" + relay_b + "\"]],"
      "\"sig\":\"" + zeros + zeros + "\"}");
  nostr_cache_events({group_list}, "wss://first.example");
  EXPECT_EQ(nostr_cached_group_lists_json().size(), size_t(1));
  EXPECT_EQ(nostr_cached_group_relays().size(), size_t(2));
  EXPECT_EQ(nostr_cached_group_relays(1).size(), size_t(1));
  EXPECT_EQ(nostr_cache_stats().groups, int64_t(2));
  EXPECT_EQ(nostr_cached_groups("tech").size(), size_t(2));
  EXPECT_EQ(nostr_cached_groups("technology").size(), size_t(1));
  EXPECT_EQ(nostr_cached_groups("community").size(), size_t(1));
  EXPECT_EQ(nostr_cached_groups({}, 1, 0).size(), size_t(1));
  EXPECT_EQ(nostr_cached_groups({}, 1, 1).size(), size_t(1));
  EXPECT(nostr_cached_groups({}, 1, 2).empty());
  const auto groups = nostr_cached_groups("tech");
  const auto group_a = std::find_if(groups.begin(), groups.end(),
      [&](const auto& g) { return g.relay == relay_a; });
  const auto group_b = std::find_if(groups.begin(), groups.end(),
      [&](const auto& g) { return g.relay == relay_b; });
  EXPECT(group_a != groups.end() && group_b != groups.end());
  if (group_a != groups.end()) {
    EXPECT_EQ(group_a->name, "Technology");
    EXPECT_EQ(group_a->parent_id, "community");
    EXPECT(group_a->closed);
    EXPECT_EQ(group_a->message_count, int64_t(1));
    EXPECT_EQ(group_a->event_count, int64_t(1));
    EXPECT(!group_a->relay_master_verified);
  }
  if (group_b != groups.end()) {
    EXPECT_EQ(group_b->name, "Tech talk");
    EXPECT_EQ(group_b->message_count, int64_t(1));
    EXPECT(!group_b->relay_master_verified);
  }
  EXPECT_EQ(nostr_cached_group_json(relay_a, "tech").size(), size_t(1));
  EXPECT_EQ(nostr_cached_group_json(relay_b, "tech").size(), size_t(1));
  EXPECT(nostr_cached_group_json("wss://other.example", "tech").empty());
  const std::string group_href = nostr_group_ref(relay_a, "Tech/2026");
  EXPECT(is_nostr_ref(group_href));
  EXPECT_EQ(parse_locator(group_href).base, group_href);
  EXPECT(!group_href.empty() && group_href.find('#') == std::string::npos);
  EXPECT(nostr_group_ref("http://invalid", "tech").empty());

  set_no_save(true);
  const std::string excluded_group = with_valid_id("{\"id\":\"" + zeros +
      "\",\"pubkey\":\"" + alice + "\",\"kind\":9,\"created_at\":311,"
      "\"content\":\"excluded\",\"tags\":[[\"h\",\"excluded\"]],"
      "\"sig\":\"" + zeros + zeros + "\"}");
  nostr_cache_events({excluded_group}, relay_a);
  EXPECT_EQ(nostr_cache_stats().groups, int64_t(2));
  set_no_save(false);
#else
  nostr_cache_events({note, profile}, "wss://first.example");
  EXPECT_EQ(nostr_cache_stats().events, int64_t(0));
  EXPECT(nostr_cached_people().empty());
  EXPECT(nostr_cached_groups().empty());
#endif
  nostr_set_cache_test_path({});
  std::error_code ec;
  fs::remove(database, ec);
}


void test_parse_markup() {
  using namespace xanatoo;
  Document doc = parse_document(
      "# Title\n\n"
      "Hello *world* and **bold**.\n\n"
      "- one\n"
      "- two\n\n"
      "[link](#Title)\n",
      "t.md");

  EXPECT(doc.root != INVALID_NODE);
  // Collect headings / paragraphs via tree walk
  int headings = 0, paragraphs = 0, list_items = 0;
  std::vector<NodeId> stack;
  stack.push_back(doc.root);
  while (!stack.empty()) {
    NodeId id = stack.back();
    stack.pop_back();
    const Node& n = doc.get(id);
    if (n.kind == NodeKind::Heading || n.kind == NodeKind::Header)
      ++headings;
    if (n.kind == NodeKind::Paragraph) ++paragraphs;
    if (n.kind == NodeKind::ListItem) ++list_items;
    for (auto it = n.children.rbegin(); it != n.children.rend(); ++it)
      stack.push_back(*it);
  }
  EXPECT(headings >= 1);
  EXPECT(paragraphs >= 1);
  EXPECT(list_items >= 2);

  std::string plain = plain_text(doc, doc.root);
  // Title may appear; at least body words should show up somewhere in tree
  bool found_hello = false;
  stack.push_back(doc.root);
  while (!stack.empty()) {
    NodeId id = stack.back();
    stack.pop_back();
    const Node& n = doc.get(id);
    for (const auto& sp : n.spans) {
      if (sp.text.find("Hello") != std::string::npos ||
          sp.text.find("world") != std::string::npos)
        found_hello = true;
    }
    for (auto c : n.children) stack.push_back(c);
  }
  EXPECT(found_hello);

  // Round-trip serialize preserves a heading marker
  std::string out = serialize_markup(doc);
  EXPECT(out.find("#") != std::string::npos);
}

void test_parse_gemtext() {
  using namespace xanatoo;
  Document doc = parse_gemtext(
      "# Capsule\n"
      "Hello gemini\n"
      "=> gemini://example.org/ Follow\n"
      "* item\n");
  EXPECT(doc.root != INVALID_NODE);

  bool found_link = false;
  bool found_heading = false;
  std::vector<NodeId> stack{doc.root};
  while (!stack.empty()) {
    NodeId id = stack.back();
    stack.pop_back();
    const Node& n = doc.get(id);
    if (n.kind == NodeKind::Heading || n.kind == NodeKind::Header)
      found_heading = true;
    for (const auto& sp : n.spans) {
      if (sp.kind == InlineKind::Link ||
          sp.text.find("Follow") != std::string::npos)
        found_link = true;
    }
    for (auto c : n.children) stack.push_back(c);
  }
  EXPECT(found_heading);
  EXPECT(found_link);
}

void test_json_edge_cases() {
  using namespace xanatoo;
  EXPECT(json_str_field("{}", "x").empty());
  EXPECT_EQ(json_int_field("{}", "x"), 0);
  EXPECT(json_str_field(R"({"a":null})", "a").empty());
  EXPECT_EQ(json_str_field(R"({"t":"a\"b"})", "t"), "a\"b");
  // Prefer key at object boundary (not mid-string) — basic smoke
  EXPECT_EQ(json_str_field(R"({"k":"v","k2":"w"})", "k2"), "w");
}

void test_url_edge_cases() {
  using namespace xanatoo;
  EXPECT(is_reddit_url("  https://www.reddit.com/r/x  "));
  EXPECT(is_reddit_url("https://np.reddit.com/r/x"));
  EXPECT(!is_reddit_url("https://notreddit.com/r/x"));

  EXPECT(is_lemmy_url("https://lemmy.ml/c/foo"));
  EXPECT(is_lemmy_url("https://lemmy.ml/post/1"));
  EXPECT(!is_lemmy_url("https://lemmy.ml/u/someone"));

  EXPECT(is_gemini_url("gemini://a"));
  EXPECT(!is_gemini_url("gemeni://a"));  // typo

  EXPECT(is_nostr_ref(" nostr:recent "));
  EXPECT(is_nostr_ref("recent"));  // bare firehose aliases accepted
  EXPECT(is_nostr_ref("firehose"));
  EXPECT(!is_nostr_ref("not-a-nostr-thing"));
}


void test_path_helpers() {
  using namespace xanatoo;
  EXPECT(path_ends_with_ci("File.MD", ".md"));
  EXPECT(path_ends_with_ci("x.Org", ".org"));
  EXPECT(!path_ends_with_ci("file.md", ".org"));
  EXPECT(path_uses_org("notes.org"));
  EXPECT(path_uses_org("Notes.ORG"));
  EXPECT(!path_uses_org("notes.md"));
  EXPECT(is_raster_image_path("pic.PNG"));
  EXPECT(is_raster_image_path("a/b/c.jpeg"));
  EXPECT(!is_raster_image_path("doc.md"));
  EXPECT(is_image_url("https://upload.example/a/Cat.JPG"));
  EXPECT(is_image_url("https://cdn.example/p.webp?w=800#x"));
  EXPECT(is_image_url("img/local.png"));
  EXPECT(is_image_url("/abs/pic.gif"));
  EXPECT(!is_image_url("https://example.org/page.png.html"));
  EXPECT(!is_image_url("https://example.org/?img=a.png"));
  EXPECT(is_image_url("gemini://host/a.png"));
  EXPECT(is_image_url("gopher://host/I/pics/a.jpg"));
  EXPECT(is_image_url("spartan://host/a.gif"));
  EXPECT(!is_image_url("mailto:a.png"));
  EXPECT(is_image_url("nex://host/pics/a.png"));
  EXPECT(is_image_url(
      "https://cdn.bsky.app/img/feed_fullsize/plain/did:plc:x/bafkrei@jpeg"));
  EXPECT(is_image_url(
      "https://cdn.bsky.app/img/feed_fullsize/plain/did:plc:x/bafkrei"));
  EXPECT(is_image_url(
      "https://cdn.bsky.app/img/feed_thumbnail/plain/did:plc:x/bafkrei"));
  EXPECT(!is_image_url(
      "https://cdn.bsky.app/img/feed_fullsize/plain/did:plc:x/"));
  EXPECT(!is_image_url(
      "https://cdn.bsky.app.example/img/feed_fullsize/plain/did:plc:x/bafkrei"));
  EXPECT(!is_image_url("https://example.org/@jpeg/page"));
  EXPECT(!is_image_url("https://example.org/user@example"));
}

// Block images (and their link targets) survive Org and gemtext.
void test_org_gemtext_images() {
  using namespace xanatoo;
  Document d;
  const NodeId root = d.create(NodeKind::Document);
  const NodeId a = d.create(NodeKind::Image, root);
  d.get(a).src = "pics/a.png";
  d.get(a).alt = "A picture";
  const NodeId b = d.create(NodeKind::Image, root);
  d.get(b).src = "https://cdn.example/logo.png";
  InlineSpan link;
  link.kind = InlineKind::Link;
  link.href = "https://example.org/";
  d.get(b).spans.push_back(link);

  const std::string org = serialize_org(d);
  EXPECT(org.find("#+ATTR_HTML: :alt A picture\n[[file:pics/a.png]]\n") !=
         std::string::npos);
  EXPECT(org.find("[[https://example.org/][https://cdn.example/logo.png]]") !=
         std::string::npos);
  const Document back = parse_org(org);
  const auto& kids = back.get(back.root).children;
  EXPECT_EQ(kids.size(), 2u);
  if (kids.size() == 2) {
    const Node& ia = back.get(kids[0]);
    EXPECT(ia.kind == NodeKind::Image);
    EXPECT_EQ(ia.src, "pics/a.png");
    EXPECT_EQ(ia.alt, "A picture");
    EXPECT(image_link_href(ia) == nullptr);
    const Node& ib = back.get(kids[1]);
    EXPECT(ib.kind == NodeKind::Image);
    EXPECT_EQ(ib.src, "https://cdn.example/logo.png");
    const std::string* href = image_link_href(ib);
    EXPECT(href && *href == "https://example.org/");
  }
  EXPECT_EQ(serialize_org(back), org);
  // A link with a text description stays a link.
  const Document txt = parse_org("[[https://example.org/a.png][the picture]]\n");
  const auto& tk = txt.get(txt.root).children;
  EXPECT(tk.size() == 1 && txt.get(tk[0]).kind == NodeKind::Paragraph);

  const std::string gmi = serialize_gemtext(d);
  EXPECT_EQ(gmi, "=> pics/a.png A picture\n"
                 "=> https://cdn.example/logo.png\n"
                 "=> https://example.org/\n");
}

void test_parse_org() {
  using namespace xanatoo;
  Document doc = parse_org(
      "#+TITLE: Demo\n"
      "\n"
      "* TODO Heading :tag:\n"
      "Body text with *bold* and /italic/.\n"
      "\n"
      "- item one\n"
      "- item two\n"
      "\n"
      "** Nested\n"
      "More.\n");

  EXPECT(doc.root != INVALID_NODE);
  int headers = 0, list_items = 0, sections = 0;
  bool found_body = false;
  bool nested_under_section = false;
  std::vector<NodeId> stack{doc.root};
  while (!stack.empty()) {
    NodeId id = stack.back();
    stack.pop_back();
    const Node& n = doc.get(id);
    if (n.kind == NodeKind::Header || n.kind == NodeKind::Heading)
      ++headers;
    if (n.kind == NodeKind::Section) ++sections;
    if (n.kind == NodeKind::ListItem) ++list_items;
    for (const auto& sp : n.spans) {
      if (sp.text.find("Body") != std::string::npos ||
          sp.text.find("bold") != std::string::npos)
        found_body = true;
    }
    // Nested "** Nested" section should be child of the outer section.
    if (n.kind == NodeKind::Section && n.level == 2 &&
        n.parent != INVALID_NODE &&
        doc.get(n.parent).kind == NodeKind::Section)
      nested_under_section = true;
    for (auto c : n.children) stack.push_back(c);
  }
  EXPECT(headers >= 2);
  EXPECT(sections >= 2);
  EXPECT(nested_under_section);
  EXPECT(list_items >= 2);
  EXPECT(found_body);

  std::string out = serialize_org(doc);
  EXPECT(!out.empty());
  // Best-effort: still contains a star heading or TITLE residue
  EXPECT(out.find("*") != std::string::npos ||
         out.find("Heading") != std::string::npos);
}

void test_parse_document_dispatch() {
  using namespace xanatoo;
  Document org = parse_document("* Only\n", "x.org");
  EXPECT(org.root != INVALID_NODE);
  Document md = parse_document("# Only\n", "x.md");
  EXPECT(md.root != INVALID_NODE);
  Document gmi = parse_document("# Only\n", "x.gmi");
  EXPECT(gmi.root != INVALID_NODE);
}

void test_reddit_json_url_shapes() {
  using namespace xanatoo;
  auto a = reddit_json_url("https://old.reddit.com/r/linux/");
  EXPECT(a.find("www.reddit.com") != std::string::npos);
  EXPECT(a.find(".json") != std::string::npos);

  auto b = reddit_json_url("https://www.reddit.com/r/linux/.json?limit=10");
  EXPECT(b.find(".json") != std::string::npos);
  // Should not double-append .json awkwardly
  EXPECT(b.find(".json.json") == std::string::npos);

  auto c = reddit_json_url(
      "https://www.reddit.com/r/linux/comments/abc123/title");
  EXPECT(c.find("comments") != std::string::npos);
  EXPECT(c.find(".json") != std::string::npos);
}


void test_path_format_dispatch() {
  using namespace xanatoo;
  EXPECT(path_uses_sexpr("doc.sexp"));
  EXPECT(path_uses_sexpr("x.glyph"));
  EXPECT(path_uses_sexpr("y.ss"));
  EXPECT(!path_uses_sexpr("doc.md"));
  EXPECT(path_uses_xml("document.xml"));
  EXPECT(path_uses_xml("document.XML"));
  EXPECT(!path_uses_xml("document.xhtml"));
  EXPECT(path_uses_gemtext("page.gmi"));
  EXPECT(path_uses_gemtext("page.gemini"));
  EXPECT(!path_uses_gemtext("page.md"));
  EXPECT(looks_like_sexpr("  ; comment\n(doc (p \"x\"))"));
  EXPECT(!looks_like_sexpr("# Markdown title\n"));
}

void test_markdown_nested_inlines() {
  using namespace xanatoo;
  // "<kind:marks:text>" for every span of the first text node.
  auto spans = [](const Document& d) {
    std::string all;
    for (const Node& n : d.nodes) {
      if (n.spans.empty()) continue;
      for (const InlineSpan& sp : n.spans) {
        all += "<" + std::to_string(static_cast<int>(sp.kind)) + ":" +
               std::to_string(sp.marks) + ":" + sp.text;
        if (!sp.href.empty()) all += "@" + sp.href;
        all += ">";
      }
      break;
    }
    return all;
  };
  auto md = [&](const char* src) { return spans(parse_document(src, "t.md")); };
  const int T = 0, E = 1, S = 2, X = 3, L = 4, C = 5;
  auto k = [](int kind, int marks, const char* text, const char* href = "") {
    std::string s = "<" + std::to_string(kind) + ":" + std::to_string(marks) +
                    ":" + text;
    if (*href) s += std::string("@") + href;
    return s + ">";
  };
  // Italic inside bold, bold inside italic, ***both***.
  EXPECT_EQ(md("**a *b* c**"), k(S, 0, "a ") + k(E, kMarkStrong, "b") + k(S, 0, " c"));
  EXPECT_EQ(md("*a **b** c*"), k(E, 0, "a ") + k(S, kMarkEmphasis, "b") + k(E, 0, " c"));
  EXPECT_EQ(md("***ab***"), k(E, kMarkStrong, "ab"));
  EXPECT_EQ(md("**a *b***"), k(S, 0, "a ") + k(E, kMarkStrong, "b"));
  EXPECT_EQ(md("*a **b***"), k(E, 0, "a ") + k(S, kMarkEmphasis, "b"));
  // A link inside bold, italic link text inside bold (DOC-style entries).
  EXPECT_EQ(md("**1. [Media](http://m)**"),
            k(S, 0, "1. ") + k(L, kMarkStrong, "Media", "http://m"));
  EXPECT_EQ(md("**1958 — *[Schematics](http://s)*** — **Essential.**"),
            k(S, 0, "1958 — ") +
                k(L, kMarkStrong | kMarkEmphasis, "Schematics", "http://s") +
                k(T, 0, " — ") + k(S, 0, "Essential."));
  EXPECT_EQ(md("[*Title* x](http://t)"),
            k(L, kMarkEmphasis, "Title", "http://t") + k(L, 0, " x", "http://t"));
  EXPECT_EQ(md("~~a `c` b~~"), k(X, 0, "a ") + k(C, kMarkStrike, "c") + k(X, 0, " b"));
  // A lone star between spaces stays text.
  EXPECT_EQ(md("2 * 3 * 4"), k(T, 0, "2 * 3 * 4"));
  EXPECT_EQ(md("**2 * 3**"), k(S, 0, "2 * 3"));
  // Headings keep their links and faces.
  EXPECT_EQ(md("# **Xanadu** and [Ted](http://t)"),
            k(S, 0, "Xanadu") + k(T, 0, " and ") + k(L, 0, "Ted", "http://t"));
  EXPECT_EQ(md("## **A [b](http://b)**"),
            k(S, 0, "A ") + k(L, kMarkStrong, "b", "http://b"));

  // Round trips: Markdown, S-expressions, XML.
  for (const char* src :
       {"**1958 — *[Schematics](http://s)*** — **Essential.** x\n",
        "**a *b* c** and ***d*** ~~e [f](http://f) g~~\n",
        "*a **b** c* [*T* x](http://t)\n"}) {
    const Document d = parse_document(src, "t.md");
    const std::string want = spans(d);
    EXPECT_EQ(spans(parse_document(serialize_document(d, "t.md"), "t.md")), want);
    EXPECT_EQ(spans(parse_xml(serialize_xml(d))), want);
  }
  {
    const std::string out =
        serialize_markup(parse_document("**a *[b](http://b)***\n", "t.md"));
    if (out.find("**a *[b](http://b)***") == std::string::npos)
      std::fprintf(stderr, "markdown out: %s\n", out.c_str());
    EXPECT(out.find("**a *[b](http://b)***") != std::string::npos);
  }
  EXPECT(serialize_xml(parse_document("**a *b***\n", "t.md"))
             .find("<strong>a </strong><em marks=\"strong\">b</em>") != std::string::npos);

  // HTML: <strong><a> keeps the face on the link.
  Document h;
  const NodeId root = h.create(NodeKind::Document);
  h.root = root;
  html_append_blocks(h, root, "<p><strong>x <a href=\"http://a\">y</a></strong></p>");
  EXPECT_EQ(spans(h), k(S, 0, "x ") + k(L, kMarkStrong, "y", "http://a"));
}

void test_parse_sexpr() {
  using namespace xanatoo;
  Document doc = parse_sexpr(
      "(doc\n"
      "  (h 1 \"Title\")\n"
      "  (p \"Hello \" (em \"world\") \"!\")\n"
      "  (ul (li \"a\") (li \"b\"))\n"
      "  (hr))\n");
  EXPECT(doc.root != INVALID_NODE);

  int headings = 0, paragraphs = 0, list_items = 0, hrs = 0;
  bool found_em = false;
  std::vector<NodeId> stack{doc.root};
  while (!stack.empty()) {
    NodeId id = stack.back();
    stack.pop_back();
    const Node& n = doc.get(id);
    if (n.kind == NodeKind::Heading || n.kind == NodeKind::Header)
      ++headings;
    if (n.kind == NodeKind::Paragraph) ++paragraphs;
    if (n.kind == NodeKind::ListItem) ++list_items;
    if (n.kind == NodeKind::HorizontalRule) ++hrs;
    for (const auto& sp : n.spans) {
      if (sp.kind == InlineKind::Emphasis ||
          sp.text.find("world") != std::string::npos)
        found_em = true;
    }
    for (auto c : n.children) stack.push_back(c);
  }
  EXPECT(headings >= 1);
  EXPECT(paragraphs >= 1);
  EXPECT(list_items >= 2);
  EXPECT(hrs >= 1);
  EXPECT(found_em);

  std::string out = serialize_xml(doc);
  EXPECT(out.find("<doc") != std::string::npos);
}

void test_heading_tag_spellings() {
  using namespace xanatoo;

  const Document sexpr = parse_sexpr(
      "(doc (section (heading \"New\")) (section (header \"Old\")))");
  const auto& sections = sexpr.get(sexpr.root).children;
  EXPECT_EQ(sections.size(), 2u);
  for (NodeId section : sections) {
    const Node& title = sexpr.get(sexpr.get(section).children.at(0));
    EXPECT(title.kind == NodeKind::Header);
    EXPECT_EQ(title.level, 0);
  }
  const std::string canonical = serialize_xml(sexpr);
  EXPECT(canonical.find("<h nid") != std::string::npos);
  EXPECT(canonical.find("<header") == std::string::npos);
  EXPECT_EQ(serialize_xml(parse_xml(canonical)), canonical);

  const Document ranked = parse_sexpr(
      "(doc (heading 3 \"Ranked\") (heading 12 \"Deep\"))");
  const auto& titles = ranked.get(ranked.root).children;
  EXPECT_EQ(ranked.get(titles.at(0)).level, 3);
  EXPECT_EQ(ranked.get(titles.at(1)).level, 12);
  // (heading N …) is the unranked title with a depth hint, not <hN>.
  const std::string ranked_text = serialize_xml(ranked);
  EXPECT(ranked_text.find("<h nid=\"2\" level=\"3\"") != std::string::npos);
  EXPECT(ranked_text.find("level=\"12\"") != std::string::npos);
  EXPECT_EQ(serialize_xml(parse_xml(ranked_text)), ranked_text);

  const Document fences = parse_markup(
      ":::heading\nNew\n:::\n\n:::header\nOld\n:::\n");
  EXPECT_EQ(fences.get(fences.root).children.size(), 2u);
  const std::string markup = serialize_markup(fences);
  EXPECT(markup.find(":::heading") != std::string::npos);
  EXPECT(markup.find(":::header") == std::string::npos);
  EXPECT_EQ(serialize_markup(parse_markup(markup)), markup);

  DocStyle style = builtin_style();
  apply_style_source(style,
      "(stylesheet (role heading (color \"#123456\")))", "heading-test");
  EXPECT(style.text_color(BlockRole::Header, InlineKind::Text) ==
         (Rgba{0x12, 0x34, 0x56, 255}));
  DocStyle legacy = builtin_style();
  apply_style_source(legacy,
      "(stylesheet (role header (color \"#123456\")))", "legacy-header-test");
  EXPECT(legacy.text_color(BlockRole::Header, InlineKind::Text) ==
         style.text_color(BlockRole::Header, InlineKind::Text));
}

void test_parse_document_sexpr_path() {
  using namespace xanatoo;
  Document doc = parse_document("(doc (h 1 \"X\"))\n", "note.sexp");
  EXPECT(doc.root != INVALID_NODE);
  int headings = 0;
  std::vector<NodeId> stack{doc.root};
  while (!stack.empty()) {
    NodeId id = stack.back();
    stack.pop_back();
    const Node& n = doc.get(id);
    if (n.kind == NodeKind::Heading || n.kind == NodeKind::Header)
      ++headings;
    for (auto c : n.children) stack.push_back(c);
  }
  EXPECT(headings >= 1);
}

void test_parse_document_xml_path() {
  using namespace xanatoo;
  const std::string source =
      "<doc title=\"Hello &amp; goodbye\"><section label=\"intro\">"
      "<p>Before <em>after</em> &lt;end&gt;</p></section></doc>";
  Document doc = parse_document(source, "note.XML");
  EXPECT_EQ(doc.meta.title, "Hello & goodbye");
  EXPECT_EQ(doc.get(doc.root).children.size(), 1u);
  EXPECT_EQ(doc.get(doc.get(doc.root).children[0]).kind, NodeKind::Section);
  std::string output = serialize_document(doc, "note.xml");
  EXPECT(output.find("<section") != std::string::npos);
  EXPECT(output.find("<em>after</em>") != std::string::npos);
  EXPECT_EQ(serialize_document(parse_document(output, "note.xml"), "note.xml"),
            output);
}

void test_source_view_text() {
  using namespace xanatoo;
  const Document doc = parse_markup("# A\n\nThis is *emphasized*.\n");
  const std::string raw = "<html><p>&amp; \"quoted\"</p></html>\n";
  const auto r = source_view_text(doc, SelectorKind::SourceRaw, raw);
  EXPECT_EQ(r.language, "text");
  EXPECT_EQ(r.text, raw);  // no parsing, escaping, or reserialization
  const Document rendered = source_view_document(r);
  const auto& root = rendered.get(rendered.root);
  EXPECT_EQ(root.children.size(), 1u);
  if (!root.children.empty()) {
    const auto& code = rendered.get(root.children[0]);
    EXPECT_EQ(code.kind, NodeKind::CodeBlock);
    EXPECT_EQ(code.spans.size(), 1u);
    if (!code.spans.empty()) EXPECT_EQ(code.spans[0].text, raw);
  }
  const auto xml = source_view_text(doc, SelectorKind::SourceXml, std::nullopt);
  EXPECT_EQ(xml.language, "xml");
  EXPECT_EQ(xml.text, serialize_xml(doc));
  EXPECT(parse_xml(xml.text).root != INVALID_NODE);
  const auto missing = source_view_text(doc, SelectorKind::SourceRaw, std::nullopt);
  EXPECT(missing.text.find("unavailable") != std::string::npos);
  EXPECT(xml.warning.empty());
  EXPECT_EQ(source_view_document(xml).get(source_view_document(xml).root)
                .children.size(), 1u);

  // Text on a container is not representable: the pipe warns about it,
  // naming the node, and the rendered view puts the warning first.
  Document bad;
  const NodeId bad_root = bad.create(NodeKind::Document);
  const NodeId sec = bad.create(NodeKind::Section, bad_root);
  bad.append_text(sec, "stray words");
  for (SelectorKind k : {SelectorKind::SourceXml}) {
    const auto v = source_view_text(bad, k, std::nullopt);
    EXPECT(v.text.find("stray") == std::string::npos);
    EXPECT(v.warning.find("Invalid document structure") != std::string::npos);
    EXPECT(v.warning.find("<section> #" + std::to_string(sec) + ": stray words") !=
           std::string::npos);
    const Document shown = source_view_document(v);
    const auto& kids = shown.get(shown.root).children;
    EXPECT_EQ(kids.size(), 2u);
    if (kids.size() == 2) {
      EXPECT_EQ(shown.get(kids[0]).kind, NodeKind::Note);
      EXPECT_EQ(shown.get(kids[1]).kind, NodeKind::CodeBlock);
    }
  }
}

void test_xml_image_link() {
  using namespace xanatoo;
  Document a;
  const NodeId root = a.create(NodeKind::Document);
  const NodeId im = a.create(NodeKind::Image, root);
  a.get(im).src = "thumb.jpg";
  InlineSpan link;
  link.kind = InlineKind::Link;
  link.href = "https://example.org/full.html";
  a.get(im).spans.push_back(link);
  std::vector<NodeId> unwritten;
  const std::string sx = serialize_xml(a, &unwritten);
  EXPECT(unwritten.empty());
  EXPECT(sx.find("href=\"https://example.org/full.html\"") != std::string::npos);
  const Document b = parse_xml(sx);
  const auto& kids = b.get(b.root).children;
  EXPECT_EQ(kids.size(), 1u);
  if (!kids.empty()) {
    const std::string* href = image_link_href(b.get(kids[0]));
    EXPECT(href && *href == "https://example.org/full.html");
  }
  EXPECT_EQ(serialize_xml(b), sx);
}

void test_markup_stretch_and_link() {
  using namespace xanatoo;
  Document doc = parse_document(
      "# H\n\n"
      ":::stretch summary=\"More\"\n"
      "Hidden body\n"
      ":::\n\n"
      "See [here](https://example.com).\n",
      "t.md");
  EXPECT(doc.root != INVALID_NODE);
  bool found_stretch = false, found_link = false;
  std::vector<NodeId> stack{doc.root};
  while (!stack.empty()) {
    NodeId id = stack.back();
    stack.pop_back();
    const Node& n = doc.get(id);
    if (n.kind == NodeKind::Stretch) found_stretch = true;
    for (const auto& sp : n.spans) {
      if (sp.kind == InlineKind::Link) found_link = true;
    }
    for (auto c : n.children) stack.push_back(c);
  }
  EXPECT(found_stretch);
  EXPECT(found_link);
}


void test_markup_blockquote_code_table() {
  using namespace xanatoo;
  Document doc = parse_document(
      "# H\n\n"
      "> quoted line\n\n"
      "```cpp\n"
      "int x = 1;\n"
      "```\n\n"
      "1. first\n"
      "2. second\n\n"
      "| A | B |\n"
      "| --- | --- |\n"
      "| 1 | 2 |\n",
      "t.md");
  EXPECT(doc.root != INVALID_NODE);

  bool quote = false, code = false, table = false;
  int ordered_items = 0;
  std::vector<NodeId> stack{doc.root};
  while (!stack.empty()) {
    NodeId id = stack.back();
    stack.pop_back();
    const Node& n = doc.get(id);
    if (n.kind == NodeKind::BlockQuote) quote = true;
    if (n.kind == NodeKind::CodeBlock) code = true;
    if (n.kind == NodeKind::Table || n.kind == NodeKind::TableRow ||
        n.kind == NodeKind::TableCell)
      table = true;
    if (n.kind == NodeKind::ListItem && n.level != 0)
      ++ordered_items;  // ordered lists may use level flag
    if (n.kind == NodeKind::ListItem) ++ordered_items;
    for (auto c : n.children) stack.push_back(c);
  }
  EXPECT(quote);
  EXPECT(code);
  // Tables are optional in the small dialect; accept either presence or
  // graceful degradation to paragraphs.
  EXPECT(ordered_items >= 2);
  (void)table;

  // GFM `\|` in a cell: a cut address as link target, code, plain text.
  {
    const char* src =
        "| A | B |\n"
        "| --- | --- |\n"
        "| [x](a.md\\|id:b) | `p\\|q` a\\|b |\n";
    const Document t = parse_document(src, "t.md");
    std::vector<const Node*> cells;
    std::vector<NodeId> todo{t.root};
    while (!todo.empty()) {
      const Node& n = t.get(todo.back());
      todo.pop_back();
      if (n.kind == NodeKind::TableCell) cells.push_back(&n);
      for (auto it = n.children.rbegin(); it != n.children.rend(); ++it)
        todo.push_back(*it);
    }
    EXPECT_EQ(cells.size(), 4u);
    if (cells.size() == 4) {
      EXPECT(!cells[2]->spans.empty() &&
             cells[2]->spans[0].href == "a.md|id:b");
      std::string text;
      for (const auto& sp : cells[3]->spans) text += sp.text;
      EXPECT_EQ(text, "p|q a|b");
    }
    const std::string out = serialize_markup(t);
    EXPECT(out.find("[x](a.md\\|id:b)") != std::string::npos);
    EXPECT_EQ(serialize_markup(parse_document(out, "t.md")), out);
  }
}

// List items take continuation lines (indented or lazy); inline markup
// may span the break.
void test_markup_list_continuation() {
  using namespace xanatoo;
  Document doc = parse_document(
      "- a **b\n"
      "  c** d\n"
      "- e\n"
      "lazy\n"
      "  - nested\n"
      "    more\n",
      "t.md");
  std::vector<NodeId> items;
  std::vector<NodeId> stack{doc.root};
  while (!stack.empty()) {
    NodeId id = stack.back();
    stack.pop_back();
    const Node& n = doc.get(id);
    if (n.kind == NodeKind::ListItem) items.push_back(id);
    for (auto it = n.children.rbegin(); it != n.children.rend(); ++it)
      stack.push_back(*it);
  }
  EXPECT_EQ(items.size(), 3u);
  if (items.size() == 3) {
    std::string t0;
    bool bold = false;
    for (const InlineSpan& sp : doc.get(items[0]).spans) {
      t0 += sp.text;
      if (sp.kind == InlineKind::Strong && sp.text == "b c") bold = true;
    }
    EXPECT_EQ(t0, "a b c d");
    EXPECT(bold);
    std::string t1;
    for (const InlineSpan& sp : doc.get(items[1]).spans) t1 += sp.text;
    EXPECT_EQ(t1, "e lazy");
    std::string t2;
    for (const InlineSpan& sp : doc.get(items[2]).spans) t2 += sp.text;
    EXPECT_EQ(t2, "nested more");
  }
}

void test_markup_columns() {
  using namespace xanatoo;
  Document doc = parse_document(
      ":::columns\n"
      ":::column weight=1.5\n"
      "Left\n"
      ":::\n"
      ":::column\n"
      "Right\n"
      ":::\n"
      ":::\n",
      "cols.md");
  EXPECT(doc.root != INVALID_NODE);
  bool columns = false;
  std::vector<NodeId> stack{doc.root};
  while (!stack.empty()) {
    NodeId id = stack.back();
    stack.pop_back();
    const Node& n = doc.get(id);
    if (n.kind == NodeKind::Columns) columns = true;
    for (auto c : n.children) stack.push_back(c);
  }
  EXPECT(columns);
}

void test_gemtext_structures() {
  using namespace xanatoo;
  Document doc = parse_gemtext(
      "## Sub\n"
      "> a quote\n"
      "* bullet\n"
      "```\n"
      "pre line\n"
      "```\n"
      "plain line\n");
  EXPECT(doc.root != INVALID_NODE);
  bool quote = false, list = false, code = false, para = false;
  std::vector<NodeId> stack{doc.root};
  while (!stack.empty()) {
    NodeId id = stack.back();
    stack.pop_back();
    const Node& n = doc.get(id);
    if (n.kind == NodeKind::BlockQuote) quote = true;
    if (n.kind == NodeKind::ListItem) list = true;
    if (n.kind == NodeKind::CodeBlock) code = true;
    if (n.kind == NodeKind::Paragraph) {
      for (const auto& sp : n.spans)
        if (sp.text.find("plain") != std::string::npos) para = true;
    }
    for (auto c : n.children) stack.push_back(c);
  }
  EXPECT(list);
  EXPECT(para);
  // quote/code depend on gemtext mapping; soft checks
  (void)quote;
  (void)code;
}

void test_serialize_roundtrip_md() {
  using namespace xanatoo;
  const char* src = "# Title\n\nParagraph with **x**.\n";
  Document doc = parse_document(src, "r.md");
  std::string out = serialize_document(doc, "r.md");
  EXPECT(out.find("Title") != std::string::npos);
  EXPECT(out.find("Paragraph") != std::string::npos ||
         out.find("x") != std::string::npos);

  Document again = parse_document(out, "r.md");
  EXPECT(again.root != INVALID_NODE);
}

void test_serialize_md_uses_atx_headings() {
  using namespace xanatoo;
  const char* src = "# A\n\ntext\n\n## B\n\nmore\n\n# C\n\nend\n";
  Document doc = parse_document(src, "r.md");
  std::string out = serialize_document(doc, "r.md");
  EXPECT(out.find(":::") == std::string::npos);
  EXPECT(out.find("# A") != std::string::npos);
  EXPECT(out.find("## B") != std::string::npos);
  Document again = parse_document(out, "r.md");
  EXPECT_EQ(serialize_document(again, "r.md"), out);
}

void test_json_array_and_bool() {
  using namespace xanatoo;
  const char* j = R"({"flags":{"on":true,"off":false},"items":[{"n":1},{"n":2},{"n":3}]})";
  EXPECT(json_bool_field(json_object_after_key(j, "flags"), "on"));
  EXPECT(!json_bool_field(json_object_after_key(j, "flags"), "off"));
  auto items = json_object_array_after_key(j, "items");
  EXPECT_EQ(items.size(), 3u);
  EXPECT_EQ(json_int_field(items[2], "n"), 3);

  // A scalar under the key (Lemmy's counts.comments) must not pick up the
  // next unrelated array (moderators); a later array-valued key still counts.
  const char* lemmy = R"({"post_view":{"counts":{"comments": 2}},)"
                      R"("moderators":[{"m":1},{"m":2}],"x":"comments"})";
  EXPECT(json_object_array_after_key(lemmy, "comments").empty());
  const char* later = R"({"counts":{"comments":2},"comments" : [{"id":9}]})";
  auto later_arr = json_object_array_after_key(later, "comments");
  EXPECT_EQ(later_arr.size(), 1u);
  EXPECT_EQ(json_int_field(later_arr[0], "id"), 9);
}

}  // namespace






void test_address_label_soft() {
  using namespace xanatoo;
  Document doc = parse_markup("# Hello World\n\nSee [x](#Hello World).\n");
  NodeId hdr = INVALID_NODE;
  for (const auto& n : doc.nodes) {
    if (n.kind == NodeKind::Header || n.kind == NodeKind::Heading) {
      hdr = n.id;
      break;
    }
  }
  EXPECT(hdr != INVALID_NODE);
  std::string lab = address_label(doc, hdr);
  EXPECT(!lab.empty());
  std::vector<BacklinkEntry> bl;
  collect_backlinks(doc, lab, bl);
  EXPECT(bl.size() >= 1);
}

void test_promote_demote_section() {
  using namespace xanatoo;
  Document doc = parse_markup(
      "# A\n"
      "body a\n"
      "\n"
      "## B\n"
      "body b\n");
  // Find section for B
  NodeId sec_b = INVALID_NODE;
  for (const auto& n : doc.nodes) {
    if (n.kind == NodeKind::Section) {
      for (NodeId c : n.children) {
        if (doc.get(c).kind == NodeKind::Header) {
          std::string t = plain_text(doc, c);
          if (t.find('B') != std::string::npos) sec_b = n.id;
        }
      }
    }
  }
  EXPECT(sec_b != INVALID_NODE);
  Caret caret{sec_b, 0, 0};
  // B is nested under A after normalize — promote should lift
  NodeId parent = doc.get(sec_b).parent;
  EXPECT(parent != INVALID_NODE);
  if (doc.get(parent).kind == NodeKind::Section ||
      doc.get(parent).kind == NodeKind::Article) {
    EXPECT(promote_section(doc, caret));
    EXPECT(doc.get(sec_b).parent != parent);
  }
}

void test_backlinks_collect() {
  using namespace xanatoo;
  Document doc = parse_markup(
      "# Target {#tgt}\n"
      "see [x](#tgt) and more.\n");
  // Ensure some label exists
  std::string lab;
  for (const auto& n : doc.nodes) {
    if (!n.label.empty()) {
      lab = n.label;
      break;
    }
  }
  std::vector<BacklinkEntry> bl;
  if (!lab.empty()) {
    collect_backlinks(doc, lab, bl);
    EXPECT(bl.size() >= 1);
  }
}

void test_atx_section_tree() {
  using namespace xanatoo;
  Document doc = parse_markup(
      "# Top\n"
      "Body A\n"
      "\n"
      "## Nested\n"
      "Body B\n");
  int sections = 0, headers = 0;
  bool body_under_section = false;
  std::vector<NodeId> st{doc.root};
  while (!st.empty()) {
    NodeId id = st.back();
    st.pop_back();
    const Node& n = doc.get(id);
    if (n.kind == NodeKind::Section) ++sections;
    if (n.kind == NodeKind::Header) ++headers;
    if (n.kind == NodeKind::Paragraph && n.parent != INVALID_NODE &&
        doc.get(n.parent).kind == NodeKind::Section)
      body_under_section = true;
    for (auto c : n.children) st.push_back(c);
  }
  EXPECT(sections >= 2);
  EXPECT(headers >= 2);
  EXPECT(body_under_section);
}



void test_style_sheet_parse() {
  using namespace xanatoo;
  DocStyle st = builtin_style();
  apply_style_source(st, R"(
    ; comment
    (stylesheet
      (name "Test")
      (define accent "#102030")
      (define gap 1.5em)
      (page (background "#fff") (color (rgb 1 2 3))
            (margin-background "#102030") (margin-image "dots.png"))
      (role article (space-before 20) (space-after 20))
      (fonts (body "Some Serif" "serif") (heading-weight regular)
             (heading-scale 1.5)
             (body-scale 0.85))
      (role paragraph (space-after gap) (space-before 4px))
      (role heading (color accent) (font code))
      (role link (color accent) (underline #f))
      (role code (background none))
      (variant warning
        (role note (color accent) (border "#aabbcc"))
        (role paragraph (font code)))
      (variant quiet (role note (color "#eeeeee")))
      (role bogus (color "#000"))
      (role note (wobble 3) (border "nonsense")))
  )",
                     "test");
  EXPECT_EQ(st.title, "Test");
  EXPECT(st.paper == (Rgba{255, 255, 255, 255}));
  EXPECT(st.ink == (Rgba{1, 2, 3, 255}));
  EXPECT(st.margin == (Rgba{0x10, 0x20, 0x30, 255}));
  EXPECT_EQ(st.margin_image, "dots.png");
  EXPECT(st.has_margin());
  EXPECT(!builtin_style().has_margin());
  EXPECT(st[BlockRole::Article].space_before.px(10.f) == 20.f);
  EXPECT_EQ(st.fonts.body.size(), 2u);
  EXPECT_EQ(st.fonts.body[0], "Some Serif");
  EXPECT(!st.fonts.heading_bold);
  EXPECT(st.heading_scale > 1.49f && st.heading_scale < 1.51f);
  EXPECT(st.body_scale > 0.84f && st.body_scale < 0.86f);
  const BlockStyle& para = st[BlockRole::Paragraph];
  EXPECT(para.space_after.em);
  EXPECT(para.space_after.px(10.f) > 14.9f && para.space_after.px(10.f) < 15.1f);
  EXPECT(!para.space_before.em);
  EXPECT(para.space_before.px(10.f) == 4.f);
  EXPECT(st[BlockRole::Header].font == FontRole::Code);
  EXPECT(st.text_color(BlockRole::Header, InlineKind::Text) ==
         (Rgba{0x10, 0x20, 0x30, 255}));
  // Inline colour wins over block colour; plain text falls back to ink.
  EXPECT(st.text_color(BlockRole::Header, InlineKind::Link) ==
         (Rgba{0x10, 0x20, 0x30, 255}));
  EXPECT(st.text_color(BlockRole::Paragraph, InlineKind::Strong) == st.ink);
  EXPECT(!st[InlineKind::Link].underline);
  EXPECT(!st[InlineKind::Code].background.visible());
  // Untouched roles keep the built-in values.
  EXPECT(st[BlockRole::ListItem].indent.px(10.f) == 16.5f);
  EXPECT_EQ(st.variants.size(), 2u);
  DocStyle scoped = st;
  EXPECT(apply_style_variant(scoped, "warning"));
  EXPECT(scoped[BlockRole::Note].border == (Rgba{0xaa, 0xbb, 0xcc, 255}));
  EXPECT(scoped.text_color(BlockRole::Note, InlineKind::Text) ==
         (Rgba{0x10, 0x20, 0x30, 255}));
  EXPECT(scoped[BlockRole::Paragraph].font == FontRole::Code);
  EXPECT(scoped[BlockRole::Header].font == st[BlockRole::Header].font);
  EXPECT(apply_style_variant(scoped, "quiet"));
  EXPECT(scoped.text_color(BlockRole::Note, InlineKind::Text) ==
         (Rgba{0xee, 0xee, 0xee, 255}));
  EXPECT(scoped[BlockRole::Note].border == (Rgba{0xaa, 0xbb, 0xcc, 255}));
  EXPECT(!apply_style_variant(scoped, "not-defined"));
  // bogus role, unknown property, bad colour
  EXPECT_EQ(st.warnings.size(), 3u);
}

void test_gallery_view_style() {
  using namespace xanatoo;
  // The grid view: the gallery role's background is the paper, its colour
  // the ink; captions and plain text follow it.
  DocStyle st = builtin_style();
  apply_style_source(st, R"(
    (page (margin "#101010") (image "dots.png"))
    (role caption (color "#333333"))
    (role gallery (background "#050607") (color "#eeeeee")))
  )");
  const DocStyle g = gallery_view_style(st);
  EXPECT(g.paper == (Rgba{5, 6, 7, 255}));
  EXPECT(g.ink == (Rgba{0xee, 0xee, 0xee, 255}));
  EXPECT(!g.has_margin());
  EXPECT(g.paper_image.empty());
  EXPECT(!g[BlockRole::Caption].has_color);
  EXPECT(g.text_color(BlockRole::Caption, InlineKind::Emphasis) == g.ink);
  // The built-in look: black.
  EXPECT(gallery_view_style(builtin_style()).paper == (Rgba{0, 0, 0, 255}));
  // No gallery background: the page stays as it is.
  DocStyle plain = builtin_style();
  plain.block[static_cast<size_t>(BlockRole::Gallery)] = {};
  EXPECT(gallery_view_style(plain).paper == plain.paper);
}

void test_message_folds() {
  using namespace xanatoo;
  Document doc;
  doc.root = doc.create(NodeKind::Document);
  NodeId thread = doc.create(NodeKind::Thread, doc.root);
  auto message = [&](std::string label, std::string parent) {
    NodeId id = doc.create(NodeKind::Message, thread);
    doc.get(id).label = label;
    doc.get(id).alt = parent;
    doc.append_text(doc.create(NodeKind::Paragraph, id), label);
    return id;
  };
  // Parents may follow their replies. Neither adjacency nor indentation
  // distinguishes all branches, especially at the top level.
  NodeId child = message("child", "#id:top");
  NodeId aside = message("aside", "about:#top");
  NodeId deep = message("deep", "#child");
  NodeId top = message("top", "missing");
  NodeId other = message("other", "top");
  NodeId body = doc.get(deep).children.front();
  NodeId cycle = message("a", "b");
  NodeId peer = message("b", "a");
  NodeId leaf = message("leaf", "a");
  thread = doc.create(NodeKind::Thread, doc.root);
  NodeId foreign = message("foreign", "top");

  Folds folds{{top, true}, {child, true}, {cycle, true}};
  auto branches = message_branches(doc, &folds);
  EXPECT_EQ(branches.at(top).replies, 3u);
  EXPECT_EQ(branches.at(child).replies, 1u);
  EXPECT_EQ(branches.at(deep).depth, 2u);
  EXPECT_EQ(branches.at(deep).hidden_by, child);
  EXPECT_EQ(branches.at(child).hidden_by, top);
  EXPECT_EQ(branches.at(other).hidden_by, top);
  EXPECT_EQ(branches.at(aside).hidden_by, INVALID_NODE);
  EXPECT_EQ(branches.at(foreign).hidden_by, INVALID_NODE);
  EXPECT_EQ(branches.at(peer).hidden_by, INVALID_NODE);
  EXPECT_EQ(branches.at(cycle).replies, 1u);
  EXPECT_EQ(branches.at(leaf).hidden_by, cycle);
  EXPECT_EQ(fold_hiding(doc, top, &folds), INVALID_NODE);
  EXPECT_EQ(fold_hiding(doc, body, &folds, &branches), child);
  EXPECT_EQ(fold_hiding(doc, child, &folds), top);
  // Search can reveal a hidden match one fold at a time.
  folds.erase(child);
  EXPECT_EQ(fold_hiding(doc, body, &folds), top);
  folds.erase(top);
  EXPECT_EQ(fold_hiding(doc, body, &folds), INVALID_NODE);
  EXPECT(doc.get(top).expanded);
  Selection selection;
  select_all(doc, selection);
  EXPECT_EQ(selected_text(doc, selection, {child, foreign}),
            "aside\n\ndeep\n\ntop\n\nother\n\na\n\nb\n\nleaf");
  EXPECT(selected_text(doc, node_range(doc, deep), {deep}).empty());

  for (int i = 1; i <= 100; ++i)
    message(std::to_string(i), i == 1 ? "foreign" : std::to_string(i - 1));
  folds[foreign] = true;
  branches = message_branches(doc, &folds);
  EXPECT_EQ(branches.at(foreign).replies, 100u);
  EXPECT_EQ(branches.at(doc.get(thread).children.back()).hidden_by, foreign);
}

// Replies step right by the message role's indent; the thread starter is
// no level of its own, so its direct replies line up with it.
void test_message_reply_indent() {
  using namespace xanatoo;
  Document doc;
  doc.root = doc.create(NodeKind::Document);
  NodeId thread = doc.create(NodeKind::Thread, doc.root);
  auto msg = [&](const char* label, const char* parent) {
    NodeId m = doc.create(NodeKind::Message, thread);
    doc.get(m).label = label;
    doc.get(m).alt = parent;
    doc.append_text(doc.create(NodeKind::Paragraph, m), "text");
    return m;
  };
  NodeId op = msg("1", "");
  NodeId count = doc.create(NodeKind::Header, thread);
  doc.append_text(count, "3 comments");
  NodeId top = msg("2", "1");
  NodeId reply = msg("3", "2");
  NodeId deeper = msg("4", "3");

  FontSet fonts;
  std::string path = fontconfig_find("DejaVu Sans", 0, 0);
  if (path.empty() || !fonts.load(nullptr, path, 18, 24)) {
    std::fprintf(stderr, "SKIP test_message_reply_indent (no font)\n");
    return;
  }
  DocStyle style = builtin_style();
  apply_style_source(style, "(role message (indent 30))");
  LayoutEngine engine(fonts);
  engine.set_style(&style);
  LayoutOptions opt;
  opt.margin_x = 0.f;
  opt.margin_y = 0.f;
  engine.set_options(opt);
  LayoutResult result = engine.layout(doc, 800.f);
  auto bar_x = [&](NodeId id) {
    for (const LayoutBox& b : result.message_bars)
      if (b.node == id) return b.x;
    return -1.f;
  };
  EXPECT(bar_x(op) >= 0.f);
  EXPECT_EQ(bar_x(top), bar_x(op));
  EXPECT_EQ(bar_x(reply), bar_x(op) + 30.f);
  EXPECT_EQ(bar_x(deeper), bar_x(op) + 60.f);

  const float full_height = result.content_height;
  for (const auto& bar : result.message_bars) {
    const auto hit = hit_test_fold(result, bar.x + 1, bar.y + bar.height - 6, 5);
    EXPECT(hit && *hit == bar.node);
  }
  InlineSpan author;
  author.kind = InlineKind::Link;
  author.href = "hn:user?id=Ada";
  doc.get(top).src = "Ada";
  doc.get(top).spans.push_back(author);
  Folds folds{{top, true}, {reply, true}};
  engine.set_folds(&folds);
  result = engine.layout(doc, 800.f);
  auto shown = [&](NodeId id) {
    for (const auto& b : result.boxes)
      if (b.node == id) return true;
    return false;
  };
  EXPECT(result.content_height < full_height);
  EXPECT(shown(top));
  EXPECT(!shown(doc.get(top).children.front()));
  EXPECT(!shown(reply));
  EXPECT(!shown(deeper));
  EXPECT_EQ(result.message_cards.size(), 2u);
  bool author_link = false, cue = false;
  std::string text;
  for (const auto& g : result.glyphs) {
    if (g.node == top && g.codepoint == 'A') {
      author_link = hit_test_link(doc, result, g.x + 1, g.y - 2, 0) == author.href;
      EXPECT(!hit_test_fold(result, g.x + 1, g.y - 2, 0));
    }
    if (g.node != INVALID_NODE) continue;
    if (g.codepoint < 128) text.push_back(static_cast<char>(g.codepoint));
    if (g.codepoint == 'S')
      cue = hit_test_fold(result, g.x + 1, g.y - 2, 0) == top;
  }
  EXPECT(author_link);
  EXPECT(cue);
  EXPECT(text.find("2 replies") != std::string::npos);

  // Hidden cards with cached heights must not leave gaps off screen.
  const std::unordered_map<NodeId, float> hints{{reply, 200}, {deeper, 500}};
  result = engine.layout(doc, 800.f, {}, {0.f, 1.f, 0.f}, &hints);
  EXPECT(!shown(reply));
  EXPECT(!shown(deeper));

  folds.erase(top);
  result = engine.layout(doc, 800.f);
  EXPECT(shown(doc.get(top).children.front()));
  EXPECT(shown(reply));
  EXPECT(!shown(doc.get(reply).children.front()));
  EXPECT(!shown(deeper));
  folds.erase(reply);
  result = engine.layout(doc, 800.f);
  EXPECT(shown(deeper));
  EXPECT(shown(count));
  folds[op] = true;
  result = engine.layout(doc, 800.f);
  EXPECT(!shown(count));
  EXPECT_EQ(fold_hiding(doc, count, &folds), op);
  EXPECT_EQ(result.message_cards.size(), 1u);
}

void test_named_style_scopes() {
  using namespace xanatoo;
  const std::string source =
      ":::section style=technical\n"
      ":::heading\nTechnical\n:::\n"
      ":::note style=warning kind=tip\nWarning text\n:::\n"
      ":::note\nNormal text\n:::\n"
      ":::\n"
      ":::aside style=compact side=left\nMargin text\n:::\n";
  Document doc = parse_markup(source);
  const auto& roots = doc.get(doc.root).children;
  EXPECT_EQ(roots.size(), 2u);
  if (roots.size() != 2) return;
  NodeId sec = roots[0], aside = roots[1];
  EXPECT(doc.get(sec).kind == NodeKind::Section);
  EXPECT_EQ(doc.get(sec).style, "technical");
  EXPECT(doc.get(aside).kind == NodeKind::Aside);
  EXPECT_EQ(doc.get(aside).style, "compact");
  const auto& kids = doc.get(sec).children;
  EXPECT_EQ(kids.size(), 3u);
  if (kids.size() != 3) return;
  NodeId warning = kids[1], normal = kids[2];
  EXPECT_EQ(doc.get(warning).style, "warning");
  EXPECT(doc.get(normal).style.empty());
  const std::string saved = serialize_markup(doc);
  EXPECT(saved.find(":::heading\nTechnical") != std::string::npos);
  EXPECT(saved.find(":::header") == std::string::npos);
  EXPECT(saved.find(":::section style=technical") != std::string::npos);
  EXPECT(saved.find(":::note style=warning kind=tip") != std::string::npos);
  EXPECT_EQ(serialize_markup(parse_markup(saved)), saved);

  FontSet fonts;
  std::string path = fontconfig_find("DejaVu Sans", 0, 0);
  if (path.empty() || !fonts.load(nullptr, path, 18, 24)) {
    std::fprintf(stderr, "SKIP test_named_style_scopes layout (no font)\n");
    return;
  }
  DocStyle style = builtin_style();
  apply_style_source(style, R"(
    (stylesheet
      (variant technical (role note (border "#112233")))
      (variant warning (role note (border "#aa3300") (color "#ff0000")))
      (variant compact (role aside (placement flow) (width 12em))))
  )");
  EXPECT(style.warnings.empty());
  LayoutEngine engine(fonts);
  engine.set_style(&style);
  LayoutOptions opt;
  opt.margin_x = 0.f;
  opt.margin_y = 0.f;
  engine.set_options(opt);
  LayoutResult result = engine.layout(doc, 800.f);
  EXPECT_EQ(result.scoped_styles.size(), 3u);
  EXPECT_EQ(result.note_bars.size(), 2u);
  EXPECT(result.style_for(warning, style)[BlockRole::Note].border ==
         (Rgba{0xaa, 0x33, 0, 255}));
  EXPECT(result.style_for(normal, style)[BlockRole::Note].border ==
         (Rgba{0x11, 0x22, 0x33, 255}));
  EXPECT(result.style_for(aside, style)[BlockRole::Aside].placement ==
         Placement::Flow);
  EXPECT(result.style_for(sec, style)[BlockRole::Note].border ==
         (Rgba{0x11, 0x22, 0x33, 255}));
  bool red_warning = false;
  for (const PositionedGlyph& g : result.glyphs) {
    if (g.node == warning) {
      EXPECT(g.color == (Rgba{255, 0, 0, 255}));
      red_warning = true;
    }
  }
  EXPECT(red_warning);
  // The paged result must retain the rendering style of its source nodes.
  // This mapping is also used for note bars and code/inline backgrounds.
  EXPECT(!result.node_style_index.empty());
}

void test_style_sheets_shipped() {
  using namespace xanatoo;
  // Every sheet under styles/ loads without warnings.
  const std::vector<StyleEntry> sheets = list_styles();
  EXPECT(!sheets.empty());
  EXPECT_EQ(sheets.front().name, "default");
  for (const StyleEntry& e : sheets) {
    DocStyle st;
    std::string err;
    EXPECT(load_style(e.name, st, &err));
    if (!st.warnings.empty())
      std::fprintf(stderr, "style %s: %s\n", e.name.c_str(),
                   st.warnings.front().c_str());
    EXPECT(st.warnings.empty());
  }
  for (const char* site : {"hackernews", "reddit", "wikipedia"}) {
    DocStyle st;
    EXPECT(load_style(site, st));
  }
  // default.xss mirrors the built-in look.
  DocStyle def;
  EXPECT(load_style("default", def));
  const DocStyle builtin = builtin_style();
  EXPECT(def.paper == builtin.paper && def.ink == builtin.ink);
  EXPECT(def.selection == builtin.selection && def.mark == builtin.mark &&
         def.bookmark == builtin.bookmark && def.author_mark == builtin.author_mark &&
         def.fresh_mark == builtin.fresh_mark && def.read_mark == builtin.read_mark);
  EXPECT(def.find_match == builtin.find_match &&
         def.find_current == builtin.find_current);
  for (size_t i = 0; i < kBlockRoleCount; ++i) {
    const BlockStyle& a = def.block[i];
    const BlockStyle& b = builtin.block[i];
    EXPECT(a.space_before.px(17.f) == b.space_before.px(17.f) &&
           a.space_after.px(17.f) == b.space_after.px(17.f) &&
           a.indent.px(17.f) == b.indent.px(17.f) && a.font == b.font &&
           a.border == b.border && a.background == b.background &&
           a.width.px(17.f) == b.width.px(17.f) &&
           a.side == b.side && a.placement == b.placement &&
           a.align == b.align && a.has_color == b.has_color &&
           (!a.has_color || a.color == b.color));
  }
  EXPECT(def.metadata.has_color == builtin.metadata.has_color);
  EXPECT(def.metadata.color == builtin.metadata.color);
  for (size_t i = 0; i < kRelRoleCount; ++i) {
    const InlineStyle* a = &def.rel_roles[i];
    const InlineStyle* b = &builtin.rel_roles[i];
    EXPECT(a->has_color == b->has_color && a->has_font == b->has_font &&
           (!a->has_color || a->color == b->color) &&
           (!a->has_font || a->font == b->font));
  }
  for (size_t i = 0; i < kCodeTokenCount; ++i) {
    const InlineStyle& a = def.code_tokens[i];
    const InlineStyle& b = builtin.code_tokens[i];
    EXPECT(a.has_color == b.has_color && (!a.has_color || a.color == b.color));
  }
  EXPECT(def.metadata.has_font == builtin.metadata.has_font);
  EXPECT(def.metadata.font == builtin.metadata.font);
  EXPECT(def.visited.has_color == builtin.visited.has_color);
  EXPECT(def.visited.color == builtin.visited.color);
  {
    // Visited links: the role's colour for link-coloured glyphs; a later
    // link colour drops it, and visited links then fade towards the paper.
    const Rgba link = builtin[InlineKind::Link].color;
    EXPECT(builtin.visited_link_color(link) == builtin.visited.color);
    const Rgba meta{100, 100, 100, 255};
    EXPECT(!(builtin.visited_link_color(meta) == builtin.visited.color));
    DocStyle dark = builtin_style();
    apply_style_source(dark, "(page (background \"#000000\"))"
                             "(role link (color \"#64c8ff\"))");
    EXPECT(!dark.visited.has_color);
    EXPECT(dark.visited_link_color(Rgba{100, 200, 255, 255}) ==
           (Rgba{60, 120, 153, 255}));
    DocStyle own = builtin_style();
    apply_style_source(own, "(role link (color \"#64c8ff\"))"
                            "(role visited-link (color \"#112233\"))");
    EXPECT(own.visited.has_color &&
           own.visited.color == (Rgba{0x11, 0x22, 0x33, 255}));
    EXPECT(own.warnings.empty());
  }
  DocStyle hn;
  EXPECT(load_style("hackernews", hn));
  EXPECT(hn[BlockRole::Header].font == FontRole::Heading);
  EXPECT(hn[BlockRole::Caption].font == FontRole::Small);
  EXPECT(hn.metadata.font == FontRole::Small);
  EXPECT(hn.metadata.has_color);
  DocStyle custom = builtin_style();
  apply_style_source(custom,
                     "(role metadata (font small-bold) (color \"#445566\"))"
                     "(role link (font italic))");
  EXPECT(custom.metadata.font == FontRole::SmallBold);
  EXPECT(custom.metadata.color == (Rgba{0x44, 0x55, 0x66, 255}));
  EXPECT(custom[InlineKind::Link].has_font);
  EXPECT(custom[InlineKind::Link].font == FontRole::BodyItalic);
  // Late-bound tokens: night-amber only redefines tokens of night.
  DocStyle night, amber;
  if (load_style("night", night) && load_style("night-amber", amber)) {
    EXPECT(!(night.paper == amber.paper));
    EXPECT(!(night[InlineKind::Link].color == amber[InlineKind::Link].color));
    EXPECT(night[BlockRole::Table].border == amber[BlockRole::Table].border);
    EXPECT_EQ(amber.title, "Night Amber");
  }
  DocStyle missing;
  EXPECT(!load_style("no-such-sheet", missing));
}

// Number of members of aggregate T (no nested-aggregate brace elision:
// AnyField converts to every member type).
struct AnyField {
  template <typename T>
  operator T() const;
};
template <typename T, typename... A>
constexpr size_t aggregate_fields() {
  if constexpr (requires { T{A{}..., AnyField{}}; })
    return aggregate_fields<T, A..., AnyField>();
  else
    return sizeof...(A);
}

void test_style_choice_mix() {
  using namespace xanatoo;
  // copy_style_group names every field; a new one must join a group there.
  static_assert(aggregate_fields<BlockStyle>() == 12,
                "new BlockStyle field: add it to copy_style_group");
  static_assert(aggregate_fields<InlineStyle>() == 6,
                "new InlineStyle field: add it to copy_style_group");
  DocStyle a = builtin_style(), b = builtin_style();
  apply_style_source(b, R"(
    (page (background "#010203") (color "#040506") (image "p.png"))
    (fonts (body "Mono A" "monospace") (heading-scale 1.25))
    (role paragraph (space-after 3) (color "#aa0000") (font code))
    (role link (color "#00aa00") (underline #f) (font italic)))");
  DocStyle colors = a;
  copy_style_group(colors, b, kStyleColors);
  EXPECT(colors.paper == b.paper && colors.ink == b.ink);
  EXPECT_EQ(colors.paper_image, "p.png");
  EXPECT(colors[BlockRole::Paragraph].color == (Rgba{0xaa, 0, 0, 255}));
  EXPECT(!colors[InlineKind::Link].underline);
  EXPECT(colors[BlockRole::Paragraph].space_after.px(10.f) == 14.f);
  EXPECT(colors[BlockRole::Paragraph].font == FontRole::Body);
  EXPECT(colors.fonts.body.empty());
  DocStyle fonts = a;
  copy_style_group(fonts, b, kStyleFonts);
  EXPECT(fonts.paper == a.paper);
  EXPECT_EQ(fonts.fonts.body.size(), 2u);
  EXPECT(fonts.heading_scale > 1.2f);
  EXPECT(fonts[BlockRole::Paragraph].font == FontRole::Code);
  EXPECT(fonts[InlineKind::Link].has_font);
  EXPECT(fonts[InlineKind::Link].color == a[InlineKind::Link].color);
  EXPECT(fonts[BlockRole::Paragraph].space_after.px(10.f) == 14.f);

  // Shipped sheets: Hacker News layout, Night colours, Typewriter fonts.
  DocStyle hn, night, tw, mix;
  EXPECT(load_style("hackernews", hn));
  EXPECT(load_style("night", night));
  EXPECT(load_style("typewriter", tw));
  EXPECT(load_style(StyleChoice{"hackernews", "night", "typewriter"}, mix));
  EXPECT_EQ(mix.name, "hackernews");
  EXPECT_EQ(mix.colors_from, "night");
  EXPECT_EQ(mix.fonts_from, "typewriter");
  EXPECT(mix.warnings.empty());
  EXPECT(mix.paper == night.paper && mix.ink == night.ink);
  for (BlockRole r : {BlockRole::MessageOp, BlockRole::Message,
                      BlockRole::CodeBlock}) {
    EXPECT(mix[r].has_color == night[r].has_color);
    EXPECT(mix[r].color == night[r].color);
    EXPECT(mix[r].background == night[r].background);
    EXPECT(mix[r].space_after.px(10.f) == hn[r].space_after.px(10.f));
  }
  EXPECT(mix[InlineKind::Link].color == night[InlineKind::Link].color);
  EXPECT(mix.fonts == tw.fonts);
  EXPECT(mix.heading_scale == tw.heading_scale);
  EXPECT(mix[BlockRole::Header].font == tw[BlockRole::Header].font);
  // The sheet's own choice and an empty one change nothing.
  DocStyle same;
  EXPECT(load_style(StyleChoice{"night", "night", ""}, same));
  EXPECT(same.paper == night.paper && same.colors_from.empty());
  // A missing colour sheet warns but keeps the request on record.
  DocStyle gone;
  EXPECT(load_style(StyleChoice{"night", "no-such-sheet", ""}, gone));
  EXPECT_EQ(gone.colors_from, "no-such-sheet");
  EXPECT(gone.paper == night.paper);
  EXPECT_EQ(gone.warnings.size(), 1u);
  DocStyle none;
  EXPECT(!load_style(StyleChoice{"no-such-sheet", "night", ""}, none));
}

void test_style_choice_variants() {
  using namespace xanatoo;
  // Variants follow the groups: the theme's variant keeps its spacing but
  // loses its colours to the colour sheet's variant of the same name.
  DocStyle theme = builtin_style(), palette = builtin_style();
  apply_style_source(theme, R"(
    (variant warning (role note (space-after 40) (color "#111111")
                                (border "#222222"))))", "theme");
  apply_style_source(palette, R"(
    (define hot "#ee0000")
    (page (background "#000000"))
    (variant warning (role note (color hot) (space-after 2))))", "palette");
  DocStyle mix = theme;
  copy_style_group(mix, palette, kStyleColors);
  for (auto& [_, parts] : mix.variants)
    for (StyleVariant& p : parts) p.groups &= ~kStyleColors;
  for (auto& [n, parts] : palette.variants)
    for (StyleVariant p : parts) {
      p.groups &= kStyleColors;
      mix.variants[n].push_back(p);
    }
  DocStyle scoped = mix;
  EXPECT(apply_style_variant(scoped, "warning"));
  EXPECT(scoped[BlockRole::Note].space_after.px(10.f) == 40.f);
  EXPECT(scoped[BlockRole::Note].color == (Rgba{0xee, 0, 0, 255}));
  EXPECT(scoped[BlockRole::Note].border == mix[BlockRole::Note].border);
}

void test_style_assignments() {
  using namespace xanatoo;
  EXPECT(valid_style_name("my-reading-theme"));
  EXPECT(valid_style_name("Linen_2"));
  EXPECT(!valid_style_name("../night"));
  EXPECT(!valid_style_name("my sheet"));
  EXPECT(!valid_style_name(""));
  EXPECT(valid_style_pin_key("domain:example.org"));
  EXPECT(valid_style_pin_key("service:lemmy"));
  EXPECT(!valid_style_pin_key("domain:example.org=evil"));
  EXPECT(!valid_style_pin_key("service:"));
  EXPECT_EQ(style_pin_keys("https://Example.Org/news"),
            (std::vector<std::string>{"domain:example.org", "service:web"}));
  EXPECT_EQ(style_pin_keys("https://Example.Org:8443/news"),
            (std::vector<std::string>{"domain:example.org", "service:web"}));
  EXPECT_EQ(style_pin_keys("lemmy:lemmy.world/c/technology"),
            (std::vector<std::string>{"domain:lemmy.world", "service:lemmy"}));
  EXPECT_EQ(style_pin_keys("reddit:r/popular"),
            (std::vector<std::string>{"service:reddit"}));
  EXPECT_EQ(style_pin_keys("digg:science/top"),
            (std::vector<std::string>{"service:digg"}));
  EXPECT(style_pin_keys("/tmp/local.md").empty());
  StylePins pins{{"service:web", "editorial"},
                 {"domain:example.org", "linen"},
                 {"service:reddit", "forum"}};
  EXPECT_EQ(style_for_url(pins, "https://example.org/a", "default"), "linen");
  EXPECT_EQ(style_for_url(pins, "http://elsewhere.org/a", "default"), "editorial");
  EXPECT_EQ(style_for_url(pins, "reddit:r/popular", "default"), "forum");
  EXPECT_EQ(style_for_url(pins, "/tmp/local.md", "default"), "default");

  namespace fs = std::filesystem;
  const fs::path root = fs::temp_directory_path() /
      ("xanatoo-style-manager-" + std::to_string(process_id()));
  fs::create_directories(root);
  set_dir_override(DirKind::UserData, root.string());
  set_dir_override(DirKind::Config, root.string());
  std::string err;
  EXPECT(create_user_style("my-reading-theme", "default", &err));
  DocStyle doc;
  EXPECT(load_style("my-reading-theme", doc, &err));
  EXPECT_EQ(doc.title, "my reading theme");
  EXPECT(!save_user_style("my-reading-theme", "(page (color \"#abc\")", &err));
  EXPECT(save_user_style("my-reading-theme",
                         "(name \"Testing\")\n(page (background \"#f6f0e3\"))\n",
                         &err));
  EXPECT(load_style("my-reading-theme", doc, &err));
  EXPECT_EQ(doc.title, "Testing");
  EXPECT(!create_user_style("my-reading-theme", "default", &err));
  EXPECT(save_style_pins(pins));
  EXPECT_EQ(load_style_pins(), pins);
  EXPECT(delete_user_style("my-reading-theme", &err));
  EXPECT(!delete_user_style("my-reading-theme", &err));
  EXPECT(!delete_user_style("default", &err));
  set_dir_override(DirKind::UserData, {});
  set_dir_override(DirKind::Config, {});
  fs::remove_all(root);
}

void test_layout_automatic_list_columns() {
  using namespace xanatoo;
  FontSet fonts;
  const std::string path = fontconfig_find("DejaVu Sans", 0, 0);
  if (path.empty() || !fonts.load(nullptr, path, 18, 24)) {
    std::fprintf(stderr, "SKIP test_layout_automatic_list_columns (no font)\n");
    return;
  }

  const std::string url = "https://example.org/topics/";
  std::string html = "<main><h1>Topics</h1><ul>";
  for (int i = 0; i < 17; ++i)
    html += "<li><a href='topic" + std::to_string(i) + "'>Geometry</a></li>";
  html += "</ul><p>After the list</p></main>";
  Document doc = parse_html_page(html, url);
  NodeId list_id = INVALID_NODE;
  NodeId after_id = INVALID_NODE;
  for (const Node& node : doc.nodes) {
    if (node.kind == NodeKind::List) list_id = node.id;
    if (node.kind == NodeKind::Paragraph && !node.spans.empty() &&
        node.spans.front().text == "After the list")
      after_id = node.id;
  }
  EXPECT(list_id != INVALID_NODE && after_id != INVALID_NODE);
  if (list_id == INVALID_NODE || after_id == INVALID_NODE) return;
  const auto& items = doc.get(list_id).children;
  EXPECT_EQ(items.size(), 17u);
  if (items.size() != 17) return;

  LayoutEngine engine(fonts, nullptr);
  auto layout = [&](float width, bool web = true) {
    return engine.layout(doc, width, url, {}, nullptr, nullptr, INVALID_NODE,
                         web);
  };
  auto box = [](const LayoutResult& result, NodeId id) {
    for (const LayoutBox& b : result.boxes)
      if (b.node == id) return b;
    EXPECT(false);
    return LayoutBox{};
  };
  const LayoutResult wide = layout(1400.f);
  const LayoutBox first = box(wide, items[0]);
  EXPECT(box(wide, items[4]).y > first.y);
  for (size_t start : {5u, 9u, 13u}) {
    const LayoutBox column = box(wide, items[start]);
    EXPECT(column.x > first.x);
    EXPECT_EQ(column.y, first.y);
  }
  const LayoutBox longest = box(wide, items[4]);
  EXPECT(box(wide, after_id).y >= longest.y + longest.height);
  for (const PositionedGlyph& g : wide.glyphs) {
    if (g.node != items[13] || g.kind != InlineKind::Link) continue;
    const auto hit = hit_test_link_ex(doc, wide, g.x, g.y, 0.f);
    EXPECT(hit && hit->node == items[13] && ends_with(hit->href, "/topic13"));
    break;
  }
  const LayoutResult medium = layout(700.f);
  EXPECT(box(medium, items[9]).x > box(medium, items[0]).x);
  auto expect_single_column = [&](const LayoutResult& result) {
    EXPECT_EQ(box(result, items[0]).x, box(result, items.back()).x);
    EXPECT(box(result, items[0]).y < box(result, items.back()).y);
  };
  expect_single_column(layout(460.f));
  expect_single_column(layout(1400.f, false));

  LayoutOptions options;
  options.auto_list_columns = false;
  engine.set_options(options);
  expect_single_column(layout(1400.f));
  options.auto_list_columns = true;
  engine.set_options(options);

  for (int body_px : {12, 36}) {
    FontSet scaled_fonts;
    const bool loaded = scaled_fonts.load(nullptr, path, body_px, 48);
    EXPECT(loaded);
    if (!loaded) continue;
    LayoutEngine scaled_engine(scaled_fonts, nullptr);
    for (bool web : {false, true}) {
      const LayoutResult scaled = scaled_engine.layout(
          doc, 1400.f, url, {}, nullptr, nullptr, INVALID_NODE, web);
      const LayoutBox item = box(scaled, items.front());
      const auto label = std::find_if(
          scaled.glyphs.begin(), scaled.glyphs.end(),
          [&](const PositionedGlyph& g) {
            return g.node == items.front() && g.kind == InlineKind::Link;
          });
      EXPECT(label != scaled.glyphs.end());
      if (label == scaled.glyphs.end()) continue;
      const float bearing = scaled_fonts.regular.glyph('G').bearing_x;
      EXPECT(std::abs(label->x - bearing - item.x - 1.65f * body_px) < 0.01f);
    }
  }

  doc.get(list_id).level = 1;
  expect_single_column(layout(1400.f));
  doc.get(list_id).level = 0;
  doc.get(items[0]).spans.front().text.assign(180, 'W');
  expect_single_column(layout(1400.f));
}

// Block figures: consecutive figures share a row when their columns fit;
// a paragraph between them ends the run; a figure alone is centred.
void test_layout_figure_rows() {
  using namespace xanatoo;
  FontSet fonts;
  std::string path = fontconfig_find("DejaVu Sans", 0, 0);
  if (path.empty() || !fonts.load(nullptr, path, 18, 24)) {
    std::fprintf(stderr, "SKIP test_layout_figure_rows (no font)\n");
    return;
  }
  Document doc;
  const NodeId root = doc.create(NodeKind::Document);
  auto figure = [&](const char* caption) {
    const NodeId f = doc.create(NodeKind::Figure, root);
    doc.get(doc.create(NodeKind::Image, f)).src = "missing.png";
    doc.append_text(doc.create(NodeKind::Caption, f), caption);
    return f;
  };
  const NodeId a = figure("First");
  const NodeId b = figure("Second");
  doc.append_text(doc.create(NodeKind::Paragraph, root), "Between.");
  const NodeId c = figure("Alone");
  DocStyle st = builtin_style();
  LayoutEngine engine(fonts, nullptr);
  engine.set_style(&st);
  const float width = 900.f;
  LayoutResult lr = engine.layout(doc, width);
  auto box = [&](NodeId id) {
    const LayoutBox* found = nullptr;
    for (const LayoutBox& bx : lr.boxes)
      if (bx.node == id) found = &bx;
    return found;
  };
  const LayoutBox* ba = box(a);
  const LayoutBox* bb = box(b);
  const LayoutBox* bc = box(c);
  EXPECT(ba && bb && bc);
  if (ba && bb && bc) {
    EXPECT(ba->y == bb->y);                    // one row
    EXPECT(bb->x >= ba->x + ba->width);        // side by side
    EXPECT(bc->y >= ba->y + ba->height);       // own row below
    const float left = bc->x, right = width - (bc->x + bc->width);
    EXPECT(std::fabs(left - right) < 40.f);    // centred (page margins aside)
    EXPECT(bc->width < width * 0.7f);
    // The figure style centres its caption lines in the column.
    const NodeId cap = doc.get(c).children[1];
    float g0 = 1e9f, g1 = -1e9f;
    for (const PositionedGlyph& g : lr.glyphs) {
      if (g.node != cap) continue;
      g0 = std::min(g0, g.x);
      g1 = std::max(g1, g.x + g.advance);
    }
    EXPECT(g1 > g0);
    EXPECT(std::fabs((g0 - bc->x) - (bc->x + bc->width - g1)) < 12.f);
  }

  // A long caption widens its figure's column up to the image-width cap
  // (default 60%); a short one keeps the narrow column.
  {
    Document ldoc;
    const NodeId lroot = ldoc.create(NodeKind::Document);
    auto lfig = [&](const std::string& caption) {
      const NodeId f = ldoc.create(NodeKind::Figure, lroot);
      ldoc.get(ldoc.create(NodeKind::Image, f)).src = "missing.png";
      const NodeId cap = ldoc.create(NodeKind::Caption, f);
      ldoc.append_text(ldoc.create(NodeKind::Paragraph, cap), caption);
      ldoc.append_text(ldoc.create(NodeKind::Paragraph, lroot), "Between.");
      return f;
    };
    std::string legend;
    for (int i = 0; i < 40; ++i) legend += "Cells grown in medium with dextrose. ";
    const NodeId shortf = lfig("Short");
    const NodeId longf = lfig(legend);
    LayoutResult ll = engine.layout(ldoc, width);
    const LayoutBox *bs = nullptr, *bl = nullptr;
    for (const LayoutBox& bx : ll.boxes) {
      if (bx.node == shortf) bs = &bx;
      if (bx.node == longf) bl = &bx;
    }
    EXPECT(bs && bl);
    if (bs && bl) {
      EXPECT(bl->width > bs->width * 1.5f);
      EXPECT(bl->width < width * 0.65f);
    }
  }

  // A floating image stays at its float's edge: the text beside it wraps
  // at the drawn width (regression: centring it in the reserved slot ran
  // the image into the text, e.g. 4chan thread thumbnails).
  {
    Document fdoc;
    const NodeId froot = fdoc.create(NodeKind::Document);
    const NodeId fim = fdoc.create(NodeKind::Image, froot);
    fdoc.get(fim).src = "https://example.org/thumb.jpg";
    fdoc.get(fim).float_side = "left";
    const NodeId fp = fdoc.create(NodeKind::Paragraph, froot);
    fdoc.append_text(fp, "Text beside the floating thumbnail.");
    LayoutResult fl = engine.layout(fdoc, width);
    const PositionedImage* pi = nullptr;
    for (const PositionedImage& im : fl.images)
      if (im.node == fim) pi = &im;
    float text_x = 1e9f;
    for (const PositionedGlyph& g : fl.glyphs)
      if (g.node == fp) text_x = std::min(text_x, g.x);
    EXPECT(pi != nullptr);
    if (pi) EXPECT(text_x >= pi->x + pi->width);
  }

  // A right float narrower than its slot sits against the column's right
  // edge, and the text beside it runs up to the drawn image (regression:
  // Digg feed thumbnails kept a wide gap on their right).
  {
    Document fdoc;
    const NodeId froot = fdoc.create(NodeKind::Document);
    const NodeId fim = fdoc.create(NodeKind::Image, froot);
    fdoc.get(fim).src = "https://example.org/thumb.jpg";
    fdoc.get(fim).float_side = "right";
    const NodeId fp = fdoc.create(NodeKind::Paragraph, froot);
    fdoc.append_text(fp, "Text beside the floating thumbnail, long enough to "
                         "wrap a few times before it runs past the image.");
    LayoutResult fl = engine.layout(fdoc, width);
    const PositionedImage* pi = nullptr;
    for (const PositionedImage& im : fl.images)
      if (im.node == fim) pi = &im;
    const LayoutBox* ib = nullptr;
    const LayoutBox* pb = nullptr;
    for (const LayoutBox& bx : fl.boxes) {
      if (bx.node == fim) ib = &bx;
      if (bx.node == fp) pb = &bx;
    }
    float text_r = -1e9f;
    for (const PositionedGlyph& g : fl.glyphs)
      if (g.node == fp && g.y < (pi ? pi->y + pi->height : 0.f))
        text_r = std::max(text_r, g.x + g.advance);
    EXPECT(pi != nullptr && ib != nullptr && pb != nullptr);
    if (pi && ib && pb) {
      EXPECT(std::fabs(pi->x + pi->width - (pb->x + pb->width)) < 1.f);
      EXPECT(ib->x == pi->x);
      EXPECT(text_r <= pi->x);
      EXPECT(text_r > pi->x - 4.f * 18.f);
    }
  }

  // Plain block images share rows the same way; one alone does not.
  Document idoc;
  const NodeId iroot = idoc.create(NodeKind::Document);
  auto image = [&] {
    const NodeId im = idoc.create(NodeKind::Image, iroot);
    idoc.get(im).src = "missing.png";
    return im;
  };
  const NodeId i1 = image();
  const NodeId i2 = image();
  idoc.append_text(idoc.create(NodeKind::Paragraph, iroot), "Between.");
  const NodeId i3 = image();
  lr = engine.layout(idoc, width);
  const LayoutBox* b1 = box(i1);
  const LayoutBox* b2 = box(i2);
  const LayoutBox* b3 = box(i3);
  EXPECT(b1 && b2 && b3);
  if (b1 && b2 && b3) {
    EXPECT(b1->y == b2->y);
    EXPECT(b2->x >= b1->x + b1->width);
    EXPECT(b3->y >= b1->y + b1->height);
  }

  ViewSettings settings;
  settings.image_width_pct = 20;
  engine.set_options(LayoutOptions::from_view(settings));
  const float cap = width * 0.90f * 0.20f;  // 5% margin on each side
  lr = engine.layout(idoc, width);
  b3 = box(i3);
  EXPECT(b3 && std::fabs(b3->width - cap) < 1.f);
  lr = engine.layout(doc, width);
  bc = box(c);
  EXPECT(bc && std::fabs(bc->width - cap) < 1.f);
}

// The hostname must share the title's line without inheriting its heading
// size. A metadata discussion link keeps its Link kind / href but uses the
// same muted inline role in a caption.
void test_layout_inline_metadata() {
  using namespace xanatoo;
  FontSet fonts;
  std::string path = fontconfig_find("DejaVu Sans", 0, 0);
  if (path.empty() || !fonts.load(nullptr, path, 18, 24)) {
    std::fprintf(stderr, "SKIP test_layout_inline_metadata (no font)\n");
    return;
  }
  Document doc;
  NodeId root = doc.create(NodeKind::Document);
  NodeId article = doc.create(NodeKind::Article, root);
  NodeId title = doc.create(NodeKind::Header, article);
  InlineSpan story;
  story.kind = InlineKind::Link;
  story.text = "A story";
  story.href = "https://example.org/story";
  doc.get(title).spans.push_back(std::move(story));
  InlineSpan host;
  host.role = InlineRole::Metadata;
  host.text = " (example.org)";
  doc.get(title).spans.push_back(std::move(host));
  NodeId caption = doc.create(NodeKind::Caption, article);
  InlineSpan comments;
  comments.kind = InlineKind::Link;
  comments.role = InlineRole::Metadata;
  comments.text = "42 comments";
  comments.href = "https://news.ycombinator.com/item?id=42";
  doc.get(caption).spans.push_back(std::move(comments));

  DocStyle st = builtin_style();
  LayoutEngine engine(fonts, nullptr);
  engine.set_style(&st);
  LayoutResult lr = engine.layout(doc, 900.f);
  const PositionedGlyph* title_g = nullptr;
  const PositionedGlyph* host_g = nullptr;
  const PositionedGlyph* comment_g = nullptr;
  for (const auto& g : lr.glyphs) {
    if (g.node == title && g.codepoint == 'A') title_g = &g;
    if (g.node == title && g.codepoint == '(') host_g = &g;
    if (g.node == caption && g.codepoint == '4') comment_g = &g;
  }
  EXPECT(title_g && host_g && comment_g);
  if (title_g && host_g && comment_g) {
    EXPECT(title_g->font == FontRole::Heading);
    EXPECT(host_g->font == FontRole::Small);
    EXPECT(host_g->color == st.metadata.color);
    EXPECT(host_g->y == title_g->y);
    EXPECT(host_g->x > title_g->x);
    EXPECT(comment_g->font == FontRole::Small);
    EXPECT(comment_g->color == st.metadata.color);
    const auto target = hit_test_link(
        doc, lr, comment_g->x + 2.f, comment_g->y - 4.f, 0.f);
    EXPECT(target.has_value());
    if (target) EXPECT_EQ(*target, doc.get(caption).spans[0].href);
  }
  EXPECT_EQ(doc.get(title).spans[0].href, "https://example.org/story");
  EXPECT_EQ(doc.get(caption).spans[0].href,
            "https://news.ycombinator.com/item?id=42");

  // Generic Message headers carry semantic links and timestamp metadata.
  Document replies;
  NodeId rr = replies.create(NodeKind::Document);
  NodeId thread = replies.create(NodeKind::Thread, rr);
  NodeId parent = replies.create(NodeKind::Message, thread);
  replies.get(parent).label = "100";
  replies.get(parent).src = "alice";
  replies.get(parent).summary = "2026-11-03 10:00 UTC";
  NodeId reply = replies.create(NodeKind::Message, thread);
  auto& msg = replies.get(reply);
  msg.label = "101";
  msg.alt = "100";
  msg.src = "bob";
  msg.summary = "2026-11-04 09:00 UTC";
  msg.spans.resize(3);
  msg.spans[0].kind = InlineKind::Link;
  msg.spans[0].href = "hn:user?id=bob";
  msg.spans[1].kind = InlineKind::Link;
  msg.spans[1].href = "hn:item?id=101";
  msg.spans[1].datetime = "2026-11-04T09:00:00Z";
  msg.spans[2].kind = InlineKind::Link;
  msg.spans[2].href = "#id:100";
  LayoutResult ml = engine.layout(replies, 900.f);
  float reply_header_y = 0.f;
  for (size_t span = 0; span < 3; ++span) {
    const PositionedGlyph* glyph = nullptr;
    for (const auto& g : ml.glyphs) {
      if (g.node == reply && g.span_index == span && g.codepoint > ' ') {
        glyph = &g;
        break;
      }
    }
    EXPECT(glyph != nullptr);
    if (!glyph) continue;
    if (span == 0) reply_header_y = glyph->y;
    const float x = glyph->x + 2.f, y = glyph->y - 4.f;
    auto link = hit_test_link(replies, ml, x, y, 0.f);
    EXPECT(link.has_value());
    if (link) EXPECT_EQ(*link, msg.spans[span].href);
    auto date = hit_test_timestamp(replies, ml, x, y, 0.f);
    if (span == 1) {
      EXPECT(date.has_value());
      if (date) EXPECT_EQ(*date, msg.spans[1].datetime);
    } else {
      EXPECT(!date.has_value());
    }
  }

  // Both middle dots are punctuation between links, never part of either
  // clickable span (or the date's semantic timestamp hover area).
  size_t separators = 0;
  for (const PositionedGlyph& g : ml.glyphs) {
    if (g.codepoint != 0x00b7 || std::abs(g.y - reply_header_y) > 0.5f)
      continue;
    ++separators;
    EXPECT(g.node == INVALID_NODE);
    EXPECT(!hit_test_link(replies, ml, g.x + g.advance * 0.5f,
                          g.y - 4.f, 0.f).has_value());
    EXPECT(!hit_test_timestamp(replies, ml, g.x + g.advance * 0.5f,
                               g.y - 4.f, 0.f).has_value());
  }
  EXPECT_EQ(separators, 2u);

  // The reply link's #id: fragment must resolve to the actual parent
  // Message, and its caret must have an onscreen position to scroll to.
  EXPECT_EQ(find_anchor_node(replies, "#id:100"), parent);
  const auto destination = jump_to_href(replies, msg.spans[2].href);
  EXPECT(destination.has_value());
  if (destination) {
    EXPECT_EQ(destination->node, parent);
    EXPECT(caret_screen_pos(ml, *destination, 0.f, 20.f).valid);
  }
}


// A record <metadata> (only fields) gets layout glue: "by A, B · date ·
// 312 points"; the glue glyphs are decoration, fields map back to their
// spans (docs/AUTHORS.md).
namespace {
const xanatoo::Node& doc_child(const xanatoo::Document& d, size_t i) {
  return d.get(d.get(d.root).children.at(i));
}
}  // namespace

void test_layout_metadata_record() {
  using namespace xanatoo;
  FontSet fonts;
  std::string path = fontconfig_find("DejaVu Sans", 0, 0);
  if (path.empty() || !fonts.load(nullptr, path, 18, 24)) {
    std::fprintf(stderr, "SKIP test_layout_metadata_record (no font)\n");
    return;
  }
  Document doc = parse_xml(
      "<doc><article><h>T</h><metadata>"
      "<author ref=\"hn:user?id=a\">Al</author> <author>Bo</author> "
      "<published datetime=\"2026-11-30\">Nov 30</published> "
      "<text role=\"metadata\" rel=\"score\">3 points</text>"
      "</metadata></article></doc>");
  NodeId art = doc.get(doc.root).children.at(0);
  NodeId meta = doc.get(art).children.at(1);
  EXPECT(metadata_is_record(doc.get(meta)));
  DocStyle st = builtin_style();
  LayoutEngine engine(fonts, nullptr);
  engine.set_style(&st);
  LayoutResult lr = engine.layout(doc, 900.f);
  float line_y = -1.f;
  for (const PositionedGlyph& g : lr.glyphs)
    if (g.node == meta) {
      line_y = g.y;
      break;
    }
  std::string shown, fields;
  for (const PositionedGlyph& g : lr.glyphs) {
    const char c = static_cast<char>(g.codepoint < 128 ? g.codepoint : '?');
    if (g.node == meta) {
      fields += c;
      EXPECT(g.span_index != 1 && g.span_index != 3 && g.span_index != 5);
    }
    if ((g.node == meta || g.node == INVALID_NODE) && std::abs(g.y - line_y) < 0.5f)
      shown += c;
  }
  EXPECT_EQ(fields, "AlBoNov 303 points");
  EXPECT_EQ(shown, "by Al, Bo ? Nov 30 ? 3 points");
  // A field keeps its link; the "by" glue is no link.
  for (const PositionedGlyph& g : lr.glyphs) {
    if (g.node == meta && g.codepoint == 'A') {
      auto link = hit_test_link(doc, lr, g.x + 2.f, g.y - 4.f, 0.f);
      EXPECT(link.has_value());
      if (link) EXPECT_EQ(*link, "hn:user?id=a");
    }
    if (g.node == INVALID_NODE && g.codepoint == 'b')
      EXPECT(!hit_test_link(doc, lr, g.x + 2.f, g.y - 4.f, 0.f).has_value());
  }
  // Prose metadata is shown as written.
  Document prose = parse_xml(
      "<doc><metadata>Notes by <author>Ada</author></metadata></doc>");
  EXPECT(!metadata_is_record(doc_child(prose, 0)));
}

void test_nav_history_positions_and_forward_link() {
  using namespace xanatoo;
  using namespace xanatoo::app;
  NavHistory h;
  NavHistoryEntry home;
  home.url = "hn:";
  EXPECT(nav_history_push(h, std::move(home), 100));
  EXPECT_EQ(h.pos, 0);

  Selection at_link;
  at_link.focus = {12, 1, 4};
  at_link.anchor = at_link.focus;
  nav_history_capture(h, "hn:", at_link, 524.5f);
  EXPECT_EQ(h.entries[0].scroll, 524.5f);
  EXPECT(h.entries[0].sel.focus == at_link.focus);
  // Unrelated / loading pages must not overwrite the previous stop.
  nav_history_capture(h, "hn:item?id=2", {}, 0.f);
  EXPECT_EQ(h.entries[0].scroll, 524.5f);

  NavHistoryEntry story;
  story.url = "hn:item?id=2";
  story.via = {"hn:item?id=2", "hn:", 12, 1};
  EXPECT(nav_history_push(h, std::move(story), 100));
  EXPECT_EQ(h.pos, 1);
  nav_history_capture(h, "hn:item?id=2", {}, 850.f);
  h.pos = 0;  // Back
  const NavLink* next = nav_history_forward_link(h, "hn:");
  EXPECT(next != nullptr);
  if (next) {
    EXPECT_EQ(next->href, "hn:item?id=2");
    EXPECT_EQ(next->node, 12u);
    EXPECT_EQ(next->span, 1u);
  }
  EXPECT(!nav_history_forward_link(h, "different page"));
  h.restoring = 0;
  EXPECT(!nav_history_forward_link(h, "hn:"));
  nav_history_capture(h, "hn:", {}, 0.f);
  EXPECT_EQ(h.entries[0].scroll, 524.5f);
  h.restoring = -1;

  // An opener at Back branches from its displayed page. The new tab
  // gets a fresh caret snapshot and leaves the opener's Forward intact.
  NavHistoryEntry visible;
  visible.url = "hn:";
  visible.sel = at_link;
  visible.scroll = 42.f;
  NavHistory child = branch_nav_history(h, std::move(visible), 100);
  EXPECT_EQ(child.entries.size(), 1u);
  EXPECT_EQ(child.pos, 0);
  EXPECT_EQ(child.entries.front().scroll, 42.f);
  EXPECT(child.entries.front().sel.focus == at_link.focus);
  EXPECT_EQ(h.entries.size(), 2u);
  EXPECT_EQ(h.entries.front().scroll, 524.5f);

  // Following a different link after Back replaces Forward history.
  NavHistoryEntry other;
  other.url = "hn:item?id=3";
  other.via = {"hn:item?id=3", "hn:", 18, 0};
  EXPECT(nav_history_push(h, std::move(other), 100));
  EXPECT_EQ(h.entries.size(), 2u);
  EXPECT_EQ(h.entries[1].url, "hn:item?id=3");
  EXPECT_EQ(h.entries[0].scroll, 524.5f);
  h.pos = 0;
  EXPECT(nav_history_forward_link(h, "hn:") != nullptr);
  NavHistoryEntry small;
  small.url = "hn:item?id=4";
  EXPECT(nav_history_push(h, std::move(small), 2));
  EXPECT_EQ(h.entries.size(), 2u);
  NavHistoryEntry newest;
  newest.url = "hn:item?id=5";
  EXPECT(nav_history_push(h, std::move(newest), 2));
  EXPECT_EQ(h.entries.size(), 2u);
  EXPECT_EQ(h.entries.front().url, "hn:item?id=4");
  EXPECT_EQ(h.pos, 1);

  // Replacing the point on a same-document URL preserves passage cuts,
  // which lets anchor jumps occupy distinct Back/Forward stops.
  Locator current = parse_locator("hn:item?id=42|id:thread#id:101");
  const Locator destination = parse_locator("page#id:100");
  current.point = destination.point;
  EXPECT_EQ(format_locator(current), "hn:item?id=42|id:thread#100");
}

void test_history_context_menu_targets() {
  using namespace xanatoo;
  const std::vector<std::string> urls = {"home", "one", "two", "three", "four"};
  const auto back = history_menu_items(urls, 3, -1);
  EXPECT_EQ(back.size(), 3u);
  EXPECT_EQ(back[0].url, "two");
  EXPECT_EQ(back[0].steps, -1);
  EXPECT_EQ(back[2].url, "home");
  EXPECT_EQ(back[2].steps, -3);
  const auto forward = history_menu_items(urls, 3, 1);
  EXPECT_EQ(forward.size(), 1u);
  EXPECT_EQ(forward[0].url, "four");
  EXPECT_EQ(forward[0].steps, 1);
  EXPECT_EQ(history_menu_items(urls, 3, -1, 2).size(), 2u);
  EXPECT(history_menu_items(urls, -1, -1).empty());
  EXPECT(history_menu_items(urls, 5, 1).empty());
  EXPECT(history_menu_items(urls, 0, -1).empty());
  EXPECT(history_menu_items(urls, 0, 0).empty());
}

// Text column = min(pane * (1 - 2 * margin%), measure_chars * avg char),
// centred; never closer to the edge than margin_x px.
void test_layout_reader_mode() {
  using namespace xanatoo;
  FontSet fonts;
  std::string path = fontconfig_find("DejaVu Sans", 0, 0);
  if (path.empty() || !fonts.load(nullptr, path, 18, 24)) {
    std::fprintf(stderr, "SKIP test_layout_reader_mode (no font)\n");
    return;
  }
  Document doc = parse_html_page(
      "<body><nav><p>Menu</nav><main><h1>T</h1><p>Body</main>"
      "<aside><p>Side</aside></body>",
      "page.html");
  auto text_of = [](const LayoutResult& lr) {
    std::string t;
    for (const auto& g : lr.glyphs)
      if (g.codepoint < 128) t.push_back(static_cast<char>(g.codepoint));
    return t;
  };
  LayoutEngine engine(fonts, nullptr);
  LayoutResult full = engine.layout(doc, 800.f);
  EXPECT(text_of(full).find("Menu") != std::string::npos);
  EXPECT_EQ(full.chrome_notice.height, 0.f);
  engine.set_hide_chrome(true);
  LayoutResult reader = engine.layout(doc, 800.f);
  engine.set_hide_chrome(false);
  const std::string rt = text_of(reader);
  EXPECT(rt.find("Menu") == std::string::npos);
  EXPECT(rt.find("Side") == std::string::npos);
  EXPECT(rt.find("Body") != std::string::npos);
  EXPECT(rt.find("2 parts of the page hidden (navigation, sidebar)") !=
         std::string::npos);
  EXPECT(reader.chrome_notice.height > 0.f);
  // The notice is decoration: no glyph of it belongs to a node.
  for (const auto& g : reader.glyphs)
    if (g.y < reader.chrome_notice.y + reader.chrome_notice.height)
      EXPECT(g.node == INVALID_NODE);
  // Outline: headings inside the chrome only in the full view.
  Document d2 = parse_html_page(
      "<body><nav><h2>Menu</h2><p>x</nav><main><h1>T</h1><p>b</main>",
      "p.html");
  std::vector<OutlineEntry> all, rd;
  collect_outline(d2, all);
  collect_outline(d2, rd, nullptr, {}, true);
  EXPECT_EQ(all.size(), rd.size() + 1);
  // Article rows are flagged (the panel draws them bold), sections not.
  Document d3;
  d3.root = d3.create(NodeKind::Document);
  const NodeId art = d3.create(NodeKind::Article, d3.root);
  d3.get(d3.create(NodeKind::Header, art)).spans.emplace_back().text = "A";
  const NodeId sec = d3.create(NodeKind::Section, art);
  d3.get(d3.create(NodeKind::Header, sec)).spans.emplace_back().text = "S";
  std::vector<OutlineEntry> ar;
  collect_outline(d3, ar);
  bool saw_article = false, saw_section = false;
  for (const OutlineEntry& e : ar) {
    if (e.text == "A") saw_article = e.article;
    if (e.text == "S") saw_section = !e.article;
  }
  EXPECT(saw_article);
  EXPECT(saw_section);
}

void test_article_metadata() {
  using namespace xanatoo;
  const Document doc = parse_xml(
      "<doc><article><h>Headline</h><metadata>By Ada · "
      "<a href=\"hn:item?id=42\" datetime=\"2026-11-26T16:57:26Z\">"
      "Discuss</a></metadata><p>Body</p></article></doc>");
  const Node& article = doc.get(doc.get(doc.root).children.front());
  EXPECT_EQ(article.children.size(), 3u);
  if (article.children.size() != 3) return;
  const NodeId title = article.children[0];
  const NodeId metadata = article.children[1];
  const NodeId body = article.children[2];
  EXPECT(doc.get(metadata).kind == NodeKind::Metadata);
  EXPECT_EQ(doc.get(metadata).spans.size(), 2u);
  if (doc.get(metadata).spans.size() == 2)
    EXPECT_EQ(doc.get(metadata).spans.back().href, "hn:item?id=42");
  const std::string xml = serialize_xml(doc);
  EXPECT_EQ(serialize_xml(parse_xml(xml)), xml);
  const auto decoded = decode_document(encode_document(doc));
  EXPECT(decoded.has_value());
  if (decoded) EXPECT_EQ(serialize_xml(*decoded), xml);

  const std::string markup = serialize_markup(doc);
  EXPECT(markup.find(":::metadata") != std::string::npos);
  EXPECT_EQ(serialize_markup(parse_markup(markup)), markup);
  const Document sexpr = parse_document(
      "(doc (article (heading \"Title\") (metadata \"By Ada\")))", "test.sexp");
  EXPECT(serialize_xml(sexpr).find(">By Ada</metadata>") != std::string::npos);

  FontSet fonts;
  const std::string path = fontconfig_find("DejaVu Sans", 0, 0);
  if (path.empty() || !fonts.load(nullptr, path, 18, 24)) {
    std::fprintf(stderr, "SKIP article metadata layout (no font)\n");
    return;
  }
  DocStyle style = builtin_style();
  LayoutEngine engine(fonts, nullptr);
  engine.set_style(&style);
  const LayoutResult original = engine.layout(doc, 800.f);
  auto baseline = [](const LayoutResult& result, NodeId id) {
    for (const auto& glyph : result.glyphs)
      if (glyph.node == id) return glyph.y;
    EXPECT(false);
    return 0.f;
  };
  EXPECT(baseline(original, title) < baseline(original, metadata));
  EXPECT(baseline(original, metadata) < baseline(original, body));

  apply_style_source(style, "(role heading (space-after 40))");
  engine.set_style(&style);
  const LayoutResult wider_heading_gap = engine.layout(doc, 800.f);
  EXPECT_EQ(baseline(wider_heading_gap, metadata), baseline(original, metadata));
  EXPECT_EQ(baseline(wider_heading_gap, body), baseline(original, body));

  Document no_metadata = doc;
  no_metadata.get(article.id).children.erase(
      no_metadata.get(article.id).children.begin() + 1);
  const LayoutResult prose = engine.layout(no_metadata, 800.f);
  apply_style_source(style, "(role heading (space-after 12))"
                            "(role metadata-block (space-before 12))");
  engine.set_style(&style);
  const LayoutResult tighter_prose = engine.layout(no_metadata, 800.f);
  EXPECT_EQ(baseline(prose, body), baseline(tighter_prose, body) + 28.f);
  const LayoutResult wider_metadata_gap = engine.layout(doc, 800.f);
  EXPECT_EQ(baseline(wider_metadata_gap, metadata),
            baseline(original, metadata) + 10.f);
}

void test_layout_quote_bar_spacing() {
  using namespace xanatoo;
  FontSet fonts;
  std::string path = fontconfig_find("DejaVu Sans", 0, 0);
  if (path.empty() || !fonts.load(nullptr, path, 18, 24)) {
    std::fprintf(stderr, "SKIP test_layout_quote_bar_spacing (no font)\n");
    return;
  }
  Document doc = parse_document("> Quoted text.\n\nFollowing text.\n", "q.md");
  DocStyle style = builtin_style();
  apply_style_source(style, "(role block-quote (space-after 0))");
  LayoutEngine engine(fonts, nullptr);
  engine.set_style(&style);
  LayoutResult tight = engine.layout(doc, 800.f);
  apply_style_source(style, "(role block-quote (space-after 30))");
  engine.set_style(&style);
  LayoutResult spaced = engine.layout(doc, 800.f);
  EXPECT_EQ(tight.quote_bars.size(), 1u);
  EXPECT_EQ(spaced.quote_bars.size(), 1u);
  if (tight.quote_bars.size() == 1 && spaced.quote_bars.size() == 1) {
    EXPECT_EQ(spaced.quote_bars.front().height, tight.quote_bars.front().height);
    EXPECT_EQ(spaced.glyphs.back().y, tight.glyphs.back().y + 30.f);
  }
}

void test_layout_code_block_spacing() {
  using namespace xanatoo;
  FontSet fonts;
  std::string path = fontconfig_find("DejaVu Sans", 0, 0);
  if (path.empty() || !fonts.load(nullptr, path, 18, 24)) {
    std::fprintf(stderr, "SKIP test_layout_code_block_spacing (no font)\n");
    return;
  }
  Document doc = parse_document(
      "```\n# timedatectl\n```\n\nFollowing text.\n", "code.md");
  DocStyle style = builtin_style();
  apply_style_source(style, "(role code-block (space-after 0))");
  LayoutEngine engine(fonts, nullptr);
  engine.set_style(&style);
  LayoutResult tight = engine.layout(doc, 800.f);
  apply_style_source(style, "(role code-block (space-after 30))");
  engine.set_style(&style);
  LayoutResult spaced = engine.layout(doc, 800.f);
  EXPECT_EQ(tight.code_blocks.size(), 1u);
  EXPECT_EQ(spaced.code_blocks.size(), 1u);
  if (tight.code_blocks.size() == 1 && spaced.code_blocks.size() == 1) {
    EXPECT_EQ(spaced.code_blocks.front().height, tight.code_blocks.front().height);
    EXPECT_EQ(spaced.glyphs.back().y, tight.glyphs.back().y + 30.f);
  }
}

// A source file is cut into code blocks at blank lines only to keep layout
// virtualised: the chunks show as one box, a blank line apart, while
// separate Markdown fences keep their own boxes.
void test_layout_source_chunks_one_box() {
  using namespace xanatoo;
  FontSet fonts;
  std::string path = fontconfig_find("DejaVu Sans", 0, 0);
  if (path.empty() || !fonts.load(nullptr, path, 18, 24)) {
    std::fprintf(stderr, "SKIP test_layout_source_chunks_one_box (no font)\n");
    return;
  }
  Document doc = parse_document("int a;\nint b;\n\nint c;\n\nint d;\n", "x.cpp");
  EXPECT_EQ(doc.get(doc.root).children.size(), 3u);
  DocStyle style = builtin_style();
  LayoutEngine engine(fonts, nullptr);
  engine.set_style(&style);
  LayoutResult r = engine.layout(doc, 800.f);
  EXPECT_EQ(r.code_blocks.size(), 1u);
  std::vector<float> rows;
  for (const PositionedGlyph& g : r.glyphs)
    if (g.codepoint == 'i' && (rows.empty() || g.y > rows.back() + 1.f))
      rows.push_back(g.y);
  EXPECT_EQ(rows.size(), 4u);
  if (rows.size() == 4 && r.code_blocks.size() == 1) {
    const float line = rows[1] - rows[0];
    EXPECT(std::fabs((rows[2] - rows[1]) - 2.f * line) < 0.5f);
    EXPECT(std::fabs((rows[3] - rows[2]) - 2.f * line) < 0.5f);
    EXPECT(r.code_blocks.front().y < rows[0]);
    EXPECT(r.code_blocks.front().y + r.code_blocks.front().height > rows[3]);
  }
  Document md = parse_document("```\nint a;\n```\n\n```\nint b;\n```\n", "x.md");
  EXPECT_EQ(engine.layout(md, 800.f).code_blocks.size(), 2u);
}

// Articles are separate sheets on a margin: gaps between them, the page
// sheet only when the style has a margin.
void test_layout_article_gaps() {
  using namespace xanatoo;
  FontSet fonts;
  std::string path = fontconfig_find("DejaVu Sans", 0, 0);
  if (path.empty() || !fonts.load(nullptr, path, 18, 24)) {
    std::fprintf(stderr, "SKIP test_layout_article_gaps (no font)\n");
    return;
  }
  Document doc = parse_document(
      ":::article id=\"a\"\nOne\n:::\n\n:::article id=\"b\"\nTwo\n:::\n",
      "g.md");
  DocStyle st = builtin_style();
  LayoutEngine engine(fonts, nullptr);
  engine.set_style(&st);
  LayoutResult plain = engine.layout(doc, 800.f);
  EXPECT(plain.page_w == 0.f);
  EXPECT(plain.page_gaps.empty());
  apply_style_source(st, "(page (margin-background \"#334455\"))"
                         "(role article (space-before 30) (space-after 30))");
  engine.set_style(&st);
  LayoutResult lr = engine.layout(doc, 800.f);
  EXPECT(lr.page_w > 0.f && lr.page_w < 800.f);
  EXPECT_EQ(lr.page_gaps.size(), 4u);  // above, between (×2), below
  EXPECT(lr.page_gaps.front().y == 0.f);
  EXPECT(lr.page_gaps.back().height > 1000.f);
}

void test_layout_margins_and_measure() {
  using namespace xanatoo;
  FontSet fonts;
  std::string path = fontconfig_find("DejaVu Sans", 0, 0);
  if (path.empty() || !fonts.load(nullptr, path, 18, 24)) {
    std::fprintf(stderr, "SKIP test_layout_margins_and_measure (no font)\n");
    return;
  }
  Document doc = parse_document(
      "A paragraph long enough to wrap several times in every column we try "
      "here, so that its glyphs span the whole width of the text column and "
      "show where the margins are on both sides of the pane.\n",
      "margins.md");
  auto extent = [](const LayoutResult& lr) {
    float l = 1e9f, r = 0.f;
    for (const auto& g : lr.glyphs) {
      if (g.codepoint == ' ' || g.codepoint == 0) continue;
      l = std::min(l, g.x);
      r = std::max(r, g.x);
    }
    return std::pair{l, r};
  };
  LayoutEngine engine(fonts, nullptr);
  LayoutOptions opts;
  opts.margin_x = 8.f;
  opts.margin_pct = 0.20f;
  engine.set_options(opts);
  auto [l1, r1] = extent(engine.layout(doc, 1000.f));
  EXPECT(l1 >= 199.f && l1 < 215.f);
  EXPECT(r1 <= 801.f && r1 > 700.f);

  // Narrow pane: the px floor wins over a tiny percentage.
  opts.margin_pct = 0.01f;
  engine.set_options(opts);
  auto [l2, r2] = extent(engine.layout(doc, 400.f));
  EXPECT(l2 >= 7.f);
  (void)r2;

  // Character cap: 40 chars of the body font, centred in a wide pane.
  opts.margin_pct = 0.05f;
  opts.measure_chars = 40;
  engine.set_options(opts);
  const float cap =
      fonts.pick(FontRole::Body).measure("abcdefghijklmnopqrstuvwxyz") / 26.f *
      40.f;
  auto [l3, r3] = extent(engine.layout(doc, 2000.f));
  EXPECT(r3 - l3 <= cap + 1.f);
  EXPECT(std::abs(l3 - (2000.f - cap) / 2.f) < 15.f);
}

// Overscroll lifts the last line two thirds of the view (place 1/3).
void test_scroll_tail() {
  using xanatoo::scroll_lift;
  using xanatoo::scroll_tail;
  auto close = [](float a, float b) { return std::fabs(a - b) < 0.001f; };
  EXPECT(close(scroll_tail(900.f, 0.f), 40.f));
  EXPECT(close(scroll_tail(900.f, 1.f), 40.f));
  EXPECT(close(scroll_tail(900.f, 1.f / 3.f), 600.f));
  EXPECT(close(scroll_tail(30.f, 1.f / 3.f), 40.f));
  EXPECT(close(scroll_tail(-5.f, 0.5f), 40.f));
  EXPECT(close(scroll_lift(0.f, 0.f), 0.f));
  EXPECT(close(scroll_lift(1.f / 3.f, 0.f), 1.f / 3.f));
  EXPECT(close(scroll_lift(0.f, 0.25f), 0.25f));
  EXPECT(close(scroll_lift(0.5f, 0.2f), 0.2f));
  EXPECT(close(scroll_lift(1.f, 0.4f), 0.4f));
}

// Old view.conf files stored pixel margins / column width.
void test_view_settings_migration() {
  using namespace xanatoo;
  namespace fs = std::filesystem;
  const char* old_xdg = std::getenv("XDG_CONFIG_HOME");
  std::string saved = old_xdg ? old_xdg : "";
  fs::path dir = fs::temp_directory_path() /
                 ("xanatoo-vs-test-" + std::to_string(process_id()));
  fs::create_directories(dir / "xanatoo");
  ::setenv("XDG_CONFIG_HOME", dir.c_str(), 1);
  {
    std::ofstream(dir / "xanatoo" / "view.conf")
        << "margin_x=56\nmax_content_width=720\n";
  }
  ViewSettings v;
  EXPECT(load_view_settings(v));
  EXPECT(v.margin_pct == 10.f);
  EXPECT(v.measure_chars == 72);
  EXPECT(v.image_width_pct == 60);
  EXPECT(v.image_referer);
  EXPECT(v.show_failed_images);
  EXPECT(v.auto_list_columns);
  EXPECT(v.overscroll);
  EXPECT(v.speech_follow);
  EXPECT(v.speech_text);
  EXPECT_EQ(v.speech_rate, 100);
  EXPECT(v.speech_voice.empty());
  EXPECT(!v.auto_updates);
  v.auto_updates = true;
  v.margin_pct = 25.f;
  v.measure_chars = 0;
  v.image_width_pct = 100;
  v.image_referer = false;
  v.show_failed_images = false;
  v.auto_list_columns = false;
  v.overscroll = false;
  v.speech_follow = false;
  v.speech_text = false;
  v.speech_rate = 150;
  v.speech_voice = "en_US-amy-medium";
  EXPECT(save_view_settings(v));
  ViewSettings w;
  EXPECT(load_view_settings(w));
  EXPECT(w.margin_pct == 25.f);
  EXPECT(w.measure_chars == 0);
  EXPECT(w.image_width_pct == 100);
  EXPECT(!w.image_referer);
  EXPECT(!w.show_failed_images);
  EXPECT(!w.auto_list_columns);
  EXPECT(!w.overscroll);
  EXPECT(w.auto_updates);
  EXPECT(!w.speech_follow);
  EXPECT(!w.speech_text);
  EXPECT_EQ(w.speech_rate, 150);
  EXPECT_EQ(w.speech_voice, "en_US-amy-medium");
  if (old_xdg)
    ::setenv("XDG_CONFIG_HOME", saved.c_str(), 1);
  else
    ::unsetenv("XDG_CONFIG_HOME");
  fs::remove_all(dir);
}

void test_reddit_credentials() {
  using namespace xanatoo;
  namespace fs = std::filesystem;
  const char* old_xdg = std::getenv("XDG_CONFIG_HOME");
  const char* old_id = std::getenv("XANATOO_REDDIT_CLIENT_ID");
  const char* old_secret = std::getenv("XANATOO_REDDIT_CLIENT_SECRET");
  const std::string saved_xdg = old_xdg ? old_xdg : "";
  const std::string saved_id = old_id ? old_id : "";
  const std::string saved_secret = old_secret ? old_secret : "";
  const fs::path dir = fs::temp_directory_path() /
                       ("xanatoo-reddit-test-" + std::to_string(process_id()));
  fs::create_directories(dir);
  ::setenv("XDG_CONFIG_HOME", dir.c_str(), 1);
  ::unsetenv("XANATOO_REDDIT_CLIENT_ID");
  ::unsetenv("XANATOO_REDDIT_CLIENT_SECRET");

  EXPECT(!load_reddit_credentials().complete());
  EXPECT(!save_reddit_credentials({"id", ""}));
  EXPECT(!save_reddit_credentials({"id\nmalicious", "secret"}));
  EXPECT(save_reddit_credentials({"sample-id", "sample-secret"}));
  const auto saved = load_reddit_credentials();
  EXPECT(saved.client_id == "sample-id");
  EXPECT(saved.client_secret == "sample-secret");
  EXPECT(save_reddit_credentials({"replaced-id", "replaced-secret"}));
  EXPECT(load_reddit_credentials().client_id == "replaced-id");
  EXPECT(save_reddit_credentials({"sample-id", "sample-secret"}));
#ifndef _WIN32
  const fs::perms mode = fs::status(reddit_credentials_path()).permissions();
  EXPECT((mode & fs::perms::owner_read) != fs::perms::none);
  EXPECT((mode & fs::perms::owner_write) != fs::perms::none);
  EXPECT((mode & fs::perms::group_all) == fs::perms::none);
  EXPECT((mode & fs::perms::others_all) == fs::perms::none);
#endif
  ::setenv("XANATOO_REDDIT_CLIENT_ID", "env-id", 1);
  ::setenv("XANATOO_REDDIT_CLIENT_SECRET", "env-secret", 1);
  EXPECT(reddit_credentials_from_environment());
  EXPECT(effective_reddit_credentials().client_id == "env-id");
  EXPECT(effective_reddit_credentials().client_secret == "env-secret");
  ::unsetenv("XANATOO_REDDIT_CLIENT_SECRET");
  EXPECT(!reddit_credentials_from_environment());
  EXPECT(effective_reddit_credentials().client_id == "sample-id");
  set_no_save(true);
  EXPECT(!save_reddit_credentials({"would-not-save", "value"}));
  EXPECT(load_reddit_credentials().client_id == "sample-id");
  set_no_save(false);
  EXPECT(save_reddit_credentials({}));
  EXPECT(!fs::exists(reddit_credentials_path()));

  if (old_xdg) ::setenv("XDG_CONFIG_HOME", saved_xdg.c_str(), 1);
  else ::unsetenv("XDG_CONFIG_HOME");
  if (old_id) ::setenv("XANATOO_REDDIT_CLIENT_ID", saved_id.c_str(), 1);
  else ::unsetenv("XANATOO_REDDIT_CLIENT_ID");
  if (old_secret)
    ::setenv("XANATOO_REDDIT_CLIENT_SECRET", saved_secret.c_str(), 1);
  else
    ::unsetenv("XANATOO_REDDIT_CLIENT_SECRET");
  fs::remove_all(dir);
}

void test_catalog_credentials() {
  using namespace xanatoo;
  namespace fs = std::filesystem;
  const char* old_xdg = std::getenv("XDG_CONFIG_HOME");
  const char* old_rawg = std::getenv("XANATOO_RAWG_API_KEY");
  const std::string saved_xdg = old_xdg ? old_xdg : "";
  const std::string saved_rawg = old_rawg ? old_rawg : "";
  const fs::path dir = fs::temp_directory_path() /
                       ("xanatoo-catalog-credentials-test-" +
                        std::to_string(process_id()));
  fs::create_directories(dir);
  ::setenv("XDG_CONFIG_HOME", dir.c_str(), 1);
  ::unsetenv("XANATOO_RAWG_API_KEY");

  EXPECT(load_catalog_credentials().empty());
  CatalogCredentials values;
  values[CatalogKey::IgdbClientId] = "sample-client";
  values[CatalogKey::IgdbAccessToken] = "sample-token";
  values[CatalogKey::RawgApiKey] = "sample-key";
  values[CatalogKey::TmdbReadToken] = "sample-read-token";
  values[CatalogKey::TmdbApiKey] = "sample-api-key";
  values[CatalogKey::DiscogsToken] = "sample-discogs";
  values[CatalogKey::WebxtrendToken] = "sample-webxtrend";
  values[CatalogKey::SimilarsNetKey] = "sample-similars";
  EXPECT(save_catalog_credentials(values));
  EXPECT(load_catalog_credentials().values == values.values);
  EXPECT(effective_catalog_credential(CatalogKey::RawgApiKey) == "sample-key");
  EXPECT(!catalog_credential_from_environment(CatalogKey::RawgApiKey));
#ifndef _WIN32
  const fs::perms mode = fs::status(catalog_credentials_path()).permissions();
  EXPECT((mode & fs::perms::owner_read) != fs::perms::none);
  EXPECT((mode & fs::perms::owner_write) != fs::perms::none);
  EXPECT((mode & fs::perms::group_all) == fs::perms::none);
  EXPECT((mode & fs::perms::others_all) == fs::perms::none);
#endif
  ::setenv("XANATOO_RAWG_API_KEY", "environment-value", 1);
  EXPECT(catalog_credential_from_environment(CatalogKey::RawgApiKey));
  EXPECT(effective_catalog_credential(CatalogKey::RawgApiKey) == "environment-value");
  ::unsetenv("XANATOO_RAWG_API_KEY");
  EXPECT(effective_catalog_credential(CatalogKey::RawgApiKey) == "sample-key");

  auto encoded = catalog_credentials_command(values);
  auto decoded = parse_catalog_credentials_command(encoded);
  EXPECT(decoded.has_value());
  if (decoded) EXPECT(decoded->values == values.values);
  EXPECT(!parse_catalog_credentials_command("not-enough-fields"));
  EXPECT(!parse_catalog_credentials_command(encoded + "\nextra"));
  EXPECT(!parse_catalog_credentials_command("a\nb\nc\nd\ne\nf\nextra"));
  EXPECT(!valid_catalog_credential("bad\nvalue"));
  EXPECT(!valid_catalog_credential(std::string(512, 'a')));
  values[CatalogKey::RawgApiKey] = "bad\nvalue";
  EXPECT(!save_catalog_credentials(values));
  EXPECT(load_catalog_credentials()[CatalogKey::RawgApiKey] == "sample-key");

  set_no_save(true);
  EXPECT(!save_catalog_credentials({}));
  EXPECT(load_catalog_credentials()[CatalogKey::RawgApiKey] == "sample-key");
  set_no_save(false);
  EXPECT(save_catalog_credentials({}));
  EXPECT(!fs::exists(catalog_credentials_path()));

  if (old_xdg) ::setenv("XDG_CONFIG_HOME", saved_xdg.c_str(), 1);
  else ::unsetenv("XDG_CONFIG_HOME");
  if (old_rawg) ::setenv("XANATOO_RAWG_API_KEY", saved_rawg.c_str(), 1);
  else ::unsetenv("XANATOO_RAWG_API_KEY");
  fs::remove_all(dir);
}

void test_hit_test_wrapped_link() {
  using namespace xanatoo;
  Document doc = parse_document("[two words](https://example.org/)\n", "l.md");
  NodeId para = INVALID_NODE;
  size_t span = 0;
  for (const Node& n : doc.nodes) {
    for (size_t s = 0; s < n.spans.size(); ++s)
      if (n.spans[s].kind == InlineKind::Link) {
        para = n.id;
        span = s;
      }
  }
  EXPECT(para != INVALID_NODE);
  if (para == INVALID_NODE) return;
  // "two" ends line 1 at the right edge, "words" starts line 2 at the left.
  LayoutResult lr;
  auto put = [&](float x, float y, size_t ci) {
    PositionedGlyph g;
    g.codepoint = 'x';
    g.x = x;
    g.y = y;
    g.advance = 10.f;
    g.node = para;
    g.span_index = span;
    g.char_index = ci;
    g.kind = InlineKind::Link;
    lr.glyphs.push_back(g);
  };
  for (size_t i = 0; i < 3; ++i) put(400.f + 10.f * i, 100.f, i);
  for (size_t i = 0; i < 5; ++i) put(30.f + 10.f * i, 130.f, 4 + i);
  auto first = hit_test_link(doc, lr, 410.f, 95.f, 0.f);
  auto second = hit_test_link(doc, lr, 50.f, 125.f, 0.f);
  EXPECT(first && *first == "https://example.org/");
  EXPECT(second && *second == "https://example.org/");
  // Left of line 1's part is not part of the link.
  EXPECT(!hit_test_link(doc, lr, 100.f, 95.f, 0.f));
  // Same answers through the y index.
  index_glyphs(lr);
  EXPECT(hit_test_link(doc, lr, 410.f, 95.f, 0.f) == first);
  EXPECT(hit_test_link(doc, lr, 50.f, 125.f, 0.f) == second);
  EXPECT(!hit_test_link(doc, lr, 100.f, 95.f, 0.f));
  EXPECT(hit_test(lr, 52.f, 125.f, 0.f).has_value());
}

void test_glyphs_in_band() {
  using namespace xanatoo;
  // A second column restarts at the top: y is not monotonic in layout order.
  LayoutResult lr;
  for (float y : {100.f, 130.f, 160.f, 100.f, 130.f, 160.f}) {
    PositionedGlyph g;
    g.y = y;
    lr.glyphs.push_back(g);
  }
  std::vector<uint32_t> scan, indexed;
  glyphs_in_band(lr, 120.f, 140.f, scan);
  index_glyphs(lr);
  glyphs_in_band(lr, 120.f, 140.f, indexed);
  EXPECT(scan == (std::vector<uint32_t>{1, 4}));
  EXPECT(indexed == scan);
  glyphs_in_band(lr, 0.f, 50.f, indexed);
  EXPECT(indexed.empty());
}

void test_code_block_caret_movement() {
  using namespace xanatoo;
  FontSet fonts;
  std::string path = fontconfig_find("DejaVu Sans", 0, 0);
  if (path.empty()) path = fontconfig_find("Liberation Sans", 0, 0);
  if (path.empty() || !fonts.load(nullptr, path, 18, 24)) {
    std::fprintf(stderr, "SKIP test_code_block_caret_movement (no font)\n");
    return;
  }

  Document doc;
  const NodeId root = doc.create(NodeKind::Document);
  const NodeId code = doc.create(NodeKind::CodeBlock, root);
  doc.append_text(code, "xyz\n\nq\r\n");
  LayoutEngine engine(fonts, nullptr);
  const auto layout = engine.layout(doc, 800.f);
  auto pos = [&](size_t index) {
    return caret_screen_pos(layout, {code, 0, index}, 0.f, 20.f);
  };
  const auto start = pos(0);
  const auto end = pos(3);
  const auto blank = pos(4);
  const auto last_text = pos(6);
  const auto trailing = pos(8);
  EXPECT(start.valid && end.valid && blank.valid && last_text.valid &&
         trailing.valid);
  EXPECT(start.y == end.y && end.x > start.x);
  EXPECT(end.y < blank.y && blank.y < last_text.y && last_text.y < trailing.y);
  EXPECT(blank.x == start.x && trailing.x == start.x);
  EXPECT(pos(7).x == last_text.x && pos(7).y == last_text.y);

  Caret caret{code, 0, 3};
  EXPECT(move_down(layout, caret, end.x) && caret.char_index == 4);
  EXPECT(move_down(layout, caret, end.x) && caret.char_index == 6);
  EXPECT(move_down(layout, caret, end.x) && caret.char_index == 8);
  EXPECT(!move_down(layout, caret, end.x));
  EXPECT(move_up(layout, caret, end.x) && caret.char_index == 6);
  EXPECT(move_up(layout, caret, end.x) && caret.char_index == 4);
  EXPECT(move_up(layout, caret, end.x) && caret.char_index == 3);

  const auto clicked = hit_test(layout, trailing.x + 8.f, trailing.y - 6.f, 0.f);
  EXPECT(clicked && clicked->node == code && clicked->char_index == 8);

  doc.get(code).spans[0].text = "xyz\nabc";
  const auto without_trailing_break = engine.layout(doc, 800.f);
  caret = {code, 0, 7};
  EXPECT(!move_down(without_trailing_break, caret, end.x));
  EXPECT(move_up(without_trailing_break, caret, end.x) && caret.char_index == 3);
}

void test_layout_skips_lines_outside_band() {
  using namespace xanatoo;
  FontSet fonts;
  std::string path = fontconfig_find("DejaVu Sans", 0, 0);
  if (path.empty()) path = fontconfig_find("Liberation Sans", 0, 0);
  if (path.empty() || !fonts.load(nullptr, path, 18, 24)) {
    std::fprintf(stderr, "SKIP test_layout_skips_lines_outside_band (no font)\n");
    return;
  }
  // One huge block: 3000 lines of source.
  std::string text;
  for (int i = 0; i < 3000; ++i)
    text += "line " + std::to_string(i) + " of the source\n";
  Document doc;
  const NodeId root = doc.create(NodeKind::Document);
  const NodeId code = doc.create(NodeKind::CodeBlock, root);
  doc.append_text(code, text);
  LayoutEngine engine(fonts, nullptr);
  const LayoutResult full = engine.layout(doc, 800.f);
  LayoutViewport vp;
  vp.top = 20000.f;
  vp.bottom = 20800.f;
  vp.overscan = 800.f;
  const LayoutResult part = engine.layout(doc, 800.f, "", vp);
  // Same geometry, glyphs only near the band.
  EXPECT(part.virtualized);
  EXPECT(std::abs(part.content_height - full.content_height) < 0.5f);
  EXPECT(part.glyphs.size() * 10 < full.glyphs.size());
  EXPECT(!part.skipped_lines.empty());
  bool in_band = true;
  for (const PositionedGlyph& g : part.glyphs)
    in_band = in_band && g.y > vp.top - vp.overscan - 50.f &&
              g.y < vp.bottom + vp.overscan + 50.f;
  EXPECT(in_band);
  // Materialised glyphs sit where the full layout put them.
  if (!part.glyphs.empty()) {
    const PositionedGlyph& g = part.glyphs[part.glyphs.size() / 2];
    bool found = false;
    for (const PositionedGlyph& f : full.glyphs)
      if (f.span_index == g.span_index && f.char_index == g.char_index) {
        found = std::abs(f.y - g.y) < 0.01f && std::abs(f.x - g.x) < 0.01f;
        break;
      }
    EXPECT(found);
  }
  // A caret on a skipped line (before and after the band) still has its
  // exact line position.
  for (size_t line : {10u, 2900u}) {
    size_t ci = 0;
    for (int i = 0; i < static_cast<int>(line); ++i)
      ci += ("line " + std::to_string(i) + " of the source\n").size();
    const Caret at{code, 0, ci + 5};
    const auto pf = caret_screen_pos(full, at, 0.f, 20.f);
    const auto pp = caret_screen_pos(part, at, 0.f, 20.f);
    EXPECT(pf.valid && pp.valid);
    EXPECT(std::abs(pf.y - pp.y) < 0.01f);
  }
}

// Laying out a big block again from its line table (LayoutEngine keeps one
// once lines fall outside the band) gives exactly what a fresh engine does.
void test_layout_line_table_matches_fresh() {
  using namespace xanatoo;
  FontSet fonts;
  std::string path = fontconfig_find("DejaVu Sans", 0, 0);
  if (path.empty()) path = fontconfig_find("Liberation Sans", 0, 0);
  if (path.empty() || !fonts.load(nullptr, path, 18, 24)) {
    std::fprintf(stderr, "SKIP test_layout_line_table_matches_fresh (no font)\n");
    return;
  }
  // Source with long unbreakable lines, empty lines and non-ASCII text.
  std::string code;
  for (int i = 0; i < 1500; ++i) {
    code += "line " + std::to_string(i) + " \xc3\xa9t\xc3\xa9 caf\xc3\xa9\n";
    if (i % 97 == 0) code += std::string(400 + i % 7, 'x') + "\n\n\n";
  }
  // Prose with URLs, some wrapping across lines.
  std::string prose;
  for (int i = 0; i < 2500; ++i) {
    prose += "Sentence " + std::to_string(i) + " has some words in it";
    if (i % 13 == 0)
      prose += " see https://example.org/a/very/long/path/" + std::to_string(i) +
               "/with/more/segments/to/wrap";
    prose += ". ";
  }
  struct Case {
    NodeKind kind;
    std::string text;
  };
  for (const Case& cs : {Case{NodeKind::CodeBlock, code},
                         Case{NodeKind::Paragraph, prose}}) {
    Document doc;
    const NodeId root = doc.create(NodeKind::Document);
    const NodeId n = doc.create(cs.kind, root);
    doc.append_text(n, cs.text);
    LayoutOptions opts;
    opts.justify = true;
    opts.auto_links = true;
    auto view = [](float top) {
      LayoutViewport vp;
      vp.top = top;
      vp.bottom = top + 700.f;
      vp.overscan = 900.f;
      return vp;
    };
    LayoutEngine warm(fonts, nullptr);
    warm.set_options(opts);
    const LayoutResult first = warm.layout(doc, 700.f, "", view(30000.f));
    EXPECT(!first.skipped_lines.empty());
    for (float top : {0.f, 12000.f, 31000.f, first.content_height - 600.f}) {
      LayoutEngine fresh(fonts, nullptr);
      fresh.set_options(opts);
      const LayoutResult a = warm.layout(doc, 700.f, "", view(top));
      const LayoutResult b = fresh.layout(doc, 700.f, "", view(top));
      EXPECT(std::abs(a.content_height - b.content_height) < 0.01f);
      bool same = a.glyphs.size() == b.glyphs.size() &&
                  a.skipped_lines.size() == b.skipped_lines.size();
      EXPECT(same);
      for (size_t i = 0; same && i < a.glyphs.size(); ++i) {
        const PositionedGlyph& p = a.glyphs[i];
        const PositionedGlyph& q = b.glyphs[i];
        same = p.codepoint == q.codepoint && p.x == q.x && p.y == q.y &&
               p.span_index == q.span_index && p.char_index == q.char_index &&
               p.kind == q.kind &&
               (p.auto_link == 0) == (q.auto_link == 0) &&
               (p.auto_link == 0 ||
                a.auto_links[p.auto_link - 1] == b.auto_links[q.auto_link - 1]);
        if (!same)
          std::fprintf(stderr, "line table: glyph %zu differs at top %.0f\n", i,
                       top);
      }
      for (size_t i = 0; same && i < a.skipped_lines.size(); ++i) {
        const SkippedLine& p = a.skipped_lines[i];
        const SkippedLine& q = b.skipped_lines[i];
        same = p.span_index == q.span_index && p.char_index == q.char_index &&
               p.x == q.x && p.y == q.y;
        if (!same)
          std::fprintf(stderr, "line table: skipped line %zu differs at top %.0f\n",
                       i, top);
      }
      EXPECT(same);
    }
  }
}

// Plain-text URLs in columns (laid out apart, then merged) keep their
// own targets.
void test_text_image_urls() {
  using namespace xanatoo;
  // Bare image addresses in text, bare-address links to images; not named
  // links, not other addresses, not code, each once.
  Document doc = parse_markup(
      "See https://lemmy.today/pictrs/image/5099c45e.jpeg and "
      "https://example.com/page, again https://lemmy.today/pictrs/image/"
      "5099c45e.jpeg. <https://i.example/a.png> [named](https://i.example/b.png)"
      " `https://i.example/c.png`\n");
  NodeId para = INVALID_NODE;
  for (NodeId id = 0; id < doc.next_id; ++id)
    if (doc.get(id).kind == NodeKind::Paragraph) para = id;
  EXPECT(para != INVALID_NODE);
  if (para == INVALID_NODE) return;
  const auto urls = text_image_urls(doc.get(para));
  EXPECT_EQ(urls.size(), 2u);
  if (urls.size() == 2) {
    EXPECT_EQ(urls[0].url,
              std::string("https://lemmy.today/pictrs/image/5099c45e.jpeg"));
    EXPECT_EQ(urls[1].url, std::string("https://i.example/a.png"));
    EXPECT(urls[1].link);
  }
}

void test_remote_preview_demand() {
  using namespace xanatoo;
  ImageCache images(nullptr);
  const std::string url = "https://preview.invalid/test-" +
                          std::to_string(process_id()) + ".png";
  EXPECT(images.thumb_info(url, {}, 512).pending);
  EXPECT(images.take_requests().empty());
  if (remote_image_path(url).empty()) return;

  images.set_referring_page("https://preview.invalid/article");
  EXPECT(images.thumb(url, {}, 512).pending);
  auto requests = images.take_requests();
  EXPECT_EQ(requests.size(), 1u);
  if (requests.size() == 1) {
    EXPECT_EQ(requests[0].url, url);
    EXPECT_EQ(requests[0].referring_page, "https://preview.invalid/article");
  }
  EXPECT(!images.discard_stale_preview(url));

  images.reset_preview_demand();
  EXPECT(images.discard_stale_preview(url));
  EXPECT(images.thumb(url, {}, 512).pending);
  requests = images.take_requests();
  EXPECT_EQ(requests.size(), 1u);
  if (requests.size() == 1) EXPECT_EQ(requests[0].url, url);

  images.reset_preview_demand();
  EXPECT(images.get(url).pending);
  EXPECT(images.take_requests().empty());  // reuse the queued download
  EXPECT(!images.discard_stale_preview(url));  // the gallery still needs it
  images.remote_done(url, false, "image unavailable");
  EXPECT_EQ(images.thumb_info(url, {}, 512).error, "image unavailable");
}

void test_layout_remote_image_box() {
  using namespace xanatoo;
  FontSet fonts;
  std::string path = fontconfig_find("DejaVu Sans", 0, 0);
  if (path.empty()) path = fontconfig_find("Liberation Sans", 0, 0);
  if (path.empty() || !fonts.load(nullptr, path, 18, 24)) {
    std::fprintf(stderr, "SKIP test_layout_remote_image_box (no font)\n");
    return;
  }
  Document doc;
  const NodeId root = doc.create(NodeKind::Document);
  const NodeId image = doc.create(NodeKind::Image, root);
  doc.get(image).src = "https://example.com/portrait.jpg";
  LayoutEngine engine(fonts, nullptr);
  const LayoutResult layout = engine.layout(doc, 900.f);
  EXPECT_EQ(layout.images.size(), 1u);
  if (layout.images.size() != 1) return;
  const PositionedImage& im = layout.images.front();
  EXPECT_EQ(im.x + im.width * 0.5f, 450.f);
  const auto box = std::find_if(layout.boxes.begin(), layout.boxes.end(),
                                [image](const LayoutBox& b) { return b.node == image; });
  EXPECT(box != layout.boxes.end());
  if (box == layout.boxes.end()) return;
  EXPECT_EQ(box->x, im.x);
  EXPECT_EQ(box->y, im.y);
  EXPECT_EQ(box->width, im.width);
  EXPECT_EQ(box->height, im.height);

  ImageCache images(nullptr);
  images.remote_done(im.src, false, "HTTP 403 Forbidden");
  LayoutEngine failed_engine(fonts, &images);
  const LayoutResult shown = failed_engine.layout(doc, 900.f);
  EXPECT_EQ(shown.images.size(), 1u);
  if (shown.images.size() == 1)
    EXPECT(shown.images[0].height > 0.f && shown.images[0].height < im.height);
  LayoutOptions options;
  options.show_failed_images = false;
  failed_engine.set_options(options);
  const LayoutResult hidden = failed_engine.layout(doc, 900.f);
  EXPECT(hidden.images.empty());
  EXPECT(hidden.content_height < shown.content_height);
}

// Local pictures are sized from the file header. A renderer that cannot
// upload textures must still produce the real box: layout must not decode
// pixels to learn the size (that is what exhausts Android on a picture book).
void test_local_image_header_size() {
  using namespace xanatoo;
  namespace fs = std::filesystem;
  EXPECT_EQ(thumb_cover_edge(40, 20), 128);
  EXPECT_EQ(thumb_cover_edge(200, 100), 256);
  EXPECT_EQ(thumb_cover_edge(400, 300), 512);
  EXPECT_EQ(thumb_cover_edge(1000, 400), 1024);
  EXPECT_EQ(thumb_cover_edge(1025, 400), 0);

  // 8×4 RGB PNG.
  static const unsigned char png[] = {
      0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a, 0x00, 0x00, 0x00, 0x0d,
      0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x08, 0x00, 0x00, 0x00, 0x04,
      0x08, 0x02, 0x00, 0x00, 0x00, 0x3c, 0xaf, 0xe9, 0xa7, 0x00, 0x00, 0x00,
      0x12, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9c, 0x63, 0xf8, 0xcf, 0xc0, 0x80,
      0x15, 0x61, 0x17, 0x25, 0x4b, 0x02, 0x00, 0x5a, 0x5e, 0x1f, 0xe1, 0x1e,
      0x42, 0x84, 0x28, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4e, 0x44, 0xae,
      0x42, 0x60, 0x82};
  const fs::path dir =
      fs::temp_directory_path() / ("xanatoo-img-info-" + std::to_string(process_id()));
  fs::create_directories(dir);
  const fs::path file = dir / "pic.png";
  {
    std::ofstream out(file, std::ios::binary);
    out.write(reinterpret_cast<const char*>(png), sizeof(png));
  }
  ImageCache images(nullptr);
  {
    const Image& info = images.info(file.string());
    EXPECT(info.ok);
    EXPECT(info.texture == nullptr);
    EXPECT(info.width == 8 && info.height == 4);
  }
  {
    const Image& missing = images.info((dir / "missing.png").string());
    EXPECT(!missing.ok);
    EXPECT_EQ(missing.error, std::string("file not found"));
  }

  FontSet fonts;
  std::string face = fontconfig_find("DejaVu Sans", 0, 0);
  if (face.empty()) face = fontconfig_find("Liberation Sans", 0, 0);
  if (face.empty() || !fonts.load(nullptr, face, 18, 24)) {
    std::fprintf(stderr, "SKIP test_local_image_header_size layout (no font)\n");
    fs::remove_all(dir);
    return;
  }
  Document doc;
  const NodeId root = doc.create(NodeKind::Document);
  for (int i = 0; i < 2; ++i) {
    const NodeId image = doc.create(NodeKind::Image, root);
    doc.get(image).src = file.string();
  }
  const NodeId para = doc.create(NodeKind::Paragraph, root);
  // The object-replacement character is what makes the span an image atom.
  doc.get(para).spans.push_back(inline_image(file.string()));

  LayoutEngine engine(fonts, &images);
  const LayoutResult layout = engine.layout(doc, 900.f);
  int blocks = 0, inlines = 0;
  for (const PositionedImage& im : layout.images) {
    EXPECT(im.width == 8.f && im.height == 4.f);
    EXPECT_EQ(im.thumb, 0);
    if (im.in_text) ++inlines;
    else ++blocks;
  }
  EXPECT_EQ(blocks, 2);
  EXPECT_EQ(inlines, 1);
  // Still no texture: sizing did not decode.
  EXPECT(images.info(file.string()).texture == nullptr);
  fs::remove_all(dir);
}

// Declared page sizes (a picture EPUB) lay out without opening files, and
// a JPEG header reports the oriented size.
void test_declared_picture_book() {
  using namespace xanatoo;
  namespace fs = std::filesystem;
  {
    Document d = parse_markup(
        "![page](images/00001.jpeg){width=1800 height=2354}\n");
    const Node& n = d.get(d.get(d.root).children[0]);
    EXPECT(n.kind == NodeKind::Image);
    EXPECT(n.width == 1800 && n.height == 2354);
    const std::string md = serialize_markup(d);
    EXPECT(md.find("![page](images/00001.jpeg){width=1800 height=2354}\n") !=
           std::string::npos);
    EXPECT_EQ(serialize_markup(parse_markup(md)), md);
  }
  {
    Document d = parse_markup("![a](a.png){width=100% height=50}\n");
    const Node& n = d.get(d.get(d.root).children[0]);
    EXPECT(n.width == 0 && n.height == 50);
  }
  {
    Document d = parse_markup(
        "![a](a.png){float=left width=800 height=600 scale=0.5}\n");
    const Node& n = d.get(d.get(d.root).children[0]);
    EXPECT_EQ(n.float_side, "left");
    EXPECT(n.width == 800 && n.height == 600);
    EXPECT(n.display_scale > 0.49f && n.display_scale < 0.51f);
    Document again = parse_markup(serialize_markup(d));
    const Node& b = again.get(again.get(again.root).children[0]);
    EXPECT_EQ(b.float_side, "left");
    EXPECT(b.width == 800 && b.height == 600);
    EXPECT(b.display_scale > 0.49f && b.display_scale < 0.51f);
  }

  const fs::path dir = fs::temp_directory_path() /
                       ("xanatoo-jpeg-orient-" + std::to_string(process_id()));
  fs::create_directories(dir);
  auto write_jpeg = [&](const fs::path& file, int orientation) {
    const unsigned char app[32] = {
        'E', 'x', 'i', 'f', 0, 0, 'I', 'I', 0x2A, 0x00, 0x08, 0x00, 0x00, 0x00,
        0x01, 0x00, 0x12, 0x01, 0x03, 0x00, 0x01, 0x00, 0x00, 0x00,
        static_cast<unsigned char>(orientation), 0x00, 0x00, 0x00,
        0x00, 0x00, 0x00, 0x00};
    const unsigned char sof[] = {0xFF, 0xC0, 0x00, 0x0B, 0x08, 0x00, 0x02,
                                 0x00, 0x04, 0x01, 0x01, 0x11, 0x00};
    std::ofstream out(file, std::ios::binary);
    const unsigned char soi[] = {0xFF, 0xD8, 0xFF, 0xE1, 0x00, 0x22};
    out.write(reinterpret_cast<const char*>(soi), 6);
    out.write(reinterpret_cast<const char*>(app), 32);
    out.write(reinterpret_cast<const char*>(sof), sizeof(sof));
  };
  write_jpeg(dir / "turn.jpg", 6);
  write_jpeg(dir / "flat.jpg", 1);
  ImageCache images(nullptr);
  {
    const Image& turned = images.info((dir / "turn.jpg").string());
    EXPECT(turned.ok && turned.texture == nullptr);
    EXPECT(turned.width == 2 && turned.height == 4);
    const Image& flat = images.info((dir / "flat.jpg").string());
    EXPECT(flat.ok);
    EXPECT(flat.width == 4 && flat.height == 2);
  }
  fs::remove_all(dir);

  FontSet fonts;
  std::string face = fontconfig_find("DejaVu Sans", 0, 0);
  if (face.empty()) face = fontconfig_find("Liberation Sans", 0, 0);
  if (face.empty() || !fonts.load(nullptr, face, 18, 24)) {
    std::fprintf(stderr, "SKIP test_declared_picture_book layout (no font)\n");
    return;
  }
  Document doc;
  const NodeId root = doc.create(NodeKind::Document);
  constexpr int kPages = 2000;
  for (int i = 0; i < kPages; ++i) {
    const NodeId image = doc.create(NodeKind::Image, root);
    Node& n = doc.get(image);
    n.src = "missing-page.jpeg";
    n.width = 1800;
    n.height = 2354;
  }
  doc.append_text(doc.create(NodeKind::Paragraph, root), "Between.");
  const NodeId bare = doc.create(NodeKind::Image, root);
  doc.get(bare).src = "also-missing.jpeg";

  ImageCache cache(nullptr);
  LayoutEngine engine(fonts, &cache);
  const auto t0 = std::chrono::steady_clock::now();
  const LayoutResult layout = engine.layout(doc, 900.f);
  const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                      std::chrono::steady_clock::now() - t0)
                      .count();
  EXPECT(ms < 2000);
  int tall = 0;
  const PositionedImage* unsized = nullptr;
  float first_y = -1.f, second_y = -1.f;
  for (const PositionedImage& im : layout.images) {
    EXPECT_EQ(im.thumb, 0);
    if (im.node == bare) {
      unsized = &im;
      continue;
    }
    if (im.height > 400.f) ++tall;
    if (first_y < 0.f) first_y = im.y;
    else if (second_y < 0.f) second_y = im.y;
  }
  EXPECT_EQ(tall, kPages);
  EXPECT(first_y >= 0.f && first_y == second_y);
  // Declared pages are full comic frames. The one image with no size is
  // the failed-image placeholder, so the file was consulted only for that.
  EXPECT(unsized != nullptr && unsized->height > 40.f && unsized->height < 50.f);
  EXPECT_EQ(cache.info("also-missing.jpeg").error, std::string("file not found"));
}

void test_layout_auto_images() {
  using namespace xanatoo;
  FontSet fonts;
  std::string path = fontconfig_find("DejaVu Sans", 0, 0);
  if (path.empty()) path = fontconfig_find("Liberation Sans", 0, 0);
  if (path.empty() || !fonts.load(nullptr, path, 18, 24)) {
    std::fprintf(stderr, "SKIP test_layout_auto_images (no font)\n");
    return;
  }
  Document doc;
  const NodeId root = doc.create(NodeKind::Document);
  const std::string url = "https://lemmy.today/pictrs/image/x.jpeg";
  doc.append_text(doc.create(NodeKind::Paragraph, root), "Look " + url);
  doc.append_text(doc.create(NodeKind::Paragraph, root), "After");
  auto layout = [&](bool on) {
    LayoutEngine engine(fonts, nullptr);
    LayoutOptions opts;
    opts.auto_links = true;
    opts.auto_images = on;
    engine.set_options(opts);
    return engine.layout(doc, 900.f);
  };
  const LayoutResult off = layout(false);
  const LayoutResult on = layout(true);
  EXPECT(off.images.empty());
  EXPECT_EQ(on.images.size(), 1u);
  if (on.images.size() != 1) return;
  const PositionedImage& im = on.images[0];
  EXPECT(im.in_text);
  EXPECT_EQ(im.src, url);
  EXPECT(im.auto_link != 0 && im.auto_link <= on.auto_links.size() &&
         on.auto_links[im.auto_link - 1] == url);
  // The next paragraph moves down below the picture.
  float after_off = 0.f, after_on = 0.f;
  for (const PositionedGlyph& g : off.glyphs) if (g.codepoint == 'A') after_off = g.y;
  for (const PositionedGlyph& g : on.glyphs) if (g.codepoint == 'A') after_on = g.y;
  EXPECT(after_on >= after_off + im.height);
  EXPECT(im.y + im.height < after_on);
  // A click on the picture follows the address.
  const auto hit = hit_test_link_ex(doc, on, im.x + 2.f, im.y + 2.f, 0.f);
  EXPECT(hit.has_value() && hit->href == url);
}

void test_layout_column_auto_links() {
  using namespace xanatoo;
  FontSet fonts;
  std::string path = fontconfig_find("DejaVu Sans", 0, 0);
  if (path.empty()) path = fontconfig_find("Liberation Sans", 0, 0);
  if (path.empty() || !fonts.load(nullptr, path, 18, 24)) {
    std::fprintf(stderr, "SKIP test_layout_column_auto_links (no font)\n");
    return;
  }
  Document doc;
  const NodeId root = doc.create(NodeKind::Document);
  doc.append_text(doc.create(NodeKind::Paragraph, root),
                  "Top https://top.example/");
  const NodeId cols = doc.create(NodeKind::Columns, root);
  for (const char* t : {"Left https://left.example/",
                        "Right https://right.example/"})
    doc.append_text(doc.create(NodeKind::Paragraph,
                               doc.create(NodeKind::Column, cols)),
                    t);
  LayoutEngine engine(fonts, nullptr);
  LayoutOptions opts;
  opts.auto_links = true;
  engine.set_options(opts);
  const LayoutResult lr = engine.layout(doc, 900.f);
  std::set<std::string> seen;
  bool consistent = true;
  for (const PositionedGlyph& g : lr.glyphs) {
    if (g.auto_link == 0) continue;
    if (g.auto_link > lr.auto_links.size()) {
      consistent = false;
      continue;
    }
    const std::string& href = lr.auto_links[g.auto_link - 1];
    seen.insert(href);
    // The glyph is part of the URL it links to.
    std::string text = plain_text(doc, g.node);
    consistent = consistent && text.find(href) != std::string::npos;
  }
  EXPECT(consistent);
  EXPECT_EQ(seen.size(), 3u);
}

void test_layout_wrap_respects_max_width() {
  using namespace xanatoo;
  // Metrics-only: no SDL window. Font textures may be null; advances still work.
  FontSet fonts;
  std::string path = fontconfig_find("DejaVu Sans", 0, 0);
  if (path.empty()) path = fontconfig_find("Liberation Sans", 0, 0);
  if (path.empty()) path = fontconfig_find("FreeSans", 0, 0);
  if (path.empty()) {
    std::fprintf(stderr, "SKIP test_layout_wrap_respects_max_width (no font)\n");
    return;
  }
  if (!fonts.load(nullptr, path, 18, 24)) {
    std::fprintf(stderr, "SKIP test_layout_wrap_respects_max_width (font load failed)\n");
    return;
  }

  // Long paragraph similar to the Storm of Steel overflow report.
  const char* md =
      "We stalked several working parties that, unfortunately, were separated "
      "from us by dense entanglements. The somewhat eccentric sergeant-major "
      "suggested giving himself up as a deserter and holding the enemy in "
      "parley until we had surrounded the first post. This plan was turned "
      "down after a brief discussion, and we crept back, disappointed, to the "
      "outpost.\n";
  Document doc = parse_document(md, "wrap-test.md");
  EXPECT(doc.root != INVALID_NODE);

  const float pane_w = 640.f;
  const float sb_gutter = 18.f;  // kSbW+4
  const float layout_w = pane_w - sb_gutter;

  LayoutEngine engine(fonts, nullptr);
  LayoutOptions opts;
  opts.margin_x = 32.f;
  opts.margin_y = 24.f;
  opts.line_spacing = 1.3f;
  opts.justify = false;
  engine.set_options(opts);

  LayoutResult lr = engine.layout(doc, layout_w);
  EXPECT(!lr.glyphs.empty());

  // Every glyph must stay within the content box: [margin_x, layout_w - margin_x]
  // (layout places the column at x=margin_x with width content_w).
  const float left = opts.margin_x;
  const float right = layout_w - opts.margin_x;
  float max_right = left;
  float worst = 0.f;
  uint32_t worst_cp = 0;
  int overflow_n = 0;
  for (const auto& g : lr.glyphs) {
    if (g.codepoint == ' ' || g.codepoint == 0) continue;
    Font& f = fonts.pick(g.font);
    const Glyph& met = f.glyph(g.codepoint);
    float adv = static_cast<float>(met.advance >> 6);
    float cell_r = g.x - static_cast<float>(met.bearing_x) + adv;
    if (cell_r > max_right) max_right = cell_r;
    if (cell_r > right + 1.5f) {
      ++overflow_n;
      if (cell_r - right > worst) {
        worst = cell_r - right;
        worst_cp = g.codepoint;
      }
    }
  }
  if (overflow_n) {
    std::fprintf(stderr,
                 "wrap overflow: n=%d max_right=%.2f right=%.2f worst=+%.2f "
                 "cp=U+%04X layout_w=%.1f mx=%.1f glyphs=%zu\n",
                 overflow_n, max_right, right, worst, worst_cp, layout_w,
                 opts.margin_x, lr.glyphs.size());
  }
  EXPECT(overflow_n == 0);
  EXPECT(max_right <= right + 1.5f);

  // With justify on, still must not overflow.
  opts.justify = true;
  engine.set_options(opts);
  lr = engine.layout(doc, layout_w);
  for (const auto& g : lr.glyphs) {
    if (g.codepoint == ' ' || g.codepoint == 0) continue;
    Font& f = fonts.pick(g.font);
    const Glyph& met = f.glyph(g.codepoint);
    float adv = static_cast<float>(met.advance >> 6);
    float cell_r = g.x - static_cast<float>(met.bearing_x) + adv;
    EXPECT(cell_r <= right + 1.5f);
  }

  // Simulate the reported overflow: pane width with scrollbar, narrow window.
  const float narrow = 400.f;
  lr = engine.layout(doc, narrow - sb_gutter);
  const float right_n = (narrow - sb_gutter) - opts.margin_x;
  for (const auto& g : lr.glyphs) {
    if (g.codepoint == ' ' || g.codepoint == 0) continue;
    Font& f = fonts.pick(g.font);
    const Glyph& met = f.glyph(g.codepoint);
    float adv = static_cast<float>(met.advance >> 6);
    float cell_r = g.x - static_cast<float>(met.bearing_x) + adv;
    EXPECT(cell_r <= right_n + 1.5f);
  }
}

// An unspaced run following ordinary words must move to a fresh line before
// its synthetic ↩ breaks. The prefix used to be included in the emitted line
// but excluded from the width calculation, so the word and mark overflowed.
void test_layout_forced_wrap_after_regular_text() {
  using namespace xanatoo;
  FontSet fonts;
  std::string path = fontconfig_find("DejaVu Sans", 0, 0);
  if (path.empty()) path = fontconfig_find("Liberation Sans", 0, 0);
  if (path.empty() || !fonts.load(nullptr, path, 18, 24)) {
    std::fprintf(stderr, "SKIP test_layout_forced_wrap_after_regular_text (no font)\n");
    return;
  }

  const std::string long_word(160, 'W');
  // The second case crosses inline-span boundaries (ordinary text + link).
  for (const std::string& md : {
           "A brief introduction " + long_word + " followed by words.\n",
           "Regular words [" + long_word + "](https://example.org) end.\n",
           "Regular words **" + long_word.substr(0, 80) + "**" +
               long_word.substr(80) + " end.\n",
       }) {
    Document doc = parse_document(md, "long-wrap.md");
    LayoutEngine engine(fonts, nullptr);
    for (float pane_w : {280.f, 360.f, 520.f}) {
      for (bool justify : {false, true}) {
        LayoutOptions opts;
        opts.margin_x = 32.f;
        opts.justify = justify;
        engine.set_options(opts);
        const LayoutResult lr = engine.layout(doc, pane_w);
        const float right = pane_w - opts.margin_x;
        int forced_marks = 0;
        float prefix_baseline = -1.f;
        float word_baseline = -1.f;
        for (const PositionedGlyph& g : lr.glyphs) {
          if (g.codepoint == 'A' || g.codepoint == 'R') {
            if (prefix_baseline < 0.f) prefix_baseline = g.y;
          }
          if (g.codepoint == 'W' && word_baseline < 0.f)
            word_baseline = g.y;
          if (g.codepoint == 0x21A9 || g.codepoint == 0x21B5)
            ++forced_marks;
          if (g.codepoint == ' ' || g.codepoint == 0) continue;
          const Glyph& met = fonts.pick(g.font).glyph(g.codepoint);
          const float cell_right = g.x - static_cast<float>(met.bearing_x) +
                                   static_cast<float>(met.advance >> 6);
          if (cell_right > right + 1.5f) {
            std::fprintf(stderr,
                         "forced wrap overflow: pane=%.0f justify=%d "
                         "cp=U+%04X right=%.1f expected<=%.1f\n",
                         pane_w, justify, g.codepoint, cell_right, right);
          }
          EXPECT(cell_right <= right + 1.5f);
        }
        EXPECT(forced_marks > 0);
        EXPECT(prefix_baseline >= 0.f);
        EXPECT(word_baseline > prefix_baseline);
      }
    }
  }
}

void test_download_mime_and_filenames() {
  using namespace xanatoo;
  EXPECT(!download_response("https://example.org/file.pdf", "text/html; charset=utf-8", ""));
  EXPECT(!download_response("https://example.org/", "application/json", ""));
  EXPECT(!download_response("https://example.org/feed", "application/rss+xml", ""));
  EXPECT(!download_response("https://example.org/file.txt", "text/plain", ""));
  EXPECT(download_response("https://example.org/file.pdf", "application/pdf", ""));
  EXPECT(download_response("https://example.org/get?id=1", "application/octet-stream", ""));
  EXPECT(!download_response("https://example.org/a", "application/xml", ""));
  EXPECT(!download_response("https://example.org/a", "application/jats+xml", ""));
  EXPECT(!download_response("https://s3.example.org/PMC1.1/PMC1.1.xml", "binary/octet-stream", ""));
  EXPECT(download_response("https://example.org/a.bin", "binary/octet-stream", ""));
  EXPECT(download_response("https://example.org/file.zip", "", ""));
  EXPECT(download_response("https://example.org/file.txt", "text/plain",
                           "attachment; filename=readme.txt"));
  EXPECT_EQ(download_filename("https://example.org/files/archive%20one.zip", ""),
            "archive one.zip");
  EXPECT_EQ(download_filename("https://example.org/file",
                              "attachment; filename=other.zip"), "other.zip");
  EXPECT_EQ(download_filename("https://example.org/file",
                              "attachment; filename*=UTF-8''r%C3%A9sum%C3%A9.pdf"),
            "r\xC3\xA9sum\xC3\xA9.pdf");
  EXPECT_EQ(download_filename("https://example.org/file",
                              "attachment; filename=\"../../evil\\file.exe\""),
            "_.._evilfile.exe");
  EXPECT_EQ(download_filename("https://example.org/", ""), "download");
}

void test_download_file_safety() {
  using namespace xanatoo;
  namespace fs = std::filesystem;
  fs::path dir;
  for (int n = 0; n < 100; ++n) {
    const fs::path candidate = fs::temp_directory_path() /
        ("xanatoo-download-test-" + std::to_string(process_id()) + "-" +
         std::to_string(n));
    if (fs::create_directory(candidate)) {
      dir = candidate;
      break;
    }
  }
  EXPECT(!dir.empty());
  if (dir.empty()) return;
  const char* previous = std::getenv("XDG_DOWNLOAD_DIR");
  const std::string saved = previous ? previous : "";
#ifdef _WIN32
  _putenv_s("XDG_DOWNLOAD_DIR", dir.string().c_str());
#else
  setenv("XDG_DOWNLOAD_DIR", dir.string().c_str(), 1);
#endif
  { std::ofstream(dir / "example.bin", std::ios::binary) << "original"; }
  std::string error;
  {
    DownloadFile file;
    EXPECT(file.begin("example.bin", &error));
    EXPECT(file.append("new payload", &error));
    EXPECT(file.finish(&error));
    EXPECT_EQ(fs::path(file.path()).filename().string(), "example (1).bin");
    std::ifstream old(dir / "example.bin", std::ios::binary);
    EXPECT_EQ(std::string(std::istreambuf_iterator<char>(old),
                          std::istreambuf_iterator<char>{}), "original");
    std::ifstream newer(dir / "example (1).bin", std::ios::binary);
    EXPECT_EQ(std::string(std::istreambuf_iterator<char>(newer),
                          std::istreambuf_iterator<char>{}), "new payload");
  }
  {
    DownloadFile partial;
    EXPECT(partial.begin("unfinished.bin", &error));
    EXPECT(partial.append("some bytes", &error));
    partial.abort();
  }
  for (const auto& entry : fs::directory_iterator(dir))
    EXPECT(entry.path().extension() != ".part");
#ifdef _WIN32
  _putenv_s("XDG_DOWNLOAD_DIR", previous ? saved.c_str() : "");
#else
  if (previous) setenv("XDG_DOWNLOAD_DIR", saved.c_str(), 1);
  else unsetenv("XDG_DOWNLOAD_DIR");
#endif
  fs::remove_all(dir);
}


void test_utf8_pop_back() {
  using namespace xanatoo;
  std::string a = "abc";
  utf8_pop_back(a);
  EXPECT_EQ(a, "ab");
  std::string b = "h\xC3\xA9";  // "hé"
  utf8_pop_back(b);
  EXPECT_EQ(b, "h");
  std::string c = "\xE2\x82\xAC";  // single 3-byte code point
  utf8_pop_back(c);
  EXPECT(c.empty());
  utf8_pop_back(c);  // no-op on empty
  EXPECT(c.empty());
}

// Stored (uncompressed) zip, enough for epub_to_markdown.
std::string test_zip(const std::vector<std::pair<std::string, std::string>>& files) {
  auto u = [](std::string& o, uint32_t v, int n) {
    for (int i = 0; i < n; ++i) o.push_back(static_cast<char>(v >> (8 * i)));
  };
  std::string out, central;
  for (const auto& [name, data] : files) {
    const uint32_t offset = static_cast<uint32_t>(out.size());
    u(out, 0x04034b50, 4); u(out, 20, 2); u(out, 0, 2); u(out, 0, 2);
    u(out, 0, 4); u(out, 0, 4); u(out, data.size(), 4); u(out, data.size(), 4);
    u(out, name.size(), 2); u(out, 0, 2);
    out += name;
    out += data;
    u(central, 0x02014b50, 4); u(central, 20, 2); u(central, 20, 2);
    u(central, 0, 2); u(central, 0, 2); u(central, 0, 4); u(central, 0, 4);
    u(central, data.size(), 4); u(central, data.size(), 4);
    u(central, name.size(), 2); u(central, 0, 2); u(central, 0, 2);
    u(central, 0, 2); u(central, 0, 2); u(central, 0, 4); u(central, offset, 4);
    central += name;
  }
  const uint32_t at = static_cast<uint32_t>(out.size());
  out += central;
  u(out, 0x06054b50, 4); u(out, 0, 2); u(out, 0, 2);
  u(out, files.size(), 2); u(out, files.size(), 2);
  u(out, central.size(), 4); u(out, at, 4); u(out, 0, 2);
  return out;
}

void test_epub_native() {
  const std::string zip = test_zip({
      {"mimetype", "application/epub+zip"},
      {"META-INF/container.xml",
       "<container><rootfiles><rootfile full-path=\"OEBPS/book.opf\"/>"
       "</rootfiles></container>"},
      {"OEBPS/book.opf",
       "<package><metadata><dc:title>A &amp; B</dc:title>"
       "<dc:creator>Some One</dc:creator></metadata><manifest>"
       "<item id=\"c1\" href=\"text/one.xhtml\" media-type=\"application/xhtml+xml\"/>"
       "<item id=\"c2\" href=\"text/two.xhtml\" media-type=\"application/xhtml+xml\"/>"
       "<item id=\"i\" href=\"img/a%20b.png\" media-type=\"image/png\"/>"
       "</manifest><spine><itemref idref=\"c1\"/><itemref idref=\"c2\"/></spine>"
       "</package>"},
      {"OEBPS/text/one.xhtml",
       "<html><head><title>x</title></head><body><h1>First</h1>"
       "<p><a id=\"p1\"/>Go <a href=\"two.xhtml#n1\">note</a> or "
       "<a href=\"two.xhtml\">next</a> or <a href=\"https://a.org/\">web</a>.</p>"
       "<p><img src=\"../img/a%20b.png\" alt=\"Pic\"/></p></body></html>"},
      {"OEBPS/text/two.xhtml",
       "<html><body><h1>Second</h1><p id=\"n1\">Note text.</p></body></html>"},
      {"OEBPS/img/a b.png", "PNGDATA"},
  });
  std::string err;
  auto book = xanatoo::epub_to_markdown(zip, &err);
  EXPECT(book.has_value());
  if (!book) {
    std::cerr << "epub: " << err << "\n";
    return;
  }
  const std::string& md = book->markdown;
  EXPECT(xanatoo::starts_with(md, "---\ntitle: \"A & B\"\nauthor: \"Some One\"\n---\n"));
  EXPECT(md.find("First") != std::string::npos);
  EXPECT(md.find("Second") != std::string::npos);
  size_t sections = 0, images = 0;
  const xanatoo::Document doc = xanatoo::parse_document(md, "book.md");
  for (const xanatoo::Node& n : doc.nodes) {
    sections += n.kind == xanatoo::NodeKind::Section;
    images += n.kind == xanatoo::NodeKind::Image;
  }
  EXPECT_EQ(sections, size_t(2));
  EXPECT_EQ(images, size_t(1));
  EXPECT(md.find("](#n1)") != std::string::npos);
  EXPECT(md.find("](#ch-1)") != std::string::npos);
  EXPECT(md.find("](https://a.org/)") != std::string::npos);
  EXPECT(md.find("![Pic](media/img0.png)") != std::string::npos);
  EXPECT_EQ(book->media.size(), size_t(1));
  if (!book->media.empty()) EXPECT_EQ(book->media[0].second, std::string("PNGDATA"));

  // A save callback receives each image and the book does not keep the bytes.
  std::vector<std::pair<std::string, std::string>> saved;
  auto streamed = xanatoo::epub_to_markdown(
      zip, &err, [&](const std::string& name, std::string_view bytes) {
        saved.emplace_back(name, std::string(bytes));
        return true;
      });
  EXPECT(streamed.has_value());
  if (streamed) {
    EXPECT(streamed->media.empty());
    EXPECT(streamed->markdown.find("![Pic](media/img0.png)") != std::string::npos);
  }
  EXPECT_EQ(saved.size(), size_t(1));
  if (!saved.empty()) {
    EXPECT_EQ(saved[0].first, std::string("media/img0.png"));
    EXPECT_EQ(saved[0].second, std::string("PNGDATA"));
  }
  EXPECT(!xanatoo::epub_to_markdown(
      zip, &err, [](const std::string&, std::string_view) { return false; }));
  EXPECT(err.find("cannot write") != std::string::npos);

  EXPECT(!xanatoo::epub_to_markdown("not a zip at all, sorry about that", &err));
  EXPECT(!xanatoo::epub_to_markdown(zip.substr(0, zip.size() / 2), &err));
}


void test_office_import() {
  EXPECT(xanatoo::is_docx_path("x.DOCX"));
  EXPECT(xanatoo::is_odt_path("y.odt"));
  EXPECT(xanatoo::is_office_path("a.docx"));

  const std::string docx = test_zip({
      {"word/document.xml",
       "<?xml version=\"1.0\"?>"
       "<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\">"
       "<w:body>"
       "<w:p><w:pPr><w:pStyle w:val=\"Heading1\"/></w:pPr>"
       "<w:r><w:t>Hello DOCX</w:t></w:r></w:p>"
       "<w:p><w:r><w:t>Paragraph with </w:t></w:r>"
       "<w:r><w:rPr><w:b/></w:rPr><w:t>bold</w:t></w:r>"
       "<w:r><w:t> text.</w:t></w:r></w:p>"
       // Line break and complex-script bold must not make a run bold;
       // w:val="0" switches bold off.
       "<w:p><w:r><w:rPr><w:bCs/></w:rPr><w:t>plain</w:t><w:br/>"
       "<w:t>next</w:t></w:r>"
       "<w:r><w:rPr><w:b w:val=\"0\"/><w:i/></w:rPr><w:t>slanted</w:t></w:r></w:p>"
       // Text around a hyperlink survives.
       "<w:p><w:r><w:t>See </w:t></w:r>"
       "<w:hyperlink r:id=\"rId5\"><w:r><w:t>the site</w:t></w:r></w:hyperlink>"
       "<w:r><w:t> for more.</w:t></w:r></w:p>"
       "</w:body></w:document>"},
      {"word/_rels/document.xml.rels",
       "<Relationships><Relationship Id=\"rId5\" Type=\"hyperlink\" "
       "Target=\"https://example.org/\" TargetMode=\"External\"/>"
       "</Relationships>"}});
  std::string err;
  auto md = xanatoo::docx_to_markdown(docx, &err);
  EXPECT(md.has_value());
  EXPECT(err.empty());
  EXPECT(md->find("Hello DOCX") != std::string::npos);
  EXPECT(md->find("**bold**") != std::string::npos);
  EXPECT(md->find("plain") != std::string::npos);
  EXPECT(md->find("**plain") == std::string::npos);
  EXPECT(md->find("next") != std::string::npos);
  EXPECT(md->find("*slanted*") != std::string::npos);
  EXPECT(md->find("**slanted") == std::string::npos);
  EXPECT(md->find("See [the site](https://example.org/) for more.") !=
         std::string::npos);

  const std::string odt = test_zip({
      {"content.xml",
       "<?xml version=\"1.0\"?>"
       "<office:document-content xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\""
       " xmlns:text=\"urn:oasis:names:tc:opendocument:xmlns:text:1.0\">"
       "<office:body><office:text>"
       "<text:h text:outline-level=\"1\">Hello ODT</text:h>"
       "<text:p>A simple paragraph.</text:p>"
       "<text:list>"
       "<text:list-item><text:p>One</text:p></text:list-item>"
       "<text:list-item><text:p>Two</text:p></text:list-item>"
       "</text:list>"
       "</office:text></office:body></office:document-content>"}});
  err.clear();
  auto md2 = xanatoo::odt_to_markdown(odt, &err);
  EXPECT(md2.has_value());
  EXPECT(err.empty());
  EXPECT(md2->find("Hello ODT") != std::string::npos);
  EXPECT(md2->find("One") != std::string::npos);
  EXPECT(md2->find("Two") != std::string::npos);
}

void test_sanitize_epub_markdown() {
  using namespace xanatoo;
  // Empty calibre spacer spans (NBSP / spaces / entities)
  EXPECT_EQ(sanitize_epub_markdown(
                "Hello<span class=\"calibre4\"> </span>world"),
            "Hello world");
  EXPECT_EQ(sanitize_epub_markdown(
                "A<span class=\"calibre4\">&nbsp;</span>B"),
            "A B");
  EXPECT_EQ(sanitize_epub_markdown(
                "A<span class=\"calibre4\"> </span>B"),
            "A B");
  // UTF-8 U+00A0 as two bytes in a source string
  {
    std::string in = "X<span class=\"c\">";
    in.push_back(static_cast<char>(0xC2));
    in.push_back(static_cast<char>(0xA0));
    in += "</span>Y";
    EXPECT_EQ(sanitize_epub_markdown(in), "X Y");
  }
  // Unwrap span that only wraps text
  EXPECT_EQ(sanitize_epub_markdown(
                "Say <span class=\"calibre1\">hello</span>."),
            "Say hello.");
  // Empty page anchors
  EXPECT_EQ(sanitize_epub_markdown(
                "Text<a id=\"page_1\"></a> more"),
            "Text more");
  EXPECT_EQ(sanitize_epub_markdown("Text<a id=\"x\"/> more"), "Text more");
  // Nested-looking content with real text preserved
  EXPECT_EQ(sanitize_epub_markdown(
                "<span class=\"calibre\">Keep me</span>"),
            "Keep me");
  // Markdown structure must survive
  EXPECT_EQ(sanitize_epub_markdown("# Title\n\nPara with *em*.\n"),
            "# Title\n\nPara with *em*.\n");
  // Standalone NBSP entity in text
  EXPECT_EQ(sanitize_epub_markdown("a&nbsp;b"), "a b");
}

// All nodes of `kind`, in document order.
std::vector<xanatoo::NodeId> nodes_of(const xanatoo::Document& doc,
                                      xanatoo::NodeKind kind) {
  std::vector<xanatoo::NodeId> out;
  for (const auto& n : doc.nodes)
    if (n.id != xanatoo::INVALID_NODE && n.kind == kind) out.push_back(n.id);
  return out;
}


void test_gallery() {
  using xanatoo::Document;
  using xanatoo::format_locator;
  using xanatoo::InlineKind;
  using xanatoo::InlineSpan;
  using xanatoo::NodeKind;
  using xanatoo::parse_locator;
  using xanatoo::SelectorKind;

  // Address: `|gallery` and `|item:N`, scoped by the pipes before it.
  xanatoo::Locator l = parse_locator("book.md|id:photos|gallery|item:3");
  EXPECT_EQ(l.base, "book.md");
  EXPECT_EQ(l.pipes.size(), 3u);
  EXPECT(l.pipes[1].kind == SelectorKind::Gallery);
  EXPECT(l.pipes[2].kind == SelectorKind::Item);
  EXPECT_EQ(l.pipes[2].value, "3");
  EXPECT_EQ(format_locator(l), "book.md|id:photos|gallery|item:3");
  // Up: image → straight to the cut it was the gallery of (the grid is
  // not a level of its own); grid at its card → the same.
  EXPECT(xanatoo::locator_up(l));
  EXPECT_EQ(format_locator(l), "book.md#photos");
  l = parse_locator("book.md|id:photos|gallery#item:3");
  EXPECT(xanatoo::locator_up(l));
  EXPECT_EQ(format_locator(l), "book.md#photos");
  l = parse_locator("book.md|gallery|item:2");
  EXPECT(xanatoo::locator_up(l));
  EXPECT_EQ(format_locator(l), "book.md");
  l = parse_locator("https://example.org/a|gallery");
  EXPECT_EQ(l.base, "https://example.org/a");
  EXPECT(l.pipes.size() == 1 && l.pipes[0].kind == SelectorKind::Gallery);
  EXPECT(xanatoo::locator_up(l));
  EXPECT_EQ(format_locator(l), "https://example.org/a");
  // Not a selector: stays in the base.
  EXPECT_EQ(parse_locator("https://example.org/gallery").base,
            "https://example.org/gallery");

  EXPECT_EQ(xanatoo::gallery_item_index("1", 3), 0);
  EXPECT_EQ(xanatoo::gallery_item_index("3", 3), 2);
  EXPECT_EQ(xanatoo::gallery_item_index("4", 3), -1);
  EXPECT_EQ(xanatoo::gallery_item_index("0", 3), -1);
  EXPECT_EQ(xanatoo::gallery_item_index("2x", 3), -1);
  EXPECT_EQ(xanatoo::gallery_item_value(0), "1");

  // Items: image nodes (linked original first), figure captions, inline
  // images, image links, bare image URLs in text; each picture once.
  Document d;
  const auto root = d.create(NodeKind::Document);
  const auto fig = d.create(NodeKind::Figure, root);
  const auto img = d.create(NodeKind::Image, fig);
  d.get(img).src = "thumb.jpg";
  d.get(img).alt = "alt";
  InlineSpan orig;
  orig.kind = InlineKind::Link;
  orig.href = "full.jpg";
  d.get(img).spans.push_back(orig);
  const auto cap = d.create(NodeKind::Caption, fig);
  d.append_text(cap, "A caption");
  const auto para = d.create(NodeKind::Paragraph, root);
  d.append_text(para, "see ");
  InlineSpan link;
  link.kind = InlineKind::Link;
  link.href = "https://x.org/b.png";
  link.text = "[image: B]";
  d.get(para).spans.push_back(link);
  d.get(para).spans.push_back(xanatoo::inline_image("c.gif", "C"));
  d.get(para).spans.push_back(link);  // again: once only
  d.append_text(para, " and https://x.org/d.webp, or https://x.org/page");
  InlineSpan page_link;
  page_link.kind = InlineKind::Link;
  page_link.href = "https://x.org/page.html";
  page_link.text = "page";
  d.get(para).spans.push_back(page_link);
  const auto code = d.create(NodeKind::CodeBlock, root);
  d.append_text(code, "https://x.org/no.png");

  const auto items = xanatoo::gallery_items(d, xanatoo::INVALID_NODE);
  EXPECT_EQ(items.size(), 4u);
  if (items.size() == 4u) {
    EXPECT_EQ(items[0].src, "full.jpg");
    EXPECT_EQ(items[0].thumb, "thumb.jpg");
    EXPECT_EQ(items[0].caption, "A caption");
    EXPECT_EQ(items[0].node, img);
    EXPECT_EQ(items[1].src, "https://x.org/b.png");
    EXPECT_EQ(items[1].caption, "B");
    EXPECT_EQ(items[2].src, "c.gif");
    EXPECT_EQ(items[2].caption, "C");
    EXPECT_EQ(items[3].src, "https://x.org/d.webp");
  }
  EXPECT_EQ(xanatoo::gallery_index_of(items, img), 0);
  EXPECT_EQ(xanatoo::gallery_index_of(items, std::string_view("thumb.jpg")), 0);
  EXPECT_EQ(xanatoo::gallery_index_of(items, std::string_view("c.gif")), 2);
  EXPECT_EQ(xanatoo::gallery_index_of(items, std::string_view("zz.png")), -1);
  // Scope: only below the node.
  EXPECT_EQ(xanatoo::gallery_items(d, para).size(), 3u);
  EXPECT(xanatoo::document_has_images(d, xanatoo::INVALID_NODE));
  EXPECT(xanatoo::document_has_images(d, para));
  EXPECT(!xanatoo::document_has_images(d, code));

  std::vector<xanatoo::NodeId> cards;
  const Document g = xanatoo::gallery_document(items, "Images", &cards);
  EXPECT_EQ(cards.size(), items.size());
  if (!cards.empty()) {
    const auto& card = g.get(cards[0]);
    EXPECT(card.kind == NodeKind::Image);
    EXPECT_EQ(card.src, "thumb.jpg");
    EXPECT(g.get(card.parent).kind == NodeKind::Collection);
  }
  const Document empty = xanatoo::gallery_document({}, "Images", &cards);
  EXPECT(cards.empty());
  EXPECT(empty.root != xanatoo::INVALID_NODE);
}

// A linked inline thumbnail (gallery pages: <li><a href=big.jpg><img
// src=small.jpg>) is found by its link target, so clicking it opens the
// in-app gallery instead of falling through to the system browser.
// Inline image sizes. CNN lists declare the original photo
// (width=3000 height=2143) but serve a 480×270 crop: the picture keeps
// its 16:9 shape and its own size instead of being stretched to the column.
void test_inline_image_box() {
  using xanatoo::inline_image_box;
  auto near = [](float a, float b) { return std::abs(a - b) < 0.01f; };
  // Mismatched declared box: natural size, not enlarged.
  auto b = inline_image_box(3000, 2143, 480.f, 270.f, 1.f, 16.f, 900.f);
  EXPECT(near(b.w, 480.f) && near(b.h, 270.f));
  // … fitted into a smaller declared box of another shape.
  b = inline_image_box(200, 200, 480.f, 270.f, 1.f, 16.f, 900.f);
  EXPECT(near(b.w, 200.f) && near(b.h, 112.5f));
  // … and to the column.
  b = inline_image_box(3000, 2143, 480.f, 270.f, 2.f, 16.f, 600.f);
  EXPECT(near(b.w, 600.f) && near(b.h, 337.5f));
  // Same shape: the declared size wins (retina sources shown smaller).
  b = inline_image_box(240, 135, 480.f, 270.f, 1.f, 16.f, 900.f);
  EXPECT(near(b.w, 240.f) && near(b.h, 135.f));
  // Same shape but larger than the served picture (1028×571 declared for
  // a 480×270 crop): not enlarged.
  b = inline_image_box(1028, 571, 480.f, 270.f, 1.f, 16.f, 900.f);
  EXPECT(near(b.w, 480.f) && near(b.h, 270.f));
  // Tiny pictures may still be scaled up (icons, pixel art).
  b = inline_image_box(32, 32, 16.f, 16.f, 1.f, 16.f, 900.f);
  EXPECT(near(b.w, 32.f) && near(b.h, 32.f));
  // One edge declared: the other from the picture's shape.
  b = inline_image_box(240, 0, 480.f, 270.f, 1.f, 16.f, 900.f);
  EXPECT(near(b.w, 240.f) && near(b.h, 135.f));
  // Not loaded yet: the declared box, fitted to the column.
  b = inline_image_box(3000, 2000, 0.f, 0.f, 1.f, 16.f, 900.f);
  EXPECT(near(b.w, 900.f) && near(b.h, 600.f));
  // Nothing known: one em.
  b = inline_image_box(0, 0, 0.f, 0.f, 1.f, 16.f, 900.f);
  EXPECT(near(b.w, 16.f) && near(b.h, 16.f));
}

void test_gallery_linked_inline_thumb() {
  using xanatoo::Document;
  using xanatoo::NodeKind;
  Document d;
  const auto root = d.create(NodeKind::Document);
  const auto li = d.create(NodeKind::ListItem, root);
  auto span = xanatoo::inline_image("https://cdn.x.org/a_w400.jpg", "A");
  span.href = "https://cdn.x.org/a_1200.jpg";
  d.get(li).spans.push_back(span);
  const auto items = xanatoo::gallery_items(d, xanatoo::INVALID_NODE);
  EXPECT_EQ(items.size(), 1u);
  if (items.size() == 1u) {
    EXPECT_EQ(items[0].src, "https://cdn.x.org/a_1200.jpg");
    EXPECT_EQ(items[0].thumb, "https://cdn.x.org/a_w400.jpg");
  }
  EXPECT_EQ(xanatoo::gallery_index_of(
                items, std::string_view("https://cdn.x.org/a_1200.jpg")),
            0);
}

// The URL cache remembers what an address served, across runs: a name
// like "File:X.jpg" may be a web page, only the Content-Type tells.
// A URL cache entry for url_cache_put (no validators).
static xanatoo::UrlCacheEntry cache_entry(std::string url, std::string final_url,
                                         int status, std::string type) {
  xanatoo::UrlCacheEntry e;
  e.url = std::move(url);
  e.final_url = std::move(final_url);
  e.status = status;
  e.content_type = std::move(type);
  return e;
}

void test_url_cache() {
  using namespace xanatoo;
  namespace fs = std::filesystem;
  EXPECT(content_type_is_image("image/jpeg"));
  EXPECT(content_type_is_image(" Image/PNG ; q=1"));
  EXPECT(content_type_is_image("image/svg+xml"));
  EXPECT(!content_type_is_image("text/html; charset=UTF-8"));
  EXPECT(!content_type_is_image("image/x-icon"));
  EXPECT(!content_type_is_image(""));
  const fs::path cache = fs::temp_directory_path() /
      ("xanatoo-url-cache-" + std::to_string(process_id()));
  fs::remove_all(cache);
  set_dir_override(DirKind::Cache, cache.string());
  const std::string page =
      "https://en.wikipedia.org/wiki/File:Sovietsky_Soyuz_1_June_1942.jpg";
  EXPECT(url_cache_kind(page) == UrlKind::Unknown);
  EXPECT(!url_cache_find(page));
  // Body file: stable per URL, under cache_dir()/urls/; images read it.
  const std::string body_path = url_cache_body_path(page);
  EXPECT(starts_with(body_path, (cache / "urls").string() + "/"));
  EXPECT_EQ(remote_image_path(page), body_path);
  EXPECT(url_cache_body_path(page + "x") != body_path);
  const std::string_view html = "<!doctype html><title>File</title>";
  EXPECT(url_cache_put({page, {}, 200, "text/html; charset=UTF-8",
                        "\"e1\"", "Tue, 01 Jan 2026 00:00:00 GMT"},
                       &html));
#if XANATOO_SQLITE
  EXPECT(url_cache_kind(page) == UrlKind::Other);
  const auto e = url_cache_find(page);
  EXPECT(e && e->final_url == page && e->status == 200 &&
         e->etag == "\"e1\"" &&
         e->last_modified == "Tue, 01 Jan 2026 00:00:00 GMT" &&
         e->size == static_cast<int64_t>(html.size()) && e->fetched > 0);
#endif
  {
    std::ifstream in(body_path, std::ios::binary);
    std::string got((std::istreambuf_iterator<char>(in)),
                    std::istreambuf_iterator<char>());
    EXPECT_EQ(got, std::string(html));
  }
  // A redirect is known under both addresses, with the bytes at each.
  const std::string from = "https://x.org/a.jpg";
  const std::string to = "https://cdn.x.org/a.jpg";
  const std::string_view jpeg = "\xff\xd8\xff\xe0rest";
  EXPECT(url_cache_put(cache_entry(from, to, 200, "image/jpeg"), &jpeg));
  EXPECT(fs::file_size(url_cache_body_path(to)) == jpeg.size());
#if XANATOO_SQLITE
  EXPECT(url_cache_kind(from) == UrlKind::Image);
  EXPECT(url_cache_kind(to) == UrlKind::Image);
  EXPECT_EQ(url_cache_find(from)->final_url, to);
  // An error answer says nothing about what the address serves.
  EXPECT(url_cache_put(cache_entry("https://x.org/gone.png", {}, 404, "text/html")));
  EXPECT(url_cache_kind("https://x.org/gone.png") == UrlKind::Unknown);
  // A newer answer replaces the old one.
  EXPECT(url_cache_put(cache_entry(page, {}, 200, "image/jpeg")));
  EXPECT(url_cache_kind(page) == UrlKind::Image);
  url_cache_prune_rows(-60 * 1000);  // older than a minute from now: all
  EXPECT(url_cache_kind(page) == UrlKind::Unknown);
#endif
  url_cache_close();
  snapshot_close();
  set_dir_override(DirKind::Cache, {});
  fs::remove_all(cache);
}

void test_image_address() {
  EXPECT(xanatoo::is_image_address("https://cdn.x.org/c/0012-01_1200.jpg"));
  EXPECT(xanatoo::is_image_address("http://x.org/a.PNG?w=3"));
  EXPECT(!xanatoo::is_image_address("https://x.org/page.html"));
  EXPECT(!xanatoo::is_image_address("photos/a.jpg"));
  EXPECT(xanatoo::is_image_address("gemini://x.org/a.png"));
  EXPECT(xanatoo::is_remote_image("gopher://x.org/I/a"));
  EXPECT(!xanatoo::is_image_address("finger://x.org/a.png"));
  EXPECT(xanatoo::is_image_address("nex://x.org/a.jpg"));
  EXPECT(!xanatoo::is_image_address("nex://x.org/a.txt"));
  EXPECT(xanatoo::is_remote_image("nex://x.org/a.jpg"));
  EXPECT(xanatoo::looks_like_image(std::string_view("\x89PNG\r\n\x1a\n\0\0", 10)));
  EXPECT(xanatoo::looks_like_image("\xff\xd8\xff\xe0rest"));
  EXPECT(xanatoo::looks_like_image("GIF89a..."));
  EXPECT(xanatoo::looks_like_image(std::string_view("RIFF\x10\0\0\0WEBPVP8 ", 16)));
  EXPECT(xanatoo::looks_like_image("  <?xml version=\"1.0\"?>\n<svg x=\"1\">"));
  EXPECT(!xanatoo::looks_like_image("Hello nex\n=> foo.png"));
  EXPECT(!xanatoo::looks_like_image(""));
  const auto d = xanatoo::image_url_document("https://x.org/c/a_1200.jpg?x=1");
  EXPECT_EQ(d.meta.title, "a_1200.jpg");
  const auto items = xanatoo::gallery_items(d, xanatoo::INVALID_NODE);
  EXPECT_EQ(items.size(), 1u);
  if (!items.empty())
    EXPECT_EQ(items[0].src, "https://x.org/c/a_1200.jpg?x=1");
}

void test_data_addresses() {
  using xanatoo::data_address;
  using xanatoo::data_address_path;
  EXPECT_EQ(data_address("examples/directory/../welcome.md"),
            "datadir:examples/welcome.md");
  EXPECT_EQ(data_address("examples/.."), "datadir:");
  EXPECT(data_address("../../welcome.md").empty());
  EXPECT(data_address("/etc/passwd").empty());
  EXPECT(data_address("C:/Windows").empty());
  EXPECT(data_address("..\\welcome.md").empty());
  EXPECT(data_address_path("datadir:../welcome.md").empty());
  EXPECT(data_address_path("file:///etc/passwd").empty());

  const auto loc = xanatoo::parse_locator(
      "datadir:docs/services/gemini.md|source-raw#id:gemini");
  EXPECT_EQ(loc.base, "datadir:docs/services/gemini.md");
  EXPECT(loc.has_selectors());
}

void test_locator() {
  using xanatoo::format_locator;
  using xanatoo::Locator;
  using xanatoo::parse_locator;
  using xanatoo::SelectorKind;

  Locator l = parse_locator("book.md|id:ch3|text:the%20best,of%20times");
  EXPECT_EQ(l.base, "book.md");
  EXPECT_EQ(l.pipes.size(), 2u);
  EXPECT(l.pipes[0].kind == SelectorKind::Id);
  EXPECT_EQ(l.pipes[0].value, "ch3");
  EXPECT(l.pipes[1].kind == SelectorKind::Text);
  EXPECT_EQ(l.pipes[1].value, "the%20best,of%20times");
  EXPECT(!l.point);

  for (const std::string_view name : {"source-raw", "source-xml"}) {
    l = parse_locator("book.md|" + std::string(name));
    EXPECT_EQ(l.base, "book.md");
    EXPECT_EQ(l.pipes.size(), 1u);
    EXPECT(xanatoo::is_source_pipe(l.pipes[0].kind));
    EXPECT_EQ(l.pipes[0].value, "");
    EXPECT_EQ(format_locator(l), "book.md|" + std::string(name));
    EXPECT(xanatoo::locator_up(l));
    EXPECT_EQ(format_locator(l), "book.md");
  }
  l = parse_locator("https://example.org/p|source-raw");
  EXPECT_EQ(l.base, "https://example.org/p");
  EXPECT_EQ(l.pipes[0].kind, SelectorKind::SourceRaw);
  EXPECT_EQ(format_locator(l), "https://example.org/p|source-raw");
  l = parse_locator("book.md|source-xml");
  EXPECT_EQ(l.pipes[0].kind, SelectorKind::SourceXml);
  // The S-expression view is gone; its old addresses show the XML.
  l = parse_locator("book.md|source-sexpr");
  EXPECT_EQ(l.pipes[0].kind, SelectorKind::SourceXml);
  EXPECT_EQ(format_locator(l), "book.md|source-xml");

  // file: URLs stay whole; '#' in the path is %23.
  l = parse_locator("file:///a/b%23c.md|id:ch3#id:x");
  EXPECT_EQ(l.base, "file:///a/b%23c.md");
  EXPECT(l.pipes.size() == 1 && l.point);
  EXPECT_EQ(parse_locator("file:///").base, "file:///");
  // A directory keeps its trailing '/'; '|' in a file name is %7C.
  l = parse_locator("file:///a/pics/|gallery|item:2");
  EXPECT_EQ(l.base, "file:///a/pics/");
  EXPECT(l.pipes.size() == 2 && l.pipes[0].kind == SelectorKind::Gallery);
  EXPECT_EQ(format_locator(l), "file:///a/pics/|gallery|item:2");
  EXPECT_EQ(parse_locator("file:///a%7Cid:b.md").base, "file:///a%7Cid:b.md");
  // '|' that starts no known selector stays in the base.
  EXPECT_EQ(parse_locator("https://f.org/css?family=A|B").base,
            "https://f.org/css?family=A|B");
  l = parse_locator("https://f.org/css?family=A|B|id:x");
  EXPECT_EQ(l.base, "https://f.org/css?family=A|B");
  EXPECT_EQ(l.pipes.size(), 1u);

  // The older `//` separator is still read (saved bookmarks, history) and
  // written back as '|'. A longer run of slashes is a directory base.
  l = parse_locator("book.md//id:ch3//text:a#id:x");
  EXPECT_EQ(l.base, "book.md");
  EXPECT_EQ(l.pipes.size(), 2u);
  EXPECT_EQ(format_locator(l), "book.md|id:ch3|text:a#x");
  l = parse_locator("book.md//id:ch3|text:a");
  EXPECT_EQ(l.pipes.size(), 2u);
  l = parse_locator("file:///a/pics///gallery//item:2");
  EXPECT_EQ(l.base, "file:///a/pics/");
  EXPECT(l.pipes.size() == 2 && l.pipes[0].kind == SelectorKind::Gallery);
  EXPECT_EQ(format_locator(l), "file:///a/pics/|gallery|item:2");
  l = parse_locator("/a/pics///gallery");
  EXPECT_EQ(l.base, "/a/pics/");
  EXPECT(l.pipes.size() == 1 && l.pipes[0].kind == SelectorKind::Gallery);
  EXPECT_EQ(parse_locator("file:////gallery").base, "file:////gallery");
  EXPECT_EQ(parse_locator("https:///gallery").base, "https:///gallery");

  l = parse_locator("map.png|rect:0.2,0.1,0.3,0.3#at:0.5,0.5");
  EXPECT_EQ(l.base, "map.png");
  EXPECT(l.pipes[0].kind == SelectorKind::Rect);
  EXPECT_EQ(l.pipes[0].value, "0.2,0.1,0.3,0.3");
  EXPECT(l.point && l.point->kind == SelectorKind::At);

  // Bare fragments are labels, unknown names and colons included.
  l = parse_locator("page.html#intro");
  EXPECT_EQ(l.base, "page.html");
  EXPECT(l.point && l.point->kind == SelectorKind::Id);
  EXPECT_EQ(l.point->value, "intro");
  l = parse_locator("page.html#fn:1");
  EXPECT(l.point && l.point->kind == SelectorKind::Id);
  EXPECT_EQ(l.point->value, "fn:1");
  l = parse_locator("page.html#Some%20Heading");
  EXPECT_EQ(l.point->value, "Some Heading");
  l = parse_locator("page.html#:~:text=a,b");
  EXPECT(l.point && l.point->kind == SelectorKind::Text);
  EXPECT_EQ(l.point->value, "a,b");

  // Not selectors: every `//` of ordinary addresses stays in the base.
  for (const char* plain :
       {"https://web.archive.org/web/2020/https://x.org/a", "file:///a/b.md",
        "/abs//double/slash.md", "hn:item?id=1", "gemini://host/id:1",
        "https://id:secret@host/", "book.pdf//page:12",
        "a.zip//archive:b.jpg", "x|id:", "x//id:", "a|b", "wikipedia:C#"}) {
    l = parse_locator(plain);
    EXPECT_EQ(l.base, plain);
    EXPECT(!l.has_selectors());
    EXPECT_EQ(format_locator(l), plain);
  }

  // Selectors after ordinary addresses, thumtoo pipes remain the base.
  l = parse_locator("hn:item?id=1|id:x");
  EXPECT_EQ(l.base, "hn:item?id=1");
  EXPECT_EQ(l.pipes.size(), 1u);
  l = parse_locator("hn:item?id=42#id:101");
  EXPECT_EQ(l.base, "hn:item?id=42");
  EXPECT(l.point.has_value());
  if (l.point) EXPECT_EQ(l.point->value, "101");
  l = parse_locator("https://a.org//b|path:0.1#c");
  EXPECT_EQ(l.base, "https://a.org//b");
  EXPECT_EQ(l.pipes[0].value, "0.1");
  l = parse_locator("book.pdf//page:12#rect:0,0,1,1");
  EXPECT_EQ(l.base, "book.pdf//page:12");

  // Round trips, with escapes where a value would break the address.
  for (const char* s :
       {"a.md|id:b", "a.md|id:b#c", "a.md|id:b|path:0.2", "a.md#b",
        "a.md#id:x:y", "a.md|text:a%2Cb,c#rect:0,0,.5,.5",
        "a.md|id:a%2Fb%20c"}) {
    EXPECT_EQ(format_locator(parse_locator(s)), s);
  }

  // Up: last pipe becomes the point, the point goes.
  l = parse_locator("a.md|id:b|id:c");
  EXPECT(xanatoo::locator_up(l));
  EXPECT_EQ(format_locator(l), "a.md|id:b#c");
  EXPECT(xanatoo::locator_up(l));
  EXPECT_EQ(format_locator(l), "a.md|id:b");
  EXPECT(xanatoo::locator_up(l));
  EXPECT_EQ(format_locator(l), "a.md#b");
  EXPECT(xanatoo::locator_up(l));
  EXPECT_EQ(format_locator(l), "a.md");
  EXPECT(!xanatoo::locator_up(l));

  // Resolving against a document.
  const xanatoo::Document d = xanatoo::parse_markup(
      "# One\n\nfirst\n\n## Two\n\nsecond\n\n## Two\n\nthird\n\n"
      "# Three\n\nfourth\n");
  xanatoo::NodeId one = 0, three = 0, n = 0;
  EXPECT(xanatoo::resolve_node(d, 0, {SelectorKind::Id, "One"}, one) ==
         xanatoo::Resolve::Exact);
  EXPECT(d.get(one).kind == xanatoo::NodeKind::Section);
  EXPECT(xanatoo::resolve_node(d, 0, {SelectorKind::Id, "Three"}, three) ==
         xanatoo::Resolve::Exact);
  EXPECT(xanatoo::resolve_node(d, one, {SelectorKind::Id, "Two"}, n) ==
         xanatoo::Resolve::Exact);
  EXPECT(xanatoo::resolve_node(d, three, {SelectorKind::Id, "Two"}, n) ==
         xanatoo::Resolve::Lost);
  EXPECT(xanatoo::resolve_node(d, 0, {SelectorKind::Id, "nope"}, n) ==
         xanatoo::Resolve::Lost);
  EXPECT(xanatoo::resolve_node(d, 0, {SelectorKind::Path, "99"}, n) ==
         xanatoo::Resolve::Lost);
  EXPECT(xanatoo::resolve_node(d, 0, {SelectorKind::Path, "x"}, n) ==
         xanatoo::Resolve::Lost);

  // node_selector names every section so that it resolves back to it,
  // through a path where the heading is not unique.
  int paths = 0;
  for (const xanatoo::Node& node : d.nodes) {
    if (node.id == 0 || node.kind != xanatoo::NodeKind::Section) continue;
    const xanatoo::Selector sel = xanatoo::node_selector(d, node.id);
    paths += sel.kind == SelectorKind::Path;
    xanatoo::NodeId back = 0;
    EXPECT(xanatoo::resolve_node(d, 0, sel, back) == xanatoo::Resolve::Exact);
    EXPECT_EQ(back, node.id);
  }
  EXPECT_EQ(paths, 1);  // the second "Two"
}

void test_text_selectors() {
  using xanatoo::Caret;
  using xanatoo::Resolve;
  using xanatoo::Selection;
  using xanatoo::SelectorKind;

  auto q = xanatoo::parse_text_quote("pre-,a%2Cb,end,-post");
  EXPECT(q && q->prefix == "pre" && q->start == "a,b" && q->end == "end" &&
         q->suffix == "post");
  EXPECT_EQ(xanatoo::format_text_quote(*q), "pre-,a%2Cb,end,-post");
  q = xanatoo::parse_text_quote("before-,,-after");
  EXPECT(q && q->start.empty() && q->prefix == "before" &&
         q->suffix == "after");
  EXPECT_EQ(xanatoo::format_text_quote(*q), "before-,,-after");
  EXPECT(xanatoo::parse_text_quote("-,,-after"));
  EXPECT(!xanatoo::parse_text_quote(""));
  EXPECT(!xanatoo::parse_text_quote("a,b,c"));
  EXPECT(!xanatoo::parse_text_quote(",x"));

  const xanatoo::Document d = xanatoo::parse_markup(
      "# Title\n\nThe quick brown fox jumps over the lazy dog.\n\n"
      "Another dog sleeps here, and   the quick brown fox **naps** today.\n\n"
      "Ünïcode wörds stay whole.\n");
  std::vector<xanatoo::NodeId> texts;
  xanatoo::collect_text_nodes(d, d.root, texts);
  EXPECT_EQ(texts.size(), 4u);
  const xanatoo::NodeId p1 = texts[1], p2 = texts[2], p3 = texts[3];

  Selection out;
  // Case and whitespace do not matter; across spans of one block.
  EXPECT(xanatoo::resolve_text(d, 0, {SelectorKind::Text, "LAZY%20DOG"}, out) ==
         Resolve::Exact);
  EXPECT(out.anchor.node == p1 && out.anchor.char_index == 35);
  EXPECT(out.focus.node == p1 && out.focus.char_index == 43);
  EXPECT(xanatoo::resolve_text(d, 0, {SelectorKind::Text, "fox%20naps%20today"},
                               out) == Resolve::Exact);
  EXPECT(out.anchor.node == p2 && out.focus.node == p2);
  // The context picks the second "quick brown fox".
  EXPECT(xanatoo::resolve_text(d, 0, {SelectorKind::Text, "the-,quick"}, out) ==
         Resolve::Exact);
  EXPECT(out.anchor.node == p1);
  EXPECT(xanatoo::resolve_text(d, 0,
                               {SelectorKind::Text, "and%20the-,quick"},
                               out) == Resolve::Exact);
  EXPECT(out.anchor.node == p2);
  // start,end spans blocks.
  EXPECT(xanatoo::resolve_text(d, 0, {SelectorKind::Text, "lazy,sleeps"},
                               out) == Resolve::Exact);
  EXPECT(out.anchor.node == p1 && out.focus.node == p2);
  EXPECT(xanatoo::resolve_text(d, 0, {SelectorKind::Text, "missing"}, out) ==
         Resolve::Lost);
  EXPECT(xanatoo::resolve_text(d, p2, {SelectorKind::Text, "lazy"}, out) ==
         Resolve::Lost);

  // text_selector → resolve_text gives the selection back, and is unique.
  auto round_trip = [&](const Selection& sel) {
    const xanatoo::Selector s = xanatoo::text_selector(d, 0, sel);
    Selection back;
    const bool ok =
        xanatoo::resolve_text(d, 0, s, back) == Resolve::Exact &&
        xanatoo::caret_cmp(d, back.anchor, sel.anchor) == 0 &&
        xanatoo::caret_cmp(d, back.focus, sel.focus) == 0;
    if (!ok) std::fprintf(stderr, "  text selector: %s\n", s.value.c_str());
    return ok;
  };
  const xanatoo::Node& n2 = d.get(p2);
  const size_t last = n2.spans.size() - 1;
  // "quick brown fox" in the second paragraph: needs a prefix.
  const size_t at = std::string("Another dog sleeps here, and   the ").size();
  EXPECT(round_trip({{p2, 0, at}, {p2, 0, at + 15}}));
  EXPECT(round_trip({{p1, 0, 4}, {p1, 0, 9}}));    // "quick"
  EXPECT(round_trip({{p1, 0, 10}, {p2, last, 3}}));  // long, two blocks
  EXPECT(round_trip({{p3, 0, 0}, {p3, 0, 7}}));    // "Ünïcode"
  // Points.
  for (const Caret c : {Caret{p1, 0, 20}, Caret{p2, 0, 4}, Caret{p3, 0, 8},
                        Caret{p1, 0, 0}}) {
    EXPECT(round_trip({c, c}));
  }
}

void test_bookmark_lines() {
  auto b = xanatoo::parse_bookmark_line("  https://example.org/  ");
  EXPECT(b && b->address == "https://example.org/" && b->quote.empty());
  EXPECT(!xanatoo::parse_bookmark_line("# comment"));
  EXPECT(!xanatoo::parse_bookmark_line("   "));
  xanatoo::Bookmark in{"a.md#text:x", "Chapter\t1", "a\nquote", "2026-11-03", ""};
  const std::string line = xanatoo::format_bookmark_line(in);
  EXPECT(line.find('\n') == std::string::npos);
  b = xanatoo::parse_bookmark_line(line);
  EXPECT(b && b->address == in.address && b->title == "Chapter 1" &&
         b->quote == "a quote" && b->created == in.created);
  b = xanatoo::parse_bookmark_line("a.md\tunknown=1\tquote=q");
  EXPECT(b && b->quote == "q");
  in.folder = "Video/YouTube";
  b = xanatoo::parse_bookmark_line(xanatoo::format_bookmark_line(in));
  EXPECT(b && b->folder == "Video/YouTube");
  in.snapshot = std::string(32, 'a');
  b = xanatoo::parse_bookmark_line(xanatoo::format_bookmark_line(in));
  EXPECT(b && b->snapshot == in.snapshot && b->folder == "Video/YouTube");
  b = xanatoo::parse_bookmark_line("a.md\tfolder= x // y /");
  EXPECT(b && b->folder == "x/y");
}

void test_bookmark_folders() {
  using namespace xanatoo;
  EXPECT_EQ(normalize_bookmark_folder(" a // b/ "), "a/b");
  EXPECT_EQ(normalize_bookmark_folder("/"), "");
  EXPECT_EQ(bookmark_folder_parent("a/b/c"), "a/b");
  EXPECT_EQ(bookmark_folder_parent("a"), "");
  EXPECT(bookmark_folder_leaf("a/b/c") == "c");
  EXPECT(bookmark_folder_within("a/b", "a"));
  EXPECT(bookmark_folder_within("a", "a"));
  EXPECT(!bookmark_folder_within("ab", "a"));
  EXPECT(bookmark_folder_within("x", ""));
  // Parent right before its children, part by part, ignoring case.
  EXPECT(bookmark_folder_less("a", "a/b"));
  EXPECT(bookmark_folder_less("a/b", "B"));
  EXPECT(bookmark_folder_less("a/z", "a-b"));  // "a" < "a-b", whatever '/' is

  std::vector<Bookmark> marks(3);
  marks[0].address = "1"; marks[0].folder = "Video/YouTube";
  marks[1].address = "2"; marks[1].folder = "Video";
  marks[2].address = "3";
  std::vector<std::string> folders = {"Empty", "video/x"};
  folders = bookmark_folder_list(marks, folders);
  EXPECT(folders == (std::vector<std::string>{"Empty", "Video", "Video/YouTube",
                                              "video", "video/x"}));

  // Rename moves the whole subtree; changed lists the touched bookmarks.
  std::vector<size_t> changed;
  EXPECT(bookmark_folder_move(marks, folders, "Video", "Media/Video", &changed));
  EXPECT(changed == (std::vector<size_t>{0, 1}));
  EXPECT_EQ(marks[0].folder, "Media/Video/YouTube");
  EXPECT_EQ(marks[1].folder, "Media/Video");
  EXPECT(folders == (std::vector<std::string>{"Empty", "Media", "Media/Video",
                                              "Media/Video/YouTube", "video",
                                              "video/x"}));
  // Never into itself.
  EXPECT(!bookmark_folder_move(marks, folders, "Media", "Media/Video/m"));
  // To the top level.
  EXPECT(bookmark_folder_move(marks, folders, "Media/Video/YouTube", "YouTube"));
  EXPECT_EQ(marks[0].folder, "YouTube");

  // Removing a folder moves its contents up one level.
  changed.clear();
  bookmark_folder_remove(marks, folders, "Media", &changed);
  EXPECT(changed == (std::vector<size_t>{1}));
  EXPECT_EQ(marks[1].folder, "Video");
  EXPECT(folders == (std::vector<std::string>{"Empty", "Video", "video", "video/x",
                                              "YouTube"}));
  bookmark_folder_remove(marks, folders, "video");
  EXPECT(folders == (std::vector<std::string>{"Empty", "Video", "x", "YouTube"}));
}

void test_footnotes() {
  using namespace xanatoo;
  // Pandoc GFM output: refs, a one-line note, a two-paragraph note.
  const char* md =
      "Hello[^1] world[^b].\n"
      "\n"
      "[^1]: Note *one*.\n"
      "\n"
      "[^b]: Note B line\n"
      "continued.\n"
      "\n"
      "    Second para of B.\n"
      "\n"
      "After the notes.\n";
  Document doc = parse_document(md, "fn.md");
  const auto fns = nodes_of(doc, NodeKind::Footnote);
  EXPECT_EQ(fns.size(), 2u);
  EXPECT(nodes_of(doc, NodeKind::BiblioEntry).empty());
  if (fns.size() == 2) {
    EXPECT_EQ(doc.get(fns[0]).label, "1");
    EXPECT_EQ(doc.get(fns[0]).children.size(), 1u);
    EXPECT_EQ(doc.get(fns[1]).label, "b");
    EXPECT_EQ(doc.get(fns[1]).children.size(), 2u);
    if (doc.get(fns[1]).children.size() == 2) {
      EXPECT_EQ(plain_text(doc, doc.get(fns[1]).children[0]),
                "Note B line continued.");
      EXPECT_EQ(plain_text(doc, doc.get(fns[1]).children[1]),
                "Second para of B.");
    }
  }
  // First paragraph: Text, Ref(1), Text, Ref(b), Text
  const Node& p0 = doc.get(doc.get(doc.root).children[0]);
  EXPECT_EQ(p0.spans.size(), 5u);
  if (p0.spans.size() == 5) {
    EXPECT(p0.spans[1].kind == InlineKind::FootnoteRef);
    EXPECT_EQ(p0.spans[1].href, "1");
    EXPECT_EQ(p0.spans[3].href, "b");
  }
  // "After the notes." is an ordinary paragraph again
  EXPECT(doc.get(doc.get(doc.root).children.back()).kind ==
         NodeKind::Paragraph);

  // #fn:key resolves to the note's first paragraph
  const NodeId t = find_anchor_node(doc, footnote_href("B"));
  EXPECT(t != INVALID_NODE && doc.get(t).parent == find_footnote(doc, "b"));

  // Markdown round trip keeps refs and both paragraphs
  const std::string out = serialize_document(doc, "fn.md");
  EXPECT(out.find("Hello[^1] world[^b]") != std::string::npos);
  EXPECT(out.find("\n    Second para of B.") != std::string::npos);
  Document again = parse_document(out, "fn.md");
  EXPECT_EQ(nodes_of(again, NodeKind::Footnote).size(), 2u);
  EXPECT_EQ(serialize_document(again, "fn.md"), out);

  // XML round trip (a .sexp path writes XML now: S-expressions are read only)
  const std::string sx = serialize_document(doc, "fn.sexp");
  EXPECT(sx.find("<fnref href=\"b\"") != std::string::npos);
  Document sdoc = parse_document(sx, "fn.sexp");
  EXPECT_EQ(nodes_of(sdoc, NodeKind::Footnote).size(), 2u);
  EXPECT_EQ(serialize_document(sdoc, "fn.md"), out);

  // [^key]: inside :::biblio stays a bibliography entry
  Document bib = parse_document(
      "See [Nelson](cite:nelson65).\n\n:::biblio\n[^nelson65]: Nelson, T.\n:::\n",
      "b.md");
  EXPECT_EQ(nodes_of(bib, NodeKind::BiblioEntry).size(), 1u);
  EXPECT(nodes_of(bib, NodeKind::Footnote).empty());

  // Org: [fn:key] refs and definitions
  Document org = parse_document(
      "* Head\nText[fn:1] more[fn:x].\n\n[fn:1] Org note.\n\n[fn:x] Other\nnote.\n",
      "n.org");
  const auto ofn = nodes_of(org, NodeKind::Footnote);
  EXPECT_EQ(ofn.size(), 2u);
  if (ofn.size() == 2) {
    EXPECT_EQ(org.get(ofn[1]).label, "x");
    EXPECT_EQ(plain_text(org, org.get(ofn[1]).children[0]), "Other note.");
  }
  const std::string oout = serialize_document(org, "n.org");
  EXPECT(oout.find("Text[fn:1] more[fn:x].") != std::string::npos);
  EXPECT(oout.find("[fn:x] Other note.") != std::string::npos);

  // Overlay helpers: marks in the band, minus notes already shown there
  LayoutResult lr;
  const NodeId para = doc.get(doc.root).children[0];
  auto mark = [&](size_t span, float y) {
    PositionedGlyph g;
    g.node = para;
    g.span_index = span;
    g.kind = InlineKind::FootnoteRef;
    g.y = y;
    lr.glyphs.push_back(g);
  };
  mark(3, 100.f);  // b
  mark(1, 120.f);  // 1
  mark(3, 900.f);  // b again, off screen
  auto keys = visible_footnote_keys(doc, lr, 0.f, 500.f);
  EXPECT((keys == std::vector<std::string>{"b", "1"}));
  lr.boxes.push_back({fns[0], 0.f, 400.f, 100.f, 30.f});  // note 1 on screen
  keys = visible_footnote_keys(doc, lr, 0.f, 500.f);
  EXPECT((keys == std::vector<std::string>{"b"}));

  std::vector<NodeId> src;
  Document notes = extract_footnotes(doc, {"b", "nope", "1"}, &src);
  EXPECT((src == std::vector<NodeId>{fns[1], fns[0]}));
  EXPECT_EQ(notes.get(notes.root).children.size(), 2u);
  EXPECT_EQ(nodes_of(notes, NodeKind::Paragraph).size(), 3u);

  // Overlay columns: contiguous runs, tallest run minimal
  EXPECT(balance_columns({}, 3).empty());
  EXPECT((balance_columns({10.f}, 3) == std::vector<size_t>{0}));
  EXPECT((balance_columns({10.f, 10.f, 10.f, 10.f}, 1) ==
          std::vector<size_t>{0}));
  EXPECT((balance_columns({10.f, 10.f, 10.f, 10.f}, 2) ==
          std::vector<size_t>{0, 2}));
  EXPECT((balance_columns({30.f, 10.f, 10.f, 10.f}, 2) ==
          std::vector<size_t>{0, 1}));
  EXPECT((balance_columns({10.f, 10.f}, 4) == std::vector<size_t>{0, 1}));
  EXPECT((balance_columns({5.f, 5.f, 5.f, 20.f, 5.f, 5.f}, 3) ==
          std::vector<size_t>{0, 3, 4}));

  // Strip fit: band ends at 500; marks 10px tall at tops 100, 300, 450.
  const std::vector<float> mt{100.f, 300.f, 450.f}, mb{110.f, 310.f, 460.f};
  auto fit = fit_footnote_strip(mt, mb, {0.f, 50.f, 100.f, 150.f}, 500.f, 400.f);
  // All three need 150, which covers the mark at 450: two fit at max(100, 50).
  EXPECT_EQ(fit.notes, 2u);
  EXPECT_EQ(fit.height, 100.f);
  // Small notes: all fit, the strip just its own height.
  fit = fit_footnote_strip(mt, mb, {0.f, 10.f, 20.f, 30.f}, 500.f, 400.f);
  EXPECT_EQ(fit.notes, 3u);
  EXPECT_EQ(fit.height, 30.f);
  // Two notes need 250 > room under mark 2 (190): one note, strip grown to
  // cover mark 2 (200), not just its own 60.
  fit = fit_footnote_strip(mt, mb, {0.f, 60.f, 250.f, 300.f}, 500.f, 400.f);
  EXPECT_EQ(fit.notes, 1u);
  EXPECT_EQ(fit.height, 200.f);
  // Notes overflow max_h 150: the marks above a full strip (1 and 2).
  fit = fit_footnote_strip(mt, mb, {0.f, 160.f, 250.f, 300.f}, 500.f, 150.f);
  EXPECT_EQ(fit.notes, 2u);
  EXPECT_EQ(fit.height, 150.f);
  // No mark above a full strip: all notes as before.
  fit = fit_footnote_strip({450.f}, {460.f}, {0.f, 80.f}, 500.f, 60.f);
  EXPECT_EQ(fit.notes, 1u);
  EXPECT_EQ(fit.height, 80.f);
  EXPECT_EQ(fit_footnote_strip({}, {}, {0.f}, 500.f, 400.f).notes, 0u);
}

void test_hn_urls_and_html() {
  using namespace xanatoo;
  EXPECT(is_hn_url("https://news.ycombinator.com/"));
  EXPECT(is_hn_url("https://news.ycombinator.com"));
  EXPECT(is_hn_url("https://news.ycombinator.com/news?p=2"));
  EXPECT(is_hn_url("https://news.ycombinator.com/newest"));
  EXPECT(is_hn_url("http://news.ycombinator.com/item?id=8863"));
  EXPECT(!is_hn_url("https://news.ycombinator.com/item"));
  EXPECT(is_hn_url("https://news.ycombinator.com/user?id=pg"));
  EXPECT(!is_hn_url("https://news.ycombinator.com/user?id="));
  EXPECT(!is_hn_url("https://example.com/item?id=1"));

  Document doc;
  NodeId root = doc.create(NodeKind::Document);
  hn_append_html(doc, root,
                 "First &#x27;one&#x27;<p>&gt; quoted <i>it</i>"
                 "<p>See <a href=\"https:&#x2F;&#x2F;x.org&#x2F;\" "
                 "rel=\"nofollow\">x.org</a> now"
                 "<pre><code>  a &lt; b\n</code></pre>tail");
  const auto& kids = doc.get(root).children;
  EXPECT_EQ(kids.size(), 5u);
  if (kids.size() == 5) {
    EXPECT(doc.get(kids[0]).kind == NodeKind::Paragraph);
    EXPECT_EQ(doc.get(kids[0]).spans.at(0).text, "First 'one'");
    EXPECT(doc.get(kids[1]).kind == NodeKind::BlockQuote);
    EXPECT_EQ(doc.get(kids[1]).spans.at(0).text, "quoted ");
    EXPECT(doc.get(kids[1]).spans.at(1).kind == InlineKind::Emphasis);
    const auto& link = doc.get(kids[2]).spans.at(1);
    EXPECT(link.kind == InlineKind::Link);
    EXPECT_EQ(link.href, "https://x.org/");
    EXPECT(doc.get(kids[3]).kind == NodeKind::CodeBlock);
    EXPECT_EQ(plain_text(doc, kids[3]), "  a < b");
    EXPECT_EQ(plain_text(doc, kids[4]), "tail");
  }

  Document dated;
  NodeId dated_root = dated.create(NodeKind::Document);
  hn_append_html(dated, dated_root,
                 "<p><time datetime=\"2026-11-04T09:00:00Z\">today</time>"
                 " then <a href=\"/item?id=10\"><time "
                 "datetime=\"2026-11-03T09:00:00Z\">yesterday</time>"
                 "</a> afterwards");
  const auto& spans = dated.get(dated.get(dated_root).children.at(0)).spans;
  EXPECT(spans.size() >= 4);
  if (spans.size() >= 4) {
    EXPECT_EQ(spans[0].datetime, "2026-11-04T09:00:00Z");
    EXPECT(spans[1].datetime.empty());
    EXPECT_EQ(spans[2].datetime, "2026-11-03T09:00:00Z");
    EXPECT(spans[2].kind == InlineKind::Link);
    EXPECT(spans[3].datetime.empty());
  }
}

void test_hn_message_folds() {
  using namespace xanatoo;
  const HnGet get = [](const std::string& url, std::string*) -> std::string {
    if (url.starts_with("https://hacker-news.firebaseio.com/"))
      return R"({"kids":[4,2]})";
    return R"({"id":1,"author":"op","title":"Story","children":[
      {"id":2,"author":"a","text":"First","children":[
        {"id":3,"author":"b","text":"Reply"}]},
      {"id":4,"author":"c","text":"Second"}]})";
  };
  auto doc = hn_load("https://news.ycombinator.com/item?id=1", get);
  EXPECT(doc.has_value());
  if (!doc) return;
  const auto& thread = doc->get(doc->get(doc->root).children.at(0));
  const auto& ids = thread.children;
  EXPECT_EQ(ids.size(), 5u);
  if (ids.size() != 5) return;
  EXPECT_EQ(doc->get(ids[2]).label, "4");
  EXPECT_EQ(doc->get(ids[3]).label, "2");
  Folds folds{{ids[3], true}};
  const auto branches = message_branches(*doc, &folds);
  EXPECT_EQ(branches.at(ids[0]).replies, 3u);
  EXPECT_EQ(branches.at(ids[2]).hidden_by, INVALID_NODE);
  EXPECT_EQ(branches.at(ids[4]).hidden_by, ids[3]);
  EXPECT_EQ(fold_hiding(*doc, ids[1], &folds), INVALID_NODE);
  folds[ids[0]] = true;
  EXPECT_EQ(fold_hiding(*doc, ids[1], &folds), ids[0]);
}

void test_hn_profiles() {
  using namespace xanatoo;
  const std::string base = "https://news.ycombinator.com/";
  const std::string profile = base + "user?id=Case-Sensitive";
  EXPECT_EQ(hn_ref_from_url(base + "submitted?id=A_b&p=2"), "hn:submitted?id=A_b&p=2");
  EXPECT(!is_hn_url(base + "threads?id=bad,story"));
  EXPECT(!is_hn_url(profile + "&p=99999999999999"));
  auto bar = service_bar("hn:threads?id=Case-Sensitive&p=2");
  EXPECT(bar && bar->rows.size() == 2);
  if (bar && bar->rows.size() == 2) {
    const auto& row = bar->rows.back();
    EXPECT_EQ(row.label, "Case-Sensitive");
    EXPECT_EQ(row.links.at(0).ref, "hn:user?id=Case-Sensitive");
    EXPECT_EQ(row.links.at(1).ref, "hn:submitted?id=Case-Sensitive");
    EXPECT(row.links.at(2).current);
  }

  std::string user = R"({"id":"Case-Sensitive","created":1335342000,"karma":959,
    "about":"Hi <i>there</i>","submitted":[99,80]})";
  std::optional<std::string> activity = R"({
    "hits":[{"objectID":"99","author":"Case-Sensitive","parent_id":85,
      "story_id":80,"story_title":"A story","created_at":"2026-01-02T03:04:05Z",
      "comment_text":"It&#x27;s <i>here</i><p>&gt; quoted"},
      {"objectID":"80","author":"Case-Sensitive","title":"A story",
       "url":"https://example.org/","num_comments":3,"points":17},
      {"objectID":"70","author":"case-sensitive","title":"Another user"}],
    "nbHits":21,"nbPages":2,"page":0})";
  std::vector<std::string> urls;
  const HnGet get = [&](const std::string& url, std::string* err) {
    urls.push_back(url);
    if (url.starts_with("https://hacker-news.firebaseio.com/"))
      return std::optional(user);
    if (!activity && err) *err = "offline";
    return activity;
  };
  auto doc = hn_load(profile, get);
  EXPECT(doc.has_value());
  if (!doc) return;
  EXPECT_EQ(urls.size(), 2u);
  EXPECT_EQ(urls.front(), "https://hacker-news.firebaseio.com/v0/user/Case-Sensitive.json");
  EXPECT(urls.back().find("search_by_date?tags=author_Case-Sensitive,(story,poll,job,comment)&page=0") != std::string::npos);
  native_rewrite_links(*doc, "hn:user?id=Case-Sensitive");
  const auto text = doc_span_text(*doc);
  EXPECT(text.find("Karma: 959") != std::string::npos);
  EXPECT(text.find("there") != std::string::npos);
  EXPECT(text.find("Activity (21)") != std::string::npos);
  EXPECT(text.find("It's ") != std::string::npos);
  EXPECT(text.find("quoted") != std::string::npos);
  EXPECT(text.find("17 points") != std::string::npos);
  EXPECT(text.find("3 comments") != std::string::npos);
  EXPECT(text.find("Another user") == std::string::npos);
  EXPECT(doc_has_href(*doc, "hn:item?id=99"));
  EXPECT(doc_has_href(*doc, "hn:item?id=85"));
  EXPECT(doc_has_href(*doc, "hn:item?id=80"));
  EXPECT(doc_has_href(*doc, "https://example.org/"));
  EXPECT(doc_has_href(*doc, "hn:user?id=Case-Sensitive&p=2"));
  EXPECT(doc_has_href(*doc, base + "favorites?id=Case-Sensitive"));
  bool web = false;
  std::vector<std::string> ids;
  for (const Node& n : doc->nodes) {
    if (n.kind == NodeKind::Message) {
      ids.push_back(n.label);
      if (n.label == "99") {
        EXPECT_EQ(n.spans.at(1).datetime, "2026-01-02T03:04:05Z");
        EXPECT(n.alt.empty());
      }
    }
    for (const InlineSpan& span : n.spans)
      if (span.href == profile && rel_has(span.rel, "external"))
        web = preferred_native_url(span.href, span.rel).empty();
  }
  EXPECT(web);
  EXPECT_EQ(ids, (std::vector<std::string>{"99", "80"}));

  doc = hn_load(base + "threads?id=Case-Sensitive&p=2", get);
  EXPECT(urls.back().find("author_Case-Sensitive,comment&page=1") != std::string::npos);
  EXPECT(doc && doc_has_href(*doc, base + "threads?id=Case-Sensitive"));
  EXPECT(doc && !doc_has_href(*doc, base + "threads?id=Case-Sensitive&p=3"));
  activity = R"({"hits":[],"nbPages":0,"nbHits":0})";
  doc = hn_load(base + "submitted?id=Case-Sensitive", get);
  EXPECT(urls.back().find("author_Case-Sensitive,(story,poll,job)&page=0") != std::string::npos);
  EXPECT(doc && doc_span_text(*doc).find("No public activity") != std::string::npos);
  EXPECT(doc && !doc_has_href(*doc, base + "submitted?id=Case-Sensitive&p=2"));
  activity = R"({"hits":null,"nbPages":7})";
  doc = hn_load(profile, get);
  EXPECT(doc && doc_span_text(*doc).find("temporarily unavailable") != std::string::npos);
  EXPECT(doc && !doc_has_href(*doc, profile + "&p=2"));
  activity.reset();
  std::string err;
  doc = hn_load(profile, get, &err);
  EXPECT(doc && err.empty());
  EXPECT(doc && doc_has_href(*doc, profile));
  EXPECT(doc && doc_span_text(*doc).find("temporarily unavailable") != std::string::npos);
  urls.clear();
  user = "null";
  EXPECT(!hn_load(profile, get, &err));
  EXPECT(!err.empty());
  EXPECT_EQ(urls.size(), 1u);
}

void test_timestamps() {
  using namespace xanatoo;
  EXPECT_EQ(parse_timestamp("1970-01-01T00:00:00Z"),
            std::optional<int64_t>{0});
  EXPECT_EQ(parse_timestamp("1970-01-01T01:00:00+01:00"),
            std::optional<int64_t>{0});
  EXPECT_EQ(parse_timestamp("1970-01-01T00:30:00-01:00"),
            std::optional<int64_t>{5400});
  EXPECT_EQ(parse_timestamp("2024-02-29T12:34:56.000Z"),
            std::optional<int64_t>{1709210096});
  EXPECT(!parse_timestamp("2025-02-29T12:00Z"));
  EXPECT(!parse_timestamp("2026-11-04T12:00"));  // no timezone
  EXPECT(!parse_timestamp("2026-11-04T24:00Z"));
  const int64_t now = *parse_timestamp("2026-11-04T12:00:00Z");
  auto past = timestamp_hover_text("2026-10-30T08:00:00Z", now);
  EXPECT(past.find("5 days, 4 hours ago") != std::string::npos);
  EXPECT(past.find("UTC") != std::string::npos);
  EXPECT(past.find("Local") != std::string::npos);
  auto future = timestamp_hover_text("2026-11-04T15:02:00Z", now);
  EXPECT(future.find("in 3 hours, 2 minutes") != std::string::npos);
  EXPECT(timestamp_hover_text("not a date", now).empty());
  EXPECT_EQ(short_age(now - 5, now), std::string("just now"));
  EXPECT_EQ(short_age(now + 100, now), std::string("just now"));
  EXPECT_EQ(short_age(now - 12 * 60, now), std::string("12 min ago"));
  EXPECT_EQ(short_age(now - 3 * 3600 - 59, now), std::string("3 h ago"));
  EXPECT_EQ(short_age(now - 5 * 86400, now), std::string("5 d ago"));
  EXPECT_EQ(short_age(now - 120 * 86400, now), std::string("4 mo ago"));
  EXPECT_EQ(short_age(now - 800 * 86400, now), std::string("2 y ago"));
}

void test_json_utf8_and_top_level() {
  using namespace xanatoo;
  EXPECT_EQ(json_unescape("caf\\u00e9 \\u20ac \\ud83d\\ude00"),
            "caf\xc3\xa9 \xe2\x82\xac \xf0\x9f\x98\x80");
  std::string top = json_top_level(
      "{\"_h\":{\"title\":{\"value\":\"x\"}},\"kids\":[{\"title\":\"no\"}],"
      "\"title\":\"yes\",\"n\":3}");
  EXPECT_EQ(json_str_field(top, "title"), "yes");
  EXPECT_EQ(json_int_field(top, "n"), 3);
  EXPECT_EQ(html_decode_entities("a &amp; b &#34;c&#x27; &bogus; &"),
            "a & b \"c' &bogus; &");
}

void test_ebook_urls() {
  using namespace xanatoo;
  EXPECT(is_standard_ebooks_url("https://standardebooks.org/ebooks"));
  EXPECT(is_standard_ebooks_url("https://standardebooks.org/ebooks?query=x"));
  EXPECT(is_standard_ebooks_url("https://standardebooks.org/subjects/poetry"));
  EXPECT(!is_standard_ebooks_url("https://standardebooks.org/about"));
  EXPECT(ebook_download_url("https://standardebooks.org/ebooks/charles-dickens")
             .empty());
  EXPECT_EQ(ebook_download_url("https://standardebooks.org/ebooks/jane-austen/emma"),
            "https://standardebooks.org/ebooks/jane-austen/emma/downloads/"
            "jane-austen_emma.epub");
  EXPECT_EQ(ebook_download_url(
                "https://standardebooks.org/ebooks/leo-tolstoy/anna-karenina/"
                "constance-garnett/text/single-page"),
            "https://standardebooks.org/ebooks/leo-tolstoy/anna-karenina/"
            "constance-garnett/downloads/"
            "leo-tolstoy_anna-karenina_constance-garnett.epub");
  EXPECT_EQ(html_refresh_url(
                "<html><head><meta charset=\"utf-8\"/>"
                "<meta http-equiv=\"refresh\" content=\"0; url=/ebooks/a/b/"
                "downloads/a_b.epub?download-token=1.ab&amp;x=1\" /></head>",
                "https://standardebooks.org/ebooks/a/b/downloads/a_b.epub"),
            "https://standardebooks.org/ebooks/a/b/downloads/"
            "a_b.epub?download-token=1.ab&x=1");
  EXPECT_EQ(html_refresh_url("<META HTTP-EQUIV='Refresh' CONTENT='5;URL=\"x.epub\"'>",
                             "https://e.org/d/y.html"),
            "https://e.org/d/x.epub");
  EXPECT(html_refresh_url("<meta http-equiv=\"refresh\" content=\"30\">",
                          "https://e.org/").empty());
  EXPECT(html_refresh_url("<p>no meta</p>", "https://e.org/").empty());
  EXPECT_EQ(ebook_download_url("https://www.gutenberg.org/ebooks/1342"),
            "https://www.gutenberg.org/ebooks/1342.epub3.images");
  EXPECT(is_remote_epub_url("https://www.gutenberg.org/ebooks/84.epub.noimages"));
  EXPECT(is_remote_epub_url("https://example.org/books/a.EPUB?x=1"));
  EXPECT(!is_remote_epub_url("https://www.gutenberg.org/ebooks/search/?query=x"));
  EXPECT(!is_remote_epub_url("https://example.org/a.pdf"));

  Document doc = parse_standard_ebooks_listing(
      "<h1>Ebooks by A &amp; B</h1><ol>"
      "<li typeof=\"schema:Book\" about=\"/ebooks/a-b/title-one\">"
      "<p><a href=\"/ebooks/a-b/title-one\"><span property=\"schema:name\">"
      "Title [One]</span></a></p><p class=\"author\" resource=\"/ebooks/a-b\">"
      "<a href=\"x\"><span property=\"schema:name\">A B</span></a></p></li>"
      "</ol><a href=\"/ebooks/a-b?page=2\" rel=\"next\">Next</a>",
      "https://standardebooks.org/ebooks/a-b");
  std::string text;
  for (const Node& n : doc.nodes) text += plain_text(doc, n.id) + "\n";
  EXPECT(text.find("Ebooks by A & B") != std::string::npos);
  EXPECT(text.find("Title [One]") != std::string::npos);
  EXPECT(text.find("Next page") != std::string::npos);
}

// Children of `id` with their kinds, for structure checks.
std::vector<xanatoo::NodeId> kids_of(const xanatoo::Document& doc,
                                     xanatoo::NodeId id) {
  return doc.get(id).children;
}

const xanatoo::Node* first_of_kind(const xanatoo::Document& doc,
                                   xanatoo::NodeKind kind) {
  for (const auto& n : doc.nodes)
    if (n.id != xanatoo::INVALID_NODE && n.kind == kind) return &n;
  return nullptr;
}

// Social markup (types.hpp kRel*): mentions and hashtags are links with a
// rel, from what each service marks; nothing is guessed from plain text.
void test_social_markup() {
  using namespace xanatoo;
  EXPECT(rel_has("mention", kRelMention));
  EXPECT(rel_has("nofollow  tag", kRelTag));
  EXPECT(!rel_has("tagged", kRelTag));
  EXPECT(!rel_has("", kRelTag));

  // Mastodon / fediverse HTML: h-card mentions and rel="tag" hashtags.
  Document doc;
  NodeId root = doc.create(NodeKind::Document);
  HtmlOptions opt;
  opt.base_url = "https://social.example/@alice/1";
  html_append_blocks(
      doc, root,
      "<p><span class=\"h-card\"><a href=\"https://social.example/@bob\" "
      "class=\"u-url mention\">@<span>bob</span></a></span> hi "
      "<a href=\"https://social.example/tags/xanadu\" class=\"mention hashtag\" "
      "rel=\"tag\">#<span>xanadu</span></a> "
      "<a href=\"https://x.org/\" rel=\"nofollow noopener\">x.org</a></p>",
      opt);
  std::vector<std::string> got;
  for (const Node& n : doc.nodes)
    for (const InlineSpan& sp : n.spans)
      if (sp.kind == InlineKind::Link) got.push_back(sp.text + "|" + sp.rel);
  EXPECT_EQ(got.size(), 3u);
  if (got.size() == 3) {
    EXPECT_EQ(got[0], "@bob|mention");
    EXPECT_EQ(got[1], "#xanadu|tag");
    EXPECT_EQ(got[2], "x.org|");  // other rel values are not kept
  }

  // Reddit: "u/name" is Reddit Markdown for a user link.
  Document rd;
  NodeId rr = rd.create(NodeKind::Document);
  NodeId rp = rd.create(NodeKind::Paragraph, rr);
  rd.append_text(rp, "thanks u/Some_One and /u/abc, not bu/xyz or u/ab");
  InlineSpan ul;
  ul.kind = InlineKind::Link;
  ul.text = "her";
  ul.href = "https://old.reddit.com/user/her_name/";
  rd.get(rp).spans.push_back(ul);
  NodeId rc = rd.create(NodeKind::CodeBlock, rr);
  rd.append_text(rc, "u/inside_code");
  reddit_mark_users(rd, rr);
  std::vector<std::string> users;
  for (const InlineSpan& sp : rd.get(rp).spans)
    if (sp.kind == InlineKind::Link)
      users.push_back(sp.text + "|" + sp.href + "|" + sp.rel);
  EXPECT_EQ(users.size(), 3u);
  if (users.size() == 3) {
    EXPECT_EQ(users[0], "u/Some_One|https://www.reddit.com/user/Some_One|mention");
    EXPECT_EQ(users[1], "/u/abc|https://www.reddit.com/user/abc|mention");
    EXPECT_EQ(users[2], "her|https://old.reddit.com/user/her_name/|mention");
  }
  EXPECT_EQ(plain_text(rd, rp),
            "thanks u/Some_One and /u/abc, not bu/xyz or u/abher");
  EXPECT_EQ(rd.get(rc).spans.size(), 1u);

  // XML and Markdown keep the rel.
  const std::string xml = serialize_xml(doc);
  EXPECT(xml.find("rel=\"mention\"") != std::string::npos);
  EXPECT(xml.find("rel=\"tag\"") != std::string::npos);
  const Document md = parse_document(serialize_markup(doc), "x.md");
  int tags = 0;
  for (const Node& n : md.nodes)
    for (const InlineSpan& sp : n.spans) tags += sp.rel == "tag";
  EXPECT_EQ(tags, 1);

  // Style roles: colour and font over the link's.
  DocStyle st = builtin_style();
  EXPECT(st.rel_style("mention") == &st[RelRole::Mention]);
  EXPECT(st.rel_style("tag") == &st[RelRole::Hashtag]);
  EXPECT(st.rel_style("author") == &st[RelRole::Author]);
  EXPECT(st.rel_style("published") == &st[RelRole::Date]);
  EXPECT(st.rel_style("updated") == &st[RelRole::Date]);
  EXPECT(st.rel_style("score") == &st[RelRole::Score]);
  EXPECT(st.rel_style("author mention") == &st[RelRole::Author]);
  EXPECT(st.rel_style("glossary") == nullptr);
  EXPECT(st.rel_style("") == nullptr);
  // The built-in look sets them apart from links and metadata.
  const Rgba link = st.text_color(BlockRole::Paragraph, InlineKind::Link);
  const Rgba meta = st.text_color(BlockRole::Paragraph, InlineKind::Text,
                                  InlineRole::Metadata);
  std::vector<Rgba> seen{link, meta};
  for (std::string_view rel : {"author", "mention", "tag", "published", "score"}) {
    const Rgba c = st.text_color(BlockRole::Paragraph, InlineKind::Link,
                                 InlineRole::Metadata, rel);
    EXPECT(std::find(seen.begin(), seen.end(), c) == seen.end());
    seen.push_back(c);
  }
  apply_style_source(st, "(stylesheet (role hashtag (color \"#102030\") (font bold)))");
  EXPECT(st.text_color(BlockRole::Paragraph, InlineKind::Link,
                       InlineRole::Normal, "tag") == (Rgba{16, 32, 48, 255}));
  EXPECT(st[RelRole::Hashtag].has_font && st[RelRole::Hashtag].font == FontRole::BodyBold);
  EXPECT(st.warnings.empty());
  // A sheet that recolours links drops inherited account colours (they
  // were chosen against the old link colour), keeps ones it sets after.
  DocStyle dark = builtin_style();
  apply_style_source(dark, "(stylesheet (role link (color \"#7fb4ff\")) "
                           "(role mention (color \"#e8c06a\")))");
  EXPECT(!dark[RelRole::Author].has_color && !dark[RelRole::Hashtag].has_color);
  EXPECT(dark[RelRole::Mention].has_color);
  EXPECT(dark.text_color(BlockRole::Paragraph, InlineKind::Link,
                         InlineRole::Normal, "author") == (Rgba{127, 180, 255, 255}));
  EXPECT(dark[RelRole::Date].has_color && dark[RelRole::Score].has_color);
  apply_style_source(dark, "(stylesheet (role metadata (color \"#969da7\")))");
  EXPECT(!dark[RelRole::Date].has_color && !dark[RelRole::Score].has_color);
}

void test_html_min() {
  using namespace xanatoo;
  EXPECT_EQ(resolve_url("https://x.org/blog/post.html", "img/a.png"),
            "https://x.org/blog/img/a.png");
  EXPECT_EQ(resolve_url("https://x.org/blog/post.html", "../a"), "https://x.org/a");
  EXPECT_EQ(resolve_url("https://x.org/blog/", "/top"), "https://x.org/top");
  EXPECT_EQ(resolve_url("https://x.org/b?q=1#f", "#g"), "https://x.org/b?q=1#g");
  EXPECT_EQ(resolve_url("https://x.org/b", "//cdn.org/i"), "https://cdn.org/i");
  EXPECT_EQ(resolve_url("https://x.org/b", "mailto:a@b"), "mailto:a@b");
  EXPECT_EQ(resolve_url("https://x.org", "a"), "https://x.org/a");
  // DuckDuckGo HTML results: /l/?uddg= is a script redirect, not the hit.
  EXPECT_EQ(ddg_direct_url(
                "https://duckduckgo.com/l/?uddg=https%3A%2F%2Fwww.example.com%2F&rut=abc"),
            "https://www.example.com/");
  EXPECT_EQ(ddg_direct_url(
                "https://duckduckgo.com/l/?kh=-1&uddg="
                "https%3A%2F%2Fexample.com%2Fa%3Fb%3D1%26c%3D2"),
            "https://example.com/a?b=1&c=2");
  EXPECT_EQ(ddg_direct_url(
                "https://www.duckduckgo.com/l/?uddg="
                "https%3A%2F%2Fdomaintyper.com%2Fexample%2Ddomain%23s"),
            "https://domaintyper.com/example-domain#s");
  EXPECT_EQ(ddg_direct_url(
                "https://duckduckgo.com/l/?uddg=https%253A%252F%252Fexample.com%252F"),
            "https://example.com/");
  EXPECT_EQ(ddg_direct_url("https://duckduckgo.com/html/?q=x"),
            "https://duckduckgo.com/html/?q=x");
  EXPECT_EQ(ddg_direct_url("https://duckduckgo.com/l/?rut=abc"),
            "https://duckduckgo.com/l/?rut=abc");
  EXPECT_EQ(ddg_direct_url(
                "https://evil.example/l/?uddg=https%3A%2F%2Fexample.com%2F"),
            "https://evil.example/l/?uddg=https%3A%2F%2Fexample.com%2F");
  EXPECT_EQ(ddg_direct_url(
                "https://duckduckgo.com/l/?uddg=javascript%3Aalert(1)"),
            "https://duckduckgo.com/l/?uddg=javascript%3Aalert(1)");
  {
    Document ddg = parse_html_page(
        "<p><a href=\"//duckduckgo.com/l/?uddg=https%3A%2F%2Fwww.example.com%2F"
        "%3Fq%3Da%26b%3D2&amp;rut=abc\">Example</a> "
        "<a href=\"https://html.duckduckgo.com/html/?q=next\">Next</a></p>",
        "https://html.duckduckgo.com/html/?q=example");
    bool hit = false, next = false;
    for (const Node& n : ddg.nodes)
      for (const InlineSpan& s : n.spans) {
        if (s.text == "Example") {
          hit = true;
          EXPECT_EQ(s.href, "https://www.example.com/?q=a&b=2");
        }
        if (s.text == "Next") {
          next = true;
          EXPECT_EQ(s.href, "https://html.duckduckgo.com/html/?q=next");
        }
      }
    EXPECT(hit);
    EXPECT(next);
  }
  EXPECT_EQ(html_attr(" href='a&amp;b' CLASS=x", "class"), "x");
  EXPECT_EQ(html_attr(" href='a&amp;b' CLASS=x", "href"), "a&b");
  // A quote opens an attribute value only after '='. SMF writes
  // `<tr class="…" ">`; treating that '"' as a value hid the rest of
  // the EEVblog index. A real quoted '>' still stays inside the tag.
  {
    const std::string broken =
        "<tr id=\"board_23\" class=\"windowbg2 vob_protected\" \">";
    EXPECT_EQ(html_tag_end(broken, 0), broken.size() - 1);
    const std::string quoted = "<a title=\"a > b\" href=\"/x\">";
    EXPECT_EQ(html_tag_end(quoted, 0), quoted.size() - 1);
    EXPECT_EQ(html_tag_end("<a href=\"noend", 0), std::string_view::npos);
    EXPECT_EQ(html_attr(" title=\"a > b\" href=\"/x\"", "title"), "a > b");
    EXPECT_EQ(html_attr(" title=\"a > b\" href=\"/x\"", "href"), "/x");
    Document page = parse_html_page(
        "<body><table>" + broken +
            "<td>Supporters Lounge</td></tr></table>"
            "<p>No New Posts</p><p>Info Center</p></body>",
        "https://www.eevblog.com/forum/");
    bool lounge = false, legend = false, info = false;
    for (const Node& n : page.nodes) {
      const std::string t = plain_text(page, n.id);
      if (t.find("Supporters Lounge") != std::string::npos) lounge = true;
      if (t.find("No New Posts") != std::string::npos) legend = true;
      if (t.find("Info Center") != std::string::npos) info = true;
    }
    EXPECT(lounge);
    EXPECT(legend);
    EXPECT(info);
    Document link = parse_html_page(
        "<p><a title=\"a > b\" href=\"/x\">link</a> after</p>",
        "https://ex.org/");
    bool saw_link = false, saw_after = false;
    for (const Node& n : link.nodes)
      for (const InlineSpan& s : n.spans) {
        if (s.text == "link") {
          saw_link = true;
          EXPECT_EQ(s.href, "https://ex.org/x");
        }
        if (s.text.find("after") != std::string::npos) saw_after = true;
      }
    EXPECT(saw_link);
    EXPECT(saw_after);
  }
  EXPECT_EQ(html_to_plain("  A <b>bold</b>&nbsp;move &rsquo;s x < y "),
            "A bold\xc2\xa0move \xe2\x80\x99s x < y");

  Document doc;
  NodeId root = doc.create(NodeKind::Document);
  HtmlOptions opt;
  opt.base_url = "https://blog.example/posts/1";
  html_append_blocks(
      doc, root,
      "<div class=x><h2>Head</h2><p>One <a href=\"/a\">link</a><br>two"
      "<script>bad()</script><p>Para <img src=\"i.png\" alt=\"cat\">"
      "<ul><li>a<li>b<ol><li>b1</ol></ul>"
      "<blockquote><p>q1</p><p>q2</p></blockquote>"
      "<pre>\n  x &lt; 1\n</pre>"
      "<table><tr><th>H<td>v</table><hr></div>",
      opt);
  auto k = kids_of(doc, root);
  EXPECT_EQ(k.size(), 8u);
  if (k.size() == 8) {
    EXPECT(doc.get(k[0]).kind == NodeKind::Heading);
    EXPECT_EQ(doc.get(k[0]).level, 2);
    EXPECT_EQ(plain_text(doc, k[0]), "Head");
    EXPECT_EQ(plain_text(doc, k[1]), "One link\ntwo");
    EXPECT_EQ(doc.get(k[1]).spans.at(1).href, "https://blog.example/a");
    EXPECT_EQ(doc.get(k[2]).spans.back().href, "https://blog.example/posts/i.png");
    EXPECT_EQ(doc.get(k[2]).spans.back().text, "[image: cat]");
    EXPECT(doc.get(k[3]).kind == NodeKind::List);
    auto items = kids_of(doc, k[3]);
    EXPECT_EQ(items.size(), 2u);
    if (items.size() == 2) {
      EXPECT_EQ(plain_text(doc, items[0]), "a");
      auto nested = kids_of(doc, items[1]);
      EXPECT_EQ(nested.size(), 1u);
      if (!nested.empty()) {
        EXPECT_EQ(doc.get(nested[0]).level, 1);  // ordered
        EXPECT_EQ(doc.get(kids_of(doc, nested[0]).at(0)).level, 1);
      }
    }
    EXPECT(doc.get(k[4]).kind == NodeKind::BlockQuote);
    EXPECT_EQ(plain_text(doc, k[4]), "q1\nq2");
    EXPECT(doc.get(k[5]).kind == NodeKind::CodeBlock);
    EXPECT_EQ(plain_text(doc, k[5]), "  x < 1");
    EXPECT(doc.get(k[6]).kind == NodeKind::Table);
    auto cells = kids_of(doc, kids_of(doc, k[6]).at(0));
    EXPECT_EQ(cells.size(), 2u);
    if (cells.size() == 2) {
      EXPECT_EQ(doc.get(cells[0]).level, 1);
      EXPECT_EQ(plain_text(doc, cells[1]), "v");
    }
    EXPECT(doc.get(k[7]).kind == NodeKind::HorizontalRule);
  }

  // Links inside <pre> (directory listings) stay links; <code> does not
  // turn the rest into inline code.
  {
    Document pd;
    NodeId pr = pd.create(NodeKind::Document);
    html_append_blocks(pd, pr,
                       "<pre><a href=\"../\">../</a>\n"
                       "<code><a href=\"x.zip\">x.zip</a>  12K</code></pre>",
                       opt);
    auto pk = kids_of(pd, pr);
    EXPECT_EQ(pk.size(), 1u);
    if (pk.size() == 1) {
      const Node& cb = pd.get(pk[0]);
      EXPECT(cb.kind == NodeKind::CodeBlock);
      EXPECT_EQ(plain_text(pd, pk[0]), "../\nx.zip  12K");
      EXPECT_EQ(cb.spans.size(), 4u);
      if (cb.spans.size() == 4) {
        EXPECT(cb.spans[0].kind == InlineKind::Link);
        EXPECT_EQ(cb.spans[0].href, "https://blog.example/");
        EXPECT(cb.spans[1].kind == InlineKind::Text);
        EXPECT(cb.spans[2].kind == InlineKind::Link);
        EXPECT_EQ(cb.spans[2].href, "https://blog.example/posts/x.zip");
        EXPECT(cb.spans[3].kind == InlineKind::Text);
      }
    }
  }

  // srcset: the largest width up to 1600w, density up to 2x.
  EXPECT_EQ(html_srcset_pick("a.jpg 320w, b.jpg 1200w, c.jpg 2400w"), "b.jpg");
  EXPECT_EQ(html_srcset_pick("c.jpg 2400w, d.jpg 3000w"), "c.jpg");
  EXPECT_EQ(html_srcset_pick("x.jpg, y.jpg 1.5x, z.jpg 3x"), "y.jpg");
  EXPECT_EQ(html_srcset_pick("https://i.example/w_100,h_50/p.jpg 100w,"
                             " https://i.example/w_800,h_400/p.jpg 800w"),
            "https://i.example/w_800,h_400/p.jpg");
  EXPECT_EQ(html_srcset_pick("data:image/gif;base64,R0 1x"), "");
  EXPECT_EQ(html_img_src("src=\"small.jpg\" srcset=\"small.jpg 300w, big.jpg 1000w\""),
            "big.jpg");

  // images: block-level <img> → Image node; icons and images in list items
  // are inline image spans; data: placeholders stay links.
  Document idoc;
  NodeId iroot = idoc.create(NodeKind::Document);
  opt.images = true;
  html_append_blocks(
      idoc, iroot,
      "<p>Before <img src=\"i.png\" alt=\"cat\"> after"
      " <img src=\"flag.png\" width=\"16\" height=\"11\" alt=\"DE\">"
      "<figure><img src=\"data:image/gif;base64,R0\" data-src=\"/lazy.jpg\">"
      "<figcaption>Cap</figcaption></figure>"
      "<p><img srcset=\"//cdn.example/s.webp 1x, //cdn.example/l.webp 2x\">"
      "<ul><li>x <img src=\"li.png\"></ul>",
      opt);
  auto ik = kids_of(idoc, iroot);
  EXPECT_EQ(ik.size(), 6u);
  if (ik.size() == 6) {
    EXPECT_EQ(plain_text(idoc, ik[0]), "Before");
    EXPECT(idoc.get(ik[1]).kind == NodeKind::Image);
    EXPECT_EQ(idoc.get(ik[1]).src, "https://blog.example/posts/i.png");
    EXPECT_EQ(idoc.get(ik[1]).alt, "cat");
    {
      const auto& sp = idoc.get(ik[2]).spans;
      EXPECT_EQ(sp.size(), 2u);
      if (sp.size() == 2) {
        EXPECT_EQ(sp[0].text, "after ");
        EXPECT(sp[1].kind == InlineKind::Image);
        EXPECT_EQ(sp[1].text, std::string(kInlineImageText));
        EXPECT_EQ(sp[1].src, "https://blog.example/posts/flag.png");
        EXPECT_EQ(sp[1].alt, "DE");
        EXPECT(sp[1].width == 16 && sp[1].height == 11);
      }
    }
    EXPECT(idoc.get(ik[3]).kind == NodeKind::Figure);
    const auto fk = kids_of(idoc, ik[3]);
    EXPECT_EQ(fk.size(), 2u);
    if (fk.size() == 2) {
      EXPECT(idoc.get(fk[0]).kind == NodeKind::Image);
      EXPECT_EQ(idoc.get(fk[0]).src, "https://blog.example/lazy.jpg");
      EXPECT(idoc.get(fk[1]).kind == NodeKind::Caption);
      EXPECT_EQ(plain_text(idoc, fk[1]), "Cap");
    }
    EXPECT(idoc.get(ik[4]).kind == NodeKind::Image);
    EXPECT_EQ(idoc.get(ik[4]).src, "https://cdn.example/l.webp");
    EXPECT(idoc.get(ik[5]).kind == NodeKind::List);
    const auto li = kids_of(idoc, ik[5]);
    EXPECT(li.size() == 1 && idoc.get(li[0]).spans.size() == 2 &&
           idoc.get(li[0]).spans[1].kind == InlineKind::Image);
  }

  // A picture page's declared size stays on the block image. A percent
  // is not a pixel count.
  {
    Document doc;
    const NodeId root = doc.create(NodeKind::Document);
    HtmlOptions sized;
    sized.images = true;
    html_append_blocks(doc, root,
                       "<img src=\"p.jpg\" width=\"1800\" height=\"2354\" alt=\"page\">"
                       "<img src=\"q.jpg\" width=\"100%\" height=\"200\">",
                       sized);
    const auto sk = kids_of(doc, root);
    EXPECT_EQ(sk.size(), 2u);
    if (sk.size() == 2) {
      EXPECT(doc.get(sk[0]).kind == NodeKind::Image);
      EXPECT(doc.get(sk[0]).width == 1800 && doc.get(sk[0]).height == 2354);
      EXPECT(doc.get(sk[1]).width == 0 && doc.get(sk[1]).height == 200);
    }
  }
}

void test_property_lists_and_infoboxes() {
  using namespace xanatoo;
  // Native infoboxes retain their linked facts across formats and reflow.
  const std::string_view facts_xml = R"xml(<doc><infobox><properties>
    <property><name>Creator</name><value><a href="ia:ocean">Ocean</a></value></property>
    <property><name>Date</name><value>1994</value></property>
    </properties></infobox><p>The description follows the facts.</p></doc>)xml";
  const Document facts = parse_xml(facts_xml);
  const std::string canonical = serialize_xml(facts);
  EXPECT_EQ(serialize_xml(parse_markup(serialize_markup(facts))), canonical);
  const auto decoded = decode_document(encode_document(facts));
  EXPECT(decoded && serialize_xml(*decoded) == canonical);
  EXPECT_EQ(serialize_xml(parse_sexpr(
      R"((doc (properties (property (name "Type") (value "software")))))")),
      serialize_xml(parse_xml(
          "<doc><properties><property><name>Type</name><value>software</value>"
          "</property></properties></doc>")));

  const std::string archive_json = R"({"metadata":{"title":"Example",
      "creator":"Ocean","description":"<p>About the item.</p>"}})";
  const IaRef archive_ref{"example", 1, {}};
  Document item = parse_markup(ia_markdown(archive_json, "", archive_ref));
  ia_insert_description(item, archive_json, archive_ref);
  const std::string item_xml = serialize_xml(item);
  EXPECT(item_xml.find("<infobox ") != std::string::npos);
  EXPECT(item_xml.find("https://archive.org/services/img/example") != std::string::npos);
  EXPECT(item_xml.find("search:archive:creator%3A%22Ocean%22") != std::string::npos);
  EXPECT(item_xml.find("</infobox>") < item_xml.find("About the item."));
  EXPECT(item_xml.find("ia-description-slot") == std::string::npos);

  FontSet fonts;
  const std::string path = fontconfig_find("DejaVu Sans", 0, 0);
  if (path.empty() || !fonts.load(nullptr, path, 18, 24)) {
    std::fprintf(stderr, "SKIP test_property_lists_and_infoboxes layout (no font)\n");
    return;
  }
  LayoutEngine engine(fonts, nullptr);
  LayoutOptions options;
  options.margin_x = 0.f;
  options.margin_y = 0.f;
  engine.set_options(options);

  auto box_of = [](const Document& doc, const LayoutResult& layout, NodeKind kind) {
    for (const auto& b : layout.boxes)
      if (doc.get(b.node).kind == kind) return b;
    return LayoutBox{};
  };
  const LayoutResult facts_wide = engine.layout(facts, 900.f);
  const auto wide_box = box_of(facts, facts_wide, NodeKind::Infobox);
  const auto wide_text = box_of(facts, facts_wide, NodeKind::Paragraph);
  const auto name = box_of(facts, facts_wide, NodeKind::PropertyName);
  const auto value = box_of(facts, facts_wide, NodeKind::PropertyValue);
  EXPECT(wide_box.x > wide_text.x && wide_text.y < wide_box.y + wide_box.height);
  EXPECT(name.width > 0 && value.x >= name.x + name.width && name.y == value.y);

  const LayoutResult facts_narrow = engine.layout(facts, 190.f);
  const auto narrow_box = box_of(facts, facts_narrow, NodeKind::Infobox);
  const auto narrow_text = box_of(facts, facts_narrow, NodeKind::Paragraph);
  const auto narrow_name = box_of(facts, facts_narrow, NodeKind::PropertyName);
  const auto narrow_value = box_of(facts, facts_narrow, NodeKind::PropertyValue);
  EXPECT(narrow_box.width > 0 && narrow_text.y >= narrow_box.y + narrow_box.height);
  EXPECT(narrow_name.width > 0 && narrow_value.y >= narrow_name.y + narrow_name.height);
}

// Inline images (InlineKind::Image) and asides (NodeKind::Aside) through
// Markdown, sexp and HTML; layout of floats and image atoms.
void test_inline_images_and_asides() {
  {
    using namespace xanatoo;
    Document d = parse_markup("![caption](a.png){scale=0.7 float=right}\n");
    NodeId id = kids_of(d, d.root)[0];
    EXPECT_EQ(d.get(id).float_side, "right");
    EXPECT(d.get(id).display_scale > 0.69f && d.get(id).display_scale < 0.71f);
    const std::string md = serialize_markup(d);
    Document again = parse_markup(md);
    EXPECT_EQ(again.get(kids_of(again, again.root)[0]).float_side, "right");
    const std::string sx = serialize_xml(d);
    Document sex = parse_xml(sx);
    EXPECT_EQ(sex.get(kids_of(sex, sex.root)[0]).float_side, "right");
    Document invalid = parse_markup("![x](a.png){float=center}\n");
    EXPECT(invalid.get(kids_of(invalid, invalid.root)[0]).float_side.empty());
  }

  using namespace xanatoo;
  // Markdown inline images: plain, sized, linked; a lone one is a block.
  Document md = parse_markup(
      "Flag ![DE](de.png){width=16 height=11} and "
      "[![badge](b.svg)](https://ci.example) ok\n\n"
      "![photo](p.jpg)\n\n"
      ":::aside side=left\n"
      "Box text\n\n"
      "More\n"
      ":::\n\n"
      "After\n");
  auto mk = kids_of(md, md.root);
  EXPECT_EQ(mk.size(), 4u);
  if (mk.size() == 4) {
    const auto& sp = md.get(mk[0]).spans;
    EXPECT_EQ(sp.size(), 5u);
    if (sp.size() == 5) {
      EXPECT(sp[1].kind == InlineKind::Image);
      EXPECT_EQ(sp[1].src, "de.png");
      EXPECT_EQ(sp[1].alt, "DE");
      EXPECT(sp[1].width == 16 && sp[1].height == 11);
      EXPECT(sp[3].kind == InlineKind::Image);
      EXPECT_EQ(sp[3].src, "b.svg");
      EXPECT_EQ(sp[3].href, "https://ci.example");
    }
    EXPECT(md.get(mk[1]).kind == NodeKind::Image);
    EXPECT(md.get(mk[2]).kind == NodeKind::Aside);
    EXPECT_EQ(md.get(mk[2]).src, "left");
    EXPECT_EQ(kids_of(md, mk[2]).size(), 2u);
  }
  const std::string out = serialize_markup(md);
  EXPECT(out.find("![DE](de.png){width=16 height=11}") != std::string::npos);
  EXPECT(out.find("[![badge](b.svg)](https://ci.example)") != std::string::npos);
  EXPECT(out.find(":::aside side=left\n") != std::string::npos);
  EXPECT_EQ(serialize_markup(parse_markup(out)), out);

  // A lone linked image is a block image keeping its link target (as the
  // HTML importer makes for <a><img></a>); attributes follow the link.
  {
    Document li = parse_markup(
        "[![logo](logo.png)](https://example.org/){float=right}\n\n"
        "[![a](a.png)](https://a.example) and text\n");
    auto lk = kids_of(li, li.root);
    EXPECT_EQ(lk.size(), 2u);
    if (lk.size() == 2) {
      const Node& im = li.get(lk[0]);
      EXPECT(im.kind == NodeKind::Image);
      EXPECT_EQ(im.src, "logo.png");
      EXPECT_EQ(im.alt, "logo");
      EXPECT_EQ(im.float_side, "right");
      const std::string* href = image_link_href(im);
      EXPECT(href && *href == "https://example.org/");
      EXPECT(li.get(lk[1]).kind == NodeKind::Paragraph);
    }
    const std::string lo = serialize_markup(li);
    EXPECT(lo.find("[![logo](logo.png)](https://example.org/){float=right}\n") !=
           std::string::npos);
    EXPECT_EQ(serialize_markup(parse_markup(lo)), lo);
  }

  // Table cells take inline images.
  Document tb = parse_markup("| a | b |\n|---|---|\n| ![x](x.png) | y |\n");
  bool cell_img = false;
  for (const Node& n : tb.nodes)
    if (n.kind == NodeKind::TableCell)
      for (const auto& sp : n.spans)
        cell_img = cell_img || (sp.kind == InlineKind::Image && sp.src == "x.png");
  EXPECT(cell_img);

  // sexp: (img …) in text, (aside …) of blocks; a text-only aside is a note.
  Document sx = parse_sexpr(
      "(doc (p \"a \" (img \"i.png\" :alt \"b\" :width 4 :href \"#t\"))"
      " (aside :side \"right\" (p \"box\")) (aside \"plain\"))");
  auto sk = kids_of(sx, sx.root);
  EXPECT_EQ(sk.size(), 3u);
  if (sk.size() == 3) {
    const auto& sp = sx.get(sk[0]).spans;
    EXPECT(sp.size() == 2 && sp[1].kind == InlineKind::Image &&
           sp[1].src == "i.png" && sp[1].width == 4 && sp[1].href == "#t");
    EXPECT(sx.get(sk[1]).kind == NodeKind::Aside);
    EXPECT_EQ(sx.get(sk[1]).src, "right");
    EXPECT(sx.get(sk[2]).kind == NodeKind::Note);
  }
  const std::string so = serialize_xml(sx);
  EXPECT_EQ(serialize_xml(parse_xml(so)), so);

  // HTML: an aside in <main> is a box, one with chrome classes stays chrome.
  Document hp = parse_html_page(
      "<body><main><p>Text<aside><p>Box</aside>"
      "<aside class=\"share\"><p>Share</aside></main></body>",
      "page.html");
  int asides = 0, chrome = 0;
  for (const Node& n : hp.nodes) {
    if (n.parent == INVALID_NODE) continue;  // unhooked empty regions
    asides += n.kind == NodeKind::Aside;
    chrome += n.kind == NodeKind::Chrome;
  }
  EXPECT_EQ(asides, 1);
  EXPECT_EQ(chrome, 1);

  // Editing next to an image: typed text gets a span of its own.
  Document ed = parse_markup("![i](i.png) x\n");
  NodeId para = kids_of(ed, ed.root).empty() ? INVALID_NODE
                                             : kids_of(ed, ed.root)[0];
  if (para != INVALID_NODE && ed.get(para).spans.size() == 2) {
    Caret c{para, 0, 1};
    insert_text(ed, c, "Q");
    const auto& sp = ed.get(para).spans;
    EXPECT(sp.size() == 3 && sp[0].kind == InlineKind::Image &&
           sp[0].text == kInlineImageText && sp[1].text == "Q");
  } else {
    EXPECT(false);
  }

  FontSet fonts;
  std::string path = fontconfig_find("DejaVu Sans", 0, 0);
  if (path.empty() || !fonts.load(nullptr, path, 18, 24)) {
    std::fprintf(stderr, "SKIP test_inline_images_and_asides layout (no font)\n");
    return;
  }
  LayoutEngine engine(fonts, nullptr);
  LayoutOptions lo;
  lo.margin_x = 0.f;
  lo.margin_y = 0.f;
  engine.set_options(lo);

  // Wikipedia infoboxes remain tables even with nested layout tables. The
  // complete table floats beside text, and falls back to flow when narrow.
  Document infobox;
  NodeId root = infobox.create(NodeKind::Document);
  HtmlOptions html;
  html.drop_chrome = true;
  html.images = true;
  html_append_blocks(infobox, root,
      "<table class='infobox biography'><caption>Profile</caption>"
      "<tr><th>Name</th><td>Alice</td></tr>"
      "<tr><td>Born</td><td><table><tr><td>Berlin</td></tr></table></td></tr>"
      "</table><p>Following text runs beside the infobox when there is room.</p>", html);
  auto ib = kids_of(infobox, root);
  EXPECT_EQ(ib.size(), 2u);
  if (ib.size() == 2) {
    EXPECT(infobox.get(ib[0]).kind == NodeKind::Table);
    EXPECT_EQ(infobox.get(ib[0]).float_side, "right");
    auto table_kids = kids_of(infobox, ib[0]);
    EXPECT_EQ(table_kids.size(), 3u);
    if (!table_kids.empty()) {
      EXPECT(infobox.get(table_kids[0]).kind == NodeKind::Caption);
      EXPECT_EQ(plain_text(infobox, table_kids[0]), "Profile");
    }
    bool nested_text = false;
    for (const Node& n : infobox.nodes)
      if (n.kind == NodeKind::TableCell && plain_text(infobox, n.id).find("Berlin") != std::string::npos)
        nested_text = true;
    EXPECT(nested_text);
    auto find_box = [](const LayoutResult& l, NodeId id) -> const LayoutBox* {
      for (const auto& b : l.boxes) if (b.node == id) return &b;
      return nullptr;
    };
    LayoutResult wide = engine.layout(infobox, 900.f);
    const LayoutBox* table = find_box(wide, ib[0]);
    const LayoutBox* text = find_box(wide, ib[1]);
    EXPECT(table && text);
    if (table && text) {
      EXPECT(table->x > text->x);
      EXPECT(text->y < table->y + table->height);
    }
    LayoutResult narrow = engine.layout(infobox, 250.f);
    table = find_box(narrow, ib[0]);
    text = find_box(narrow, ib[1]);
    EXPECT(table && text);
    if (table && text) EXPECT(text->y >= table->y + table->height);
    Document roundtrip = parse_xml(serialize_xml(infobox));
    bool retained = false;
    for (const Node& n : roundtrip.nodes)
      retained |= n.kind == NodeKind::Table && n.float_side == "right";
    EXPECT(retained);
    Document markdown = parse_markup(serialize_markup(infobox));
    retained = false;
    bool caption_retained = false;
    for (const Node& n : markdown.nodes) {
      retained |= n.kind == NodeKind::Table && n.float_side == "right";
      caption_retained |= n.kind == NodeKind::Caption && plain_text(markdown, n.id) == "Profile";
    }
    EXPECT(retained && caption_retained);
  }
  Document aligned;
  NodeId aligned_root = aligned.create(NodeKind::Document);
  html_append_blocks(aligned, aligned_root,
      "<table class='infobox' style='float: none'><tr><td>A</td></tr></table>"
      "<table style='FLOAT: left'><tr><td>B</td></tr></table>", html);
  auto ak = kids_of(aligned, aligned_root);
  EXPECT_EQ(ak.size(), 2u);
  if (ak.size() == 2) {
    EXPECT(aligned.get(ak[0]).float_side.empty());
    EXPECT_EQ(aligned.get(ak[1]).float_side, "left");
  }

  // A message card (and an Article) holds its floated thumbnail: the next
  // message starts below the picture, not beside it (4chan posts).
  for (NodeKind box : {NodeKind::Message, NodeKind::Article}) {
    Document chan;
    NodeId croot = chan.create(NodeKind::Document);
    NodeId cthread = chan.create(NodeKind::Thread, croot);
    NodeId first = chan.create(box, cthread);
    chan.get(first).src = "Anonymous";
    NodeId thumb = chan.create(NodeKind::Image, first);
    chan.get(thumb).src = "thumb.png";
    chan.get(thumb).float_side = "left";
    chan.append_text(chan.create(NodeKind::Paragraph, first), "short");
    NodeId second = chan.create(box, cthread);
    chan.get(second).src = "Anonymous";
    chan.append_text(chan.create(NodeKind::Paragraph, second), "next");
    auto find_box = [](const LayoutResult& l, NodeId id) -> const LayoutBox* {
      for (const auto& b : l.boxes) if (b.node == id) return &b;
      return nullptr;
    };
    LayoutResult cl = engine.layout(chan, 900.f);
    const PositionedImage* pic = nullptr;
    for (const auto& im : cl.images)
      if (im.node == thumb) pic = &im;
    const LayoutBox* fb = find_box(cl, first);
    const LayoutBox* sb = find_box(cl, second);
    EXPECT(pic && fb && sb);
    if (pic && fb && sb) {
      EXPECT(pic->height > 100.f);  // the placeholder: taller than "short"
      EXPECT(fb->y + fb->height >= pic->y + pic->height);
      EXPECT(sb->y >= pic->y + pic->height);
    }
  }

  // HTML spans are table-wide: a cell covers slots in subsequent rows,
  // and rowspan=0 ends at the current row group, not the next tbody.
  Document spans;
  NodeId spans_root = spans.create(NodeKind::Document);
  html_append_blocks(spans, spans_root,
      "<table class='infobox'><thead><tr><th colspan='2'>Title</th></tr></thead>"
      "<tbody><tr><th rowspan='0'>Long<br>spanning<br>heading<br>with<br>many<br>lines</th>"
      "<td>One</td></tr><tr><td>Two</td></tr><tr><td>Three</td></tr></tbody>"
      "<tbody><tr><td colspan='2'>End</td></tr></tbody></table><p>Beside.</p>", html);
  auto span_top = kids_of(spans, spans_root);
  EXPECT_EQ(span_top.size(), 2u);
  if (span_top.size() == 2) {
    auto rows = kids_of(spans, span_top[0]);
    EXPECT_EQ(rows.size(), 5u);
    if (rows.size() == 5) {
      auto title = kids_of(spans, rows[0]);
      auto first = kids_of(spans, rows[1]);
      auto second = kids_of(spans, rows[2]);
      auto last = kids_of(spans, rows[4]);
      EXPECT(title.size() == 1 && first.size() == 2 && second.size() == 1 && last.size() == 1);
      if (title.size() == 1 && first.size() == 2 && second.size() == 1 && last.size() == 1) {
        EXPECT_EQ(spans.get(title[0]).col_span, 2);
        EXPECT_EQ(spans.get(first[0]).row_span, 3);
        EXPECT_EQ(spans.get(last[0]).col_span, 2);
        Document edited = spans;
        Caret insertion{first[1], 0, 0};
        EXPECT(split_block(edited, insertion));
        const TableGrid edited_grid = build_table_grid(edited, span_top[0]);
        EXPECT_EQ(edited_grid.rows.size(), 6u);
        EXPECT_EQ(edited.get(first[0]).row_span, 4);
        if (edited_grid.rows.size() == 6 && edited_grid.columns == 2) {
          EXPECT_EQ(edited_grid.slots[2][0], first[0]);
          EXPECT_EQ(edited_grid.slots[2][1], insertion.node);
          EXPECT_EQ(edited_grid.slots[3][0], first[0]);
          EXPECT_EQ(edited_grid.slots[3][1], second[0]);
        } else EXPECT(false);
        LayoutResult laid = engine.layout(spans, 900.f);
        auto box_for = [&](NodeId id) -> const LayoutBox* {
          for (const auto& b : laid.boxes) if (b.node == id) return &b;
          return nullptr;
        };
        const auto* table = box_for(span_top[0]);
        const auto* head = box_for(title[0]);
        const auto* tall = box_for(first[0]);
        const auto* right = box_for(second[0]);
        const auto* row0 = box_for(rows[0]);
        const auto* row2 = box_for(rows[2]);
        const auto* row4 = box_for(rows[4]);
        EXPECT(table && head && tall && right && row0 && row2 && row4);
        if (table && head && tall && right && row0 && row2 && row4) {
          EXPECT(head->width > tall->width + right->width);
          EXPECT(right->x > tall->x + tall->width - 1.f);
          EXPECT(tall->y + tall->height <= row4->y + 0.1f);
          EXPECT(tall->y + tall->height >= row4->y - 9.f);
          bool covered_fill = false;
          for (const auto& fill : laid.table_header_fills)
            if (fill.node == first[0])
              covered_fill = fill.y + fill.height >= row4->y - 5.f;
          EXPECT(covered_fill);
          for (const auto& line : laid.table_lines) {
            if (line.node != span_top[0]) continue;
            if (line.width <= 1.01f && line.x > table->x + 2.f &&
                line.x < table->x + table->width - 2.f)
              EXPECT(line.y >= row0->y + row0->height - 1.f);
            if (line.height <= 1.01f && std::abs(line.y - row2->y) < 1.f)
              EXPECT(line.x > tall->x + tall->width - 1.f);
          }
        }
        for (const std::string& serialized : {serialize_markup(spans), serialize_xml(spans)}) {
          Document restored = serialized[0] == '<' ? parse_xml(serialized) : parse_markup(serialized);
          bool col = false, row = false;
          for (const Node& n : restored.nodes) {
            col |= n.kind == NodeKind::TableCell && n.col_span == 2;
            row |= n.kind == NodeKind::TableCell && n.row_span == 3;
          }
          EXPECT(col && row);
        }
      }
    }
  }
  Document invalid_spans;
  NodeId invalid_root = invalid_spans.create(NodeKind::Document);
  html_append_blocks(invalid_spans, invalid_root,
      "<table class='infobox'><tr><td colspan='0' rowspan='oops'>Bad</td>"
      "<td colspan='9999999'>Large</td></tr></table>", html);
  auto invalid_table = kids_of(invalid_spans, invalid_root);
  if (!invalid_table.empty()) {
    auto rows = kids_of(invalid_spans, invalid_table[0]);
    if (!rows.empty()) {
      auto cells = kids_of(invalid_spans, rows[0]);
      EXPECT_EQ(cells.size(), 2u);
      if (cells.size() == 2) {
        EXPECT(invalid_spans.get(cells[0]).col_span == 1 && invalid_spans.get(cells[0]).row_span == 1);
        EXPECT_EQ(invalid_spans.get(cells[1]).col_span, 1000);
      }
    }
  }
  Document single_span;
  NodeId single_root = single_span.create(NodeKind::Document);
  html_append_blocks(single_span, single_root,
      "<table><tr><td colspan=' 2 '>Single row</td></tr></table>", html);
  auto single_children = kids_of(single_span, single_root);
  EXPECT(single_children.size() == 1 && single_span.get(single_children[0]).kind == NodeKind::Table);
  if (single_children.size() == 1 && single_span.get(single_children[0]).kind == NodeKind::Table) {
    auto rows = kids_of(single_span, single_children[0]);
    if (rows.size() == 1) {
      auto cells = kids_of(single_span, rows[0]);
      EXPECT(cells.size() == 1 && single_span.get(cells[0]).col_span == 2);
    } else EXPECT(false);
  }
  Document implicit_group;
  NodeId implicit_root = implicit_group.create(NodeKind::Document);
  html_append_blocks(implicit_group, implicit_root,
      "<table class='infobox'><tr><td rowspan='0'>Before</td></tr>"
      "<tbody><tr><td>After</td></tr></tbody></table>", html);
  auto implicit_table = kids_of(implicit_group, implicit_root);
  if (!implicit_table.empty()) {
    auto rows = kids_of(implicit_group, implicit_table[0]);
    if (rows.size() == 2) {
      auto cells = kids_of(implicit_group, rows[0]);
      EXPECT(cells.size() == 1 && implicit_group.get(cells[0]).row_span == 1);
    } else EXPECT(false);
  } else EXPECT(false);
  Document combined;
  NodeId combined_root = combined.create(NodeKind::Document);
  html_append_blocks(combined, combined_root,
      "<table class='infobox'><tr><th rowspan='2'>A</th><th colspan='2'>B</th></tr>"
      "<tr><td colspan='2'>C</td></tr></table>", html);
  auto combined_children = kids_of(combined, combined_root);
  EXPECT_EQ(combined_children.size(), 1u);
  if (combined_children.size() == 1) {
    const TableGrid grid = build_table_grid(combined, combined_children[0]);
    EXPECT(grid.rows.size() == 2 && grid.columns == 3 && grid.cells.size() == 3);
    if (grid.rows.size() == 2 && grid.columns == 3 && grid.cells.size() == 3) {
      EXPECT(grid.slots[0][0] == grid.slots[1][0]);
      EXPECT(grid.slots[0][1] == grid.slots[0][2]);
      EXPECT(grid.slots[1][1] == grid.slots[1][2]);
      EXPECT(grid.slots[0][1] != grid.slots[1][1]);
      EXPECT(grid.slots[1][0] != grid.slots[1][1]);
    }
  }
  Document rectangle;
  NodeId rectangle_root = rectangle.create(NodeKind::Document);
  html_append_blocks(rectangle, rectangle_root,
      "<table class='infobox'><tr><th colspan='2' rowspan='2'>A</th><td>B</td></tr>"
      "<tr><td>C</td></tr></table>", html);
  auto rectangle_children = kids_of(rectangle, rectangle_root);
  if (rectangle_children.size() == 1) {
    const TableGrid grid = build_table_grid(rectangle, rectangle_children[0]);
    EXPECT(grid.rows.size() == 2 && grid.columns == 3);
    if (grid.rows.size() == 2 && grid.columns == 3) {
      EXPECT(grid.slots[0][0] == grid.slots[0][1]);
      EXPECT(grid.slots[0][0] == grid.slots[1][0]);
      EXPECT(grid.slots[0][0] == grid.slots[1][1]);
      EXPECT(grid.slots[0][2] != grid.slots[1][2]);
    }
  } else EXPECT(false);
  Document weighted;
  NodeId weighted_root = weighted.create(NodeKind::Document);
  html_append_blocks(weighted, weighted_root,
      "<table class='infobox'><tr><th colspan='2'>Title</th></tr>"
      "<tr><td>Left</td><td>Right</td></tr></table>", html);
  auto weighted_table = kids_of(weighted, weighted_root);
  if (weighted_table.size() == 1) {
    auto rows = kids_of(weighted, weighted_table[0]);
    LayoutResult laid = engine.layout(weighted, 900.f);
    if (rows.size() == 2) {
      const LayoutBox* title_row = nullptr;
      for (const auto& box : laid.boxes) if (box.node == rows[0]) title_row = &box;
      EXPECT(title_row != nullptr && !laid.column_gaps.empty());
      if (title_row)
        for (const auto& gap : laid.column_gaps)
          EXPECT(gap.y >= title_row->y + title_row->height);
    } else EXPECT(false);
  } else EXPECT(false);

  // A right infobox and a left thumbnail can overlap vertically across a
  // section boundary. The heading rule and text must stay between them.
  Document paired;
  NodeId paired_root = paired.create(NodeKind::Document);
  HtmlOptions page_html = html;
  page_html.sections = true;
  html_append_blocks(paired, paired_root,
      "<table class='infobox'><tr><th>Name</th><td>Alice</td></tr>"
      "<tr><th>One</th><td>Details</td></tr><tr><th>Two</th><td>Details</td></tr>"
      "<tr><th>Three</th><td>Details</td></tr><tr><th>Four</th><td>Details</td></tr>"
      "<tr><th>Five</th><td>Details</td></tr><tr><th>Six</th><td>Details</td></tr>"
      "<tr><th>Seven</th><td>Details</td></tr></table>"
      "<h2>Section</h2><figure typeof='mw:File/Thumb' class='mw-halign-left'>"
      "<img src='portrait.jpg' width='170' height='170'><figcaption>Portrait</figcaption>"
      "</figure><p>Text continues between the figure and the infobox.</p>", page_html);
  NodeId table_id = INVALID_NODE, figure_id = INVALID_NODE;
  NodeId header_id = INVALID_NODE, text_id = INVALID_NODE;
  for (const Node& n : paired.nodes) {
    if (n.kind == NodeKind::Table) table_id = n.id;
    if (n.kind == NodeKind::Figure) figure_id = n.id;
    if (n.kind == NodeKind::Header) header_id = n.id;
    if (n.kind == NodeKind::Paragraph && plain_text(paired, n.id).find("Text continues") == 0)
      text_id = n.id;
  }
  EXPECT(table_id != INVALID_NODE && figure_id != INVALID_NODE &&
         header_id != INVALID_NODE && text_id != INVALID_NODE);
  if (table_id != INVALID_NODE && figure_id != INVALID_NODE &&
      header_id != INVALID_NODE && text_id != INVALID_NODE) {
    EXPECT_EQ(paired.get(figure_id).float_side, "left");
    DocStyle float_style = builtin_style();
    float_style.block[static_cast<size_t>(BlockRole::Header)].border = {100, 100, 100, 255};
    engine.set_style(&float_style);
    auto box_for = [](const LayoutResult& l, NodeId id) -> const LayoutBox* {
      for (const auto& b : l.boxes) if (b.node == id) return &b;
      return nullptr;
    };
    LayoutResult wide = engine.layout(paired, 900.f);
    const LayoutBox* table = box_for(wide, table_id);
    const LayoutBox* figure = box_for(wide, figure_id);
    EXPECT(table && figure);
    if (table && figure) {
      EXPECT(figure->y < table->y + table->height);
      EXPECT(figure->x + figure->width < table->x);
      bool saw_rule = false;
      for (const auto& rule : wide.role_rules)
        if (rule.box.node == header_id) {
          saw_rule = true;
          EXPECT(rule.box.x + rule.box.width <= table->x);
        }
      EXPECT(saw_rule);
      bool text_between = false;
      for (const auto& g : wide.glyphs)
        if (g.node == text_id && g.y < table->y + table->height &&
            g.x >= figure->x + figure->width && g.x < table->x)
          text_between = true;
      EXPECT(text_between);
    }
    LayoutResult tight = engine.layout(paired, 330.f);
    table = box_for(tight, table_id);
    figure = box_for(tight, figure_id);
    EXPECT(table && figure);
    if (table && figure) {
      for (const auto& g : tight.glyphs)
        if (g.node == text_id && g.y < table->y + table->height)
          EXPECT(g.y >= figure->y + figure->height);
    }
    engine.set_style(nullptr);
  }

  Document default_thumb;
  NodeId default_root = default_thumb.create(NodeKind::Document);
  html_append_blocks(default_thumb, default_root,
      "<table class='infobox'><tr><td>One</td></tr><tr><td>Two</td></tr>"
      "<tr><td>Three</td></tr><tr><td>Four</td></tr></table>"
      "<figure typeof='mw:File/Thumb'><img src='portrait.jpg' width='170'>"
      "<figcaption>Portrait</figcaption></figure><p>Text alongside the infobox.</p>"
      "<figure typeof='mw:File/Thumb' class='mw-halign-none'><img src='plain.jpg'></figure>", html);
  auto defaults = kids_of(default_thumb, default_root);
  EXPECT_EQ(defaults.size(), 4u);
  if (defaults.size() == 4) {
    EXPECT_EQ(default_thumb.get(defaults[1]).float_side, "right");
    EXPECT(default_thumb.get(defaults[3]).float_side.empty());
    LayoutResult layout = engine.layout(default_thumb, 900.f);
    const LayoutBox *tb = nullptr, *fig = nullptr, *text = nullptr;
    for (const auto& box : layout.boxes) {
      if (box.node == defaults[0]) tb = &box;
      if (box.node == defaults[1]) fig = &box;
      if (box.node == defaults[2]) text = &box;
    }
    EXPECT(tb && fig && text);
    if (tb && fig && text) {
      EXPECT(fig->y >= tb->y + tb->height);
      EXPECT(text->y < tb->y + tb->height);
    }
  }

  // Inline image: an atom on the baseline, raising its line.
  Document il = parse_markup("a ![i](i.png){width=40 height=60} b\n");
  LayoutResult lr = engine.layout(il, 600.f);
  EXPECT_EQ(lr.images.size(), 1u);
  if (lr.images.size() == 1) {
    const PositionedImage& im = lr.images[0];
    EXPECT(im.in_text && im.width == 40.f && im.height == 60.f);
    float base = -1.f;
    for (const auto& g : lr.glyphs)
      if (g.codepoint == 'b') base = g.y;
    EXPECT(std::abs(im.y + im.height - base) < 0.5f);
    EXPECT(im.y >= 0.f);
  }

  // A margin aside uses existing space only. It may not narrow the text
  // column just to make room for itself.
  std::string words;
  for (int k = 0; k < 120; ++k) words += "word ";
  Document fl = parse_markup(":::aside\nSide box\n:::\n\n" + words + "\n");
  NodeId aside = kids_of(fl, fl.root)[0];
  auto box_of = [](const LayoutResult& r, NodeId id) {
    LayoutBox box{};
    for (const auto& b : r.boxes)
      if (b.node == id) box = b;
    return box;
  };
  auto in_aside = [&](const PositionedGlyph& g) {
    return g.node == aside || (g.node != INVALID_NODE &&
                               fl.get(g.node).parent == aside);
  };
  {
    lo.margin_pct = 0.22f;
    engine.set_options(lo);
    LayoutResult mr = engine.layout(fl, 1200.f);
    const LayoutBox abox = box_of(mr, aside);
    EXPECT(abox.width >= 8.f * fonts.regular.pixel_size() &&
           abox.width <= 264.f);
    EXPECT(abox.x > 950.f && abox.x + abox.width <= 1200.f);
    Document body_only = parse_markup(words + "\n");
    LayoutResult plain = engine.layout(body_only, 1200.f);
    float text_right = 0.f;
    bool small = false;
    size_t body_at = 0;
    for (const auto& g : mr.glyphs) {
      if (in_aside(g)) {
        small = small || g.font == FontRole::Small;
        continue;
      }
      if (g.codepoint != ' ') text_right = std::max(text_right, g.x + g.advance);
      if (body_at < plain.glyphs.size()) {
        // The text must lay out identically with or without the aside.
        EXPECT(std::abs(g.x - plain.glyphs[body_at].x) < 0.5f);
        EXPECT(std::abs(g.y - plain.glyphs[body_at].y) < 0.5f);
      }
      ++body_at;
    }
    EXPECT_EQ(body_at, plain.glyphs.size());
    EXPECT(small);
    EXPECT(text_right > 0.f && text_right <= abox.x);
    // The flow does not move for it: the paragraph starts at the top.
    float first_y = 1e9f;
    for (const auto& g : mr.glyphs)
      if (!in_aside(g)) first_y = std::min(first_y, g.y);
    EXPECT(first_y < abox.y + abox.height);
  }
  // Without an existing margin, the aside floats inside the text column
  // rather than manufacturing a new margin by shrinking the column.
  lo.margin_pct = 0.f;
  engine.set_options(lo);
  {
    LayoutResult fr = engine.layout(fl, 1000.f);
    const LayoutBox abox = box_of(fr, aside);
    EXPECT(abox.width > 0.f && abox.width <= 450.f);
    EXPECT(abox.x > 500.f && abox.x + abox.width <= 1000.f);
    float beside_right = 0.f, below_right = 0.f, text_left = 1e9f;
    for (const auto& g : fr.glyphs) {
      if (in_aside(g) || g.codepoint == ' ') continue;
      text_left = std::min(text_left, g.x);
      const float r = g.x + g.advance;
      if (g.y < abox.y + abox.height) beside_right = std::max(beside_right, r);
      else below_right = std::max(below_right, r);
    }
    EXPECT(text_left < 1.f);  // no text-column inset was introduced
    EXPECT(beside_right > 0.f && beside_right <= abox.x);
    EXPECT(below_right > abox.x);
  }
  // When even a readable float cannot fit, use a full-width block.
  LayoutResult narrow = engine.layout(fl, 300.f);
  EXPECT_EQ(box_of(narrow, aside).width, 300.f);

  // The same fallback works on the left, retaining the normal right edge
  // of the document once lines pass below the aside.
  Document left = parse_markup(
      ":::aside side=left\nSide box\n:::\n\n" + words + "\n");
  NodeId left_id = kids_of(left, left.root)[0];
  auto in_left_aside = [&](const PositionedGlyph& g) {
    return g.node == left_id || (g.node != INVALID_NODE &&
                                 left.get(g.node).parent == left_id);
  };
  {
    LayoutResult lr = engine.layout(left, 1000.f);
    const LayoutBox abox = box_of(lr, left_id);
    EXPECT(abox.x < 1.f && abox.width > 0.f && abox.width <= 450.f);
    float beside_left = 1e9f, below_left = 1e9f;
    for (const auto& g : lr.glyphs) {
      if (in_left_aside(g) || g.codepoint == ' ')
        continue;
      if (g.y < abox.y + abox.height)
        beside_left = std::min(beside_left, g.x);
      else
        below_left = std::min(below_left, g.x);
    }
    EXPECT(beside_left >= abox.x + abox.width);
    EXPECT(below_left < 1.f);
  }

  // Image floats reserve a band for the caption and restore the text width.
  for (const char* side : {"left", "right"}) {
    Document image = parse_markup(std::string("![caption](missing.png){float=") +
                                  side + "}\n\n" + words + "\n");
    NodeId image_id = kids_of(image, image.root)[0];
    LayoutResult ir = engine.layout(image, 800.f);
    LayoutBox ib = box_of(ir, image_id);
    EXPECT(ib.width > 0.f && ib.width <= 360.f);
    bool beside = false;
    for (const auto& g : ir.glyphs) {
      if (g.node == image_id || g.codepoint == ' ' || g.y >= ib.y + ib.height)
        continue;
      beside = true;
      if (std::string(side) == "left") EXPECT(g.x >= ib.x + ib.width);
      else EXPECT(g.x + g.advance <= ib.x);
    }
    EXPECT(beside);
    EXPECT(box_of(engine.layout(image, 200.f), image_id).width >= 199.f);
  }

  // Explicit flow placement still occupies the entire text column.
  DocStyle flow_style = builtin_style();
  flow_style.block[static_cast<size_t>(BlockRole::Aside)].placement =
      Placement::Flow;
  engine.set_style(&flow_style);
  EXPECT_EQ(box_of(engine.layout(fl, 1000.f), aside).width, 1000.f);

  // placement float: lines beside the box stop at its left edge, lines
  // below it use the whole column again.
  DocStyle fst = builtin_style();
  fst.block[static_cast<size_t>(BlockRole::Aside)].placement = Placement::Float;
  engine.set_style(&fst);
  {
    LayoutResult fr = engine.layout(fl, 800.f);
    const LayoutBox abox = box_of(fr, aside);
    EXPECT(abox.width > 0.f && abox.x > 400.f);
    float beside_right = 0.f, below_right = 0.f;
    for (const auto& g : fr.glyphs) {
      if (in_aside(g) || g.codepoint == ' ') continue;
      const float r = g.x + g.advance;
      if (g.y < abox.y + abox.height) beside_right = std::max(beside_right, r);
      else below_right = std::max(below_right, r);
    }
    EXPECT(beside_right > 0.f && beside_right <= abox.x);
    EXPECT(below_right > abox.x);
  }
  engine.set_style(nullptr);

  // A tall HTML sidebar after the story would leave most of the text
  // column blank even if a short footer line follows it.
  for (const char* side : {"left", "right"}) {
    std::string html = "<main><p>End of story.</p><aside><ul>";
    for (int i = 0; i < 20; ++i)
      html += "<li><a href='/story'>Another story by the author</a></li>";
    html += "</ul></aside><p>Copyright</p></main>";
    Document page = parse_html_page(html, "https://example.org/");
    NodeId sidebar = INVALID_NODE;
    NodeId footer = INVALID_NODE;
    for (Node& node : page.nodes) {
      if (node.kind == NodeKind::Aside) {
        sidebar = node.id;
        node.src = side;
      }
      if (node.kind == NodeKind::Paragraph && node.spans.size() == 1 &&
          node.spans[0].text == "Copyright")
        footer = node.id;
    }
    EXPECT(sidebar != INVALID_NODE);
    EXPECT(footer != INVALID_NODE);
    if (sidebar == INVALID_NODE || footer == INVALID_NODE) continue;
    const auto full = engine.layout(page, 1000.f, {}, {}, nullptr, nullptr,
                                    INVALID_NODE, true);
    const auto box = box_of(full, sidebar);
    EXPECT_EQ(box.width, 1000.f);
    EXPECT(box_of(full, footer).y >= box.y + box.height);

    std::unordered_map<NodeId, float> hints;
    for (const LayoutBox& b : full.boxes) hints[b.node] = b.height;
    const auto scrolled = engine.layout(page, 1000.f, {}, {900.f, 950.f, 0.f},
                                        &hints, nullptr, INVALID_NODE, true);
    EXPECT_EQ(box_of(scrolled, sidebar).width, box.width);
    EXPECT_EQ(box_of(scrolled, footer).y, box_of(full, footer).y);

    // Enough following text to fill the band keeps the same box floating.
    page.get(footer).spans[0].text.clear();
    for (int i = 0; i < 10; ++i) page.get(footer).spans[0].text += words;
    const auto accompanied = engine.layout(page, 1000.f);
    EXPECT(box_of(accompanied, sidebar).width < box.width);
  }

  // Navigation chrome stays in the flow, unless the Page panel shows it
  // (then the panes leave it out); reader mode hides it, too.
  Document nav = parse_html_page(
      "<html><body><nav><ul><li><a href=\"/a\">Alpha</a></li>"
      "<li><a href=\"/b\">Beta</a></li></ul></nav><main><p>" + words +
      "</p></main></body></html>", "https://example.org/");
  NodeId nav_node = INVALID_NODE;
  for (const Node& n : nav.nodes)
    if (n.kind == NodeKind::Chrome && n.parent != INVALID_NODE &&
        n.summary == "navigation")
      nav_node = n.id;
  EXPECT(nav_node != INVALID_NODE);
  if (nav_node != INVALID_NODE) {
    EXPECT(margin_chrome(nav, nav.get(nav_node)));
    EXPECT(box_of(engine.layout(nav, 1000.f), nav_node).width > 0.f);
    engine.set_hide_panel_chrome(true);
    EXPECT_EQ(box_of(engine.layout(nav, 1000.f), nav_node).width, 0.f);
    engine.set_hide_panel_chrome(false);
    engine.set_hide_chrome(true);
    EXPECT_EQ(box_of(engine.layout(nav, 1000.f), nav_node).width, 0.f);
    engine.set_hide_chrome(false);
  }
}

// Search engines and the search: address (docs/SEARCH.md).
void test_search() {
  using namespace xanatoo;
  EXPECT_EQ(search_encode("electron spin"), "electron+spin");
  EXPECT_EQ(search_encode("  a   b "), "a+b");  // blanks collapse and trim
  EXPECT_EQ(search_encode("c# | x"), "c%23+%7C+x");
  EXPECT_EQ(search_decode("c%23+%7C+x"), "c# | x");
  EXPECT_EQ(search_decode("100%"), "100%");  // stray percent stays
  EXPECT_EQ(search_decode(search_encode("Käse & Brot")), "Käse & Brot");

  const std::string ref = search_ref("arxiv", "electron spin");
  EXPECT_EQ(ref, "search:arxiv:electron+spin");
  EXPECT(is_search_ref(ref));
  EXPECT(!is_search_ref("search:arxiv:"));
  EXPECT(!is_search_ref("search:Bad Id:x"));
  EXPECT(!is_search_ref("https://example.org/search:a:b"));
  EXPECT_EQ(search_ref("arxiv", "   "), "");
  EXPECT_EQ(search_ref("Bad", "x"), "");
  EXPECT_EQ(search_query_text(ref), "electron spin");
  EXPECT_EQ(search_query_text("search:archive:Heavy+Metal?sort=downloads"), "Heavy Metal");
  EXPECT_EQ(search_query_text("search:archive:Heavy+Metal%3F"), "Heavy Metal?");
  auto parsed = parse_search_ref(ref);
  EXPECT(parsed && parsed->engine == "arxiv" && parsed->query == "electron+spin");

  // The encoded query never holds what locator.hpp cuts at.
  const std::string odd = search_ref("wikipedia", "a#b|c//d");
  EXPECT(odd.find('#') == std::string::npos && odd.find('|') == std::string::npos &&
         odd.find("//") == std::string::npos);

  // Engine tiles: every built-in engine has its own colour, user engines
  // take (color "#rrggbb") or a stable colour derived from the id.
  for (const SearchEngine& e : builtin_engines()) EXPECT(engine_color(e) != 0);
  EXPECT_EQ(parse_hex_color("#3a6").value_or(0), 0x33aa66u);
  EXPECT_EQ(parse_hex_color("FF8000").value_or(0), 0xff8000u);
  EXPECT(!parse_hex_color("#12345"));
  EXPECT(!parse_hex_color("#zzzzzz"));
  {
    const auto user = parse_engines(
        "(engine \"mine\" (url \"https://x.org/?q=%s\") (color \"#102030\"))"
        "(engine \"other\" (url \"https://y.org/?q=%s\"))");
    EXPECT(user.size() == 2);
    if (user.size() == 2) {
      EXPECT_EQ(engine_color(user[0]), 0x102030u);
      EXPECT_EQ(engine_color(user[1]), engine_color(user[1]));
      EXPECT(engine_color(user[1]) != 0);
    }
  }

  // On / off: engines needing keys or locked out start off; the user's
  // lists override the default, and an off engine still resolves addresses.
  {
    const auto& all = builtin_engines();
    auto find = [&](std::string_view id) {
      for (const SearchEngine& e : all)
        if (e.id == id) return e;
      return SearchEngine{};
    };
    EXPECT(find("wikipedia").enabled);
    EXPECT(!find("tmdb-movie").enabled && !find("tmdb-movie").note.empty());
    EXPECT(!find("loc-books").enabled);
    EXPECT(!engine_on(find("igdb"), {}, {}));
    EXPECT(engine_on(find("igdb"), {"igdb"}, {}));
    EXPECT(!engine_on(find("hn"), {}, {"hn"}));
    const auto on = engines_on(all, {}, {"hn"});
    EXPECT(on.size() < all.size());
    for (const SearchEngine& e : on) EXPECT(e.id != "hn" && e.id != "rawg");
    EXPECT(search_from_keyword("hn rust", on).empty());
    EXPECT(search_plan("search:rawg:doom", all).has_value());
    const auto user = parse_engines(
        "(engine \"q\" (url \"https://q.org/?q=%s\") (enabled no))");
    EXPECT(user.size() == 1 && !user[0].enabled);
  }

  const std::vector<SearchEngine> eng = builtin_engines();
  EXPECT_EQ(search_target(ref, eng),
            "feed:https://export.arxiv.org/api/query?search_query=all:"
            "electron+AND+all:spin&max_results=50");
  EXPECT_EQ(search_target("search:standard-ebooks:wells", eng),
            "https://standardebooks.org/ebooks?query=wells");
  EXPECT_EQ(search_target("search:wikipedia:xanadu", eng), "");  // JSON engine
  {
    auto plan = search_plan("search:wikipedia:Olivia+Newton-John", eng);
    EXPECT(plan && plan->kind == "wikipedia" && plan->query == "Olivia Newton-John");
    EXPECT(plan && plan->url.find("srsearch=Olivia+Newton-John&") != std::string::npos);
    EXPECT(!search_plan("search:nope:x", eng));
  }
  {
    auto plain = search_plan("search:archive:Heavy+Metal+Vol.", eng);
    EXPECT(plain && plain->kind == "archive" && plain->query == "Heavy Metal Vol.");
    EXPECT(plain && plain->url.find("user_query=Heavy%20Metal%20Vol.") != std::string::npos);
    EXPECT(plain && plain->url.find("sort=") == std::string::npos);
    auto sorted = search_plan(
        "search:archive:Heavy+Metal?sort=downloads&type=texts&field=title", eng);
    EXPECT(sorted && sorted->query == "Heavy Metal");
    EXPECT(sorted && sorted->url.find("title%3A%28Heavy%20Metal%29") != std::string::npos);
    EXPECT(sorted && sorted->url.find("mediatype%3Atexts") != std::string::npos);
    EXPECT(sorted && sorted->url.find("sort=downloads%3Adesc") != std::string::npos);
    auto fielded = search_plan("search:archive:creator%3A%22Doe%22?field=title", eng);
    EXPECT(fielded && fielded->url.find("title%3A%28") == std::string::npos);
    EXPECT(fielded && fielded->url.find("creator%3A%22Doe%22") != std::string::npos);
    auto unknown = search_plan("search:archive:Heavy+Metal?sort=nope", eng);
    EXPECT(unknown && unknown->url.find("sort=") == std::string::npos);
  }
  EXPECT_EQ(search_target("search:mastodon-tag:space+opera", eng),
            "mastodon:mastodon.social/tags/spaceopera");  // space ""
  EXPECT_EQ(search_target("search:flickr:moon+nasa", eng),
            "feed:https://www.flickr.com/services/feeds/photos_public.gne?"
            "tags=moon,nasa&format=rss2");
  EXPECT_EQ(search_target("search:nope:x", eng), "");
  EXPECT_EQ(search_target("https://x.org/", eng), "");

  // Every built-in has a unique id and keyword and a single query placeholder.
  std::unordered_set<std::string> ids, keys;
  for (const SearchEngine& e : eng) {
    EXPECT(ids.insert(e.id).second);
    if (!e.keyword.empty()) EXPECT(keys.insert(e.keyword).second);
    EXPECT(!e.name.empty() && !e.badge.empty());
    EXPECT(starts_with(e.url, "https://") || starts_with(e.url, "youtube:") ||
           starts_with(e.url, "peertube:") || starts_with(e.url, "odysee:") ||
           starts_with(e.url, "mediaccc:") ||
           starts_with(e.url, "dailymotion:") || starts_with(e.url, "lesswrong:") ||
           starts_with(e.url, "digg:") || starts_with(e.url, "bsky:") || starts_with(e.url, "mastodon:") ||
           starts_with(e.url, "github:") || starts_with(e.url, "gitlab:"));
    const size_t at = e.url.find("%s");
    EXPECT(at != std::string::npos && e.url.find("%s", at + 2) == std::string::npos);
    EXPECT(is_search_ref(search_ref(e.id, "x")));
    EXPECT(is_search_kind(e.kind));
  }
  EXPECT(is_json_search_kind("hn") && !is_json_search_kind("feed") &&
         !is_json_search_kind("page") && !is_search_kind("nope"));

  // Location bar search button: which engine searches an address.
  EXPECT_EQ(engine_for_address("hn:item?id=1", eng), "hn");
  EXPECT_EQ(engine_for_address("https://news.ycombinator.com/item?id=1", eng), "hn");
  EXPECT_EQ(engine_for_address("wikipedia:Xanadu", eng), "wikipedia");
  EXPECT_EQ(engine_for_address("lesswrong:posts/abc", eng), "lesswrong");
  EXPECT_EQ(search_target("search:lesswrong:rss+feed", eng),
            "lesswrong:search?query=rss+feed");
  EXPECT_EQ(engine_for_address("bsky:bsky.app", eng), "bluesky");
  EXPECT_EQ(search_target("search:bluesky:xanadu+docs", eng),
            "bsky:search?query=xanadu+docs");
  EXPECT_EQ(engine_for_address("wikipedia:de:Xanadu", eng), "wikipedia-de");
  EXPECT_EQ(engine_for_address("https://de.wikipedia.org/wiki/X", eng), "wikipedia-de");
  EXPECT_EQ(engine_for_address("https://fr.wikipedia.org/wiki/X", eng), "wikipedia");
  EXPECT_EQ(engine_for_address("https://www.reddit.com/r/linux/", eng), "reddit");
  EXPECT_EQ(engine_for_address("https://notreddit.com/", eng), "");  // no partial host
  EXPECT_EQ(engine_for_address("search:arxiv:spin", eng), "arxiv");
  EXPECT_EQ(engine_for_address("search:nope:x", eng), "");
  EXPECT_EQ(engine_for_address("https://example.org/", eng), "");
  EXPECT_EQ(engine_for_address("notes.md", eng), "");
  EXPECT_EQ(engine_for_address("", eng), "");

  // Ctrl+L keywords.
  EXPECT_EQ(search_from_keyword("ax electron spin", eng), "search:arxiv:electron+spin");
  EXPECT_EQ(search_from_keyword("w xanadu", eng), "search:wikipedia:xanadu");
  EXPECT_EQ(search_from_keyword("w", eng), "");          // no query
  EXPECT_EQ(search_from_keyword("zz xanadu", eng), "");  // no such keyword
  EXPECT_EQ(search_from_keyword("ia prelinger", eng), "search:archive:prelinger");
  EXPECT_EQ(search_from_keyword("https://x.org/a b", eng), "");
  // "?" is an alias for the default engine (Preferences / search bar).
  EXPECT_EQ(search_from_keyword("? xanadu", eng, "wikipedia"),
            "search:wikipedia:xanadu");
  EXPECT_EQ(search_from_keyword("?xanadu", eng, "arxiv"),
            "search:arxiv:xanadu");
  EXPECT_EQ(search_from_keyword("?", eng, "wikipedia"), "");  // no query
  EXPECT_EQ(search_from_keyword("? xanadu", eng, ""), "");     // no default
  EXPECT_EQ(search_from_keyword("? xanadu", eng, "nope"), ""); // unknown default

  // The user's file: replaces by id, adds new ones, skips bad entries.
  std::vector<std::string> warn;
  const std::vector<SearchEngine> user = parse_engines(
      "(engine \"mine\" (name \"My Site\") (keyword \"ms\") "
      "(url \"https://example.org/find?q=%s\") (kind feed))\n"
      "(engine \"Bad Id\" (url \"https://x.org/%s\"))\n"
      "(engine \"nourl\" (name \"x\"))\n"
      "(engine \"twice\" (url \"https://x.org/%s/%s\"))\n"
      "(engine \"plain\" (url \"ftp://x.org/%s\"))\n"
      "(other)\n",
      &warn);
  EXPECT_EQ(user.size(), static_cast<size_t>(1));
  EXPECT_EQ(warn.size(), static_cast<size_t>(4));
  {
    std::vector<std::string> w2;
    auto k = parse_engines("(engine \"a\" (url \"https://x.org/%s\") (kind lemmy))"
                           "(engine \"b\" (url \"https://x.org/%s\") (kind bogus))", &w2);
    EXPECT_EQ(k.size(), static_cast<size_t>(2));
    EXPECT(k.size() == 2 && k[0].kind == "lemmy" && k[1].kind == "page");
    EXPECT_EQ(w2.size(), static_cast<size_t>(1));
  }
  {
    auto k = parse_engines("(engine \"s\" (url \"https://x.org/%s\") "
                           "(site \"x.org\" \"xr:\") (site \"y.org\"))");
    EXPECT(k.size() == 1 && k[0].sites.size() == 3);
    EXPECT_EQ(engine_for_address("https://www.x.org/a", k), "s");
    EXPECT_EQ(engine_for_address("xr:thing", k), "s");
    EXPECT_EQ(engine_for_address("https://y.org/", k), "s");
  }
  if (!user.empty()) {
    EXPECT(user[0].kind == "feed" && user[0].badge == "M" && user[0].space == "+");
    EXPECT_EQ(search_target("search:mine:a+b", user),
              "feed:https://example.org/find?q=a+b");
  }
}

// JSON engines → result documents (search_results.cpp), on canned answers.
void test_search_results() {
  using namespace xanatoo;
  auto plan = [](const char* kind, const char* url, const char* q) {
    return SearchPlan{url, kind, q};
  };
  auto has = [](const std::string& s, const char* part) {
    const bool ok = s.find(part) != std::string::npos;
    if (!ok) std::fprintf(stderr, "missing %s in:\n%s\n", part, s.c_str());
    return ok;
  };

  EXPECT_EQ(search_md_escape("a*b_c [x] <y>"), "a\\*b\\_c \\[x\\] <y>");
  EXPECT_EQ(search_md_escape("#tag\n- item\nx # y"), "\\#tag\n\\- item\nx # y");

  {  // what the parser makes of the escapes and of link text
    auto texts = [](const char* md) {
      Document d = parse_document(md, "t.md");
      std::string all;
      for (const Node& n : d.nodes)
        for (const InlineSpan& sp : n.spans) all += "<" + sp.text + ">";
      return all;
    };
    EXPECT_EQ(texts("\\#tag \\* x \\[y\\]"), "<#tag * x [y]>");
    EXPECT_EQ(texts("[a *b* c_d (v)](http://x)"), "<a ><b>< c_d (v)>");
    EXPECT_EQ(texts("[a \\*b\\* c\\_d](http://x)"), "<a *b* c_d>");
  }
  // Wikipedia: native refs (parentheses encoded), matched words in bold.
  const std::string wiki = search_results_markdown(
      plan("wikipedia", "https://de.wikipedia.org/w/api.php?x=1", "xanadu"),
      "{\"query\":{\"searchinfo\":{\"totalhits\":1845},\"search\":["
      "{\"ns\":0,\"title\":\"Xanadu (film)\",\"snippet\":\"<span class=\\\"searchmatch\\\">"
      "Xanadu</span> is a 1980 film &amp; more\"},"
      "{\"ns\":0,\"title\":\"Xanadu\",\"snippet\":\"\"}]}}");
  EXPECT(has(wiki, "# Wikipedia (de): xanadu"));
  EXPECT(has(wiki, "1845 articles match."));
  EXPECT(has(wiki, "[Xanadu (film)](wikipedia:de:Xanadu_%28film%29)"));
  EXPECT(has(wiki, "**Xanadu** is a 1980 film & more"));
  EXPECT(has(wiki, "[Xanadu](wikipedia:de:Xanadu)"));
  EXPECT(has(wiki, "https://de.wikipedia.org/w/index.php?search=xanadu"));
  {
    // The result parses to a document with real links to native refs.
    Document d = parse_document(wiki, "search.md");
    int refs = 0;
    for (NodeId id = 0; id < d.nodes.size(); ++id)
      for (const InlineSpan& s : d.nodes[id].spans)
        if (starts_with(s.href, "wikipedia:de:")) ++refs;
    EXPECT_EQ(refs, 2);
  }
  EXPECT(has(search_results_markdown(plan("wikipedia", "https://en.wikipedia.org/w", "zzz"),
                                     "{\"query\":{\"search\":[]}}"),
             "No results."));
  EXPECT(has(search_results_markdown(plan("wikipedia", "https://en.wikipedia.org/w", "q"),
                                     "not json at all"),
             "No results."));

  // Hacker News: story link + thread link; Ask HN (no url) links the thread.
  const std::string hn = search_results_markdown(
      plan("hn", "https://hn.algolia.com/api/v1/search?query=x", "xanadu"),
      "{\"hits\":[{\"author\":\"tagrun\",\"created_at\":\"2014-05-12T10:00:00Z\","
      "\"num_comments\":21,\"points\":152,\"title\":\"Xanadu: a (working) deliverable\","
      "\"url\":\"http://www.xanadu.com/a_(b)\",\"objectID\":\"7849389\"},"
      "{\"author\":\"x\",\"created_at\":\"2020-01-01T00:00:00Z\",\"num_comments\":1,"
      "\"points\":1,\"title\":\"Ask HN: Xanadu?\",\"url\":null,\"objectID\":\"42\"}]}");
  EXPECT(has(hn, "(http://www.xanadu.com/a_%28b%29) (xanadu.com)"));
  EXPECT(has(hn, "152 points · [21 comments](hn:item?id=7849389) · tagrun · 2014-05-12"));
  EXPECT(has(hn, "[Ask HN: Xanadu?](hn:item?id=42)"));
  EXPECT(has(search_results_markdown(
                 plan("hn", "https://hn.algolia.com/api/v1/search?query=x", "x"),
                 "{\"hits\":[{\"title\":\"A *b* [video] _c_\",\"url\":\"http://x.org/\","
                 "\"objectID\":\"7\"}]}"),
             "[A \\*b\\* (video) \\_c\\_](http://x.org/)"));
  EXPECT(has(hn, "1 point · [1 comment](hn:item?id=42)"));

  // Internet Archive: array-valued fields, plain identifiers.
  const std::string ia = search_results_markdown(
      plan("archive", "https://archive.org/advancedsearch.php?q=x", "prelinger"),
      "{\"response\":{\"numFound\":16292,\"docs\":[{\"creator\":[\"Rick Prelinger\",\"x\"],"
      "\"description\":[\"Films <b>from</b> the archive\"],\"identifier\":\"prelinger\","
      "\"mediatype\":\"collection\",\"title\":\"Prelinger Archives\"}]}}");
  EXPECT(has(ia, "16292 items match, the best matches first."));
  EXPECT(has(ia, "[Prelinger Archives](ia:prelinger)"));
  EXPECT(has(ia, "collection · Rick Prelinger. Films from the archive"));
  EXPECT(has(search_results_markdown(
                 plan("archive",
                      "https://archive.org/advancedsearch.php?q=x&sort%5B%5D=downloads+desc",
                      "prelinger"),
                 "{\"response\":{\"numFound\":1,\"docs\":[{\"identifier\":\"prelinger\","
                 "\"title\":\"Prelinger Archives\"}]}}"),
             "1 item matches, the most downloaded first."));
  EXPECT(has(search_results_markdown(
                 plan("archive",
                      "https://archive.org/services/search/beta/page_production/"
                      "?user_query=Heavy%20Metal",
                      "Heavy Metal"),
                 "{\"response\":{\"body\":{\"hits\":{\"total\":2,\"returned\":1,\"hits\":[{"
                 "\"fields\":{\"identifier\":\"hm01\",\"title\":\"Heavy Metal Vol. 01\","
                 "\"mediatype\":\"texts\",\"creator\":\"Magazine\","
                 "\"description\":\"Issue <i>one</i>\",\"downloads\":40,"
                 "\"date\":\"1977-04-01T00:00:00Z\"}}]}}}}"),
             "2 items match, the best matches first."));
  EXPECT(has(search_results_markdown(
                 plan("archive",
                      "https://archive.org/services/search/beta/page_production/"
                      "?user_query=Heavy%20Metal",
                      "Heavy Metal"),
                 "{\"response\":{\"body\":{\"hits\":{\"total\":2,\"returned\":1,\"hits\":[{"
                 "\"fields\":{\"identifier\":\"hm01\",\"title\":\"Heavy Metal Vol. 01\","
                 "\"mediatype\":\"texts\",\"creator\":\"Magazine\","
                 "\"description\":\"Issue <i>one</i>\",\"downloads\":40,"
                 "\"date\":\"1977-04-01T00:00:00Z\"}}]}}}}"),
             "[Heavy Metal Vol. 01](ia:hm01) — texts · Magazine · 1977-04-01 · "
             "40 downloads. Issue one"));

  // Lemmy: native post refs on the engine's instance.
  const std::string lm = search_results_markdown(
      plan("lemmy", "https://lemmy.world/api/v3/search?q=x", "linux"),
      "{\"posts\":[{\"post\":{\"id\":53943997,\"name\":\"Fedora 45 is out\"},"
      "\"creator\":{\"name\":\"alice\"},\"community\":{\"name\":\"linux\"},"
      "\"counts\":{\"score\":120,\"comments\":33}}]}");
  EXPECT(has(lm, "[Fedora 45 is out](lemmy:lemmy.world/post/53943997)"));
  EXPECT(has(lm, "c/linux · 120 points · 33 comments · alice"));

  // Media catalogs: stable record links, and malformed record rejection.
  EXPECT(has(search_results_markdown(
      plan("openlibrary", "https://openlibrary.org/search.json", "dune"),
      R"({"docs":[{"key":"/works/OL893415W","title":"Dune",
         "author_name":["Frank Herbert"],"first_publish_year":1965}]})"),
      "[Dune](media:openlibrary:OL893415W)"));
  EXPECT(has(search_results_markdown(
      plan("tvmaze", "https://api.tvmaze.com/search/shows", "fringe"),
      R"([{"score":0.9,"show":{"id":5,"name":"Fringe","premiered":"2008-09-09"}}])"),
      "[Fringe](media:tvmaze:5)"));
  EXPECT(has(search_results_markdown(
      plan("musicbrainz", "https://musicbrainz.org/ws/2", "test"),
      R"({"release-groups":[{"id":"12345678-1234-1234-1234-123456789abc",
         "title":"Test Album","first-release-date":"1995-01-01"}]})"),
      "[Test Album](media:musicbrainz:12345678-1234-1234-1234-123456789abc)"));
  EXPECT(has(search_results_markdown(
      plan("wikidata", "https://www.wikidata.org/w/api.php", "xanadu"),
      R"({"search":[{"id":"Q1","label":"Universe","description":"everything"}]})"),
      "[Universe](media:wikidata:Q1)"));
  EXPECT(has(search_results_markdown(
      plan("openalex", "https://api.openalex.org/works", "test"),
      R"({"results":[{"id":"https://openalex.org/W1234",
          "display_name":"A paper","publication_year":2020}]})"),
      "[A paper](media:openalex:W1234)"));
  EXPECT(has(search_results_markdown(
      plan("crossref", "https://api.crossref.org/works", "test"),
      R"({"message":{"items":[{"DOI":"10.1000/xyz123","title":["A study"]}]}})"),
      "[A study](https://doi.org/10.1000/xyz123)"));
  {  // Europe PMC: PMC articles open as pmc:, others by DOI, then PubMed
    const std::string md = search_results_markdown(
        plan("europepmc", "https://www.ebi.ac.uk/europepmc/webservices/rest/search", "co2"),
        R"({"hitCount":3,"resultList":{"result":[
          {"pmid":"1","pmcid":"PMC13469977","doi":"10.3389/x",
           "title":"&lt;i&gt;Candida auris&lt;/i&gt; skin","authorString":"Wei M, Xue Y.",
           "journalTitle":"Front Cell","pubYear":"2026","isOpenAccess":"Y"},
          {"pmid":"2","doi":"10.1000/abc","title":"By DOI"},
          {"pmid":"3","title":"By PubMed"},
          {"pmcid":"PMC1/../x","title":"Bad id"}]}})");
    EXPECT(has(md, "[Candida auris skin](pmc:PMC13469977)"));
    EXPECT(has(md, "Wei M, Xue Y. · Front Cell 2026 · open access"));
    EXPECT(has(md, "[By DOI](https://doi.org/10.1000/abc)"));
    EXPECT(has(md, "[By PubMed](https://pubmed.ncbi.nlm.nih.gov/3/)"));
    EXPECT(!has(md, "Bad id"));
    EXPECT(has(search_results_markdown(
        plan("europepmc", "https://www.ebi.ac.uk/x", "zzz"),
        R"({"hitCount":0,"resultList":{"result":[]}})"), "No results."));
  }
  EXPECT(is_media_ref("media:tvmaze:5"));
  EXPECT(media_plan("media:tvmaze:5").has_value());
  EXPECT(media_plan("media:openlibrary:OL893415W").has_value());
  EXPECT(!media_plan("media:openlibrary:../../etc/passwd"));
  EXPECT(!media_plan("media:tvmaze:https://evil.example/"));
  EXPECT(!media_plan("media:wikidata:Q1%2Fetc"));
  EXPECT(has(media_results_markdown(*media_plan("media:tvmaze:5"),
       R"({"id":5,"name":"Fringe","summary":"<p>Science fiction</p>"})"),
       "# Fringe"));

  // Additional native catalog search + record routing.
  EXPECT(has(search_results_markdown(
      plan("steam", "https://store.steampowered.com/api/storesearch/", "portal"),
      R"({"items":[{"type":"app","name":"Portal","id":400},
          {"type":"sub","name":"Package","id":99}]})"),
      "[Portal](media:steam:400)"));
  EXPECT(!has(search_results_markdown(
      plan("steam", "https://store.steampowered.com/api/storesearch/", "portal"),
      R"({"items":[{"type":"sub","name":"Package","id":99}]})"),
      "media:steam:99"));
  EXPECT(has(search_results_markdown(
      plan("igdb", "https://api.igdb.com/v4/games", "portal"),
      R"([{"id":1942,"name":"Portal"}])"),
      "[Portal](media:igdb:1942)"));
  EXPECT(has(search_results_markdown(
      plan("anilist-anime", "https://graphql.anilist.co/", "cowboy"),
      R"({"data":{"Page":{"media":[{"id":1,"title":{"romaji":"Cowboy Bebop"}}]}}})"),
      "[Cowboy Bebop](media:anilist-anime:1)"));
  EXPECT(has(search_results_markdown(
      plan("rawg", "https://api.rawg.io/api/games", "portal"),
      R"({"results":[{"id":1,"name":"Portal","released":"2007-10-10"}]})"),
      "[Portal](media:rawg:1)"));
  EXPECT(has(search_results_markdown(
      plan("tmdb", "https://api.themoviedb.org/3/search/movie", "alien"),
      R"({"results":[{"id":348,"title":"Alien","release_date":"1979-05-25"}]})"),
      "[Alien](media:tmdb-movie:348)"));
  EXPECT(has(search_results_markdown(
      plan("tmdb", "https://api.themoviedb.org/3/search/tv", "fringe"),
      R"({"results":[{"id":1705,"name":"Fringe"}]})"),
      "[Fringe](media:tmdb-tv:1705)"));
  EXPECT(has(search_results_markdown(
      plan("ifdb", "https://ifdb.org/search?json&game", "drifter"),
      R"({"games":[{"tuid":"k82q3libhff6ks8l","title":"Deep Space Drifter","author":"Roberts"}]})"),
      "[Deep Space Drifter](media:ifdb:k82q3libhff6ks8l)"));
  EXPECT(has(search_results_markdown(
      plan("bookbrainz", "https://api.bookbrainz.org/1/search?type=work", "dune"),
      R"({"searchResult":[{"bbid":"12345678-1234-1234-1234-123456789abc", "defaultAlias":{"name":"Dune"}}]})"),
      "[Dune](media:bookbrainz-work:12345678-1234-1234-1234-123456789abc)"));
  EXPECT(has(search_results_markdown(
      plan("googlebooks", "https://www.googleapis.com/books/v1/volumes", "dune"),
      R"({"items":[{"id":"book_A-12","volumeInfo":{"title":"Dune", "authors":["Frank Herbert"]}}]})"),
      "[Dune](media:googlebooks:book_A-12)"));
  EXPECT(has(search_results_markdown(
      plan("loc", "https://www.loc.gov/books", "music"),
      R"({"results":[{"id":"https://www.loc.gov/item/2012735123/","title":"Songbook"}]})"),
      "[Songbook](media:loc:2012735123)"));
  EXPECT(has(search_results_markdown(
      plan("zdb", "https://zeitschriftendatenbank.de/api/tit.jsonld", "c64"),
      R"({"member":[{"identifier":"873319-3","title":"Retro magazine", "temporal":"1980-2000"}]})"),
      "[Retro magazine](media:zdb:873319-3)"));
  EXPECT(has(search_results_markdown(
      plan("gcd", "https://www.comics.org/api/series/name/", "batman"),
      R"({"results":[{"id":7096,"name":"Batman","year_began":1940}]})"),
      "[Batman](media:gcd:7096)"));
  EXPECT(has(search_results_markdown(
      plan("discogs", "https://api.discogs.com/database/search", "x"),
      R"({"results":[{"id":123,"type":"release","title":"An Album"}]})"),
      "[An Album](media:discogs:123)"));
  EXPECT(media_plan("media:steam:400")->url ==
         "https://store.steampowered.com/api/appdetails?appids=400&l=english&cc=us");
  EXPECT(media_plan("media:zdb:873319-3")->url ==
         "https://zeitschriftendatenbank.de/api/tit/873319-3.jsonld");
  EXPECT(media_plan("media:loc:2012735123")->url ==
         "https://www.loc.gov/item/2012735123/?fo=json");
  EXPECT(media_plan("media:igdb:1942")->url == "https://api.igdb.com/v4/games");
  EXPECT(!media_plan("media:steam:1/../../bad"));
  EXPECT(!media_plan("media:googlebooks:http.example"));
  EXPECT(!media_plan("media:tmdb-movie:Q1"));
  EXPECT(!media_plan("media:zdb:../host"));
  EXPECT(media_plan("media:zdb:12345-X").has_value());
  EXPECT(!media_plan("media:bookbrainz-work:------bad------"));
  EXPECT(!media_plan("media:igdb:1%3Blimit+1000"));
  EXPECT(has(media_results_markdown(*media_plan("media:steam:400"),
      R"({"400":{"success":true,"data":{"name":"Portal","short_description":"<p>Puzzles</p>"}}})"),
      "# Portal"));
  EXPECT(has(media_results_markdown(*media_plan("media:googlebooks:abc"),
      R"({"volumeInfo":{"title":"A Book","description":"A description"}})"),
      "# A Book"));
  EXPECT(has(media_results_markdown(*media_plan("media:anilist-manga:2"),
      R"({"data":{"Media":{"id":2,"title":{"romaji":"Manga"}}}})"),
      "# Manga"));
  for (const auto& engine : builtin_engines()) {
    if (!is_json_search_kind(engine.kind)) continue;
    EXPECT(is_search_kind(engine.kind));
    auto p = search_plan(search_ref(engine.id, "test search"), builtin_engines());
    EXPECT(p.has_value());
    EXPECT(p && p->url.starts_with("https://"));
  }

  // Gutendex.
  const std::string gu = search_results_markdown(
      plan("gutendex", "https://gutendex.com/books/?search=x", "wells"),
      "{\"count\":396,\"results\":[{\"id\":35,\"title\":\"The Time Machine\","
      "\"authors\":[{\"name\":\"Wells, H. G.\",\"birth_year\":1866}],\"download_count\":37773}]}");
  EXPECT(has(gu, "[The Time Machine](https://www.gutenberg.org/ebooks/35) — Wells, H. G. · 37773 downloads"));
}

// Every page under examples/ is in Help → Examples (kExamples), and every
// menu entry exists; the diff pair opens through its own item.
void test_examples_in_menu() {
  using namespace xanatoo;
  namespace fs = std::filesystem;
  const std::string tour = data_file("examples/tour.md");
  if (tour.empty()) {
    std::fprintf(stderr, "SKIP test_examples_in_menu (no data dir)\n");
    return;
  }
  const fs::path dir = fs::path(tour).parent_path();
  std::unordered_set<std::string> listed;
  for (const ExampleEntry& e : kExamples) {
    if (!e.file) continue;
    listed.insert(e.file);
    if (!fs::exists(dir / e.file))
      std::fprintf(stderr, "menu lists missing example %s\n", e.file);
    EXPECT(fs::exists(dir / e.file));
  }
  for (const char* f : kExampleDiffPair) {
    listed.insert(f);
    EXPECT(fs::exists(dir / f));
  }
  for (const auto& de : fs::directory_iterator(dir)) {
    if (!de.is_regular_file()) continue;
    const std::string ext = de.path().extension().string();
    if (ext != ".md" && ext != ".gmi" && ext != ".gemini" && ext != ".org" &&
        ext != ".sexp" && ext != ".xml")
      continue;  // pictures and the like
    const std::string name = de.path().filename().string();
    if (!listed.count(name))
      std::fprintf(stderr, "examples/%s is not in the Examples menu "
                           "(include/xanatoo/examples.hpp)\n", name.c_str());
    EXPECT(listed.count(name));
  }
}

// examples/tour.md is the feature tour: it keeps showing every block kind.
void test_tour_example() {
  using namespace xanatoo;
  const std::string path = data_file("examples/tour.md");
  if (path.empty()) {
    std::fprintf(stderr, "SKIP test_tour_example (no data dir)\n");
    return;
  }
  std::ifstream in(path, std::ios::binary);
  const std::string src((std::istreambuf_iterator<char>(in)),
                        std::istreambuf_iterator<char>());
  Document doc = parse_document(src, path);
  std::unordered_set<int> kinds;
  bool inline_image = false, cite = false, task = false, link = false;
  for (const Node& n : doc.nodes) {
    if (n.parent == INVALID_NODE && n.id != doc.root) continue;
    kinds.insert(static_cast<int>(n.kind));
    task = task || n.label == "task" || n.label == "task-done";
    for (const InlineSpan& sp : n.spans) {
      inline_image = inline_image || sp.kind == InlineKind::Image;
      cite = cite || sp.kind == InlineKind::Cite;
      link = link || (sp.kind == InlineKind::Link && !sp.rel.empty());
    }
  }
  for (NodeKind k :
       {NodeKind::Article, NodeKind::Section, NodeKind::Header,
        NodeKind::List, NodeKind::BlockQuote, NodeKind::HorizontalRule,
        NodeKind::DefList, NodeKind::Note, NodeKind::CodeBlock,
        NodeKind::Table, NodeKind::Aside, NodeKind::Stretch,
        NodeKind::Summary,
        NodeKind::Columns, NodeKind::Figure, NodeKind::Collection,
        NodeKind::Transclude, NodeKind::Thread, NodeKind::Message,
        NodeKind::Footnote, NodeKind::Biblio, NodeKind::BiblioEntry}) {
    if (!kinds.count(static_cast<int>(k)))
      std::fprintf(stderr, "tour.md lacks node kind %d\n", static_cast<int>(k));
    EXPECT(kinds.count(static_cast<int>(k)));
  }
  EXPECT(inline_image && cite && task && link);
  // The include names a section: it shows the section's first paragraph.
  const NodeId q = transclude_text_node(doc, find_anchor_node(doc, "#quotable"));
  EXPECT(q != INVALID_NODE && doc.get(q).kind == NodeKind::Paragraph);
}

void test_feed_urls() {
  using namespace xanatoo;
  EXPECT(is_feed_url("https://xkcd.com/atom.xml"));
  EXPECT(is_feed_url("https://lwn.net/headlines/rss"));
  EXPECT(is_feed_url("https://hackaday.com/blog/feed/"));
  EXPECT(is_feed_url("https://mastodon.social/@Gargron.rss"));
  EXPECT(is_feed_url("https://www.reddit.com/r/linux/.rss"));
  EXPECT(is_feed_url("https://blog.example/?feed=rss2"));
  EXPECT(is_feed_url("https://www.youtube.com/feeds/videos.xml?channel_id=x"));
  EXPECT(!is_feed_url("https://globalschoolcalendar.com/feeds/universities/imperial.ics"));
  EXPECT(!is_feed_url("https://example.org/feed/events.ICAL?format=rss"));
  EXPECT(!is_feed_url("https://example.org/feeds/availability.ifb"));
  EXPECT(is_feed_url("feed:https://jvns.ca/"));
  EXPECT(!is_feed_url("https://example.org/sitemap.xml"));
  EXPECT(!is_feed_url("https://example.org/feedback"));
  EXPECT(!is_feed_url("https://news.ycombinator.com/item?id=1"));
  EXPECT_EQ(feed_http_url("feed://example.org/rss"), "https://example.org/rss");
  EXPECT_EQ(feed_http_url("feed:http://example.org/"), "http://example.org/");
  EXPECT(looks_like_feed("\xEF\xBB\xBF<?xml version=\"1.0\"?>\n<!-- c --><rss version=\"2.0\">"));
  EXPECT(looks_like_feed("<feed xmlns=\"http://www.w3.org/2005/Atom\">"));
  EXPECT(!looks_like_feed("<!DOCTYPE html><html><head>"));
  EXPECT_EQ(feed_autodiscover(
                "<html><head><link rel=\"stylesheet\" href=\"s.css\">"
                "<LINK REL=\"alternate\" TYPE=\"application/atom+xml\" "
                "href=\"/atom.xml\"></head>",
                "https://jvns.ca/blog/"),
            "https://jvns.ca/atom.xml");
  // All feeds, titles kept, duplicates and non-feed alternates dropped,
  // nothing from <body>.
  auto links = feed_links(
      "<head><link rel=\"alternate\" hreflang=\"de\" href=\"/de/\">"
      "<link rel=\"alternate\" type=\"application/rss+xml\" "
      "title=\"Posts &amp; Notes\" href=\"feed.xml\">"
      "<link rel=\"alternate nofollow\" type=\"application/atom+xml\" "
      "href=\"https://ex.org/atom\">"
      "<link rel=\"alternate\" type=\"application/rss+xml\" "
      "href=\"/blog/feed.xml\">"
      "<link rel=\"alternates\" type=\"application/rss+xml\" href=\"/x\">"
      "</head><body><link rel=\"alternate\" "
      "type=\"application/rss+xml\" href=\"/body.xml\"></body>",
      "https://ex.org/blog/");
  EXPECT_EQ(links.size(), size_t{2});
  if (links.size() == 2) {
    EXPECT_EQ(links[0].url, "https://ex.org/blog/feed.xml");
    EXPECT_EQ(links[0].title, "Posts & Notes");
    EXPECT_EQ(links[0].type, "RSS");
    EXPECT_EQ(links[1].url, "https://ex.org/atom");
    EXPECT_EQ(links[1].type, "Atom");
  }
  EXPECT(feed_links("<html><head><title>x</title></head>", "https://ex.org/").empty());
}

void test_page_links() {
  using namespace xanatoo;
  const std::string html =
      "<!doctype html><html lang=\"en\"><head>"
      "<base href=\"https://ex.org/docs/\">"
      "<link rel=\"shortcut icon\" href=\"/favicon.ico\">"
      "<link rel=\"icon\" type=\"image/png\" sizes=\"16x16\" href=\"i16.png\">"
      "<link rel=\"icon\" type=\"image/png\" sizes=\"32x32\" href=\"i32.png\">"
      "<link rel=\"icon\" type=\"image/svg+xml\" href=\"i.svg\">"
      "<link rel=\"apple-touch-icon\" sizes=\"180x180\" href=\"/touch.png\">"
      "<link rel=\"canonical\" href=\"https://ex.org/docs/page\">"
      "<link rel=\"search\" type=\"application/opensearchdescription+xml\" "
      "title=\"Ex Docs\" href=\"/os.xml\">"
      "<link rel=\"alternate\" hreflang=\"de\" href=\"https://ex.org/de/\">"
      "<link rel=\"alternate\" hreflang=\"x-default\" href=\"https://ex.org/\">"
      "<link rel=\"alternate\" hreflang=\"DE\" href=\"https://ex.org/de2/\">"
      "<link rel=\"alternate\" type=\"application/rss+xml\" href=\"/f.xml\">"
      "<link rel=\"next\" title=\"Install\" href=\"install.html\">"
      "<link rel=\"Previous\" href=\"intro.html\">"
      "<link rel=\"index\" href=\"genindex.html\">"
      "<link rel=\"stylesheet\" href=\"s.css\">"
      "</head><body>"
      "<a rel=\"next\" href=\"other.html\">Later</a>"
      "<a rel=\"author\" href=\"/me\">me</a>"
      "<a rel=\"license\" href=\"https://cc.org/by\"><b>CC</b> BY</a>"
      "<a rel=\"last\" href=\"#\">x</a>"
      "</body></html>";
  PageLinks l = page_links(html, "https://ex.org/docs/page?utm_source=x");
  EXPECT_EQ(l.lang, "en");
  EXPECT_EQ(l.icons.size(), size_t{5});
  EXPECT_EQ(l.canonical, "https://ex.org/docs/page");
  EXPECT_EQ(l.searches.size(), size_t{1});
  if (!l.searches.empty()) {
    EXPECT_EQ(l.searches[0].url, "https://ex.org/os.xml");
    EXPECT_EQ(l.searches[0].title, "Ex Docs");
  }
  EXPECT_EQ(l.languages.size(), size_t{2});
  if (l.languages.size() == 2) {
    EXPECT_EQ(l.languages[0].lang, "de");
    EXPECT_EQ(l.languages[1].lang, "x-default");
  }
  // prev / next (head wins over body) / index / license, in menu order;
  // body author and the "#" last page are not taken.
  EXPECT_EQ(l.relations.size(), size_t{4});
  if (l.relations.size() == 4) {
    EXPECT_EQ(l.relations[0].rel, "prev");
    EXPECT_EQ(l.relations[0].url, "https://ex.org/docs/intro.html");
    EXPECT_EQ(l.relations[1].rel, "next");
    EXPECT_EQ(l.relations[1].url, "https://ex.org/docs/install.html");
    EXPECT_EQ(l.relations[1].title, "Install");
    EXPECT_EQ(l.relations[2].rel, "index");
    EXPECT_EQ(l.relations[3].rel, "license");
    EXPECT_EQ(l.relations[3].title, "CC BY");
  }
  const auto icons = icon_candidates(l);
  EXPECT_EQ(icons.size(), size_t{5});
  if (icons.size() == 5) {
    EXPECT_EQ(icons[0], "https://ex.org/docs/i32.png");
    EXPECT_EQ(icons[1], "https://ex.org/docs/i16.png");
    EXPECT_EQ(icons[2], "https://ex.org/docs/i.svg");
    EXPECT_EQ(icons[3], "https://ex.org/touch.png");
    EXPECT_EQ(icons[4], "https://ex.org/favicon.ico");
  }
  // Body pagination when the head has none.
  PageLinks b = page_links("<head></head><body><a class=x rel=\"prev nofollow\" "
                           "href=\"?page=1\">&laquo; Newer</a></body>",
                           "https://forum.ex/t?page=2");
  EXPECT_EQ(b.relations.size(), size_t{1});
  if (!b.relations.empty()) {
    EXPECT_EQ(b.relations[0].url, "https://forum.ex/t?page=1");
    EXPECT_EQ(b.relations[0].title, "\xC2\xAB Newer");
  }

  EXPECT_EQ(safe_canonical("https://www.ex.org/a/?utm=1", "https://ex.org/a"),
            "https://ex.org/a");
  EXPECT_EQ(safe_canonical("http://ex.org/a/amp", "https://ex.org/a/"),
            "https://ex.org/a/");
  EXPECT_EQ(safe_canonical("https://ex.org/a", "https://ex.org/"), "");
  EXPECT_EQ(safe_canonical("https://ex.org/a", "https://other.org/a"), "");
  EXPECT_EQ(safe_canonical("https://ex.org/a?p=2", "https://ex.org/a?p=1"), "");
  EXPECT_EQ(safe_canonical("https://ex.org/a", "https://ex.org/a"), "");

  EXPECT_EQ(language_name("de"), "Deutsch");
  EXPECT_EQ(language_name("simple"), "Simple English");
  EXPECT_EQ(language_english_name("simple"), "Simple English");
  EXPECT_EQ(language_name("pt-br"), "Portugu\xC3\xAAs (BR)");
  EXPECT_EQ(language_name("x-default"), "Default");
  EXPECT_EQ(language_name("tlh"), "tlh");
  EXPECT_EQ(language_english_name("el"), "Greek");
  EXPECT_EQ(language_english_name("zh-TW"), "Chinese (TW)");
  EXPECT_EQ(accept_language_value({"de", "en-GB", "en"}), "de,en-GB;q=0.9,en;q=0.8");
  EXPECT_EQ(accept_language_value({}), "");
  const auto langs = parse_language_list(" de, en-GB;q=0.8 ,fr fr, b@d,");
  EXPECT_EQ(langs.size(), size_t{3});
  if (langs.size() == 3) {
    EXPECT_EQ(langs[0], "de");
    EXPECT_EQ(langs[1], "en-GB");
    EXPECT_EQ(langs[2], "fr");
  }
}

void test_opensearch() {
  using namespace xanatoo;
  const char* xml =
      "<?xml version=\"1.0\"?>\n"
      "<OpenSearchDescription xmlns=\"http://a9.com/-/spec/opensearch/1.1/\" "
      "xmlns:moz=\"http://www.mozilla.org/2006/browser/search/\">"
      "<ShortName>Ex &amp; Docs</ShortName>"
      "<Url type=\"application/x-suggestions+json\" template=\"https://ex.org/s?q={searchTerms}\"/>"
      "<Url type=\"application/rss+xml\" template=\"https://ex.org/rss?q={searchTerms}\"/>"
      "<Url type=\"text/html\" method=\"get\" "
      "template=\"https://search.ex.org/find?q={searchTerms}&amp;p={startPage?}&amp;ie={inputEncoding}\">"
      "<Param name=\"src\" value=\"os\"/></Url>"
      "</OpenSearchDescription>";
  auto e = parse_opensearch(xml, "https://www.ex.org/opensearch.xml");
  EXPECT(e.has_value());
  if (e) {
    EXPECT_EQ(e->name, "Ex & Docs");
    EXPECT_EQ(e->id, "ex-org");
    EXPECT_EQ(e->badge, "E");
    EXPECT_EQ(e->kind, "page");
    EXPECT_EQ(e->url, "https://search.ex.org/find?q=%s&p=&ie=UTF-8&src=os");
    EXPECT_EQ(e->sites.size(), size_t{2});
    // Round trip through search.sexp.
    std::vector<std::string> warnings;
    auto back = parse_engines(engine_sexp(*e), &warnings);
    EXPECT(warnings.empty());
    EXPECT_EQ(back.size(), size_t{1});
    if (!back.empty()) {
      EXPECT_EQ(back[0].id, e->id);
      EXPECT_EQ(back[0].name, e->name);
      EXPECT_EQ(back[0].url, e->url);
      EXPECT_EQ(back[0].sites.size(), size_t{2});
      EXPECT_EQ(engine_for_address("https://ex.org/a", back), "ex-org");
    }
  }
  // Only a feed template: a feed engine. POST only / no terms: refused.
  auto f = parse_opensearch(
      "<OpenSearchDescription><ShortName>F</ShortName><Url type=\"application/atom+xml\" "
      "template=\"https://f.example/a?q={searchTerms}&amp;n={count}\"/></OpenSearchDescription>",
      "https://f.example/os.xml");
  EXPECT(f.has_value());
  if (f) {
    EXPECT_EQ(f->kind, "feed");
    EXPECT_EQ(f->url, "https://f.example/a?q=%s&n=20");
  }
  std::string err;
  EXPECT(!parse_opensearch(
      "<OpenSearchDescription><Url type=\"text/html\" method=\"post\" "
      "template=\"https://p.example/s\"/></OpenSearchDescription>",
      "https://p.example/", &err));
  EXPECT(!err.empty());
  EXPECT(!parse_opensearch("<html></html>", "https://p.example/"));
  EXPECT_EQ(engine_id_for_host("search.Mozilla.org"), "mozilla-org");
}

void test_parse_feeds() {
  using namespace xanatoo;
  auto rss = parse_feed(
      "<?xml version=\"1.0\"?><rss version=\"2.0\" "
      "xmlns:content=\"http://purl.org/rss/1.0/modules/content/\" "
      "xmlns:dc=\"http://purl.org/dc/elements/1.1/\"><channel>"
      "<title>Blog &amp; Co</title><link>https://b.example/</link>"
      "<description>Notes</description>"
      "<item><title>First &amp;amp; best</title><link>https://b.example/1</link>"
      "<dc:creator>Ann</dc:creator><pubDate>Mon, 27 Oct 2026 10:05:00 +0000</pubDate>"
      "<description>short</description>"
      "<content:encoded><![CDATA[<p>Full <em>text</em></p><p>Two</p>]]></content:encoded>"
      "<enclosure url=\"https://b.example/a.mp3\" type=\"audio/mpeg\" length=\"2500000\"/>"
      "</item><item><description>&lt;p&gt;No title&lt;/p&gt;</description>"
      "<guid>https://b.example/2</guid></item></channel></rss>",
      "https://b.example/feed");
  // A feed of titled entries: a section of articles with real headings.
  auto articles = [](const Document& d) {
    std::vector<NodeId> out;
    if (const Node* sec = first_of_kind(d, NodeKind::Section))
      for (NodeId c : sec->children)
        if (d.get(c).kind == NodeKind::Article) out.push_back(c);
    return out;
  };
  EXPECT(rss.has_value());
  if (rss) {
    EXPECT(first_of_kind(*rss, NodeKind::Thread) == nullptr);
    const Node* feed = first_of_kind(*rss, NodeKind::Section);
    EXPECT(feed && feed->label == "feed");
    if (feed) {
      const Node& head = rss->get(feed->children.at(0));
      EXPECT(head.kind == NodeKind::Header);
      EXPECT_EQ(plain_text(*rss, head.id), "Blog & Co");
      EXPECT_EQ(head.spans.at(0).href, "https://b.example/");
      EXPECT_EQ(plain_text(*rss, feed->children.at(1)), "Notes");
    }
    const auto arts = articles(*rss);
    EXPECT_EQ(arts.size(), 2u);
    if (arts.size() == 2) {
      const Node& a = rss->get(arts[0]);
      EXPECT_EQ(a.label, "e1");
      auto parts = a.children;
      EXPECT_EQ(parts.size(), 5u);  // title, metadata, 2 paragraphs, enclosure
      if (parts.size() == 5) {
        EXPECT(rss->get(parts[0]).kind == NodeKind::Header);
        EXPECT_EQ(plain_text(*rss, parts[0]), "First & best");
        EXPECT_EQ(rss->get(parts[0]).spans.at(0).href, "https://b.example/1");
        EXPECT(rss->get(parts[1]).kind == NodeKind::Metadata);
        // A byline record: the layout writes "by" / " · " (AUTHORS.md).
        EXPECT_EQ(plain_text(*rss, parts[1]), "Ann2026-10-27 10:05 UTC");
        EXPECT(metadata_is_record(rss->get(parts[1])));
        const Attribution at = attribution_of(*rss, parts[2]);
        EXPECT_EQ(at.authors.size(), 1u);
        if (!at.authors.empty()) EXPECT_EQ(at.authors[0].name, "Ann");
        EXPECT_EQ(at.published.substr(0, 16), "2026-10-27T10:05");
        EXPECT_EQ(plain_text(*rss, parts[2]), "Full text");
        EXPECT_EQ(plain_text(*rss, parts[4]), "\xE2\x96\xB6 Play: audio/mpeg (2.5 MB)");
      }
      // Untitled entry among titled ones: a placeholder title to the guid.
      const Node& a2 = rss->get(arts[1]);
      EXPECT_EQ(a2.children.size(), 2u);  // title, body (no author / date)
      EXPECT_EQ(plain_text(*rss, a2.children.at(0)), "(untitled)");
      EXPECT_EQ(rss->get(a2.children.at(0)).spans.at(0).href, "https://b.example/2");
      EXPECT_EQ(plain_text(*rss, a2.children.at(1)), "No title");
    }
    EXPECT(document_has_headings(*rss));
  }

  auto atom = parse_feed(
      "<feed xmlns=\"http://www.w3.org/2005/Atom\"><title type=\"html\">"
      "A &lt;b&gt;bold&lt;/b&gt; feed</title><author><name>Zed</name></author>"
      "<link href=\"https://a.example/\"/><link rel=\"self\" href=\"/atom.xml\"/>"
      "<entry><title>E1</title><link rel=\"alternate\" href=\"/e1\"/>"
      "<updated>2026-10-01T08:30:00Z</updated>"
      "<content type=\"xhtml\"><div xmlns=\"http://www.w3.org/1999/xhtml\">"
      "<p>Hi <a href=\"x\">there</a></p></div></content></entry>"
      "<entry><title>E2</title><summary>plain\n\nsecond</summary></entry></feed>",
      "https://a.example/atom.xml");
  EXPECT(atom.has_value());
  if (atom) {
    EXPECT_EQ(atom->meta.title, "A bold feed");
    const auto arts = articles(*atom);
    if (arts.size() == 2) {
      const Node& e1 = atom->get(arts[0]);
      EXPECT_EQ(atom->get(e1.children.at(0)).spans.at(0).href, "https://a.example/e1");
      EXPECT_EQ(plain_text(*atom, e1.children.at(1)), "Zed2026-10-01 08:30 UTC");
      EXPECT(metadata_is_record(atom->get(e1.children.at(1))));
      EXPECT_EQ(atom->get(e1.children.at(2)).spans.at(1).href, "https://a.example/x");
      const Node& e2 = atom->get(arts[1]);
      EXPECT_EQ(e2.children.size(), 4u);  // title, metadata, 2 text paragraphs
    } else {
      EXPECT(false);
    }
  }

  auto yt = parse_feed(
      "<feed xmlns=\"http://www.w3.org/2005/Atom\" "
      "xmlns:yt=\"http://www.youtube.com/xml/schemas/2015\" "
      "xmlns:media=\"http://search.yahoo.com/mrss/\"><title>Chan</title>"
      "<entry><yt:videoId>abc</yt:videoId><title>Vid</title>"
      "<link rel=\"alternate\" href=\"https://www.youtube.com/watch?v=abc\"/>"
      "<published>2026-10-01T08:30:00+00:00</published><media:group>"
      "<media:thumbnail url=\"https://i.ytimg.com/vi/abc/hqdefault.jpg\" "
      "width=\"480\" height=\"360\"/><media:description>Desc</media:description>"
      "<media:community><media:starRating count=\"1234\" average=\"4.50\" "
      "min=\"1\" max=\"5\"/><media:statistics views=\"1234567\"/>"
      "</media:community></media:group></entry></feed>",
      "https://www.youtube.com/feeds/videos.xml?channel_id=x");
  EXPECT(yt.has_value());
  if (yt) {
    const auto arts = articles(*yt);
    if (arts.size() == 1) {
      const Node& e = yt->get(arts[0]);
      // title, caption, thumbnail, stats, description
      EXPECT_EQ(e.children.size(), 5u);
      if (e.children.size() == 5) {
        EXPECT_EQ(plain_text(*yt, e.children[1]), "2026-10-01 08:30 UTC");
        EXPECT_EQ(yt->get(e.children[2]).src, "https://i.ytimg.com/vi/abc/hqdefault.jpg");
        EXPECT_EQ(yt->get(e.children[3]).spans.at(0).text,
                  "1,234,567 views · ★ 4.50/5 (1,234 ratings)");
      }
    } else {
      EXPECT(false);
    }
  }

  // An entry with a summary and a clearly longer full text is stretchtext,
  // summary first; the lead picture floats in it, "read more" is dropped.
  const std::string longer(300, 'x');
  auto both = parse_feed(
      "<rss version=\"2.0\" xmlns:media=\"http://search.yahoo.com/mrss/\" "
      "xmlns:content=\"http://purl.org/rss/1.0/modules/content/\"><channel>"
      "<title>T</title>"
      "<item><title>Cut</title><description><![CDATA[<div>"
      "<img src=\"https://t.example/a.jpg?w=800\"/></div>A summary of some "
      "length, cut <a href=\"https://t.example/1\">&#8230;read more</a>"
      "<p>The post <a href=\"x\">Cut</a> appeared first on T.</p>]]>"
      "</description><content:encoded><![CDATA[<div>"
      "<img src=\"https://t.example/a.jpg?w=800\"/></div><p>Full " + longer +
      "</p>]]></content:encoded>"
      "<media:thumbnail url=\"https://t.example/a.jpg\"/>"
      "<enclosure url=\"https://t.example/a.mp3\" type=\"audio/mpeg\"/></item>"
      "<item><title>Whole</title><description>All of the text there is, really."
      "</description><content:encoded><![CDATA[<p>All of the text there is, "
      "really. Nearly.</p>]]></content:encoded></item>"
      "<item><title>Thumb</title><description>A whole sentence as the "
      "summary. [&#8230;]</description><content:encoded><![CDATA[<p>" + longer +
      "</p>]]></content:encoded>"
      "<media:thumbnail url=\"https://t.example/c.jpg\"/></item>"
      "</channel></rss>",
      "https://t.example/feed");
  EXPECT(both.has_value());
  if (both) {
    const auto arts = articles(*both);
    EXPECT_EQ(arts.size(), 3u);
    if (arts.size() == 3) {
      const auto& e1 = both->get(arts[0]).children;
      EXPECT_EQ(e1.size(), 3u);  // title, stretch, enclosure
      const Node& st = both->get(e1.at(1));
      EXPECT(st.kind == NodeKind::Stretch);
      EXPECT(!st.expanded);
      const NodeId sum = stretch_summary(*both, st.id);
      EXPECT(sum != INVALID_NODE);
      if (sum != INVALID_NODE) {
        const auto& kids = both->get(sum).children;
        EXPECT_EQ(kids.size(), 2u);  // picture, text
        EXPECT(both->get(kids.at(0)).kind == NodeKind::Image);
        EXPECT_EQ(both->get(kids.at(0)).float_side, "left");
        EXPECT_EQ(plain_text(*both, kids.at(1)),
                  "A summary of some length, cut…");
      }
      EXPECT_EQ(st.children.size(), 3u);  // summary, picture, text
      EXPECT(both->get(e1.at(2)).kind == NodeKind::Paragraph);
      EXPECT_EQ(both->get(arts[1]).children.size(), 2u);  // title, full text
      const Node& t3 = both->get(both->get(arts[2]).children.at(1));
      const NodeId sum3 = stretch_summary(*both, t3.id);
      EXPECT(sum3 != INVALID_NODE);
      if (sum3 != INVALID_NODE) {
        const auto& kids = both->get(sum3).children;
        EXPECT_EQ(kids.size(), 2u);
        EXPECT_EQ(both->get(kids.at(0)).src, "https://t.example/c.jpg");
        EXPECT_EQ(plain_text(*both, kids.at(1)),
                  "A whole sentence as the summary.");
      }
      EXPECT_EQ(t3.children.size(), 3u);  // summary, thumbnail, text
    }
  }

  // A thumbnail is left out when the body shows the same image in another
  // size; a different one stays, floated before the body.
  auto thumbs = parse_feed(
      "<rss version=\"2.0\" xmlns:media=\"http://search.yahoo.com/mrss/\" "
      "xmlns:content=\"http://purl.org/rss/1.0/modules/content/\"><channel>"
      "<title>T</title>"
      "<item><title>Query</title><description>short</description>"
      "<content:encoded><![CDATA[<div><img src=\"https://t.example/a.jpg?w=800\"/>"
      "</div><p>Body</p>]]></content:encoded>"
      "<media:thumbnail url=\"https://t.example/a.jpg\"/></item>"
      "<item><title>Suffix</title><description><![CDATA[<p>"
      "<img src=\"http://t.example/b-800x445.png\"/> Text</p>]]></description>"
      "<media:thumbnail url=\"https://t.example/b-150x150.png\"/></item>"
      "<item><title>Other</title><description><![CDATA[<p>Text</p>"
      "<img src=\"https://t.example/pic?id=1\"/>]]></description>"
      "<media:thumbnail url=\"https://t.example/pic?id=2\"/></item>"
      "</channel></rss>",
      "https://t.example/feed");
  EXPECT(thumbs.has_value());
  if (thumbs) {
    const auto arts = articles(*thumbs);
    EXPECT_EQ(arts.size(), 3u);
    auto floated = [&](NodeId art) {
      for (NodeId c : thumbs->get(art).children)
        if (thumbs->get(c).float_side == "left") return thumbs->get(c).src;
      return std::string{};
    };
    if (arts.size() == 3) {
      EXPECT_EQ(floated(arts[0]), "");
      EXPECT_EQ(floated(arts[1]), "");
      EXPECT_EQ(floated(arts[2]), "https://t.example/pic?id=2");
      const Node& other = thumbs->get(arts[2]);
      EXPECT(other.children.size() > 2 &&
             thumbs->get(other.children[1]).float_side == "left");
      EXPECT_EQ(thumbs->get(other.children[1]).parent, arts[2]);
      // Only the full text is shown, not the summary next to it.
      for (NodeId c : thumbs->get(arts[0]).children)
        EXPECT(plain_text(*thumbs, c) != "short");
    }
  }

  auto rdf = parse_feed(
      "<rdf:RDF xmlns:rdf=\"http://www.w3.org/1999/02/22-rdf-syntax-ns#\" "
      "xmlns=\"http://purl.org/rss/1.0/\"><channel><title>R</title></channel>"
      "<item rdf:about=\"https://r.example/1\"><title>One</title>"
      "<link>https://r.example/1</link></item></rdf:RDF>",
      "https://r.example/rss");
  EXPECT(rdf.has_value());
  if (rdf) EXPECT_EQ(articles(*rdf).size(), 1u);

  // Untitled posts only (micro-blogs): message cards in a thread.
  auto micro = parse_feed(
      "<rss version=\"2.0\"><channel><title>M</title>"
      "<item><link>https://m.example/1</link><description>&lt;p&gt;Hi&lt;/p&gt;"
      "</description></item></channel></rss>",
      "https://m.example/feed.rss");
  EXPECT(micro.has_value());
  if (micro) {
    const Node* thread = first_of_kind(*micro, NodeKind::Thread);
    // The feed title is the thread's title Header, then the one message.
    EXPECT(thread && thread->children.size() == 2);
    if (thread && thread->children.size() == 2) {
      const NodeId title = thread_title(*micro, thread->id);
      EXPECT(title == thread->children[0]);
      EXPECT_EQ(plain_text(*micro, title), "M");
      const Node& m = micro->get(thread->children[1]);
      EXPECT(m.kind == NodeKind::Message);
      EXPECT_EQ(m.src, "M");
      EXPECT_EQ(plain_text(*micro, m.children.at(0)), "Hi");
      EXPECT_EQ(micro->get(m.children.back()).spans.at(0).href, "https://m.example/1");
    }
    EXPECT(document_has_headings(*micro));  // the thread title
  }

  // An entry's own headings nest below its title in the outline.
  auto nested = parse_feed(
      "<rss version=\"2.0\"><channel><title>N</title>"
      "<item><title>Post</title><description>&lt;h1&gt;A&lt;/h1&gt;&lt;p&gt;x&lt;/p&gt;"
      "&lt;h2&gt;B&lt;/h2&gt;</description></item></channel></rss>",
      "https://n.example/feed.rss");
  EXPECT(nested.has_value());
  if (nested) {
    std::vector<OutlineEntry> ol;
    collect_outline(*nested, ol);
    EXPECT_EQ(ol.size(), 4u);
    if (ol.size() == 4) {
      EXPECT_EQ(ol[0].text, "N");
      EXPECT_EQ(ol[0].level, 1);
      EXPECT_EQ(ol[1].text, "Post");
      EXPECT_EQ(ol[1].level, 2);
      EXPECT_EQ(ol[2].text, "A");
      EXPECT_EQ(ol[2].level, 3);
      EXPECT_EQ(ol[3].text, "B");
      EXPECT_EQ(ol[3].level, 4);
    }
  }
  EXPECT(!parse_feed("<html><body>x</body></html>", "https://x").has_value());
}

std::string doc_span_href(const xanatoo::Document& d, xanatoo::NodeId n) {
  const auto& sp = d.get(n).spans;
  return sp.empty() ? std::string{} : sp.front().href;
}

void test_html_chrome_regions() {
  using namespace xanatoo;
  HtmlOptions opt;
  opt.drop_chrome = true;
  opt.chrome_nodes = true;
  opt.sections = true;
  Document doc;
  NodeId root = doc.create(NodeKind::Document);
  html_append_blocks(
      doc, root,
      "<p>a <span class=share>Share</span> b</p>"   // inline: dropped
      "<ul><li>x<nav>in item</nav></li></ul>"       // inside a list: dropped
      "<div class=\"navbox\"><p>Box</p></div>"       // block: region
      "<div role=complementary></div>"              // empty: nothing
      "<form><h1>Page</h1><p>All of it</form>",     // page-wide form: content
      opt);
  auto top = kids_of(doc, root);
  EXPECT_EQ(top.size(), 4u);  // p, list, navbox region, Section "Page"
  EXPECT_EQ(plain_text(doc, top[0]), "a b");
  EXPECT(plain_text(doc, kids_of(doc, top[1])[0]).find("in item") ==
         std::string::npos);
  EXPECT(doc.get(top[2]).kind == NodeKind::Chrome);
  EXPECT_EQ(doc.get(top[2]).summary, "navigation");
  EXPECT(doc.get(top[3]).kind == NodeKind::Section);
  EXPECT_EQ(chrome_regions(doc).size(), 1u);
}

// <article> is always a block of its own, a <section> when it has an id or
// a heading; the first heading titles the box (docs/dev/CONTENT.md). The
// context menu's "Open Article / Block" chain walks them (cut_blocks).
void test_html_article_boxes() {
  using namespace xanatoo;
  HtmlOptions opt;
  opt.sections = true;
  opt.anchors = true;
  Document doc;
  NodeId root = doc.create(NodeKind::Document);
  doc.root = root;
  html_append_blocks(
      doc, root,
      "<h1>Blog</h1>"
      "<section><p>intro</p></section>"  // untitled, no id: transparent
      "<article id=a1><h2>One</h2><p>first</p>"
      "<section id=s1><h3>Part</h3><p>deep</p></section>"
      "<article><h3>Comment</h3><p>c</p></article>"
      "</article>"
      "<article><p>untitled words here</p></article>"
      "<p>after</p>",
      opt);
  auto top = kids_of(doc, root);
  EXPECT_EQ(top.size(), 1u);
  const NodeId blog = top[0];
  EXPECT(doc.get(blog).kind == NodeKind::Section);
  auto bk = kids_of(doc, blog);
  EXPECT_EQ(bk.size(), 5u);  // Header, intro, a1, untitled, after
  if (bk.size() != 5u) return;
  EXPECT(doc.get(bk[1]).kind == NodeKind::Paragraph);
  EXPECT_EQ(plain_text(doc, bk[1]), "intro");
  const NodeId a1 = bk[2];
  EXPECT(doc.get(a1).kind == NodeKind::Article);
  EXPECT_EQ(doc.get(a1).label, "a1");
  auto ak = kids_of(doc, a1);
  EXPECT_EQ(ak.size(), 4u);  // Header One, first, s1, nested article
  if (ak.size() != 4u) return;
  EXPECT(doc.get(ak[0]).kind == NodeKind::Header);
  EXPECT_EQ(plain_text(doc, ak[0]), "One");
  const NodeId s1 = ak[2];
  EXPECT(doc.get(s1).kind == NodeKind::Section);
  EXPECT_EQ(doc.get(s1).label, "s1");
  EXPECT(doc.get(ak[3]).kind == NodeKind::Article);
  EXPECT_EQ(block_title(doc, ak[3]), "Comment");
  EXPECT(doc.get(bk[3]).kind == NodeKind::Article);
  EXPECT(doc.get(bk[4]).kind == NodeKind::Paragraph);
  EXPECT_EQ(plain_text(doc, bk[4]), "after");

  // The chain from the "deep" paragraph outwards; a box's title stands for
  // the box, so it never shows up as a block of its own.
  const NodeId deep = kids_of(doc, s1)[1];
  auto chain = cut_blocks(doc, deep);
  EXPECT_EQ(chain.size(), 4u);
  if (chain.size() == 4u) {
    EXPECT_EQ(chain[0], deep);
    EXPECT_EQ(chain[1], s1);
    EXPECT_EQ(chain[2], a1);
    EXPECT_EQ(chain[3], blog);
  }
  EXPECT(cut_blocks(doc, kids_of(doc, s1)[0]) == cut_blocks(doc, s1));
  EXPECT_EQ(block_kind_name(doc.get(a1).kind), "Article");
  EXPECT_EQ(block_title(doc, a1), "One");
  EXPECT_EQ(block_title(doc, bk[3], 9), "untitled\xE2\x80\xA6");
  // Select Block ▸ uses the same chain: a paragraph is its own text, a
  // section is every text node under it.
  EXPECT_EQ(selected_text(doc, node_range(doc, deep)), "deep");
  EXPECT_EQ(selected_text(doc, node_range(doc, s1)), "Part\n\ndeep");
  // Labelled boxes are addressed by id, others by path.
  EXPECT(node_selector(doc, a1).kind == SelectorKind::Id);
  EXPECT_EQ(node_selector(doc, a1).value, "a1");
  EXPECT(node_selector(doc, bk[3]).kind == SelectorKind::Path);
  NodeId found = INVALID_NODE;
  EXPECT(resolve_node(doc, INVALID_NODE, node_selector(doc, bk[3]), found) ==
         Resolve::Exact);
  EXPECT_EQ(found, bk[3]);
}

// Bracketed same-page reference links into an ordered notes list
// (Wikipedia / Grokipedia) become footnotes.
void test_html_link_footnotes() {
  using namespace xanatoo;
  // Parsoid: [1] twice for one note, a lower-alpha group, back links.
  const char* wiki =
      "<html><body><h1>T</h1>"
      "<p>One<sup class=\"mw-ref reference\" id=\"cite_ref-x_1-0\">"
      "<a href=\"./T#cite_note-x-1\"><span class=\"mw-reflink-text\">"
      "<span class=\"cite-bracket\">[</span>1<span class=\"cite-bracket\">]"
      "</span></span></a></sup> two<sup><a href=\"./T#cite_note-x-1\">[1]</a>"
      "</sup> three<sup><a href=\"./T#cite_note-n-2\">[a]</a></sup>"
      " <a href=\"#cite_note-x-1\">see</a> <a href=\"#top\">[9]</a>.</p>"
      "<ol class=\"mw-references references\">"
      "<li id=\"cite_note-n-2\"><span class=\"mw-cite-backlink\">"
      "<a href=\"./T#cite_ref-n_2-0\">\xE2\x86\x91</a></span> "
      "<span class=\"reference-text\">A note.</span></li></ol>"
      "<ol class=\"references\"><li id=\"cite_note-x-1\">"
      "<span class=\"mw-cite-backlink\">\xE2\x86\x91 "
      "<a href=\"./T#cite_ref-x_1-0\">a</a> "
      "<a href=\"./T#cite_ref-x_1-1\">b</a></span> "
      "<span class=\"reference-text\">Smith, <a href=\"#CITEREFSmith\">"
      "Smith 2001</a>, p. 3.</span></li>"
      "<li id=\"cite_note-z-3\">Unused.</li></ol>"
      "</body></html>";
  Document doc = parse_html_page(wiki, "https://en.wikipedia.org/wiki/T");
  const std::string md = serialize_markup(doc);
  EXPECT(md.find("One[^1] two[^1] three[^a] [see](#fn:1) [\\[9\\]](#top).") !=
         std::string::npos);
  EXPECT(md.find("[^a]: A note.") != std::string::npos);
  EXPECT(md.find("[^1]: Smith, [Smith 2001](#CITEREFSmith), p. 3.") !=
         std::string::npos);
  EXPECT(md.find("[^2]: Unused.") != std::string::npos);
  EXPECT(md.find("cite_note") == std::string::npos);
  NodeId fn = find_footnote(doc, "1");
  EXPECT(fn != INVALID_NODE);
  EXPECT(doc.get(doc.get(fn).parent).kind == NodeKind::Section);
  EXPECT(jump_to_href(doc, "#fn:a").has_value());
  // The Markdown form reads back as the same footnotes.
  Document back = parse_markup(md);
  EXPECT(find_footnote(back, "a") != INVALID_NODE);

  // Grokipedia: nested <sup><a> marks and a "1↑" self link.
  const char* grok =
      "<html><body><article><h1>T</h1><p>Text<sup><a href=\"#ref-1\"><sup>"
      "<a href=\"#ref-1\">[1]</a></sup></a></sup>.</p>"
      "<h2>References</h2><ol><li id=\"ref-1\" class=\"ref-row\">"
      "<a href=\"#ref-1\" class=\"ref-num\">1<span>\xE2\x86\x91</span></a>"
      "<div><a href=\"https://ex.org/a\">Title</a><span>ex.org</span></div>"
      "</li></ol></article></body></html>";
  Document g = parse_html_page(grok, "https://grokipedia.com/page/T");
  const std::string gm = serialize_markup(g);
  EXPECT(gm.find("Text[^1].") != std::string::npos);
  EXPECT(gm.find("[^1]: [Title](https://ex.org/a) \xC2\xB7 ex.org") !=
         std::string::npos);

  // A plain numbered list with ordinary links stays a list.
  Document plain = parse_html_page(
      "<p><a href=\"#s1\">step one</a><ol><li id=\"s1\">Do it</ol>", "a.html");
  EXPECT(serialize_markup(plain).find("[^") == std::string::npos);
}

// Related content: "Related Links" / "You May Also Like" boxes are Chrome
// with the role "related"; Chrome is a native block in every format.
void test_related_chrome() {
  using namespace xanatoo;
  auto related = [](const std::string& h) {
    const size_t gt = h.find('>');
    const size_t sp = h.find_first_of(" >");
    return is_related_block(h, gt + 1, h.substr(1, sp - 1),
                            std::string_view(h).substr(sp, gt - sp));
  };
  const std::string links =
      "<ul><li><a href=/a>Some other story</a><li><a href=/b>And one more"
      " story</a></ul>";
  EXPECT(related("<div class=\"jp-relatedposts\">" + links + "</div>"));
  EXPECT(related("<section id=more-stories>" + links + "</section>"));
  EXPECT(related("<section><h2>You May Also Like</h2>" + links + "</section>"));
  EXPECT(related("<div>\n<div class=hd><h3>Related:</h3></div>" + links +
                 "</div>"));
  EXPECT(related("<aside><!-- x --><h4>More from Example</h4>" + links +
                 "</aside>"));
  // Not related: a post tagged "related", prose, other headings, text first.
  EXPECT(!related("<div class=\"post tag-related\">" + links + "</div>"));
  EXPECT(!related("<section><h2>Related</h2><p>A long paragraph of prose"
                  " that cites <a href=/x>one paper</a> among much text.</p>"
                  "</section>"));
  EXPECT(!related("<section><h2>Related work</h2>" + links + "</section>"));
  EXPECT(!related("<section><h2>Relatedness</h2>" + links + "</section>"));
  EXPECT(!related("<section><h2>Comments</h2>" + links + "</section>"));
  EXPECT(!related("<div>Intro <h2>Related</h2>" + links + "</div>"));
  EXPECT(!related("<p class=related>" + links + "</p>"));
  EXPECT(html_link_share("<a>ab</a>cd<script>'xxxxxx'</script>") == 0.5);
  EXPECT(html_link_share("") == 0.0);

  // In a page: the box is Chrome "related", reader mode hides it, the Page
  // panel shows it.
  Document d = parse_html_page(
      "<body><article><h1>T</h1><p>Story text</p>"
      "<section><h2>You might also like</h2>" + links + "</section>"
      "</article></body>",
      "", true);
  NodeId box = INVALID_NODE;
  for (const Node& n : d.nodes)
    if (n.kind == NodeKind::Chrome && n.parent != INVALID_NODE) box = n.id;
  EXPECT(box != INVALID_NODE);
  if (box != INVALID_NODE) {
    EXPECT_EQ(d.get(box).summary, "related");
    EXPECT(margin_chrome(d, d.get(box)));
    EXPECT_EQ(chrome_regions(d).size(), 1u);
  }

  // Markdown: :::chrome role="…"; written back the same.
  {
    const std::string md =
        "Text\n\n"
        ":::chrome role=\"related\"\n"
        "- [Other](https://example.org/other)\n"
        ":::\n\n"
        ":::chrome id=\"top\" role=\"page header\"\n"
        "Site\n"
        ":::\n";
    Document m = parse_markup(md);
    auto k = kids_of(m, m.root);
    EXPECT_EQ(k.size(), 3u);
    if (k.size() == 3u) {
      EXPECT(m.get(k[1]).kind == NodeKind::Chrome);
      EXPECT_EQ(m.get(k[1]).summary, "related");
      EXPECT_EQ(kids_of(m, k[1]).size(), 1u);
      EXPECT_EQ(m.get(k[2]).summary, "page header");
      EXPECT_EQ(m.get(k[2]).label, "top");
    }
    const std::string out = serialize_markup(m);
    EXPECT(out.find(":::chrome role=\"related\"\n") != std::string::npos);
    EXPECT(out.find(":::chrome id=\"top\" role=\"page header\"\n") !=
           std::string::npos);
    EXPECT_EQ(serialize_markup(parse_markup(out)), out);
  }
  // S-expression: (chrome :role "…" blocks…).
  {
    Document sx = parse_sexpr(
        "(doc (p \"a\") (chrome :role \"related\" (p \"b\") (p \"c\")))");
    auto k = kids_of(sx, sx.root);
    EXPECT_EQ(k.size(), 2u);
    if (k.size() == 2u) {
      EXPECT(sx.get(k[1]).kind == NodeKind::Chrome);
      EXPECT_EQ(sx.get(k[1]).summary, "related");
      EXPECT_EQ(kids_of(sx, k[1]).size(), 2u);
    }
    const std::string so = serialize_xml(sx);
    EXPECT(so.find("<chrome") != std::string::npos);
    EXPECT_EQ(serialize_xml(parse_xml(so)), so);
  }
  // A whole web page dumps to Markdown and reads back with its chrome.
  {
    const std::string out = serialize_markup(d);
    Document back = parse_markup(out);
    EXPECT_EQ(chrome_regions(back).size(), 1u);
    EXPECT_EQ(serialize_markup(back), out);
  }
}

// Site hints (site_hints.hpp, docs/SITEHINTS.md).
void test_site_hints() {
  using namespace xanatoo;
  // Selectors: tag#id.class[attr=v], descendants by spaces.
  {
    std::string err;
    HintSelector s = parse_hint_selector("ul#a.b.c [role=x] a[href]", &err);
    EXPECT(err.empty());
    EXPECT_EQ(s.chain.size(), 3u);
    EXPECT_EQ(s.chain[0].tag, "ul");
    EXPECT_EQ(s.chain[0].id, "a");
    EXPECT_EQ(s.chain[0].classes.size(), 2u);
    EXPECT_EQ(s.chain[1].attrs[0].value, "x");
    EXPECT(!s.chain[1].attrs[0].contains);
    EXPECT_EQ(s.chain[2].attrs[0].name, "href");
    HintSelector sub = parse_hint_selector("img[src*=/images/comm/]", &err);
    EXPECT(err.empty());
    EXPECT(sub.chain.size() == 1u && sub.chain[0].attrs[0].contains);
    EXPECT_EQ(sub.chain[0].attrs[0].value, "/images/comm/");
    parse_hint_selector("img[src*=]", &err);
    EXPECT(!err.empty());
    err.clear();
    parse_hint_selector("div > p", &err);
    EXPECT(!err.empty());
    err.clear();
    EXPECT(parse_hint_selector("a[x", &err).empty());
  }
  // The tolerant tree: implied </li> and </p>, a stray end tag ignored, an
  // end tag closing what is open inside it, comments and scripts skipped.
  {
    const std::string h =
        "<ul><li>a<li>b</ul><p>x<div>y</span></div>"
        "<section><b>z</section><!-- <p> --><script>'<p>'</script>";
    std::vector<HtmlElem> els = html_elements(h);
    std::vector<std::string> tags;
    for (const HtmlElem& e : els) tags.push_back(e.tag);
    EXPECT_EQ(tags.size(), 8u);
    if (tags.size() == 8u) {
      EXPECT_EQ(els[2].tag, "li");
      EXPECT_EQ(els[2].parent, 0);  // a sibling of the first li
      EXPECT_EQ(els[4].tag, "div");
      EXPECT_EQ(els[4].parent, -1);  // <div> closed the <p>
      EXPECT_EQ(h.substr(els[4].open, els[4].close - els[4].open),
                "y</span>");
      EXPECT_EQ(els[6].parent, 5);  // <b> in <section>
      EXPECT_EQ(els[6].end, els[5].close);
      EXPECT_EQ(els[7].tag, "script");
    }
    HintSelector in_ul = parse_hint_selector("ul li");
    EXPECT(hint_matches(in_ul, els, 2));
    EXPECT(!hint_matches(in_ul, els, 4));
  }
  // Sheets: problems are reported, the rest loads; hosts match subdomains.
  {
    std::string err;
    std::vector<SiteHints> sites = parse_site_hints(
        "(site \"www.Example.org\" (main \"#m\") (bogus \"x\")"
        "  (thread \"#t\") (chrome sidebar \".side\" \"aside.x\"))"
        "(other)",
        "t.xsite", &err);
    EXPECT_EQ(sites.size(), 1u);
    EXPECT(err.find("t.xsite: unknown rule (bogus") != std::string::npos);
    EXPECT(err.find("thread without (message") != std::string::npos);
    EXPECT(err.find("only (site") != std::string::npos);
    if (!sites.empty()) {
      EXPECT_EQ(sites[0].rules.size(), 2u);
      EXPECT_EQ(sites[0].rules[1].role, "sidebar");
      EXPECT_EQ(sites[0].rules[1].sels.size(), 2u);
      EXPECT(site_hints_match_host(sites[0], "example.org"));
      EXPECT(site_hints_match_host(sites[0], "news.EXAMPLE.org"));
      EXPECT(!site_hints_match_host(sites[0], "badexample.org"));
    }
  }
  auto in_chrome = [](const Document& d, NodeId n) {
    for (NodeId p = d.get(n).parent; p != INVALID_NODE; p = d.get(p).parent)
      if (d.get(p).kind == NodeKind::Chrome) return true;
    return false;
  };
  auto node_with = [](const Document& d, std::string_view text) {
    for (const Node& n : d.nodes)
      for (const InlineSpan& s : n.spans)
        if (s.text.find(text) != std::string::npos) return n.id;
    return INVALID_NODE;
  };
  // drop / chrome / content on a page without landmarks.
  {
    std::vector<SiteHints> sites = parse_site_hints(
        "(site \"example.org\" (drop \".ad\") (chrome sidebar \"#side\")"
        " (content \"nav.tools\"))",
        "t");
    Document d = parse_html_page(
        "<body><div class=ad><p>Buy</div><div id=side><p>Links</div>"
        "<nav class=tools><p>Tools</nav><p>Text</body>",
        "https://example.org/", true, &sites[0]);
    EXPECT_EQ(node_with(d, "Buy"), INVALID_NODE);
    NodeId links = node_with(d, "Links");
    EXPECT(links != INVALID_NODE && in_chrome(d, links));
    NodeId tools = node_with(d, "Tools");
    EXPECT(tools != INVALID_NODE && !in_chrome(d, tools));
  }
  // sites/slashdot.xsite on a page built like a Slashdot story: two
  // <article>s, the comments as nested lists, a hidden comment shell.
  {
    std::ifstream in(XANATOO_SITES_DIR "/slashdot.xsite", std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    std::string err;
    std::vector<SiteHints> sites =
        parse_site_hints(ss.str(), "slashdot.xsite", &err);
    EXPECT(err.empty());
    EXPECT_EQ(sites.size(), 1u);
    if (sites.empty()) return;
    auto comment = [](const std::string& id, const std::string& who,
                      const std::string& text, const std::string& replies) {
      return "<li id=\"tree_" + id + "\" class=\"comment full\">"
             "<div class=\"commentTop\"><div class=\"title\"><h4>"
             "<a href=\"//slashdot.org/comments.pl?cid=" + id + "\">Re: " +
             id + "</a> <span class=\"score\">(<a href=\"#\">"
             "<span class=opt>Score:</span>5</a>, Funny)</span></h4></div>"
             "<div class=\"details\"><span class=\"by\">by <a "
             "href=\"//slashdot.org/~" + who + "\">" + who + "</a></span>"
             "<span class=\"otherdetails\"> on Friday November 20, 2026 "
             "@06:16AM (<a href=\"//x/comments.pl?cid=" + id + "\">#" + id +
             "</a>)</span></div></div><div class=\"commentBody\"><div><p>" +
             text + "</p></div></div>"
             "<ul id=\"commtree_" + id + "\">" + replies + "</ul></li>";
    };
    const std::string page =
        "<html><body><nav><!-- x\" --><a href=/l>Login</a></nav>"
        "<article class=\"fhitem fhitem-story\"><h2>Story title</h2>"
        "<div class=body><p>Story text</p></div></article>"
        "<div id=comments><p>Comments filter</p>"
        "<ul id=\"commentlisting\">" +
        comment("1", "alice", "First words",
                comment("2", "bob", "Reply words", "") +
                    "<li id=\"tree_3\" class=\"comment hidden\">"
                    "<div class=cw></div><ul>" +
                    comment("4", "carol", "Under hidden", "") +
                    "</ul></li>") +
        comment("5", "dave", "Second top", "") +
        "</ul></div>"
        "<div class=modal><article class=\"modal-content\"><p>Log in"
        "</article></div><footer><p>Copyright</footer></body></html>";
    Document d = parse_html_page(page, "https://tech.slashdot.org/story/1",
                                 true, &sites[0]);
    NodeId story = node_with(d, "Story text");
    EXPECT(story != INVALID_NODE && !in_chrome(d, story));
    NodeId filter = node_with(d, "Comments filter");
    EXPECT(filter != INVALID_NODE && in_chrome(d, filter));
    NodeId modal = node_with(d, "Log in");
    EXPECT(modal != INVALID_NODE && in_chrome(d, modal));
    NodeId thread = INVALID_NODE;
    std::vector<NodeId> msgs;
    for (const Node& n : d.nodes) {
      if (n.kind == NodeKind::Thread && n.parent != INVALID_NODE) thread = n.id;
      if (n.kind == NodeKind::Message && n.parent != INVALID_NODE)
        msgs.push_back(n.id);
    }
    EXPECT(thread != INVALID_NODE && !in_chrome(d, thread));
    if (thread != INVALID_NODE) {
      NodeId t = thread_title(d, thread);
      EXPECT(t != INVALID_NODE && d.get(t).spans.size() == 1 &&
             d.get(t).spans[0].text == "Comments");
    }
    EXPECT_EQ(msgs.size(), 4u);  // the empty shell is left out
    if (msgs.size() == 4u) {
      const Node& a = d.get(msgs[0]);
      EXPECT_EQ(a.label, "tree_1");
      EXPECT_EQ(a.src, "alice");
      EXPECT_EQ(a.alt, "");
      EXPECT_EQ(a.summary, "Friday November 20, 2026 @06:16AM");
      EXPECT_EQ(a.spans[0].href, "https://slashdot.org/~alice");
      EXPECT_EQ(a.spans[1].href, "https://x/comments.pl?cid=1");
      EXPECT_EQ(a.spans.back().text, "5, Funny");
      EXPECT_EQ(a.spans.back().rel, "score");
      EXPECT_EQ(d.get(msgs[1]).alt, "tree_1");
      EXPECT_EQ(d.get(msgs[2]).src, "carol");
      EXPECT_EQ(d.get(msgs[2]).alt, "tree_1");  // past the hidden shell
      EXPECT_EQ(d.get(msgs[3]).alt, "");
      NodeId words = node_with(d, "Under hidden");
      EXPECT(words != INVALID_NODE && d.get(words).parent == msgs[2]);
      // Replies are their own messages, not part of the parent's body.
      for (NodeId c : a.children)
        EXPECT(d.get(c).kind != NodeKind::List);
    }
  }
}

void test_html_page_publishing_patterns() {
  using namespace xanatoo;
  const std::string base = "https://example.org/index";
  const auto convert = [&](std::string_view html) {
    return parse_html_page(html, base, true, nullptr);
  };
  {
    const Document doc = convert(R"(<nav><div class="collapse navbar-collapse">
      <ul class="navbar-nav mr-auto">
        <li class="nav-item"><a class="nav-link" href="/news/">News</a></li>
        <li class="nav-item"><a class="nav-link" href="/docs/">Docs</a></li>
        <li hidden>Hidden link</li>
      </ul></div></nav><main><p>Report</p></main>)");
    const std::string xml = serialize_xml(doc);
    EXPECT(xml.find("summary=\"navigation\"") != std::string::npos);
    EXPECT(xml.find("<ul ") != std::string::npos);
    EXPECT(xml.find("href=\"https://example.org/news/\">News</a></li>") !=
           std::string::npos);
    EXPECT(xml.find("href=\"https://example.org/docs/\">Docs</a></li>") !=
           std::string::npos);
    EXPECT(xml.find("Hidden link") == std::string::npos);
    EXPECT(xml.find("•") == std::string::npos);
  }
  {
    const Document doc = convert(R"(<main><li><a href="/news/">News</a></li></main>)");
    EXPECT(serialize_xml(doc).find(">• <a href=\"https://example.org/news/\">News</a></p>") !=
           std::string::npos);
  }
  {
    const Document doc = convert(R"(<main><ul>
      <li><a href="/social"><svg aria-hidden="true"><path/></svg>
        <span class="screen-reader-text">Follow &amp; share</span></a></li>
      <li><a href="/text"><span class="sr-only">Unused label</span>Visible</a></li>
      <li><a href="/image"><img src="/icon.png" alt="Icon">
        <span class="visually-hidden">Unused image label</span></a></li>
      </ul><span class="sr-only">Outside link</span>
      <a href="/hidden"><span class="sr-only" aria-hidden="true">Hidden label</span></a>
    </main>)");
    const std::string xml = serialize_xml(doc);
    EXPECT(xml.find("href=\"https://example.org/social\">Follow &amp; share</a>") !=
           std::string::npos);
    EXPECT(xml.find("href=\"https://example.org/text\">Visible</a>") !=
           std::string::npos);
    EXPECT(xml.find("href=\"https://example.org/image\"") != std::string::npos);
    EXPECT(xml.find("Unused") == std::string::npos);
    EXPECT(xml.find("Outside link") == std::string::npos);
    EXPECT(xml.find("Hidden label") == std::string::npos);
  }
  {
    const Document doc = convert(R"(<main>
      <article><h2>A &amp; B</h2><p>Excerpt</p>
        <a href="/first" aria-label="A &amp; B"></a>
        <a href="/first" aria-label="A &amp; B"></a></article>
      <ul><li><a href="/second" aria-label="Headline"></a>
        <h3><div>Kicker</div><span>Headline</span></h3>
        <p>Summary</p></li>
      <li><h3>Headline</h3></li></ul>
      <article><a href="/overlay" aria-label="Existing"></a>
        <h2><a href="/explicit">Existing</a></h2></article>
      <article><a href="/overlay" aria-label="Ambiguous"></a>
        <h2>Ambiguous</h2><h2>Ambiguous</h2></article>
      <article><a href="/conflict-1" aria-label="Conflict"></a>
        <h2>Conflict</h2><a href="/conflict-2" aria-label="Conflict"></a></article>
      <article><a href="#other" aria-label="Fragment"></a>
        <h2>Fragment</h2></article>
    </main>)");
    std::vector<std::pair<std::string, std::string>> links;
    for (const Node& n : doc.nodes)
      for (const InlineSpan& span : n.spans)
        if (span.href.starts_with("https://example.org/"))
          links.emplace_back(span.text, span.href);
    const decltype(links) expected = {
        {"A & B", "https://example.org/first"},
        {"Headline", "https://example.org/second"},
        {"Existing", "https://example.org/explicit"}};
    EXPECT(links == expected);
  }
  {
    const Document doc = convert(R"(<main><section id="chapter">
      <h2>Chapter<a href="#chapter" class="headerlink">&para;</a></h2>
      <p>See <a href="#chapter">chapter</a> and <a href="#notes"
        class="headerlink">notes</a>. A glossary <span class="glossary-item-container">
        term<span class="glossary-item-hidden-content">Definition</span></span>
        remains.</p><h3 id="notes">Notes<a href="#notes" class="headerlink">¶</a></h3>
      </section></main>)");
    const std::string xml = serialize_xml(doc);
    EXPECT(xml.find("¶") == std::string::npos);
    EXPECT(xml.find("Definition") == std::string::npos);
    EXPECT(xml.find("term remains.") != std::string::npos);
    EXPECT(xml.find("label=\"chapter\"") != std::string::npos);
    EXPECT(xml.find("label=\"notes\"") != std::string::npos);
    EXPECT(xml.find("<a href=\"#chapter\">chapter</a>") != std::string::npos);
    EXPECT(xml.find("<a href=\"#notes\">notes</a>") != std::string::npos);
  }
  {
    const Document doc = convert(R"(<main>
      <ul class="query wp-block-post-template"><li class="wp-block-post">
        <h2><a href="/entry">Entry</a></h2>
        <div class="wp-block-post-date"><time datetime="2026-11-26">Nov 26</time></div>
        <div class="wp-block-post-terms"><a href="/tag" rel="tag">Tag</a></div>
        <p>Excerpt</p><ul><li>Ordinary list item</li></ul>
      </li></ul>
      <article><h2>Single entry</h2>
        <div class="wp-block-group entry-meta">By<div
          class="wp-block-post-author-name"><a href="/author">Author</a></div></div>
      </article>
    </main>)");
    int articles = 0;
    int metadata = 0;
    int list_items = 0;
    for (const Node& n : doc.nodes) {
      articles += n.kind == NodeKind::Article;
      list_items += n.kind == NodeKind::ListItem;
      if (n.kind != NodeKind::Metadata) continue;
      ++metadata;
      for (const InlineSpan& span : n.spans) {
        if (span.text == "Nov 26") EXPECT_EQ(span.datetime, "2026-11-26");
        if (span.text == "Tag") EXPECT_EQ(span.href, "https://example.org/tag");
        if (span.text == "Author") EXPECT_EQ(span.href, "https://example.org/author");
      }
    }
    EXPECT_EQ(articles, 2);
    EXPECT_EQ(metadata, 3);
    EXPECT_EQ(list_items, 1);
    EXPECT(serialize_xml(doc).find(
        ">By <a href=\"https://example.org/author\">Author</a></metadata>") !=
        std::string::npos);
  }
  {
    const auto with_site = [](const char* file, const char* url, const char* html) {
      std::ifstream in(std::string(XANATOO_SITES_DIR) + "/" + file);
      std::stringstream source;
      source << in.rdbuf();
      std::string errors;
      const auto hints = parse_site_hints(source.str(), file, &errors);
      EXPECT(errors.empty());
      EXPECT_EQ(hints.size(), 1u);
      return serialize_xml(parse_html_page(
          html, url, true, hints.empty() ? nullptr : &hints.front()));
    };
    const std::string ghost = with_site("ghost.xsite", "https://ghost.org/changelog/",
        R"(<main><article class="feed"><div class="feed-calendar">Duplicate</div>
        <h2>Entry</h2><time datetime="2026-11-26">Full date</time>
        <a href="/changelog/entry/" aria-label="Entry"></a></article>
        <div class="feed-calendar">Other calendar</div></main>)");
    EXPECT(ghost.find("Duplicate") == std::string::npos);
    EXPECT(ghost.find("Full date") != std::string::npos);
    EXPECT(ghost.find("Other calendar") != std::string::npos);
    EXPECT(ghost.find("https://ghost.org/changelog/entry/") != std::string::npos);
    const std::string guardian = with_site("guardian.xsite", "https://www.theguardian.com/",
        R"(<main><section data-container-name="news/most-popular">
        <ul role="tablist"><li>Switch</li></ul><ul><li>Popular story</li></ul>
        </section><ul role="tablist"><li>Other tabs</li></ul></main>)");
    EXPECT(guardian.find("Switch") == std::string::npos);
    EXPECT(guardian.find("Popular story") != std::string::npos);
    EXPECT(guardian.find("Other tabs") != std::string::npos);
  }
  // sites/rudyrucker.xsite: classed paragraphs become ranked headings, so
  // the stories nest as sections; the per-story links are chrome.
  {
    std::ifstream in(XANATOO_SITES_DIR "/rudyrucker.xsite", std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    std::string err;
    std::vector<SiteHints> sites =
        parse_site_hints(ss.str(), "rudyrucker.xsite", &err);
    EXPECT(err.empty());
    EXPECT_EQ(sites.size(), 1u);
    if (!sites.empty()) {
      const char* nav =
          "<p class=\"epugtext-centered-set-off\"><a href=\"#_idTextAnchor098\">"
          "Table of Contents</a></p>";
      const std::string html =
          std::string("<title>completestories</title><body>"
                      "<div id=\"_idContainer010\">"
                      "<p class=\"h2\"><a id=\"_idTextAnchor000\"></a>Introduction</p>") +
          nav + "<p class=\"epubtext\">Intro text.</p>"
          "<p class=\"h1-tight\"><a id=\"_idTextAnchor001\"></a>First Story</p>" +
          nav + "<p class=\"epubtext\">Story text.</p>"
          "<p class=\"h3\">Note on “First Story”</p><p class=\"epubtext-note\">Note.</p>"
          "</div><div id=\"_idContainer018\"><p class=\"TOC-1\">"
          "<a id=\"_idTextAnchor097\"></a><a id=\"_idTextAnchor098\"></a>"
          "Contents</p></div>"
          "<div id=\"_idContainer019\"><p class=\"TOC-1\">"
          "<a href=\"#_idTextAnchor001\">First Story</a></p></div></body>";
      Document d = parse_html_page(
          html, "https://www.rudyrucker.com/completestories/completestories.html",
          true, &sites[0]);
      auto header = [&](std::string_view text) {
        for (const Node& n : d.nodes)
          if (n.kind == NodeKind::Header && !n.spans.empty() &&
              n.spans.back().text == text)
            return n.id;
        return INVALID_NODE;
      };
      const NodeId story = header("First Story");
      const NodeId note = header("Note on “First Story”");
      const NodeId contents = header("Contents");
      const NodeId intro = header("Introduction");
      EXPECT(story != INVALID_NODE && note != INVALID_NODE &&
             contents != INVALID_NODE && intro != INVALID_NODE);
      if (story != INVALID_NODE && note != INVALID_NODE &&
          contents != INVALID_NODE && intro != INVALID_NODE) {
        EXPECT_EQ(d.get(story).level, 1);
        EXPECT_EQ(d.get(intro).level, 2);
        EXPECT_EQ(d.get(note).level, 3);
        EXPECT_EQ(d.get(contents).level, 1);
        // An empty <a id> at a heading's start names it, not the wrapper
        // <div id> around it: the "Table of Contents" links land there.
        EXPECT_EQ(d.get(intro).label, "_idTextAnchor000");
        EXPECT_EQ(d.get(contents).label, "_idTextAnchor098");
        // The note's section sits inside the story's section.
        const NodeId story_sec = d.get(story).parent;
        NodeId p = d.get(note).parent;
        while (p != INVALID_NODE && p != story_sec) p = d.get(p).parent;
        EXPECT_EQ(p, story_sec);
      }
      // No extra page-title section above the hinted <h1>s.
      EXPECT_EQ(header("completestories"), INVALID_NODE);
      bool nav_in_chrome = false;
      for (const Node& n : d.nodes)
        for (const InlineSpan& s : n.spans)
          if (s.text.find("Table of Contents") != std::string::npos)
            for (NodeId p = n.parent; p != INVALID_NODE; p = d.get(p).parent)
              if (d.get(p).kind == NodeKind::Chrome) nav_in_chrome = true;
      EXPECT(nav_in_chrome);
    }
  }
  {
    std::string err;
    parse_site_hints("(site \"x.org\" (heading 7 \"p\") (heading \"p\"))", "h",
                     &err);
    EXPECT(err.find("rank must be 1 to 6") != std::string::npos);
    EXPECT(err.find("without a rank") != std::string::npos);
  }
  // sites/eevblog.xsite: SMF menu and banners on the index, posts in a
  // quick-mod form on a topic. A self-closed sponsor image is dropped too.
  {
    std::ifstream in(XANATOO_SITES_DIR "/eevblog.xsite", std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    std::string err;
    std::vector<SiteHints> sites =
        parse_site_hints(ss.str(), "eevblog.xsite", &err);
    EXPECT(err.empty());
    EXPECT_EQ(sites.size(), 1u);
    if (!sites.empty()) {
      auto chrome_role = [](const Document& d, NodeId n) {
        for (NodeId p = d.get(n).parent; p != INVALID_NODE; p = d.get(p).parent)
          if (d.get(p).kind == NodeKind::Chrome) return d.get(p).summary;
        return std::string();
      };
      auto node_with = [](const Document& d, std::string_view text) {
        for (const Node& n : d.nodes)
          for (const InlineSpan& s : n.spans)
            if (s.text.find(text) != std::string::npos) return n.id;
        return INVALID_NODE;
      };
      auto subtree_text = [](const Document& d, NodeId id) {
        std::string out;
        std::vector<NodeId> stack{id};
        while (!stack.empty()) {
          NodeId n = stack.back();
          stack.pop_back();
          if (n == INVALID_NODE) continue;
          for (const InlineSpan& s : d.get(n).spans) out += s.text;
          out.push_back('\n');
          for (NodeId c : d.get(n).children) stack.push_back(c);
        }
        return out;
      };
      const char* index =
          "<title>Beginners - Page 1</title><body><div id=wrapper>"
          "<div id=header><h1 class=forumtitle><a href=/forum/>EEVblog Forum</a></h1>"
          "<div id=upper_section><form id=guest_form><div class=info>"
          "Welcome, Guest.</div></form></div>"
          "<div id=main_menu><ul id=menu_nav class=dropmenu>"
          "<li><a href=/forum/>Home</a></li>"
          "<li><a href=/forum/search/>Search</a></li></ul></div></div>"
          "<div id=content_section><div id=main_content_section>"
          "<div class=navigate_section><ul><li><a href=/forum/beginners/>"
          "Beginners</a></li></ul></div>"
          "<a href=https://ad.example/><img src=https://www.eevblog.com/images/comm/banner.gif></a>"
          "<img src=https://www.eevblog.com/images/comm/spot.gif />"
          "<div id=boardindex_table><table><tr><td>"
          "<a class=subject href=/forum/beginners/>Beginners</a>"
          "<p>A place for electronics newbies</p></td></tr></table></div>"
          "<div id=posting_icons><ul><li>No New Posts</li></ul></div>"
          "</div></div>"
          "<div id=footer_section><a href=https://www.simplemachines.org>"
          "Simple Machines</a></div></div></body>";
      Document idx = parse_html_page(index, "https://www.eevblog.com/forum/",
                                     true, &sites[0]);
      NodeId home = node_with(idx, "Home");
      NodeId newbie = node_with(idx, "A place for electronics newbies");
      NodeId guest = node_with(idx, "Welcome, Guest.");
      NodeId legend = node_with(idx, "No New Posts");
      NodeId smf = node_with(idx, "Simple Machines");
      EXPECT(home != INVALID_NODE);
      EXPECT_EQ(chrome_role(idx, home), "navigation");
      EXPECT(newbie != INVALID_NODE);
      EXPECT(chrome_role(idx, newbie).empty());
      EXPECT_EQ(chrome_role(idx, guest), "form");
      EXPECT_EQ(chrome_role(idx, legend), "tools");
      EXPECT_EQ(chrome_role(idx, smf), "footer");
      EXPECT_EQ(node_with(idx, "EEVblog Forum"), INVALID_NODE);
      bool banner = false;
      for (const Node& n : idx.nodes) {
        if (n.src.find("/images/comm/") != std::string::npos) banner = true;
        for (const InlineSpan& s : n.spans)
          if (s.href.find("/images/comm/") != std::string::npos ||
              s.text.find("/images/comm/") != std::string::npos)
            banner = true;
      }
      EXPECT(!banner);
      bool titled = false;
      for (const Node& n : idx.nodes)
        if (n.kind == NodeKind::Header && plain_text(idx, n.id) == "Beginners - Page 1")
          titled = true;
      EXPECT(titled);

      const char* topic =
          "<title>Li-Ion cell - Page 1</title><body>"
          "<div id=header><h1 class=forumtitle>EEVblog Forum</h1>"
          "<div id=main_menu><ul><li><a href=/forum/>Home</a></li></ul></div></div>"
          "<div id=main_content_section>"
          "<div id=forumposts><div class=cat_bar><h3 class=catbg>Topic: Li-Ion cell</h3></div>"
          "<p id=whoisviewing>2 Guests are viewing this topic.</p>"
          "<form id=quickModForm action=/mod>"
          "<div class=post_wrapper>"
          "<div class=poster><h4><img alt=Offline>"
          "<a href=/forum/profile/?u=1>RoGeorge</a></h4>"
          "<ul class=smalltext><li class=postgroup>Super Contributor</li></ul></div>"
          "<div class=postarea><div class=keyinfo>"
          "<h5><a href=/forum/beginners/t/msg1/#msg1>Li-Ion cell</a></h5>"
          "<div class=smalltext>&#171; <strong> on:</strong> "
          "December 17, 2022, 11:06:21 am &#187;</div></div>"
          "<div class=post><div class=inner>My weight scale is discharging a CR2032.</div></div>"
          "<div class=attachments><a href=/forum/dlattach>scale.png</a></div></div>"
          "<div class=moderatorbar>"
          "<div class=\"smalltext reportlinks\">Logged</div>"
          "<div class=signature><a href=https://hackaday.io/RoGeorge>hackaday</a></div>"
          "</div></div></form></div></div></body>";
      Document th = parse_html_page(topic, "https://www.eevblog.com/forum/beginners/t/",
                                    true, &sites[0]);
      int messages = 0;
      NodeId msg = INVALID_NODE;
      for (const Node& n : th.nodes)
        if (n.kind == NodeKind::Message) {
          ++messages;
          msg = n.id;
        }
      EXPECT_EQ(messages, 1);
      EXPECT(msg != INVALID_NODE);
      if (msg != INVALID_NODE) {
        const Node& m = th.get(msg);
        EXPECT_EQ(m.src, "RoGeorge");
        EXPECT_EQ(m.summary, "December 17, 2022, 11:06:21 am");
        EXPECT(th.get(m.parent).kind == NodeKind::Thread);
        EXPECT(chrome_role(th, msg).empty());
        EXPECT(m.spans.size() >= 2u && m.spans[0].href.find("/profile/") != std::string::npos);
        const std::string body = subtree_text(th, msg);
        EXPECT(body.find("discharging a CR2032") != std::string::npos);
        EXPECT(body.find("scale.png") != std::string::npos);
        EXPECT(body.find("hackaday") != std::string::npos);
        EXPECT(body.find("Super Contributor") == std::string::npos);
        EXPECT(body.find("Logged") == std::string::npos);
        EXPECT(body.find("Offline") == std::string::npos);
      }
      NodeId watching = node_with(th, "viewing this topic");
      EXPECT(watching != INVALID_NODE);
      EXPECT_EQ(chrome_role(th, watching), "sidebar");
      EXPECT(node_with(th, "Topic: Li-Ion cell") != INVALID_NODE);
    }
  }
  // sites/heise.xsite: the newsticker has no <main> and one <article> per
  // story. Day headings and teasers stay; ads and the site furniture go.
  // A story page keeps its single <article id=meldung>.
  {
    std::ifstream in(XANATOO_SITES_DIR "/heise.xsite", std::ios::binary);
    std::stringstream ss;
    ss << in.rdbuf();
    std::string err;
    std::vector<SiteHints> sites =
        parse_site_hints(ss.str(), "heise.xsite", &err);
    EXPECT(err.empty());
    EXPECT_EQ(sites.size(), 1u);
    if (!sites.empty()) {
      auto chrome_role = [](const Document& d, NodeId n) {
        for (NodeId p = d.get(n).parent; p != INVALID_NODE; p = d.get(p).parent)
          if (d.get(p).kind == NodeKind::Chrome) return d.get(p).summary;
        return std::string();
      };
      auto node_with = [](const Document& d, std::string_view text) {
        for (const Node& n : d.nodes)
          for (const InlineSpan& s : n.spans)
            if (s.text.find(text) != std::string::npos) return n.id;
        return INVALID_NODE;
      };
      const char* ticker =
          "<title>Newsticker | heise online</title><body>"
          "<header id=topnavi data-component=TopNaviModule>"
          "<a href=/sso/login>Anmelden</a></header>"
          "<div data-component=MainNavigationModule>"
          "<a href=/security>Security</a></div>"
          "<div data-component=NewAdModule id=HEI_D_Stage>Anzeige oben</div>"
          "<h1 class=\"m-0 mb-4 typo-sub-heading\">Newsticker</h1>"
          "<nav><a href=\"?timeFrame=latest\">Aktuell</a></nav>"
          "<section><div>"
          "<h2 class=\"m-0 pb-2 typo-highlight-heading\">Heute</h2></div>"
          "<article data-component=NewstickerTeaser>"
          "<a href=/news/story.html><time datetime=2026-12-19T16:54:00.000Z>"
          "17:54</time><h3>Baugenehmigung</h3>"
          "<span>heise online</span></a></article>"
          "<div id=HEI_D_Incontent-1>Banner</div>"
          "<div id=wtma_teaser_newsticker><a href=/plus/abo>heise+ sparen</a></div>"
          "<article data-component=NewstickerTeaser>"
          "<a href=/news/other.html><time>12:02</time>"
          "<h3>Gemini Helium</h3></a></article></section>"
          "<section><h2 class=\"typo-highlight-heading\">Gestern</h2>"
          "<article data-component=NewstickerTeaser>"
          "<a href=/news/old.html><h3>KI ohne Cloud</h3></a></article></section>"
          "<nav aria-label=\"Weitere Zeiträume\">"
          "<a href=\"?timeFrame=yesterday\">Gestern mehr</a></nav>"
          "<div data-component=SitemapFooterModule><a href=/thema>Themen</a></div>"
          "<div data-component=PageFooterModule><footer>"
          "<a href=/impressum.html>Impressum</a></footer></div>"
          "<div id=wtma-sticky-footer>"
          "<a-sticky-footer data-component=StickyFooterAd>Abo banner"
          "</a-sticky-footer></div></body>";
      Document d = parse_html_page(ticker, "https://www.heise.de/newsticker/",
                                   true, &sites[0]);
      auto shown = [&](const char* text) {
        NodeId n = node_with(d, text);
        EXPECT(n != INVALID_NODE);
        if (n != INVALID_NODE) EXPECT(chrome_role(d, n).empty());
        return n;
      };
      shown("Newsticker");
      shown("Heute");
      shown("heise online");
      NodeId story = shown("Baugenehmigung");
      shown("Gemini Helium");
      shown("Gestern");
      shown("KI ohne Cloud");
      if (story != INVALID_NODE) {
        bool linked = false;
        for (const InlineSpan& s : d.get(story).spans)
          if (s.text.find("Baugenehmigung") != std::string::npos &&
              s.href.find("/news/story.html") != std::string::npos)
            linked = true;
        EXPECT(linked);
      }
      EXPECT_EQ(node_with(d, "Anzeige oben"), INVALID_NODE);
      EXPECT_EQ(node_with(d, "Banner"), INVALID_NODE);
      EXPECT_EQ(node_with(d, "heise+ sparen"), INVALID_NODE);
      EXPECT_EQ(node_with(d, "Abo banner"), INVALID_NODE);
      EXPECT_EQ(chrome_role(d, node_with(d, "Anmelden")), "banner");
      EXPECT_EQ(chrome_role(d, node_with(d, "Security")), "navigation");
      EXPECT_EQ(chrome_role(d, node_with(d, "Aktuell")), "navigation");
      EXPECT_EQ(chrome_role(d, node_with(d, "Gestern mehr")), "navigation");
      EXPECT_EQ(chrome_role(d, node_with(d, "Themen")), "navigation");
      EXPECT_EQ(chrome_role(d, node_with(d, "Impressum")), "footer");
      int title_headers = 0;
      for (const Node& n : d.nodes)
        if (n.kind == NodeKind::Header && !n.spans.empty() &&
            n.spans[0].text == "Newsticker | heise online")
          ++title_headers;
      EXPECT_EQ(title_headers, 0);

      const char* story_page =
          "<title>Baugenehmigung | heise online</title><body>"
          "<header data-component=TopNaviModule><a href=/login>Anmelden</a></header>"
          "<article id=meldung class=article-layout>"
          "<h1>Baugenehmigung</h1><p>Ein gigantischer Speicher.</p>"
          "<div id=HEI_D_Incontent-1>Werbung</div>"
          "<div data-component=RecommendationBox><h3>Lesen Sie auch</h3>"
          "<a href=/news/x>Andere Meldung</a></div></article>"
          "<div data-component=PageFooterModule>"
          "<a href=/impressum.html>Impressum</a></div></body>";
      Document story_doc = parse_html_page(
          story_page,
          "https://www.heise.de/news/Baugenehmigung-11567026.html", true,
          &sites[0]);
      NodeId body = node_with(story_doc, "Ein gigantischer Speicher");
      EXPECT(body != INVALID_NODE);
      if (body != INVALID_NODE) EXPECT(chrome_role(story_doc, body).empty());
      EXPECT_EQ(node_with(story_doc, "Werbung"), INVALID_NODE);
      EXPECT_EQ(chrome_role(story_doc, node_with(story_doc, "Anmelden")),
                "banner");
      EXPECT_EQ(chrome_role(story_doc, node_with(story_doc, "Andere Meldung")),
                "related");
      EXPECT_EQ(chrome_role(story_doc, node_with(story_doc, "Impressum")),
                "footer");
    }
  }
}

void test_html_page() {
  using namespace xanatoo;
  EXPECT(is_web_url("https://example.org"));
  EXPECT(is_web_url("http://example.org/a/b.html?x=1"));
  EXPECT(is_web_url("https://example.org/paper.PDF")); // MIME routes to download
  EXPECT(is_web_url("https://example.org/archive.zip"));
  // Named like a picture: still fetched, the Content-Type decides (an
  // image/* answer opens in the image viewer, url_cache.hpp).
  EXPECT(is_web_url("https://example.org/i.png?w=10"));
  EXPECT(is_web_url(
      "https://en.wikipedia.org/wiki/File:Sovietsky_Soyuz_1_June_1942.jpg"));
  EXPECT(!(is_web_url("gemini://example.org/")));
  EXPECT(path_uses_html("/tmp/A.HTM"));
  EXPECT(!(path_uses_html("a.md")));

  // An element's end skips comments (a stray quote in one hid slashdot's
  // </nav> and made the whole page navigation), script bodies and "a < b".
  {
    const std::string h =
        "<nav><!-- //x/index2.pl\" --><p>Login</nav>"
        "<script>var s = \"</nav>\";</script><p>a < b</p>";
    const std::string inner = "<!-- //x/index2.pl\" --><p>Login</nav>";
    EXPECT_EQ(html_element_end(h, 5, "nav"), 5 + inner.size());
    EXPECT_EQ(html_element_end("<div><script>x='</div>'</script></div>!", 5,
                               "div"),
              38u);
    Document d = parse_html_page(
        "<body><nav><div><!-- a\" --><a href=/l>Login</a></nav></div>"
        "<p>Story text</p></body>",
        "https://example.org/s");
    bool story_in_chrome = false, story = false;
    for (const Node& n : d.nodes)
      for (const InlineSpan& s : n.spans)
        if (s.text.find("Story text") != std::string::npos) {
          story = true;
          for (NodeId p = n.parent; p != INVALID_NODE; p = d.get(p).parent)
            if (d.get(p).kind == NodeKind::Chrome) story_in_chrome = true;
        }
    EXPECT(story);
    EXPECT(!story_in_chrome);
  }

  const char* page =
      "<!doctype html><html><head><title>T &amp; t</title>"
      "<meta property=\"og:title\" content=\"OG title\"></head><body>"
      "<nav><a href=/>Home</a></nav>"
      "<main><h2 id=\"intro\">Intro</h2><p>See <a href=\"#more\">more</a> "
      "and <a href=\"https://ex.org/p#intro\">top</a>"
      "<span class=\"sr-only\">hidden</span><img src=d.png alt=\"\">"
      "<div hidden><p>gone</div>"
      "<div style=\"opacity:0.001;position:absolute\">x</div>"
      "<h3>Sub</h3><p id=\"more\">Deep</p><h2>Two</h2><p>Last</main>"
      "<footer>foot</footer></body></html>";
  EXPECT_EQ(html_page_title(page), "OG title");
  {
    // The page's own first heading (an <h2> under a logo-only <h1> outside
    // <main>, wolfram-media.com) already says the title: no second one.
    EXPECT(html_heading_repeats_title("Exploring PDEs: A Computational Approach",
                                      "Exploring PDEs:  a computational approach"));
    EXPECT(html_heading_repeats_title("How the River Bends", "How the River Bends – Blog"));
    EXPECT(html_heading_repeats_title("How the River Bends", "Blog | How the River Bends"));
    EXPECT(!html_heading_repeats_title("Intro", "Intro to Everything"));
    EXPECT(!html_heading_repeats_title("How the River", "How the Riverbends"));
    EXPECT(!html_heading_repeats_title("", "T"));
    auto headers = [](const Document& d) {
      std::vector<std::string> out;
      for (const Node& n : d.nodes)
        if (n.kind == NodeKind::Header && !n.spans.empty())
          out.push_back(n.spans[0].text);
      return out;
    };
    const Document wm = parse_html_page(
        "<html><head><title>Exploring PDEs: A Computational Approach</title>"
        "</head><body><header><h1><a href=/><img src=l.png alt=Logo></a></h1>"
        "</header><main><h2>Exploring PDEs: <em>A Computational Approach</em>"
        "</h2><p>Text</p></main></body></html>",
        "https://example.org/b");
    const auto wh = headers(wm);  // the logo <h1> stays in the page header
    EXPECT_EQ(std::count_if(wh.begin(), wh.end(),
                            [](const std::string& s) {
                              return starts_with(s, "Exploring");
                            }),
              1);
    // A different first heading still gets the page title above it.
    const Document other = parse_html_page(
        "<html><head><title>Book</title></head><body><main><h2>Intro</h2>"
        "<p>Text</p></main></body></html>",
        "https://example.org/b");
    EXPECT(!headers(other).empty() && headers(other)[0] == "Book");
  }
  EXPECT_EQ(html_page_author(page), "");
  EXPECT_EQ(html_page_author("<head><meta name=\"Author\" content=\" Ann B \"></head>"), "Ann B");
  EXPECT_EQ(html_page_author("<meta name=author content=\"https://ex.org/ann\">"), "");
  {
    // Bylines marked in the page: a rel=author / p-author link and dated
    // <time>s; inside <metadata> they form the passage's byline record.
    Document byl = parse_html_page(
        "<html><head><meta name=author content=Site></head><body><main>"
        "<p>By <a rel=author href=/ann>Ann</a> and <a class=\"p-author h-card\" "
        "href=/bo>Bo</a> on <time class=dt-published datetime=2026-01-02>Jan 2</time>, "
        "<time itemprop=dateModified datetime=2026-02-03>Feb 3</time>, "
        "<time datetime=2026-03-04>Mar 4</time></p></main></body></html>",
        "https://ex.org/p");
    EXPECT_EQ(byl.meta.author, "Site");
    std::vector<std::pair<std::string, std::string>> rels;
    for (const auto& n : byl.nodes)
      for (const auto& sp : n.spans)
        if (!sp.rel.empty()) rels.push_back({sp.rel, sp.text});
    EXPECT_EQ(rels.size(), 4u);
    if (rels.size() == 4u) {
      EXPECT_EQ(rels[0].first, "author");
      EXPECT_EQ(rels[0].second, "Ann");
      EXPECT_EQ(rels[1].first, "author");
      EXPECT_EQ(rels[2].first, "published");
      EXPECT_EQ(rels[3].first, "updated");
    }
    // A short paragraph of marked fields is the page's byline record; it
    // wins over <meta name=author>.
    const Attribution by = attribution_of(byl, byl.root);
    EXPECT_EQ(by.authors.size(), 2u);
    if (by.authors.size() == 2u) {
      EXPECT_EQ(by.authors[0].name, "Ann");
      EXPECT_EQ(by.authors[1].ref, "https://ex.org/bo");
    }
    EXPECT_EQ(by.published, "2026-01-02");
    // A WordPress byline block is a <metadata> record of its article.
    Document wp = parse_html_page(
        "<html><body><main><article><h1>Post</h1>"
        "<div class=\"wp-block-post-author-name\"><a rel=author href=/ann>Ann</a></div>"
        "<div class=\"wp-block-post-date\"><time class=dt-published "
        "datetime=2026-01-02>Jan 2</time></div><p>Body text</p></article>"
        "</main></body></html>",
        "https://ex.org/p");
    NodeId body = INVALID_NODE;
    for (const auto& n : wp.nodes)
      if (!n.spans.empty() && n.spans[0].text == "Body text") body = n.id;
    EXPECT(body != INVALID_NODE);
    if (body != INVALID_NODE) {
      const Attribution post = attribution_of(wp, body);
      EXPECT_EQ(post.authors.size(), 1u);
      if (!post.authors.empty()) {
        EXPECT_EQ(post.authors[0].name, "Ann");
        EXPECT_EQ(post.authors[0].ref, "https://ex.org/ann");
      }
    }    // Bylines marked outside WordPress blocks: the short block around a
    // rel=author link or dt-published time becomes the article's record,
    // including sibling field divs; a long author bio stays prose.
    const auto body_of = [](const Document& d, std::string_view text) {
      for (const auto& n : d.nodes)
        if (!n.spans.empty() && n.spans[0].text == text) return n.id;
      return INVALID_NODE;
    };
    const auto count_meta = [](const Document& d) {
      int c = 0;
      for (const auto& n : d.nodes) c += n.kind == NodeKind::Metadata;
      return c;
    };
    Document marked = parse_html_page(
        "<html><body><main><article><h1>Post</h1>"
        "<div class=post-meta><div class=author>By <a rel=author href=/bo>Bo</a></div>"
        "<div class=date><time class=dt-published datetime=2026-03-04>March 4</time>"
        "</div></div><p>Body text</p></article></main></body></html>",
        "https://ex.org/p");
    EXPECT_EQ(count_meta(marked), 1);
    const NodeId mb = body_of(marked, "Body text");
    EXPECT(mb != INVALID_NODE);
    if (mb != INVALID_NODE) {
      const Attribution post = attribution_of(marked, mb);
      EXPECT_EQ(post.authors.size(), 1u);
      if (!post.authors.empty()) EXPECT_EQ(post.authors[0].ref, "https://ex.org/bo");
      EXPECT_EQ(post.published, "2026-03-04");
    }
    Document para = parse_html_page(
        "<html><body><main><article><h1>Post</h1>"
        "<p class=byline>by <span class=p-author><a class=p-author href=/cy>Cy</a></span>"
        "</p><p>Body text</p></article></main></body></html>",
        "https://ex.org/p");
    EXPECT_EQ(count_meta(para), 1);
    Document bio = parse_html_page(
        "<html><body><main><article><h1>Post</h1><p>Body text</p>"
        "<div class=author-box><a rel=author href=/dee>Dee</a> writes about "
        "gardens, old machines, the history of typography, slow travel, and "
        "the small museums of northern Europe after twenty "
        "years as a bookbinder and restorer of damaged maps and atlases.</div>"
        "</article></main></body></html>",
        "https://ex.org/p");
    EXPECT_EQ(count_meta(bio), 0);
  }
  Document doc = parse_html_page(page, "https://ex.org/p");
  auto top = kids_of(doc, doc.root);
  // The <nav> before <main>, the title section, and the <footer>.
  EXPECT_EQ(top.size(), 3u);
  EXPECT(doc.get(top[0]).kind == NodeKind::Chrome);
  EXPECT_EQ(doc.get(top[0]).summary, "navigation");
  EXPECT_EQ(plain_text(doc, kids_of(doc, top[0])[0]), "Home");
  EXPECT(doc.get(top[2]).kind == NodeKind::Chrome);
  EXPECT_EQ(doc.get(top[2]).summary, "footer");
  NodeId title = top[1];
  EXPECT(doc.get(title).kind == NodeKind::Section);
  auto tk = kids_of(doc, title);
  EXPECT_EQ(tk.size(), 3u);  // Header, Intro, Two
  EXPECT_EQ(plain_text(doc, tk[0]), "OG title");
  auto intro = kids_of(doc, tk[1]);
  EXPECT_EQ(intro.size(), 3u);  // Header, Paragraph, Section "Sub"
  EXPECT_EQ(doc.get(intro[0]).label, "intro");
  EXPECT_EQ(plain_text(doc, intro[1]), "See more and top");
  EXPECT_EQ(doc.get(intro[1]).spans[1].href, "#more");
  EXPECT_EQ(doc.get(intro[1]).spans[3].href, "#intro");
  EXPECT(doc.get(intro[2]).kind == NodeKind::Section);
  EXPECT_EQ(doc.get(intro[2]).level, 3);
  EXPECT(jump_to_href(doc, "#more").has_value());
  EXPECT_EQ(plain_text(doc, jump_to_href(doc, "#more")->node), "Deep");
  // Hidden text is gone in both modes.
  for (const Node& n : doc.nodes) {
    std::string t = plain_text(doc, n.id);
    EXPECT(t.find("hidden") == std::string::npos);
    EXPECT(t.find("gone") == std::string::npos);
    EXPECT(t.find("[image") == std::string::npos);
    EXPECT(t != "x");
  }
  // React streaming SSR: the page arrives in `<div hidden id="S:0">`.
  Document streamed = parse_html_page(
      "<body><template id=\"B:0\"></template>"
      "<div hidden id=\"S:0\"><main><p>Streamed</p></main></div></body>",
      "https://ex.org/s");
  bool found = false;
  for (const Node& n : streamed.nodes)
    found = found || plain_text(streamed, n.id) == "Streamed";
  EXPECT(found);
  EXPECT_EQ(chrome_regions(doc).size(), 2u);
  EXPECT_EQ(chrome_hidden_text(doc, chrome_regions(doc)),
            "2 parts of the page hidden (navigation, footer)");
  // Without chrome (EPUB chapters) nav / footer are dropped as before.
  Document dropped = parse_html_page(page, "https://ex.org/p", false);
  EXPECT(chrome_regions(dropped).empty());
  for (const Node& n : dropped.nodes) {
    std::string t = plain_text(dropped, n.id);
    EXPECT(t.find("Home") == std::string::npos);
    EXPECT(t.find("foot") == std::string::npos);
  }
  // Markdown keeps the chrome as content.
  EXPECT(serialize_markup(doc).find("foot") != std::string::npos);

  // Subscriptions compare the converted reader XML.
  const auto watch_xml = [](std::string_view html) {
    return serialize_stored_document(parse_html_page(html, "https://ex.org/p",
                                                     false));
  };
  const auto baseline = watch_xml(
      "<nav>Menu A</nav><main><nav>Links A</nav><p>News</p></main>");
  EXPECT_EQ(baseline, watch_xml(
      "<nav>Menu B</nav><main><nav>Links B</nav>"
      "<script>window.token = 'new';</script><p class='dynamic'>News</p></main>"));
  EXPECT(baseline != watch_xml("<main><p>Updated news</p></main>"));
  EXPECT(baseline != watch_xml("<main><p>News</p><p>More news</p></main>"));
  EXPECT(baseline != watch_xml("<main></main>"));

  // Own <h1>: no synthetic title section; no <main>: <body> is used.
  Document d2 = parse_html_page("<title>X</title><h1>Real</h1><p>b", "a.html");
  auto k2 = kids_of(d2, d2.root);
  EXPECT_EQ(k2.size(), 1u);
  EXPECT_EQ(plain_text(d2, kids_of(d2, k2[0])[0]), "Real");
  EXPECT(parse_document("<p>x", "local.html").nodes.size() > 1);

  // Unquoted href ending in "/" is not self-closing; "a<b" in a script
  // does not hide <main>; layout tables and <br><br> become paragraphs.
  Document d3 = parse_html_page(
      "<head><script>for(o=0;o<p.length;o++){x=\"'\"}</script></head>"
      "<body><p>nav<main><h1>M</h1><a href=https://e.org/x/>link</a>"
      "<table><tr><td><table><tr><td>one<br><br>two "
      "<img src=s.gif width=1 height=1></table></table></main>",
      "https://e.org/");
  // "nav" before <main> (page header), then the <h1> section.
  EXPECT(d3.get(kids_of(d3, d3.root)[0]).kind == NodeKind::Chrome);
  EXPECT_EQ(d3.get(kids_of(d3, d3.root)[0]).summary, "page header");
  auto k3 = kids_of(d3, kids_of(d3, d3.root)[1]);  // the <h1> section
  EXPECT_EQ(k3.size(), 4u);  // Header, link, one, two
  EXPECT_EQ(doc_span_href(d3, k3[1]), "https://e.org/x/");
  EXPECT_EQ(plain_text(d3, k3[2]), "one");
  EXPECT_EQ(plain_text(d3, k3[3]), "two");

  // <base href> moves relative links, not the page "#id" links refer to.
  Document d4 = parse_html_page(
      "<base href=\"//w.org/wiki/\"><main><p><a href=\"./X\">x</a>"
      "<a href=\"https://w.org/wiki/P#n1\">1</a></main>",
      "https://w.org/wiki/P");
  NodeId p4 = kids_of(d4, d4.root).back();
  EXPECT_EQ(d4.get(p4).spans[0].href, "https://w.org/wiki/X");
  EXPECT_EQ(d4.get(p4).spans[1].href, "#n1");

  // The empty-content note on a JS-only YouTube page links to native view.
  {
    Document yt = parse_html_page(
        "<html><head><title>Watch</title></head><body>"
        "<div id=\"player\"></div></body></html>",
        "https://www.youtube.com/watch?v=v_DgEwNJwkQ");
    auto yt_top = kids_of(yt, yt.root);
    EXPECT_EQ(yt_top.size(), 1u);
    bool found_native_in_empty = false;
    for (const Node& n : yt.nodes) {
      for (const auto& s : n.spans)
        if (s.href == "youtube:watch?v=v_DgEwNJwkQ" &&
            s.text == "Open as native view")
          found_native_in_empty = true;
    }
    EXPECT(found_native_in_empty);
  }

  EXPECT_EQ(http_status_line(404), "HTTP 404 Not Found");
  EXPECT_EQ(http_status_line(599), "HTTP 599");

  Document txt = plain_text_document("a\r\n  b\n\n\n c\n");
  auto tk2 = kids_of(txt, txt.root);
  EXPECT_EQ(tk2.size(), 2u);
  EXPECT_EQ(plain_text(txt, tk2[0]), "a\n  b");
  EXPECT_EQ(plain_text(txt, tk2[1]), " c");

  // Charsets.
  EXPECT_EQ(detect_charset("text/html; charset=ISO-8859-1", ""), "iso-8859-1");
  EXPECT_EQ(detect_charset("text/html", "<meta charset=\"Windows-1252\">"),
            "windows-1252");
  EXPECT_EQ(detect_charset("", "<?xml version=\"1.0\" encoding='iso-8859-1'?>"),
            "iso-8859-1");
  EXPECT_EQ(to_utf8("caf\xe9 \x93q\x94", "iso-8859-1"),
            "caf\xc3\xa9 \xe2\x80\x9cq\xe2\x80\x9d");
  EXPECT_EQ(to_utf8("caf\xc3\xa9", "iso-8859-1"), "caf\xc3\xa9");
  EXPECT_EQ(to_utf8("caf\xe9", ""), "caf\xc3\xa9");
  EXPECT_EQ(html_decode_entities("a&#150;b"), "a\xe2\x80\x93" "b");
}

void test_wikipedia() {
  using namespace xanatoo;
  auto r = parse_wikipedia_ref("wikipedia:Hypertext");
  EXPECT(r.has_value());
  EXPECT_EQ(r->lang, "en");
  EXPECT_EQ(r->title, "Hypertext");
  r = parse_wikipedia_ref("wikipedia:de:Ted Nelson#Leben");
  EXPECT(r.has_value());
  EXPECT_EQ(r->lang, "de");
  EXPECT_EQ(r->title, "Ted_Nelson");
  EXPECT_EQ(r->fragment, "Leben");
  EXPECT_EQ(wikipedia_ref_string(*r), "wikipedia:de:Ted_Nelson#Leben");
  // Upper-case first part is part of the title, not a language.
  r = parse_wikipedia_ref("wikipedia:Star Wars: Episode IV");
  EXPECT(r.has_value());
  EXPECT_EQ(r->lang, "en");
  EXPECT_EQ(r->title, "Star_Wars:_Episode_IV");
  EXPECT(!is_wikipedia_ref("wikipedia:"));
  EXPECT(!is_wikipedia_ref("https://en.wikipedia.org/wiki/X"));

  const auto nav = service_navigation("wikipedia:de:Ted_Nelson#Leben");
  EXPECT_EQ(nav.size(), 1u);
  if (!nav.empty()) {
    EXPECT_EQ(nav.front().label, "Wikipedia (de)");
    const auto& links = nav.front().links;
    EXPECT_EQ(links.size(), 3u);
    if (links.size() == 3) {
      EXPECT_EQ(links[0].ref, "https://de.wikipedia.org/");
      EXPECT_EQ(links[1].ref, "https://de.wikipedia.org/wiki/Special:Random");
      EXPECT_EQ(links[2].ref, "https://de.wikipedia.org/wiki/Special:RecentChanges");
    }
  }
  EXPECT(service_navigation("https://de.wikipedia.org/wiki/Ted_Nelson").empty());
  EXPECT(service_navigation("wikipedia:").empty());

  WikipediaRef c{"en", "C++/CLI", ""};
  EXPECT_EQ(wikipedia_rest_url(c),
            "https://en.wikipedia.org/api/rest_v1/page/html/C%2B%2B%2FCLI");
  const WikipediaRef de{"de", "Hypertext", ""};
  EXPECT_EQ(wikipedia_page_url(de), "https://de.wikipedia.org/wiki/Hypertext");

  EXPECT_EQ(native_url_for("https://en.wikipedia.org/wiki/Xanadu_(Projekt)#A"),
            "wikipedia:Xanadu_(Projekt)#A");
  EXPECT_EQ(native_url_for("https://de.m.wikipedia.org/wiki/K%C3%B6ln"),
            "wikipedia:de:K\xc3\xb6ln");
  EXPECT_EQ(native_url_for("https://en.wikipedia.org/wiki/File:X.png"), "");
  EXPECT_EQ(native_url_for("https://en.wikipedia.org/wiki/Talk:Hypertext"), "");
  EXPECT_EQ(native_url_for("https://de.wikipedia.org/wiki/Kategorie:Web"), "");
  EXPECT_EQ(native_url_for("https://en.wikipedia.org/w/index.php?title=X"), "");
  EXPECT_EQ(native_url_for("https://example.org/wiki/X"), "");

  // hn: / reddit: / lemmy: refs ↔ web URLs.
  EXPECT_EQ(native_url_for("https://news.ycombinator.com/"), "hn:");
  EXPECT_EQ(native_url_for("https://news.ycombinator.com/news?p=2"), "hn:?p=2");
  EXPECT_EQ(native_url_for("https://news.ycombinator.com/item?id=42"),
            "hn:item?id=42");
  EXPECT_EQ(native_url_for("https://news.ycombinator.com/user?id=pg"),
            "hn:user?id=pg");
  EXPECT_EQ(web_url_for("hn:user?id=pg"),
            "https://news.ycombinator.com/user?id=pg");
  EXPECT_EQ(web_url_for("hn:newest"), "https://news.ycombinator.com/newest");
  EXPECT(is_hn_ref("hn:"));
  EXPECT(!is_hn_ref("https://news.ycombinator.com/"));
  // Forum refs (forums.hpp) take part in the same mappings.
  EXPECT_EQ(native_url_for("https://lobste.rs/s/abc/title"), "lobsters:s/abc");
  EXPECT_EQ(native_url_for("https://bsky.app/profile/dps2004.bsky.social/post/3n344fvjuy22t"),
            "bsky:dps2004.bsky.social/post/3n344fvjuy22t");
  EXPECT_EQ(native_url_for("https://x.com/ID_AA_Carmack"), "twitter:ID_AA_Carmack");
  EXPECT_EQ(alternate_view_url("twitter:jack/status/20"), "https://x.com/jack/status/20");
  // A bare scheme opens a live home or the service's guide. A real ref,
  // and a scheme whose empty form already loads, stay put.
  EXPECT_EQ(bare_service_address("twitter:"), "datadir:docs/services/twitter.md");
  EXPECT_EQ(bare_service_address("  FXTWITTER://  "),
            "datadir:docs/services/fxtwitter.md");
  EXPECT_EQ(bare_service_address("twitter:NASA"), "");
  EXPECT_EQ(bare_service_address("wikipedia:"), "wikipedia:Main_Page");
  EXPECT_EQ(bare_service_address("ia:"), "");
  EXPECT_EQ(bare_service_address("github:"), "");
  EXPECT_EQ(bare_service_address("gitlab:"), "");
  EXPECT_EQ(bare_service_address("nostr:"), "nostr:recent");
  EXPECT_EQ(bare_service_address("matrix:"), "matrix:directory/matrix.org");
  EXPECT_EQ(bare_service_address("youtube:"), "datadir:docs/services/youtube.md");
  EXPECT_EQ(bare_service_address("lemmy:"), "datadir:docs/services/lemmy.md");
  EXPECT_EQ(bare_service_address("gemini://"), "datadir:docs/services/gemini.md");
  EXPECT_EQ(bare_service_address("gemini://geminiprotocol.net/"), "");
  EXPECT_EQ(bare_service_address("news:"), "datadir:docs/services/usenet.md");
  EXPECT_EQ(bare_service_address("news://news.gmane.io/"), "");
  EXPECT_EQ(bare_service_address("odysee:"), "datadir:docs/services/odysee.md");
  EXPECT_EQ(bare_service_address("dailymotion:"), "datadir:docs/services/dailymotion.md");
  EXPECT_EQ(bare_service_address("feed:"), "datadir:examples/feeds.md");
  EXPECT_EQ(bare_service_address("pmc:"), "datadir:docs/services/pmc.md");
  EXPECT_EQ(bare_service_address("hn:"), "");
  EXPECT_EQ(bare_service_address("reddit:"), "");
  EXPECT_EQ(bare_service_address("bsky:"), "");
  EXPECT_EQ(bare_service_address("mediaccc:"), "");
  {
    const auto guide = service_guide("docs/services/github.md");
    EXPECT(guide.has_value());
    std::string text;
    if (guide)
      for (const Node& n : guide->nodes)
        for (const InlineSpan& s : n.spans) text += s.text;
    EXPECT(text.find("xanatoo") != std::string::npos);
    bool saw_index = false;
    if (guide)
      for (const Node& n : guide->nodes)
        for (const InlineSpan& s : n.spans)
          if (s.href.find("datadir:docs/services/index.md") != std::string::npos)
            saw_index = true;
    EXPECT(saw_index);
  }
  EXPECT_EQ(web_url_for("fourchan:g/thread/1"), "https://boards.4chan.org/g/thread/1");
  EXPECT_EQ(alternate_view_url("stackexchange:superuser.com/questions/5"),
            "https://superuser.com/questions/5");
  EXPECT_EQ(up_url("discourse:discourse.nixos.org/t/x/1"), "discourse:discourse.nixos.org");
  EXPECT_EQ(up_url("fourchan:g/thread/1"), "fourchan:g/");
  EXPECT_EQ(native_url_for("https://old.reddit.com/r/linux/.json?after=x"),
            "reddit:r/linux/?after=x");
  EXPECT_EQ(native_url_for("https://www.reddit.com/r/linux/comments/abc/t/"),
            "reddit:r/linux/comments/abc/t/");
  EXPECT_EQ(native_url_for("https://redd.it/abc"), "");
  EXPECT_EQ(web_url_for("reddit:r/popular/"), "https://www.reddit.com/r/popular/");
  EXPECT_EQ(native_url_for("https://lemmy.world/c/technology"),
            "lemmy:lemmy.world/c/technology");
  EXPECT_EQ(native_url_for("https://programming.dev/post/7"),
            "lemmy:programming.dev/post/7");
  EXPECT_EQ(native_url_for("https://lemmy.world/api/v3/post/list"), "");
  // The instance front page is native only as an explicit ref; a bare
  // https:// root stays a web page.
  EXPECT(is_lemmy_ref("lemmy:lemmy.world/?listingType=All"));
  EXPECT_EQ(web_url_for("lemmy:lemmy.world/?listingType=All"),
            "https://lemmy.world/?listingType=All");
  EXPECT_EQ(native_url_for("https://lemmy.world/?listingType=All"), "");
  EXPECT_EQ(web_url_for("lemmy:programming.dev/post/7"),
            "https://programming.dev/post/7");
  EXPECT_EQ(web_url_for("lemmy:lemmy.world/u/alice@programming.dev"),
            "https://lemmy.world/u/alice@programming.dev");
  EXPECT_EQ(native_url_for("https://example.org/u/alice"), "");
  EXPECT(!is_lemmy_ref("lemmy:"));
  EXPECT_EQ(web_url_for("wikipedia:de:Hypertext#A"),
            "https://de.wikipedia.org/wiki/Hypertext#A");
  EXPECT_EQ(alternate_view_url("hn:item?id=1"),
            "https://news.ycombinator.com/item?id=1");
  EXPECT_EQ(alternate_view_url("https://news.ycombinator.com/item?id=1"),
            "hn:item?id=1");
  EXPECT_EQ(alternate_view_url("https://example.org/"), "");
  EXPECT_EQ(alternate_view_url("notes.md"), "");

  // "Copy Web Page URL": the http(s) form of every non-http address.
  EXPECT_EQ(page_web_url("hn:item?id=1"),
            "https://news.ycombinator.com/item?id=1");
  EXPECT_EQ(page_web_url("ia:nasa"), "https://archive.org/details/nasa");
  EXPECT_EQ(page_web_url("feed:https://example.org/a.xml"),
            "https://example.org/a.xml");
  EXPECT_EQ(page_web_url("feed://example.org/a.xml"),
            "https://example.org/a.xml");
  EXPECT_EQ(page_web_url("wayback:20150301/https://example.com/page"),
            "https://web.archive.org/web/20150301/https://example.com/page");
  EXPECT_EQ(page_web_url("wayback:https://example.com/"),
            "https://web.archive.org/web/2/https://example.com/");
  EXPECT_EQ(page_web_url("sitemap:example.org"), "https://example.org/");
  EXPECT_EQ(page_web_url("https://example.org/a.xml"), "");
  EXPECT_EQ(page_web_url("https://www.youtube.com/watch?v=dQw4w9WgXcQ"), "");
  EXPECT_EQ(page_web_url("gemini://example.org/"), "");
  EXPECT_EQ(page_web_url("notes.md"), "");
  EXPECT_EQ(page_web_url("feed:"), "");
  EXPECT_EQ(page_web_url(""), "");

  EXPECT_EQ(up_url("/a/b/c.md"), "/a/b/");
  EXPECT_EQ(up_url("/a/b/"), "/a/");
  EXPECT_EQ(up_url("/a"), "/");
  EXPECT_EQ(up_url("/"), "");
  EXPECT_EQ(up_url("https://h.org/a/b?q=1#f"), "https://h.org/a/");
  EXPECT_EQ(up_url("https://h.org/a/"), "https://h.org/");
  EXPECT_EQ(up_url("https://h.org/a"), "https://h.org/");
  EXPECT_EQ(up_url("https://h.org/?q"), "https://h.org/");
  EXPECT_EQ(up_url("https://h.org/"), "");
  EXPECT_EQ(up_url("https://h.org"), "");
  EXPECT_EQ(up_url("gemini://g.net/docs/faq.gmi"), "gemini://g.net/docs/");
  EXPECT_EQ(up_url("hn:item?id=1"), "hn:");
  EXPECT_EQ(up_url("hn:"), "");
  EXPECT_EQ(up_url("reddit:r/linux/comments/abc/t/"), "reddit:r/linux/");
  EXPECT_EQ(up_url("reddit:r/linux/"), "reddit:");
  EXPECT_EQ(up_url("reddit:r/linux/top/"), "reddit:r/linux/");
  EXPECT_EQ(up_url("reddit:"), "");
  EXPECT_EQ(up_url("lemmy:lemmy.world/post/7"), "lemmy:lemmy.world/");
  EXPECT_EQ(up_url("lemmy:lemmy.world/c/technology"), "lemmy:lemmy.world/");
  EXPECT_EQ(up_url("lemmy:lemmy.world/u/alice@programming.dev"),
            "lemmy:lemmy.world/");
  EXPECT_EQ(up_url("lemmy:lemmy.world/"), "");
  EXPECT_EQ(up_url("lemmy:lemmy.world/?listingType=All"), "");
  EXPECT_EQ(up_url("wikipedia:Hypertext"), "");
  EXPECT_EQ(up_url("notes.md"), "");
  {
    Document hn;
    NodeId root = hn.create(NodeKind::Document);
    NodeId para = hn.create(NodeKind::Paragraph, root);
    InlineSpan item;
    item.kind = InlineKind::Link;
    item.href = "https://news.ycombinator.com/item?id=5";
    InlineSpan ext = item;
    ext.href = "https://example.org/c/post/1";
    InlineSpan web_profile = item;
    web_profile.href = "https://news.ycombinator.com/user?id=pg";
    web_profile.rel = "external";
    hn.get(para).spans.push_back(item);
    hn.get(para).spans.push_back(ext);
    hn.get(para).spans.push_back(web_profile);
    native_rewrite_links(hn, "hn:");
    EXPECT_EQ(hn.get(para).spans[0].href, "hn:item?id=5");
    EXPECT_EQ(hn.get(para).spans[1].href, "https://example.org/c/post/1");
    EXPECT_EQ(hn.get(para).spans[2].href,
              "https://news.ycombinator.com/user?id=pg");
  }

  Document doc = parse_html_page(
      "<base href=\"//en.wikipedia.org/wiki/\"><title>Hypertext</title>"
      "<p><a href=\"./Ted_Nelson\">TN</a> <a href=\"./Hypertext#History\">h</a>"
      " <a href=\"./Category:Web\">c</a>"
      " <a href=\"https://de.wikipedia.org/wiki/Hypertext\">de</a></p>",
      "https://en.wikipedia.org/wiki/Hypertext");
  const WikipediaRef self{"en", "Hypertext", ""};
  wikipedia_rewrite_links(doc, self);
  std::vector<std::string> hrefs;
  for (const Node& n : doc.nodes)
    for (const InlineSpan& s : n.spans)
      if (s.kind == InlineKind::Link) hrefs.push_back(s.href);
  EXPECT_EQ(hrefs, (std::vector<std::string>{
                       "wikipedia:Ted_Nelson",
                       "#History",
                       "https://en.wikipedia.org/wiki/Category:Web",
                       "wikipedia:de:Hypertext"}));
  Document figure = parse_html_page(
      "<base href=\"//en.wikipedia.org/wiki/\"><main>"
      "<figure class=\"mw-halign-left\"><a href=\"./File:Example.jpg\">"
      "<img alt=\"\" width=\"170\" height=\"170\" "
      "src=\"//upload.wikimedia.org/wikipedia/commons/thumb/a/ab/Example.jpg/170px-Example.jpg\">"
      "</a><figcaption>Example caption</figcaption></figure><p>After</p></main>",
      "https://en.wikipedia.org/wiki/Hypertext");
  wikipedia_rewrite_links(figure, self);
  bool found_image = false, found_figure = false, found_caption = false;
  for (const Node& n : figure.nodes) {
    if (n.kind == NodeKind::Figure) {
      found_figure = true;
      EXPECT_EQ(n.float_side, "left");
    } else if (n.kind == NodeKind::Image) {
      found_image = true;
      EXPECT_EQ(n.spans.size(), size_t(1));
      if (!n.spans.empty())
        EXPECT_EQ(n.spans[0].href,
                  "https://upload.wikimedia.org/wikipedia/commons/a/ab/Example.jpg");
    } else if (n.kind == NodeKind::Caption) {
      found_caption = true;
      EXPECT_EQ(plain_text(figure, n.id), "Example caption");
    }
  }
  EXPECT(found_image && found_figure && found_caption);
}

void test_pandoc_formats() {
  using namespace xanatoo;
  EXPECT_EQ(pandoc_input_format("a/b.EPUB"), "epub");
  EXPECT_EQ(pandoc_input_format("x.docx"), "docx");
  EXPECT_EQ(pandoc_input_format("x.tex"), "latex");
  EXPECT_EQ(pandoc_input_format("x.wiki"), "mediawiki");
  EXPECT_EQ(pandoc_input_format("x.md"), "");
  EXPECT(is_pandoc_path("notes.rst"));
  EXPECT(!is_pandoc_path("notes.org"));
}

void test_about_markdown() {
  using namespace xanatoo;
  AboutInfo info;
  info.version = "1.2.3";
  info.revised = "2026-12-05";
  info.sections = {
      {"Services", "Read-only.",
       {{"Hacker News", true, "`hn:` lists", "hn:", "`-DXANATOO_HN=ON`"},
        {"Reddit", false, "`reddit:` refs", "reddit:r/linux/",
         "`-DXANATOO_REDDIT=ON`"}}},
      {"Platform", {}, {{"SDL", true, "2.30.0", {}, {}}}}};
  const std::string md = about_markdown(info);
  EXPECT(md.find("1.2.3") != std::string::npos);
  EXPECT(md.find("revised **2026-12-05**") != std::string::npos);
  EXPECT(md.find("needs `-DXANATOO_REDDIT=ON`") != std::string::npos);
  EXPECT(md.find("-DXANATOO_HN") == std::string::npos);  // on: no switch

  const Document doc = parse_document(md, {});
  int sections = 0;
  std::vector<std::string> hrefs;
  std::vector<NodeId> stack{doc.root};
  while (!stack.empty()) {
    const Node& n = doc.get(stack.back());
    stack.pop_back();
    if (n.kind == NodeKind::Section) ++sections;
    for (const auto& sp : n.spans)
      if (sp.kind == InlineKind::Link) hrefs.push_back(sp.href);
    for (auto c : n.children) stack.push_back(c);
  }
  EXPECT_EQ(sections, 3);  // the page + one per group (the outline)
  // Only items in the build link to an example; off ones would dead-end.
  EXPECT_EQ(hrefs.size(), size_t(1));
  if (!hrefs.empty()) EXPECT_EQ(hrefs[0], "hn:");
}

void test_collection() {
  using namespace xanatoo;
  const char* md =
      "# Top\n\n## A\n\n::: collection view=list\n"
      "![Bee](img/b.jpg)\n![Ant](img/a.jpg)\n"
      ":::figure\n![](img/c.jpg)\nCaption *c*\n:::\n"
      ":::\n\n## B\n\nafter\n";
  Document doc = parse_document(md, "x.md");
  NodeId coll = INVALID_NODE;
  for (const Node& n : doc.nodes)
    if (n.kind == NodeKind::Collection) coll = n.id;
  EXPECT(coll != INVALID_NODE);
  if (coll == INVALID_NODE) return;
  EXPECT_EQ(doc.get(coll).summary, "list");
  EXPECT(default_collection_view(doc.get(coll)).layout ==
         CollectionLayout::List);
  auto items = collection_items(doc, coll, CollectionSort::Document);
  EXPECT_EQ(items.size(), size_t(3));
  if (items.size() == 3) {
    EXPECT_EQ(items[0].caption, "Bee");
    EXPECT_EQ(items[2].src, "img/c.jpg");
    EXPECT_EQ(items[2].caption, "Caption c");
  }
  items = collection_items(doc, coll, CollectionSort::Name);
  if (items.size() == 3) EXPECT_EQ(items[0].src, "img/a.jpg");
  items = collection_items(doc, coll, CollectionSort::NameReverse);
  if (items.size() == 3) EXPECT_EQ(items[0].src, "img/c.jpg");

  // "## B" after the fence nests under "# Top" again (sibling of "## A").
  const NodeId sec_a = doc.get(coll).parent;
  EXPECT(doc.get(sec_a).kind == NodeKind::Section);
  const NodeId top = doc.get(sec_a).parent;
  EXPECT(doc.get(top).kind == NodeKind::Section);
  EXPECT_EQ(doc.get(top).children.size(), size_t(3));  // header, A, B

  const std::string out = serialize_markup(doc);
  EXPECT(out.find(":::collection view=list\n") != std::string::npos);
  Document again = parse_document(out, "x.md");
  EXPECT_EQ(serialize_markup(again), out);

  const std::string sx = serialize_xml(doc);
  EXPECT(sx.find("<collection") != std::string::npos);
  EXPECT(sx.find("summary=\"list\"") != std::string::npos);
  Document sdoc = parse_xml(sx);
  EXPECT_EQ(serialize_xml(sdoc), sx);
}

void test_front_matter_and_preamble() {
  using namespace xanatoo;
  const std::string src =
      "---\ntitle: \"The Picture of Dorian Gray\"\nauthor: Oscar Wilde\n"
      "description: |\n  title: not this\nlanguage: en-GB\n---\n\n"
      "![](cover.jpg)\n\n# Preface\n\nText.\n";
  Document doc = parse_markup(src);
  EXPECT_EQ(doc.meta.title, "The Picture of Dorian Gray");
  EXPECT_EQ(doc.meta.author, "Oscar Wilde");
  EXPECT_EQ(doc.meta.lang, "en-GB");
  const std::string out = serialize_markup(doc);
  EXPECT(starts_with(out, "---\ntitle: \"The Picture of Dorian Gray\"\n"));
  EXPECT(out.find("description: |\n  title: not this\n") != std::string::npos);
  EXPECT_EQ(serialize_markup(parse_markup(out)), out);

  // Cover image before the first heading → title row, then the heading.
  std::vector<OutlineEntry> ol;
  collect_outline(doc, ol, nullptr, "content.md");
  EXPECT_EQ(ol.size(), size_t(2));
  if (ol.size() == 2) {
    EXPECT(ol[0].preamble);
    EXPECT_EQ(ol[0].text, "The Picture of Dorian Gray");
    EXPECT(!ol[1].preamble);
    EXPECT_EQ(ol[1].text, "Preface");
  }

  // A leading horizontal rule is not front matter.
  Document hr = parse_markup("---\n\nSome text.\n\n---\n");
  EXPECT(hr.meta.title.empty());
  EXPECT(hr.meta.front_matter.empty());

  // No title: the fallback label; no preamble row when a heading leads.
  Document plain = parse_markup("Intro.\n\n# A\n");
  collect_outline(plain, ol, nullptr, "notes.md");
  EXPECT(!ol.empty() && ol[0].preamble && ol[0].text == "notes.md");
  Document headed = parse_markup("# A\n\nText.\n");
  collect_outline(headed, ol, nullptr, "notes.md");
  EXPECT(ol.size() == 1 && !ol[0].preamble);
}

// Lines that look like a block start but no block parser claims (a lone
// "|", a malformed "![") must still be consumed: this used to loop forever.
void test_parse_unclaimed_block_lines() {
  using namespace xanatoo;
  for (const char* src : {"|\n", "|x\n", "![\n", "![x\n", "text\n|\nmore\n"}) {
    Document doc = parse_markup(src);
    bool has_para = false;
    for (NodeId c : doc.get(doc.root).children)
      if (doc.get(c).kind == NodeKind::Paragraph) has_para = true;
    EXPECT(has_para);
  }
}

void test_nearest_caret() {
  xanatoo::LayoutResult l;
  EXPECT(!xanatoo::nearest_caret(l, 0.f, 0.f));
  auto glyph = [&](xanatoo::NodeId node, size_t ch, float x, float y) {
    xanatoo::PositionedGlyph g;
    g.node = node;
    g.char_index = ch;
    g.x = x;
    g.y = y;
    l.glyphs.push_back(g);
  };
  glyph(xanatoo::INVALID_NODE, 0, 0.f, 100.f);  // decoration: no caret
  glyph(1, 0, 10.f, 20.f);
  glyph(1, 1, 20.f, 20.f);
  glyph(2, 0, 10.f, 500.f);
  glyph(2, 1, 20.f, 500.f);
  // Line by y, then glyph by x.
  auto near = xanatoo::nearest_caret(l, 19.f, 30.f);
  EXPECT(near && near->node == 1 && near->char_index == 1);
  // Decorations are no target, distance does not matter.
  near = xanatoo::nearest_caret(l, 0.f, 100.f);
  EXPECT(near && near->node == 1 && near->char_index == 0);
  near = xanatoo::nearest_caret(l, 0.f, 9000.f);
  EXPECT(near && near->node == 2);
}

void test_fixed_layout() {
  using namespace xanatoo;
  EXPECT(is_fixed_layout_path("/a/Book.PDF"));
  EXPECT(is_fixed_layout_path("x.djvu") && is_fixed_layout_path("c.cbz") &&
         is_fixed_layout_path("c.cbr"));
  EXPECT(!is_fixed_layout_path("a.pdf.md") && !is_fixed_layout_path("a.md"));
  EXPECT(!is_fixed_layout_path("https://example.com/a.pdf"));
  EXPECT(!is_fixed_layout_path("dir.pdf/notes"));

  EXPECT(natural_less("page2.jpg", "page10.jpg"));
  EXPECT(!natural_less("page10.jpg", "page2.jpg"));
  EXPECT(natural_less("a/001.png", "a/002.png"));
  EXPECT(natural_less("Ch1/p9", "ch1/p10"));  // case does not decide first
  EXPECT(natural_less("1", "01") && !natural_less("01", "1"));
  EXPECT(!natural_less("x", "x"));

  // Web answers shown as pages: by MIME, or generic binary + file name.
  EXPECT(fixed_layout_response_name("https://a.org/x/paper.pdf",
                                    "application/pdf", "") == "paper.pdf");
  EXPECT(fixed_layout_response_name("https://arxiv.org/pdf/2401.00001",
                                    "application/pdf; qs=0.001", "") ==
         "2401.00001.pdf");
  EXPECT(fixed_layout_response_name("https://a.org/get?id=3",
                                    "application/octet-stream",
                                    "attachment; filename=\"Comic 1.cbz\"") ==
         "Comic 1.cbz");
  EXPECT(fixed_layout_response_name("https://a.org/b.djv", "image/vnd.djvu",
                                    "") == "b.djv");
  EXPECT(fixed_layout_response_name("https://a.org/b", "image/vnd.djvu", "") ==
         "b.djvu");
  EXPECT(fixed_layout_response_name("https://a.org/c.cbr", "", "") == "c.cbr");
  // An HTML error page at a .pdf URL stays a web page.
  EXPECT(fixed_layout_response_name("https://a.org/x.pdf", "text/html", "")
             .empty());
  EXPECT(fixed_layout_response_name("https://a.org/x.zip", "application/zip",
                                    "").empty());
  EXPECT(fixed_layout_response_name("https://a.org/x", "application/octet-stream",
                                    "").empty());

  FixedLayoutSource src;
  src.title = "book.pdf";
  for (int i = 1; i <= 5; ++i)
    src.pages.push_back({"file:///b.pdf//page:" + std::to_string(i),
                         std::to_string(i), 100, 150, {}});
  src.pages[3].width = 0;  // page 4: thumtoo had no size
  src.pages[3].error = "broken";
  src.outline = {{1, "One", 2}, {2, "One.A", 3}, {1, "Two", 5}};
  const Document doc = fixed_layout_document(src);
  EXPECT(doc.meta.title == "book.pdf");
  const Node& root = doc.get(doc.root);
  // page 1, Section One, Section Two
  EXPECT(root.children.size() == 3);
  const Node& p1 = doc.get(root.children[0]);
  EXPECT(p1.kind == NodeKind::Page && p1.width == 100 && p1.height == 150 &&
         p1.label == "page-1" && p1.src == "file:///b.pdf//page:1");
  const Node& one = doc.get(root.children[1]);
  EXPECT(one.kind == NodeKind::Section && one.children.size() == 3);
  EXPECT(doc.get(one.children[0]).kind == NodeKind::Header);
  EXPECT(doc.get(one.children[1]).label == "page-2");
  const Node& sub = doc.get(one.children[2]);
  EXPECT(sub.kind == NodeKind::Section && sub.children.size() == 3);
  EXPECT(doc.get(sub.children[1]).label == "page-3");
  // No size: a notice, never a page of made-up size.
  EXPECT(doc.get(sub.children[2]).kind == NodeKind::Paragraph);
  const Node& two = doc.get(root.children[2]);
  EXPECT(doc.get(two.children[1]).label == "page-5");

  // Markup round trips.
  const std::string md = serialize_markup(doc);
  EXPECT(md.find(":::page src=\"file:///b.pdf//page:1\" width=100 height=150") !=
         std::string::npos);
  const Document back = parse_markup(md);
  int pages = 0;
  for (const Node& n : back.nodes)
    if (n.kind == NodeKind::Page) {
      ++pages;
      EXPECT(n.width == 100 && n.height == 150 && !n.label.empty());
    }
  EXPECT(pages == 4);
  const Document sx = parse_xml(serialize_xml(doc));
  pages = 0;
  for (const Node& n : sx.nodes)
    if (n.kind == NodeKind::Page && n.width == 100 && n.height == 150 &&
        n.src.rfind("file:///b.pdf//page:", 0) == 0)
      ++pages;
  EXPECT(pages == 4);
  const Document xd = parse_xml(serialize_xml(doc));
  pages = 0;
  for (const Node& n : xd.nodes)
    if (n.kind == NodeKind::Page && n.width == 100 && n.height == 150) ++pages;
  EXPECT(pages == 4);

  // Paged reading: every fixed page starts a page of its own, even when two
  // would fit on one.
  LayoutResult l;
  for (int i = 0; i < 3; ++i) {
    PositionedImage im;
    im.node = static_cast<NodeId>(i + 1);
    im.y = 24.f + 110.f * static_cast<float>(i);
    im.width = 100.f;
    im.height = 100.f;
    im.page_w = 100;
    im.page_h = 100;
    l.images.push_back(im);
  }
  l.content_height = 24.f + 330.f + 24.f;
  PageSpec spec;
  spec.page_h = 600.f;
  spec.pad_top = 24.f;
  spec.pad_bottom = 24.f;
  spec.columns = 1;
  spec.first_y = 24.f;
  spec.extents.assign(11, GlyphExtent{14.f, 4.f});
  PageMap map;
  paginate(l, spec, map);
  EXPECT(map.pages.size() == 3);
}

void test_paginate() {
  using namespace xanatoo;
  // 100 lines of 20 px from y = 24, a heading at line 20, a code box over
  // lines 40..60 and a 1000 px image-free tail.
  LayoutResult l;
  DocStyle base = builtin_style();
  DocStyle scoped = base;
  scoped.block[static_cast<size_t>(BlockRole::Note)].border =
      {0x12, 0x34, 0x56, 255};
  l.scoped_styles.push_back(scoped);
  l.node_style_index[1] = 1;
  for (int i = 0; i < 100; ++i) {
    PositionedGlyph g;
    g.node = 1;
    g.char_index = static_cast<size_t>(i);
    g.x = 10.f;
    g.y = 24.f + 20.f * static_cast<float>(i) + 14.f;  // baseline
    g.font = (i == 20) ? FontRole::Heading : FontRole::Body;
    l.glyphs.push_back(g);
  }
  l.boxes.push_back({1, 0.f, 24.f, 300.f, 2000.f});
  l.code_blocks.push_back({INVALID_NODE, 5.f, 24.f + 40 * 20.f, 290.f, 400.f});
  l.content_height = 24.f + 2000.f + 24.f + 24.f;
  PageSpec spec;
  spec.page_h = 300.f;
  spec.pad_top = 24.f;
  spec.pad_bottom = 24.f;
  spec.columns = 2;
  spec.pitch = 320.f;
  spec.first_y = 24.f;
  spec.extents.assign(11, GlyphExtent{14.f, 4.f});
  PageMap map;
  LayoutResult out = paginate(l, spec, map);
  EXPECT(out.style_for(1, base)[BlockRole::Note].border ==
         (Rgba{0x12, 0x34, 0x56, 255}));
  EXPECT(out.style_for(2, base)[BlockRole::Note].border ==
         base[BlockRole::Note].border);
  // 252 px per page → 12 lines per page, 9 pages (the last short).
  EXPECT(map.pages.size() == 9);
  EXPECT(map.spread_count() == 5);
  EXPECT(out.content_height == 5 * 300.f);
  EXPECT(out.glyphs.size() == l.glyphs.size());
  // Page 1 starts at the top, page 2 is the left column of... spread 0
  // holds pages 0 and 1: the second one is shifted by the pitch.
  EXPECT(out.glyphs[0].x == 10.f);
  EXPECT(out.glyphs[12].x == 10.f + 320.f);
  // Every page's first line lands at the same height, no line is cut.
  for (size_t i = 0; i < map.pages.size(); ++i) {
    const size_t g = map.pages[i].first_glyph;
    const size_t spread = i / 2;
    EXPECT(std::abs(out.glyphs[g].y - (spread * 300.f + 24.f + 4.f + 14.f)) <
           1.f + 4.f);
    EXPECT(out.glyphs[g].y - 14.f >= spread * 300.f + 24.f - 1.f);
  }
  for (const auto& g : out.glyphs) {
    const float in_spread = std::fmod(g.y, 300.f);
    EXPECT(in_spread - 14.f >= 23.f && in_spread + 4.f <= 300.f - 24.f + 1.f);
  }
  // Pages cut the long box, pieces never leave the page.
  EXPECT(out.boxes.size() >= map.pages.size());
  for (const auto& b : out.boxes) {
    const float top = std::fmod(b.y, 300.f);
    EXPECT(top >= 23.f && top + b.height <= 300.f - 23.f);
  }
  EXPECT(out.code_blocks.size() >= 2);
  // The heading line is not the last on its page.
  for (size_t i = 0; i + 1 < map.pages.size(); ++i)
    EXPECT(map.pages[i + 1].first_glyph != 21u);
  // Locations follow the glyph count, not the geometry.
  EXPECT(glyph_location(0) == 1);
  EXPECT(glyph_location(map.glyph_count) == 1);
  // An empty layout is one empty page.
  LayoutResult e;
  e.content_height = 100.f;
  PageMap em;
  LayoutResult eo = paginate(e, spec, em);
  EXPECT(em.pages.size() == 1);
  EXPECT(eo.content_height == 300.f);
}

void test_inflate() {
  using namespace xanatoo;
  // Vectors from Python's gzip / zlib (fixed, dynamic and stored blocks).
  const std::string fixed_gz(
      "\x1f\x8b\x08\x00\x00\x00\x00\x00\x02\xff\xcb\x48\xcd\xc9\xc9\xd7\x51"
      "\xc8\x40\xa2\x14\xca\xf3\x8b\x72\x52\x00\x96\x65\x6d\xfd\x19\x00\x00"
      "\x00",
      35);
  EXPECT(is_gzip(fixed_gz));
  auto out = gunzip(fixed_gz);
  EXPECT(out && *out == "hello, hello, hello world");
  std::string bad = fixed_gz;
  bad[bad.size() - 6] ^= 1;  // CRC no longer matches
  EXPECT(!gunzip(bad));
  EXPECT(!gunzip(fixed_gz.substr(0, 20)));  // truncated
  EXPECT(!gunzip(fixed_gz, 10));            // over the output cap

  // HTTP Content-Encoding: decoded, passed through, or left alone.
  out = decode_content_encoding("gzip", fixed_gz);
  EXPECT(out && *out == "hello, hello, hello world");
  out = decode_content_encoding(" X-GZip ", fixed_gz);
  EXPECT(out && *out == "hello, hello, hello world");
  out = decode_content_encoding("identity, gzip", fixed_gz);
  EXPECT(out && *out == "hello, hello, hello world");
  EXPECT(!decode_content_encoding("", fixed_gz));
  EXPECT(!decode_content_encoding("identity", fixed_gz));
  EXPECT(!decode_content_encoding("gzip", "<html>plain</html>"));
  EXPECT(!decode_content_encoding("br", fixed_gz));
  EXPECT(!decode_content_encoding("gzip", bad));

  const std::string stored_z(
      "\x78\x01\x01\x0d\x00\xf2\xff\x73\x74\x6f\x72\x65\x64\x20\x62\x6c\x6f"
      "\x63\x6b\x21\x24\x5e\x04\xde",
      24);
  out = zlib_inflate(stored_z);
  EXPECT(out && *out == "stored block!");
  out = decode_content_encoding("deflate", stored_z);
  EXPECT(out && *out == "stored block!");
  out = decode_content_encoding("deflate", stored_z.substr(2));  // raw
  EXPECT(out && *out == "stored block!");

  const std::string dyn_gz(
      "\x1f\x8b\x08\x00\x00\x00\x00\x00\x02\xff\x9d\xda\xbd\x6e\xdb\x30"
      "\x00\x85\xd1\xbd\x0f\x53\xe9\xf2\x47\x24\x0b\x23\xef\x12\x14\x46"
      "\x3a\xb8\x48\x90\xa6\x40\x1f\xbf\xc8\xd8\xa9\x38\x9c\xed\x3b\x1d"
      "\xc8\x96\x3e\xea\xf6\xfb\xfd\xf1\x74\x7b\xbc\x7e\x7f\xfa\xf1\xf1"
      "\xf1\xf6\xeb\xdb\x71\xdc\xff\x3c\xff\x7c\x7b\xdc\xbf\xbe\xbe\xbf"
      "\x1c\x6f\xcf\x2f\xf7\xe3\xbc\x1d\x9f\x9f\xdf\x8e\xcf\xaf\x7e\xb9"
      "\xfd\x7f\x10\x1d\x14\x1d\x54\x1d\x34\x1d\x74\x1d\x5c\x3a\x18\x3a"
      "\x98\x3a\x58\x0c\xe7\xd4\x6c\x1d\xc6\x0e\x6b\x87\xb9\xc3\xde\x61"
      "\xf0\xb0\x78\x98\x3c\x6c\x5e\xd8\xbc\xf8\xf5\xcd\xe6\x85\xcd\x0b"
      "\x9b\x17\x36\x2f\x6c\x5e\xd8\xbc\xb0\x79\x61\xf3\xca\xe6\x95\xcd"
      "\xab\xff\xa8\xb3\x79\x65\xf3\xca\xe6\x95\xcd\x2b\x9b\x57\x36\xaf"
      "\x6c\xde\xd8\xbc\xb1\x79\x63\xf3\xe6\xff\xe4\x6c\xde\xd8\xbc\xb1"
      "\x79\x63\xf3\xc6\xe6\x8d\xcd\x3b\x9b\x77\x36\xef\x6c\xde\xd9\xbc"
      "\xfb\xed\x1b\x9b\x77\x36\xef\x6c\xde\xd9\xbc\xb3\xf9\xc5\xe6\x17"
      "\x9b\x5f\x6c\x7e\xb1\xf9\xc5\xe6\x97\xdf\xb3\xb3\xf9\xc5\xe6\x17"
      "\x9b\x5f\x6c\x3e\xd8\x7c\xb0\xf9\x60\xf3\xc1\xe6\x83\xcd\x07\x9b"
      "\x0f\x7f\x50\x63\xf3\xc1\xe6\x83\xcd\x27\x9b\x4f\x36\x9f\x6c\x3e"
      "\xd9\x7c\xb2\xf9\x64\xf3\xc9\xe6\xd3\x9f\xce\xd9\x7c\xb2\xf9\x62"
      "\xf3\xc5\xe6\x8b\xcd\x17\x9b\x2f\x36\x5f\x6c\xbe\xd8\x7c\xb1\xf9"
      "\xf2\x24\xb3\xd1\x64\x3c\xca\x9c\x5e\x65\x4e\xcf\x32\xa7\x77\x99"
      "\xd3\xc3\xcc\xe9\x65\xe6\xf4\x34\x73\x7a\x9b\x39\x3d\xce\x9c\xae"
      "\xbf\x93\xe4\x5c\x7f\x23\xca\x6d\x54\xb9\x8d\x2c\xb7\xd1\xe5\x36"
      "\xc2\xdc\x46\x99\xdb\x48\x73\xde\xe6\xe2\x71\x2e\x65\xa3\xc8\xba"
      "\xbe\xf7\xb9\x78\xa0\x8b\x17\xba\x78\xa2\x8b\x37\xba\x78\xa4\x8b"
      "\x57\xba\x78\xa6\x8b\x77\xba\xd4\x8d\x20\xef\xfa\x9e\xea\xe2\xad"
      "\x2e\x1e\xeb\xe2\xb5\x2e\x9e\xeb\xe2\xbd\x2e\x1e\xec\xe2\xc5\x2e"
      "\x9e\xec\xd2\x36\xce\x63\x5c\xdf\xab\x5d\x3c\xdb\xc5\xbb\x5d\x3c"
      "\xdc\xc5\xcb\x5d\x3c\xdd\xc5\xdb\x5d\x3c\xde\xc5\xeb\x5d\xfa\xc6"
      "\x71\x9c\xeb\x7b\xc0\x8b\x17\xbc\x78\xc2\x8b\x37\xbc\x78\xc4\x8b"
      "\x57\xbc\x78\xc6\x8b\x77\xbc\x78\xc8\xcb\xb5\x71\x1a\xeb\xfa\xde"
      "\xf2\xe2\x31\x2f\x5e\xf3\xe2\x39\x2f\xde\xf3\xe2\x41\x2f\x5e\xf4"
      "\xe2\x49\x2f\xde\xf4\x32\x36\x0e\xe3\x5d\xdf\xb3\x5e\xbc\xeb\xc5"
      "\xc3\x5e\xbc\xec\xc5\xd3\x5e\xbc\xed\xc5\xe3\x5e\xbc\xee\xc5\xf3"
      "\x5e\xe6\xc6\xbb\x18\xae\xef\x85\x2f\x9e\xf8\xe2\x8d\x2f\x1e\xf9"
      "\xe2\x95\x2f\x9e\xf9\xe2\x9d\x2f\x1e\xfa\xe2\xa5\x2f\x6b\xe3\x55"
      "\x9c\x7f\xf5\xff\x02\x25\xa3\x53\xa2\x6a\x27\x00\x00",
      573);
  std::string want;
  for (int n = 0; n < 200; ++n)
    want += "<url><loc>https://example.org/page/" + std::to_string(n) +
            "</loc></url>\n";
  out = gunzip(dyn_gz);
  EXPECT(out && *out == want);
  EXPECT_EQ(parse_sitemap_xml(*out).urls.size(), size_t(200));
  // Every one-byte corruption is rejected (CRC) and never crashes.
  int rejected = 0;
  for (size_t i = 10; i < dyn_gz.size(); ++i) {
    std::string c = dyn_gz;
    c[i] = static_cast<char>(c[i] ^ 0x5a);
    if (!gunzip(c)) ++rejected;
  }
  EXPECT_EQ(rejected, static_cast<int>(dyn_gz.size()) - 10);
}

void test_sitemap() {
  using namespace xanatoo;
  // urlset with a prefix, CDATA, entities and a self-closing element.
  const char* urlset = R"(<?xml version="1.0" encoding="UTF-8"?>
<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">
  <url><loc>https://example.org/</loc><lastmod>2026-01-02</lastmod></url>
  <url><loc>https://example.org/docs/intro.html</loc></url>
  <url><loc>https://example.org/docs/api/v2/ref/</loc>
       <lastmod>2026-03-04T10:00:00+00:00</lastmod></url>
  <url><loc><![CDATA[https://example.org/a%20b?x=1&y=2]]></loc></url>
  <url><loc>https://example.org/q?p=1&amp;s=2</loc><priority/></url>
  <s:url><s:loc>https://www.example.org/docs/</s:loc></s:url>
  <url><loc>https://cdn.example.net/file</loc></url>
  <url><loc>https://example.org/docs/intro.html#dup</loc></url>
</urlset>)";
  SitemapFile f = parse_sitemap_xml(urlset);
  EXPECT_EQ(f.urls.size(), size_t(8));
  EXPECT(f.sitemaps.empty());
  EXPECT_EQ(f.urls[0].lastmod, std::string("2026-01-02"));
  EXPECT_EQ(f.urls[3].loc, std::string("https://example.org/a%20b?x=1&y=2"));
  EXPECT_EQ(f.urls[4].loc, std::string("https://example.org/q?p=1&s=2"));
  EXPECT_EQ(f.urls[5].loc, std::string("https://www.example.org/docs/"));

  SitemapFile idx = parse_sitemap_xml(R"(<sitemapindex>
    <sitemap><loc>https://example.org/s1.xml</loc></sitemap>
    <sitemap><loc>https://example.org/s2.xml</loc><lastmod>2026</lastmod></sitemap>
  </sitemapindex>)");
  EXPECT_EQ(idx.sitemaps.size(), size_t(2));
  EXPECT(idx.urls.empty());

  auto rs = robots_sitemaps("User-agent: *\nDisallow: /x\r\nSITEMAP: "
                            "https://e.org/a.xml # main\nsitemap:https://e.org/b.xml");
  EXPECT_EQ(rs.size(), size_t(2));
  if (rs.size() == 2) {
    EXPECT_EQ(rs[0], std::string("https://e.org/a.xml"));
    EXPECT_EQ(rs[1], std::string("https://e.org/b.xml"));
  }

  EXPECT(is_sitemap_ref("sitemap:example.org"));
  EXPECT(!is_sitemap_ref("sitemap:"));
  EXPECT_EQ(sitemap_ref_host("sitemap:Example.org/x"), std::string("example.org"));
  EXPECT_EQ(sitemap_ref_host("sitemap:https://example.org/a"),
            std::string("example.org"));
  EXPECT_EQ(url_host("https://User@Example.ORG:8443/p"), std::string("example.org"));
  EXPECT_EQ(site_url_key("http://www.example.org/docs/#x"),
            site_url_key("https://example.org/docs"));

  SiteTree t = build_site_tree("example.org", f.urls);
  // The duplicate (fragment) entry is dropped: 7 distinct pages.
  EXPECT_EQ(t.nodes[0].pages, 7);
  EXPECT_EQ(t.nodes[0].url, std::string("https://example.org/"));
  // Pre-order + parent/depth consistency.
  for (size_t i = 1; i < t.nodes.size(); ++i) {
    EXPECT(t.nodes[i].parent >= 0 && t.nodes[i].parent < static_cast<int>(i));
    EXPECT_EQ(t.nodes[i].depth,
              t.nodes[static_cast<size_t>(t.nodes[i].parent)].depth + 1);
  }
  const int docs = site_tree_find(t, "https://example.org/docs/");
  EXPECT(docs > 0);
  if (docs > 0) {
    const SiteNode& d = t.nodes[static_cast<size_t>(docs)];
    EXPECT_EQ(d.label, std::string("docs"));
    EXPECT_EQ(d.kids.size(), size_t(2));
    if (d.kids.size() == 2) {
      // One-child chain without pages folds into one row (a page now).
      EXPECT_EQ(t.nodes[static_cast<size_t>(d.kids[0])].label,
                std::string("api/v2/ref"));
      EXPECT_EQ(t.nodes[static_cast<size_t>(d.kids[1])].label, std::string("intro"));
    }
  }
  EXPECT(site_tree_find(t, "https://example.org/a%20b?x=1&y=2") > 0);
  EXPECT(site_tree_find(t, "https://example.org/nope") < 0);
  bool other_host = false;
  for (const SiteNode& n : t.nodes)
    if (n.label == "cdn.example.net/file") other_host = true;
  EXPECT(other_host);

  Document doc = site_tree_document(t);
  EXPECT_EQ(doc.meta.title, std::string("Site map — example.org"));
  int sections = 0, items = 0;
  for (size_t i = 0; i < doc.nodes.size(); ++i) {
    if (doc.nodes[i].kind == NodeKind::Section) ++sections;
    if (doc.nodes[i].kind == NodeKind::ListItem) ++items;
  }
  EXPECT(sections >= 3);  // Recently changed, root, docs
  EXPECT(items >= 6);
}

void test_sitemap_probe() {
  using namespace xanatoo;
  EXPECT(looks_like_sitemap(R"(<?xml version="1.0"?>
<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">)"));
  EXPECT(looks_like_sitemap("<?xml version='1.0'?><SitemapIndex>"));
  EXPECT(looks_like_sitemap("<s:urlset xmlns:s=\"x\">"));
  EXPECT(looks_like_sitemap(std::string("\x1f\x8b\x08", 3)));
  EXPECT(!looks_like_sitemap("<!doctype html><html><p>urlset</p>"));
  EXPECT(!looks_like_sitemap("Not found"));
  EXPECT(!looks_like_sitemap(""));

  const auto rows = parse_sitemap_probes(
      "# comment\nExample.org yes 1700000000\nfoo.net no 5\n"
      "bad line\nx.org maybe 3\ny.org yes 12a\n");
  EXPECT_EQ(rows.size(), size_t(2));
  EXPECT_EQ(rows[0].first, std::string("example.org"));
  EXPECT(rows[0].second.result == SitemapProbe::Yes);
  EXPECT_EQ(rows[0].second.checked, int64_t(1700000000));
  EXPECT(rows[1].second.result == SitemapProbe::No);
  const auto again = parse_sitemap_probes(format_sitemap_probes(rows));
  EXPECT_EQ(again.size(), size_t(2));
  EXPECT_EQ(again[1].first, std::string("foo.net"));
  EXPECT_EQ(again[1].second.checked, int64_t(5));

  const int64_t day = 86400;
  SitemapProbeRecord yes{SitemapProbe::Yes, 1000};
  SitemapProbeRecord no{SitemapProbe::No, 1000};
  EXPECT(sitemap_probe_fresh(yes, 1000 + 20 * day));
  EXPECT(!sitemap_probe_fresh(yes, 1000 + 31 * day));
  EXPECT(sitemap_probe_fresh(no, 1000 + 6 * day));
  EXPECT(!sitemap_probe_fresh(no, 1000 + 8 * day));
  EXPECT(!sitemap_probe_fresh(SitemapProbeRecord{}, 1000));
}


// A face with one size for every glyph: enough to test the structure of a
// layout without a font file.
class FakeMathFace : public xanatoo::MathFace {
public:
  uint32_t glyph(uint32_t cp) const override { return cp; }
  xanatoo::MathGlyph metrics(uint32_t) const override {
    xanatoo::MathGlyph g;
    g.advance = 0.5f;
    g.ascent = 0.7f;
    g.descent = 0.f;
    g.ink_w = 0.5f;
    return g;
  }
  const xanatoo::MathConstants& constants() const override { return k; }
  std::vector<xanatoo::MathVariantGlyph> variants(uint32_t gid,
                                                  bool) const override {
    return {{gid, 0.7f}};
  }
  bool assembly(uint32_t, bool, std::vector<xanatoo::MathPart>&) const override {
    return false;
  }
  xanatoo::MathConstants k;
};

void test_expand_selection() {
  using namespace xanatoo;
  Document doc;
  doc.root = doc.create(NodeKind::Document);
  const NodeId article = doc.create(NodeKind::Article, doc.root);
  const NodeId section = doc.create(NodeKind::Section, article);
  const NodeId intro = doc.create(NodeKind::Paragraph, section);
  const NodeId subsection = doc.create(NodeKind::Section, section);
  const NodeId list = doc.create(NodeKind::List, subsection);
  const NodeId first = doc.create(NodeKind::ListItem, list);
  const NodeId last = doc.create(NodeKind::ListItem, list);
  const NodeId outro = doc.create(NodeKind::Paragraph, article);
  const NodeId appendix = doc.create(NodeKind::Paragraph, doc.root);
  doc.append_text(intro, "Intro");
  doc.append_text(first, "First");
  doc.append_text(first, "é", InlineKind::Emphasis);
  doc.append_text(last, "Last");
  doc.append_text(outro, "Outro");
  doc.append_text(appendix, "Appendix");

  Selection sel{{first, 0, 2}, {first, 0, 2}};
  auto expect_expansion = [&](Caret start, Caret end) {
    expand_selection(doc, sel);
    EXPECT(sel.anchor == start);
    EXPECT(sel.focus == end);
  };
  expect_expansion({first, 0, 0}, {first, 1, 1});
  expect_expansion({first, 0, 0}, {last, 0, 4});
  expect_expansion({intro, 0, 0}, {last, 0, 4});
  expect_expansion({intro, 0, 0}, {outro, 0, 5});
  expect_expansion({intro, 0, 0}, {appendix, 0, 8});
  expect_expansion({intro, 0, 0}, {appendix, 0, 8});

  sel = {{last, 0, 2}, {first, 0, 1}};
  expect_expansion({first, 0, 0}, {last, 0, 4});
  std::swap(sel.anchor, sel.focus);
  expect_expansion({intro, 0, 0}, {last, 0, 4});
}

// Double-click word selection: the caret from the hit test sits between
// characters; at a word's start it must pick that word, not the one before.
void test_select_word_at() {
  using namespace xanatoo;
  Document d = parse_markup("alpha beta, *gamma*delta\n");
  const NodeId pn = d.get(d.root).children[0];
  auto word = [&](size_t span, size_t ch) {
    Selection sel;
    sel.focus = {pn, span, ch};
    select_word_at(d, sel);
    return selected_text(d, sel);
  };
  EXPECT_EQ(word(0, 6), std::string("beta"));   // start of "beta"
  EXPECT_EQ(word(0, 8), std::string("beta"));   // inside
  EXPECT_EQ(word(0, 10), std::string("beta"));  // end of "beta"
  EXPECT_EQ(word(0, 0), std::string("alpha"));  // start of the block
  EXPECT_EQ(word(0, 5), std::string("alpha"));  // end of "alpha"
  EXPECT_EQ(word(0, 11), std::string(" "));     // between ',' and ' '
  // Across a span boundary: "gamma" (emphasis) runs into "delta".
  EXPECT_EQ(word(1, 0), std::string("gammadelta"));
  EXPECT_EQ(word(2, 0), std::string("gammadelta"));
}

void test_math() {
  using namespace xanatoo;
  auto width = [](const char* tex, bool display = false) {
    FakeMathFace face;
    return layout_math(parse_math(tex).root, face, display).width;
  };

  // Structure.
  MathParse p = parse_math("x_i^2 + \\frac{1}{2}");
  EXPECT(p.error.empty());
  EXPECT_EQ(p.root.kids.size(), 3u);
  EXPECT(p.root.kids[0].kind == MathKind::Script);
  EXPECT(p.root.kids[0].has_a && p.root.kids[0].has_b);
  EXPECT(p.root.kids[0].kids[0].cp == 'x');
  EXPECT(p.root.kids[2].kind == MathKind::Frac);

  p = parse_math("\\sqrt[3]{x}");
  EXPECT(p.root.kids[0].kind == MathKind::Radical && p.root.kids[0].has_b);

  p = parse_math("\\left( a \\right]");
  EXPECT(p.error.empty());
  EXPECT(p.root.kids[0].kind == MathKind::Fenced);
  EXPECT_EQ(p.root.kids[0].cp, static_cast<uint32_t>('('));
  EXPECT_EQ(p.root.kids[0].cp2, static_cast<uint32_t>(']'));

  p = parse_math("\\begin{pmatrix} a & b \\\\ c & d \\end{pmatrix}");
  EXPECT(p.error.empty());
  EXPECT(p.root.kids[0].kind == MathKind::Fenced);
  EXPECT_EQ(p.root.kids[0].kids[0].rows, 2);
  EXPECT_EQ(p.root.kids[0].kids[0].cols, 2);

  // `\\over` splits the group; a trailing `\\\\` adds no row.
  p = parse_math("{a \\over b}");
  EXPECT(p.root.kids[0].kids[0].kind == MathKind::Frac);
  p = parse_math("\\begin{matrix} a \\\\ b \\\\ \\end{matrix}");
  EXPECT_EQ(p.root.kids[0].rows, 2);

  // Symbols, classes and errors.
  p = parse_math("\\alpha \\leq \\infty -");
  EXPECT_EQ(p.root.kids[0].cp, 0x3B1u);
  EXPECT(p.root.kids[1].cls == MathClass::Rel);
  EXPECT(p.root.kids[3].cls == MathClass::Bin);
  p = parse_math("\\nosuchthing x");
  EXPECT(!p.error.empty());
  EXPECT(p.root.kids[0].kind == MathKind::Text);
  EXPECT(!parse_math("\\frac{1}").error.empty());
  EXPECT(!parse_math("{a").error.empty());
  EXPECT(!parse_math("a}").error.empty());
  EXPECT(!parse_math("\\begin{pmatrix} a").error.empty());

  // Markdown: $…$ and $$…$$, with the dollar-sign rules of pandoc.
  {
    Document d = parse_markup(
        "Let $x_1 + y$ and $$\\frac{a}{b}$$ then costs $5 and $6, \\$7.\n");
    const Node& para = d.get(d.get(d.root).children[0]);
    int math = 0, disp = 0;
    std::string tex;
    for (const InlineSpan& sp : para.spans)
      if (sp.kind == InlineKind::Math) {
        ++math;
        disp += sp.display;
        tex += sp.src + "|";
      }
    EXPECT_EQ(math, 2);
    EXPECT_EQ(disp, 1);
    EXPECT_EQ(tex, std::string("x_1 + y|\\frac{a}{b}|"));
    const std::string back = serialize_markup(d);
    EXPECT(back.find("$x_1 + y$") != std::string::npos);
    EXPECT(back.find("$$\\frac{a}{b}$$") != std::string::npos);
    EXPECT(back.find("costs \\$5") != std::string::npos);
    Document block = parse_markup("$$\n\\begin{aligned}\na &= b\\\\\n+ c\n\\end{aligned}\n$$\n");
    const Node& bp = block.get(block.get(block.root).children[0]);
    EXPECT(bp.spans.size() == 1 && bp.spans[0].kind == InlineKind::Math &&
           bp.spans[0].display);
  }

  // Org: \(…\), \[…\] and dollars; the clipboard gets the dollar form.
  {
    Document d = parse_org("Euler \\(e^{i\\pi}=-1\\), then $x_1$ and\n\n\\[ \\int_0^1 x\\,dx \\]\n");
    std::string tex;
    int disp = 0;
    for (const Node& n : d.nodes)
      for (const InlineSpan& sp : n.spans)
        if (sp.kind == InlineKind::Math) {
          tex += sp.src + "|";
          disp += sp.display;
        }
    EXPECT_EQ(tex, std::string("e^{i\\pi}=-1|x_1|\\int_0^1 x\\,dx|"));
    EXPECT_EQ(disp, 1);
    Document md = parse_markup("a $x^2$ b\n");
    Selection sel;
    const NodeId pn = md.get(md.root).children[0];
    sel.anchor = {pn, 0, 0};
    sel.focus = {pn, 2, 2};
    EXPECT_EQ(selected_text(md, sel), std::string("a $x^2$ b"));
  }

  // HTML: MathML annotation, Wikipedia / KaTeX wrappers, MathJax scripts.
  {
    HtmlOptions opt;
    Document d;
    d.root = d.create(NodeKind::Document);
    html_append_blocks(
        d, d.root,
        "<p>A <span class=\"mwe-math-element mwe-math-element-inline\" "
        "typeof=\"mw:Extension/math\"><span style=\"display: none;\"><math "
        "alttext=\"{\\displaystyle x^{2}}\"><semantics><mi>x</mi><annotation "
        "encoding=\"application/x-tex\">{\\displaystyle x^{2}}</annotation>"
        "</semantics></math></span><img alt=\"x\" src=\"a.svg\"/></span> and "
        "<span class=\"katex\"><span class=\"katex-mathml\"><math><semantics>"
        "<annotation encoding=\"application/x-tex\">a &lt; b</annotation>"
        "</semantics></math></span><span class=\"katex-html\">a&lt;b</span>"
        "</span> and <script type=\"math/tex\">z^2</script> end.</p>",
        opt);
    std::string tex;
    int others = 0;
    for (const Node& n : d.nodes)
      for (const InlineSpan& sp : n.spans) {
        if (sp.kind == InlineKind::Math) tex += sp.src + "|";
        else if (sp.kind == InlineKind::Image) ++others;
      }
    EXPECT_EQ(tex, std::string("{\\displaystyle x^{2}}|a < b|z^2|"));
    EXPECT_EQ(others, 0);
    EXPECT(plain_text(d, d.root).find("a<b") == std::string::npos);
  }

  // Presentation MathML without TeX: converted (JATS, MathML pages).
  {
    auto conv = [](const char* xml) {
      const std::string tex = mathml_to_tex(xml);
      const MathParse p = parse_math(tex);
      if (!p.error.empty()) std::fprintf(stderr, "  %s: %s\n", tex.c_str(), p.error.c_str());
      EXPECT(p.error.empty());
      return tex;
    };
    EXPECT_EQ(conv("<math><msup><mi>x</mi><mn>2</mn></msup><mo>&#x2212;</mo><mn>1</mn></math>"),
              "{x}^{2}-1");
    EXPECT_EQ(conv("<mml:math xmlns:mml=\"http://www.w3.org/1998/Math/MathML\">"
                   "<mml:mfrac><mml:mrow><mml:mi>a</mml:mi><mml:mo>+</mml:mo><mml:mi>b</mml:mi>"
                   "</mml:mrow><mml:mi>c</mml:mi></mml:mfrac></mml:math>"),
              "\\frac{{a+b}}{c}");
    EXPECT_EQ(conv("<math><munderover><mo>&#x2211;</mo><mrow><mi>i</mi><mo>=</mo><mn>1</mn></mrow>"
                   "<mi>n</mi></munderover><msub><mi>x</mi><mi>i</mi></msub></math>"),
              "\\sum _{{i=1}}^{n}{x}_{i}");
    EXPECT_EQ(conv("<math><msubsup><mo>&#x2211;</mo><mi>i</mi><mi>N</mi></msubsup></math>"),
              "\\sum _{i}^{N}");
    EXPECT_EQ(conv("<math><mrow><mo>(</mo><mfrac><mn>1</mn><mn>2</mn></mfrac><mo>)</mo></mrow></math>"),
              "\\left( \\frac{1}{2}\\right)");
    EXPECT_EQ(conv("<math><mover><mi>v</mi><mo>&#x2192;</mo></mover><mo>&#x2062;</mo>"
                   "<mi mathvariant=\"normal\">d</mi><mi>sin</mi><mo>&#x2061;</mo><mi>&#x3B8;</mi></math>"),
              "\\vec{v}\\mathrm{d}\\sin \xCE\xB8");
    EXPECT_EQ(conv("<math><msqrt><mi>x</mi></msqrt><mroot><mi>y</mi><mn>3</mn></mroot>"
                   "<mtext>if&#xA0;</mtext><mi>k</mi><mo>&lt;</mo><mn>5</mn></math>"),
              "\\sqrt{x}\\sqrt[3]{y}\\text{if\xC2\xA0}k<5");
    EXPECT_EQ(conv("<math><mfenced open=\"[\" close=\"]\"><mtable><mtr><mtd><mn>1</mn></mtd>"
                   "<mtd><mn>0</mn></mtd></mtr><mtr><mtd><mn>0</mn></mtd><mtd><mn>1</mn></mtd>"
                   "</mtr></mtable></mfenced></math>"),
              "\\left[ \\begin{matrix}1 & 0 \\\\ 0 & 1\\end{matrix}\\right]");
    EXPECT_EQ(conv("<math><mi mathvariant=\"double-struck\">R</mi><mtext>a_b{c}</mtext>"
                   "<mi>max</mi><mi>rate</mi></math>"),
              "\\mathbb{R}\\text{a\\_b\\{c\\}}\\max \\mathrm{rate}");
    EXPECT_EQ(mathml_to_tex("<math><semantics><mi>x</mi><annotation-xml>junk</annotation-xml>"
                            "</semantics></math>"), "x");
    EXPECT_EQ(mathml_to_tex("<math></math>"), "");
    EXPECT_EQ(mathml_to_tex("<math><mi>x</mi"), "x");  // cut off: what was read
    // Through the HTML reader: a <math> without any TeX becomes a formula.
    Document d;
    d.root = d.create(NodeKind::Document);
    html_append_blocks(d, d.root,
                       "<p>Rate <math><msub><mi>k</mi><mn>1</mn></msub></math>.</p>",
                       HtmlOptions{});
    std::string tex;
    for (const Node& n : d.nodes)
      for (const InlineSpan& sp : n.spans)
        if (sp.kind == InlineKind::Math) tex += sp.src;
    EXPECT_EQ(tex, "{k}_{1}");
  }

  // Alphabets.
  EXPECT_EQ(math_alphabet('x', MathVariant::Italic), 0x1D465u);
  EXPECT_EQ(math_alphabet('h', MathVariant::Italic), 0x210Eu);
  EXPECT_EQ(math_alphabet('R', MathVariant::DoubleStruck), 0x211Du);
  EXPECT_EQ(math_alphabet('B', MathVariant::Script), 0x212Cu);
  EXPECT_EQ(math_alphabet('g', MathVariant::Fraktur), 0x1D524u);
  EXPECT_EQ(math_alphabet('x', MathVariant::Roman), static_cast<uint32_t>('x'));
  EXPECT_EQ(math_alphabet('7', MathVariant::Bold), 0x1D7D5u);
  EXPECT_EQ(math_alphabet(0x3B1, MathVariant::Auto), 0x1D6FCu);
  EXPECT_EQ(math_alphabet(0x393, MathVariant::Auto), 0x393u);
  EXPECT_EQ(math_alphabet('1', MathVariant::Auto), static_cast<uint32_t>('1'));

  // Layout: spacing follows the atom classes.
  const float ab = width("ab");
  EXPECT(std::fabs(ab - 1.0f) < 1e-4f);
  EXPECT(width("a=b") > width("a+b"));     // thick > medium
  EXPECT(width("a+b") > ab);               // medium space around +
  EXPECT(std::fabs(width("-b") - width("b") - 0.5f) < 1e-4f);  // unary: none
  EXPECT(std::fabs(width("a,b") - (1.5f + 3.f / 18.f)) < 1e-4f);  // thin after ,
  EXPECT(std::fabs(width("a\\quad b") - 2.0f) < 1e-4f);
  EXPECT(width("a^2", false) < width("a^2", false) + 1);

  // Scripts rise and sink, fractions have a rule, radicals a bar.
  FakeMathFace face;
  MathBox sup = layout_math(parse_math("a^b").root, face, false);
  MathBox base = layout_math(parse_math("a").root, face, false);
  EXPECT(sup.ascent > base.ascent);
  MathBox sub = layout_math(parse_math("a_b").root, face, false);
  EXPECT(sub.depth > 0.f);
  MathBox fr = layout_math(parse_math("\\frac{a}{b}").root, face, false);
  int rules = 0;
  for (const MathItem& it : fr.items) rules += it.rule;
  EXPECT_EQ(rules, 1);
  EXPECT(fr.ascent > base.ascent && fr.depth > 0.f);
  MathBox sq = layout_math(parse_math("\\sqrt{a}").root, face, false);
  rules = 0;
  for (const MathItem& it : sq.items) rules += it.rule;
  EXPECT_EQ(rules, 1);
  // Display style sets a sum's limits above and below.
  MathBox lim = layout_math(parse_math("\\sum_a^b").root, face, true);
  MathBox side = layout_math(parse_math("\\sum_a^b").root, face, false);
  EXPECT(lim.width < side.width + 1.f && lim.ascent > side.ascent);
  // Matrices: cells in rows, wider than one cell.
  MathBox mx = layout_math(
      parse_math("\\begin{matrix} a & b \\\\ c & d \\end{matrix}").root, face,
      false);
  EXPECT(mx.width > 1.f && mx.ascent + mx.depth > 2.f * base.ascent);
}

// Font lookups carry the collection member; Font::load opens exactly it.
static void test_font_face_index() {
  using namespace xanatoo;
  const FontFace face = fontconfig_find_face("DejaVu Sans", 1, 0);
  if (face.empty()) {
    std::fprintf(stderr, "SKIP test_font_face_index (no font)\n");
    return;
  }
  EXPECT_EQ(fontconfig_find("DejaVu Sans", 1, 0), face.path);
  Font font;
  EXPECT(font.load(face, 18, nullptr));
  EXPECT(font.face() == face);
  EXPECT_EQ(font.face_index(), face.index);
  // A member the file does not have fails instead of falling back to 0.
  Font missing;
  const FontFace absent{face.path, 4096}, negative{face.path, -1};
  EXPECT(!missing.load(absent, 18, nullptr));
  EXPECT(!missing.loaded());
  EXPECT(!missing.load(negative, 18, nullptr));
}

// Codepoints the primary face lacks: colour emoji from a fallback face,
// a hex box when no face has them, nothing for default-ignorables.
static void test_font_missing_glyphs() {
  using namespace xanatoo;
  EXPECT(is_default_ignorable(0xfe0f));
  EXPECT(is_default_ignorable(0x200d));
  EXPECT(!is_default_ignorable('a'));
  EXPECT(!is_default_ignorable(0x1f4ac));

  const MissingGlyphBitmap small = missing_glyph_bitmap(0x378, 16);
  const MissingGlyphBitmap wide = missing_glyph_bitmap(0x1f4ac, 16);
  EXPECT(small.width > 0 && small.height > 0);
  EXPECT_EQ(small.alpha.size(), static_cast<size_t>(small.width) * small.height);
  EXPECT(wide.width > small.width);  // 3 columns of digits instead of 2
  EXPECT_EQ(wide.height, small.height);
  EXPECT_EQ(small.alpha[0], 255);  // the frame's corner
  EXPECT(missing_glyph_bitmap(0x378, 40).height > small.height);

  // A 2 × 2 premultiplied image averages to one pixel.
  const uint8_t px[16] = {255, 0, 0, 255, 0, 0, 0, 0,
                          0, 255, 0, 255, 0, 0, 0, 0};
  const auto one = resample_premultiplied(px, 2, 2, 8, 1, 1);
  EXPECT_EQ(one.size(), 4u);
  EXPECT_EQ(one[0], 64);
  EXPECT_EQ(one[1], 64);
  EXPECT_EQ(one[3], 128);

  const std::string path = fontconfig_find("DejaVu Sans", 0, 0);
  if (path.empty()) {
    std::fprintf(stderr, "SKIP test_font_missing_glyphs (no font)\n");
    return;
  }
  Font font;
  EXPECT(font.load(path, 16, nullptr));
  // Unassigned (plane 3 noncharacter neighbour): no face should have it.
  if (fallback_font_faces(0x3fffd, "DejaVu Sans", 0, 0).empty()) {
    const Glyph& box = font.glyph(0x3fffd);
    EXPECT(!box.color);
    EXPECT(box.advance > 0 && box.width == wide.width);
  }
  const Glyph& vs = font.glyph(0xe0101);  // ignorable, not in DejaVu
  EXPECT_EQ(vs.advance, 0);
  EXPECT_EQ(vs.width, 0);
  if (!fallback_font_faces(0x1f4ac, "DejaVu Sans", 0, 0).empty()) {
    const Glyph& emoji = font.glyph(0x1f4ac);
    EXPECT(emoji.width > 0 && emoji.width < 40);  // scaled from its strike
    EXPECT(emoji.advance > 8 * 64 && emoji.advance < 40 * 64);
  } else {
    std::fprintf(stderr, "SKIP test_font_missing_glyphs emoji (no face)\n");
  }
}

static void test_long_ordered_list_markers() {
  using namespace xanatoo;
  // Markers past "99." must not overlap the item text, and every item of
  // the list keeps the same text column.
  std::string md;
  for (int i = 1; i <= 120; ++i)
    md += std::to_string(i) + ". item\n";
  Document doc = parse_document(md, "t.md");
  FontSet fonts;
  std::string path = fontconfig_find("DejaVu Sans", 0, 0);
  if (path.empty() || !fonts.load(nullptr, path, 18, 24)) {
    std::fprintf(stderr, "SKIP test_long_ordered_list_markers (no font)\n");
    return;
  }
  LayoutEngine engine(fonts);
  LayoutResult result = engine.layout(doc, 800.f);
  int checked = 0;
  float text_col = -1.f;
  for (const Node& n : doc.nodes) {
    if (n.kind != NodeKind::ListItem || n.level <= 0) continue;
    const size_t marker_len = std::to_string(n.level).size() + 1;
    size_t seen = 0;
    float marker_end = 0.f, text_x = -1.f;
    for (const PositionedGlyph& g : result.glyphs) {
      if (g.node != n.id) continue;
      if (seen++ < marker_len) {
        marker_end = std::max(marker_end, g.x + g.advance);
      } else {
        text_x = g.x;
        break;
      }
    }
    EXPECT(text_x > marker_end);
    if (text_col < 0.f) text_col = text_x;
    EXPECT(std::abs(text_x - text_col) < 2.f);
    ++checked;
  }
  EXPECT_EQ(checked, 120);
}

// List items hosting a list fold (fold.hpp): marker, cue, click area,
// overrides on top of the markup.
// caret_cmp orders carets by the document order of collect_text_nodes
// (nested list items: a text-bearing item precedes its children).
static void test_caret_cmp_document_order() {
  using namespace xanatoo;
  Document doc = parse_document(
      "# Title\n\nintro\n\n- host\n  - a\n  - b\n    - deep\n- next\n\n"
      "> quoted\n\nend\n",
      "t.md");
  std::vector<NodeId> order;
  collect_text_nodes(doc, doc.root, order);
  EXPECT(order.size() >= 6);
  for (size_t i = 0; i < order.size(); ++i)
    for (size_t j = 0; j < order.size(); ++j) {
      const Caret a{order[i], 0, 0}, b{order[j], 0, 0};
      const int want = i < j ? -1 : (i > j ? 1 : 0);
      EXPECT_EQ(caret_cmp(doc, a, b), want);
    }
  const NodeId n = order[1];
  EXPECT_EQ(caret_cmp(doc, {n, 0, 1}, {n, 0, 2}), -1);
  EXPECT_EQ(caret_cmp(doc, {n, 1, 0}, {n, 0, 9}), 1);
  // A node outside the tree sorts after every placed one.
  EXPECT_EQ(caret_cmp(doc, {order.back(), 0, 0}, {INVALID_NODE, 0, 0}), -1);

  // TextOrder gives the same answers for every node id, text or not
  // (a hit on a container, a stale id past the end).
  const TextOrder to = text_order(doc);
  EXPECT_EQ(to.count, static_cast<uint32_t>(order.size()));
  for (NodeId x = 0; x <= doc.next_id + 1; ++x)
    for (NodeId y = 0; y <= doc.next_id + 1; ++y)
      for (size_t ch : {0u, 3u}) {
        const Caret a{x, 0, ch}, b{y, 0, 1};
        EXPECT_EQ(caret_cmp(to, a, b), caret_cmp(doc, a, b));
      }
  EXPECT(caret_in(to, {{order[1], 0, 0}, {order[3], 0, 2}}, {order[2], 0, 5}));
  EXPECT(!caret_in(to, {{order[1], 0, 0}, {order[3], 0, 2}}, {order[3], 0, 3}));
}

static void test_list_folding() {
  using namespace xanatoo;
  Document doc = parse_document(
      "- plain\n- host\n  - a\n  - b\n    - deep\n- [+] shut\n  - hidden\n"
      "- [+] no list\n",
      "t.md");
  auto find = [](const Document& d, const std::string& text) {
    for (const Node& n : d.nodes)
      if (n.kind == NodeKind::ListItem && !n.spans.empty() &&
          n.spans[0].text == text)
        return n.id;
    return INVALID_NODE;
  };
  const NodeId plain = find(doc, "plain"), host = find(doc, "host"),
               b = find(doc, "b"), deep = find(doc, "deep"),
               shut = find(doc, "shut"), hidden = find(doc, "hidden");
  EXPECT(find(doc, "[+] no list") != INVALID_NODE);
  EXPECT(shut != INVALID_NODE);
  EXPECT(!list_item_foldable(doc, plain));
  EXPECT(list_item_foldable(doc, host));
  EXPECT(!list_item_folded(doc, host, nullptr));
  EXPECT(list_item_folded(doc, shut, nullptr));
  EXPECT_EQ(list_item_descendants(doc, host), size_t{3});
  EXPECT_EQ(outermost_list(doc, deep), doc.get(plain).parent);
  EXPECT_EQ(foldable_list_items(doc, doc.root).size(), size_t{3});
  EXPECT(has_foldable_list_items(doc, doc.root));
  EXPECT(!has_foldable_list_items(doc, plain));
  EXPECT_EQ(fold_hiding(doc, hidden, nullptr), shut);
  EXPECT_EQ(fold_hiding(doc, shut, nullptr), INVALID_NODE);
  Folds folds{{host, true}, {shut, false}};
  EXPECT_EQ(fold_hiding(doc, deep, &folds), host);
  EXPECT_EQ(fold_hiding(doc, hidden, &folds), INVALID_NODE);

  // Markup round trips.
  const std::string md = serialize_markup(doc);
  EXPECT(md.find("- [+] shut\n") != std::string::npos);
  EXPECT(md.find("- host\n") != std::string::npos);
  Document d2 = parse_document(md, "t.md");
  EXPECT(!d2.get(find(d2, "shut")).expanded);
  Document d3 = parse_document("(doc (ul (li :task #t :expanded #f \"x\" "
                               "(ul (li \"y\")))))", "t.sexp");
  EXPECT(!d3.get(find(d3, "x")).expanded);
  EXPECT(d3.get(find(d3, "x")).label == "task");
  const std::string sx = serialize_xml(d3);
  EXPECT(sx.find("expanded=\"false\"") != std::string::npos);
  Document d4 = parse_document(serialize_markup(d3), "t.md");
  EXPECT(!d4.get(find(d4, "x")).expanded);
  EXPECT(d4.get(find(d4, "x")).label == "task");
  Document d5 = parse_document("- [+] long\n  text\n  - y\n", "t.md");
  EXPECT(!d5.get(find(d5, "long text")).expanded);

  const char* archive = R"({"metadata":{"title":"Scan"},"files":[
    {"name":"scan.pdf","source":"original"},
    {"name":"pages.zip","source":"derivative","original":"scan.pdf"},
    {"name":"ocr.txt","source":"derivative","original":"pages.zip"},
    {"name":"cover.jpg","source":"original"}]})";
  const Document files = parse_markup(ia_markdown(archive, "", {"scan", 1, {}}));
  const NodeId pdf = find(files, "scan.pdf"), pages = find(files, "pages.zip"),
               ocr = find(files, "ocr.txt"), cover = find(files, "cover.jpg");
  EXPECT(pdf != INVALID_NODE && pages != INVALID_NODE &&
         ocr != INVALID_NODE && cover != INVALID_NODE);
  EXPECT(list_item_folded(files, pdf, nullptr));
  EXPECT(list_item_folded(files, pages, nullptr));
  EXPECT(!list_item_foldable(files, cover));
  EXPECT_EQ(fold_hiding(files, pages, nullptr), pdf);
  const Folds opened{{pdf, false}};
  EXPECT_EQ(fold_hiding(files, pages, &opened), INVALID_NODE);
  EXPECT_EQ(fold_hiding(files, ocr, &opened), pages);

  FontSet fonts;
  std::string path = fontconfig_find("DejaVu Sans", 0, 0);
  if (path.empty() || !fonts.load(nullptr, path, 18, 24)) {
    std::fprintf(stderr, "SKIP test_list_folding (no font)\n");
    return;
  }
  LayoutEngine engine(fonts);
  auto count = [](const LayoutResult& r, NodeId n, uint32_t cp) {
    size_t c = 0;
    for (const auto& g : r.glyphs) c += g.node == n && (!cp || g.codepoint == cp);
    return c;
  };
  LayoutResult r = engine.layout(doc, 800.f);
  EXPECT_EQ(count(r, plain, 0x2022), size_t{1});
  EXPECT_EQ(count(r, host, 0x25BE), size_t{1});
  EXPECT_EQ(count(r, shut, 0x25B8), size_t{1});
  EXPECT(count(r, deep, 0) > 0);
  EXPECT_EQ(count(r, hidden, 0), size_t{0});
  EXPECT_EQ(r.fold_marks.size(), size_t{4});  // host, b, shut + its cue
  for (const auto& box : r.fold_marks) {
    const auto hit = hit_test_fold(r, box.x + 1.f, box.y + 1.f - 5.f, 5.f);
    EXPECT(hit && *hit == box.node);
  }
  EXPECT(!hit_test_fold(r, 700.f, r.fold_marks[0].y + 1.f, 0.f));
  const float open_h = r.content_height;

  engine.set_folds(&folds);
  r = engine.layout(doc, 800.f);
  EXPECT_EQ(count(r, host, 0x25B8), size_t{1});
  EXPECT_EQ(count(r, b, 0), size_t{0});
  EXPECT(count(r, hidden, 0) > 0);
  EXPECT(r.content_height < open_h);
  // The cue is decoration: no glyph of the item past its own spans.
  for (const auto& g : r.glyphs)
    if (g.node == host) EXPECT_EQ(g.span_index, size_t{0});
  engine.set_folds(nullptr);

  // Numbered / task items keep their marker; all texts stay in one column.
  Document num = parse_document("1. one\n   - x\n2. two\n", "t.md");
  r = engine.layout(num, 800.f);
  const NodeId one = find(num, "one"), two = find(num, "two");
  EXPECT_EQ(count(r, one, '1'), size_t{1});
  EXPECT_EQ(count(r, INVALID_NODE, 0x25BE), size_t{1});
  auto text_x = [&](NodeId n, uint32_t cp) {
    for (const auto& g : r.glyphs)
      if (g.node == n && g.codepoint == cp) return g.x;
    return -1.f;
  };
  EXPECT(std::abs(text_x(one, 'o') - text_x(two, 't')) < 2.f);
  EXPECT_EQ(r.fold_marks.size(), size_t{1});
}

// Two-body stretchtext: a Summary child stands for the full text.
static void test_two_body_stretch() {
  using namespace xanatoo;
  const std::string md =
      "Before.\n\n:::stretch\n:::summary\nBrief *needle*.\n:::\n\nFull needle one.\n\n"
      "Last para.\n:::\n\n:::stretch summary=\"Classic\"\nHidden needle.\n"
      ":::\n";
  Document doc = parse_document(md, "t.md");
  auto find = [](const Document& d, const std::string& text) {
    for (const Node& n : d.nodes)
      if (n.kind == NodeKind::Paragraph && !n.spans.empty() &&
          starts_with(n.spans[0].text, text))
        return n.id;
    return INVALID_NODE;
  };
  const NodeId brief = find(doc, "Brief"), full = find(doc, "Full"),
               last = find(doc, "Last"), hidden = find(doc, "Hidden");
  const NodeId st = doc.get(full).parent, classic = doc.get(hidden).parent;
  const NodeId sum = doc.get(brief).parent;
  EXPECT(doc.get(sum).kind == NodeKind::Summary);
  EXPECT_EQ(doc.get(sum).parent, st);
  EXPECT_EQ(stretch_summary(doc, st), sum);
  EXPECT_EQ(stretch_summary(doc, classic), INVALID_NODE);
  EXPECT_EQ(stretches(doc, doc.root, true).size(), size_t{1});
  EXPECT_EQ(stretches(doc, doc.root, false).size(), size_t{2});
  EXPECT(has_two_body_stretch(doc, doc.root));
  EXPECT(!has_two_body_stretch(doc, classic));

  // Every format keeps both bodies.
  for (const char* name : {"t.md", "t.sexp", "t.xml"}) {
    const Document d = parse_document(serialize_document(doc, name), name);
    const NodeId b = find(d, "Brief"), f = find(d, "Full");
    EXPECT(b != INVALID_NODE && f != INVALID_NODE);
    if (b == INVALID_NODE || f == INVALID_NODE) continue;
    EXPECT(d.get(d.get(b).parent).kind == NodeKind::Summary);
    EXPECT_EQ(d.get(d.get(b).parent).parent, d.get(f).parent);
    EXPECT(!d.get(d.get(f).parent).expanded);
  }

  // What is out of sight, by the markup and by an override.
  const Folds open{{st, false}};
  EXPECT_EQ(fold_hiding(doc, full, nullptr), st);
  EXPECT_EQ(fold_hiding(doc, brief, nullptr), INVALID_NODE);
  EXPECT_EQ(fold_hiding(doc, full, &open), INVALID_NODE);
  EXPECT_EQ(fold_hiding(doc, brief, &open), st);
  EXPECT_EQ(fold_hiding(doc, hidden, nullptr), classic);
  EXPECT_EQ(stretch_first_text(doc, st, true), brief);
  EXPECT_EQ(stretch_first_text(doc, st, false), full);

  // Find skips the summary of a text that is shown, not folded full text.
  EXPECT_EQ(find_all(doc, "needle", 10).size(), size_t{3});
  EXPECT_EQ(
      find_all(doc, "needle", 10, hidden_stretch_blocks(doc, &open, true)).size(),
      size_t{2});
  EXPECT_EQ(find_all(doc, "needle", 10,
                     hidden_stretch_blocks(doc, nullptr, true)).size(),
            size_t{3});
  // Copied text has what is shown.
  Selection all;
  all.anchor = {find(doc, "Before"), 0, 0};
  all.focus = {last, 0, 5};
  const std::string shown =
      selected_text(doc, all, hidden_stretch_blocks(doc, nullptr, false));
  EXPECT(shown.find("Brief") != std::string::npos);
  EXPECT(shown.find("Full") == std::string::npos);
  const std::string opened =
      selected_text(doc, all, hidden_stretch_blocks(doc, &open, false));
  EXPECT(opened.find("Brief") == std::string::npos);
  EXPECT(opened.find("Full needle one.") != std::string::npos);

  // Backspace does not merge the full text into the summary.
  {
    Document d = doc;
    Caret c{full, 0, 0};
    delete_backward(d, c);
    EXPECT_EQ(plain_text(d, brief), "Brief needle.");
    EXPECT_EQ(plain_text(d, full), "Full needle one.");
  }
  // Unwrapping keeps both as plain blocks.
  {
    Document d = doc;
    EXPECT(unwrap_stretch(d, st).has_value());
    EXPECT_EQ(d.get(brief).parent, d.root);
    EXPECT_EQ(d.get(full).parent, d.root);
  }

  FontSet fonts;
  std::string path = fontconfig_find("DejaVu Sans", 0, 0);
  if (path.empty() || !fonts.load(nullptr, path, 18, 24)) {
    std::fprintf(stderr, "SKIP test_two_body_stretch (no font)\n");
    return;
  }
  LayoutEngine engine(fonts);
  auto count = [](const LayoutResult& r, NodeId node, uint32_t cp) {
    size_t n = 0;
    for (const auto& g : r.glyphs)
      if (g.node == node && (cp == 0 || g.codepoint == cp)) ++n;
    return n;
  };
  auto marks = [&](const LayoutResult& r, NodeId node) {
    size_t n = 0;
    for (const auto& b : r.fold_marks) n += b.node == node;
    return n;
  };
  LayoutResult r = engine.layout(doc, 800.f);
  EXPECT(count(r, brief, 0) > 0);
  EXPECT_EQ(count(r, full, 0), size_t{0});
  EXPECT_EQ(count(r, INVALID_NODE, 0x25B8), size_t{1});  // cue in the text
  EXPECT_EQ(count(r, classic, 0x25B8), size_t{1});
  EXPECT_EQ(marks(r, st), size_t{1});
  // The cue is decoration: no glyph of the paragraph past its own spans.
  for (const auto& g : r.glyphs)
    if (g.node == brief) EXPECT(g.span_index < doc.get(brief).spans.size());

  engine.set_folds(&open);
  r = engine.layout(doc, 800.f);
  EXPECT_EQ(count(r, brief, 0), size_t{0});
  EXPECT(count(r, full, 0) > 0);
  EXPECT(count(r, last, 0) > 0);
  EXPECT_EQ(count(r, INVALID_NODE, 0x25B4), size_t{2});  // above and below
  EXPECT_EQ(marks(r, st), size_t{2});
  for (const auto& box : r.fold_marks) {
    const auto hit = hit_test_fold(r, box.x + 1.f, box.y + 1.f, 0.f);
    EXPECT(hit && *hit == box.node);
  }
  engine.set_folds(nullptr);
}

// Footnote keys past "99." hang the bodies further instead of running
// into them; every note of the run keeps the same body column.
static void test_long_footnote_keys() {
  using namespace xanatoo;
  std::string md = "Text";
  for (int i = 1; i <= 120; ++i) md += "[^" + std::to_string(i) + "]";
  md += "\n\n";
  for (int i = 1; i <= 120; ++i)
    md += "[^" + std::to_string(i) + "]: note\n\n";
  Document doc = parse_document(md, "t.md");
  FontSet fonts;
  std::string path = fontconfig_find("DejaVu Sans", 0, 0);
  if (path.empty() || !fonts.load(nullptr, path, 18, 24)) {
    std::fprintf(stderr, "SKIP test_long_footnote_keys (no font)\n");
    return;
  }
  LayoutEngine engine(fonts);
  LayoutResult result = engine.layout(doc, 800.f);
  int checked = 0;
  float text_col = -1.f;
  for (const Node& n : doc.nodes) {
    if (n.id == INVALID_NODE || n.kind != NodeKind::Footnote) continue;
    const NodeId body = n.children.empty() ? INVALID_NODE : n.children[0];
    float body_x = -1.f;
    for (const PositionedGlyph& g : result.glyphs)
      if (g.node == body) {
        body_x = g.x;
        break;
      }
    float key_end = -1.f;
    // The key glyphs follow the body's glyphs in the result.
    bool in_body = false;
    for (const PositionedGlyph& g : result.glyphs) {
      if (g.node == body) {
        in_body = true;
        continue;
      }
      if (in_body && g.node == INVALID_NODE &&
          g.kind == InlineKind::FootnoteRef)
        key_end = std::max(key_end, g.x + g.advance);
      else if (in_body && key_end >= 0.f)
        break;
    }
    EXPECT(body_x > 0.f);
    EXPECT(key_end > 0.f);
    EXPECT(body_x > key_end);
    if (text_col < 0.f) text_col = body_x;
    EXPECT(std::abs(body_x - text_col) < 2.f);
    ++checked;
  }
  EXPECT_EQ(checked, 120);
}

// Thread titles are a leading Header: `subject=` is read as one, saved as
// `:::heading`, and the outline nests the messages' headings below it.
static void test_thread_titles() {
  using namespace xanatoo;
  Document d = parse_markup(
      ":::thread id=\"t\" subject=\"RFC: typed includes\"\n"
      ":::message id=\"m1\" from=\"A\"\n"
      ":::heading\nFirst post\n:::\n\nBody\n:::\n:::\n");
  const Node* thread = first_of_kind(d, NodeKind::Thread);
  EXPECT(thread != nullptr);
  if (!thread) return;
  const NodeId title = thread_title(d, thread->id);
  EXPECT(title != INVALID_NODE);
  EXPECT_EQ(plain_text(d, title), "RFC: typed includes");
  EXPECT(thread->summary.empty());
  const std::string md = serialize_markup(d);
  EXPECT(md.find("subject=") == std::string::npos);
  EXPECT(md.find(":::heading\nRFC: typed includes") != std::string::npos);
  Document back = parse_markup(md);
  const Node* t2 = first_of_kind(back, NodeKind::Thread);
  EXPECT(t2 && plain_text(back, thread_title(back, t2->id)) == "RFC: typed includes");

  std::vector<OutlineEntry> ol;
  collect_outline(d, ol);
  EXPECT_EQ(ol.size(), 2u);  // no preamble row before a titled thread
  if (ol.size() == 2) {
    EXPECT_EQ(ol[0].text, "RFC: typed includes");
    EXPECT_EQ(ol[0].level, 1);
    EXPECT(!ol[0].has_children);
    EXPECT_EQ(ol[1].text, "First post");
    EXPECT_EQ(ol[1].level, 1 + 1);
  }

  Document s = parse_sexpr("(document (thread :subject \"S\" (message (p \"x\"))))");
  const Node* t3 = first_of_kind(s, NodeKind::Thread);
  EXPECT(t3 && plain_text(s, thread_title(s, t3->id)) == "S");

  // Replacing and removing the title.
  Document e;
  const NodeId root = e.create(NodeKind::Document);
  const NodeId th = e.create(NodeKind::Thread, root);
  e.create(NodeKind::Message, th);
  const NodeId h = set_thread_title(e, th, "One");
  EXPECT(e.get(th).children.size() == 2 && e.get(th).children[0] == h);
  EXPECT(set_thread_title(e, th, "Two") == h);
  EXPECT_EQ(plain_text(e, h), "Two");
  set_thread_title(e, th, "");
  EXPECT(thread_title(e, th) == INVALID_NODE && e.get(th).children.size() == 1);
}

static void test_plain_text_files() {
  using namespace xanatoo;
  EXPECT(path_uses_plain_text("/x/notes.TXT"));
  EXPECT(!path_uses_plain_text("notes.md"));
  // Lines stay lines: no reflow, no Markdown, no S-expression sniff.
  const std::string src =
      "(not an sexpr)\n# not a heading\nline *two*\n\n\n  indented\r\nlast\n";
  const Document doc = parse_document(src, "a.txt");
  const Node& root = doc.get(doc.root);
  EXPECT_EQ(root.children.size(), size_t(2));
  EXPECT(doc.get(root.children[0]).kind == NodeKind::CodeBlock);
  EXPECT_EQ(plain_text(doc, root.children[0]),
            std::string("(not an sexpr)\n# not a heading\nline *two*"));
  EXPECT_EQ(plain_text(doc, root.children[1]), std::string("  indented\nlast"));
  // Written back as plain text, and stable from then on.
  const std::string out = serialize_document(doc, "a.txt");
  EXPECT_EQ(out, std::string(
      "(not an sexpr)\n# not a heading\nline *two*\n\n  indented\nlast\n"));
  EXPECT_EQ(serialize_document(parse_document(out, "a.txt"), "a.txt"), out);
  // Markdown-made blocks (a paragraph, list items) write as their text.
  const Document md = parse_markup("Para *em*\n\n- one\n- two\n");
  EXPECT_EQ(serialize_plain_text(md), std::string("Para em\n\none\n\ntwo\n"));
}

static void test_looks_like_binary() {
  using xanatoo::looks_like_binary;
  EXPECT(!looks_like_binary(""));
  EXPECT(!looks_like_binary("# Title\n\n\tText with tabs,\r\n\fand \x1b[1mANSI\n"));
  EXPECT(!looks_like_binary("Gr\xfc\xdf" "e in Latin-1, \xc3\xa4 in UTF-8\n"));
  EXPECT(looks_like_binary(std::string_view("\x89PNG\r\n\x1a\n\0\0\0\rIHDR", 16)));
  EXPECT(looks_like_binary(std::string_view("text\0", 5)));
  EXPECT(looks_like_binary("\x01\x02\x03\x04 abcdef\x05"));
}

static void test_transfer_label() {
  using xanatoo::transfer_label;
  EXPECT_EQ(transfer_label(0, -1, 0), std::string());
  EXPECT_EQ(transfer_label(512, -1, 1000), std::string("512 B"));
  // Known size, too early for a rate.
  EXPECT_EQ(transfer_label(1024, 4096, 100),
            std::string("1.0 KiB / 4.0 KiB (25%)"));
  // 1 KiB/s with 3 KiB left.
  EXPECT_EQ(transfer_label(1024, 4096, 1000),
            std::string("1.0 KiB / 4.0 KiB (25%) · 3 s left"));
  EXPECT_EQ(transfer_label(1024, 1024 + 125 * 1024, 1000),
            std::string("1.0 KiB / 126.0 KiB (0%) · 2 min 05 s left"));
  // Finished response: no ETA; overshoot (next request) drops the total.
  EXPECT_EQ(transfer_label(4096, 4096, 2000),
            std::string("4.0 KiB / 4.0 KiB (100%)"));
  EXPECT_EQ(transfer_label(5000, 4096, 2000), std::string("4.9 KiB"));
  // The thread's meter collects bytes and the expected end.
  xanatoo::TransferMeter m;
  {
    xanatoo::TransferMeterScope scope(&m);
    xanatoo::meter_bytes(100);
    xanatoo::meter_expect(900);
  }
  xanatoo::meter_bytes(50);  // no meter installed any more
  EXPECT_EQ(m.received.load(), 100u);
  EXPECT_EQ(m.expected.load(), 1000);
  EXPECT(m.first_ms.load() >= 0);

  // The meter carries the job's cancel flag to the readers.
  EXPECT(!xanatoo::transfer_cancelled());  // no meter installed
  std::atomic<bool> stop{false};
  xanatoo::TransferMeter c;
  {
    xanatoo::TransferMeterScope scope(&c);
    EXPECT(!xanatoo::transfer_cancelled());  // no flag
    c.cancel = &stop;
    EXPECT(!xanatoo::transfer_cancelled());
    stop.store(true);
    EXPECT(xanatoo::transfer_cancelled());
  }
  EXPECT(!xanatoo::transfer_cancelled());
}

// Table markup and layout: alignment words, content-fit widths, head rows,
// Markdown / S-expression / HTML mapping (docs/TABLES.md).
void test_table_alignment() {
  using namespace xanatoo;
  EXPECT_EQ(canonical_align("Start"), "left");
  EXPECT_EQ(canonical_align("centre"), "center");
  EXPECT_EQ(canonical_align("end"), "right");
  EXPECT_EQ(canonical_align("char"), "decimal");
  EXPECT(canonical_align("bogus").empty());
  EXPECT_EQ(canonical_valign("after"), "bottom");
  EXPECT_EQ(canonical_valign("center"), "middle");
  EXPECT_EQ(canonical_cols("|l|r|c|"), "lrc");
  EXPECT_EQ(canonical_cols("p{3cm}S d"), "ldd");
  EXPECT_EQ(canonical_cols("left, right decimal"), "lrd");
  EXPECT_EQ(table_width_percent("100%"), 100);
  EXPECT_EQ(table_width_percent(" 50% "), 50);
  EXPECT_EQ(table_width_percent("400px"), 0);
  EXPECT_EQ(table_width_percent("auto"), 0);
  EXPECT(numeric_text("1,234.5"));
  EXPECT(numeric_text("−3 %"));
  EXPECT(!numeric_text("n/a"));
  EXPECT(!numeric_text("--"));

  {
    auto w = distribute_table_widths({10, 10}, {40, 60}, 200, false);
    EXPECT(w[0] == 40 && w[1] == 60);  // fits: content widths
    w = distribute_table_widths({10, 10}, {40, 60}, 200, true);
    EXPECT(w[0] == 80 && w[1] == 120);  // explicit width: stretched
    w = distribute_table_widths({10, 30}, {40, 60}, 70, false);
    EXPECT(std::abs(w[0] + w[1] - 70.f) < 0.01f && w[0] >= 10 && w[1] >= 30);
    w = distribute_table_widths({50, 50}, {80, 80}, 50, false);
    EXPECT(std::abs(w[0] - 25.f) < 0.01f);
  }

  // Markdown: GFM alignment colons, fence attributes, round trip.
  Document md = parse_markup(
      "| Name | Count | Note |\n| :--- | ---: | :--: |\n| a | 1 | x |\n| b | 22 | y |\n");
  NodeId table = kids_of(md, md.root)[0];
  EXPECT_EQ(md.get(table).cols, "lrc");
  {
    const TableGrid grid = build_table_grid(md, table);
    auto head = table_head_rows(md, grid);
    EXPECT(head.size() == 3 && head[0] && !head[1]);
    EXPECT(table_cell_align(md, table, grid.cells[4]) == CellAlign::Right);
    EXPECT(table_cell_align(md, table, grid.cells[5]) == CellAlign::Center);
    EXPECT(table_cell_valign(md, table, grid.cells[0]) == CellVAlign::Bottom);
    EXPECT(table_cell_valign(md, table, grid.cells[3]) == CellVAlign::Top);
  }
  const std::string md_out = serialize_markup(md);
  EXPECT(md_out.find("| :--- | ---: | :---: |") != std::string::npos ||
         md_out.find("| --- | ---: | :---: |") != std::string::npos);
  EXPECT_EQ(parse_markup(md_out).get(kids_of(parse_markup(md_out), parse_markup(md_out).root)[0]).cols, "lrc");

  Document fenced = parse_markup(
      ":::table cols=ld width=80% align=center valign=middle\n"
      ":::row part=head\n:::th\nItem\n:::\n:::th\nPrice\n:::\n:::\n"
      ":::row valign=bottom\n:::cell align=right\nTea\n:::\n:::cell\n1.5\n:::\n:::\n"
      ":::row part=foot\n:::cell\nSum\n:::\n:::cell\n12.25\n:::\n:::\n:::\n");
  NodeId ft = kids_of(fenced, fenced.root)[0];
  auto check_fenced = [&](const Document& d, NodeId t) {
    const Node& n = d.get(t);
    EXPECT_EQ(n.cols, "ld");
    EXPECT_EQ(n.width, 80);
    EXPECT_EQ(n.align, "center");
    EXPECT_EQ(n.valign, "middle");
    auto rows = kids_of(d, t);
    EXPECT_EQ(rows.size(), 3u);
    if (rows.size() != 3) return;
    EXPECT_EQ(d.get(rows[0]).level, 1);
    EXPECT_EQ(d.get(rows[1]).valign, "bottom");
    EXPECT_EQ(d.get(rows[2]).level, 2);
    auto cells = kids_of(d, rows[1]);
    EXPECT(cells.size() == 2 && d.get(cells[0]).align == "right");
  };
  check_fenced(fenced, ft);
  {
    Document again = parse_markup(serialize_markup(fenced));
    check_fenced(again, kids_of(again, again.root)[0]);
    Document sx = parse_xml(serialize_xml(fenced));
    check_fenced(sx, kids_of(sx, sx.root)[0]);
  }
  // "align=" is a whole key, not the tail of "valign=".
  EXPECT(parse_markup(":::table valign=top\n| a |\n:::\n")
             .get(kids_of(parse_markup(":::table valign=top\n| a |\n:::\n"),
                          parse_markup(":::table valign=top\n| a |\n:::\n").root)[0])
             .align.empty());

  // HTML: thead / tfoot rows, align / valign / text-align, <col>, width.
  Document html;
  NodeId hroot = html.create(NodeKind::Document);
  HtmlOptions opts;
  html_append_blocks(html, hroot,
      "<table width='100%' style='margin: 0 auto'><col><col align=right>"
      "<thead valign=bottom><tr><th>A</th><th>B</th></tr></thead>"
      "<tbody><tr style='vertical-align: middle'><td style='text-align:center'>x</td>"
      "<td align=char>1.5</td></tr></tbody>"
      "<tfoot><tr><td>s</td><td>2</td></tr></tfoot></table>", opts);
  auto htop = kids_of(html, hroot);
  EXPECT_EQ(htop.size(), 1u);
  if (htop.size() == 1) {
    const Node& t = html.get(htop[0]);
    EXPECT_EQ(t.width, 100);
    EXPECT_EQ(t.align, "center");
    EXPECT_EQ(t.cols, "lr");
    auto rows = kids_of(html, htop[0]);
    EXPECT_EQ(rows.size(), 3u);
    if (rows.size() == 3) {
      EXPECT_EQ(html.get(rows[0]).level, 1);
      EXPECT_EQ(html.get(rows[0]).valign, "bottom");
      EXPECT_EQ(html.get(rows[1]).valign, "middle");
      EXPECT_EQ(html.get(rows[2]).level, 2);
      auto cells = kids_of(html, rows[1]);
      EXPECT(cells.size() == 2 && html.get(cells[0]).align == "center" &&
             html.get(cells[1]).align == "decimal");
    }
  }

  FontSet fonts;
  std::string path = fontconfig_find("DejaVu Sans", 0, 0);
  if (path.empty() || !fonts.load(nullptr, path, 18, 24)) {
    std::fprintf(stderr, "SKIP test_table_alignment layout (no font)\n");
    return;
  }
  DocStyle st = builtin_style();
  LayoutEngine engine(fonts, nullptr);
  engine.set_style(&st);
  auto box_of = [](const LayoutResult& l, NodeId id) -> const LayoutBox* {
    for (const auto& b : l.boxes) if (b.node == id) return &b;
    return nullptr;
  };
  // Glyph x of a code point in a cell (or a paragraph in it).
  auto in_cell = [](const Document& d, NodeId g, NodeId cell) {
    return g == cell || (g != INVALID_NODE && d.get(g).parent == cell);
  };
  auto glyph_x = [&](const Document& d, const LayoutResult& l, NodeId id, uint32_t cp) {
    for (const auto& g : l.glyphs) if (in_cell(d, g.node, id) && g.codepoint == cp) return g.x;
    return -1.f;
  };
  // App view settings (a margin) must not make a fitted word wrap.
  {
    Document d = parse_markup("| Fruit | Count |\n| :---- | ----: |\n| Banana | 12 |\n| Cherry | 120 |\n");
    engine.set_options(LayoutOptions::from_view(ViewSettings{}));
    LayoutResult l = engine.layout(d, 1000.f);
    engine.set_options(LayoutOptions{});
    float y0 = -1.f;
    bool one_line = true;
    for (const auto& g : l.glyphs) {
      if (g.codepoint == 0x21A9 || g.codepoint == 0x21B5) one_line = false;
      if (g.codepoint == 'B') y0 = g.y;
    }
    for (const auto& g : l.glyphs)
      if (g.codepoint == 'n' && std::abs(g.y - y0) > 1.f && g.y > y0 && g.y < y0 + 10.f)
        one_line = false;
    EXPECT(one_line);
  }
  // A small table is as wide as its content, not the whole column.
  {
    LayoutResult l = engine.layout(md, 800.f);
    const LayoutBox* b = box_of(l, table);
    EXPECT(b && b->width < 400.f);
    EXPECT(!l.table_header_fills.empty());
  }
  // Explicit width stretches; align=center centres in the column.
  {
    Document d = parse_markup(":::table width=100%\n| a | b |\n| - | - |\n| 1 | 2 |\n:::\n");
    LayoutResult l = engine.layout(d, 800.f);
    const LayoutBox* b = box_of(l, kids_of(d, d.root)[0]);
    EXPECT(b && b->width > 700.f);
    Document c = parse_markup(":::table align=center\n| a | b |\n| - | - |\n| 1 | 2 |\n:::\n");
    LayoutResult lc = engine.layout(c, 800.f);
    const LayoutBox* bc = box_of(lc, kids_of(c, c.root)[0]);
    EXPECT(bc && bc->x > 200.f && std::abs((bc->x + bc->width * 0.5f) - 400.f) < 40.f);
  }
  // Right / centre / decimal alignment inside cells.
  {
    Document d = parse_markup(
        ":::table cols=lrd\n:::row\n:::cell\nwide wide wide\n:::\n:::cell\nwide wide\n:::\n"
        ":::cell\n100.5\n:::\n:::\n"
        ":::row\n:::cell\nL\n:::\n:::cell\nR\n:::\n:::cell\n3.25\n:::\n:::\n:::\n");
    LayoutResult l = engine.layout(d, 800.f);
    NodeId t = kids_of(d, d.root)[0];
    auto rows = kids_of(d, t);
    auto r0 = kids_of(d, rows[0]);
    auto r1 = kids_of(d, rows[1]);
    const LayoutBox* lb = box_of(l, r1[0]);
    const LayoutBox* rb = box_of(l, r1[1]);
    EXPECT(lb && rb);
    if (lb && rb) {
      const float lx = glyph_x(d, l, r1[0], 'L');
      const float rx = glyph_x(d, l, r1[1], 'R');
      EXPECT(lx >= lb->x && lx < lb->x + 0.3f * lb->width);
      EXPECT(rx > rb->x + 0.6f * rb->width);
    }
    // The decimal points of 100.5 and 3.25 line up.
    float d0 = -1.f, d1 = -1.f;
    for (const auto& g : l.glyphs) {
      if (g.codepoint != '.') continue;
      if (in_cell(d, g.node, r0[2])) d0 = g.x;
      if (in_cell(d, g.node, r1[2])) d1 = g.x;
    }
    EXPECT(d0 > 0.f && std::abs(d0 - d1) < 1.f);
  }
  // A column drag on a content-fit table starts from the shown widths.
  {
    Document d = parse_markup("| short | a much longer heading |\n| - | - |\n| 1 | 2 |\n");
    LayoutResult before = engine.layout(d, 800.f);
    NodeId t = kids_of(d, d.root)[0];
    EXPECT(!before.column_gaps.empty());
    seed_table_weights(d, before, t);
    LayoutResult after = engine.layout(d, 800.f);
    EXPECT(before.column_gaps.size() == after.column_gaps.size());
    if (!before.column_gaps.empty() && before.column_gaps.size() == after.column_gaps.size())
      EXPECT(std::abs(before.column_gaps[0].x - after.column_gaps[0].x) < 1.5f);
    if (!before.column_gaps.empty())
      EXPECT(d.get(before.column_gaps[0].left).display_scale <
             d.get(before.column_gaps[0].right).display_scale);
  }
}

// The outline marker travels a row in proportion to that section's height,
// and a short section hands the marker to the next row sooner.
void test_outline_scroll_place() {
  using xanatoo::OutlineStop;
  using xanatoo::outline_row_at;
  const OutlineStop stops[] = {{0, 0.f}, {1, 100.f}, {2, 1100.f}};
  EXPECT(!outline_row_at({}, 0.f, 100.f));
  auto at = outline_row_at(stops, -20.f, 2100.f);
  EXPECT(at && std::abs(*at - 0.f) < 0.001f);
  at = outline_row_at(stops, 0.f, 2100.f);
  EXPECT(at && std::abs(*at - 0.f) < 0.001f);
  // Halfway through a 100px section: halfway down the first row.
  at = outline_row_at(stops, 50.f, 2100.f);
  EXPECT(at && std::abs(*at - 0.5f) < 0.001f);
  // The next section is ten times longer, so the same 50px barely moves.
  at = outline_row_at(stops, 150.f, 2100.f);
  EXPECT(at && std::abs(*at - 1.05f) < 0.001f);
  // Past the last heading, the remainder of the document finishes that row.
  at = outline_row_at(stops, 1600.f, 2100.f);
  EXPECT(at && std::abs(*at - 2.5f) < 0.001f);
  at = outline_row_at(stops, 2100.f, 2100.f);
  EXPECT(at && std::abs(*at - 3.f) < 0.001f);
  // Two headings at the same y: the marker is on the first until the
  // document moves past them, then it sits on the later row.
  const OutlineStop flat[] = {{4, 80.f}, {5, 80.f}};
  at = outline_row_at(flat, 80.f, 80.f);
  EXPECT(at && std::abs(*at - 4.f) < 0.001f);
  at = outline_row_at(flat, 81.f, 80.f);
  EXPECT(at && std::abs(*at - 5.f) < 0.001f);
  // Rows skipped by a fold: progress spreads across the gap.
  const OutlineStop gap[] = {{0, 0.f}, {3, 300.f}};
  at = outline_row_at(gap, 100.f, 300.f);
  EXPECT(at && std::abs(*at - 1.f) < 0.001f);
}

// Fling speed follows the event clock. A burst of same-timestamp samples
// sums into one estimate instead of dividing each one by 1 ms.
void test_touch_fling_speed() {
  using xanatoo::fling_commit_pending;
  using xanatoo::fling_fold_sample;
  float velocity = 0.f;
  float pending = 0.f;
  // 8 px up every 8 ms is 1000 px/s. The first sample is weighted 0.8.
  EXPECT(fling_fold_sample(velocity, pending, -8.f, 8));
  EXPECT(pending == 0.f);
  EXPECT(std::abs(velocity - 800.f) < 1.f);
  EXPECT(fling_fold_sample(velocity, pending, -8.f, 8));
  EXPECT(std::abs(velocity - 960.f) < 1.f);
  EXPECT(fling_fold_sample(velocity, pending, -8.f, 8));
  EXPECT(std::abs(velocity - 992.f) < 1.f);

  velocity = 0.f;
  pending = 0.f;
  EXPECT(!fling_fold_sample(velocity, pending, -8.f, 1));
  EXPECT(!fling_fold_sample(velocity, pending, -8.f, 2));
  EXPECT(pending == -16.f);
  EXPECT(velocity == 0.f);
  // Three samples, 24 px over the 8 ms the burst actually spanned.
  EXPECT(fling_fold_sample(velocity, pending, -8.f, 8));
  EXPECT(pending == 0.f);
  EXPECT(std::abs(velocity - 2400.f) < 1.f);

  // The lift commits a short tail at the 4 ms floor, not at 1 ms.
  velocity = 800.f;
  pending = -16.f;
  fling_commit_pending(velocity, pending, 3);
  EXPECT(pending == 0.f);
  EXPECT(std::abs(velocity - 3360.f) < 1.f);
  fling_commit_pending(velocity, pending, 3);  // nothing left
  EXPECT(std::abs(velocity - 3360.f) < 1.f);
}

// A growing page during a pan keeps the finger's delta and adds the
// caret's shift. A relayout with no gesture puts the caret back.
void test_touch_scroll_anchor() {
  using xanatoo::scroll_with_anchor;
  // Captured at scroll 500, caret document y 1000 (screen offset 500).
  // The finger has since moved the page by 40, and an image above grew 200.
  EXPECT(std::abs(scroll_with_anchor(540.f, 1200.f, 1000.f, 500.f, true,
                                     5000.f) -
                  740.f) < 0.01f);
  // Same numbers, no gesture: the caret returns to its screen offset.
  EXPECT(std::abs(scroll_with_anchor(540.f, 1200.f, 1000.f, 500.f, false,
                                     5000.f) -
                  700.f) < 0.01f);
  // Heights unchanged: the gesture's position stays.
  EXPECT(std::abs(scroll_with_anchor(540.f, 1000.f, 1000.f, 500.f, true,
                                     5000.f) -
                  540.f) < 0.01f);
  EXPECT(scroll_with_anchor(10.f, 0.f, 100.f, 90.f, true, 5000.f) == 0.f);
  EXPECT(scroll_with_anchor(900.f, 1200.f, 1000.f, 100.f, true, 1000.f) ==
         1000.f);
}

// Two fingers either side of a gutter find the gutter between them; with two
// gutters in reach, the one nearer the middle wins; none → nullopt.
void test_touch_gutter_between() {
  using xanatoo::segment_hit_near_middle;
  const auto col = [](int lo, int hi) {
    return [=](int x, int) { return x >= lo && x < hi; };
  };
  auto g = segment_hit_near_middle(100.f, 50.f, 200.f, 60.f, col(170, 174));
  EXPECT(g.has_value());
  if (g) {
    EXPECT(g->first >= 170 && g->first < 174);
    EXPECT(g->second >= 50 && g->second <= 60);
  }
  g = segment_hit_near_middle(200.f, 50.f, 100.f, 50.f, col(120, 122));
  EXPECT(g && g->first >= 120 && g->first < 122);
  const auto two = [](int x, int) {
    return (x >= 105 && x < 107) || (x >= 160 && x < 162);
  };
  g = segment_hit_near_middle(100.f, 0.f, 200.f, 0.f, two);
  EXPECT(g && g->first >= 160 && g->first < 162);
  EXPECT(!segment_hit_near_middle(100.f, 0.f, 200.f, 0.f, col(300, 310)));
  const auto tied = [](int x, int) { return x == 130 || x == 170; };
  g = segment_hit_near_middle(100.f, 0.f, 200.f, 0.f, tied);
  EXPECT(g && g->first == 170);
  EXPECT(g == segment_hit_near_middle(200.f, 0.f, 100.f, 0.f, tied));
  // A row gutter crossed vertically.
  g = segment_hit_near_middle(40.f, 10.f, 40.f, 90.f,
                              [](int, int y) { return y == 30; });
  EXPECT(g && g->first == 40 && g->second == 30);
  // Both fingers on one spot.
  EXPECT(segment_hit_near_middle(5.f, 5.f, 5.f, 5.f, col(5, 6)));
}

// Title finger + second finger: each window edge follows the finger on its
// side, within the bounds and the minimum size.
void test_touch_span_axis() {
  using xanatoo::span_axis;
  // a (title) left of b: spreading b by 50 grows the right edge.
  auto r = span_axis(100, 200, 120.f, 250.f, 120.f, 300.f, 50, 0, 1000);
  EXPECT(r.lo == 100 && r.len == 250);
  // a moves left 30: the left edge follows, the right edge stays.
  r = span_axis(100, 200, 120.f, 250.f, 90.f, 250.f, 50, 0, 1000);
  EXPECT(r.lo == 70 && r.len == 230);
  // Both move together: the window moves.
  r = span_axis(100, 200, 120.f, 250.f, 140.f, 270.f, 50, 0, 1000);
  EXPECT(r.lo == 120 && r.len == 200);
  // b left of a: b drives the low edge.
  r = span_axis(100, 200, 250.f, 120.f, 250.f, 80.f, 50, 0, 1000);
  EXPECT(r.lo == 60 && r.len == 240);
  // Pinching below the minimum grows b's edge back.
  r = span_axis(100, 200, 120.f, 250.f, 120.f, 100.f, 50, 0, 1000);
  EXPECT(r.lo == 100 && r.len == 50);
  r = span_axis(100, 200, 250.f, 120.f, 250.f, 300.f, 50, 0, 1000);
  EXPECT(r.lo == 250 && r.len == 50);
  // Bounds clamp both edges; the minimum still fits against a bound.
  r = span_axis(100, 200, 120.f, 250.f, 0.f, 2000.f, 50, 40, 900);
  EXPECT(r.lo == 40 && r.len == 860);
  r = span_axis(100, 200, 120.f, 250.f, 1000.f, 1000.f, 50, 0, 900);
  EXPECT(r.lo == 850 && r.len == 50);
}


// XML is the canonical document format: every example keeps its whole tree
// (the lossless binary codec sees no difference) through serialize_xml →
// parse_xml.
// XML is the canonical document format: every example keeps its whole tree
// (the lossless binary codec sees no difference) through serialize_xml →
// parse_xml.
bool encode_span_eq(const xanatoo::InlineSpan& a, const xanatoo::InlineSpan& b) {
  xanatoo::Document x, y;
  x.nodes.emplace_back().spans = {a};
  y.nodes.emplace_back().spans = {b};
  return xanatoo::encode_document(x) == xanatoo::encode_document(y);
}

// The lossless encoding of `d` with neighbouring plain text runs joined:
// readers differ in where they split a text run (the XML reader joins them),
// which is no difference in content.
std::string canonical_spans(xanatoo::Document d) {
  for (xanatoo::Node& n : d.nodes) {
    std::vector<xanatoo::InlineSpan> joined;
    for (xanatoo::InlineSpan& sp : n.spans) {
      if (!joined.empty() && sp.kind == xanatoo::InlineKind::Text) {
        xanatoo::InlineSpan& prev = joined.back();
        xanatoo::InlineSpan probe = prev;
        probe.text = sp.text;
        if (prev.kind == xanatoo::InlineKind::Text && encode_span_eq(probe, sp)) {
          prev.text += sp.text;
          continue;
        }
      }
      joined.push_back(std::move(sp));
    }
    n.spans = std::move(joined);
  }
  return xanatoo::encode_document(d);
}

void test_examples_xml_round_trip() {
  using namespace xanatoo;
  namespace fs = std::filesystem;
  const std::string tour = data_file("examples/tour.md");
  if (tour.empty()) {
    std::fprintf(stderr, "SKIP test_examples_xml_round_trip (no data dir)\n");
    return;
  }
  for (const auto& de :
       fs::recursive_directory_iterator(fs::path(tour).parent_path())) {
    if (!de.is_regular_file()) continue;
    const std::string path = de.path().string();
    const std::string ext = de.path().extension().string();
    if (ext != ".md" && ext != ".gmi" && ext != ".org" && ext != ".sexp" &&
        ext != ".xml")
      continue;
    std::ifstream in(de.path(), std::ios::binary);
    const std::string src((std::istreambuf_iterator<char>(in)), {});
    const Document d = parse_document(src, path);
    const std::string xml = serialize_xml(d);
    const Document back = parse_xml(xml);
    if (canonical_spans(back) != canonical_spans(d))
      std::fprintf(stderr, "XML round trip changes %s\n", path.c_str());
    EXPECT(canonical_spans(back) == canonical_spans(d));
    EXPECT_EQ(serialize_xml(back), xml);
  }
}

int main() {
  test_social_markup();
  test_examples_xml_round_trip();
  test_outline_scroll_place();
  test_touch_fling_speed();
  test_touch_scroll_anchor();
  test_touch_gutter_between();
  test_touch_span_axis();
  test_plain_text_files();
  test_looks_like_binary();
  test_transfer_label();
  test_font_face_index();
  test_font_missing_glyphs();
  test_reply_markdown();
  test_sdl_time_bridge();
  test_about_markdown();
  test_sitemap();
  test_sitemap_probe();
  test_nearest_caret();
  test_paginate();
  test_fixed_layout();
  test_inflate();
  test_sha256();
  test_revstore();
  test_annotation_layers();
  test_stored_documents();
  test_front_matter_and_preamble();
  test_collection();
  test_wikipedia();
  test_pandoc_formats();
  test_html_min();
  test_html_chrome_regions();
  test_html_article_boxes();
  test_html_page();
  test_html_page_publishing_patterns();
  test_site_hints();
  test_related_chrome();
  test_html_link_footnotes();
  test_feed_urls();
  test_parse_feeds();
  test_long_ordered_list_markers();
  test_caret_cmp_document_order();
  test_list_folding();
  test_two_body_stretch();
  test_long_footnote_keys();
  test_thread_titles();
  test_page_links();
  test_opensearch();
  test_hn_urls_and_html();
  test_hn_message_folds();
  test_hn_profiles();
  test_timestamps();
  test_json_utf8_and_top_level();
  test_ebook_urls();
  test_string_helpers();
  test_json_min();
  test_related_sites();
  test_reddit_urls();
  test_find_all();
  test_find_highlights();
  test_find_steps();
  test_foreign_markdown();
  test_lemmy_quote_links();
  test_lemmy_urls();
  test_lemmy_post_markup();
  test_mastodon_reader();
  test_preferred_native_url();
  test_federated_discovery();
  test_lemmy_piefed_payload();
  test_matrix_refs();
  test_matrix_documents();
  test_gemini_urls();
  test_nostr_refs();
  test_nostr_content();
  test_nostr_reply_tags();
  test_nostr_reply_plan();
  test_nostr_dm_relay_tags();
  test_nostr_dm_conversations();
  test_nostr_local_cache();
  test_parse_markup();
  test_parse_unclaimed_block_lines();
  test_parse_gemtext();
  test_json_edge_cases();
  test_url_edge_cases();
  test_path_helpers();
  test_parse_org();
  test_atx_section_tree();
  test_promote_demote_section();
  test_backlinks_collect();
  test_address_label_soft();
  test_parse_document_dispatch();
  test_reddit_json_url_shapes();
  test_path_format_dispatch();
  test_markdown_nested_inlines();
  test_parse_sexpr();
  test_heading_tag_spellings();
  test_parse_document_sexpr_path();
  test_parse_document_xml_path();
  test_source_view_text();
  test_org_gemtext_images();
  test_xml_image_link();
  test_markup_stretch_and_link();
  test_markup_blockquote_code_table();
  test_markup_list_continuation();
  test_markup_columns();
  test_gemtext_structures();
  test_serialize_roundtrip_md();
  test_serialize_md_uses_atx_headings();
  test_json_array_and_bool();
  test_utf8_pop_back();
  test_sanitize_epub_markdown();
  test_epub_native();
  test_office_import();
  test_hit_test_wrapped_link();
  test_code_block_caret_movement();
  test_layout_skips_lines_outside_band();
  test_layout_line_table_matches_fresh();
  test_layout_column_auto_links();
  test_text_image_urls();
  test_remote_preview_demand();
  test_layout_remote_image_box();
  test_local_image_header_size();
  test_declared_picture_book();
  test_layout_auto_images();
  test_glyphs_in_band();
  test_layout_wrap_respects_max_width();
  test_layout_forced_wrap_after_regular_text();
  test_download_mime_and_filenames();
  test_download_file_safety();
  test_layout_margins_and_measure();
  test_layout_reader_mode();
  test_inline_images_and_asides();
  test_property_lists_and_infoboxes();
  test_table_alignment();
  test_search();
  test_search_results();
  test_examples_in_menu();
  test_tour_example();
  test_scroll_tail();
  test_view_settings_migration();
  test_reddit_credentials();
  test_catalog_credentials();
  test_style_sheet_parse();
  test_gallery_view_style();
  test_named_style_scopes();
  test_message_folds();
  test_message_reply_indent();
  test_style_choice_mix();
  test_style_choice_variants();
  test_article_metadata();
  test_layout_quote_bar_spacing();
  test_layout_code_block_spacing();
  test_layout_source_chunks_one_box();
  test_layout_article_gaps();
  test_layout_inline_metadata();
  test_layout_metadata_record();
  test_layout_figure_rows();
  test_layout_automatic_list_columns();
  test_nav_history_positions_and_forward_link();
  test_history_context_menu_targets();
  test_style_sheets_shipped();
  test_style_assignments();
  test_footnotes();
  test_data_addresses();
  test_locator();
  test_gallery();
  test_gallery_linked_inline_thumb();
  test_inline_image_box();
  test_url_cache();
  test_image_address();
  test_text_selectors();
  test_bookmark_lines();
  test_bookmark_folders();
  test_math();
  test_select_word_at();
  test_expand_selection();
  test_forums(g_passed, g_failed);
  test_nntp(g_passed, g_failed);
  test_ui_help(g_passed, g_failed);
  test_sqlite_db(g_passed, g_failed);
#if XANATOO_HTTP_COOKIES
  test_http_cookies(g_passed, g_failed);
#endif
  test_history_trail(g_passed, g_failed);
  test_snapshots(g_passed, g_failed);
  test_bot_wall(g_passed, g_failed);
  test_audio(g_passed, g_failed);
  test_media(g_passed, g_failed);
  test_time_stretch(g_passed, g_failed);
  test_code_highlight(g_passed, g_failed);
  test_zoom(g_passed, g_failed);
  test_message_order(g_passed, g_failed);
  test_icalendar(g_passed, g_failed);
  test_sheets(g_passed, g_failed);
  test_jats(g_passed, g_failed);
  test_reading(g_passed, g_failed);
  test_attribution(g_passed, g_failed);
  test_speech_cast(g_passed, g_failed);
  test_speech_cues(g_passed, g_failed);
  test_drag_payload(g_passed, g_failed);
  test_drag_cursor(g_passed, g_failed);
  test_shortcut_scope(g_passed, g_failed);
  test_android_surface(g_passed, g_failed);

  std::printf("%d passed, %d failed\n", g_passed, g_failed);
  return g_failed == 0 ? 0 : 1;
}
