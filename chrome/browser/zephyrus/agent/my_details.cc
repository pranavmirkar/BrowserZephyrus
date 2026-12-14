// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/zephyrus/agent/my_details.h"

#include <algorithm>
#include <array>

#include "base/base64.h"
#include "base/json/json_reader.h"
#include "base/json/json_writer.h"
#include "base/no_destructor.h"
#include "base/strings/strcat.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/string_split.h"
#include "base/strings/string_util.h"
#include "base/values.h"
#include "components/os_crypt/async/common/encryptor.h"
#include "components/prefs/pref_registry_simple.h"
#include "components/prefs/pref_service.h"

namespace zephyrus::agent {

namespace {

constexpr char kDateKey[] = "date_of_birth";
constexpr std::array<const char*, 12> kMonths = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                   "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

const DetailField* FieldFor(std::string_view key) {
  for (const DetailField& field : DetailFields()) {
    if (key == field.key) {
      return &field;
    }
  }
  return nullptr;
}

// YYYY-MM-DD into the parts, or nothing if it is not one.
bool SplitDate(const std::string& date, int* y, int* m, int* d) {
  std::vector<std::string> parts =
      base::SplitString(date, "-", base::TRIM_WHITESPACE, base::SPLIT_WANT_ALL);
  return parts.size() == 3 && base::StringToInt(parts[0], y) &&
         base::StringToInt(parts[1], m) && base::StringToInt(parts[2], d) &&
         *m >= 1 && *m <= 12 && *d >= 1 && *d <= 31;
}

std::string Two(int n) {
  return n < 10 ? "0" + base::NumberToString(n) : base::NumberToString(n);
}

std::optional<std::string> FormatDate(const std::string& date,
                                      std::string_view format) {
  int y = 0, m = 0, d = 0;
  if (!SplitDate(date, &y, &m, &d)) {
    return std::nullopt;
  }
  const std::string Y = base::NumberToString(y);
  const std::string f = base::ToUpperASCII(format);
  if (f.empty() || f == "DD/MM/YYYY") return Two(d) + "/" + Two(m) + "/" + Y;
  if (f == "DD-MM-YYYY") return Two(d) + "-" + Two(m) + "-" + Y;
  if (f == "DD.MM.YYYY") return Two(d) + "." + Two(m) + "." + Y;
  if (f == "MM/DD/YYYY") return Two(m) + "/" + Two(d) + "/" + Y;
  if (f == "YYYY-MM-DD") return Y + "-" + Two(m) + "-" + Two(d);
  if (f == "DDMMYYYY") return Two(d) + Two(m) + Y;
  if (f == "DD MMM YYYY") return Two(d) + " " + kMonths.at(static_cast<size_t>(m - 1)) + " " + Y;
  if (f == "DD") return Two(d);
  if (f == "MM") return Two(m);
  if (f == "MMM") return std::string(kMonths.at(static_cast<size_t>(m - 1)));
  if (f == "YYYY") return Y;
  return std::nullopt;
}

std::string DigitsOf(std::string_view text) {
  std::string out;
  for (char c : text) {
    if (base::IsAsciiDigit(c)) {
      out.push_back(c);
    }
  }
  return out;
}

// Replaces case-insensitive occurrences of `value` in `text`.
void ReplaceAllIgnoringCase(std::string& text,
                            const std::string& value,
                            const std::string& with) {
  if (value.size() < 3) {
    return;
  }
  const std::string needle = base::ToLowerASCII(value);
  size_t at = 0;
  while (true) {
    const std::string lowered = base::ToLowerASCII(text);
    at = lowered.find(needle, at);
    if (at == std::string::npos) {
      return;
    }
    text.replace(at, value.size(), with);
    at += with.size();
  }
}

// Replaces runs of digits (spaces and dashes between them allowed) that spell
// `digits`, so a phone shown as "98765 43210" is caught as well as typed.
void ReplaceDigitRuns(std::string& text,
                      const std::string& digits,
                      const std::string& with) {
  if (digits.size() < 6) {
    return;
  }
  size_t i = 0;
  while (i < text.size()) {
    if (!base::IsAsciiDigit(text[i]) ||
        (i > 0 && base::IsAsciiDigit(text[i - 1]))) {
      ++i;
      continue;
    }
    size_t j = i;
    size_t matched = 0;
    while (j < text.size() && matched < digits.size()) {
      if (base::IsAsciiDigit(text[j])) {
        if (text[j] != digits[matched]) {
          break;
        }
        ++matched;
        ++j;
      } else if ((text[j] == ' ' || text[j] == '-') && matched > 0) {
        ++j;
      } else {
        break;
      }
    }
    const bool ends_cleanly =
        j >= text.size() || !base::IsAsciiDigit(text[j]);
    if (matched == digits.size() && ends_cleanly) {
      text.replace(i, j - i, with);
      i += with.size();
    } else {
      ++i;
    }
  }
}

}  // namespace

const std::vector<DetailField>& DetailFields() {
  static const base::NoDestructor<std::vector<DetailField>> kFields({
      {"full_name", "Full name", false},
      {"first_name", "First name", false},
      {"middle_name", "Middle name", false},
      {"last_name", "Last name / surname", false},
      {"gender", "Gender", false},
      {"date_of_birth", "Date of birth", true},
      {"father_name", "Father's name", true},
      {"mother_name", "Mother's name", true},
      {"email", "Email", true},
      {"mobile", "Mobile number", true},
      {"address_line1", "Address line 1", true},
      {"address_line2", "Address line 2", true},
      {"city", "City / town", false},
      {"district", "District", false},
      {"state", "State", false},
      {"pin_code", "PIN code", true},
      {"country", "Country", false},
      {"aadhaar", "Aadhaar number", true},
      {"pan", "PAN", true},
      {"passport_number", "Passport number", true},
  });
  return *kFields;
}

bool IsDetailKey(std::string_view key) {
  return FieldFor(key) != nullptr;
}

void RegisterMyDetailsPrefs(PrefRegistrySimple* registry) {
  registry->RegisterStringPref(kMyDetailsPref, std::string());
}

std::optional<MyDetails> LoadMyDetails(
    const PrefService& prefs,
    const os_crypt_async::Encryptor& encryptor) {
  const std::string& stored = prefs.GetString(kMyDetailsPref);
  if (stored.empty()) {
    return MyDetails();
  }
  std::optional<std::vector<uint8_t>> ciphertext = base::Base64Decode(stored);
  if (!ciphertext) {
    return std::nullopt;
  }
  std::optional<std::string> plain = encryptor.DecryptData(*ciphertext);
  if (!plain) {
    return std::nullopt;
  }
  std::optional<base::Value> parsed =
      base::JSONReader::Read(*plain, base::JSON_PARSE_RFC);
  if (!parsed || !parsed->is_dict()) {
    return std::nullopt;
  }
  MyDetails details;
  for (const auto [key, value] : parsed->GetDict()) {
    if (FieldFor(key) && value.is_string() && !value.GetString().empty()) {
      details[key] = value.GetString();
    }
  }
  return details;
}

bool SaveMyDetails(PrefService& prefs,
                   const os_crypt_async::Encryptor& encryptor,
                   const MyDetails& details) {
  base::DictValue dict;
  for (const auto& [key, value] : details) {
    const std::string trimmed =
        std::string(base::TrimWhitespaceASCII(value, base::TRIM_ALL));
    if (FieldFor(key) && !trimmed.empty() && trimmed.size() <= 300) {
      dict.Set(key, trimmed);
    }
  }
  if (dict.empty()) {
    prefs.ClearPref(kMyDetailsPref);
    return true;
  }
  std::string json;
  base::JSONWriter::Write(dict, &json);
  std::optional<std::vector<uint8_t>> ciphertext =
      encryptor.EncryptString(json);
  if (!ciphertext) {
    // No keystore, no details. Storing them in the clear is not the fallback.
    return false;
  }
  prefs.SetString(kMyDetailsPref, base::Base64Encode(*ciphertext));
  return true;
}

std::string DetailsPromptBlock(const MyDetails& details) {
  if (details.empty()) {
    return std::string();
  }
  std::string shown;
  std::string hidden;
  for (const DetailField& field : DetailFields()) {
    auto it = details.find(field.key);
    if (it == details.end()) {
      continue;
    }
    if (field.hidden) {
      base::StrAppend(&hidden, {"  {{", field.key, "}} -- ", field.label, "\n"});
    } else {
      base::StrAppend(&shown, {"  ", field.label, ": ", it->second, " ({{",
                               field.key, "}})\n"});
    }
  }
  std::string out =
      "MY DETAILS (the user saved these for filling forms; use them whenever "
      "a form asks for this person's details, without asking):\n";
  if (!shown.empty()) {
    out += shown;
  }
  if (!hidden.empty()) {
    out +=
        "  Private, you never see the value -- type the placeholder and the "
        "browser fills in the real one:\n";
    out += hidden;
  }
  out +=
      "  In page.type and page.select, write a placeholder exactly as shown, "
      "e.g. text \"{{mobile}}\". A date of birth takes a format matching the "
      "field: {{date_of_birth:DD/MM/YYYY}}, {{date_of_birth:YYYY-MM-DD}}, "
      "{{date_of_birth:DD MMM YYYY}}, or parts {{date_of_birth:DD}}, "
      "{{date_of_birth:MM}}, {{date_of_birth:MMM}}, {{date_of_birth:YYYY}} for "
      "separate day/month/year boxes. A form field that asks for something "
      "not listed here is a question for the user (task.ask).\n\n";
  return out;
}

std::optional<std::string> SubstituteDetails(std::string_view text,
                                             const MyDetails& details,
                                             std::string* missing_key) {
  std::string out;
  size_t at = 0;
  while (true) {
    const size_t open = text.find("{{", at);
    if (open == std::string_view::npos) {
      out.append(text.substr(at));
      return out;
    }
    const size_t close = text.find("}}", open + 2);
    if (close == std::string_view::npos) {
      out.append(text.substr(at));
      return out;
    }
    out.append(text.substr(at, open - at));
    std::string_view inside = text.substr(open + 2, close - open - 2);
    std::string_view key = inside;
    std::string_view format;
    if (size_t colon = inside.find(':'); colon != std::string_view::npos) {
      key = inside.substr(0, colon);
      format = inside.substr(colon + 1);
    }
    key = base::TrimWhitespaceASCII(key, base::TRIM_ALL);
    const DetailField* field = FieldFor(key);
    auto it = details.find(std::string(key));
    if (!field || it == details.end()) {
      if (missing_key) {
        *missing_key = std::string(key);
      }
      return std::nullopt;
    }
    if (key == kDateKey) {
      std::optional<std::string> formatted = FormatDate(it->second, format);
      if (!formatted) {
        if (missing_key) {
          *missing_key = base::StrCat({std::string(key), ":", format});
        }
        return std::nullopt;
      }
      out += *formatted;
    } else {
      out += it->second;
    }
    at = close + 2;
  }
}

bool TaskWantsAForm(std::string_view task) {
  static constexpr std::string_view kWords[] = {
      "form",     "fill",    "apply",       "application", "register",
      "registration", "sign up", "signup",  "enrol",       "enroll",
      "book",     "booking", "my details",  "my address",  "my name",
      "my phone", "my mobile", "my email",  "my aadhaar",  "my pan",
      "kyc",      "admission", "scholarship", "passport",  "licence",
      "license",  "certificate", "bill",    "checkout",    "order",
      "fill in",  "details"};
  const std::string lowered = base::ToLowerASCII(task);
  for (std::string_view word : kWords) {
    if (lowered.find(word) != std::string::npos) {
      return true;
    }
  }
  return false;
}

MyDetails VisibleDetailsOnly(const MyDetails& details) {
  MyDetails out;
  for (const auto& [key, value] : details) {
    const DetailField* field = FieldFor(key);
    if (field && !field->hidden) {
      out[key] = value;
    }
  }
  return out;
}

std::string RedactDetails(std::string text, const MyDetails& details) {
  for (const DetailField& field : DetailFields()) {
    if (!field.hidden) {
      continue;
    }
    auto it = details.find(field.key);
    if (it == details.end() || it->second.empty()) {
      continue;
    }
    const std::string placeholder = base::StrCat({"{{", field.key, "}}"});
    const std::string& value = it->second;
    if (std::string_view(field.key) == kDateKey) {
      for (const char* format :
           {"DD/MM/YYYY", "DD-MM-YYYY", "DD.MM.YYYY", "MM/DD/YYYY",
            "YYYY-MM-DD", "DD MMM YYYY", "DDMMYYYY"}) {
        if (std::optional<std::string> shown = FormatDate(value, format)) {
          ReplaceAllIgnoringCase(text, *shown, placeholder);
        }
      }
      continue;
    }
    ReplaceAllIgnoringCase(text, value, placeholder);
    const std::string digits = DigitsOf(value);
    if (digits.size() >= 6 &&
        digits.size() * 2 >= value.size()) {  // mostly a number
      ReplaceDigitRuns(text, digits, placeholder);
    }
  }
  return text;
}

}  // namespace zephyrus::agent
