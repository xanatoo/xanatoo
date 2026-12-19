// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/view_settings.hpp"
#include "xanatoo/paths.hpp"
#include "xanatoo/util.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

namespace fs = std::filesystem;

namespace xanatoo {

void ViewSettings::clamp() {
  speech_rate = std::clamp(speech_rate, 50, 250);
  line_spacing = std::clamp(line_spacing, 1.0f, 2.5f);
  margin_pct = std::clamp(margin_pct, 0.f, 40.f);
  image_width_pct = std::clamp(image_width_pct, 20, 100);
  margin_y = std::clamp(margin_y, 0.f, 120.f);
  page_columns = std::clamp(page_columns, 0, 3);
  ui_scale = std::isfinite(ui_scale)
                 ? std::clamp(ui_scale, 0.65f, 2.0f)
                 : 1.f;
  if (zoom_scope != "shared" && zoom_scope != "tab") zoom_scope = "site";
  context_zoom = std::clamp(context_zoom, -40, 40);
  help_zoom = std::clamp(help_zoom, -40, 40);
  if (measure_chars < 0) measure_chars = 0;
  if (measure_chars > 0 && measure_chars < 20) measure_chars = 20;
  if (measure_chars > 400) measure_chars = 400;
}

namespace {

// Old view.conf stored pixel values: map them onto the nearest menu step.
float margin_from_px(float px) {
  float best = ViewSettings::kMarginSteps[0];
  for (float s : ViewSettings::kMarginSteps)
    if (std::abs(s - px / 6.4f) < std::abs(best - px / 6.4f)) best = s;
  return best;
}

int measure_from_px(float px) {
  if (px < 1.f) return 0;
  int best = ViewSettings::kMeasureSteps[1];
  for (int s : ViewSettings::kMeasureSteps)
    if (s > 0 && std::abs(s - px / 10.f) < std::abs(best - px / 10.f))
      best = s;
  return best;
}

}  // namespace

std::string view_settings_path() {
  const std::string dir = config_dir();
  if (dir.empty()) return {};
  return (fs::path(dir) / "view.conf").string();
}

bool load_view_settings(ViewSettings& out) {
  ViewSettings def;
  out = def;
  std::ifstream in(view_settings_path());
  if (!in) return false;
  std::string line;
  bool have_pct = false, have_chars = false;
  while (std::getline(in, line)) {
    if (line.empty() || line[0] == '#' || line[0] == ';') continue;
    auto eq = line.find('=');
    if (eq == std::string::npos) continue;
    std::string key = line.substr(0, eq);
    std::string val = line.substr(eq + 1);
    auto trim = [](std::string& s) {
      while (!s.empty() && (s.back() == ' ' || s.back() == '\t' ||
                            s.back() == '\r'))
        s.pop_back();
      size_t i = 0;
      while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) ++i;
      if (i) s.erase(0, i);
    };
    trim(key);
    trim(val);
    try {
      if (key == "line_spacing")
        out.line_spacing = std::stof(val);
      else if (key == "margin_pct") {
        out.margin_pct = std::stof(val);
        have_pct = true;
      }
      else if (key == "margin_x" && !have_pct)
        out.margin_pct = margin_from_px(std::stof(val));
      else if (key == "margin_y")
        out.margin_y = std::stof(val);
      else if (key == "measure_chars") {
        out.measure_chars = std::stoi(val);
        have_chars = true;
      }
      else if (key == "max_content_width" && !have_chars)
        out.measure_chars = measure_from_px(std::stof(val));
      else if (key == "image_width_pct")
        out.image_width_pct = std::stoi(val);
      else if (key == "justify")
        out.justify = (val == "1" || val == "true" || val == "yes");
      else if (key == "zoom_scope")
        out.zoom_scope = val;
      else if (key == "context_zoom")
        out.context_zoom = std::stoi(val);
      else if (key == "help_zoom")
        out.help_zoom = std::stoi(val);
      else if (key == "footnotes")
        out.footnote_overlay = (val == "1" || val == "true" || val == "yes");
      else if (key == "bookmark_marks")
        out.bookmark_marks = (val == "1" || val == "true" || val == "yes");
      else if (key == "heading_ticks")
        out.heading_ticks = (val == "1" || val == "true" || val == "yes");
      else if (key == "reading_trail")
        out.reading_trail = (val == "1" || val == "true" || val == "yes");
      else if (key == "track_reading")
        out.track_reading = (val == "1" || val == "true" || val == "yes");
      else if (key == "reading_wpm")
        out.reading_wpm = std::clamp(std::atoi(val.c_str()), 50, 2000);
      else if (key == "reading_page_s")
        out.reading_page_s = std::clamp(std::atoi(val.c_str()), 1, 600);
      else if (key == "reading_learn")
        out.reading_learn = (val == "1" || val == "true" || val == "yes");
      else if (key == "reading_margin")
        out.reading_margin = (val == "1" || val == "true" || val == "yes");
      else if (key == "overscroll")
        out.overscroll = (val == "1" || val == "true" || val == "yes");
      else if (key == "message_order")
        out.message_orders = parse_message_orders(val);
      else if (key == "hover_preview")
        out.hover_preview = (val == "1" || val == "true" || val == "yes");
      else if (key == "history_rewinds")
        out.history_rewinds = (val == "1" || val == "true" || val == "yes");
      else if (key == "auto_links")
        out.auto_links = (val == "1" || val == "true" || val == "yes");
      else if (key == "auto_images")
        out.auto_images = (val == "1" || val == "true" || val == "yes");
      else if (key == "image_referer")
        out.image_referer = (val == "1" || val == "true" || val == "yes");
      else if (key == "show_failed_images")
        out.show_failed_images = (val == "1" || val == "true" || val == "yes");
      else if (key == "native_views")
        out.native_views = (val == "1" || val == "true" || val == "yes");
      else if (key == "auto_list_columns")
        out.auto_list_columns = (val == "1" || val == "true" || val == "yes");
      else if (key == "speech_follow")
        out.speech_follow = (val == "1" || val == "true" || val == "yes");
      else if (key == "speech_text")
        out.speech_text = (val == "1" || val == "true" || val == "yes");
      else if (key == "speech_rate")
        out.speech_rate = std::stoi(val);
      else if (key == "speech_voice")
        out.speech_voice = val;
      else if (key == "speech_author_voices")
        out.speech_author_voices = (val == "1" || val == "true" || val == "yes");
      else if (key == "speech_cues")
        out.speech_cues = (val == "1" || val == "true" || val == "yes");
      else if (key == "speech_heading_voice")
        out.speech_heading_voice = (val == "1" || val == "true" || val == "yes");
      else if (key == "auto_updates")
        out.auto_updates = (val == "1" || val == "true" || val == "yes");
      else if (key == "reader_mode")
        out.reader_mode = (val == "1" || val == "true" || val == "yes");
      else if (key == "paged")
        out.paged = (val == "1" || val == "true" || val == "yes");
      else if (key == "page_columns")
        out.page_columns = std::stoi(val);
      else if (key == "style" && !val.empty())
        out.style = val;
      else if (key == "style_colors")
        out.style_colors = val;
      else if (key == "style_fonts")
        out.style_fonts = val;
      else if (key == "search_engine" && !val.empty())
        out.search_engine = val;
      else if (key == "search_on" || key == "search_off" || key == "languages") {
        auto& list = key == "search_on" ? out.search_on
                     : key == "search_off" ? out.search_off : out.languages;
        list.clear();
        std::string_view rest = val;
        while (!rest.empty()) {
          const size_t comma = rest.find(',');
          std::string_view id = rest.substr(0, comma);
          trim_ascii(id);
          if (!id.empty()) list.emplace_back(id);
          if (comma == std::string_view::npos) break;
          rest.remove_prefix(comma + 1);
        }
      }
      else if (key == "ui_scale")
        out.ui_scale = std::stof(val);
    } catch (...) {
    }
  }
  out.clamp();
  return true;
}

