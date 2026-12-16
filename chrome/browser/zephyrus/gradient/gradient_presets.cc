// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/zephyrus/gradient/gradient_presets.h"

#include <cmath>
#include <numbers>

#include "ui/gfx/color_utils.h"

namespace zephyrus::gradient {

namespace {

// Each preset was tuned on the real window: the dark versions sit under light
// text (every colour at or below ~0.067 luminance, 7:1 against #e3e3e3), the
// light versions under dark text (at or above ~0.40, 7:1 against #1f1f1f).
// gradient_presets_unittest.cc holds them to that.
constexpr Preset kPresets[] = {
    {"dusk",
     u"Dusk",
     {0xFF0B0910, {0xFF6E2546, 0xFF4B2A7C, 0xFF6A3417, 0xFF22306F}, 0.55f, 0.6f},
     {0xFFF7F0EC, {0xFFF6D3C3, 0xFFEFCADD, 0xFFDCCFF1, 0xFFF7E1C2}, 0.45f, 0.25f},
     {{{0.08f, 0.05f, 0.55f},
       {0.92f, 0.12f, 0.50f},
       {0.18f, 0.98f, 0.60f},
       {0.88f, 0.92f, 0.55f}}}},
    {"lagoon",
     u"Lagoon",
     {0xFF050E13, {0xFF0E4E5C, 0xFF17396F, 0xFF0A524D, 0xFF1F2E66}, 0.55f, 0.6f},
     {0xFFEEF6F6, {0xFFC6EAE5, 0xFFCADCF3, 0xFFD6F0E9, 0xFFC1E2ED}, 0.45f, 0.25f},
     {{{0.90f, 0.06f, 0.55f},
       {0.10f, 0.20f, 0.50f},
       {0.70f, 0.95f, 0.60f},
       {0.15f, 0.90f, 0.50f}}}},
    {"ember",
     u"Ember",
     {0xFF0E0708, {0xFF7A1E26, 0xFF6E3412, 0xFF581545, 0xFF3E1712}, 0.55f, 0.6f},
     {0xFFF9EFEE, {0xFFF5CFCF, 0xFFF7DCC5, 0xFFEFD1E1, 0xFFF3E3D8}, 0.45f, 0.25f},
     {{{0.15f, 0.00f, 0.55f},
       {0.85f, 0.08f, 0.45f},
       {0.55f, 1.00f, 0.60f},
       {0.05f, 0.75f, 0.45f}}}},
    {"nebula",
     u"Nebula",
     {0xFF07061A, {0xFF3B2690, 0xFF681E6C, 0xFF0C4870, 0xFF26196A}, 0.6f, 0.65f},
     {0xFFF1F0FA, {0xFFD7D3F6, 0xFFEFD1EB, 0xFFCDE5F5, 0xFFE3DCF8}, 0.45f, 0.25f},
     {{{0.05f, 0.10f, 0.55f},
       {0.95f, 0.05f, 0.50f},
       {0.85f, 0.95f, 0.60f},
       {0.25f, 0.85f, 0.50f}}}},
    {"fern",
     u"Fern",
     {0xFF070C09, {0xFF25503A, 0xFF3F4B1C, 0xFF1A4848, 0xFF35402A}, 0.55f, 0.55f},
     {0xFFF1F5EF, {0xFFD3E8D1, 0xFFE3EBC8, 0xFFCDE5DC, 0xFFE6EFD9}, 0.45f, 0.25f},
     {{{0.12f, 0.08f, 0.55f},
       {0.88f, 0.20f, 0.50f},
       {0.35f, 0.98f, 0.60f},
       {0.95f, 0.88f, 0.50f}}}},
    {"graphite",
     u"Graphite",
     {0xFF09090B, {0xFF3A3C43, 0xFF202227, 0xFF46484F, 0xFF1B1D22}, 0.7f, 0.7f},
     {0xFFF3F3F4, {0xFFE0E1E5, 0xFFFAFAFB, 0xFFD7D8DC, 0xFFEBEBED}, 0.55f, 0.3f},
     {{{0.20f, 0.00f, 0.60f},
       {0.85f, 0.15f, 0.45f},
       {0.10f, 0.95f, 0.50f},
       {0.80f, 0.95f, 0.55f}}}},
};

// Each field's loop: periods (seconds) for x and y, and a phase. Chosen so no
// two share a period and their ratios are irrational-looking: the sum of the
// four never lines up into a visible repeat.
struct Path {
  double px, py, phase;
};
constexpr std::array<Path, kFields> kPaths = {
    {{61, 47, 0.0}, {73, 53, 1.7}, {83, 59, 3.1}, {67, 79, 4.6}}};

// How far a field strays, as a fraction of the window.
constexpr float kDrift = 0.14f;
// How far a colour leans toward its neighbour at the most.
constexpr float kLean = 0.45f;
constexpr double kColorPeriod = 97;

}  // namespace

base::span<const Preset> Presets() {
  return kPresets;
}

const Preset* PresetForPref(int value) {
  if (value < 1 || static_cast<size_t>(value) > std::size(kPresets)) {
    return nullptr;
  }
  return &Presets()[static_cast<size_t>(value - 1)];
}

std::array<Placed, kFields> Place(const Preset& preset,
                                  bool dark,
                                  double seconds) {
  const Variant& variant = dark ? preset.dark : preset.light;
  std::array<Placed, kFields> out;
  constexpr double kTau = 2 * std::numbers::pi;
  for (size_t i = 0; i < kFields; ++i) {
    const Field& field = preset.fields[i];
    const auto& path = kPaths[i];
    // sin() of zero phase-shifted so seconds == 0 is the resting place.
    const double dx = std::sin(kTau * seconds / path.px + path.phase) -
                      std::sin(path.phase);
    const double dy = std::cos(kTau * seconds / path.py + path.phase) -
                      std::cos(path.phase);
    // Zero at rest; each field on its own period so the colours trade places
    // out of step.
    const double lean =
        kLean * 0.5 *
        (1 - std::cos(kTau * seconds / (kColorPeriod + 11.0 * i)));
    out[i] = {
        field.x + static_cast<float>(kDrift * dx),
        field.y + static_cast<float>(kDrift * dy),
        field.radius,
        color_utils::AlphaBlend(variant.colors[(i + 1) % kFields],
                                variant.colors[i],
                                static_cast<float>(lean)),
    };
  }
  return out;
}

double Luminance(SkColor color) {
  return color_utils::GetRelativeLuminance(color);
}

}  // namespace zephyrus::gradient
