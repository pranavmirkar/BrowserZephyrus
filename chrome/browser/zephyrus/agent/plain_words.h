// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_ZEPHYRUS_AGENT_PLAIN_WORDS_H_
#define CHROME_BROWSER_ZEPHYRUS_AGENT_PLAIN_WORDS_H_

#include <string>

namespace zephyrus::agent {

// What a person reads while Zep works: in the chat panel and in the bubble over
// the mascot. Never a tool name, never a message written for the model, never
// a URL longer than a site's name. Everything technical stays in the trace.
//
// A line for one action Zep is taking, or empty for actions not worth a line
// (looking at the page, writing a note). `arguments_json` is the call's
// arguments; `target` is the element's accessible name or the destination.
std::string ProgressLine(const std::string& tool,
                         const std::string& arguments_json,
                         const std::string& target);

// The words to show when a task ends without an answer, from the loop's own
// message ("stopped: it kept proposing the same page.scroll call...").
std::string FriendlyStop(const std::string& message);

// An element's name as a person would say it: without "(currently ...)",
// "editable:" and the like, and short.
std::string CleanTarget(const std::string& target);

// The safety kernel's reason for asking, as the approval card shows it:
// "Zep" rather than "the agent", sentences rather than dashes.
std::string ApprovalText(const std::string& reason);

// The first sentence or two of an answer, for the bubble over the mascot. The
// chat panel shows the whole answer.
std::string BubbleText(const std::string& answer);

}  // namespace zephyrus::agent

#endif  // CHROME_BROWSER_ZEPHYRUS_AGENT_PLAIN_WORDS_H_
