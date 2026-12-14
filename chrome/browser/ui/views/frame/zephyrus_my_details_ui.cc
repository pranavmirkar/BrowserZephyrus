// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/ui/views/frame/zephyrus_my_details_ui.h"

#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "base/functional/bind.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/values.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/browser_tabstrip.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/browser/zephyrus/agent/my_details.h"
#include "chrome/common/webui_url_constants.h"
#include "chrome/grit/browser_resources.h"
#include "components/os_crypt/async/browser/os_crypt_async.h"
#include "components/os_crypt/async/common/encryptor.h"
#include "components/prefs/pref_service.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/web_ui.h"
#include "content/public/browser/web_ui_data_source.h"
#include "content/public/browser/web_ui_message_handler.h"
#include "content/public/common/url_constants.h"
#include "url/gurl.h"

namespace zephyrus {

namespace {

using agent::DetailField;
using agent::DetailFields;
using agent::MyDetails;

class MyDetailsHandler : public content::WebUIMessageHandler {
 public:
  explicit MyDetailsHandler(Profile* profile) : profile_(profile) {}
  MyDetailsHandler(const MyDetailsHandler&) = delete;
  MyDetailsHandler& operator=(const MyDetailsHandler&) = delete;
  ~MyDetailsHandler() override = default;

  void RegisterMessages() override {
    web_ui()->RegisterMessageCallback(
        "detailsLoad", base::BindRepeating(&MyDetailsHandler::HandleLoad,
                                           base::Unretained(this)));
    web_ui()->RegisterMessageCallback(
        "detailsSave", base::BindRepeating(&MyDetailsHandler::HandleSave,
                                           base::Unretained(this)));
  }

  void OnJavascriptDisallowed() override {
    weak_factory_.InvalidateWeakPtrs();
  }

 private:
  void WithEncryptor(
      base::OnceCallback<void(scoped_refptr<os_crypt_async::Encryptor>)> then) {
    if (!g_browser_process || !g_browser_process->os_crypt_async()) {
      std::move(then).Run(nullptr);
      return;
    }
    g_browser_process->os_crypt_async()->GetInstance(std::move(then));
  }

  void HandleLoad(const base::ListValue& args) {
    AllowJavascript();
    WithEncryptor(base::BindOnce(&MyDetailsHandler::OnLoadEncryptor,
                                 weak_factory_.GetWeakPtr()));
  }

  void OnLoadEncryptor(scoped_refptr<os_crypt_async::Encryptor> encryptor) {
    std::optional<MyDetails> details;
    if (encryptor) {
      details = agent::LoadMyDetails(*profile_->GetPrefs(), *encryptor);
    }
    base::ListValue fields;
    for (const DetailField& field : DetailFields()) {
      base::DictValue entry;
      entry.Set("key", field.key);
      entry.Set("label", field.label);
      entry.Set("hidden", field.hidden);
      std::string value;
      if (details) {
        auto it = details->find(field.key);
        if (it != details->end()) {
          value = it->second;
        }
      }
      entry.Set("value", value);
      fields.Append(std::move(entry));
    }
    base::DictValue payload;
    payload.Set("ok", details.has_value());
    payload.Set("fields", std::move(fields));
    FireWebUIListener("details", payload);
  }

  void HandleSave(const base::ListValue& args) {
    AllowJavascript();
    // Only the known fields, only strings, and nothing outsized: this is a
    // page message, and the page is the one thing here not to trust blindly.
    if (args.size() != 1 || !args[0].is_dict()) {
      return;
    }
    MyDetails details;
    for (const auto [key, value] : args[0].GetDict()) {
      if (agent::IsDetailKey(key) && value.is_string() &&
          value.GetString().size() <= 300) {
        details[key] = value.GetString();
      }
    }
    WithEncryptor(base::BindOnce(&MyDetailsHandler::OnSaveEncryptor,
                                 weak_factory_.GetWeakPtr(),
                                 std::move(details)));
  }

  void OnSaveEncryptor(MyDetails details,
                       scoped_refptr<os_crypt_async::Encryptor> encryptor) {
    const bool ok = encryptor && agent::SaveMyDetails(*profile_->GetPrefs(),
                                                      *encryptor, details);
    base::DictValue payload;
    payload.Set("ok", ok);
    FireWebUIListener("saved", payload);
  }

  raw_ptr<Profile> profile_;
  base::WeakPtrFactory<MyDetailsHandler> weak_factory_{this};
};

}  // namespace

ZephyrusMyDetailsUIConfig::ZephyrusMyDetailsUIConfig()
    : DefaultWebUIConfig(content::kChromeUIScheme,
                         chrome::kChromeUIZephyrusMyDetailsHost) {}

bool ZephyrusMyDetailsUIConfig::IsWebUIEnabled(
    content::BrowserContext* browser_context) {
  Profile* profile = Profile::FromBrowserContext(browser_context);
  return profile && !profile->IsOffTheRecord() && !profile->IsGuestSession();
}

ZephyrusMyDetailsUI::ZephyrusMyDetailsUI(content::WebUI* web_ui)
    : content::WebUIController(web_ui) {
  Profile* profile = Profile::FromWebUI(web_ui);
  content::WebUIDataSource* source = content::WebUIDataSource::CreateAndAdd(
      profile, chrome::kChromeUIZephyrusMyDetailsHost);
  source->AddResourcePath("my_details.css", IDR_ZEPHYRUS_MY_DETAILS_CSS);
  source->AddResourcePath("my_details.js", IDR_ZEPHYRUS_MY_DETAILS_JS);
  source->SetDefaultResource(IDR_ZEPHYRUS_MY_DETAILS_HTML);
  web_ui->AddMessageHandler(std::make_unique<MyDetailsHandler>(profile));
}

ZephyrusMyDetailsUI::~ZephyrusMyDetailsUI() = default;

WEB_UI_CONTROLLER_TYPE_IMPL(ZephyrusMyDetailsUI)

void OpenMyDetailsPage(BrowserWindowInterface* browser) {
  if (!browser) {
    return;
  }
  TabStripModel* tabs = browser->GetTabStripModel();
  for (int i = 0; i < tabs->count(); ++i) {
    content::WebContents* contents = tabs->GetWebContentsAt(i);
    if (contents &&
        contents->GetLastCommittedURL().SchemeIs(content::kChromeUIScheme) &&
        contents->GetLastCommittedURL().host() ==
            chrome::kChromeUIZephyrusMyDetailsHost) {
      tabs->ActivateTabAt(i);
      return;
    }
  }
  chrome::AddTabAt(browser, GURL(chrome::kChromeUIZephyrusMyDetailsURL),
                   /*index=*/-1, /*foreground=*/true);
}

}  // namespace zephyrus
