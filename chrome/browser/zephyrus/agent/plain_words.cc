// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/zephyrus/agent/plain_words.h"

#include <optional>
#include <string_view>

#include "base/json/json_reader.h"
#include "base/strings/strcat.h"
#include "base/strings/string_util.h"
#include "base/strings/utf_string_conversions.h"
#include "base/values.h"
#include "url/gurl.h"

namespace zephyrus::agent {

namespace {

constexpr size_t kMaxTarget = 48;
constexpr size_t kMaxBubble = 160;

std::string Shorten(std::string text, size_t limit) {
  if (text.size() <= limit) {
    return text;
  }
  std::string cut;
  base::TruncateUTF8ToByteSize(text, limit, &cut);
  const size_t space = cut.find_last_of(' ');
  if (space != std::string::npos && space > limit / 2) {
    cut.resize(space);
  }
  base::TrimString(cut, " ,;:-|", &cut);
  return cut + "\xE2\x80\xA6";  // …
}

std::string Quoted(const std::string& text) {
  return base::StrCat({"\xE2\x80\x9C", text, "\xE2\x80\x9D"});  // “ ”
}

// youtube.com, not https://www.youtube.com/results?search_query=...
std::string SiteOf(const std::string& url) {
  GURL gurl(url);
  if (!gurl.is_valid() || !gurl.has_host()) {
    return std::string();
  }
  std::string host(gurl.host());
  if (host.starts_with("www.")) {
    host = host.substr(4);
  }
  return host;
}

std::string Argument(const std::string& arguments_json, const char* key) {
  std::optional<base::DictValue> args =
      base::JSONReader::ReadDict(arguments_json, base::JSON_PARSE_RFC);
  if (!args) {
    return std::string();
  }
  const std::string* value = args->FindString(key);
  return value ? *value : std::string();
}

bool Contains(const std::string& text, std::string_view part) {
  return text.find(part) != std::string::npos;
}

// "Rs. 2,500", "No. 93", "Mr. Rao", "e.g. this": a period that does not end
// a sentence.
bool IsAbbreviation(const std::string& text, size_t period) {
  if (text[period] != '.') {
    return false;
  }
  size_t start = period;
  while (start > 0 && text[start - 1] != ' ') {
    --start;
  }
  const std::string word =
      base::ToLowerASCII(std::string_view(text).substr(start, period - start));
  if (word.size() <= 1) {
    return true;
  }
  for (std::string_view known :
       {"rs", "no", "mr", "mrs", "ms", "dr", "st", "vs", "e.g", "i.e", "etc",
        "approx", "dept", "govt", "jr", "sr", "inc", "ltd"}) {
    if (word == known) {
      return true;
    }
  }
  return false;
}

}  // namespace

std::string CleanTarget(const std::string& target) {
  std::string out = target;
  // "(currently empty)", "(currently: Featured)": the executor's note to the
  // model about the field's value.
  if (size_t at = out.find(" (currently"); at != std::string::npos) {
    out.resize(at);
  }
  for (std::string_view prefix : {"editable: ", "[redacted]"}) {
    if (out.starts_with(prefix)) {
      out = out.substr(prefix.size());
    }
  }
  // Icon-font glyphs (Private Use Area) and replacement characters show as
  // broken boxes in a label; rules of dashes are decoration
  // ("----Please Select----").
  std::u16string wide = base::UTF8ToUTF16(out);
  std::u16string kept;
  for (char16_t c : wide) {
    if (c == 0xFFFD || (c >= 0xE000 && c <= 0xF8FF)) {
      continue;
    }
    kept.push_back(c);
  }
  out = base::UTF16ToUTF8(kept);
  base::TrimString(out, " -_=*~.:|\t", &out);
  base::TrimWhitespaceASCII(out, base::TRIM_ALL, &out);
  return Shorten(base::CollapseWhitespaceASCII(out, false), kMaxTarget);
}

std::string ProgressLine(const std::string& tool,
                         const std::string& arguments_json,
                         const std::string& target) {
  const std::string what = CleanTarget(target);
  const auto with = [&](std::string_view verb) {
    return what.empty() ? std::string(verb)
                        : base::StrCat({verb, " ", Quoted(what)});
  };

  if (tool == "browser.navigate" || tool == "tabs.open") {
    const std::string site = SiteOf(Argument(arguments_json, "url"));
    return site.empty() ? "Opening a page" : "Opening " + site;
  }
  if (tool == "browser.back") return "Going back";
  if (tool == "browser.forward") return "Going forward";
  if (tool == "browser.reload") return "Reloading the page";
  if (tool == "page.click" || tool == "page.click_at") return with("Clicking");
  if (tool == "page.hover") return with("Pointing at");
  if (tool == "page.type") {
    return what.empty() ? "Typing" : "Typing in " + Quoted(what);
  }
  if (tool == "page.select") {
    const std::string value = Argument(arguments_json, "value");
    // A placeholder from My details is not something to show either.
    if (!value.empty() && !Contains(value, "{{")) {
      return "Choosing " + Quoted(Shorten(value, kMaxTarget));
    }
    return with("Choosing in");
  }
  if (tool == "page.scroll") {
    const std::string direction = Argument(arguments_json, "direction");
    return direction == "up" ? "Scrolling up" : "Scrolling down";
  }
  if (tool == "page.press") return "Pressing a key";
  if (tool == "page.read") return "Reading the page";
  if (tool == "page.wait") return "Waiting for the page";
  if (tool == "page.find") {
    const std::string query = Argument(arguments_json, "query");
    return query.empty() ? "Looking around the page"
                         : "Looking for " + Quoted(Shorten(query, 40));
  }
  if (tool == "tabs.list") return "Checking your tabs";
  if (tool == "tabs.switch") return "Switching tabs";
  if (tool == "tabs.close") return "Closing a tab";
  if (tool == "sets.list") return "Checking your sets";
  if (tool == "sets.group") return "Grouping tabs";
  if (tool == "selection.read") return "Reading what you selected";
  if (tool == "memory.remember") return "Remembering that";
  if (tool == "memory.forget") return "Forgetting that";
  // Not worth a line: the loop looks every step, notes are bookkeeping, and
  // the end of a task shows its own answer.
  if (tool == "page.observe" || tool == "notes.add" ||
      tool == "task.complete" || tool == "task.ask" ||
      tool == "task.handoff") {
    return std::string();
  }
  // Never a tool name.
  return "Working";
}

std::string FriendlyStop(const std::string& message) {
  const std::string m = base::ToLowerASCII(message);
  if (m.empty()) {
    return "I stopped without finishing. You can try again, or tell me more "
           "about what you want.";
  }
  if (Contains(m, "kept proposing") || Contains(m, "never changed") ||
      Contains(m, "stuck") || Contains(m, "did not change")) {
    return "I got stuck on this page, so I stopped instead of wasting your "
           "time. Try telling me more, or a different site.";
  }
  if (Contains(m, "stopped after") || Contains(m, "without finishing") ||
      Contains(m, "steps")) {
    return "This was taking too long, so I stopped. You can ask me to carry "
           "on, or break it into smaller steps.";
  }
  if (Contains(m, "spend") || Contains(m, "budget") || Contains(m, "usd") ||
      Contains(m, "$")) {
    return "I reached this task's spending limit and stopped. You can raise "
           "it in Zep's settings.";
  }
  if (Contains(m, "api key") || Contains(m, "no key")) {
    return "I need an AI key before I can do tasks. Add one in Zep's "
           "settings.";
  }
  if (Contains(m, "stopped unexpectedly") || Contains(m, "could not be "
                                                         "reached")) {
    return "Something went wrong on my side and I stopped. Please try again.";
  }
  if (Contains(m, "declined")) {
    return "Okay, I didn't do that.";
  }
  if (Contains(m, "private workspace") || Contains(m, "workspace")) {
    return message;  // Already written for a person.
  }
  if (Contains(m, "network") || Contains(m, "http") ||
      Contains(m, "timed out") || Contains(m, "connect")) {
    return "I couldn't reach the AI service. Check your internet connection "
           "and try again.";
  }
  return "I couldn't finish this one. You can try again, or tell me more "
         "about what you want.";
}

std::string ApprovalText(const std::string& reason) {
  std::string out = reason;
  base::ReplaceSubstringsAfterOffset(&out, 0, " -- ", ". ");
  base::ReplaceSubstringsAfterOffset(&out, 0, "the agent", "Zep");
  base::ReplaceSubstringsAfterOffset(&out, 0, "The agent", "Zep");
  if (!out.empty() && base::IsAsciiLower(out[0])) {
    out[0] = base::ToUpperASCII(out[0]);
  }
  if (!out.empty() && out.back() != '.' && out.back() != '?') {
    out += ".";
  }
  return out;
}

std::string BubbleText(const std::string& answer) {
  std::string text = base::CollapseWhitespaceASCII(answer, false);
  // Up to two sentences, then the bubble stops; the panel has the rest.
  size_t end = std::string::npos;
  int sentences = 0;
  for (size_t i = 0; i + 1 < text.size(); ++i) {
    if ((text[i] == '.' || text[i] == '!' || text[i] == '?') &&
        text[i + 1] == ' ' && !IsAbbreviation(text, i)) {
      if (++sentences == 2) {
        end = i + 1;
        break;
      }
    }
  }
  if (end != std::string::npos) {
    text.resize(end);
  }
  return Shorten(text, kMaxBubble);
}

}  // namespace zephyrus::agent
