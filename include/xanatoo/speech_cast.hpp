// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

// Per-author text to speech voices (docs/AUTHORS.md "Text to speech
// voices"). Pure functions: no SDL, no speech engine.

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace xanatoo {

// The language part of an engine voice name, lower case: "en_US-lessac-medium"
// (Piper) and "en-us-x-sfg-local" (Android) are both "en". Empty when the
// name does not start with letters.
std::string voice_language(std::string_view voice);

// The voices other authors get: those of `voices` with the chosen voice's
// language (with no chosen voice: `lang`, a BCP 47 tag; empty: any), sorted,
// the chosen voice itself left out.
std::vector<std::string> speech_cast(const std::vector<std::string>& voices,
                                     const std::string& chosen,
                                     std::string_view lang);

// Speakers in order of first appearance: the index of `key` in `speakers`,
// appended when new. An empty key (no known author) is -1.
int speaker_index(std::vector<std::string>& speakers, const std::string& key);

// The voice of speaker `speaker`: the chosen voice for speaker 0 and for
// no speaker (-1), then the cast in order, wrapping around; the chosen
// voice when the cast is empty.
std::string cast_voice(int speaker, const std::string& chosen,
                       const std::vector<std::string>& cast);

// Where reading goes on when the page it came from is read again
// (reloaded, edited, reopened): `old_texts` are the sentences being read,
// `current` the one being spoken, `texts` the page's sentences now. The same
// sentence nearest to index `current` wins (`same`: its clip can play on);
// else the first of the next `lookahead` old sentences that is still there.
struct SpeechResume {
  size_t index = 0;
  bool same = false;
};
std::optional<SpeechResume> resume_speech(const std::vector<std::string>& old_texts,
                                          size_t current,
                                          const std::vector<std::string>& texts,
                                          size_t lookahead = 16);

}  // namespace xanatoo
