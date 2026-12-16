// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/ui/views/frame/zephyrus_arc_import.h"

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "base/command_line.h"
#include "base/files/file_path.h"
#include "base/functional/bind.h"
#include "base/functional/callback.h"
#include "base/memory/weak_ptr.h"
#include "base/strings/strcat.h"
#include "base/strings/string_util.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/utf_string_conversions.h"
#include "base/task/sequenced_task_runner.h"
#include "base/task/thread_pool.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/browser.h"
#include "chrome/browser/ui/browser_window.h"
#include "chrome/browser/ui/select_file_policy/chrome_select_file_policy.h"
#include "chrome/browser/ui/tabs/tab_group_model.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/frame/zephyrus_browser_compat.h"
#include "chrome/browser/ui/views/frame/zephyrus_workspace_manager.h"
#include "chrome/browser/zephyrus/arc_import/arc_sidebar.h"
#include "chrome/browser/zephyrus/buildflags/dev_switches.h"
#include "components/constrained_window/constrained_window_views.h"
#include "components/tab_groups/tab_group_color.h"
#include "components/tab_groups/tab_group_id.h"
#include "components/tab_groups/tab_group_visual_data.h"
#include "ui/base/models/dialog_model.h"
#include "ui/shell_dialogs/select_file_dialog.h"
#include "ui/shell_dialogs/selected_file_info.h"

namespace zephyrus {

namespace {

using arc::Sidebar;

struct Found {
  std::optional<Sidebar> sidebar;
  // Whether any file was there at all (found but unreadable reads
  // differently from not installed).
  bool file_exists = false;
};

Found FindAndRead() {
  Found found;
  // Dev builds only: read a test file instead of looking for Arc.
  if (DevSwitchesEnabled()) {
    const base::FilePath forced =
        base::CommandLine::ForCurrentProcess()->GetSwitchValuePath(
            "zephyrus-test-arc-sidebar");
    if (!forced.empty()) {
      found.file_exists = true;
      found.sidebar = arc::ReadSidebarFile(forced);
      return found;
    }
  }
  for (const base::FilePath& path : arc::FindSidebarFiles()) {
    found.file_exists = true;
    if (std::optional<Sidebar> sidebar = arc::ReadSidebarFile(path)) {
      found.sidebar = std::move(sidebar);
      return found;
    }
  }
  return found;
}

ZephyrusWorkspaceManager* ManagerFor(Browser* browser) {
  BrowserView* view =
      browser ? BrowserView::GetBrowserViewForBrowser(browser) : nullptr;
  return view ? view->zephyrus_workspace_manager() : nullptr;
}

std::u16string Plural(size_t n, std::u16string_view one,
                      std::u16string_view many) {
  return base::StrCat({base::NumberToString16(n), u" ", n == 1 ? one : many});
}

void ShowMessage(Browser* browser,
                 std::u16string title,
                 std::u16string body) {
  auto model = ui::DialogModel::Builder()
                   .SetTitle(std::move(title))
                   .AddParagraph(ui::DialogModelLabel(std::move(body)))
                   .AddOkButton(base::DoNothing(),
                                ui::DialogModel::Button::Params().SetLabel(
                                    u"Done"))
                   .Build();
  constrained_window::ShowBrowserModal(
      std::move(model), browser->GetWindow()->GetNativeWindow());
}

void ShowConfirm(base::WeakPtr<BrowserWindowInterface> weak, Sidebar sidebar);

void OnApply(base::WeakPtr<BrowserWindowInterface> weak, Sidebar sidebar) {
  Browser* browser = weak ? zephyrus::AsBrowser(weak.get()) : nullptr;
  if (!browser || !ManagerFor(browser)) {
    return;
  }
  const ArcImportResult result = ApplyArcSidebar(browser, sidebar);
  std::vector<std::u16string> parts;
  if (result.workspaces_made) {
    parts.push_back(base::StrCat(
        {Plural(result.workspaces_made, u"new workspace", u"new workspaces")}));
  }
  if (result.workspaces_filled) {
    parts.push_back(Plural(result.workspaces_filled, u"workspace filled",
                           u"workspaces filled"));
  }
  parts.push_back(Plural(result.tabs, u"tab", u"tabs"));
  if (result.sets) {
    parts.push_back(Plural(result.sets, u"set", u"sets"));
  }
  if (result.pinned) {
    parts.push_back(Plural(result.pinned, u"pinned tab", u"pinned tabs"));
  }
  std::u16string body = base::StrCat(
      {base::JoinString(parts, u", "),
       u". Each tab loads the first time you open it."});
  if (result.skipped) {
    body = base::StrCat(
        {body, u" ",
         Plural(result.skipped, u"tab was", u"tabs were"),
         u" already here and not added again."});
  }
  ShowMessage(browser, u"Arc is here", std::move(body));
}

// The person chose a file: read it off the UI thread, then ask.
class SidebarFilePicker : public ui::SelectFileDialog::Listener {
 public:
  explicit SidebarFilePicker(base::WeakPtr<BrowserWindowInterface> browser)
      : browser_(std::move(browser)) {}
  SidebarFilePicker(const SidebarFilePicker&) = delete;
  SidebarFilePicker& operator=(const SidebarFilePicker&) = delete;
  // Public only for DeleteSoon(): this object owns itself. See Finish().
  ~SidebarFilePicker() override = default;

