// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license.

#include "chrome/browser/ui/views/frame/zephyrus_welcome_ui.h"
#include "ui/views/controls/webview/webview.h"

#include <array>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "base/callback_list.h"
#include "base/functional/bind.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/stringprintf.h"
#include "base/strings/utf_string_conversions.h"
#include "base/task/sequenced_task_runner.h"
#include "base/task/thread_pool.h"
#include "base/values.h"
#include "chrome/browser/bookmarks/bookmark_model_factory.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/search_engines/template_url_service_factory.h"
#include "chrome/browser/shell_integration.h"
#include "chrome/browser/themes/theme_service.h"
#include "chrome/browser/themes/theme_service_factory.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/browser_tabstrip.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/frame/zephyrus_agent_settings.h"
#include "chrome/browser/ui/views/frame/zephyrus_my_details_ui.h"
#include "chrome/browser/ui/views/frame/zephyrus_search_engine_picker.h"
#include "chrome/browser/ui/views/frame/zephyrus_voice_setup.h"
#include "chrome/browser/ui/views/frame/zephyrus_workspace_manager.h"
#include "chrome/browser/ui/views/frame/zephyrus_workspace_setup.h"
#include "chrome/browser/ui/views/toolbar/toolbar_view.h"
#include "chrome/browser/zephyrus/agent/bundled_keys.h"
#include "chrome/browser/zephyrus/agent/chrome_bookmarks_reader.h"
#include "chrome/browser/zephyrus/agent/model_settings.h"
#include "chrome/browser/zephyrus/agent/onboarding_flow.h"
#include "chrome/common/webui_url_constants.h"
#include "chrome/grit/browser_resources.h"
#include "components/bookmarks/browser/bookmark_model.h"
#include "components/bookmarks/browser/bookmark_node.h"
#include "components/prefs/pref_change_registrar.h"
#include "components/prefs/pref_service.h"
#include "components/search_engines/template_url.h"
#include "components/search_engines/template_url_service.h"
#include "content/public/browser/navigation_controller.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/web_ui.h"
#include "content/public/browser/web_ui_data_source.h"
#include "content/public/browser/web_ui_message_handler.h"
#include "content/public/common/url_constants.h"
#include "third_party/skia/include/core/SkColor.h"
#include "ui/base/page_transition_types.h"
#include "url/gurl.h"
#include "url/url_constants.h"

namespace zephyrus {

namespace {

// The two blocking switches the adblock service watches live.
constexpr char kAdblockPref[] = "zephyrus.adblock.enabled";
constexpr char kPopupPref[] = "zephyrus.adblock.aggressive_popup";

using Scheme = ThemeService::BrowserColorScheme;

// The page names things with short words; these are the only words accepted.
std::optional<agent::MascotLook> LookFromWord(std::string_view word) {
  if (word == "zep") {
    return agent::MascotLook::kZep;
  }
  if (word == "lens") {
    return agent::MascotLook::kLensStatic;
  }
  if (word == "fluid") {
    return agent::MascotLook::kLensFluid;
  }
  return std::nullopt;
}

const char* WordForLook(agent::MascotLook look) {
  switch (look) {
    case agent::MascotLook::kZep:
      return "zep";
    case agent::MascotLook::kLensStatic:
      return "lens";
    case agent::MascotLook::kLensFluid:
      return "fluid";
  }
  return "zep";
}

std::optional<Scheme> SchemeFromWord(std::string_view word) {
  if (word == "system") {
    return Scheme::kSystem;
  }
  if (word == "light") {
    return Scheme::kLight;
  }
  if (word == "dark") {
    return Scheme::kDark;
  }
  return std::nullopt;
}

const char* WordForScheme(Scheme scheme) {
  switch (scheme) {
    case Scheme::kLight:
      return "light";
    case Scheme::kDark:
      return "dark";
    default:
      return "system";
  }
}

std::string Hex(SkColor color) {
  return base::StringPrintf("#%02x%02x%02x", SkColorGetR(color),
                            SkColorGetG(color), SkColorGetB(color));
}

// Adds what was read under `parent`, in order.
void AddImported(bookmarks::BookmarkModel* model,
                 const bookmarks::BookmarkNode* parent,
                 const agent::ImportedBookmark& item) {
  const size_t at = parent->children().size();
  if (item.is_folder) {
    const bookmarks::BookmarkNode* folder =
        model->AddFolder(parent, at, item.title);
    for (const agent::ImportedBookmark& child : item.children) {
      AddImported(model, folder, child);
    }
    return;
  }
  model->AddURL(parent, at, item.title, item.url);
}

class WelcomeHandler : public content::WebUIMessageHandler {
 public:
  explicit WelcomeHandler(Profile* profile) : profile_(profile) {}
  WelcomeHandler(const WelcomeHandler&) = delete;
  WelcomeHandler& operator=(const WelcomeHandler&) = delete;
  ~WelcomeHandler() override = default;

