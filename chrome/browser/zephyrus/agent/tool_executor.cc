// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/zephyrus/agent/tool_executor.h"

#include "chrome/browser/zephyrus/agent/my_details.h"

#include <algorithm>
#include <cstdint>
#include <map>

#include "base/task/sequenced_task_runner.h"
#include "base/time/time.h"

#include <utility>

#include "base/check.h"
#include "base/functional/bind.h"
#include "base/json/json_reader.h"
#include "base/strings/string_split.h"
#include "base/strings/string_util.h"
#include "base/json/json_writer.h"
#include "base/strings/strcat.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/utf_string_conversions.h"
#include "base/values.h"
#include "mojo/public/cpp/bindings/callback_helpers.h"
#include "chrome/browser/zephyrus/agent/sanitizer.h"
#include "url/gurl.h"

namespace zephyrus::agent {
namespace {

// True if two addresses name the same place.
//
// Lenient on purpose. youtube.com redirecting to www.youtube.com/ is the site
// working normally, not a failed navigation, and reporting it as one would teach
// the model to distrust a tool that had done exactly what it asked.
bool SameDestination(const GURL& wanted, const GURL& actual) {
  if (!wanted.is_valid() || !actual.is_valid()) {
    return false;
  }
  // GURL hands back string_view in this tree, so these are explicit copies.
  const std::string want_host(wanted.host());
  const std::string got_host(actual.host());
  const bool same_host = want_host == got_host ||
                         base::EndsWith(got_host, "." + want_host) ||
                         base::EndsWith(want_host, "." + got_host);

  std::string want_path(wanted.path());
  std::string got_path(actual.path());
  while (want_path.size() > 1 && want_path.back() == '/') {
    want_path.pop_back();
  }
  while (got_path.size() > 1 && got_path.back() == '/') {
    got_path.pop_back();
  }
  if (want_path == "/") {
    want_path.clear();
  }
  if (got_path == "/") {
    got_path.clear();
  }
  return same_host && want_path == got_path;
}

// The limits sets.group enforces. The contract states the same numbers; the
// kernel does not check them, so this is where they hold.
constexpr size_t kMaxSetNameLength = 32;
constexpr size_t kMaxTabsPerGroupCall = 40;

ToolExecutor::Result Failed(std::string message) {
  ToolExecutor::Result result;
  result.status = ToolExecutor::Result::Status::kFailed;
  result.message = std::move(message);
  return result;
}

ToolExecutor::Result Ok(std::string value_json = std::string()) {
  ToolExecutor::Result result;
  result.status = ToolExecutor::Result::Status::kOk;
  result.value_json = std::move(value_json);
  return result;
}

// The URL argument of a navigating tool, or nullopt if it is not a URL this
// browser will load.
//
// The kernel already judged where the navigation was going, but it reasons
// about strings. This is the executor refusing to hand anything to the network
// stack that is not an ordinary web URL -- a `file:` or `chrome:` destination
// is a different kind of action than the one that was approved.
std::optional<GURL> WebUrlArgument(const base::DictValue& arguments) {
  const std::string* raw = arguments.FindString("url");
  if (!raw) {
    return std::nullopt;
  }
  GURL url(*raw);
  if (!url.is_valid() || !url.SchemeIsHTTPOrHTTPS()) {
    return std::nullopt;
  }
  return url;
}

// What to say when page.find matched nothing.
//
// "[]" is the least useful true answer available. It says "your query was
// wrong, try another one", and a model does exactly that -- MEASURED, twice, on
// two different sites in one run:
//
//   page.find "price"             -> []
//   page.find "cheapest RTX 4090" -> []
//   page.find "RTX 4090 price"    -> []
//
// The page had two things on it, both covered: a "Close" button and a "Zoom In
// On Image" button. An image viewer had opened over the product page and
// nothing was ever going to match, however the query was phrased. The way out
// was one Escape, and the browser knew the whole time.
//
// So the empty answer carries the reason. A model cannot infer "an overlay is
// open" from an empty list, and it does not have to: the browser can see it.
// A name, short enough to sit in a sentence.
std::string ShortName(const std::string& name) {
  constexpr size_t kMax = 40;
  if (name.size() <= kMax) {
    return name;
  }
  // Cut on a space so a truncated name reads as a name, and never mid-codepoint
  // -- this string goes into JSON.
  size_t cut = name.rfind(' ', kMax);
  if (cut == std::string::npos || cut < kMax / 2) {
    cut = kMax;
    while (cut > 0 && (static_cast<unsigned char>(name[cut]) & 0xC0) == 0x80) {
      --cut;
    }
  }
  return name.substr(0, cut) + "...";
}

std::string NothingMatched(const std::string& query,
                           const Observation& observation) {
  std::string note = base::StrCat({"nothing here matches \"", query, "\". "});

  if (observation.elements.empty()) {
    return note +
           "There is nothing on this page to act on at all, which usually "
           "means it has not finished loading. Look again before deciding it "
           "is empty.";
  }

  // Every single one behind something else. One element hidden is ordinary --
  // a sticky header, a tooltip. ALL of them is a page that is not the page any
  // more.
  bool everything_covered = true;
  for (const ObservedNode& node : observation.elements) {
    if (!node.obscured) {
      everything_covered = false;
      break;
    }
  }

  base::StrAppend(&note, {"The page has ",
                          base::NumberToString(observation.elements.size()),
                          observation.elements.size() == 1 ? " thing on it"
                                                           : " things on it"});
  if (everything_covered) {
    base::StrAppend(&note, {", every one of them covered by something on top"});
  }

  int shown = 0;
  for (const ObservedNode& node : observation.elements) {
    if (shown >= 3) {
      break;
    }
    base::StrAppend(&note, {shown == 0 ? ": " : ", ", node.id, " \"",
                            ShortName(node.name), "\""});
    ++shown;
  }

  if (everything_covered) {
    base::StrAppend(
        &note,
        {". Something is open OVER the page -- a viewer, a dialog, a banner. "
         "No query will match past it. Close it first: page.press with key "
         "\"Escape\", or click whatever dismisses it."});
  } else {
    base::StrAppend(&note, {". Call page.observe to see all of them."});
  }
  return note;
}

}  // namespace

ToolExecutor::ToolExecutor(AgentKernelClient* kernel, ToolSurface* surface)
    : kernel_(kernel), surface_(surface) {
  CHECK(kernel_);
  CHECK(surface_);
}

ToolExecutor::~ToolExecutor() = default;

ToolExecutor::MemorySink::MemorySink() = default;
ToolExecutor::MemorySink::MemorySink(const MemorySink&) = default;
ToolExecutor::MemorySink& ToolExecutor::MemorySink::operator=(
    const MemorySink&) = default;
ToolExecutor::MemorySink::~MemorySink() = default;

void ToolExecutor::Execute(const std::string& tool,
                           const std::string& arguments_json,
                           const std::string& task,
                           ExecuteCallback callback) {
  task_ = task;
  Send(tool, arguments_json, task, /*user_approved=*/false,
       std::move(callback));
}

void ToolExecutor::ExecuteApproved(const std::string& tool,
                                   const std::string& arguments_json,
                                   const std::string& task,
                                   ExecuteCallback callback) {
  Send(tool, arguments_json, task, /*user_approved=*/true, std::move(callback));
}

void ToolExecutor::Send(const std::string& tool,
                        const std::string& arguments_json,
                        const std::string& task,
                        bool user_approved,
                        ExecuteCallback callback) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);

  // Guarantee the caller is answered even if this object is destroyed while the
  // kernel is deciding. The weak pointer below stops OnDecided from running,
  // which without this wrapper would silently drop the callback.
  auto safe_callback = mojo::WrapCallbackWithDefaultInvokeIfNotRun(
      std::move(callback), Failed("the agent stopped before this could run"));

  // What the kernel judges is the call RESOLVED against the page: typing with
  // no element named goes to the focused one, and a click at a point is a
  // click on whatever element is there. The password rule, the send-button
  // rule and every other rule therefore see exactly what would be touched.
  // What is performed afterwards is still the call as the model made it.
  std::string policy_tool = tool;
  std::string policy_arguments = arguments_json;
  if (std::optional<base::DictValue> args =
          base::JSONReader::ReadDict(arguments_json, base::JSON_PARSE_RFC)) {
    if (tool == "page.type" && !args->FindString("element_id")) {
      surface_->ObserveQuick(base::BindOnce(
          &ToolExecutor::SendIntoFocus, weak_factory_.GetWeakPtr(),
          arguments_json, task, user_approved, std::move(safe_callback)));
      return;
    }
    if (tool == "page.click_at") {
      const std::optional<int> x = args->FindInt("x");
      const std::optional<int> y = args->FindInt("y");
      if (x && y) {
        if (const std::optional<gfx::Point> point = ScreenshotToPage(*x, *y)) {
          if (const ObservedNode* under = ElementAt(observation_, *point)) {
            base::DictValue as_click;
            as_click.Set("element_id", under->id);
            policy_tool = "page.click";
            policy_arguments = base::WriteJson(as_click).value_or("{}");
          }
        }
      }
    }
  }

  Decide(tool, arguments_json, policy_tool, policy_arguments,
         /*extra=*/nullptr, task, user_approved, std::move(safe_callback));
}

