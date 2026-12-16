// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_FRAME_ZEPHYRUS_CARD_BEVEL_VIEW_H_
#define CHROME_BROWSER_UI_VIEWS_FRAME_ZEPHYRUS_CARD_BEVEL_VIEW_H_

#include <vector>

#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/gfx/geometry/rect.h"
#include "ui/views/view.h"

namespace zephyrus {

// The page card as a physical sheet: it stands on the window, so it casts a
// short soft shadow below it and has a crisp rim; and its edge is a bevel, a
// fine line of light along the top (light from above) and a faint glass edge
// all round, drawn over the page's outermost pixel.
//
// One view over the whole window, in its own layer, ABOVE the page and below
// the sidebar and title bar, never a target for events. It paints only along
// the cards' edges -- everywhere else is clear, and the compositor drops
// clear tiles, so the page under it costs nothing more to scroll.
class ZephyrusCardBevelView : public views::View {
  METADATA_HEADER(ZephyrusCardBevelView, views::View)

 public:
  struct Card {
    gfx::Rect rect;
    float radius = 0;
    bool operator==(const Card&) const = default;
  };

  ZephyrusCardBevelView();
  ZephyrusCardBevelView(const ZephyrusCardBevelView&) = delete;
  ZephyrusCardBevelView& operator=(const ZephyrusCardBevelView&) = delete;
  ~ZephyrusCardBevelView() override;

  // Where the cards are, in this view's coordinates. None (full screen, or a
  // card with square corners that meets the window edge) paints nothing.
  void SetCards(std::vector<Card> cards);

 private:
  // views::View:
  void OnPaint(gfx::Canvas* canvas) override;
  void OnThemeChanged() override;

  std::vector<Card> cards_;
};

}  // namespace zephyrus

#endif  // CHROME_BROWSER_UI_VIEWS_FRAME_ZEPHYRUS_CARD_BEVEL_VIEW_H_