  void Show(gfx::NativeWindow parent) {
    dialog_ = ui::SelectFileDialog::Create(
        this, std::make_unique<ChromeSelectFilePolicy>(nullptr));
    if (!dialog_) {
      Finish();
      return;
    }
    ui::SelectFileDialog::FileTypeInfo types;
    types.extensions.push_back({FILE_PATH_LITERAL("json")});
    types.include_all_files = false;
    dialog_->SelectFile(ui::SelectFileDialog::SELECT_OPEN_FILE,
                        u"Choose Arc's StorableSidebar.json",
                        base::FilePath(), &types, 0,
                        base::FilePath::StringType(), parent);
  }

 private:
  void FileSelected(const ui::SelectedFileInfo& file, int index) override {
    base::ThreadPool::PostTaskAndReplyWithResult(
        FROM_HERE, {base::MayBlock(), base::TaskPriority::USER_VISIBLE},
        base::BindOnce(&arc::ReadSidebarFile, file.path()),
        base::BindOnce(&SidebarFilePicker::OnRead,
                       weak_factory_.GetWeakPtr()));
  }

  void FileSelectionCanceled() override { Finish(); }

  void OnRead(std::optional<Sidebar> sidebar) {
    Browser* browser =
        browser_ ? zephyrus::AsBrowser(browser_.get()) : nullptr;
    if (browser) {
      if (sidebar) {
        ShowConfirm(browser_, std::move(*sidebar));
      } else {
        ShowMessage(browser, u"That isn't Arc's sidebar",
                    u"Zephyrus couldn't read spaces from that file. Choose "
                    u"StorableSidebar.json from Arc's folder, or a copy of "
                    u"it.");
      }
    }
    Finish();
  }

  // Exactly once, and never `delete this` from inside a dialog callback: the
  // dialog may hold its last reference on us. Same reasoning as
  // WorkspaceImagePicker::Finish (zephyrus_workspace_image.cc).
  void Finish() {
    if (finished_) {
      return;
    }
    finished_ = true;
    if (dialog_) {
      dialog_->ListenerDestroyed();
    }
    base::SequencedTaskRunner::GetCurrentDefault()->DeleteSoon(FROM_HERE,
                                                               this);
  }