void ToolExecutor::SendIntoFocus(std::string arguments_json,
                                 std::string task,
                                 bool user_approved,
                                 ExecuteCallback callback,
                                 Observation fresh) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  // Shown to policy under an id no Observation issues, so it cannot collide
  // with a real one, carrying the focused field's real role, name and
  // sensitivity -- which is what the password and card rules read. Nothing
  // focused, or focus on something the look could not describe, leaves the
  // call unresolved, and the kernel asks the user about it.
  constexpr char kFocusedId[] = "focused";
  std::string policy_arguments = arguments_json;
  std::optional<ObservedNode> focused;
  if (const ObservedNode* node = fresh.Find(fresh.focused_id)) {
    focused = *node;
    focused->id = kFocusedId;
    if (std::optional<base::DictValue> args =
            base::JSONReader::ReadDict(arguments_json, base::JSON_PARSE_RFC)) {
      args->Set("element_id", kFocusedId);
      policy_arguments = base::WriteJson(*args).value_or(arguments_json);
    }
  }
  Decide("page.type", arguments_json, "page.type", policy_arguments,
         focused ? &*focused : nullptr, task, user_approved,
         std::move(callback));
}

void ToolExecutor::Decide(const std::string& tool,
                          const std::string& arguments_json,
                          const std::string& policy_tool,
                          const std::string& policy_arguments,
                          const ObservedNode* extra,
                          const std::string& task,
                          bool user_approved,
                          ExecuteCallback callback) {
  auto request = mojom::PolicyRequest::New();
  request->tool = policy_tool;
  request->arguments_json = policy_arguments;
  request->task = task;
  // Deliberately from the browser, not from the caller. The kernel decides
  // whether a destination is expected partly by comparing it to the current
  // origin, so letting anyone else name the current page would let them talk it
  // into approving a navigation.
  request->url = surface_->GetActiveUrl();
  // From our own last Observation, so nothing outside this object can claim
  // an element was on the page. This is what makes the kernel's grounding
  // check mean something.
  for (const ObservedNode& node : observation_.elements) {
    auto element = mojom::ObservedElement::New();
    element->id = node.id;
    element->role = node.role;
    element->name = node.name;
    element->sensitivity = node.sensitivity;
    request->elements.push_back(std::move(element));
  }
  if (extra) {
    auto element = mojom::ObservedElement::New();
    element->id = extra->id;
    element->role = extra->role;
    element->name = extra->name;
    element->sensitivity = extra->sensitivity;
    request->elements.push_back(std::move(element));
  }

  kernel_->Decide(
      std::move(request),
      base::BindOnce(&ToolExecutor::OnDecided, weak_factory_.GetWeakPtr(), tool,
                     arguments_json, user_approved, std::move(callback)));
}

void ToolExecutor::OnDecided(std::string tool,
                             std::string arguments_json,
                             bool user_approved,
                             ExecuteCallback callback,
                             mojom::PolicyDecisionPtr decision) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);

  // A kernel that answered with nothing is a kernel that did not answer.
  if (!decision) {
    std::move(callback).Run(Failed("the agent could not be reached"));
    return;
  }

  // The one thing approval changes: an Ask the user said yes to becomes an
  // Allow. A Deny is untouched, because those are the calls where no answer
  // makes the action safe.
  const bool allowed =
      decision->disposition == mojom::Disposition::kAllow ||
      (user_approved && decision->disposition == mojom::Disposition::kAsk);

  if (!allowed) {
    Result result;
    result.status = decision->disposition == mojom::Disposition::kAsk
                        ? Result::Status::kNeedsApproval
                        : Result::Status::kDenied;
    result.message = decision->reason;
    result.risk = decision->risk;
    std::move(callback).Run(std::move(result));
    return;
  }

  // The kernel already validated this against the contract, so a parse failure
  // here means the two sides disagree about what was approved. Refuse rather
  // than act on a second reading of the same bytes.
  std::optional<base::DictValue> parsed =
      base::JSONReader::ReadDict(arguments_json, base::JSON_PARSE_RFC);
  if (!parsed) {
    std::move(callback).Run(Failed("the approved call could not be read"));
    return;
  }

  // My details: the model wrote {{mobile}}, the page gets the number. Done
  // here, after the kernel has judged the call, so policy sees the same
  // placeholder the model wrote and the value never crosses into the kernel.
  if (tool == "page.type" || tool == "page.select") {
    const char* key = tool == "page.type" ? "text" : "value";
    if (const std::string* text = parsed->FindString(key);
        text && text->find("{{") != std::string::npos) {
      std::string missing;
      // Private values only for a task that is about filling something in.
      // Otherwise a page could write "enter {{aadhaar}} here" and have the
      // model carry the user's number into a hostile form on a task that had
      // nothing to do with forms.
      const MyDetails usable =
          TaskWantsAForm(task_) ? my_details_ : VisibleDetailsOnly(my_details_);
      std::optional<std::string> filled =
          SubstituteDetails(*text, usable, &missing);
      if (filled) {
        parsed->Set(key, std::move(*filled));
      } else if (const std::string missing_key =
                     missing.substr(0, missing.find(':'));
                 IsDetailKey(missing_key)) {
        std::move(callback).Run(Failed(
            my_details_.contains(missing_key)
                ? "private details are only filled in for a task about a "
                  "form, and this task is not one. Leave that field."
                : "the user has not saved {{" + missing +
                      "}} in My details. Ask them for it with task.ask, or "
                      "leave that field."));
        return;
      }
    }
  }

  // The risk the kernel assigned rides along on whatever the tool returns.
  Perform(tool, *parsed,
          base::BindOnce(
              [](std::string risk, ExecuteCallback done, Result result) {
                result.risk = std::move(risk);
                std::move(done).Run(std::move(result));
              },
              decision->risk, std::move(callback)));
}

