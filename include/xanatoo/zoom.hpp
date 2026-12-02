// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

// Text zoom (docs/ZOOM.md): every zoom is a number of steps relative to the
// shared base size; pure helpers, no SDL.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>

namespace xanatoo {

// What the zoom keys change for pages (panels always keep their own).
enum class ZoomScope : unsigned char {
  Shared,  // one size for every page: steps move the base
  Site,    // remembered per domain / service (zoom.conf)
  Tab,     // per tab, for this session
};

inline const char* zoom_scope_name(ZoomScope s) {
  switch (s) {
    case ZoomScope::Site: return "site";
    case ZoomScope::Tab: return "tab";
    case ZoomScope::Shared: break;
  }
  return "shared";
}

inline ZoomScope zoom_scope_from(std::string_view name) {
  if (name == "site") return ZoomScope::Site;
  if (name == "tab") return ZoomScope::Tab;
  return ZoomScope::Shared;
}

// Body / heading limits of a zoomed size (px, before the style sheet).
constexpr int kZoomBodyMin = 10, kZoomBodyMax = 48;
constexpr int kZoomHeadingMin = 14, kZoomHeadingMax = 64;
// Each step is one body pixel and two heading pixels.
constexpr int kZoomMaxSteps = 40;

struct ZoomSizes {
  int body = 0;
  int heading = 0;
  bool operator==(const ZoomSizes&) const = default;
  bool operator<(const ZoomSizes& o) const {
    return std::pair(body, heading) < std::pair(o.body, o.heading);
  }
};

inline ZoomSizes zoom_sizes(ZoomSizes base, int steps) {
  return {std::clamp(base.body + steps, kZoomBodyMin, kZoomBodyMax),
          std::clamp(base.heading + 2 * steps, kZoomHeadingMin,
                     kZoomHeadingMax)};
}

// Steps that keep `base + steps` inside the body limits.
inline int clamp_zoom_steps(int base_body, int steps) {
  return std::clamp(steps, kZoomBodyMin - base_body, kZoomBodyMax - base_body);
}

// Size shown to the reader: body px against the default body px, rounded.
inline int zoom_percent(int body_px, int default_body_px) {
  if (default_body_px <= 0) return 100;
  return static_cast<int>(std::lround(100.0 * body_px / default_body_px));
}

// zoom.conf: `key=steps` lines (`domain:example.org=2`, `service:hn=-1`,
// `local=1`); comments and malformed lines are skipped, 0 is dropped.
using SiteZooms = std::map<std::string, int>;

inline bool valid_zoom_key(std::string_view key) {
  if (key.empty() || key.size() > 260) return false;
  for (unsigned char c : key)
    if (!(std::isalnum(c) || c == '.' || c == '-' || c == '_' || c == ':'))
      return false;
  return true;
}

inline SiteZooms parse_site_zooms(std::string_view text) {
  SiteZooms out;
  while (!text.empty()) {
    const size_t nl = text.find('\n');
    std::string_view line = text.substr(0, nl);
    text = nl == std::string_view::npos ? std::string_view{} : text.substr(nl + 1);
    while (!line.empty() && (line.back() == '\r' || line.back() == ' '))
      line.remove_suffix(1);
    if (line.empty() || line.front() == '#') continue;
    const size_t eq = line.find('=');
    if (eq == std::string_view::npos) continue;
    const std::string_view key = line.substr(0, eq);
    const std::string value(line.substr(eq + 1));
    if (!valid_zoom_key(key) || value.empty() || value.size() > 4) continue;
    size_t used = 0;
    int steps = 0;
    try {
      steps = std::stoi(value, &used);
    } catch (...) {
      continue;
    }
    if (used != value.size() || steps == 0) continue;
    out[std::string(key)] =
        std::clamp(steps, -kZoomMaxSteps, kZoomMaxSteps);
  }
  return out;
}

inline std::string format_site_zooms(const SiteZooms& zooms) {
  std::ostringstream out;
  out << "# xanatoo text zoom per site: key=steps (domain > service)\n";
  for (const auto& [key, steps] : zooms)
    if (steps != 0 && valid_zoom_key(key)) out << key << "=" << steps << "\n";
  return out.str();
}

// Short label of a site key for menus: "example.org", "hn", "local files".
inline std::string zoom_key_label(std::string_view key) {
  if (key.substr(0, 7) == "domain:") return std::string(key.substr(7));
  if (key.substr(0, 8) == "service:") return std::string(key.substr(8));
  if (key == "local") return "local files";
  return std::string(key);
}

}  // namespace xanatoo
