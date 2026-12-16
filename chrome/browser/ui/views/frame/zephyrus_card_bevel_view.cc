// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/ui/views/frame/zephyrus_card_bevel_view.h"

#include <utility>


#include "cc/paint/paint_filter.h"
#include "cc/paint/paint_flags.h"
#include "cc/paint/paint_shader.h"
#include "chrome/browser/ui/color/chrome_color_id.h"
#include "third_party/skia/include/core/SkClipOp.h"
#include "third_party/skia/include/core/SkRRect.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/color/color_provider.h"
#include "ui/compositor/layer.h"
#include "ui/gfx/canvas.h"
#include "ui/gfx/color_utils.h"
#include "ui/gfx/geometry/skia_conversions.h"

namespace zephyrus {

ZephyrusCardBevelView::ZephyrusCardBevelView() {
  SetPaintToLayer();
  layer()->SetFillsBoundsOpaquely(false);
  SetCanProcessEventsWithinSubtree(false);
}

ZephyrusCardBevelView::~ZephyrusCardBevelView() = default;

void ZephyrusCardBevelView::SetCards(std::vector<Card> cards) {
  if (cards == cards_) {
    return;
  }
  cards_ = std::move(cards);
  SchedulePaint();
}

void ZephyrusCardBevelView::OnThemeChanged() {
  views::View::OnThemeChanged();
  SchedulePaint();
}

void ZephyrusCardBevelView::OnPaint(gfx::Canvas* canvas) {
  const ui::ColorProvider* provider = GetColorProvider();
  if (!provider) {
    return;
  }
  const bool dark = color_utils::IsDark(provider->GetColor(kColorToolbar));
  cc::PaintCanvas* pc = canvas->sk_canvas();

  for (const Card& card : cards_) {
    if (card.rect.IsEmpty() || card.radius <= 0) {
      continue;
    }
    const SkRRect sheet = SkRRect::MakeRectXY(gfx::RectToSkRect(card.rect),
                                              card.radius, card.radius);

    // --- Outside: the sheet standing on the window.
    pc->save();
    pc->clipRRect(sheet, SkClipOp::kDifference, /*do_anti_alias=*/true);
    {
      // Contact shadow: short, soft, cast down -- light from above.
      cc::PaintFlags shadow;
      shadow.setAntiAlias(true);
      shadow.setColor(SkColorSetA(SK_ColorBLACK, dark ? 0xA6 : 0x47));
      shadow.setImageFilter(sk_make_sp<cc::BlurPaintFilter>(
          3.0f, 3.0f, SkTileMode::kDecal, nullptr));
      SkRRect below = sheet;
      below.offset(0, 2.0f);
      pc->drawRRect(below, shadow);
    }
    {
      // The rim: one crisp line round the sheet, so its edge is drawn as an
      // edge, not as the end of a shadow.
      cc::PaintFlags rim;
      rim.setAntiAlias(true);
      rim.setStyle(cc::PaintFlags::kStroke_Style);
      rim.setStrokeWidth(1.0f);
      rim.setColor(SkColorSetA(SK_ColorBLACK, dark ? 0x99 : 0x1F));
      SkRRect outer = sheet;
      outer.outset(0.5f, 0.5f);
      pc->drawRRect(outer, rim);
    }
    pc->restore();

    // --- Inside: the bevel, on the page's outermost pixel.
    pc->save();
    pc->clipRRect(sheet, SkClipOp::kIntersect, /*do_anti_alias=*/true);
    {
      // Thickness: a soft shade inside the lower edge and the lower sides,
      // where a sheet lit from above is in its own shadow. It is what makes
      // the page read as a slab on a white page, where the light line on top
      // cannot show.
      cc::PaintFlags shade;
      shade.setAntiAlias(true);
      shade.setStyle(cc::PaintFlags::kStroke_Style);
      shade.setStrokeWidth(6.0f);
      shade.setColor(SkColorSetA(SK_ColorBLACK, dark ? 0x40 : 0x1A));
      shade.setImageFilter(sk_make_sp<cc::BlurPaintFilter>(
          2.5f, 2.5f, SkTileMode::kDecal, nullptr));
      SkRRect raised = sheet;
      raised.offset(0, -3.5f);
      pc->drawRRect(raised, shade);
    }
    {
      // A faint glass edge all round.
      cc::PaintFlags edge;
      edge.setAntiAlias(true);
      edge.setStyle(cc::PaintFlags::kStroke_Style);
      edge.setStrokeWidth(1.0f);
      edge.setColor(SkColorSetA(SK_ColorWHITE, dark ? 0x1A : 0x66));
      SkRRect inner = sheet;
      inner.inset(0.5f, 0.5f);
      pc->drawRRect(inner, edge);
    }
    {
      // The line of light along the top edge, fading out down the sides: the
      // same rrect one pixel lower, stroked, shaded top to bottom so only its
      // upper part shows.
      const SkRect bounds = gfx::RectToSkRect(card.rect);
      const SkPoint ends[2] = {{0, bounds.top()},
                               {0, bounds.top() + card.radius * 1.5f}};
      const SkColor4f colors[2] = {
          SkColor4f::FromColor(SkColorSetA(SK_ColorWHITE, dark ? 0x59 : 0xE6)),
          SkColor4f::FromColor(SkColorSetA(SK_ColorWHITE, 0))};
      cc::PaintFlags light;
      light.setAntiAlias(true);
      light.setStyle(cc::PaintFlags::kStroke_Style);
      light.setStrokeWidth(1.0f);
      light.setShader(cc::PaintShader::MakeLinearGradient(
          ends, colors, nullptr, 2, SkTileMode::kClamp));
      SkRRect top = sheet;
      top.inset(0.5f, 0.5f);
      top.offset(0, 1.0f);
      pc->drawRRect(top, light);
    }
    pc->restore();
  }
}

BEGIN_METADATA(ZephyrusCardBevelView)
END_METADATA

}  // namespace zephyrus