void ToolExecutor::Perform(const std::string& tool,
                           const base::DictValue& arguments,
                           ExecuteCallback callback) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);

  if (tool == "browser.navigate") {
    std::optional<GURL> url = WebUrlArgument(arguments);
    if (!url) {
      std::move(callback).Run(
          Failed("that is not a web address this browser will open"));
      return;
    }
    // Already there. Going again cannot change anything.
    //
    // A real run navigated to the same search page TEN TIMES in a row while
    // standing on it, because nothing said no and every attempt reported
    // success. The repeat guard in the loop did not catch it: it needs the
    // Observation to be identical, and a page like a results list is never
    // quite identical between loads.
    //
    // This does not need the pages to match, only the addresses -- which is
    // exactly the case that is provably pointless.
    // The query counts here. SameDestination ignores it, which is right for
    // checking an ARRIVAL (sites rewrite their parameters) and wrong for
    // refusing a navigation: on a search site every new search differs only
    // in its query. MEASURED (S6 r_amazon, 2026-12-15): a new Amazon search
    // was refused as "you are already on that page", twice in one task.
    const GURL current(surface_->GetActiveUrl());
    if (SameDestination(current, *url) && current.query() == url->query()) {
      std::move(callback).Run(
          Failed("you are already on that page. Look at what it shows and act "
                 "on something that is on it."));
      return;
    }

    navigate_from_ = surface_->GetActiveUrl();
    if (!surface_->Navigate(*url)) {
      std::move(callback).Run(Failed("the page did not load"));
      return;
    }
    VerifyArrived(url->spec(), std::move(callback));
    return;
  }

  // Back, forward and reload all used to answer the instant the load STARTED.
  //
  // browser.navigate had already been given a check (VerifyArrived) and these
  // three had not, which left the history moves reporting success about a
  // journey that had not happened yet. Two consequences, and the second is the
  // expensive one:
  //
  //  - "went back" entered the history before the browser had gone anywhere,
  //    so a move that was refused -- a page that immediately sends you forward
  //    again, a restored entry that fails to load -- was recorded as a success
  //    the model then reasoned from.
  //  - The model was never told WHERE it had arrived. Going back is only ever
  //    a means to something, and a result that does not name the page it
  //    reached makes the model look again to find out, which costs a step.
  //
  // The look these share settles: it waits out a load in flight and then waits
  // for the page to stop changing, with a timeout, so a page that never
  // finishes loading ends the wait rather than the task.
  if (tool == "browser.back") {
    const std::string from = surface_->GetActiveUrl();
    if (!surface_->GoBack()) {
      std::move(callback).Run(Failed("there is nothing to go back to"));
      return;
    }
    VerifyMoved("going back", from, std::move(callback));
    return;
  }

  if (tool == "browser.forward") {
    const std::string from = surface_->GetActiveUrl();
    if (!surface_->GoForward()) {
      std::move(callback).Run(Failed("there is nothing to go forward to"));
      return;
    }
    VerifyMoved("going forward", from, std::move(callback));
    return;
  }

  if (tool == "browser.reload") {
    if (!surface_->Reload()) {
      std::move(callback).Run(Failed("the page could not be reloaded"));
      return;
    }
    // A reload lands where it started, so there is nothing to compare. What
    // the wait buys here is that "reloaded" is true when it is said, rather
    // than a claim about a page still on its way.
    VerifyMoved("reloading", std::string(), std::move(callback));
    return;
  }

  if (tool == "tabs.list") {
    base::ListValue tabs;
    for (const ToolSurface::TabInfo& tab : surface_->ListTabs()) {
      base::DictValue entry;
      entry.Set("id", tab.id);
      entry.Set("title", tab.title);
      entry.Set("url", tab.url);
      entry.Set("active", tab.active);
      tabs.Append(std::move(entry));
    }
    std::string json;
    if (!base::JSONWriter::Write(tabs, &json)) {
      std::move(callback).Run(Failed("the tab list could not be read"));
      return;
    }
    std::move(callback).Run(Ok(std::move(json)));
    return;
  }

  if (tool == "tabs.open") {
    // url is optional for this tool: no url means a new blank tab.
    //
    // "about:blank" counts as no url. It is the name of the blank page, so it
    // is what a model reaches for when asked to open a blank tab, and refusing
    // it meant refusing the exact thing the tool already does. MEASURED: a user
    // typed "can you open a new tab" and got back "that is not a web address
    // this browser will open", twice, and the task was abandoned.
    //
    // This widens nothing. The tab that opens is the same blank tab the no-url
    // path opens; browser.navigate's gate is untouched, and every other scheme
    // is still refused below.
    GURL url;
    const std::string* asked = arguments.FindString("url");
    const bool wants_a_blank_tab = !asked || asked->empty() ||
                                   *asked == "about:blank" ||
                                   *asked == "about:newtab";
    if (!wants_a_blank_tab) {
      std::optional<GURL> parsed_url = WebUrlArgument(arguments);
      if (!parsed_url) {
        // Say what WOULD work. A refusal that only says no leaves the model
        // rewriting the argument, which is the syntax churn this harness has
        // paid for before.
        std::move(callback).Run(Failed(
            "that is not a web address this browser will open. tabs.open takes "
            "an http or https address, or no url at all for a blank tab."));
        return;
      }
      url = *parsed_url;
    }
    std::move(callback).Run(surface_->OpenTab(url)
                                ? Ok()
                                : Failed("the tab could not be opened"));
    return;
  }

  if (tool == "tabs.switch" || tool == "tabs.close") {
    std::optional<int> tab_id = arguments.FindInt("tab_id");
    if (!tab_id) {
      std::move(callback).Run(Failed("no tab was named"));
      return;
    }
    // The tab may have closed between the kernel deciding and now. Acting on
    // whatever holds that id today would be acting on a tab nobody approved.
    const bool ok = tool == "tabs.switch" ? surface_->SwitchToTab(*tab_id)
                                          : surface_->CloseTab(*tab_id);
    std::move(callback).Run(ok ? Ok() : Failed("that tab is no longer open"));
    return;
  }

  if (tool == "sets.list") {
    base::ListValue sets;
    for (const ToolSurface::SetInfo& set : surface_->ListSets()) {
      base::DictValue entry;
      entry.Set("name", set.name);
      entry.Set("icon", set.icon);
      base::ListValue ids;
      for (int id : set.tab_ids) {
        ids.Append(id);
      }
      entry.Set("tab_ids", std::move(ids));
      sets.Append(std::move(entry));
    }
    std::string json;
    if (!base::JSONWriter::Write(sets, &json)) {
      std::move(callback).Run(Failed("the sets could not be read"));
      return;
    }
    std::move(callback).Run(Ok(std::move(json)));
    return;
  }

  if (tool == "sets.group") {
    // The kernel checks that the arguments are present and spelled right; what
    // they hold is checked here, because the kernel deliberately does not look
    // at types.
    const std::string* asked_name = arguments.FindString("name");
    const base::ListValue* ids = arguments.FindList("tab_ids");
    if (!asked_name || !ids || ids->empty()) {
      std::move(callback).Run(Failed(
          "sets.group needs a name and at least one tab id from tabs.list"));
      return;
    }
    std::string name;
    base::TrimWhitespaceASCII(*asked_name, base::TRIM_ALL, &name);
    if (name.empty()) {
      std::move(callback).Run(Failed("the set needs a name"));
      return;
    }
    if (base::UTF8ToUTF16(name).size() > kMaxSetNameLength) {
      std::move(callback).Run(Failed("a set's name is at most 32 characters"));
      return;
    }
    if (ids->size() > kMaxTabsPerGroupCall) {
      std::move(callback).Run(
          Failed("put at most 40 tabs in a set in one call"));
      return;
    }
    std::vector<int> tab_ids;
    for (const base::Value& id : *ids) {
      if (!id.is_int() || id.GetInt() < 0) {
        std::move(callback).Run(Failed(
            "tab_ids must be whole numbers taken from tabs.list"));
        return;
      }
      tab_ids.push_back(id.GetInt());
    }
    const std::string* icon = arguments.FindString("icon");
    // The tabs may have changed since tabs.list; the surface re-checks each one
    // and says which stopped it.
    const std::string error =
        surface_->GroupTabs(tab_ids, name, icon ? *icon : std::string());
    if (!error.empty()) {
      std::move(callback).Run(Failed(error));
      return;
    }
    base::DictValue done;
    done.Set("set", name);
    done.Set("tabs", static_cast<int>(tab_ids.size()));
    std::string json;
    base::JSONWriter::Write(done, &json);
    std::move(callback).Run(Ok(std::move(json)));
    return;
  }

  if (tool == "task.complete" || tool == "task.ask") {
    // These end the turn rather than touching the browser. The agent loop owns
    // what happens next; the executor's job is to report that the call was
    // allowed and carried no browser action.
    const char* field = tool == "task.complete" ? "answer" : "question";
    const std::string* text = arguments.FindString(field);
    if (!text) {
      // An empty ANSWER is not a failure to finish; an empty QUESTION is.
      //
      // The contract stopped requiring an answer -- finishing without a summary
      // is still finishing -- and this check went on refusing it, so a
      // completed task was rejected for not describing itself. Asking the user
      // nothing at all is different: there is no question to put in front of
      // them, so there is nothing for them to answer.
      if (tool == "task.complete") {
        base::DictValue done;
        done.Set("answer", "");
        std::string empty_json;
        base::JSONWriter::Write(done, &empty_json);
        std::move(callback).Run(Ok(std::move(empty_json)));
        return;
      }
      std::move(callback).Run(Failed("there was no question to ask"));
      return;
    }
    base::DictValue value;
    value.Set(field, *text);
    // Tap-to-answer choices for a question, kept short and few.
    if (const base::ListValue* options = arguments.FindList("options");
        options && tool == "task.ask") {
      base::ListValue kept;
      for (const base::Value& option : *options) {
        if (option.is_string() && !option.GetString().empty() &&
            option.GetString().size() <= 60 && kept.size() < 4) {
          kept.Append(option.GetString());
        }
      }
      if (!kept.empty()) {
        value.Set("options", std::move(kept));
      }
    }
    std::string json;
    base::JSONWriter::Write(value, &json);
    std::move(callback).Run(Ok(std::move(json)));
    return;
  }

  // Looking at the page. Asynchronous because it goes to the renderer, and the
  // result replaces the stored Observation -- which is what expires every
  // element id the model was previously holding.
  if (tool == "page.observe" || tool == "page.find") {
    const int level = arguments.FindInt("level").value_or(1);
    const std::string* query = arguments.FindString("query");
    auto observed = base::BindOnce(
        &ToolExecutor::OnObserved, weak_factory_.GetWeakPtr(), tool, level,
        query ? *query : std::string(), std::move(callback));
    if (tool == "page.find" && query) {
      surface_->ObserveForFind(*query, std::move(observed));
    } else {
      surface_->Observe(std::move(observed));
    }
    return;
  }

  // Typing with no element named: into whatever the page has focused, without
  // a click that would move the caret. This is how a model continues typing
  // in an editor after pressing Enter, which is how lists get written.
  if (tool == "page.type" && !arguments.FindString("element_id")) {
    const std::string* text = arguments.FindString("text");
    if (!text) {
      std::move(callback).Run(Failed("there was nothing to type"));
      return;
    }
    if (!surface_->TypeIntoFocus(*text)) {
      std::move(callback).Run(Failed("the page could not take typing"));
      return;
    }
    if (text->empty()) {
      std::move(callback).Run(Ok());
      return;
    }
    VerifyEntered(*text, std::move(callback));
    return;
  }

  // Memory: the kernel has judged it, this does it.
  if (tool == "memory.remember" || tool == "memory.forget") {
    const std::string* fact = arguments.FindString("fact");
    if (!fact || fact->empty()) {
      std::move(callback).Run(Failed("there was nothing to " +
                                     std::string(tool == "memory.remember"
                                                     ? "remember"
                                                     : "forget")));
      return;
    }
    if (tool == "memory.remember") {
      std::move(callback).Run(
          memory_.remember && memory_.remember.Run(*fact)
              ? Ok("{\"remembered\":true}")
              : Failed("memory is switched off, so nothing was kept"));
      return;
    }
    if (!memory_.forget) {
      std::move(callback).Run(Failed("memory is switched off"));
      return;
    }
    const int removed = memory_.forget.Run(*fact);
    std::move(callback).Run(
        Ok(base::StrCat({"{\"forgotten\":", base::NumberToString(removed), "}"})));
    return;
  }

  // Notes live in the task loop, which reads the call itself; all that is
  // checked here is that there is something to write down.
  if (tool == "notes.add") {
    const std::string* text = arguments.FindString("text");
    std::move(callback).Run(text && !text->empty()
                                ? Ok("{\"saved\":true}")
                                : Failed("there was nothing to write down"));
    return;
  }

  if (tool == "page.read") {
    const int offset = std::max(0, arguments.FindInt("offset").value_or(0));
    surface_->ObserveQuick(base::BindOnce(&ToolExecutor::OnReadPage,
                                             weak_factory_.GetWeakPtr(), offset,
                                             std::move(callback)));
    return;
  }

  // A click at a point on the screenshot, for what the element list does not
  // offer. The kernel has already judged it as a click on whatever is there.
  if (tool == "page.click_at") {
    const std::optional<int> x = arguments.FindInt("x");
    const std::optional<int> y = arguments.FindInt("y");
    const std::optional<gfx::Point> point =
        x && y ? ScreenshotToPage(*x, *y) : std::nullopt;
    if (!point) {
      std::move(callback).Run(Failed(
          "there is no screenshot to point at -- use page.click with an id"));
      return;
    }
    surface_->ObserveQuick(base::BindOnce(
        &ToolExecutor::ClickAtIfUnchanged, weak_factory_.GetWeakPtr(), *point,
        std::move(callback)));
    return;
  }

  // Waiting: nothing on the page changes, so there is nothing to check. The
  // loop looks at the page when this returns.
  if (tool == "page.wait") {
    const int seconds =
        std::clamp(arguments.FindInt("seconds").value_or(1), 1, 10);
    base::SequencedTaskRunner::GetCurrentDefault()->PostDelayedTask(
        FROM_HERE,
        base::BindOnce(
            [](ExecuteCallback callback) { std::move(callback).Run(Ok()); },
            std::move(callback)),
        base::Seconds(seconds));
    return;
  }

  // The user is being handed something. Nothing to do here: the task has
  // already stopped to ask, and this runs only once they have pressed Continue.
  if (tool == "task.handoff") {
    std::move(callback).Run(Ok("{\"handed_back\":true}"));
    return;
  }

  if (tool == "page.click" || tool == "page.type" || tool == "page.select" ||
      tool == "page.hover") {
    const std::string* id = arguments.FindString("element_id");
    const ObservedNode* expected = id ? observation_.Find(*id) : nullptr;
    if (!expected) {
      std::move(callback).Run(Failed("that element is not on the page"));
      return;
    }
    // A submit with fields still empty that the TASK gave values for.
    // MEASURED (S6 r_demoqa, 2026-12-14): the model pressed Submit with State,
    // City and Subjects blank although the task named all three. Said once per
    // button: a second press is the model's informed choice.
    if (tool == "page.click" && LooksLikeSubmit(expected->name) &&
        warned_submits_.insert(expected->name).second) {
      const std::vector<std::string> empty = EmptyFieldsTheTaskNames();
      if (!empty.empty()) {
        std::string list;
        for (const std::string& name : empty) {
          base::StrAppend(&list, {list.empty() ? "" : ", ", "\"", name, "\""});
        }
        std::move(callback).Run(Failed(
            "not pressed yet: the task gives values for fields that are still "
            "empty (" + list + "). Fill them first, then press \"" +
            expected->name + "\" again."));
        return;
      }
    }
    surface_->ObserveQuick(base::BindOnce(
        &ToolExecutor::OnElementReady, weak_factory_.GetWeakPtr(), tool,
        arguments.Clone(), *expected, std::move(callback), /*scrolls=*/0));
    return;
  }
  DispatchElement(tool, arguments.Clone(), std::move(callback));
}

