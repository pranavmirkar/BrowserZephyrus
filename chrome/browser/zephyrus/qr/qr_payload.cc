// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/zephyrus/qr/qr_payload.h"

#include <optional>
#include <utility>

#include <algorithm>
#include "base/strings/escape.h"
#include "base/strings/string_split.h"
#include "base/strings/string_util.h"
#include "base/strings/utf_string_conversions.h"
#include "components/url_formatter/elide_url.h"
#include "net/base/registry_controlled_domains/registry_controlled_domain.h"

namespace zephyrus::qr {

namespace {

// More than this many phone numbers or e-mail addresses in one card is not a
// contact anyone hands out; the rest are dropped.
constexpr size_t kMaxContactEntries = 10;

bool IsBidiControl(char16_t c) {
  return c == 0x061C || c == 0x200E || c == 0x200F ||
         (c >= 0x202A && c <= 0x202E) || (c >= 0x2066 && c <= 0x2069);
}

bool IsHiddenControl(char16_t c) {
  if (c == u'\t' || c == u'\n') {
    return false;
  }
  return c < 0x20 || (c >= 0x7F && c <= 0x9F);
}

// The fields of a "WIFI:" or "MECARD:" body: KEY:value pairs ended by ';', in
// which a backslash escapes the next character. The body ends at ";;" or at
// the end of the text.
std::vector<std::pair<std::string, std::string>> ParseSemicolonFields(
    std::string_view body) {
  std::vector<std::pair<std::string, std::string>> fields;
  size_t i = 0;
  while (i < body.size()) {
    if (body[i] == ';') {
      break;  // ";;" (an empty field) ends the record.
    }
    const size_t colon = body.find(':', i);
    if (colon == std::string_view::npos) {
      break;
    }
    std::string key =
        base::ToUpperASCII(base::TrimWhitespaceASCII(
            body.substr(i, colon - i), base::TRIM_ALL));
    std::string value;
    i = colon + 1;
    while (i < body.size() && body[i] != ';') {
      if (body[i] == '\\' && i + 1 < body.size()) {
        ++i;
      }
      value.push_back(body[i]);
      ++i;
    }
    if (i < body.size()) {
      ++i;  // The ';' that ended this field.
    }
    fields.emplace_back(std::move(key), std::move(value));
  }
  return fields;
}

std::string TrimmedString(std::string_view text) {
  return std::string(base::TrimWhitespaceASCII(text, base::TRIM_ALL));
}

std::optional<LinkInfo> ReadLink(std::string_view payload) {
  GURL url(TrimmedString(payload));
  if (!url.is_valid() || !url.SchemeIsHTTPOrHTTPS() || !url.has_host()) {
    return std::nullopt;
  }
  LinkInfo link;
  link.origin = url_formatter::FormatUrlForSecurityDisplay(
      url, url_formatter::SchemeDisplay::OMIT_HTTP_AND_HTTPS);
  link.registrable_domain =
      net::registry_controlled_domains::GetDomainAndRegistry(
          url, net::registry_controlled_domains::INCLUDE_PRIVATE_REGISTRIES);
  link.not_https = !url.SchemeIs("https");
  link.ip_address = url.HostIsIPAddress();
  link.has_user_info = url.has_username() || url.has_password();
  const std::string host = base::ToLowerASCII(url.host());
  link.international =
      host.starts_with("xn--") || host.contains(".xn--");
  link.url = std::move(url);
  return link;
}

bool IsUpiId(std::string_view id) {
  if (id.empty() || id.size() > 255) {
    return false;
  }
  const size_t at = id.find('@');
  if (at == 0 || at == std::string_view::npos || at + 1 == id.size() ||
      id.find('@', at + 1) != std::string_view::npos) {
    return false;
  }
  for (size_t i = 0; i < id.size(); ++i) {
    const char c = id[i];
    const bool ok = base::IsAsciiAlphaNumeric(c) || c == '.' || c == '-' ||
                    (i < at && c == '_') || i == at;
    if (!ok) {
      return false;
    }
  }
  return true;
}

// Digits, optionally a point and one or two more digits.
bool IsUpiAmount(std::string_view am) {
  const size_t dot = am.find('.');
  const std::string_view whole = am.substr(0, dot);
  if (whole.empty() || whole.size() > 9 ||
      !std::ranges::all_of(whole, base::IsAsciiDigit<char>)) {
    return false;
  }
  if (dot == std::string_view::npos) {
    return true;
  }
  const std::string_view frac = am.substr(dot + 1);
  return !frac.empty() && frac.size() <= 2 &&
         std::ranges::all_of(frac, base::IsAsciiDigit<char>);
}

bool ClaimsYouReceive(std::u16string_view name, std::u16string_view note) {
  static constexpr std::u16string_view kBait[] = {
      u"refund", u"prize",  u"cashback", u"cash back", u"reward",
      u"lottery", u"receive", u"kyc",     u"winner",    u"you won"};
  const std::u16string haystack =
      base::ToLowerASCII(std::u16string(name) + u" " + std::u16string(note));
  return std::ranges::any_of(kBait, [&](std::u16string_view bait) {
    return haystack.contains(bait);
  });
}

std::optional<UpiInfo> ReadUpi(std::string_view payload) {
  const std::string text = TrimmedString(payload);
  static constexpr std::string_view kPrefix = "upi://pay?";
  if (!base::StartsWith(text, kPrefix, base::CompareCase::INSENSITIVE_ASCII)) {
    return std::nullopt;
  }
  std::string_view query = std::string_view(text).substr(kPrefix.size());
  query = query.substr(0, query.find('#'));

  std::optional<std::string> pa, pn, am, cu, tn;
  for (std::string_view part : base::SplitStringPiece(
           query, "&", base::TRIM_WHITESPACE, base::SPLIT_WANT_NONEMPTY)) {
    const size_t eq = part.find('=');
    const std::string key = base::ToLowerASCII(part.substr(0, eq));
    std::string value =
        eq == std::string_view::npos
            ? std::string()
            : base::UnescapeBinaryURLComponent(
                  part.substr(eq + 1),
                  base::UnescapeRule::REPLACE_PLUS_WITH_SPACE);
    std::optional<std::string>* slot = key == "pa"   ? &pa
                                       : key == "pn" ? &pn
                                       : key == "am" ? &am
                                       : key == "cu" ? &cu
                                       : key == "tn" ? &tn
                                                     : nullptr;
    if (!slot) {
      continue;
    }
    // Two different payees, amounts or names in one code: which one an app
    // uses depends on the app. A code built to mean two things is refused.
    if (slot->has_value() && **slot != value) {
      return std::nullopt;
    }
    *slot = std::move(value);
  }

  if (!pa || !IsUpiId(*pa)) {
    return std::nullopt;
  }
  if (am && !am->empty() && !IsUpiAmount(*am)) {
    return std::nullopt;
  }
  std::string currency = cu ? base::ToUpperASCII(*cu) : "INR";
  if (currency.size() != 3 ||
      !std::ranges::all_of(currency, base::IsAsciiAlpha<char>)) {
    return std::nullopt;
  }

  UpiInfo upi;
  upi.payee_id = std::move(*pa);
  upi.payee_name = SanitizeForDisplay(pn.value_or(""));
  upi.amount = am.value_or("");
  upi.currency = std::move(currency);
  upi.note = SanitizeForDisplay(tn.value_or(""));
  upi.claims_you_receive = ClaimsYouReceive(upi.payee_name, upi.note);
  return upi;
}

std::optional<WifiInfo> ReadWifi(std::string_view payload) {
  const std::string text = TrimmedString(payload);
  static constexpr std::string_view kPrefix = "WIFI:";
  if (!base::StartsWith(text, kPrefix, base::CompareCase::INSENSITIVE_ASCII)) {
    return std::nullopt;
  }
  WifiInfo wifi;
  bool has_ssid = false;
  for (auto& [key, value] :
       ParseSemicolonFields(std::string_view(text).substr(kPrefix.size()))) {
    if (key == "S") {
      wifi.ssid = SanitizeForDisplay(value);
      has_ssid = true;
    } else if (key == "T") {
      wifi.security = base::ToUpperASCII(value);
    } else if (key == "P") {
      wifi.password = SanitizeForDisplay(value);
    } else if (key == "H") {
      wifi.hidden = base::EqualsCaseInsensitiveASCII(value, "true");
    }
  }
  if (!has_ssid || wifi.ssid.empty()) {
    return std::nullopt;
  }
  return wifi;
}

void AddCapped(std::vector<std::u16string>& list, std::string_view value) {
  std::u16string clean = SanitizeForDisplay(TrimmedString(value));
  if (!clean.empty() && list.size() < kMaxContactEntries) {
    list.push_back(std::move(clean));
  }
}

std::optional<ContactInfo> ReadMecard(std::string_view payload) {
  const std::string text = TrimmedString(payload);
  static constexpr std::string_view kPrefix = "MECARD:";
  if (!base::StartsWith(text, kPrefix, base::CompareCase::INSENSITIVE_ASCII)) {
    return std::nullopt;
  }
  ContactInfo contact;
  for (auto& [key, value] :
       ParseSemicolonFields(std::string_view(text).substr(kPrefix.size()))) {
    if (key == "N") {
      // "Last,First" -> "First Last".
      const size_t comma = value.find(',');
      std::string name =
          comma == std::string::npos
              ? value
              : TrimmedString(std::string_view(value).substr(comma + 1)) +
                    " " + TrimmedString(std::string_view(value).substr(0, comma));
      contact.name = SanitizeForDisplay(TrimmedString(name));
    } else if (key == "TEL") {
      AddCapped(contact.phones, value);
    } else if (key == "EMAIL") {
      AddCapped(contact.emails, value);
    } else if (key == "ORG") {
      contact.organization = SanitizeForDisplay(TrimmedString(value));
    }
  }
  return contact;
}

// vCard text values escape "\\", "\;", "\," and "\n".
std::string UnescapeVcardValue(std::string_view value) {
  std::string out;
  for (size_t i = 0; i < value.size(); ++i) {
    if (value[i] == '\\' && i + 1 < value.size()) {
      ++i;
      out.push_back(value[i] == 'n' || value[i] == 'N' ? '\n' : value[i]);
    } else {
      out.push_back(value[i]);
    }
  }
  return out;
}

std::optional<ContactInfo> ReadVcard(std::string_view payload) {
  const std::string text = TrimmedString(payload);
  if (!base::StartsWith(text, "BEGIN:VCARD",
                        base::CompareCase::INSENSITIVE_ASCII)) {
    return std::nullopt;
  }
  // Unfold: a line starting with a space or tab continues the previous one.
  std::vector<std::string> lines;
  for (std::string_view raw : base::SplitStringPiece(
           text, "\n", base::KEEP_WHITESPACE, base::SPLIT_WANT_NONEMPTY)) {
    if (raw.ends_with('\r')) {
      raw.remove_suffix(1);
    }
    if (!lines.empty() && !raw.empty() && (raw[0] == ' ' || raw[0] == '\t')) {
      lines.back().append(raw.substr(1));
    } else {
      lines.emplace_back(raw);
    }
  }

  ContactInfo contact;
  std::u16string structured_name;
  for (const std::string& line : lines) {
    const size_t colon = line.find(':');
    if (colon == std::string::npos) {
      continue;
    }
    const std::string_view head = std::string_view(line).substr(0, colon);
    const std::string property =
        base::ToUpperASCII(head.substr(0, head.find(';')));
    const std::string value =
        UnescapeVcardValue(std::string_view(line).substr(colon + 1));
    if (property == "FN") {
      contact.name = SanitizeForDisplay(TrimmedString(value));
    } else if (property == "N") {
      // "Family;Given;Additional;Prefix;Suffix" -> "Given Family".
      std::vector<std::string_view> parts = base::SplitStringPiece(
          value, ";", base::TRIM_WHITESPACE, base::SPLIT_WANT_ALL);
      std::string name;
      if (parts.size() > 1 && !parts[1].empty()) {
        name = std::string(parts[1]);
      }
      if (!parts.empty() && !parts[0].empty()) {
        name += (name.empty() ? "" : " ") + std::string(parts[0]);
      }
      structured_name = SanitizeForDisplay(name);
    } else if (property == "TEL") {
      AddCapped(contact.phones, value);
    } else if (property == "EMAIL") {
      AddCapped(contact.emails, value);
    } else if (property == "ORG") {
      std::string org;
      base::ReplaceChars(value, ";", ", ", &org);
      contact.organization = SanitizeForDisplay(TrimmedString(org));
    }
  }
  if (contact.name.empty()) {
    contact.name = std::move(structured_name);
  }
  return contact;
}

// A card with no name, number or address has nothing to show as a contact;
// it is shown as text instead.
bool IsUseful(const std::optional<ContactInfo>& contact) {
  return contact && (!contact->name.empty() || !contact->phones.empty() ||
                     !contact->emails.empty());
}

}  // namespace

QrContent::QrContent() = default;
QrContent::QrContent(const QrContent&) = default;
QrContent& QrContent::operator=(const QrContent&) = default;
QrContent::~QrContent() = default;

std::u16string SanitizeForDisplay(std::string_view utf8) {
  const std::u16string wide = base::UTF8ToUTF16(utf8);
  std::u16string out;
  out.reserve(wide.size());
  for (const char16_t c : wide) {
    if (!IsHiddenControl(c) && !IsBidiControl(c)) {
      out.push_back(c);
    }
  }
  return out;
}

QrContent ClassifyPayload(std::string_view payload) {
  QrContent content;
  content.text = SanitizeForDisplay(payload);
  if (auto link = ReadLink(payload)) {
    content.kind = Kind::kLink;
    content.link = std::move(*link);
  } else if (auto upi = ReadUpi(payload)) {
    content.kind = Kind::kUpi;
    content.upi = std::move(*upi);
  } else if (auto wifi = ReadWifi(payload)) {
    content.kind = Kind::kWifi;
    content.wifi = std::move(*wifi);
  } else if (auto contact = ReadVcard(payload); IsUseful(contact)) {
    content.kind = Kind::kContact;
    content.contact = std::move(*contact);
  } else if (auto mecard = ReadMecard(payload); IsUseful(mecard)) {
    content.kind = Kind::kContact;
    content.contact = std::move(*mecard);
  }
  return content;
}

}  // namespace zephyrus::qr