  base::WeakPtr<BrowserWindowInterface> browser_;
  scoped_refptr<ui::SelectFileDialog> dialog_;
  bool finished_ = false;
  base::WeakPtrFactory<SidebarFilePicker> weak_factory_{this};
};

void PickFile(base::WeakPtr<BrowserWindowInterface> weak) {
  Browser* browser = weak ? zephyrus::AsBrowser(weak.get()) : nullptr;
  if (!browser) {
    return;
  }
  (new SidebarFilePicker(weak))
      ->Show(browser->GetWindow()->GetNativeWindow());
}

void ShowConfirm(base::WeakPtr<BrowserWindowInterface> weak, Sidebar sidebar) {
  Browser* browser = weak ? zephyrus::AsBrowser(weak.get()) : nullptr;
  if (!browser) {
    return;
  }
  if (sidebar.spaces.empty() && sidebar.favorites.empty()) {
    ShowMessage(browser, u"Nothing to bring over",
                u"Arc's sidebar has no spaces or pinned tabs in it.");
    return;
  }
  std::vector<std::u16string> parts;
  parts.push_back(Plural(sidebar.spaces.size(), u"space", u"spaces"));
  parts.push_back(Plural(sidebar.TabCount(), u"pinned tab", u"pinned tabs"));
  if (const size_t folders = sidebar.FolderCount()) {
    parts.push_back(Plural(folders, u"folder", u"folders"));
  }
  std::u16string names;
  for (size_t i = 0; i < sidebar.spaces.size() && i < 6; ++i) {
    names = i == 0 ? sidebar.spaces[i].name
                   : base::StrCat({names, u", ", sidebar.spaces[i].name});
  }
  if (sidebar.spaces.size() > 6) {
    names = base::StrCat({names, u" and more"});
  }
  std::u16string found = base::StrCat(
      {u"Found ", base::JoinString(parts, u", "), u" in Arc",
       names.empty() ? u"" : base::StrCat({u": ", names}), u"."});

  auto model =
      ui::DialogModel::Builder()
          .SetTitle(u"Bring Arc over")
          .AddParagraph(ui::DialogModelLabel(std::move(found)))
          .AddParagraph(ui::DialogModelLabel(
              u"Each space becomes a workspace, its folders become sets, and "
              u"Arc's favourites become pinned tabs. Tabs load the first "
              u"time you open them. Nothing is changed in Arc."))
          .AddOkButton(base::BindOnce(&OnApply, weak, std::move(sidebar)),
                       ui::DialogModel::Button::Params().SetLabel(
                           u"Bring them over"))
          .AddCancelButton(base::DoNothing(),
                           ui::DialogModel::Button::Params().SetLabel(
                               u"Not now"))
          .Build();
  constrained_window::ShowBrowserModal(
      std::move(model), browser->GetWindow()->GetNativeWindow());
}

void OnFound(base::WeakPtr<BrowserWindowInterface> weak, Found found) {
  Browser* browser = weak ? zephyrus::AsBrowser(weak.get()) : nullptr;
  if (!browser) {
    return;
  }
  if (found.sidebar) {
    ShowConfirm(weak, std::move(*found.sidebar));
    return;
  }
  auto model =
      ui::DialogModel::Builder()
          .SetTitle(u"Bring Arc over")
          .AddParagraph(ui::DialogModelLabel(
              found.file_exists
                  ? u"Arc's sidebar is on this PC but couldn't be read. If "
                    u"you saved a copy of StorableSidebar.json, choose it."
                  : u"Arc isn't installed for this Windows account. If you "
                    u"saved a copy of Arc's StorableSidebar.json, choose it "
                    u"and Zephyrus will bring your spaces over from it."))
          .AddOkButton(base::BindOnce(&PickFile, weak),
                       ui::DialogModel::Button::Params().SetLabel(
                           u"Choose file\u2026"))
          .AddCancelButton(base::DoNothing(),
                           ui::DialogModel::Button::Params().SetLabel(
                               u"Not now"))
          .Build();
  constrained_window::ShowBrowserModal(
      std::move(model), browser->GetWindow()->GetNativeWindow());
}

}  // namespace

void StartArcImport(Browser* browser) {
  if (!browser || !ManagerFor(browser) ||
      browser->GetProfile()->IsOffTheRecord()) {
    return;
  }
  base::ThreadPool::PostTaskAndReplyWithResult(
      FROM_HERE, {base::MayBlock(), base::TaskPriority::USER_VISIBLE},
      base::BindOnce(&FindAndRead),
      base::BindOnce(&OnFound, browser->GetWeakPtr()));
}

ArcImportResult ApplyArcSidebar(Browser* browser, const Sidebar& sidebar) {
  ArcImportResult result;
  ZephyrusWorkspaceManager* manager = ManagerFor(browser);
  if (!manager) {
    return result;
  }
  TabStripModel* tabs = browser->tab_strip_model();
  const int here = manager->current_workspace_id();
  // New workspaces match the light or dark the person is using now.
  const bool dark = manager->GetWorkspaceLook(here).dark.value_or(true);

  for (const arc::Space& space : sidebar.spaces) {
    int workspace = manager->FindWorkspaceByName(space.name);
    if (workspace) {
      ++result.workspaces_filled;
    } else {
      ZephyrusWorkspaceOptions options;
      options.name = space.name;
      options.glyph = base::UTF8ToUTF16(arc::IconKeyForSpace(space));
      options.dark = dark;
      // Arc's spaces in one profile share their sign-ins; a space in another
      // Arc profile had its own.
      options.separate_sign_ins = space.profile != "Default";
      workspace = manager->AddWorkspaceQuietly(options);
      ++result.workspaces_made;
    }

    for (const arc::Pinned& entry : space.pinned) {
      if (entry.tab) {
        if (manager->HasTabWithUrl(workspace, entry.tab->url)) {
          ++result.skipped;
        } else if (manager->AddUnloadedTab(workspace, entry.tab->url,
                                           entry.tab->title, std::nullopt,
                                           /*pinned=*/false)) {
          ++result.tabs;
        }
        continue;
      }
      // A folder: a set, made with its first tab that is not already here.
      std::optional<tab_groups::TabGroupId> set;
      for (const arc::Tab& tab : entry.folder->tabs) {
        if (manager->HasTabWithUrl(workspace, tab.url)) {
          ++result.skipped;
          continue;
        }
        if (!set) {
          set = tab_groups::TabGroupId::GenerateNew();
        }
        if (manager->AddUnloadedTab(workspace, tab.url, tab.title, set,
                                    /*pinned=*/false)) {
          ++result.tabs;
        }
      }
      if (set && tabs->group_model() &&
          tabs->group_model()->ContainsTabGroup(*set)) {
        tabs->ChangeTabGroupVisuals(
            *set, tab_groups::TabGroupVisualData(
                      entry.folder->title, tab_groups::TabGroupColorId::kGrey));
        ++result.sets;
      }
    }
  }

  // Favourites: Arc shows them in every space, which is what a pinned tab
  // does here.
  for (const arc::Tab& tab : sidebar.favorites) {
    if (manager->HasTabWithUrl(here, tab.url)) {
      ++result.skipped;
    } else if (manager->AddUnloadedTab(here, tab.url, tab.title, std::nullopt,
                                       /*pinned=*/true)) {
      ++result.pinned;
    }
  }
  return result;
}

}  // namespace zephyrus