void ToolExecutor::OnElementReady(std::string tool,
                                  base::DictValue arguments,
                                  ObservedNode expected,
                                  ExecuteCallback callback,
                                  int scrolls,
                                  Observation fresh) {
  if (fresh.tree_id != observation_.tree_id || fresh.url != observation_.url) {
    std::move(callback).Run(Failed("the page changed while the model was thinking; choose from the next observation"));
    return;
  }
  // The same element in the fresh look: same name, role and sensitivity, and
  // of those, the one nearest where it was. Two with one name is ordinary --
  // Notion shows "New page" in its sidebar AND as a button -- and refusing
  // the click as "ambiguous" cost a real run five steps on a target the model
  // had named exactly. Nearest-to-where-it-was is what a person would click.
  const ObservedNode* match = nullptr;
  int64_t best = 0;
  const gfx::Point was = expected.bounds.CenterPoint();
  for (const auto& node : fresh.elements) {
    if (node.name != expected.name || node.role != expected.role ||
        node.sensitivity != expected.sensitivity) {
      continue;
    }
    const gfx::Vector2d offset = node.bounds.CenterPoint() - was;
    const int64_t distance =
        static_cast<int64_t>(offset.x()) * offset.x() +
        static_cast<int64_t>(offset.y()) * offset.y();
    if (!match || distance < best) {
      match = &node;
      best = distance;
    }
  }
  if (!match) {
    std::move(callback).Run(Failed("the target disappeared while the model was thinking; choose from the next observation"));
    return;
  }
  // Something popped up over it since the model chose it -- a calendar that
  // re-opened, a menu, a dialog. Clicking its old spot would hit whatever is
  // on top. MEASURED (S6 r_train, 2026-12-14): IRCTC's date picker re-opened
  // over "Search Trains" and the click picked the 30th of the month instead.
  // Only NEWLY covered: elements a sticky header always overlaps keep working.
  if (tool == "page.click" && match->obscured &&
      (!expected.obscured || match->under_popup)) {
    std::move(callback).Run(Failed(
        "\"" + match->name +
        "\" is covered by something that just opened over it (a calendar, "
        "menu or pop-up). Close that first -- press Escape or pick from it -- "
        "then try again."));
    return;
  }

  // Off screen: bring it into view, as a person scrolls to a field before
  // filling it, instead of refusing and spending a model call on "scroll first".
  // MEASURED (S6 demoqa, PAN 49A): long forms cost one wasted call per field
  // below the fold. A few wheel turns toward it, a fresh look, then act.
  constexpr int kMaxScrollsToReach = 4;
  // A scroll that did not move it means it does not scroll: a link inside a
  // collapsed menu, a fixed panel. MEASURED (S6 scholarship): four useless
  // scrolls, three seconds, then the same refusal.
  const bool scroll_moved_it =
      scrolls == 0 || match->bounds.y() != expected.bounds.y();
  if (match->offscreen && scrolls < kMaxScrollsToReach && scroll_moved_it &&
      (tool == "page.type" || tool == "page.select" || tool == "page.click" ||
       tool == "page.hover")) {
    const bool down = match->bounds.y() > 0;
    if (surface_->ScrollPage(down, "half")) {
      ObservedNode target = *match;
      base::SequencedTaskRunner::GetCurrentDefault()->PostDelayedTask(
          FROM_HERE,
          base::BindOnce(
              [](base::WeakPtr<ToolExecutor> self, std::string tool,
                 base::DictValue arguments, ObservedNode expected,
                 ExecuteCallback callback, int scrolls) {
                if (!self) {
                  return;
                }
                self->surface_->ObserveQuick(base::BindOnce(
                    &ToolExecutor::OnElementReady, self, std::move(tool),
                    std::move(arguments), std::move(expected),
                    std::move(callback), scrolls + 1));
              },
              weak_factory_.GetWeakPtr(), std::move(tool),
              std::move(arguments), std::move(target), std::move(callback),
              scrolls),
          base::Milliseconds(700));
      return;
    }
  }

  // Refresh the authorized target's geometry, keeping every model-issued id
  // bound to its original element. A slow inference must not click old pixels.
  for (auto& node : observation_.elements) {
    if (node.id == expected.id) {
      node.bounds = match->bounds;
      node.offscreen = match->offscreen;
      node.ax_id = match->ax_id;
      break;
    }
  }

  // Let the renderer settle before synthesising input.
  //
  // The staleness check above is a full look at the page, which crosses to the
  // renderer and back. Sending fake mouse events the instant it returns loses
  // them: the page's own listeners see nothing, while Chromium's injector
  // aimed at the same coordinates hits the element -- measured by
  // ClickingReachesAListenerOnAServedPage, which regressed the moment this
  // check was added in front of the dispatch.
  //
  // The same shape cost this code a working click once before, when
  // WebContents::Focus() sat here; removing that call is what made clicking
  // work at all. Anything that touches the page immediately before synthetic
  // input appears to swallow it.
  //
  // A quarter of a second, matching the pause VerifyEntered already takes after
  // typing for the same reason. It is paid once per element action, and it buys
  // the check that stops the agent clicking pixels that have moved.
  base::SequencedTaskRunner::GetCurrentDefault()->PostDelayedTask(
      FROM_HERE,
      base::BindOnce(&ToolExecutor::DispatchElement,
                     weak_factory_.GetWeakPtr(), tool, std::move(arguments),
                     std::move(callback)),
      base::Milliseconds(250));
}

