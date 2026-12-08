// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_ZEPHYRUS_QR_QR_PAYLOAD_H_
#define CHROME_BROWSER_ZEPHYRUS_QR_QR_PAYLOAD_H_

#include <string>
#include <string_view>
#include <vector>

#include "url/gurl.h"

// What a scanned QR code says, read into the few shapes the result card knows
// how to show. No views, no content: the card is
// chrome/browser/ui/views/frame/zephyrus_qr_bubble.*.
//
// Everything in here came out of an image on a web page, so every string a
// person will read goes through SanitizeForDisplay(), and nothing here is ever
// acted on without the person pressing a button that says what it does.
namespace zephyrus::qr {

enum class Kind {
  // An http(s) address. The only kind that can be opened.
  kLink,
  // upi://pay: an Indian UPI payment request.
  kUpi,
  // WIFI:...;; a network name and password.
  kWifi,
  // A vCard or MECARD.
  kContact,
  // Anything else, including tel:, mailto: and every other scheme, which are
  // shown and copied but never opened.
  kText,
};

struct LinkInfo {
  GURL url;
  // The address as security UI shows it: scheme and host, IDN rendered only
  // when safe. Never the path, which is where look-alikes hide.
  std::u16string origin;
  // The part a person should check: "example.co.uk" for
  // "pay.secure.example.co.uk". Empty for IP addresses and single labels.
  std::string registrable_domain;
  bool not_https = false;
  // http://1.2.3.4/...: no name to check at all.
  bool ip_address = false;
  // http://bank.com@evil.example/: the part before "@" is decoration meant
  // to be mistaken for the host.
  bool has_user_info = false;
  // A host with an xn-- label: may render as letters that look like another
  // site's.
  bool international = false;
};

struct UpiInfo {
  // pa: the payee's UPI ID ("name@bank"). Always valid when kind is kUpi.
  std::string payee_id;
  // pn: the name the code CLAIMS. Anyone can type any name into a code.
  std::u16string payee_name;
  // am: digits with at most two decimals, or empty when the payer chooses.
  std::string amount;
  // cu: INR unless the code says otherwise.
  std::string currency;
  // tn: the note.
  std::u16string note;
  // The name or note claims the payer will RECEIVE money (refund, prize,
  // cashback...). A UPI code can only take money; this is the common scam.
  bool claims_you_receive = false;
};

struct WifiInfo {
  std::u16string ssid;
  // WPA, WEP, SAE, nopass... as the code states it; empty when unstated.
  std::string security;
  std::u16string password;
  bool hidden = false;
};

struct ContactInfo {
  std::u16string name;
  std::u16string organization;
  std::vector<std::u16string> phones;
  std::vector<std::u16string> emails;
};

struct QrContent {
  QrContent();
  QrContent(const QrContent&);
  QrContent& operator=(const QrContent&);
  ~QrContent();

  Kind kind = Kind::kText;
  // The whole payload, cleaned for display and for the clipboard (see
  // SanitizeForDisplay) but not shortened.
  std::u16string text;
  LinkInfo link;
  UpiInfo upi;
  WifiInfo wifi;
  ContactInfo contact;
};

// Reads one decoded payload (UTF-8).
QrContent ClassifyPayload(std::string_view payload);

// Removes what can make text lie about itself: C0/C1 control characters
// (except tab and newline), and bidirectional overrides, embeddings and
// isolates, which can reorder "moc.knab" into "bank.com" on screen. Invalid
// UTF-8 becomes U+FFFD.
std::u16string SanitizeForDisplay(std::string_view utf8);

}  // namespace zephyrus::qr

#endif  // CHROME_BROWSER_ZEPHYRUS_QR_QR_PAYLOAD_H_
