// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_SERVICES_ZEPHYRUS_QR_QR_DECODE_H_
#define CHROME_SERVICES_ZEPHYRUS_QR_QR_DECODE_H_

#include <stddef.h>
#include <stdint.h>

#include <string>
#include <vector>

#include "base/containers/span.h"

class SkBitmap;

namespace zephyrus::qr {

// A larger image is refused rather than scanned: quirc's working memory is
// width * height bytes plus a flood-fill stack, and the browser never sends
// more than 2048 on a side.
inline constexpr int kMaxSide = 4096;

// At most this many distinct codes are returned from one image.
inline constexpr size_t kMaxCodes = 8;

// Finds every QR code in `bitmap` and returns each distinct payload as UTF-8,
// in the order found. Transparent pixels count as white (a code drawn on a
// transparent background is dark-on-white to a person). When nothing is found
// the image is tried again with light and dark swapped, for light-on-dark
// codes. A code that fails to decode is retried mirrored (ISO 18004:2015
// allows that). Empty when nothing decodes, or the image is empty or larger
// than kMaxSide.
std::vector<std::string> DecodeQrCodes(const SkBitmap& bitmap);

// Turns one decoded payload into UTF-8. `eci` is the code's ECI assignment
// (0 when it declared none) and `kanji` whether it used Kanji mode, whose
// bytes are Shift-JIS. Without an ECI the bytes are taken as UTF-8 when they
// are valid UTF-8 and as ISO-8859-1 (the standard's default) otherwise. Never
// fails: bytes no charset accepts end up as ISO-8859-1, which maps every byte.
std::string PayloadToUtf8(base::span<const uint8_t> payload,
                          uint32_t eci,
                          bool kanji);

}  // namespace zephyrus::qr

#endif  // CHROME_SERVICES_ZEPHYRUS_QR_QR_DECODE_H_