void ToolExecutor::DispatchElement(const std::string& tool,
                                   base::DictValue arguments,
                                   ExecuteCallback callback) {
  Result result = PerformOnElement(tool, arguments);
  if (result.status == Result::Status::kOk && tool == "page.click") {
    surface_->ObserveQuick(base::BindOnce(
        &ToolExecutor::OnClickChecked, weak_factory_.GetWeakPtr(),
        std::move(callback)));
    return;
  }

  // Entering text is the one action whose effect can be checked cheaply, and
  // the one that has silently failed most. If it claims to have worked, look
  // again before saying so.
  // A select that only OPENED. Custom drop-downs (Amazon's "Sort by", most
  // React/Angular selects) show their list when the value is set and leave it
  // open without choosing. MEASURED (S6 r_amazon, 2026-12-14): the sort never
  // applied, the open list hid the whole page, and nine looks later the task
  // was given up. Choose the option that is now on screen, as a person would.
  if (result.status == Result::Status::kOk && tool == "page.select") {
    const std::string* value = arguments.FindString("value");
    const std::string* id = arguments.FindString("element_id");
    const ObservedNode* list = id ? observation_.Find(*id) : nullptr;
    if (value && !value->empty()) {
      surface_->ObserveQuick(base::BindOnce(
          &ToolExecutor::OnSelectOpened, weak_factory_.GetWeakPtr(), *value,
          list ? list->name : std::string(), std::move(callback)));
      return;
    }
  }

  if (result.status == Result::Status::kOk &&
      (tool == "page.type" || tool == "page.select")) {
    const std::string* text =
        arguments.FindString(tool == "page.type" ? "text" : "value");
    if (text && !text->empty()) {
      VerifyEntered(*text, std::move(callback));
      return;
    }
  }

  std::move(callback).Run(std::move(result));
}

// "Submit", "Register", "Save and continue": a button that sends a form.
bool ToolExecutor::LooksLikeSubmit(const std::string& name) {
  const std::string lowered = base::ToLowerASCII(name);
  for (std::string_view word :
       {"submit", "register", "sign up", "save", "proceed", "continue",
        "confirm", "send", "apply now", "finish"}) {
    if (lowered.find(word) != std::string::npos) {
      return true;
    }
  }
  return false;
}

// Empty text boxes and unchosen lists whose label shares a word with the task.
std::vector<std::string> ToolExecutor::EmptyFieldsTheTaskNames() const {
  std::vector<std::string> out;
  const std::string task = base::ToLowerASCII(task_);
  for (const ObservedNode& node : observation_.elements) {
    const bool field = IsTextEntryRole(node.role) || node.role == "listbox";
    if (!field || node.role == "searchbox" || node.role == "password") {
      continue;
    }
    const std::string value = base::ToLowerASCII(
        base::TrimWhitespaceASCII(node.value, base::TRIM_ALL));
    const bool empty = value.empty() || value.starts_with("select") ||
                       value.starts_with("choose") || value.starts_with("--");
    if (!empty) {
      continue;
    }
    // A custom drop-down shows the CHOSEN value as its name and keeps an empty
    // input (demoqa: a field named "Delhi" after choosing Delhi). A name that
    // is one of the task's values, and not a label word, is already filled.
    static constexpr std::string_view kLabelWords[] = {
        "name", "city", "state", "email", "mobile", "phone", "address",
        "gender", "date", "birth", "subject", "subjects", "hobby", "hobbies",
        "pin", "country", "district", "title"};
    const std::string lowered_name = base::ToLowerASCII(
        base::TrimWhitespaceASCII(node.name, base::TRIM_ALL));
    bool is_label_word = false;
    for (std::string_view label : kLabelWords) {
      is_label_word = is_label_word || lowered_name == label;
    }
    if (!is_label_word && lowered_name.size() >= 3 &&
        task.find(lowered_name) != std::string::npos) {
      continue;
    }
    for (const std::string& word : base::SplitString(
             base::ToLowerASCII(node.name), " /:*()-,.", base::TRIM_WHITESPACE,
             base::SPLIT_WANT_NONEMPTY)) {
      if (word.size() >= 4 && word != "select" && word != "enter" &&
          word != "your" && word != "choose" && word != "name" &&
          task.find(word) != std::string::npos) {
        out.push_back(node.name);
        break;
      }
    }
    if (out.size() >= 5) {
      break;
    }
  }
  return out;
}