  void RegisterMessages() override {
    auto add = [this](const char* name,
                      void (WelcomeHandler::*method)(const base::ListValue&)) {
      web_ui()->RegisterMessageCallback(
          name, base::BindRepeating(method, base::Unretained(this)));
    };
    add("welcomeReady", &WelcomeHandler::HandleReady);
    add("welcomeRefresh", &WelcomeHandler::HandleRefresh);
    add("welcomeSet", &WelcomeHandler::HandleSet);
    add("welcomeOpen", &WelcomeHandler::HandleOpen);
    add("welcomeImport", &WelcomeHandler::HandleImport);
    add("welcomeMakeDefault", &WelcomeHandler::HandleMakeDefault);
    add("welcomeFinish", &WelcomeHandler::HandleFinish);
  }

  void OnJavascriptAllowed() override {
    // Settings can change behind the page (a dialog it opened, the corner
    // mascot's own menu, Settings in another tab); follow them.
    registrar_.Init(profile_->GetPrefs());
    for (const char* pref :
         {agent::kMascotPref, agent::kMascotSkinPref,
          agent::kMascotLensFillPref, agent::kUseProvidedKeysPref,
          agent::kCloudKeysPref, kAdblockPref, kPopupPref}) {
      registrar_.Add(pref, base::BindRepeating(&WelcomeHandler::PushState,
                                               base::Unretained(this)));
    }
    // A workspace made in the dialog this page opened (or anywhere else).
    if (BrowserView* view = GetBrowserView()) {
      if (ZephyrusWorkspaceManager* manager =
              view->zephyrus_workspace_manager()) {
        workspaces_changed_ = manager->RegisterChangedCallback(
            base::BindRepeating(&WelcomeHandler::OnWorkspacesChanged,
                                base::Unretained(this)));
      }
    }
  }

  void OnJavascriptDisallowed() override {
    registrar_.RemoveAll();
    workspaces_changed_ = {};
    weak_factory_.InvalidateWeakPtrs();
  }

 private:
  BrowserView* GetBrowserView() {
    content::WebContents* contents = web_ui()->GetWebContents();
    if (!contents) {
      return nullptr;
    }
    return BrowserView::GetBrowserViewForNativeWindow(
        contents->GetTopLevelNativeWindow());
  }

  // Where the native dialogs hang from: the top bar, which is where every
  // other Zephyrus popup comes from. With the bar hidden (compact mode) the
  // page itself.
  views::View* DialogAnchor(BrowserView* view) {
    if (view->toolbar() && view->toolbar()->IsDrawn()) {
      return view->toolbar();
    }
    return view->GetActiveContentsWebView();
  }

