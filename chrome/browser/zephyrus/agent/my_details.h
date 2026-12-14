// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_ZEPHYRUS_AGENT_MY_DETAILS_H_
#define CHROME_BROWSER_ZEPHYRUS_AGENT_MY_DETAILS_H_

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

class PrefService;
class PrefRegistrySimple;

namespace os_crypt_async {
class Encryptor;
}

namespace zephyrus::agent {

// "My details": what a person types into every form -- name, date of birth,
// address, phone, ID numbers -- kept once, encrypted by the OS keystore, so Zep
// can fill a government form in one pass.
//
// The model never sees the private ones. It writes a placeholder such as
// {{mobile}} or {{date_of_birth:DD/MM/YYYY}}, and the browser puts the real
// value into the page itself (SubstituteDetails). Choices the model has to
// make on the page -- which radio is the person's gender, which state in a
// list -- need the value, so those few are shown to it.
inline constexpr char kMyDetailsPref[] = "zephyrus.agent.my_details";

struct DetailField {
  const char* key;
  const char* label;
  // Never shown to the model; reaches the page only through a placeholder.
  bool hidden;
};

// Every field, in the order a form asks for them.
const std::vector<DetailField>& DetailFields();

using MyDetails = std::map<std::string, std::string>;

// Whether `key` (without braces or format) names one of DetailFields().
bool IsDetailKey(std::string_view key);

void RegisterMyDetailsPrefs(PrefRegistrySimple* registry);

// Unknown keys and empty values are dropped. Dates are stored as YYYY-MM-DD.
std::optional<MyDetails> LoadMyDetails(const PrefService& prefs,
                                       const os_crypt_async::Encryptor& encryptor);
bool SaveMyDetails(PrefService& prefs,
                   const os_crypt_async::Encryptor& encryptor,
                   const MyDetails& details);

// The block the model reads: which placeholders exist, the values of the
// fields that are not hidden, and how to use them. Empty when nothing is saved.
std::string DetailsPromptBlock(const MyDetails& details);

// Replaces every {{key}} and {{key:FORMAT}} in `text` with the saved value.
// FORMAT applies to date_of_birth: DD/MM/YYYY, DD-MM-YYYY, MM/DD/YYYY,
// YYYY-MM-DD, DD MMM YYYY (15 Aug 2001), DD, MM, YYYY. Returns nullopt -- and
// nothing is typed -- if a placeholder names something that is not saved, so
// a form never receives the literal text "{{aadhaar}}".
std::optional<std::string> SubstituteDetails(std::string_view text,
                                             const MyDetails& details,
                                             std::string* missing_key);

// Whether the user's own task is about filling something in -- a form, an
// application, a registration, a booking. Hidden values are only typed for
// such a task (see ToolExecutor).
bool TaskWantsAForm(std::string_view task);

// `details` without the hidden fields.
MyDetails VisibleDetailsOnly(const MyDetails& details);

// Hides the hidden values wherever they appear in text going to the model
// (an Observation, a tool result), as their placeholders. Digits are matched
// with spaces and dashes ignored, so "9876 543 210" is caught too.
std::string RedactDetails(std::string text, const MyDetails& details);

}  // namespace zephyrus::agent

#endif  // CHROME_BROWSER_ZEPHYRUS_AGENT_MY_DETAILS_H_