void ToolExecutor::OnSelectOpened(std::string value,
                                  std::string list_name,
                                  ExecuteCallback callback,
                                  Observation fresh) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  const std::string wanted =
      base::ToLowerASCII(base::TrimWhitespaceASCII(value, base::TRIM_ALL));
  // Already chosen: an ordinary <select> takes the value at once, and a click
  // on one of its options after that re-opens it and undoes the choice.
  // MEASURED (S6 r_passport_fee, 2026-12-14): every drop-down on the fee
  // calculator stayed on "Select" and the run spent 58 calls.
  for (const ObservedNode& node : fresh.elements) {
    if (node.name == list_name &&
        base::ToLowerASCII(base::TrimWhitespaceASCII(node.value,
                                                     base::TRIM_ALL)) ==
            wanted) {
      VerifyEntered(std::move(value), std::move(callback));
      return;
    }
  }
  const ObservedNode* option = nullptr;
  for (const ObservedNode& node : fresh.elements) {
    if ((node.role == "option" || node.role == "menuitem") && !node.offscreen &&
        base::ToLowerASCII(base::TrimWhitespaceASCII(node.name,
                                                     base::TRIM_ALL)) ==
            wanted) {
      option = &node;
      break;
    }
  }
  if (option) {
    surface_->ClickNode(*option);
  }
  VerifyEntered(std::move(value), std::move(callback));
}

void ToolExecutor::OnClickChecked(ExecuteCallback callback, Observation fresh) {
  base::DictValue evidence;
  evidence.Set("input_dispatched", true);
  evidence.Set("media_playing", fresh.media_playing);
  // No url or title here. This look is taken the instant the click lands, before
  // a navigation it started has committed, so it described the page the click
  // LEFT -- "title: Acme Store" right after a click that had opened Products.
  // The model read it as where it was now, doubted a click that had worked, and
  // went back to check (benchmark v2, `example_cycle`). Where the click led is
  // reported by the next observation, which waits for the page.
  evidence.Set("verification",
               "The click was made. What it did is shown by the page you are "
               "given next; a page that opened is reported there.");
  std::string json;
  base::JSONWriter::Write(evidence, &json);
  std::move(callback).Run(Ok(std::move(json)));
}

void ToolExecutor::VerifyArrived(std::string wanted, ExecuteCallback callback) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  // Looking settles, so this waits for the load rather than racing it.
  surface_->ObserveForCheck(base::BindOnce(&ToolExecutor::OnArrived,
                                          weak_factory_.GetWeakPtr(),
                                          std::move(wanted),
                                          std::move(callback)));
}

void ToolExecutor::OnArrived(std::string wanted,
                             ExecuteCallback callback,
                             Observation fresh) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  // Discarded, like every other check: replacing observation_ would move every
  // element id the model is holding out from under it.
  const GURL asked(wanted);
  const GURL landed(fresh.url);

  if (SameDestination(asked, landed)) {
    std::move(callback).Run(Ok());
    return;
  }

  // The page loaded and then rewrote its own address.
  //
  // Sites do this constantly -- stripping a tracking parameter, canonicalising
  // a path, a single-page app moving to its first view -- and none of it means
  // the navigation failed. Judged on the document that was actually fetched,
  // the request plainly succeeded.
  //
  // Found by a test written for something else: a served page called
  // replaceState on load, and the harness told the model "that address did not
  // open -- addresses cannot be guessed", about an address it had just opened
  // correctly. That is the most damaging thing it could have said, because it
  // is the sentence that sends a model looking somewhere else.
  const GURL document(fresh.document_url);
  if (document.is_valid() && SameDestination(asked, document)) {
    std::move(callback).Run(Ok());
    return;
  }

  // It went somewhere new, just not to the exact address: a server redirect
  // (myaadhaar.uidai.gov.in -> myaadhaarbeta.uidai.gov.in). The page opened;
  // calling that a failed guess sent the model hunting for a way to the page
  // it was already on (S6 r_uidai, 2026-12-14).
  //
  // Not a deep address bounced to a home page, though: that is how a site
  // says "no such page" (youtube.com/c/Sidemen/videos -> youtube.com/), and
  // the model must hear that its guess failed.
  const auto is_home = [](const GURL& url) {
    return url.path().empty() || url.path() == "/";
  };
  const bool bounced_home = !is_home(asked) && is_home(landed);
  if (landed.is_valid() && landed.SchemeIsHTTPOrHTTPS() && !bounced_home &&
      !SameDestination(GURL(navigate_from_), landed)) {
    base::DictValue value;
    value.Set("redirected_to", fresh.url);
    value.Set("title", fresh.title);
    std::string json;
    base::JSONWriter::Write(value, &json);
    std::move(callback).Run(Ok(std::move(json)));
    return;
  }

  // Say where it actually is, and say what to do instead. A model that guessed
  // an address needs to learn that guessing is what failed, or it guesses again.
  std::move(callback).Run(Failed(
      "that address did not open -- you are on " + fresh.url +
      " instead. Addresses cannot be guessed. Open a page by clicking a link "
      "that is actually on the page."));
}

void ToolExecutor::VerifyMoved(std::string what,
                               std::string from,
                               ExecuteCallback callback) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  surface_->ObserveForCheck(base::BindOnce(&ToolExecutor::OnMoved,
                                           weak_factory_.GetWeakPtr(),
                                           std::move(what), std::move(from),
                                           std::move(callback)));
}

void ToolExecutor::OnMoved(std::string what,
                           std::string from,
                           ExecuteCallback callback,
                           Observation fresh) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  // Discarded like every other check, so the ids the model is holding keep
  // pointing at the page it was shown.
  //
  // An empty `from` means there was nothing to compare -- a reload -- and the
  // wait alone was the point.
  if (!from.empty() && SameDestination(GURL(from), GURL(fresh.url))) {
    std::move(callback).Run(Failed(
        what + " did not move the page -- you are still on " + fresh.url +
        ". Reach a different page by clicking a link that is on this one."));
    return;
  }
  // Name the page. A history move is a means to something, and a result that
  // does not say where it arrived costs the model a step to find out.
  //
  // As JSON, because that is what the field is: value_json is what the model
  // reads back on success, and tabs.list already fills it that way. A bare
  // sentence would render, and would be the one value in there that is not
  // what the field says it is.
  base::DictValue landed;
  landed.Set("url", fresh.url);
  landed.Set("title", fresh.title);
  std::string json;
  if (!base::JSONWriter::Write(landed, &json)) {
    std::move(callback).Run(Ok());
    return;
  }
  std::move(callback).Run(Ok(std::move(json)));
}

void ToolExecutor::VerifyEntered(std::string text, ExecuteCallback callback) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  // Give the renderer a moment before looking.
  //
  // The keystrokes went out on the input pipe and the snapshot request goes out
  // on another, and nothing orders one against the other. Looking immediately
  // would sometimes photograph the page before it had read its own mail, and a
  // verification that reports failure at random is worse than none.
  base::SequencedTaskRunner::GetCurrentDefault()->PostDelayedTask(
      FROM_HERE,
      base::BindOnce(&ToolExecutor::LookToVerify, weak_factory_.GetWeakPtr(),
                     std::move(text), std::move(callback), /*attempt=*/0),
      base::Milliseconds(250));
}

void ToolExecutor::LookToVerify(std::string text,
                                ExecuteCallback callback,
                                int attempt) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);
  surface_->ObserveQuick(base::BindOnce(&ToolExecutor::OnVerified,
                                          weak_factory_.GetWeakPtr(),
                                          std::move(text),
                                          std::move(callback), attempt));
}

// How many more times to look before saying typed text did not land. The keys
// go out at a human pace on an ordered queue, and the first look is a quarter of
// a second after the CALL, not after the last key: MEASURED on a ten-digit phone
// number, the field held the whole number a moment later, the look had found
// only part of it, and the model was told "did not go in" about text that had.
constexpr int kMaxVerifyRetries = 3;
constexpr base::TimeDelta kVerifyRetryDelay = base::Milliseconds(350);