  base::DictValue BuildState() {
    PrefService* prefs = profile_->GetPrefs();
    base::DictValue state;
    state.Set("look", WordForLook(agent::ReadMascotLook(*prefs)));
    state.Set("showZep", prefs->GetBoolean(agent::kMascotPref));
    state.Set("scheme", WordForScheme(ThemeServiceFactory::GetForProfile(profile_)
                                          ->GetBrowserColorScheme()));

    const bool bundled = agent::HasBundledKey(agent::kBundledDefaultKind);
    const bool use_provided = prefs->GetBoolean(agent::kUseProvidedKeysPref);
    const bool own = agent::HasSavedKey(*prefs, "anthropic") ||
                     agent::HasSavedKey(*prefs, "openai") ||
                     agent::HasSavedKey(*prefs, "gemini");
    state.Set("bundled", bundled);
    state.Set("useProvided", use_provided);
    switch (agent::AgentAccessFor(bundled, use_provided, own)) {
      case agent::AgentAccess::kBuiltIn:
        state.Set("access", "builtin");
        break;
      case agent::AgentAccess::kOwnKey:
        state.Set("access", "own");
        break;
      case agent::AgentAccess::kNoKeyYet:
        state.Set("access", "none");
        break;
    }

    base::ListValue spaces;
    bool has_workspaces = false;
    if (BrowserView* view = GetBrowserView()) {
      if (ZephyrusWorkspaceManager* manager =
              view->zephyrus_workspace_manager()) {
        has_workspaces = true;
        for (const ZephyrusWorkspace& space : manager->workspaces()) {
          base::DictValue item;
          // An unnamed workspace goes by its number, as in the title bar.
          item.Set("name", space.name.empty()
                               ? "Workspace " + base::NumberToString(
                                                    spaces.size() + 1)
                               : base::UTF16ToUTF8(space.name));
          // A workspace with no colour of its own stores transparent; the
          // page then draws its neutral dot.
          item.Set("color", SkColorGetA(space.color) == SK_AlphaOPAQUE
                                ? Hex(space.color)
                                : std::string());
          spaces.Append(std::move(item));
          if (spaces.size() >= 16) {
            break;
          }
        }
      }
    }
    state.Set("hasWorkspaces", has_workspaces);
    state.Set("workspaces", std::move(spaces));

    state.Set("adblock", prefs->GetBoolean(kAdblockPref));
    state.Set("popups", prefs->GetBoolean(kPopupPref));

    TemplateURLService* search =
        TemplateURLServiceFactory::GetForProfile(profile_);
    const TemplateURL* engine =
        search ? search->GetDefaultSearchProvider() : nullptr;
    state.Set("search",
              engine ? base::UTF16ToUTF8(engine->short_name()) : std::string());

    state.Set("defaultBrowser", default_browser_);
    state.Set("importStatus", import_status_);
    state.Set("importBusy", import_busy_);
    state.Set("importDone", import_done_);
    return state;
  }

  void PushState() {
    if (IsJavascriptAllowed()) {
      FireWebUIListener("state", BuildState());
    }
  }

  void HandleReady(const base::ListValue& args) {
    AllowJavascript();
    PushState();
    CheckDefaultBrowser();
  }

  void HandleRefresh(const base::ListValue& args) {
    AllowJavascript();
    // The page has focus again, so the workspace dialog it opened is closed;
    // a workspace made later, elsewhere, must not pull the window back here.
    return_to_workspace_ = 0;
    PushState();
  }

  // Making a workspace switches the window into it, which would leave this
  // setup behind in the old one. A workspace made from here brings the window
  // back to the setup, with the new one in the list.
  // (The manager is held, not looked up: with the window switched away this
  // tab is out of the strip and has no window to find it through.)
  void OnWorkspacesChanged() {
    PushState();
    if (!return_to_workspace_ || !return_manager_ ||
        return_manager_->workspaces().size() <= workspaces_before_) {
      return;
    }
    const int back = std::exchange(return_to_workspace_, 0);
    // Not from inside the manager's own notification.
    base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
        FROM_HERE,
        base::BindOnce(
            [](base::WeakPtr<ZephyrusWorkspaceManager> manager, int id) {
              if (manager && manager->current_workspace_id() != id) {
                manager->SwitchToWorkspace(id);
              }
            },
            return_manager_, back));
  }

