// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/zephyrus/arc_import/arc_sidebar.h"

#include <string>

#include "base/strings/utf_string_conversions.h"
#include "testing/gtest/include/gtest/gtest.h"

namespace zephyrus::arc {
namespace {

// The shape of a real file, cut down: two spaces in two profiles, a folder
// with a folder inside it, a Today tab that must be left behind, and
// favourites.
constexpr char kSidebar[] = R"json({
  "sidebar": {"containers": [
    {"global": {}},
    {
      "spaces": [
        "space-1",
        {"id": "space-1", "title": "Work",
         "profile": {"default": {}},
         "customInfo": {"iconType": {"emoji_v2": "\u2708\ufe0f"}},
         "newContainerIDs": [{"pinned": {}}, "pin-1", {"unpinned": {}}, "today-1"]},
        {"id": "space-2", "title": "  Side project  ",
         "profile": {"custom": {"_0": {"directoryBasename": "Profile 1"}}},
         "containerIDs": ["pinned", "pin-2", "unpinned", "today-2"]}
      ],
      "items": [
        "pin-1",
        {"id": "pin-1", "childrenIds": ["tab-a", "folder-1", "tab-ftp"]},
        {"id": "tab-a", "title": "My inbox",
         "data": {"tab": {"savedURL": "https://mail.example.com/",
                          "savedTitle": "Inbox (3)"}}},
        {"id": "folder-1", "title": "Docs", "data": {"list": {}},
         "childrenIds": ["tab-b", "folder-2"]},
        {"id": "tab-b", "data": {"tab": {"savedURL": "https://docs.example.com/a",
                                         "savedTitle": "Doc A"}}},
        {"id": "folder-2", "title": "Deeper", "data": {"list": {}},
         "childrenIds": ["tab-c"]},
        {"id": "tab-c", "data": {"tab": {"savedURL": "https://u:p@docs.example.com/c"}}},
        {"id": "tab-ftp", "data": {"tab": {"savedURL": "ftp://files.example.com/"}}},
        {"id": "today-1", "childrenIds": ["tab-today"]},
        {"id": "tab-today", "data": {"tab": {"savedURL": "https://today.example.com/"}}},
        {"id": "pin-2", "childrenIds": ["tab-d", "tab-a"]},
        {"id": "tab-d", "data": {"tab": {"savedURL": "http://side.example.org/",
                                         "savedTitle": "Side"}}},
        {"id": "top-1", "childrenIds": ["tab-fav"]},
        {"id": "tab-fav", "data": {"tab": {"savedURL": "https://calendar.example.com/",
                                           "savedTitle": "Calendar"}}}
      ],
      "topAppsContainerIDs": [{"default": {}}, "top-1"]
    }
  ]}
})json";

TEST(ArcSidebarTest, ReadsSpacesPinsFoldersAndFavourites) {
  std::optional<Sidebar> sidebar = ParseSidebar(kSidebar);
  ASSERT_TRUE(sidebar);
  ASSERT_EQ(sidebar->spaces.size(), 2u);

  const Space& work = sidebar->spaces[0];
  EXPECT_EQ(work.name, u"Work");
  EXPECT_EQ(work.profile, "Default");
  // The tab, then the folder; the ftp address is dropped.
  ASSERT_EQ(work.pinned.size(), 2u);
  ASSERT_TRUE(work.pinned[0].tab);
  // The name the person typed wins over the page's title.
  EXPECT_EQ(work.pinned[0].tab->title, u"My inbox");
  ASSERT_TRUE(work.pinned[1].folder);
  EXPECT_EQ(work.pinned[1].folder->title, u"Docs");
  // The folder inside the folder is flattened into it, in order.
  ASSERT_EQ(work.pinned[1].folder->tabs.size(), 2u);
  EXPECT_EQ(work.pinned[1].folder->tabs[0].url.spec(),
            "https://docs.example.com/a");
  // A password in an address never comes through.
  EXPECT_EQ(work.pinned[1].folder->tabs[1].url.spec(),
            "https://docs.example.com/c");
  // No title anywhere: the host.
  EXPECT_EQ(work.pinned[1].folder->tabs[1].title, u"docs.example.com");

  const Space& side = sidebar->spaces[1];
  EXPECT_EQ(side.name, u"Side project");
  EXPECT_EQ(side.profile, "Profile 1");
  // tab-a was already taken by the first space: each item comes once.
  ASSERT_EQ(side.pinned.size(), 1u);
  EXPECT_EQ(side.pinned[0].tab->url.spec(), "http://side.example.org/");

  ASSERT_EQ(sidebar->favorites.size(), 1u);
  EXPECT_EQ(sidebar->favorites[0].title, u"Calendar");

  // Today's tab is not anywhere.
  EXPECT_EQ(sidebar->TabCount(), 5u);
  EXPECT_EQ(sidebar->FolderCount(), 1u);
}

TEST(ArcSidebarTest, IconFromEmojiThenName) {
  std::optional<Sidebar> sidebar = ParseSidebar(kSidebar);
  ASSERT_TRUE(sidebar);
  // The aeroplane emoji, written with the variation selector.
  EXPECT_EQ(IconKeyForSpace(sidebar->spaces[0]), "travel");

  Space named;
  named.name = u"Client work";
  EXPECT_EQ(IconKeyForSpace(named), "work");
  named.name = u"Maison";  // "ai" must not match inside a word.
  EXPECT_EQ(IconKeyForSpace(named), "");
  named.name = u"AI tools";
  EXPECT_EQ(IconKeyForSpace(named), "starred");
  named.arc_icon = "bulb";
  EXPECT_EQ(IconKeyForSpace(named), "idea");
}

TEST(ArcSidebarTest, RefusesWhatIsNotASidebar) {
  EXPECT_FALSE(ParseSidebar(""));
  EXPECT_FALSE(ParseSidebar("[]"));
  EXPECT_FALSE(ParseSidebar(R"({"sidebar": {}})"));
  EXPECT_FALSE(ParseSidebar(R"({"sidebar": {"containers": [{}]}})"));
  // A sidebar with nothing in it is empty, not an error.
  std::optional<Sidebar> empty =
      ParseSidebar(R"({"sidebar": {"containers": [{"spaces": []}]}})");
  ASSERT_TRUE(empty);
  EXPECT_TRUE(empty->spaces.empty());
}

TEST(ArcSidebarTest, SurvivesLoopsAndBadProfiles) {
  // A folder that contains itself, and a profile name that is a path.
  constexpr char kLoop[] = R"json({"sidebar": {"containers": [{
    "spaces": [{"id": "s", "title": "S",
                "profile": {"custom": {"_0": {"directoryBasename": "..\\..\\x"}}},
                "containerIDs": ["pinned", "p"]}],
    "items": [
      {"id": "p", "childrenIds": ["f"]},
      {"id": "f", "title": "Loop", "data": {"list": {}}, "childrenIds": ["f", "t"]},
      {"id": "t", "data": {"tab": {"savedURL": "https://a.example/"}}}
    ]}]}})json";
  std::optional<Sidebar> sidebar = ParseSidebar(kLoop);
  ASSERT_TRUE(sidebar);
  ASSERT_EQ(sidebar->spaces.size(), 1u);
  EXPECT_EQ(sidebar->spaces[0].profile, "Default");
  ASSERT_EQ(sidebar->spaces[0].pinned.size(), 1u);
  EXPECT_EQ(sidebar->spaces[0].pinned[0].folder->tabs.size(), 1u);
}

}  // namespace
}  // namespace zephyrus::arc
