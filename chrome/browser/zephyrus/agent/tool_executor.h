// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_ZEPHYRUS_AGENT_TOOL_EXECUTOR_H_
#define CHROME_BROWSER_ZEPHYRUS_AGENT_TOOL_EXECUTOR_H_

#include <set>
#include <string>
#include <vector>

#include "base/functional/callback.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "ui/gfx/geometry/point.h"
#include "base/sequence_checker.h"
#include "base/values.h"
#include "chrome/browser/zephyrus/agent/agent_kernel_client.h"
#include "chrome/browser/zephyrus/agent/my_details.h"
#include "chrome/browser/zephyrus/agent/observation.h"
#include "chrome/browser/zephyrus/agent/tool_surface.h"
#include "chrome/services/zephyrus_agent/public/mojom/agent_kernel.mojom.h"

namespace zephyrus::agent {

// Runs a tool call the model proposed, after the kernel has approved it.
//
// **There is one path from a proposed call to a performed action and it goes
// through the kernel.** Nothing here executes anything before Decide() comes
// back Allow. That is the property this class exists to hold; a second entry
// point that skipped the check would make the kernel decorative.
class ToolExecutor {
 public:
  struct Result {
    enum class Status {
      // The tool ran.
      kOk,
      // The kernel wants the user to approve this specific call first. Nothing
      // has been done to the browser.
      kNeedsApproval,
      // The kernel refused. Nothing has been done to the browser.
      kDenied,
      // Allowed, but it could not be carried out.
      kFailed,
    };

    Status status = Status::kFailed;
    // On kNeedsApproval and kDenied, the kernel's reason, written to be read by
    // the user. On kFailed, what went wrong. On kOk, usually empty.
    std::string message;
    // JSON for the model to read on kOk. Empty for tools that produce nothing.
    std::string value_json;
    // Effective risk class the kernel assigned: R0, R1, R2 or R3.
    std::string risk;
  };

  using ExecuteCallback = base::OnceCallback<void(Result)>;

  // Neither pointer may be null, and both must outlive this object.
  // Where memory.remember and memory.forget take effect. The kernel has
  // already judged the call -- it is the user's own words, and not a secret --
  // so this only does it. Unset (or off in settings), the tools fail plainly.
  struct MemorySink {
    MemorySink();
    MemorySink(const MemorySink&);
    MemorySink& operator=(const MemorySink&);
    ~MemorySink();
    base::RepeatingCallback<bool(const std::string&)> remember;
    base::RepeatingCallback<int(const std::string&)> forget;
  };
  void SetMemory(MemorySink sink) { memory_ = std::move(sink); }

  // The user's saved form details: placeholders in page.type/page.select are
  // filled from these, and ToolRunnerImpl hides them in what goes back.
  void SetMyDetails(MyDetails details) { my_details_ = std::move(details); }
  const MyDetails& my_details() const { return my_details_; }

  ToolExecutor(AgentKernelClient* kernel, ToolSurface* surface);
  ~ToolExecutor();

  ToolExecutor(const ToolExecutor&) = delete;
  ToolExecutor& operator=(const ToolExecutor&) = delete;

  // Judges and, if allowed, runs one proposed call.
  //
  // `arguments_json` is raw model output and is not parsed here before the
  // kernel has seen it. `task` is the user's own words.
  //
  // The element list the kernel grounds against comes from THIS OBJECT'S last
  // Observation, never from the caller. Nobody outside can claim an element was
  // on the page, so an invented id cannot be made to look real.
  //
  // `callback` always runs exactly once, even if this object is destroyed
  // first: a dropped callback would leave an agent loop waiting forever, which
  // is worse than a failure.
  void Execute(const std::string& tool,
               const std::string& arguments_json,
               const std::string& task,
               ExecuteCallback callback);

  // Runs a call the user has explicitly approved.
  //
  // Approval lifts an **Ask** and nothing else. A call the kernel DENIES stays
  // denied however emphatically it is approved: those are the calls where no
  // answer from the user makes the action safe -- an invented element, a tool
  // that does not exist, a password field. Letting a dialog override them would
  // turn every denial into a question, and a user who is clicking through
  // prompts would answer it.
  //
  // The kernel is still consulted. The approval is checked against what policy
  // says right now, not against what it said when the question was asked, so a
  // page that changed underneath cannot have an old approval applied to it.
  void ExecuteApproved(const std::string& tool,
                       const std::string& arguments_json,
                       const std::string& task,
                       ExecuteCallback callback);

  // What the browser last saw. Empty until something observes, which is why an
  // element-based call before any page.observe is refused rather than guessed
  // at.
  const Observation& observation() const { return observation_; }

 private:
  void Send(const std::string& tool,
            const std::string& arguments_json,
            const std::string& task,
            bool user_approved,
            ExecuteCallback callback);