  void HandleSet(const base::ListValue& args) {
    AllowJavascript();
    if (args.size() != 2 || !args[0].is_string()) {
      return;
    }
    const std::string& key = args[0].GetString();
    const base::Value& value = args[1];
    PrefService* prefs = profile_->GetPrefs();
    if (key == "look" && value.is_string()) {
      if (auto look = LookFromWord(value.GetString())) {
        agent::WriteMascotLook(*prefs, *look);
      }
    } else if (key == "scheme" && value.is_string()) {
      if (auto scheme = SchemeFromWord(value.GetString())) {
        ThemeServiceFactory::GetForProfile(profile_)->SetBrowserColorScheme(
            *scheme);
      }
    } else if (key == "showZep" && value.is_bool()) {
      prefs->SetBoolean(agent::kMascotPref, value.GetBool());
    } else if (key == "useProvided" && value.is_bool()) {
      prefs->SetBoolean(agent::kUseProvidedKeysPref, value.GetBool());
    } else if (key == "adblock" && value.is_bool()) {
      prefs->SetBoolean(kAdblockPref, value.GetBool());
    } else if (key == "popups" && value.is_bool()) {
      prefs->SetBoolean(kPopupPref, value.GetBool());
    }
    PushState();
  }

  void HandleOpen(const base::ListValue& args) {
    AllowJavascript();
    if (args.size() != 1 || !args[0].is_string()) {
      return;
    }
    BrowserView* view = GetBrowserView();
    if (!view || !view->GetWidget()) {
      return;
    }
    views::View* anchor = DialogAnchor(view);
    if (!anchor) {
      return;
    }
    const std::string& what = args[0].GetString();
    if (what == "key") {
      ShowAgentSettings(view, anchor);
    } else if (what == "voice") {
      ShowVoiceSetup(view, anchor);
    } else if (what == "details") {
      OpenMyDetailsPage(view->browser());
    } else if (what == "workspace") {
      if (ZephyrusWorkspaceManager* manager =
              view->zephyrus_workspace_manager()) {
        return_manager_ = manager->GetWeakPtr();
        return_to_workspace_ =
            manager->GetWorkspaceForContents(web_ui()->GetWebContents());
        workspaces_before_ = manager->workspaces().size();
        ShowWorkspaceSetup(view, anchor, /*workspace_id=*/0);
      }
    } else if (what == "search") {
      ZephyrusSearchEnginePicker::Show(
          profile_, anchor,
          base::BindOnce(&WelcomeHandler::PushState,
                         weak_factory_.GetWeakPtr()));
    }
  }

  void HandleImport(const base::ListValue& args) {
    AllowJavascript();
    // Once per page: a second press would make a second copy.
    if (import_busy_ || import_done_) {
      return;
    }
    import_busy_ = true;
    import_status_ = "Reading Chrome's bookmarks...";
    PushState();
    base::ThreadPool::PostTaskAndReplyWithResult(
        FROM_HERE, {base::MayBlock(), base::TaskPriority::USER_VISIBLE},
        base::BindOnce(&agent::ReadChromeBookmarks,
                       agent::ChromeBookmarksFilePath()),
        base::BindOnce(&WelcomeHandler::OnChromeBookmarksRead,
                       weak_factory_.GetWeakPtr()));
  }