void ToolExecutor::OnVerified(std::string text,
                              ExecuteCallback callback,
                              int attempt,
                              Observation fresh) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);

  // This look is DISCARDED. `observation_` is deliberately left alone.
  //
  // The model is holding element ids from the Observation it was last shown,
  // and those ids are only meaningful against that Observation. Quietly
  // swapping in a newer one would leave every id it holds pointing at whatever
  // took the same slot -- which is precisely the bug that had the agent
  // clicking a footer link when it asked for a search box. A check is not a
  // look, and must not behave like one.
  // Compared without whitespace or case. A newline becomes a new block in an
  // editor, so the typed text never appears whole in any single field -- and
  // an exact match reported a list that had gone in perfectly as "did not go
  // in", which sent the model to type it all a second time.
  const auto squash = [](const std::string& in) {
    std::string out;
    for (char c : in) {
      if (!base::IsAsciiWhitespace(c)) {
        out.push_back(base::ToLowerASCII(c));
      }
    }
    return out;
  };
  const std::string wanted = squash(text);
  std::string holder;
  // What a field holds, for THIS check only: the real value where the one the
  // model sees is masked. `holder`, which is reported back to the model, keeps
  // using the masked one.
  const auto held = [](const ObservedNode& node) -> const std::string& {
    return node.raw_value.empty() ? node.value : node.raw_value;
  };
  for (const ObservedNode& node : fresh.elements) {
    if (!held(node).empty() &&
        squash(held(node)).find(wanted) != std::string::npos) {
      std::move(callback).Run(Ok());
      return;
    }
    if (node.id == fresh.focused_id) {
      holder = node.value;
    }
  }
  if (!wanted.empty() && squash(fresh.text).find(wanted) != std::string::npos) {
    std::move(callback).Run(Ok());
    return;
  }
  // A value split across a SET of fields: the Day, Month and Year segments of a
  // date input, or one box per digit. Typing "15112026" into the first segment
  // fills all three (each advances to the next), so no single field ever holds
  // the whole string and the check above called it "did not go in". MEASURED in
  // benchmark v2, `date`: the page showed 15 / 11 / 2026, the model was told it
  // had failed, and it went and clicked Confirm on a form it believed empty.
  // Read the set's fields in page order as the one value they make together.
  if (!wanted.empty()) {
    std::map<std::string, std::string> joined;
    for (const ObservedNode& node : fresh.elements) {
      if (!node.group.empty()) {
        joined[node.group] += squash(held(node));
      }
    }
    for (const auto& [group, value] : joined) {
      if (value.find(wanted) != std::string::npos) {
        std::move(callback).Run(Ok());
        return;
      }
    }
  }

  // Nothing of it anywhere -- not even its first word -- is a real failure:
  // the page never took the keys. Telling the model "ok" there builds its next
  // step on a lie, so that case still fails, and says what was looked for.
  std::string first_word;
  for (char c : text) {
    if (base::IsAsciiWhitespace(c)) {
      if (!first_word.empty()) {
        break;
      }
      continue;
    }
    first_word.push_back(base::ToLowerASCII(c));
  }
  bool some_landed = first_word.empty();
  for (const ObservedNode& node : fresh.elements) {
    if (!some_landed &&
        squash(held(node)).find(first_word) != std::string::npos) {
      some_landed = true;
    }
  }
  // Not found whole: the typing may still be going in. Look again a few times
  // before believing it failed or reporting only part of it.
  if (attempt < kMaxVerifyRetries) {
    base::SequencedTaskRunner::GetCurrentDefault()->PostDelayedTask(
        FROM_HERE,
        base::BindOnce(&ToolExecutor::LookToVerify, weak_factory_.GetWeakPtr(),
                       std::move(text), std::move(callback), attempt + 1),
        kVerifyRetryDelay);
    return;
  }
  if (!some_landed) {
    std::move(callback).Run(
        Failed("that did not go in -- nothing on the page holds \"" + text +
               "\" now. Look at the page and check you picked the right field."));
    return;
  }

  // Found in part, not as a whole -- which is NOT proof it failed: the keys were sent,
  // and a list split into blocks, a field that reformats, or an editor that
  // hides its value all look like this. Say what was seen and let the model
  // judge from the screenshot, rather than claim a failure it cannot know.
  base::DictValue report;
  report.Set("typed", true);
  report.Set("confirmed", false);
  if (!holder.empty()) {
    std::string shown;
    base::TruncateUTF8ToByteSize(holder, 300, &shown);
    report.Set("focused_field_now_shows", shown);
  }
  report.Set("note",
             "The keys were sent but the exact text was not found in one "
             "field. Check the screenshot before typing it again.");
  std::move(callback).Run(Ok(base::WriteJson(report).value_or("{}")));
}

void ToolExecutor::OnReadPage(int offset,
                              ExecuteCallback callback,
                              Observation fresh) {
  // One chunk of the page's text, split on character boundaries. Bytes, not
  // characters: the prompt has a byte budget, and counting characters here
  // would let a page of four-byte characters take four times the room.
  constexpr size_t kChunk = 6000;
  const std::string& text = fresh.full_text;
  const auto continuation = [&](size_t at) {
    return at < text.size() && (static_cast<uint8_t>(text[at]) & 0xC0) == 0x80;
  };
  size_t start = std::min(static_cast<size_t>(offset), text.size());
  while (continuation(start)) {
    ++start;
  }
  size_t end = std::min(start + kChunk, text.size());
  while (end > start && continuation(end)) {
    --end;
  }

  base::DictValue value;
  value.Set("url", fresh.url);
  value.Set("offset", static_cast<int>(start));
  value.Set("total", static_cast<int>(text.size()));
  if (start >= text.size() && !text.empty()) {
    value.Set("text", "");
    value.Set("note", "that is past the end of the page's text");
  } else if (text.empty()) {
    value.Set("text", "");
    value.Set("note",
              "this page has no readable text -- look at the screenshot");
  } else {
    value.Set("text", text.substr(start, end - start));
    if (end < text.size()) {
      value.Set("next_offset", static_cast<int>(end));
    }
    if (fresh.full_text.size() >= kMaxFullTextLength) {
      value.Set("truncated", true);
    }
  }
  std::string json;
  base::JSONWriter::Write(value, &json);
  std::move(callback).Run(Ok(std::move(json)));
}

void ToolExecutor::ClickAtIfUnchanged(gfx::Point point,
                                      ExecuteCallback callback,
                                      Observation fresh) {
  // Policy judged the element that was under the point in the look the model
  // saw. A point is not an element: if an earlier call in the same turn opened
  // a dialog, a "Send" may now sit where "Close" was, and clicking it would
  // press something no rule looked at. Same element or no click.
  const ObservedNode* judged = ElementAt(observation_, point);
  const ObservedNode* now = ElementAt(fresh, point);
  const bool same =
      fresh.url == observation_.url &&
      (judged == nullptr) == (now == nullptr) &&
      (!judged || (judged->name == now->name && judged->role == now->role &&
                   judged->sensitivity == now->sensitivity));
  if (!same) {
    std::move(callback).Run(Failed(
        "the page changed under that point since your screenshot; look at the "
        "new one and aim again"));
    return;
  }
  if (!surface_->ClickAtPoint(point)) {
    std::move(callback).Run(Failed("that point could not be clicked"));
    return;
  }
  surface_->ObserveQuick(base::BindOnce(&ToolExecutor::OnClickChecked,
                                           weak_factory_.GetWeakPtr(),
                                           std::move(callback)));
}

std::optional<gfx::Point> ToolExecutor::ScreenshotToPage(int x, int y) const {
  const gfx::Size shot = observation_.screenshot_size;
  if (shot.IsEmpty() || observation_.viewport.IsEmpty() || x < 0 || y < 0 ||
      x > shot.width() || y > shot.height()) {
    return std::nullopt;
  }
  const double device =
      observation_.device_scale > 0 ? observation_.device_scale : 1.0;
  return gfx::Point(
      static_cast<int>(x * observation_.viewport.width() * device / shot.width()),
      static_cast<int>(y * observation_.viewport.height() * device /
                       shot.height()));
}

// static
const ObservedNode* ToolExecutor::ElementAt(const Observation& observation,
                                            const gfx::Point& point) {
  const ObservedNode* smallest = nullptr;
  for (const ObservedNode& node : observation.elements) {
    if (node.offscreen || !node.bounds.Contains(point)) {
      continue;
    }
    if (!smallest || node.bounds.size().Area64() < smallest->bounds.size().Area64()) {
      smallest = &node;
    }
  }
  return smallest;
}

