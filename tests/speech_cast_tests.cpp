// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
//
// Offline tests for per-author speech voices (speech_cast.hpp).
// Part of xanatoo_tests (test_speech_cast is called from unit_tests.cpp).

#include "xanatoo/speech_cast.hpp"

#include <cstdio>
#include <string>
#include <vector>

namespace {
int g_passed = 0;
int g_failed = 0;
void expect(bool cond, const char* expr, const char* file, int line) {
  if (cond) {
    ++g_passed;
    return;
  }
  ++g_failed;
  std::fprintf(stderr, "FAIL %s:%d: %s\n", file, line, expr);
}
}  // namespace

#define EXPECT(c) expect(!!(c), #c, __FILE__, __LINE__)
#define EXPECT_EQ(a, b) expect((a) == (b), #a " == " #b, __FILE__, __LINE__)

using namespace xanatoo;

void test_speech_cast(int& passed, int& failed) {
  EXPECT_EQ(voice_language("en_US-lessac-medium"), "en");
  EXPECT_EQ(voice_language("en-us-x-sfg-local"), "en");
  EXPECT_EQ(voice_language("DE_de-thorsten"), "de");
  EXPECT_EQ(voice_language("42"), "");

  const std::vector<std::string> voices = {
      "en_US-ryan-high", "de_DE-thorsten-medium", "en_GB-alba-medium",
      "en_US-lessac-medium", "en_US-amy-low", "en_US-amy-low"};
  // Same language as the chosen voice, sorted, chosen one left out.
  const auto cast = speech_cast(voices, "en_US-lessac-medium", "de");
  EXPECT_EQ(cast, (std::vector<std::string>{"en_GB-alba-medium", "en_US-amy-low",
                                            "en_US-ryan-high"}));
  // No chosen voice: the document's language; no language: every voice.
  EXPECT_EQ(speech_cast(voices, "", "de-AT"),
            (std::vector<std::string>{"de_DE-thorsten-medium"}));
  EXPECT_EQ(speech_cast(voices, "", "").size(), 5u);

  // First appearance order; unknown authors are no speaker.
  std::vector<std::string> speakers;
  EXPECT_EQ(speaker_index(speakers, "hn:user?id=op"), 0);
  EXPECT_EQ(speaker_index(speakers, "hn:user?id=b"), 1);
  EXPECT_EQ(speaker_index(speakers, ""), -1);
  EXPECT_EQ(speaker_index(speakers, "hn:user?id=op"), 0);
  EXPECT_EQ(speaker_index(speakers, "name:c"), 2);
  EXPECT_EQ(speakers.size(), 3u);

  // The OP and unknown text keep the chosen voice; the rest wrap the cast.
  const std::string chosen = "en_US-lessac-medium";
  EXPECT_EQ(cast_voice(0, chosen, cast), chosen);
  EXPECT_EQ(cast_voice(-1, chosen, cast), chosen);
  EXPECT_EQ(cast_voice(1, chosen, cast), "en_GB-alba-medium");
  EXPECT_EQ(cast_voice(3, chosen, cast), "en_US-ryan-high");
  EXPECT_EQ(cast_voice(4, chosen, cast), "en_GB-alba-medium");
  EXPECT_EQ(cast_voice(5, chosen, {}), chosen);

  // Reading on after the page is read again.
  const std::vector<std::string> before{"A.", "B.", "C.", "D."};
  auto r = resume_speech(before, 2, {"New.", "A.", "B.", "C.", "D."});
  EXPECT(r && r->index == 3 && r->same);
  // The nearest copy of a repeated sentence.
  r = resume_speech({"X.", "Y.", "X.", "Z."}, 2, {"X.", "Y.", "X.", "Z."});
  EXPECT(r && r->index == 2 && r->same);
  // The sentence went away: the next one still there, not the same clip.
  r = resume_speech(before, 1, {"A.", "B!", "C.", "D."});
  EXPECT(r && r->index == 2 && !r->same);
  EXPECT(!resume_speech(before, 1, {"Other."}));
  EXPECT(!resume_speech(before, 1, {}));
  EXPECT(!resume_speech(before, 9, before));

  passed += g_passed;
  failed += g_failed;
}
