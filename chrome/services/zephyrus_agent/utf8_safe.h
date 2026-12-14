// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_SERVICES_ZEPHYRUS_AGENT_UTF8_SAFE_H_
#define CHROME_SERVICES_ZEPHYRUS_AGENT_UTF8_SAFE_H_

#include <string>
#include <string_view>

#include "base/strings/string_util.h"
#include "base/strings/utf_string_conversions.h"

namespace zephyrus::agent {

// Text on its way into the Rust kernel. cxx's rust::Str and rust::String
// ABORT the process on invalid UTF-8, and page text is not always valid:
// MEASURED on wss.mahadiscom.in (S6, 2026-12-14), a Devanagari character cut
// in half killed the kernel mid-task, and the user saw "the agent stopped
// unexpectedly" with nothing in the trace. Invalid bytes become U+FFFD.
inline std::string Utf8Safe(std::string_view text) {
  if (base::IsStringUTF8AllowingNoncharacters(text)) {
    return std::string(text);
  }
  return base::UTF16ToUTF8(base::UTF8ToUTF16(text));
}

}  // namespace zephyrus::agent

#endif  // CHROME_SERVICES_ZEPHYRUS_AGENT_UTF8_SAFE_H_