  void OnChromeBookmarksRead(std::optional<agent::ChromeBookmarks> read) {
    import_busy_ = false;
    if (!read) {
      import_status_ = "Chrome's bookmarks were not found on this computer.";
      PushState();
      return;
    }
    if (read->urls == 0) {
      import_done_ = true;
      import_status_ = "Chrome has no bookmarks to bring over.";
      PushState();
      return;
    }
    bookmarks::BookmarkModel* model =
        BookmarkModelFactory::GetForBrowserContext(profile_);
    if (!model || !model->loaded()) {
      import_status_ = "Bookmarks are still loading. Try again in a moment.";
      PushState();
      return;
    }
    // Into one folder of their own on the bookmarks bar, so nothing the person
    // already has is touched or mixed in.
    const bookmarks::BookmarkNode* bar = model->bookmark_bar_node();
    const bookmarks::BookmarkNode* from_chrome =
        model->AddFolder(bar, bar->children().size(), u"From Chrome");
    for (const agent::ImportedBookmark& root : read->roots) {
      AddImported(model, from_chrome, root);
    }
    import_done_ = true;
    import_status_ =
        (read->urls == 1 ? std::string("Brought over 1 bookmark")
                         : "Brought over " + base::NumberToString(read->urls) +
                               " bookmarks") +
        " into \"From Chrome\" on your bookmarks bar.";
    PushState();
  }

  void CheckDefaultBrowser() {
    base::MakeRefCounted<shell_integration::DefaultBrowserWorker>()
        ->StartCheckIsDefault(base::BindOnce(&WelcomeHandler::OnDefaultState,
                                             weak_factory_.GetWeakPtr()));
  }

  void HandleMakeDefault(const base::ListValue& args) {
    AllowJavascript();
    // Windows decides, in its own Settings; this only asks it to.
    base::MakeRefCounted<shell_integration::DefaultBrowserWorker>()
        ->StartSetAsDefault(base::BindOnce(&WelcomeHandler::OnDefaultState,
                                           weak_factory_.GetWeakPtr()));
  }

  void OnDefaultState(shell_integration::DefaultWebClientState state) {
    switch (state) {
      case shell_integration::IS_DEFAULT:
        default_browser_ = "yes";
        break;
      case shell_integration::NOT_DEFAULT:
      case shell_integration::OTHER_MODE_IS_DEFAULT:
        default_browser_ = "no";
        break;
      default:
        default_browser_ = "unknown";
        break;
    }
    PushState();
  }

  // Finished or skipped: either way it has been seen, and the tab becomes an
  // ordinary new tab.
  void HandleFinish(const base::ListValue& args) {
    agent::MarkOnboardingDone(*profile_->GetPrefs());
    content::WebContents* contents = web_ui()->GetWebContents();
    if (!contents) {
      return;
    }
    // Posted: loading a new page from inside this page's own message would
    // tear down the handler that is still running.
    base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
        FROM_HERE, base::BindOnce(
                       [](base::WeakPtr<content::WebContents> contents) {
                         if (!contents) {
                           return;
                         }
                         const GURL new_tab(chrome::kChromeUINewTabURL);
                         content::NavigationController::LoadURLParams params(
                             new_tab);
                         params.transition_type =
                             ui::PAGE_TRANSITION_AUTO_TOPLEVEL;
                         contents->GetController().LoadURLWithParams(params);
                       },
                       contents->GetWeakPtr()));
  }

  raw_ptr<Profile> profile_;
  PrefChangeRegistrar registrar_;
  // Safe to outlive the manager: a subscription to a destroyed list is inert.
  base::CallbackListSubscription workspaces_changed_;
  // Set while the workspace dialog this page opened is up: where to come back.
  int return_to_workspace_ = 0;
  base::WeakPtr<ZephyrusWorkspaceManager> return_manager_;
  size_t workspaces_before_ = 0;
  std::string default_browser_ = "checking";
  std::string import_status_;
  bool import_busy_ = false;
  bool import_done_ = false;
  base::WeakPtrFactory<WelcomeHandler> weak_factory_{this};
};

}  // namespace

ZephyrusWelcomeUIConfig::ZephyrusWelcomeUIConfig()
    : DefaultWebUIConfig(content::kChromeUIScheme,
                         chrome::kChromeUIZephyrusWelcomeHost) {}

