// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/services/zephyrus_qr/qr_decode.h"

#include <algorithm>
#include <memory>
#include <string_view>

#include "base/check_op.h"
#include "base/i18n/icu_string_conversions.h"
#include "base/memory/raw_ptr.h"
#include "base/strings/string_util.h"
#include "third_party/skia/include/core/SkBitmap.h"
#include "third_party/skia/include/core/SkImageInfo.h"
#include "third_party/zephyrus_quirc/src/quirc.h"

namespace zephyrus::qr {

namespace {

// quirc wants a few pixels per module. A code saved at one pixel per module
// (common for generated codes) is scaled up, nearest-neighbour so the modules
// stay sharp, until its shorter side is at least this.
constexpr int kMinScannedSide = 240;

// The ECI assignments ISO 18004 / AIM ECI define for character sets, as ICU
// names. 0 (none declared) is handled by the caller.
const char* CharsetForEci(uint32_t eci) {
  switch (eci) {
    case 1:
    case 3:
      return "ISO-8859-1";
    case 4:
      return "ISO-8859-2";
    case 5:
      return "ISO-8859-3";
    case 6:
      return "ISO-8859-4";
    case 7:
      return "ISO-8859-5";
    case 8:
      return "ISO-8859-6";
    case 9:
      return "ISO-8859-7";
    case 10:
      return "ISO-8859-8";
    case 11:
      return "ISO-8859-9";
    case 12:
      return "ISO-8859-10";
    case 13:
      return "windows-874";
    case 15:
      return "ISO-8859-13";
    case 16:
      return "ISO-8859-14";
    case 17:
      return "ISO-8859-15";
    case 18:
      return "ISO-8859-16";
    case 20:
      return "Shift_JIS";
    case 21:
      return "windows-1250";
    case 22:
      return "windows-1251";
    case 23:
      return "windows-1252";
    case 24:
      return "windows-1256";
    case 25:
      return "UTF-16BE";
    case 26:
      return "UTF-8";
    case 27:
      return "US-ASCII";
    case 28:
      return "Big5";
    case 29:
      return "GBK";
    case 30:
      return "EUC-KR";
    default:
      return nullptr;
  }
}

std::string Latin1ToUtf8(std::string_view bytes) {
  std::string out;
  out.reserve(bytes.size() * 2);
  for (const char c : bytes) {
    const uint8_t b = static_cast<uint8_t>(c);
    if (b < 0x80) {
      out.push_back(static_cast<char>(b));
    } else {
      out.push_back(static_cast<char>(0xC0 | (b >> 6)));
      out.push_back(static_cast<char>(0x80 | (b & 0x3F)));
    }
  }
  return out;
}

// One grayscale frame, padded and scaled, ready to copy into quirc.
struct Frame {
  int width = 0;
  int height = 0;
  std::vector<uint8_t> luma;
};

// Luminance of `bitmap` composited over white, scaled up when small and
// surrounded by a white margin (a code cropped right to its edge has no quiet
// zone, which the finder needs).
Frame MakeFrame(const SkBitmap& source) {
  // A fixed byte order (R, G, B, A, premultiplied), whatever `source` uses.
  SkBitmap rgba;
  const SkImageInfo info =
      SkImageInfo::Make(source.width(), source.height(),
                        kRGBA_8888_SkColorType, kPremul_SkAlphaType);
  if (!rgba.tryAllocPixels(info) ||
      !source.readPixels(info, rgba.getPixels(), rgba.rowBytes(), 0, 0)) {
    return {};
  }

  const int w = rgba.width();
  const int h = rgba.height();
  const int shorter = std::min(w, h);
  const int longer = std::max(w, h);
  int scale = 1;
  if (shorter < kMinScannedSide) {
    scale = (kMinScannedSide + shorter - 1) / shorter;
  }
  const auto margin_for = [longer](int s) {
    return std::max(16, (longer * s) / 16);
  };
  // Keep the scaled, padded frame within kMaxSide on both axes.
  while (scale > 1 && longer * scale + 2 * margin_for(scale) > kMaxSide) {
    --scale;
  }
  const int pad = margin_for(scale);

  Frame frame;
  frame.width = w * scale + 2 * pad;
  frame.height = h * scale + 2 * pad;
  frame.luma.assign(static_cast<size_t>(frame.width) * frame.height, 255);

  for (int y = 0; y < h; ++y) {
    // SAFETY: row `y` of an RGBA_8888 bitmap holds w * 4 bytes.
    const auto row = UNSAFE_BUFFERS(base::span(
        static_cast<const uint8_t*>(rgba.getAddr(0, y)),
        static_cast<size_t>(w) * 4));
    for (int x = 0; x < w; ++x) {
      const auto px = row.subspan(static_cast<size_t>(x) * 4, 4u);
      // Premultiplied: over white is channel + (255 - alpha).
      const int under = 255 - px[3];
      const int r = px[0] + under;
      const int g = px[1] + under;
      const int b = px[2] + under;
      const uint8_t l =
          static_cast<uint8_t>(std::min(255, (r * 77 + g * 150 + b * 29) >> 8));
      for (int sy = 0; sy < scale; ++sy) {
        const size_t at =
            static_cast<size_t>(pad + y * scale + sy) * frame.width + pad +
            static_cast<size_t>(x) * scale;
        std::ranges::fill(
            base::span(frame.luma).subspan(at, static_cast<size_t>(scale)), l);
      }
    }
  }
  return frame;
}

struct QuircDeleter {
  void operator()(quirc* q) const { quirc_destroy(q); }
};

// Runs quirc over `luma` (width x height) and appends new payloads to `out`.
void Scan(const Frame& frame,
          bool inverted,
          std::vector<std::string>& out) {
  std::unique_ptr<quirc, QuircDeleter> q(quirc_new());
  if (!q || quirc_resize(q.get(), frame.width, frame.height) < 0) {
    return;
  }
  int w = 0;
  int h = 0;
  uint8_t* buffer = quirc_begin(q.get(), &w, &h);
  CHECK_EQ(w, frame.width);
  CHECK_EQ(h, frame.height);
  // SAFETY: quirc_resize() allocated exactly width * height bytes, and
  // quirc_begin() reported those dimensions back.
  auto dest = UNSAFE_BUFFERS(
      base::span(buffer, static_cast<size_t>(w) * static_cast<size_t>(h)));
  if (inverted) {
    std::ranges::transform(frame.luma, dest.begin(),
                           [](uint8_t v) { return uint8_t{255} - v; });
  } else {
    dest.copy_from(frame.luma);
  }
  quirc_end(q.get());

  // Both are several KB; keep them off the stack.
  auto code = std::make_unique<quirc_code>();
  auto data = std::make_unique<quirc_data>();
  const int count = quirc_count(q.get());
  for (int i = 0; i < count && out.size() < kMaxCodes; ++i) {
    quirc_extract(q.get(), i, code.get());
    quirc_decode_error_t err = quirc_decode(code.get(), data.get());
    if (err == QUIRC_ERROR_DATA_ECC) {
      quirc_flip(code.get());
      err = quirc_decode(code.get(), data.get());
    }
    if (err != QUIRC_SUCCESS || data->payload_len <= 0 ||
        data->payload_len > QUIRC_MAX_PAYLOAD) {
      continue;
    }
    std::string text = PayloadToUtf8(
        base::span(data->payload).first(static_cast<size_t>(data->payload_len)),
        data->eci, data->data_type == QUIRC_DATA_TYPE_KANJI);
    if (!text.empty() && std::ranges::find(out, text) == out.end()) {
      out.push_back(std::move(text));
    }
  }
}

}  // namespace

std::string PayloadToUtf8(base::span<const uint8_t> payload,
                          uint32_t eci,
                          bool kanji) {
  const std::string_view bytes(reinterpret_cast<const char*>(payload.data()),
                               payload.size());
  const char* charset = CharsetForEci(eci);
  if (!charset && kanji) {
    charset = "Shift_JIS";
  }
  if (!charset || std::string_view(charset) == "UTF-8") {
    if (base::IsStringUTF8AllowingNoncharacters(bytes)) {
      return std::string(bytes);
    }
    return Latin1ToUtf8(bytes);
  }
  std::string converted;
  if (base::ConvertToUtf8AndNormalize(bytes, charset, &converted)) {
    return converted;
  }
  return Latin1ToUtf8(bytes);
}

std::vector<std::string> DecodeQrCodes(const SkBitmap& bitmap) {
  std::vector<std::string> found;
  if (bitmap.drawsNothing() || bitmap.width() > kMaxSide ||
      bitmap.height() > kMaxSide) {
    return found;
  }
  const Frame frame = MakeFrame(bitmap);
  if (frame.luma.empty()) {
    return found;
  }
  Scan(frame, /*inverted=*/false, found);
  if (found.empty()) {
    Scan(frame, /*inverted=*/true, found);
  }
  return found;
}

}  // namespace zephyrus::qr
