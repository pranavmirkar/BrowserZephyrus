// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_FRAME_ZEPHYRUS_ARC_IMPORT_H_
#define CHROME_BROWSER_UI_VIEWS_FRAME_ZEPHYRUS_ARC_IMPORT_H_

#include <cstddef>

class Browser;

namespace zephyrus::arc {
struct Sidebar;
}  // namespace zephyrus::arc

namespace zephyrus {

// "Bring Arc over", from the three-dots menu.
//
// Finds Arc's sidebar file on this PC (or asks for a saved copy when there is
// none), says what it found, and on a yes makes:
//   each Arc space        -> a workspace (an existing one of the same name is
//                            filled instead, so a second run adds no copies),
//   its pinned tabs       -> tabs in that workspace,
//   its folders           -> sets in that workspace,
//   Arc's favourites      -> pinned tabs,
// every tab unloaded until it is opened. Spaces in Arc's default profile share
// sign-ins, as they did in Arc; spaces in another Arc profile get their own.
// Arc's Today tabs are left behind: Arc itself throws them away daily.
void StartArcImport(Browser* browser);

struct ArcImportResult {
  size_t workspaces_made = 0;
  size_t workspaces_filled = 0;
  size_t tabs = 0;
  size_t sets = 0;
  size_t pinned = 0;
  // Already open in the workspace it was going to: not added twice.
  size_t skipped = 0;
};

// The making half, on its own for tests. `browser` must have a workspace
// manager (a normal window).
ArcImportResult ApplyArcSidebar(Browser* browser,
                                const zephyrus::arc::Sidebar& sidebar);

}  // namespace zephyrus

#endif  // CHROME_BROWSER_UI_VIEWS_FRAME_ZEPHYRUS_ARC_IMPORT_H_