bool ZephyrusWelcomeUIConfig::IsWebUIEnabled(
    content::BrowserContext* browser_context) {
  Profile* profile = Profile::FromBrowserContext(browser_context);
  return profile && !profile->IsOffTheRecord() && !profile->IsGuestSession();
}

ZephyrusWelcomeUI::ZephyrusWelcomeUI(content::WebUI* web_ui)
    : content::WebUIController(web_ui) {
  Profile* profile = Profile::FromWebUI(web_ui);
  content::WebUIDataSource* source = content::WebUIDataSource::CreateAndAdd(
      profile, chrome::kChromeUIZephyrusWelcomeHost);
  static constexpr struct {
    const char* path;
    int id;
  } kResources[] = {
      {"welcome.css", IDR_ZEPHYRUS_WELCOME_CSS},
      {"welcome.js", IDR_ZEPHYRUS_WELCOME_JS},
      {"aurora.js", IDR_ZEPHYRUS_WELCOME_AURORA_JS},
      {"logo.svg", IDR_ZEPHYRUS_WELCOME_LOGO_SVG},
      {"zep/happy.svg", IDR_ZEPHYRUS_WELCOME_ZEP_HAPPY_SVG},
      {"zep/pointing.svg", IDR_ZEPHYRUS_WELCOME_ZEP_POINTING_SVG},
      {"zep/carrying.svg", IDR_ZEPHYRUS_WELCOME_ZEP_CARRYING_SVG},
      {"zep/thinking.svg", IDR_ZEPHYRUS_WELCOME_ZEP_THINKING_SVG},
      {"zep/searching.svg", IDR_ZEPHYRUS_WELCOME_ZEP_SEARCHING_SVG},
      {"zep/laughing.svg", IDR_ZEPHYRUS_WELCOME_ZEP_LAUGHING_SVG},
  };
  for (const auto& resource : kResources) {
    source->AddResourcePath(resource.path, resource.id);
  }
  source->SetDefaultResource(IDR_ZEPHYRUS_WELCOME_HTML);
  // The northern lights are a WebGL shader compiled from a string in
  // aurora.js; nothing else on the page is built from strings.
  web_ui->AddMessageHandler(std::make_unique<WelcomeHandler>(profile));
}

ZephyrusWelcomeUI::~ZephyrusWelcomeUI() = default;

WEB_UI_CONTROLLER_TYPE_IMPL(ZephyrusWelcomeUI)

void OpenWelcomePage(BrowserWindowInterface* browser) {
  if (!browser) {
    return;
  }
  const GURL url(chrome::kChromeUIZephyrusWelcomeURL);
  TabStripModel* tabs = browser->GetTabStripModel();
  // Already open: go to it.
  for (int i = 0; i < tabs->count(); ++i) {
    content::WebContents* contents = tabs->GetWebContentsAt(i);
    if (contents && contents->GetLastCommittedURL().host() ==
                        chrome::kChromeUIZephyrusWelcomeHost &&
        contents->GetLastCommittedURL().SchemeIs(content::kChromeUIScheme)) {
      tabs->ActivateTabAt(i);
      return;
    }
  }
  // A blank new tab with nowhere to go back to is taken over rather than left
  // behind the welcome tab (first run opens one).
  if (content::WebContents* active = tabs->GetActiveWebContents()) {
    const GURL& now = active->GetLastCommittedURL();
    const bool blank = now.is_empty() || now == GURL(url::kAboutBlankURL) ||
                       (now.SchemeIs(content::kChromeUIScheme) &&
                        now.host() == chrome::kChromeUINewTabHost);
    if (blank && !active->GetController().CanGoBack()) {
      content::NavigationController::LoadURLParams params(url);
      params.transition_type = ui::PAGE_TRANSITION_AUTO_TOPLEVEL;
      active->GetController().LoadURLWithParams(params);
      return;
    }
  }
  chrome::AddTabAt(browser, url, /*index=*/-1, /*foreground=*/true);
}

}  // namespace zephyrus
