// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_ZEPHYRUS_ARC_IMPORT_ARC_SIDEBAR_H_
#define CHROME_BROWSER_ZEPHYRUS_ARC_IMPORT_ARC_SIDEBAR_H_

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "base/files/file_path.h"
#include "url/gurl.h"

// Arc's sidebar, read: its spaces, what is pinned in each (folders kept), and
// the favourites above them. Arc keeps all of it in ONE plain JSON file,
// StorableSidebar.json, beside its profiles: no key, nothing signed.
//
// This only reads the file and says what is in it. Making workspaces, tabs and
// sets from it is chrome/browser/ui/views/frame/zephyrus_arc_import.*.
//
// The file is untrusted input (it may be a copy the person saved from another
// machine, or damaged): every limit below holds whatever it says, only http and
// https addresses come through, and a user name or password inside an address
// is dropped.
//
// Format notes, from reading real files and from Search's MIT-licensed reader
// (github.com/driceroland/Search, Sources/Search/ImportArc.swift):
//   sidebar.containers[] -- the one with "spaces" is the live one.
//   It keeps flat lists: "spaces" and "items", each an object with an "id"
//   (older files interleave bare id strings; those are skipped).
//   An item is a tab (data.tab.savedURL / savedTitle, item.title is a name the
//   person typed), a folder (data.list) or a container; children are listed in
//   order in "childrenIds".
//   A space names its containers in "newContainerIDs" (or "containerIDs") as a
//   label followed by an id; the label is a string ("pinned") or an object
//   keyed by it ({"pinned": {}}). "pinned" is what we take; "unpinned" is
//   Arc's Today list, which Arc itself throws away daily.
//   "topAppsContainerIDs" is a profile followed by the id of its favourites.
//   A profile is {"default": {}} or {"custom": {"_0": {"directoryBasename":
//   "Profile 1"}}}.
namespace zephyrus::arc {

struct Tab {
  std::u16string title;
  GURL url;
};

struct Folder {
  std::u16string title;
  // Everything inside, nested folders flattened into it in order: Zephyrus
  // sets do not nest.
  std::vector<Tab> tabs;
};

// One entry of a space's pinned list: a tab or a folder, in Arc's order.
struct Pinned {
  std::optional<Tab> tab;
  std::optional<Folder> folder;
};

struct Space {
  std::u16string name;
  // Arc's emoji for the space, if any.
  std::u16string emoji;
  // Arc's built-in icon name ("bulb", "star"), if any.
  std::string arc_icon;
  // The Chromium profile folder it signs in with: "Default", or another's.
  std::string profile;
  std::vector<Pinned> pinned;
};

struct Sidebar {
  std::vector<Space> spaces;
  // The favourites at the top, every profile's, in order.
  std::vector<Tab> favorites;

  size_t TabCount() const;
  size_t FolderCount() const;
};

// Hard limits on what one file may make us do.
inline constexpr size_t kMaxFileBytes = 32u << 20;
// Each becomes a WebContents even unloaded; a thousand is far past any real
// sidebar and still cheap to make.
inline constexpr size_t kMaxTabs = 1000;
inline constexpr size_t kMaxSpaces = 64;
inline constexpr size_t kMaxFolderDepth = 64;
inline constexpr size_t kMaxTitleLength = 300;
inline constexpr size_t kMaxNameLength = 40;

// Reads the file's text. nullopt when it is not a sidebar file at all; a
// sidebar with nothing in it is returned empty, not nullopt.
std::optional<Sidebar> ParseSidebar(std::string_view json);

// Where Arc keeps the file on this machine, most likely first. Blocking: it
// lists %LOCALAPPDATA%\Packages. Only paths that exist are returned.
std::vector<base::FilePath> FindSidebarFiles();

// Reads and parses one file, refusing anything over kMaxFileBytes. Blocking.
std::optional<Sidebar> ReadSidebarFile(const base::FilePath& path);

// The Zephyrus workspace icon key closest to a space: Arc's own icon, then
// its emoji, then words in its name. Empty when nothing fits (the workspace
// then shows its number).
std::string IconKeyForSpace(const Space& space);

}  // namespace zephyrus::arc

#endif  // CHROME_BROWSER_ZEPHYRUS_ARC_IMPORT_ARC_SIDEBAR_H_
