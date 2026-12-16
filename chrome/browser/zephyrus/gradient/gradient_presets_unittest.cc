// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/zephyrus/gradient/gradient_presets.h"

#include <set>
#include <string>

#include "testing/gtest/include/gtest/gtest.h"
#include "ui/gfx/color_utils.h"

namespace zephyrus::gradient {
namespace {

// The chrome's text: Material's on-surface ink in each scheme.
constexpr SkColor kDarkInk = 0xFFE3E3E3;
constexpr SkColor kLightInk = 0xFF1F1F1F;

double Contrast(SkColor a, SkColor b) {
  return color_utils::GetContrastRatio(a, b);
}

TEST(GradientPresetsTest, SixPresetsWithStableKeys) {
  ASSERT_EQ(Presets().size(), 6u);
  std::set<std::string> keys;
  for (const Preset& preset : Presets()) {
    EXPECT_TRUE(keys.insert(preset.key).second) << preset.key;
  }
  EXPECT_EQ(PresetForPref(0), nullptr);
  EXPECT_EQ(PresetForPref(7), nullptr);
  EXPECT_EQ(PresetForPref(-1), nullptr);
  EXPECT_EQ(std::string(PresetForPref(1)->key), "dusk");
}

// Every colour a preset can paint, still or at any moment of the drift,
// keeps the chrome's text at AAA contrast (7:1).
TEST(GradientPresetsTest, TextStaysReadableOnEveryColour) {
  for (const Preset& preset : Presets()) {
    for (bool dark : {true, false}) {
      const Variant& v = dark ? preset.dark : preset.light;
      const SkColor ink = dark ? kDarkInk : kLightInk;
      EXPECT_GE(Contrast(v.base, ink), 7.0) << preset.key << " base";
      for (double t = 0; t < 600; t += 7) {
        for (const Placed& placed : Place(preset, dark, t)) {
          EXPECT_GE(Contrast(placed.color, ink), 7.0)
              << preset.key << (dark ? " dark" : " light") << " t=" << t;
        }
      }
    }
  }
}

TEST(GradientPresetsTest, StillIsTheRestingPlace) {
  const Preset& preset = Presets()[0];
  const auto placed = Place(preset, /*dark=*/true, 0);
  for (size_t i = 0; i < kFields; ++i) {
    EXPECT_FLOAT_EQ(placed[i].x, preset.fields[i].x);
    EXPECT_FLOAT_EQ(placed[i].y, preset.fields[i].y);
    EXPECT_EQ(placed[i].color, preset.dark.colors[i]);
  }
}

// The drift is subtle: nothing travels more than about a third of the window
// from where it rests, and it moves smoothly (no jump between frames).
TEST(GradientPresetsTest, DriftIsSmallAndSmooth) {
  for (const Preset& preset : Presets()) {
    auto previous = Place(preset, true, 0);
    for (double t = 0.1; t < 400; t += 0.1) {
      const auto now = Place(preset, true, t);
      for (size_t i = 0; i < kFields; ++i) {
        EXPECT_LE(std::abs(now[i].x - preset.fields[i].x), 0.3f);
        EXPECT_LE(std::abs(now[i].y - preset.fields[i].y), 0.3f);
        EXPECT_LE(std::abs(now[i].x - previous[i].x), 0.002f);
        EXPECT_LE(std::abs(now[i].y - previous[i].y), 0.002f);
      }
      previous = now;
    }
  }
}

}  // namespace
}  // namespace zephyrus::gradient