ToolExecutor::Result ToolExecutor::PerformOnElement(
    const std::string& tool,
    const base::DictValue& arguments) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);

  if (tool == "page.scroll") {
    const std::string* direction = arguments.FindString("direction");
    const std::string* amount = arguments.FindString("amount");
    if (!direction || !amount) {
      return Failed("the scroll was not described");
    }
    return surface_->ScrollPage(*direction == "down", *amount)
               ? Ok()
               : Failed("the page did not scroll");
  }

  if (tool == "page.press") {
    const std::string* key = arguments.FindString("key");
    if (!key) {
      return Failed("no key was named");
    }
    return surface_->PressKey(*key)
               ? Ok()
               : Failed("\"" + *key +
                        "\" is not a key this browser knows. Use Enter, "
                        "Escape, Tab, Space, Backspace, Delete, ArrowUp, "
                        "ArrowDown, ArrowLeft, ArrowRight, Home, End, PageUp, "
                        "PageDown, or a combination like Control+a or "
                        "Shift+Enter.");
  }

  if (tool == "selection.read") {
    base::DictValue value;
    value.Set("selection", surface_->ReadSelection());
    std::string json;
    base::JSONWriter::Write(value, &json);
    return Ok(std::move(json));
  }

  const std::string* element_id = arguments.FindString("element_id");
  if (!element_id) {
    return Failed("no element was named");
  }

  // Resolving through our own Observation is what makes an issued id mean
  // something. An id we did not issue resolves to nothing, whatever it looks
  // like.
  const ObservedNode* node = observation_.Find(*element_id);
  if (!node) {
    return Failed("that element is not on the page -- look at it first");
  }

  // The page can be replaced between looking and acting. A matching id in a new
  // tree is a different element, so this refuses rather than acting on it. The
  // contract says ids expire when the page changes; this is where that happens.
  if (observation_.tree_id != surface_->CurrentTreeId()) {
    return Failed("the page has changed since it was last looked at");
  }

  if (tool == "page.click") {
    if (surface_->ClickNode(*node)) {
      return Ok();
    }
    // A link that is not on screen -- inside a closed menu, a collapsed
    // panel -- cannot take a pointer, but it says where it goes. Following
    // its address is what clicking it would do. MEASURED (S6 r_uidai,
    // scholarship, 2026-12-14): nav-menu links refused as "could not be
    // clicked" over and over, each a paid step.
    if (node->role == "link" && !node->href.empty()) {
      const GURL target(node->href);
      if (target.is_valid() && target.SchemeIsHTTPOrHTTPS()) {
        navigate_from_ = surface_->GetActiveUrl();
        if (surface_->Navigate(target)) {
          return Ok();
        }
      }
    }
    return Failed(
        node->offscreen || node->bounds.IsEmpty()
            ? "\"" + node->name +
                  "\" is hidden right now, probably inside a closed menu. Open "
                  "the menu it belongs to first, or pick something visible."
            : "that could not be clicked");
  }

  if (tool == "page.hover") {
    if (node->offscreen) {
      return Failed("\"" + node->name +
                    "\" is scrolled out of view -- scroll to it first");
    }
    return surface_->HoverNode(*node) ? Ok()
                                      : Failed("the pointer could not go there");
  }

  if (tool == "page.type" || tool == "page.select") {
    const std::string* text =
        arguments.FindString(tool == "page.type" ? "text" : "value");
    if (!text) {
      return Failed("nothing was given to enter");
    }

    // page.select picks from a list; it is not typing, and must not be judged
    // as if it were.
    //
    // Both tools shared the whole block below, so choosing an option was
    // checked against the roles that can hold TEXT. A native <select> holds no
    // text, so a perfectly good call came back "\"Price: Low to High\" is a
    // option, not something you can type into" -- an error about typing, for a
    // tool that does not type, naming the value rather than the target. Traced:
    // the model tried four times and the run was called stuck.
    if (tool == "page.select") {
      if (node->offscreen) {
        return Failed("\"" + node->name +
                      "\" is scrolled out of view -- scroll to it first");
      }
      // An <option> is a plausible thing for a model to aim at, and the thing
      // that actually takes the value is the list it belongs to. Say so rather
      // than refusing flatly.
      if (node->role == "option" || node->role == "menuitem") {
        return Failed(
            "\"" + node->name +
            "\" is one of the choices, not the control that holds them. Pick "
            "the list itself and pass this as the value.");
      }
      return surface_->SetNodeValue(*node, *text)
                 ? Ok()
                 : Failed("that choice did not take -- check the list and the "
                          "exact wording of the option");
    }

    // Refuse a target that cannot hold text, and say what it is.
    //
    // This is what stalled a real task. A page can have a text field and a
    // button with the SAME accessible name -- a search box and its magnifying
    // glass are both "Search" -- and setting a value on the button does
    // nothing at all. The accessibility action reports no result, so the
    // executor said "ok" every time while the box stayed empty, and the model
    // had no way to learn it had picked the wrong one. Naming the role turns a
    // silent no-op into something it can act on.
    if (!IsTextEntryRole(node->role)) {
      // Before refusing, look for something with the SAME NAME that can hold
      // text, and use that instead.
      //
      // This is not guesswork, it is disambiguation. YouTube offers a button
      // and a search box both called "Search", so "type into Search" has
      // exactly one sensible reading and the model has no way to express which
      // one it meant beyond the name it was given. Refusing cost a real run
      // several steps, and worse: the model then CLICKED the button, which
      // submitted an empty search, changed the page, and invalidated every
      // element id it was holding.
      const ObservedNode* typeable = nullptr;
      // Not when the name is nothing but a mask.
      //
      // The disambiguation below rests entirely on the name meaning something:
      // two controls called "Search" are two halves of one search box. Once
      // redaction has replaced a name that WAS the private thing, several
      // unrelated elements can end up called exactly "[redacted]" -- and then
      // "the other element with the same name" is not disambiguation, it is
      // picking one at random and typing the model's text into it.
      if (node->name != kRedactedMarker && !node->name.empty()) {
        for (const ObservedNode* candidate : observation_.Matching(node->name)) {
          if (candidate->name == node->name && IsTextEntryRole(candidate->role)) {
            typeable = candidate;
            break;
          }
        }
      }
      if (!typeable) {
        return Failed("\"" + node->name + "\" is a " + node->role +
                      ", not something you can type into");
      }
      node = typeable;
    }

    // Refuse a field that is scrolled out of view, and say why.
    //
    // Filling one would half-work, which is the worst outcome available. The
    // value would land, because kSetValue does not care where the element is --
    // but the pointer click that focuses it would be skipped, because an
    // offscreen element's bounds have been clipped to the edge it went behind
    // and clicking them would press on something else. The model would be told
    // "ok", type its search term, press Enter, and watch nothing happen.
    //
    // Scrolling first is a step it can actually take, and page.scroll works.
    if (node->offscreen) {
      return Failed("\"" + node->name +
                    "\" is scrolled out of view -- scroll to it first");
    }

    // Only page.type reaches here now; select returned above.
    return surface_->TypeIntoNode(*node, *text)
               ? Ok()
               : Failed("that could not be filled in");
  }

  // Unreachable for the V1 contract: all eighteen tools are handled above. It
  // fires only if the contract grows a tool this executor has not learned, and
  // saying so plainly is the point -- an agent told "done" for something that
  // never happened builds its next step on a lie.
  return Failed("this browser cannot do that yet: " + tool);
}

void ToolExecutor::OnObserved(std::string tool,
                              int level,
                              std::string query,
                              ExecuteCallback callback,
                              Observation observation) {
  DCHECK_CALLED_ON_VALID_SEQUENCE(sequence_checker_);

  // Replacing it is what expires the previous ids. Nothing else has to
  // remember to invalidate them.
  observation_ = std::move(observation);

  if (tool == "page.find") {
    base::ListValue matches;
    for (const ObservedNode* node : observation_.Matching(query)) {
      base::DictValue entry;
      entry.Set("id", node->id);
      entry.Set("role", node->role);
      entry.Set("name", node->name);
      matches.Append(std::move(entry));
    }
    if (matches.empty()) {
      base::DictValue answer;
      answer.Set("matched", base::ListValue());
      answer.Set("note", NothingMatched(query, observation_));
      std::string json;
      base::JSONWriter::Write(answer, &json);
      std::move(callback).Run(Ok(std::move(json)));
      return;
    }

    std::string json;
    base::JSONWriter::Write(matches, &json);
    std::move(callback).Run(Ok(std::move(json)));
    return;
  }

  std::move(callback).Run(Ok(observation_.ToJson(level)));
}

}  // namespace zephyrus::agent
