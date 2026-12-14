// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/zephyrus/agent/my_details.h"

#include <string>

#include "components/os_crypt/async/browser/test_utils.h"
#include "components/os_crypt/async/common/encryptor.h"
#include "components/prefs/testing_pref_service.h"
#include "testing/gtest/include/gtest/gtest.h"

namespace zephyrus::agent {
namespace {

MyDetails Rohan() {
  return {{"full_name", "Rohan Sharma"},
          {"gender", "Male"},
          {"date_of_birth", "2001-08-15"},
          {"mobile", "9876543210"},
          {"email", "rohan@example.com"},
          {"aadhaar", "1234 5678 9012"},
          {"state", "Maharashtra"}};
}

TEST(MyDetailsTest, PlaceholdersBecomeTheSavedValues) {
  std::string missing;
  EXPECT_EQ(SubstituteDetails("{{mobile}}", Rohan(), &missing), "9876543210");
  EXPECT_EQ(SubstituteDetails("Call {{mobile}} or mail {{email}}.", Rohan(),
                              &missing),
            "Call 9876543210 or mail rohan@example.com.");
  EXPECT_EQ(SubstituteDetails("no placeholders", Rohan(), &missing),
            "no placeholders");
}

TEST(MyDetailsTest, ADateTakesTheFormatTheFieldWants) {
  std::string missing;
  EXPECT_EQ(SubstituteDetails("{{date_of_birth}}", Rohan(), &missing),
            "15/08/2001");
  EXPECT_EQ(SubstituteDetails("{{date_of_birth:YYYY-MM-DD}}", Rohan(), &missing),
            "2001-08-15");
  EXPECT_EQ(SubstituteDetails("{{date_of_birth:DD MMM YYYY}}", Rohan(), &missing),
            "15 Aug 2001");
  EXPECT_EQ(SubstituteDetails("{{date_of_birth:MM}}", Rohan(), &missing), "08");
  EXPECT_EQ(SubstituteDetails("{{date_of_birth:MMM}}", Rohan(), &missing), "Aug");
}

// A form must never receive the literal text "{{pan}}": an unknown or unsaved
// placeholder types nothing at all and says which one was missing.
TEST(MyDetailsTest, AMissingDetailTypesNothing) {
  std::string missing;
  EXPECT_FALSE(SubstituteDetails("{{pan}}", Rohan(), &missing));
  EXPECT_EQ(missing, "pan");
  EXPECT_FALSE(SubstituteDetails("{{not_a_field}}", Rohan(), &missing));
  EXPECT_FALSE(SubstituteDetails("{{date_of_birth:QQ}}", Rohan(), &missing));
}

// What goes back to the model shows the placeholder, never the value -- as
// typed, and as a page reformats it.
TEST(MyDetailsTest, PrivateValuesAreHiddenFromTheModel) {
  const std::string seen = RedactDetails(
      R"({"value":"9876543210","text":"Mobile: 98765 43210, DOB 15/08/2001, )"
      R"(mail ROHAN@example.com, Aadhaar 1234-5678-9012, state Maharashtra"})",
      Rohan());
  EXPECT_EQ(seen.find("9876"), std::string::npos) << seen;
  EXPECT_EQ(seen.find("15/08/2001"), std::string::npos) << seen;
  EXPECT_EQ(seen.find("rohan@"), std::string::npos) << seen;
  EXPECT_EQ(seen.find("ROHAN@"), std::string::npos) << seen;
  EXPECT_EQ(seen.find("5678"), std::string::npos) << seen;
  EXPECT_NE(seen.find("{{mobile}}"), std::string::npos) << seen;
  // Not hidden: the model needs it to pick from a list of states.
  EXPECT_NE(seen.find("Maharashtra"), std::string::npos) << seen;
}

TEST(MyDetailsTest, ThePromptShowsChoicesButNotPrivateValues) {
  const std::string block = DetailsPromptBlock(Rohan());
  EXPECT_NE(block.find("Male"), std::string::npos);
  EXPECT_NE(block.find("Maharashtra"), std::string::npos);
  EXPECT_NE(block.find("{{mobile}}"), std::string::npos);
  EXPECT_EQ(block.find("9876543210"), std::string::npos);
  EXPECT_EQ(block.find("2001"), std::string::npos);
  EXPECT_EQ(DetailsPromptBlock(MyDetails()), "");
}

TEST(MyDetailsTest, SavedEncryptedAndReadBack) {
  TestingPrefServiceSimple prefs;
  RegisterMyDetailsPrefs(prefs.registry());
  scoped_refptr<os_crypt_async::TestEncryptor> encryptor =
      os_crypt_async::GetTestEncryptorForTesting();
  ASSERT_TRUE(SaveMyDetails(prefs, *encryptor, Rohan()));
  EXPECT_EQ(prefs.GetString(kMyDetailsPref).find("9876543210"),
            std::string::npos);
  std::optional<MyDetails> back = LoadMyDetails(prefs, *encryptor);
  ASSERT_TRUE(back);
  EXPECT_EQ(*back, Rohan());
}

// A page that writes "{{aadhaar}}" into its own text must not be able to get
// the number typed into its form on a task that was never about forms.
TEST(MyDetailsTest, PrivateValuesOnlyForATaskAboutAForm) {
  EXPECT_TRUE(TaskWantsAForm("Fill the scholarship application with my details"));
  EXPECT_TRUE(TaskWantsAForm("Book a train ticket to Pune"));
  EXPECT_FALSE(TaskWantsAForm("Summarise this article"));
  EXPECT_FALSE(TaskWantsAForm("Play Kesariya on YouTube"));
  std::string missing;
  EXPECT_FALSE(SubstituteDetails("{{aadhaar}}", VisibleDetailsOnly(Rohan()),
                                 &missing));
  EXPECT_EQ(SubstituteDetails("{{state}}", VisibleDetailsOnly(Rohan()), &missing),
            "Maharashtra");
}

}  // namespace
}  // namespace zephyrus::agent
