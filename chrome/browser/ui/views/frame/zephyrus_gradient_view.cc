// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/ui/views/frame/zephyrus_gradient_view.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "base/command_line.h"
#include "base/functional/bind.h"
#include "cc/paint/paint_flags.h"
#include "cc/paint/paint_image.h"
#include "cc/paint/paint_shader.h"
#include "chrome/browser/ui/color/chrome_color_id.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/zephyrus/buildflags/dev_switches.h"
#include "chrome/browser/zephyrus/gradient/gradient_presets.h"
#include "third_party/skia/include/core/SkCanvas.h"
#include "third_party/skia/include/core/SkBlurTypes.h"
#include "third_party/skia/include/core/SkMaskFilter.h"
#include "third_party/skia/include/core/SkPaint.h"
#include "third_party/skia/include/core/SkRRect.h"
#include "third_party/skia/include/effects/SkGradient.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/color/color_provider.h"
#include "ui/gfx/canvas.h"
#include "ui/gfx/color_utils.h"
#include "ui/gfx/geometry/rect_f.h"
#include "ui/gfx/image/image_skia.h"
#include "ui/views/widget/widget.h"

namespace zephyrus {

namespace {

// The colour bitmap is this many times smaller than the window.
constexpr int kFieldScale = 6;
constexpr int kGrainTile = 192;
// 8 frames a second. The fields move at most ~25 px a second over soft
// colour, so a frame changes a few pixels of a smooth gradient: 15 fps measured
// 15% of a core (browser + GPU) for no visible gain over this.
constexpr base::TimeDelta kFrame = base::Milliseconds(125);

// A radial field that fades out on a smooth curve rather than a straight
// line: a straight fade reads as a disc with a soft edge, this reads as light.
sk_sp<SkShader> FieldShader(SkPoint centre, float radius, SkColor color) {
  const SkColor4f c = SkColor4f::FromColor(color);
  const SkColor4f colors[] = {
      {c.fR, c.fG, c.fB, 1.00f}, {c.fR, c.fG, c.fB, 0.80f},
      {c.fR, c.fG, c.fB, 0.48f}, {c.fR, c.fG, c.fB, 0.18f},
      {c.fR, c.fG, c.fB, 0.00f}};
  const float stops[] = {0.0f, 0.22f, 0.48f, 0.76f, 1.0f};
  const SkGradient grad(
      SkGradient::Colors(SkSpan<const SkColor4f>(colors), SkSpan<const float>(stops),
                         SkTileMode::kClamp),
      SkGradient::Interpolation{SkGradient::Interpolation::InPremul::kYes,
                                SkGradient::Interpolation::ColorSpace::kOKLab});
  return SkShaders::RadialGradient(centre, std::max(radius, 1.0f), grad);
}

// Film grain: each texel light or dark, mostly faint, a few stronger, from a
// fixed seed so every window and every launch has the same grain.
SkBitmap MakeGrain() {
  SkBitmap bitmap;
  bitmap.allocN32Pixels(kGrainTile, kGrainTile);
  uint32_t state = 0x9E3779B9u;
  auto next = [&state] {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
  };
  for (int y = 0; y < kGrainTile; ++y) {
    for (int x = 0; x < kGrainTile; ++x) {
      // A bell curve rather than flat noise: the sum of three draws, centred.
      // Most grains are close to nothing and a few are visible, which is what
      // reads as film rather than as a dithered screen.
      const float g = (static_cast<float>(next() & 0xFFFF) +
                       static_cast<float>(next() & 0xFFFF) +
                       static_cast<float>(next() & 0xFFFF)) /
                          (3.0f * 0xFFFF) -
                      0.5f;
      const U8CPU alpha =
          static_cast<U8CPU>(std::min(1.0f, std::abs(g) * 2.0f) * 255);
      const bool light = g > 0;
      *bitmap.getAddr32(x, y) = SkPreMultiplyARGB(
          alpha, light ? 255 : 0, light ? 255 : 0, light ? 255 : 0);
    }
  }
  bitmap.setImmutable();
  return bitmap;
}

}  // namespace

ZephyrusGradientView::ZephyrusGradientView(BrowserView* browser_view)
    : browser_view_(browser_view), grain_(MakeGrain()) {
  // Below everything and never a target: it is the ground.
  SetCanProcessEventsWithinSubtree(false);
  SetVisible(false);
}

ZephyrusGradientView::~ZephyrusGradientView() = default;

void ZephyrusGradientView::SetPreset(int value) {
  const gradient::Preset* preset = gradient::PresetForPref(value);
  if (preset == preset_) {
    return;
  }
  preset_ = preset;
  SetVisible(preset_ != nullptr);
  field_stale_ = true;
  UpdateTimer();
  SchedulePaint();
}

void ZephyrusGradientView::SetMotion(bool motion) {
  if (motion == motion_) {
    return;
  }
  motion_ = motion;
  if (!motion_) {
    // Back to rest: the still gradient is the preset as designed.
    seconds_ = 0;
    field_stale_ = true;
    SchedulePaint();
  }
  UpdateTimer();
}

void ZephyrusGradientView::SetCards(std::vector<Card> cards) {
  if (cards == cards_) {
    return;
  }
  cards_ = std::move(cards);
  field_stale_ = true;
  SchedulePaint();
}

void ZephyrusGradientView::OnThemeChanged() {
  views::View::OnThemeChanged();
  field_stale_ = true;
  SchedulePaint();
}

void ZephyrusGradientView::OnBoundsChanged(const gfx::Rect& previous_bounds) {
  field_stale_ = true;
}

bool ZephyrusGradientView::IsDarkChrome() const {
  const ui::ColorProvider* provider = GetColorProvider();
  return !provider || color_utils::IsDark(provider->GetColor(kColorToolbar));
}

void ZephyrusGradientView::UpdateTimer() {
  if (motion_ && preset_) {
    if (!frame_timer_.IsRunning()) {
      last_frame_ = base::TimeTicks::Now();
      frame_timer_.Start(FROM_HERE, kFrame,
                         base::BindRepeating(&ZephyrusGradientView::OnFrame,
                                             base::Unretained(this)));
    }
  } else {
    frame_timer_.Stop();
  }
}

void ZephyrusGradientView::OnFrame() {
  const base::TimeTicks now = base::TimeTicks::Now();
  const base::TimeDelta elapsed = now - last_frame_;
  last_frame_ = now;
  views::Widget* widget = GetWidget();
  // Only for a window in use: not minimised, hidden or behind another app.
  // Dev builds only: let an off-screen test window drift, to measure it.
  static const bool kAlways =
      DevSwitchesEnabled() && base::CommandLine::ForCurrentProcess()->HasSwitch(
                                  "zephyrus-test-gradient-always");
  if (!widget || !widget->IsVisible() || widget->IsMinimized() ||
      (!widget->IsActive() && !kAlways) || !IsShowing()) {
    return;
  }
  // A long gap (the machine slept) is not a reason to jump.
  seconds_ += std::min(elapsed, base::Milliseconds(200)).InSecondsF();
  field_stale_ = true;
  SchedulePaint();
}

void ZephyrusGradientView::RenderField() {
  const gfx::Size size = this->size();
  const int w = std::max(1, size.width() / kFieldScale);
  const int h = std::max(1, size.height() / kFieldScale);
  if (field_.width() != w || field_.height() != h) {
    field_.allocN32Pixels(w, h, /*isOpaque=*/true);
  }
  const bool dark = IsDarkChrome();
  const gradient::Variant& variant = dark ? preset_->dark : preset_->light;
  SkCanvas canvas(field_);
  canvas.drawColor(variant.base);

  const float diagonal = std::hypot(static_cast<float>(w), static_cast<float>(h));
  for (const gradient::Placed& field : gradient::Place(*preset_, dark, seconds_)) {
    SkPaint paint;
    paint.setAntiAlias(true);
    paint.setShader(FieldShader({field.x * w, field.y * h},
                                field.radius * diagonal, field.color));
    canvas.drawPaint(paint);
  }

  // A soft shade toward the edges, as a lens has: it gathers the eye to the
  // page in the middle.
  {
    const SkColor4f colors[] = {{0, 0, 0, 0},
                                {0, 0, 0, 0},
                                {0, 0, 0, variant.vignette * 0.42f}};
    const float stops[] = {0.0f, 0.55f, 1.0f};
    const SkGradient grad(
        SkGradient::Colors(SkSpan<const SkColor4f>(colors),
                           SkSpan<const float>(stops), SkTileMode::kClamp),
        SkGradient::Interpolation{});
    SkPaint paint;
    paint.setShader(SkShaders::RadialGradient({w * 0.5f, h * 0.46f},
                                              diagonal * 0.62f, grad));
    canvas.drawPaint(paint);
  }

  // Each page sits on the colour, in a shadow of its own.
  for (const Card& card : cards_) {
    const float s = 1.0f / kFieldScale;
    SkRRect rrect = SkRRect::MakeRectXY(
        SkRect::MakeXYWH(card.rect.x() * s, (card.rect.y() + 4) * s,
                         card.rect.width() * s, card.rect.height() * s),
        card.radius * s, card.radius * s);
    SkPaint paint;
    paint.setAntiAlias(true);
    paint.setColor(SkColorSetA(SK_ColorBLACK, dark ? 0x70 : 0x2A));
    paint.setMaskFilter(SkMaskFilter::MakeBlur(kNormal_SkBlurStyle, 16 * s));
    canvas.drawRRect(rrect, paint);
  }
  field_.notifyPixelsChanged();
  field_stale_ = false;
}

void ZephyrusGradientView::OnPaint(gfx::Canvas* canvas) {
  if (!preset_ || size().IsEmpty()) {
    return;
  }
  if (field_stale_ || field_.drawsNothing()) {
    RenderField();
  }
  const gfx::RectF bounds(GetLocalBounds());

  // The colour, stretched smoothly to the window.
  canvas->sk_canvas()->drawImageRect(
      cc::PaintImage::CreateFromBitmap(field_),
      SkRect::MakeWH(field_.width(), field_.height()),
      SkRect::MakeWH(bounds.width(), bounds.height()),
      SkSamplingOptions(SkFilterMode::kLinear), nullptr,
      SkCanvas::kStrict_SrcRectConstraint);

  // The grain, one texel to a device pixel whatever the display scale.
  const bool dark = IsDarkChrome();
  const gradient::Variant& variant = dark ? preset_->dark : preset_->light;
  const float scale = canvas->image_scale();
  const SkMatrix local = SkMatrix::Scale(1.0f / scale, 1.0f / scale);
  cc::PaintFlags flags;
  flags.setShader(cc::PaintShader::MakeImage(
      cc::PaintImage::CreateFromBitmap(grain_), SkTileMode::kRepeat,
      SkTileMode::kRepeat, &local));
  flags.setAlphaf(variant.grain * (dark ? 0.16f : 0.13f));
  canvas->DrawRect(bounds, flags);
}

BEGIN_METADATA(ZephyrusGradientView)
END_METADATA

}  // namespace zephyrus
