// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_FRAME_ZEPHYRUS_MY_DETAILS_UI_H_
#define CHROME_BROWSER_UI_VIEWS_FRAME_ZEPHYRUS_MY_DETAILS_UI_H_

#include "content/public/browser/web_ui_controller.h"
#include "content/public/browser/webui_config.h"

class BrowserWindowInterface;

namespace zephyrus {

class ZephyrusMyDetailsUI;

// chrome://my-details: the person's saved form details (see
// chrome/browser/zephyrus/agent/my_details.h).
class ZephyrusMyDetailsUIConfig
    : public content::DefaultWebUIConfig<ZephyrusMyDetailsUI> {
 public:
  ZephyrusMyDetailsUIConfig();

  // Only the person's own profile: a private or guest window keeps nothing.
  bool IsWebUIEnabled(content::BrowserContext* browser_context) override;
};

class ZephyrusMyDetailsUI : public content::WebUIController {
 public:
  explicit ZephyrusMyDetailsUI(content::WebUI* web_ui);
  ZephyrusMyDetailsUI(const ZephyrusMyDetailsUI&) = delete;
  ZephyrusMyDetailsUI& operator=(const ZephyrusMyDetailsUI&) = delete;
  ~ZephyrusMyDetailsUI() override;

  WEB_UI_CONTROLLER_TYPE_DECL();
};

void OpenMyDetailsPage(BrowserWindowInterface* browser);

}  // namespace zephyrus

#endif  // CHROME_BROWSER_UI_VIEWS_FRAME_ZEPHYRUS_MY_DETAILS_UI_H_
