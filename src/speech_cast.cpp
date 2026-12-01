// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>

#include "xanatoo/speech_cast.hpp"

#include <algorithm>

namespace xanatoo {

std::string voice_language(std::string_view voice) {
  std::string out;
  for (char c : voice) {
    if (c >= 'A' && c <= 'Z') c = static_cast<char>(c - 'A' + 'a');
    if (c < 'a' || c > 'z') break;
    out += c;
  }
  return out;
}

std::vector<std::string> speech_cast(const std::vector<std::string>& voices,
                                     const std::string& chosen,
                                     std::string_view lang) {
  const std::string want = voice_language(chosen.empty() ? lang : chosen);
  std::vector<std::string> out;
  for (const std::string& v : voices) {
    if (v.empty() || v == chosen) continue;
    if (!want.empty() && voice_language(v) != want) continue;
    out.push_back(v);
  }
  std::sort(out.begin(), out.end());
  out.erase(std::unique(out.begin(), out.end()), out.end());
  return out;
}

int speaker_index(std::vector<std::string>& speakers, const std::string& key) {
  if (key.empty()) return -1;
  const auto it = std::find(speakers.begin(), speakers.end(), key);
  if (it != speakers.end()) return static_cast<int>(it - speakers.begin());
  speakers.push_back(key);
  return static_cast<int>(speakers.size() - 1);
}

std::string cast_voice(int speaker, const std::string& chosen,
                       const std::vector<std::string>& cast) {
  if (speaker <= 0 || cast.empty()) return chosen;
  return cast[static_cast<size_t>(speaker - 1) % cast.size()];
}

}  // namespace xanatoo
