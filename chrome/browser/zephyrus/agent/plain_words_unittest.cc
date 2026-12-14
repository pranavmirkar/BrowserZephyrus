// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/zephyrus/agent/plain_words.h"

#include <string>

#include "testing/gtest/include/gtest/gtest.h"

namespace zephyrus::agent {
namespace {

// What the chat and the bubble show must never be a tool name.
TEST(PlainWordsTest, NoToolNameEverReachesThePerson) {
  for (const char* tool :
       {"browser.navigate", "browser.back", "page.click", "page.click_at",
        "page.type", "page.select", "page.scroll", "page.press", "page.read",
        "page.wait", "page.find", "page.hover", "tabs.open", "tabs.list",
        "tabs.switch", "tabs.close", "sets.list", "sets.group",
        "selection.read", "memory.remember", "memory.forget", "notes.add",
        "task.complete", "task.ask", "task.handoff", "page.observe",
        "some.future_tool"}) {
    const std::string line = ProgressLine(tool, "{}", "");
    EXPECT_EQ(line.find('.'), std::string::npos) << tool << " -> " << line;
    EXPECT_EQ(line.find('_'), std::string::npos) << tool << " -> " << line;
  }
}

TEST(PlainWordsTest, ActionsReadLikeAPersonDescribingThem) {
  EXPECT_EQ(ProgressLine("browser.navigate",
                         R"({"url":"https://www.youtube.com/results?search_query=x"})",
                         ""),
            "Opening youtube.com");
  EXPECT_EQ(ProgressLine("page.type", R"({"text":"Rohan"})",
                         "First Name (currently empty)"),
            "Typing in \xE2\x80\x9C" "First Name\xE2\x80\x9D");
  EXPECT_EQ(ProgressLine("page.select", R"({"value":"Maharashtra"})", "State"),
            "Choosing \xE2\x80\x9CMaharashtra\xE2\x80\x9D");
  // A My details placeholder is not shown.
  EXPECT_EQ(ProgressLine("page.select", R"({"value":"{{state}}"})", "State"),
            "Choosing in \xE2\x80\x9CState\xE2\x80\x9D");
  EXPECT_EQ(ProgressLine("page.scroll", R"({"direction":"down"})", ""),
            "Scrolling down");
  EXPECT_EQ(ProgressLine("page.observe", "{}", ""), "");
}

TEST(PlainWordsTest, DecorationAndIconGlyphsAreDropped) {
  EXPECT_EQ(CleanTarget("----Please Select------"), "Please Select");
  EXPECT_EQ(CleanTarget("\xEF\xBF\xBD New Application"), "New Application");
  EXPECT_EQ(CleanTarget("\xEE\x80\x80 Search"), "Search");
}

TEST(PlainWordsTest, LongTargetsAreShortened) {
  const std::string line = ProgressLine(
      "page.click", "{}",
      "Kesariya - Brahmastra | Ranbir Kapoor, Alia Bhatt | Pritam | Arijit "
      "Singh | Amitabh Bhattacharya | 4K 2 minutes, 53 seconds");
  EXPECT_LT(line.size(), 80u) << line;
  EXPECT_EQ(line.rfind("Clicking ", 0), 0u);
}

TEST(PlainWordsTest, StopsAreExplainedPlainly) {
  const std::string stuck = FriendlyStop(
      "stopped: it kept proposing the same page.scroll call and the page "
      "never changed");
  EXPECT_EQ(stuck.find("page.scroll"), std::string::npos);
  EXPECT_NE(stuck.find("stuck"), std::string::npos);
  EXPECT_NE(FriendlyStop("the agent stopped unexpectedly").find("try again"),
            std::string::npos);
}

TEST(PlainWordsTest, TheBubbleShowsTheFirstSentencesOnly) {
  EXPECT_EQ(BubbleText("Done. The fee is Rs. 2,500 for 36 pages. Normal scheme "
                       "applies. More detail here."),
            "Done. The fee is Rs. 2,500 for 36 pages.");
  EXPECT_EQ(BubbleText("Short answer."), "Short answer.");
}

}  // namespace
}  // namespace zephyrus::agent
