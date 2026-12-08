// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/zephyrus/qr/qr_payload.h"

#include "testing/gmock/include/gmock/gmock.h"
#include "testing/gtest/include/gtest/gtest.h"

namespace zephyrus::qr {
namespace {

using ::testing::ElementsAre;

TEST(ZephyrusQrPayloadTest, HttpsLink) {
  const QrContent c = ClassifyPayload("https://pay.secure.example.co.uk/x?y=1");
  ASSERT_EQ(c.kind, Kind::kLink);
  EXPECT_EQ(c.link.url, GURL("https://pay.secure.example.co.uk/x?y=1"));
  EXPECT_EQ(c.link.origin, u"pay.secure.example.co.uk");
  EXPECT_EQ(c.link.registrable_domain, "example.co.uk");
  EXPECT_FALSE(c.link.not_https);
  EXPECT_FALSE(c.link.ip_address);
  EXPECT_FALSE(c.link.has_user_info);
  EXPECT_FALSE(c.link.international);
}

TEST(ZephyrusQrPayloadTest, LinkRedFlags) {
  EXPECT_TRUE(ClassifyPayload("http://example.com").link.not_https);
  EXPECT_TRUE(ClassifyPayload("https://192.168.1.7/login").link.ip_address);
  const QrContent userinfo =
      ClassifyPayload("https://www.sbi.co.in@evil.example/login");
  ASSERT_EQ(userinfo.kind, Kind::kLink);
  EXPECT_TRUE(userinfo.link.has_user_info);
  // The host shown is the real one, not the decoration before "@".
  EXPECT_EQ(userinfo.link.origin, u"evil.example");
  EXPECT_TRUE(ClassifyPayload("https://xn--pypal-4ve.com/").link.international);
}

TEST(ZephyrusQrPayloadTest, OtherSchemesAreNeverLinks) {
  for (const char* p : {"javascript:alert(1)", "data:text/html,hi",
                        "file:///C:/Windows/win.ini", "chrome://settings",
                        "tel:+911234567890", "mailto:a@b.example",
                        "intent://x#Intent;end", "www.example.com"}) {
    EXPECT_EQ(ClassifyPayload(p).kind, Kind::kText) << p;
  }
}

TEST(ZephyrusQrPayloadTest, Upi) {
  const QrContent c = ClassifyPayload(
      "upi://pay?pa=chaiwala@okaxis&pn=Ramu%20Chai&am=20.50&tn=Tea&cu=INR");
  ASSERT_EQ(c.kind, Kind::kUpi);
  EXPECT_EQ(c.upi.payee_id, "chaiwala@okaxis");
  EXPECT_EQ(c.upi.payee_name, u"Ramu Chai");
  EXPECT_EQ(c.upi.amount, "20.50");
  EXPECT_EQ(c.upi.currency, "INR");
  EXPECT_EQ(c.upi.note, u"Tea");
  EXPECT_FALSE(c.upi.claims_you_receive);
}

TEST(ZephyrusQrPayloadTest, UpiIsCaseInsensitiveAndDefaultsToInr) {
  const QrContent c = ClassifyPayload("UPI://PAY?PA=shop@ybl");
  ASSERT_EQ(c.kind, Kind::kUpi);
  EXPECT_EQ(c.upi.payee_id, "shop@ybl");
  EXPECT_EQ(c.upi.amount, "");
  EXPECT_EQ(c.upi.currency, "INR");
}

TEST(ZephyrusQrPayloadTest, UpiReceiveBaitIsFlagged) {
  EXPECT_TRUE(ClassifyPayload("upi://pay?pa=x@ybl&pn=Refund%20Desk")
                  .upi.claims_you_receive);
  EXPECT_TRUE(ClassifyPayload("upi://pay?pa=x@ybl&tn=Scan%20to%20RECEIVE")
                  .upi.claims_you_receive);
}

TEST(ZephyrusQrPayloadTest, MalformedUpiIsText) {
  for (const char* p : {
           "upi://pay?pn=NoPayee",                      // no pa
           "upi://pay?pa=no-at-sign",                   // not an ID
           "upi://pay?pa=a@b&am=1e9",                   // not an amount
           "upi://pay?pa=a@b&am=1.234",                 // three decimals
           "upi://pay?pa=good@ybl&pa=evil@ybl",         // two payees
           "upi://pay?pa=a@b&cu=RUPEES",                // not a currency
       }) {
    EXPECT_EQ(ClassifyPayload(p).kind, Kind::kText) << p;
  }
  // The same key twice with the same value is harmless.
  EXPECT_EQ(ClassifyPayload("upi://pay?pa=a@ybl&pa=a@ybl").kind, Kind::kUpi);
}

TEST(ZephyrusQrPayloadTest, Wifi) {
  const QrContent c =
      ClassifyPayload("WIFI:T:WPA;S:Cafe\\;Guest;P:pa\\:ss\\\\word;H:true;;");
  ASSERT_EQ(c.kind, Kind::kWifi);
  EXPECT_EQ(c.wifi.ssid, u"Cafe;Guest");
  EXPECT_EQ(c.wifi.security, "WPA");
  EXPECT_EQ(c.wifi.password, u"pa:ss\\word");
  EXPECT_TRUE(c.wifi.hidden);
}

TEST(ZephyrusQrPayloadTest, OpenWifiAndOrderIndependence) {
  const QrContent c = ClassifyPayload("wifi:S:Library;T:nopass;;");
  ASSERT_EQ(c.kind, Kind::kWifi);
  EXPECT_EQ(c.wifi.ssid, u"Library");
  EXPECT_EQ(c.wifi.security, "NOPASS");
  EXPECT_EQ(c.wifi.password, u"");
}

TEST(ZephyrusQrPayloadTest, WifiWithoutANameIsText) {
  EXPECT_EQ(ClassifyPayload("WIFI:T:WPA;P:secret;;").kind, Kind::kText);
}

TEST(ZephyrusQrPayloadTest, Vcard) {
  const QrContent c = ClassifyPayload(
      "BEGIN:VCARD\r\nVERSION:3.0\r\nN:Sharma;Asha;;;\r\nFN:Asha Sharma\r\n"
      "ORG:Acme;Sales\r\nTEL;TYPE=CELL:+91 98765 43210\r\n"
      "EMAIL:asha@acme.example\r\nNOTE:long\r\n  folded\r\nEND:VCARD");
  ASSERT_EQ(c.kind, Kind::kContact);
  EXPECT_EQ(c.contact.name, u"Asha Sharma");
  EXPECT_EQ(c.contact.organization, u"Acme, Sales");
  EXPECT_THAT(c.contact.phones, ElementsAre(u"+91 98765 43210"));
  EXPECT_THAT(c.contact.emails, ElementsAre(u"asha@acme.example"));
}

TEST(ZephyrusQrPayloadTest, VcardFallsBackToStructuredName) {
  const QrContent c =
      ClassifyPayload("BEGIN:VCARD\nN:Rao;Vikram\nTEL:123\nEND:VCARD");
  ASSERT_EQ(c.kind, Kind::kContact);
  EXPECT_EQ(c.contact.name, u"Vikram Rao");
}

TEST(ZephyrusQrPayloadTest, Mecard) {
  const QrContent c = ClassifyPayload(
      "MECARD:N:Rao,Vikram;TEL:+911112223334;EMAIL:v@x.example;;");
  ASSERT_EQ(c.kind, Kind::kContact);
  EXPECT_EQ(c.contact.name, u"Vikram Rao");
  EXPECT_THAT(c.contact.phones, ElementsAre(u"+911112223334"));
  EXPECT_THAT(c.contact.emails, ElementsAre(u"v@x.example"));
}

TEST(ZephyrusQrPayloadTest, EmptyCardIsText) {
  EXPECT_EQ(ClassifyPayload("MECARD:;;").kind, Kind::kText);
  EXPECT_EQ(ClassifyPayload("BEGIN:VCARD\nEND:VCARD").kind, Kind::kText);
}

TEST(ZephyrusQrPayloadTest, PlainText) {
  const QrContent c = ClassifyPayload("Table 12 - ask for the menu");
  EXPECT_EQ(c.kind, Kind::kText);
  EXPECT_EQ(c.text, u"Table 12 - ask for the menu");
}

TEST(ZephyrusQrPayloadTest, SanitizeRemovesBidiAndControls) {
  // U+202E RIGHT-TO-LEFT OVERRIDE would show "moc.knab" as "bank.com".
  EXPECT_EQ(SanitizeForDisplay("evil\xE2\x80\xAE" "moc.knab"),
            u"evilmoc.knab");
  EXPECT_EQ(SanitizeForDisplay("a\x07" "b\r\nc\td\x1B[31m"), u"ab\nc\td[31m");
  EXPECT_EQ(SanitizeForDisplay("\xC2\x85x"), u"x");  // C1 NEXT LINE
  EXPECT_EQ(SanitizeForDisplay("\xFF"), u"\uFFFD");
}

TEST(ZephyrusQrPayloadTest, DisplayedFieldsAreSanitized) {
  const QrContent c =
      ClassifyPayload("upi://pay?pa=a@ybl&pn=Shop%E2%80%AEevil");
  ASSERT_EQ(c.kind, Kind::kUpi);
  EXPECT_EQ(c.upi.payee_name, u"Shopevil");
}

}  // namespace
}  // namespace zephyrus::qr
