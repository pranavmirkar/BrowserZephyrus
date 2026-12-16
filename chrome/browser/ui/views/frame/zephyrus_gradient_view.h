// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_FRAME_ZEPHYRUS_GRADIENT_VIEW_H_
#define CHROME_BROWSER_UI_VIEWS_FRAME_ZEPHYRUS_GRADIENT_VIEW_H_

#include <vector>

#include "base/memory/raw_ptr.h"
#include "base/time/time.h"
#include "base/timer/timer.h"
#include "third_party/skia/include/core/SkBitmap.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/gfx/geometry/rect.h"
#include "ui/views/view.h"

class BrowserView;

namespace zephyrus::gradient {
struct Preset;
}  // namespace zephyrus::gradient

namespace zephyrus {

// The cinematic gradient: the window's ground, behind the title bar, the
// sidebar and the margin round the page (the surfaces BrowserView lets it
// stand in for leave their own fill off while it shows).
//
// What it paints, bottom to top:
//   the preset's four soft colour fields over its base, blended in OKLab;
//   a soft shade toward the edges;
//   a shadow under each page card, so the page sits ON the colour;
//   film grain, one grain to a device pixel, fixed in place.
// The first three are drawn into a small bitmap (a sixth of the window) and
// stretched: they are soft by nature, so this costs nothing visible and makes
// a frame of the drift cheap. The grain is drawn at full resolution, on top,
// and is also what keeps the stretched colours from banding.
//
// The drift (experimental, off by default) moves the fields and leans their
// colours at 8 frames a second, only while the window is active and on
// screen: a frozen gradient behind a window you are not using costs nothing.
class ZephyrusGradientView : public views::View {
  METADATA_HEADER(ZephyrusGradientView, views::View)

 public:
  // A page card, in this view's coordinates.
  struct Card {
    gfx::Rect rect;
    float radius = 0;
    bool operator==(const Card&) const = default;
  };

  explicit ZephyrusGradientView(BrowserView* browser_view);
  ZephyrusGradientView(const ZephyrusGradientView&) = delete;
  ZephyrusGradientView& operator=(const ZephyrusGradientView&) = delete;
  ~ZephyrusGradientView() override;

  // The pref's value: 0 off, 1..6 a preset.
  void SetPreset(int value);
  void SetMotion(bool motion);

  // Whether the gradient is the ground right now, so the surfaces above it
  // must not paint their own fill.
  bool IsShowing() const { return preset_ != nullptr && GetVisible(); }

  void SetCards(std::vector<Card> cards);

 private:
  // views::View:
  void OnPaint(gfx::Canvas* canvas) override;
  void OnThemeChanged() override;
  void OnBoundsChanged(const gfx::Rect& previous_bounds) override;

  bool IsDarkChrome() const;
  // Redraws the small colour bitmap for the current size, scheme, cards and
  // moment.
  void RenderField();
  void UpdateTimer();
  void OnFrame();

  const raw_ptr<BrowserView> browser_view_;
  raw_ptr<const gradient::Preset> preset_ = nullptr;
  bool motion_ = false;
  std::vector<Card> cards_;

  SkBitmap field_;
  bool field_stale_ = true;
  SkBitmap grain_;

  base::RepeatingTimer frame_timer_;
  base::TimeTicks last_frame_;
  // Seconds of drift so far, counted only while the window is in use, so a
  // window coming back to the front carries on from where it stopped.
  double seconds_ = 0;
};

}  // namespace zephyrus

#endif  // CHROME_BROWSER_UI_VIEWS_FRAME_ZEPHYRUS_GRADIENT_VIEW_H_
