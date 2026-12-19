// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

#include <string>
#include <vector>

#include "xanatoo/message_order.hpp"

namespace xanatoo {

// User preferences (view.conf) — not part of the document format. Mostly
// layout geometry (line spacing, margins, measure), plus a few behaviour
// switches set in Edit → Preferences.
struct ViewSettings {
  // Multiplier on font metrics line_height between wrapped lines (was 1.3).
  float line_spacing = 1.30f;
  // Left/right inset of the text column, in percent of the pane width
  // (each side; never less than kMinMarginPx).
  float margin_pct = 5.f;
  // Top inset before the first block (was 24).
  float margin_y = 24.f;
  // Cap on the text column in characters of the body font (follows zoom and
  // the style sheet); 0 = use the full pane (minus margins). When set, the
  // column is centered in the pane.
  int measure_chars = 0;
  // Maximum width of a block image as a percentage of its content column.
  static constexpr int kDefaultImageWidthPct = 60;
  int image_width_pct = kDefaultImageWidthPct;
  // Justify wrapped body lines (not last line / headings / code).
  bool justify = false;
  // Show the notes of on-screen footnote marks at the bottom of each pane.
  bool footnote_overlay = true;
  // Wash over the bookmarked passages of the page shown.
  bool bookmark_marks = true;
  // Ticks for the headings of the page on the scrollbar track.
  bool heading_ticks = true;
  // Reading trail (docs/READING.md): the after-image of what was read on
  // the scrollbar, and whether reading is recorded at all.
  bool reading_trail = true;
  bool track_reading = true;
  // Reading speed the trail assumes, and the seconds a page without text
  // (comic, scan) takes.
  int reading_wpm = 250;
  int reading_page_s = 8;
  // Learn both from how fast the reader moves on (state store: the pace);
  // picking a speed turns it off.
  bool reading_learn = false;
  // A faint bar in the page margin beside what was read (style role
  // `read-mark`); off by default, the scrollbar is enough mostly.
  bool reading_margin = false;
  // Room past the last line, about two thirds of the view, so the end of
  // a page can sit up in a comfortable reading position. The space is
  // drawn as the desk below the page, and the scrollbar marks it. On by
  // default. Paged reading and the page viewer ignore it.
  bool overscroll = true;
  // Split view: hovering a link in the left pane previews it on the right.
  // Off by default: the right pane changing without a click confuses.
  bool hover_preview = false;
  // History panel: clicking a visit still in a view's Back / Forward trail
  // steps that trail back (or forward) to it instead of opening the page
  // as a new visit. Off: every click is a new visit (the older behaviour).
  bool history_rewinds = true;
  // Bare http(s):// text becomes a clickable link at display time, in every
  // format (the document is not changed). On by default.
  bool auto_links = true;
  // Bare http(s):// addresses of image files (and links whose text is such
  // an address) also show the picture under their paragraph, at display
  // time. On by default.
  bool auto_images = true;
  bool image_referer = true;
  bool show_failed_images = true;
  // Followed links and typed addresses of web pages that have a native
  // view (Wikipedia, HN, Reddit, YouTube, GitHub, …) open in it; the URL
  // bar's Native toggle still shows the web page. On by default.
  bool native_views = true;
  bool auto_list_columns = true;
  static constexpr int kSpeechRates[] = {50, 75, 100, 125, 150, 175, 200, 250};
  bool speech_follow = true;
  // The panel's copy of the sentence being read: the reading card, or one
  // line when the panel is short. Off leaves the status row and the controls.
  bool speech_text = true;
  int speech_rate = 100;
  std::string speech_voice;  // empty uses the engine default
  // Each author of a thread reads with another voice (docs/AUTHORS.md).
  bool speech_author_voices = true;
  // Headings, lists, quotes, code and tables sound different: tones,
  // pauses and tempo (docs/dev/CONTENT.md "Structure cues").
  bool speech_cues = true;
  // Headings read in another voice of the same language, when there is one.
  bool speech_heading_voice = true;
  // Android: check for new APKs on startup, only with the user’s consent.
  bool auto_updates = false;
  // Reader mode for views that were not switched themselves: web pages show
  // without their navigation, sidebars and footers. Off by default.
  bool reader_mode = false;
  // Paged reading for views that were not switched themselves: the page is
  // cut into pages (docs/PAGED.md) instead of scrolling. Off by default.
  bool paged = false;
  // Text columns per spread when paged: 0 = as many as the width allows.
  int page_columns = 0;
  // Document style sheet (styles/<name>.xss); "default" = built in.
  std::string style = "default";
  // Sheets lending their colours / fonts on top of `style` (and of a
  // pinned sheet); empty = the sheet's own. StyleChoice in style.hpp.
  std::string style_colors;
  std::string style_fonts;
  // Default search engine (search.hpp id): search bar choice, and the target
  // of the "?" location-bar keyword. Saved in view.conf; Preferences has a
  // dropdown to pick one of the engines that are switched on.
  std::string search_engine = "wikipedia";
  // Engines the user switched on / off against their default
  // (SearchEngine::enabled); view.conf keeps comma-separated ids.
  std::vector<std::string> search_on, search_off;
  // Preferred languages, best first ("de", "en-GB"): the Accept-Language
  // header of web requests. Empty = en-US, en. view.conf: comma-separated.
  std::vector<std::string> languages;
  // Multiplier on the platform's normal chrome scale; 1 = platform default.
  float ui_scale = 1.f;
  // What the zoom keys change for pages: "shared" (all pages together),
  // "site" (per domain / service, zoom.conf) or "tab" (zoom.hpp).
  std::string zoom_scope = "site";
  // Own zoom steps of the Context panel and of the Help panels, over the
  // base size (they follow the shared zoom).
  int context_zoom = 0;
  int help_zoom = 0;
  // Message order per service (message_order.hpp); one not listed is As
  // Served. view.conf: message_order=nostr:newest,reddit:score.
  MessageOrders message_orders;

  static constexpr float kLineTight = 1.10f;
  static constexpr float kLineNormal = 1.30f;
  static constexpr float kLineRelaxed = 1.55f;
  static constexpr float kLineLoose = 1.80f;

  // Menu steps: margin percent per side, measure in characters (0 = full).
  static constexpr float kMarginSteps[] = {2.f, 5.f, 10.f, 15.f, 20.f, 25.f,
                                           30.f};
  static constexpr int kImageWidthSteps[] = {20, 40, 60, 80, 100};
  static constexpr int kMeasureSteps[] = {0, 60, 72, 90, 120, 160, 200, 300};
  // Floor so text never touches the pane edge / scrollbar (px, pre-DPI).
  static constexpr float kMinMarginPx = 8.f;

  void clamp();
};

std::string view_settings_path();
bool load_view_settings(ViewSettings& out);
bool save_view_settings(const ViewSettings& in);

}  // namespace xanatoo
