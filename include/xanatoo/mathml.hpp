// SPDX-License-Identifier: GPL-3.0-or-later
// Copyright (C) 2026 Ingo Ruhnke <grumbel@gmail.com>
#pragma once

// Presentation MathML → TeX, for <math> that carries no TeX of its own
// (no x-tex annotation, no alttext): JATS articles, MathML web pages. The
// result goes through the TeX parser like any other formula (docs/MATH.md
// "Where formulas come from"). Pure; tests in tests/unit_tests.cpp (test_math).

#include <string>
#include <string_view>

namespace xanatoo {

// `xml` is a <math> element or its content; a `mml:` (any) prefix is
// ignored. Unknown elements give their children; "" when nothing is left.
std::string mathml_to_tex(std::string_view xml);

}  // namespace xanatoo
