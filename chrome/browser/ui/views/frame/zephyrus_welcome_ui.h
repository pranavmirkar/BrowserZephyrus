// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license.

#ifndef CHROME_BROWSER_UI_VIEWS_FRAME_ZEPHYRUS_WELCOME_UI_H_
#define CHROME_BROWSER_UI_VIEWS_FRAME_ZEPHYRUS_WELCOME_UI_H_

#include "content/public/browser/web_ui_controller.h"
#include "content/public/browser/webui_config.h"

class BrowserWindowInterface;

namespace zephyrus {

// chrome://welcome: the first-run setup as ordinary pages in a tab, so the
// browser around it stays in view. It replaces the full-window native
// onboarding. Everything a step changes is a setting the rest of the browser
// already has; the page only asks the browser to change it, through the
// handler in the .cc, which accepts a fixed list of values and nothing else.
// Secrets never pass through it: an API key or a voice recording is taken by
// the existing native dialogs, which the page can only ask to open.
class ZephyrusWelcomeUI;

class ZephyrusWelcomeUIConfig
    : public content::DefaultWebUIConfig<ZephyrusWelcomeUI> {
 public:
  ZephyrusWelcomeUIConfig();

  // Setup belongs to the person's own profile: not in private or guest
  // windows, whose settings are thrown away.
  bool IsWebUIEnabled(content::BrowserContext* browser_context) override;
};

class ZephyrusWelcomeUI : public content::WebUIController {
 public:
  explicit ZephyrusWelcomeUI(content::WebUI* web_ui);
  ZephyrusWelcomeUI(const ZephyrusWelcomeUI&) = delete;
  ZephyrusWelcomeUI& operator=(const ZephyrusWelcomeUI&) = delete;
  ~ZephyrusWelcomeUI() override;

  WEB_UI_CONTROLLER_TYPE_DECL();
};

// Opens chrome://welcome in `browser`: reuses an open one, otherwise takes over
// a blank new-tab page, otherwise opens a new tab. Used by first run and by the
// "Welcome tour" item in the app menu.
void OpenWelcomePage(BrowserWindowInterface* browser);

}  // namespace zephyrus

#endif  // CHROME_BROWSER_UI_VIEWS_FRAME_ZEPHYRUS_WELCOME_UI_H_