  // Typing with no element named, judged against what has focus NOW. Not the
  // last Observation's focus: after Enter in an editor, or a click earlier in
  // the same turn, focus is somewhere that look never saw.
  void SendIntoFocus(std::string arguments_json,
                     std::string task,
                     bool user_approved,
                     ExecuteCallback callback,
                     Observation fresh);
  // Asks the kernel about `policy_tool`/`policy_arguments` -- the call as
  // resolved against the page -- and performs `tool`/`arguments_json` if it
  // allows. `extra` is one more element to show policy, or null.
  void Decide(const std::string& tool,
              const std::string& arguments_json,
              const std::string& policy_tool,
              const std::string& policy_arguments,
              const ObservedNode* extra,
              const std::string& task,
              bool user_approved,
              ExecuteCallback callback);
  void OnDecided(std::string tool,
                 std::string arguments_json,
                 bool user_approved,
                 ExecuteCallback callback,
                 mojom::PolicyDecisionPtr decision);

  // Performs an approved call. Only ever reached from OnDecided with kAllow.
  // Asynchronous because looking at a page means asking the renderer.
  void Perform(const std::string& tool,
               const base::DictValue& arguments,
               ExecuteCallback callback);

  // Runs one of the tools that acts on an element the model named.
  Result PerformOnElement(const std::string& tool,
                          const base::DictValue& arguments);

  void OnObserved(std::string tool,
                  int level,
                  std::string query,
                  ExecuteCallback callback,
                  Observation observation);

  // Checks that entering text actually did something, and says so if it did
  // not.
  //
  // Every element action here is fire-and-forget: the browser sends a click or
  // a keystroke and nothing tells it what the page made of them. That is how a
  // typed search term could vanish while the model was told "ok" -- it then
  // pressed Enter on an empty box and spent the rest of its budget wondering
  // why nothing happened. A tool that reports success it has not checked is
  // worse than one that fails, because the model builds its next step on it.
  // Checks that a navigation went where it was asked to go.
  //
  // Navigating reports that a load STARTED, so an address that does not exist
  // looked exactly like one that does. A model that guessed a URL was told "ok",
  // saw it had not worked, guessed another, and spent an entire budget that way.
  void VerifyArrived(std::string wanted, ExecuteCallback callback);
  void OnArrived(std::string wanted,
                 ExecuteCallback callback,
                 Observation fresh);

  // The same check for the history moves and the reload, which had none.
  //
  // `from` is the address the move left, so a move that went nowhere can be
  // reported as the failure it is. Empty for a reload, which lands where it
  // started -- there the wait itself is the point, so that "reloaded" is true
  // when it is said.
  void VerifyMoved(std::string what, std::string from, ExecuteCallback callback);
  void OnMoved(std::string what,
               std::string from,
               ExecuteCallback callback,
               Observation fresh);

  void VerifyEntered(std::string text, ExecuteCallback callback);
  static bool LooksLikeSubmit(const std::string& name);
  std::vector<std::string> EmptyFieldsTheTaskNames() const;
  // Submit buttons already warned about once this task.
  std::set<std::string> warned_submits_;

  // After page.select: choose the option a custom drop-down left open.
  void OnSelectOpened(std::string value,
                      std::string list_name,
                      ExecuteCallback callback,
                      Observation fresh);
  void OnElementReady(std::string tool,
                      base::DictValue arguments,
                      ObservedNode expected,
                      ExecuteCallback callback,
                      int scrolls,
                      Observation fresh);
  // Arguments by value: this is posted across a delay, so it has to own
  // them. See OnElementReady.
  void DispatchElement(const std::string& tool,
                       base::DictValue arguments,
                       ExecuteCallback callback);
  void OnClickChecked(ExecuteCallback callback, Observation fresh);
  void LookToVerify(std::string text, ExecuteCallback callback, int attempt = 0);
  void OnReadPage(int offset, ExecuteCallback callback, Observation fresh);
  // A point on the screenshot, in the page's device pixels, or nullopt when
  // there is no screenshot to measure against.
  std::optional<gfx::Point> ScreenshotToPage(int x, int y) const;
  // The smallest offered element in `observation` containing `point`, or
  // null.
  static const ObservedNode* ElementAt(const Observation& observation,
                                       const gfx::Point& point);
  // Clicks `point` if what is under it now is what policy judged.
  void ClickAtIfUnchanged(gfx::Point point,
                          ExecuteCallback callback,
                          Observation fresh);

  void OnVerified(std::string text,
                  ExecuteCallback callback,
                  int attempt,
                  Observation fresh);

  Observation observation_;
  MemorySink memory_;
  MyDetails my_details_;
  // The user's task, as last given to Execute.
  std::string task_;
  // Where the active tab was when the last navigation started, to tell a
  // redirect (somewhere new) from a navigation that never happened.
  std::string navigate_from_;

  raw_ptr<AgentKernelClient> kernel_;
  raw_ptr<ToolSurface> surface_;

  SEQUENCE_CHECKER(sequence_checker_);
  base::WeakPtrFactory<ToolExecutor> weak_factory_{this};
};

}  // namespace zephyrus::agent

#endif  // CHROME_BROWSER_ZEPHYRUS_AGENT_TOOL_EXECUTOR_H_