bool save_view_settings(const ViewSettings& in) {
  ViewSettings v = in;
  v.clamp();
  if (no_save()) return true;
  const std::string path = view_settings_path();
  if (path.empty()) return false;
  std::ostringstream out;
  out << "# xanatoo preferences (not document format)\n";
  out << "line_spacing=" << v.line_spacing << "\n";
  out << "margin_pct=" << v.margin_pct << "\n";
  out << "margin_y=" << v.margin_y << "\n";
  out << "measure_chars=" << v.measure_chars << "\n";
  out << "image_width_pct=" << v.image_width_pct << "\n";
  out << "justify=" << (v.justify ? "1" : "0") << "\n";
  out << "footnotes=" << (v.footnote_overlay ? "1" : "0") << "\n";
  out << "zoom_scope=" << v.zoom_scope << "\n";
  out << "context_zoom=" << v.context_zoom << "\n";
  out << "help_zoom=" << v.help_zoom << "\n";
  out << "bookmark_marks=" << (v.bookmark_marks ? "1" : "0") << "\n";
  out << "heading_ticks=" << (v.heading_ticks ? "1" : "0") << "\n";
  out << "reading_trail=" << (v.reading_trail ? "1" : "0") << "\n";
  out << "track_reading=" << (v.track_reading ? "1" : "0") << "\n";
  out << "reading_wpm=" << v.reading_wpm << "\n";
  out << "reading_page_s=" << v.reading_page_s << "\n";
  out << "reading_learn=" << (v.reading_learn ? "1" : "0") << "\n";
  out << "reading_margin=" << (v.reading_margin ? "1" : "0") << "\n";
  out << "overscroll=" << (v.overscroll ? "1" : "0") << "\n";
  out << "hover_preview=" << (v.hover_preview ? "1" : "0") << "\n";
  if (!v.message_orders.empty())
    out << "message_order=" << format_message_orders(v.message_orders) << "\n";
  out << "history_rewinds=" << (v.history_rewinds ? "1" : "0") << "\n";
  out << "auto_links=" << (v.auto_links ? "1" : "0") << "\n";
  out << "speech_follow=" << (v.speech_follow ? "1" : "0") << "\n";
  out << "speech_text=" << (v.speech_text ? "1" : "0") << "\n";
  out << "speech_rate=" << v.speech_rate << "\n";
  out << "speech_voice=" << v.speech_voice << "\n";
  out << "speech_author_voices=" << (v.speech_author_voices ? "1" : "0") << "\n";
  out << "speech_cues=" << (v.speech_cues ? "1" : "0") << "\n";
  out << "speech_heading_voice=" << (v.speech_heading_voice ? "1" : "0") << "\n";
  out << "auto_list_columns=" << (v.auto_list_columns ? "1" : "0") << "\n";
  out << "auto_images=" << (v.auto_images ? "1" : "0") << "\n";
  out << "image_referer=" << (v.image_referer ? "1" : "0") << "\n";
  out << "show_failed_images=" << (v.show_failed_images ? "1" : "0") << "\n";
  out << "native_views=" << (v.native_views ? "1" : "0") << "\n";
  out << "auto_updates=" << (v.auto_updates ? "1" : "0") << "\n";
  out << "reader_mode=" << (v.reader_mode ? "1" : "0") << "\n";
  out << "paged=" << (v.paged ? "1" : "0") << "\n";
  out << "page_columns=" << v.page_columns << "\n";
  out << "style=" << v.style << "\n";
  out << "style_colors=" << v.style_colors << "\n";
  out << "style_fonts=" << v.style_fonts << "\n";
  out << "search_engine=" << v.search_engine << "\n";
  auto ids = [](const std::vector<std::string>& list) {
    std::string s;
    for (const std::string& id : list) s += (s.empty() ? "" : ",") + id;
    return s;
  };
  out << "search_on=" << ids(v.search_on) << "\n";
  out << "search_off=" << ids(v.search_off) << "\n";
  out << "languages=" << ids(v.languages) << "\n";
  out << "ui_scale=" << v.ui_scale << "\n";
  return write_file_atomic(path, out.str());
}

}  // namespace xanatoo
