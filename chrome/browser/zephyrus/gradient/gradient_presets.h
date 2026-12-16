// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_ZEPHYRUS_GRADIENT_GRADIENT_PRESETS_H_
#define CHROME_BROWSER_ZEPHYRUS_GRADIENT_GRADIENT_PRESETS_H_

#include <array>
#include <cstddef>

#include "base/containers/span.h"
#include "third_party/skia/include/core/SkColor.h"

// The cinematic gradients: the window's ground, behind the title bar, the
// sidebar and the margin round the page. Six curated presets, each a base and
// four soft colour fields, with a light and a dark version so the chrome's
// own text and icons keep their contrast on top of it.
//
// No views here: what to paint at a moment in time. The painter is
// chrome/browser/ui/views/frame/zephyrus_gradient_view.*.
namespace zephyrus::gradient {

// Pref: 0 is off, 1..kPresetCount a preset.
inline constexpr char kPresetPref[] = "zephyrus.appearance.gradient";
// Pref: the experimental drift.
inline constexpr char kMotionPref[] = "zephyrus.appearance.gradient_motion";

inline constexpr size_t kFields = 4;

struct Field {
  // Where the field rests, as fractions of the window.
  float x;
  float y;
  // Radius, as a fraction of the window's diagonal.
  float radius;
};

struct Variant {
  SkColor base;
  std::array<SkColor, kFields> colors;
  // How strong the grain and the edge shade are, 0..1.
  float grain;
  float vignette;
};

struct Preset {
  // Stable, persisted only through the pref's number.
  const char* key;
  const char16_t* name;
  Variant dark;
  Variant light;
  std::array<Field, kFields> fields;
};

base::span<const Preset> Presets();

// The preset for a pref value, or null for off / out of range.
const Preset* PresetForPref(int value);

// One field as it is painted at a moment.
struct Placed {
  float x;  // fraction of width
  float y;  // fraction of height
  float radius;  // fraction of diagonal
  SkColor color;
};

// The fields of `preset` at `seconds` into the drift. Still (`seconds` 0)
// they are exactly where the preset puts them. In motion each wanders a slow
// loop of its own (periods of about a minute, none the same, so the pattern
// never visibly repeats) and its colour leans a little toward its
// neighbour's and back: the colours move around without ever leaving the
// preset.
std::array<Placed, kFields> Place(const Preset& preset,
                                  bool dark,
                                  double seconds);

// WCAG relative luminance, for the tests and for anyone checking contrast.
double Luminance(SkColor color);

}  // namespace zephyrus::gradient

#endif  // CHROME_BROWSER_ZEPHYRUS_GRADIENT_GRADIENT_PRESETS_H_
