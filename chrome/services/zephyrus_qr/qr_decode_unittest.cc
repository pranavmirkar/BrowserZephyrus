// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/services/zephyrus_qr/qr_decode.h"

#include <string>
#include <vector>

#include "base/base_paths.h"
#include "base/containers/span.h"
#include "base/environment.h"
#include "base/files/file_path.h"
#include "base/files/file_util.h"
#include "base/path_service.h"
#include "base/strings/strcat.h"
#include "base/run_loop.h"
#include "base/test/bind.h"
#include "base/test/task_environment.h"
#include "chrome/services/zephyrus_qr/public/mojom/qr_decoder.mojom.h"
#include "chrome/services/zephyrus_qr/qr_decoder_service.h"
#include "components/qr_code_generator/qr_code_generator.h"
#include "mojo/public/cpp/base/big_buffer.h"
#include "mojo/public/cpp/bindings/remote.h"
#include "testing/gmock/include/gmock/gmock.h"
#include "testing/gtest/include/gtest/gtest.h"
#include "third_party/skia/include/core/SkBitmap.h"
#include "third_party/skia/include/core/SkCanvas.h"
#include "third_party/skia/include/core/SkImage.h"
#include "ui/gfx/codec/png_codec.h"

namespace zephyrus::qr {
namespace {

using ::testing::ElementsAre;
using ::testing::IsEmpty;

struct DrawOptions {
  int module_px = 4;
  int quiet_modules = 4;
  bool inverted = false;
  bool transparent_background = false;
  bool mirrored = false;
};

// Draws a real QR code for `text`, made by Chromium's own generator (the one
// behind "Create QR code for this page"), so these tests decode codes nobody
// hand-tuned for quirc.
SkBitmap DrawCode(std::string_view text, const DrawOptions& o = {}) {
  auto code = qr_code_generator::GenerateCode(base::as_byte_span(text));
  CHECK(code.has_value());
  const int n = code->qr_size;
  const int side = (n + 2 * o.quiet_modules) * o.module_px;
  SkBitmap bitmap;
  bitmap.allocN32Pixels(side, side);
  const SkColor dark = o.inverted ? SK_ColorWHITE : SK_ColorBLACK;
  const SkColor light = o.transparent_background ? SK_ColorTRANSPARENT
                        : o.inverted             ? SK_ColorBLACK
                                                 : SK_ColorWHITE;
  bitmap.eraseColor(light);
  for (int y = 0; y < n; ++y) {
    for (int x = 0; x < n; ++x) {
      if (!(code->data[static_cast<size_t>(y * n + x)] & 1)) {
        continue;
      }
      const int dx = o.mirrored ? (n - 1 - x) : x;
      bitmap.erase(dark, SkIRect::MakeXYWH(
                             (dx + o.quiet_modules) * o.module_px,
                             (y + o.quiet_modules) * o.module_px,
                             o.module_px, o.module_px));
    }
  }
  return bitmap;
}

constexpr char kUrl[] = "https://example.com/menu?table=12";

TEST(ZephyrusQrDecodeTest, DecodesAGeneratedCode) {
  EXPECT_THAT(DecodeQrCodes(DrawCode(kUrl)), ElementsAre(kUrl));
}

// Negative control: the same pipeline over an image with no code in it must
// find nothing, or every passing test above proves nothing.
TEST(ZephyrusQrDecodeTest, BlankImageFindsNothing) {
  SkBitmap blank;
  blank.allocN32Pixels(300, 300);
  blank.eraseColor(SK_ColorWHITE);
  EXPECT_THAT(DecodeQrCodes(blank), IsEmpty());
}

TEST(ZephyrusQrDecodeTest, NoiseFindsNothing) {
  SkBitmap noise;
  noise.allocN32Pixels(256, 256);
  // A fixed LCG, so a failure here reproduces.
  uint32_t state = 12345;
  for (int y = 0; y < 256; ++y) {
    for (int x = 0; x < 256; ++x) {
      state = state * 1664525u + 1013904223u;
      noise.erase((state >> 31) ? SK_ColorBLACK : SK_ColorWHITE,
                  SkIRect::MakeXYWH(x, y, 1, 1));
    }
  }
  EXPECT_THAT(DecodeQrCodes(noise), IsEmpty());
}

// Negative control for the mirrored case: knock out one finder pattern and
// the same code must stop decoding.
TEST(ZephyrusQrDecodeTest, CodeWithoutAFinderFindsNothing) {
  SkBitmap bitmap = DrawCode(kUrl);
  bitmap.erase(SK_ColorWHITE, SkIRect::MakeXYWH(4 * 4, 4 * 4, 7 * 4, 7 * 4));
  EXPECT_THAT(DecodeQrCodes(bitmap), IsEmpty());
}

// One pixel per module and no quiet zone: how generated codes are often
// saved, and cropped screenshots look like.
TEST(ZephyrusQrDecodeTest, DecodesATinyCroppedCode) {
  EXPECT_THAT(
      DecodeQrCodes(DrawCode(kUrl, {.module_px = 1, .quiet_modules = 0})),
      ElementsAre(kUrl));
}

TEST(ZephyrusQrDecodeTest, DecodesLightOnDark) {
  EXPECT_THAT(DecodeQrCodes(DrawCode(kUrl, {.inverted = true})),
              ElementsAre(kUrl));
}

TEST(ZephyrusQrDecodeTest, TransparentBackgroundCountsAsWhite) {
  EXPECT_THAT(DecodeQrCodes(DrawCode(kUrl, {.transparent_background = true})),
              ElementsAre(kUrl));
}

TEST(ZephyrusQrDecodeTest, DecodesAMirroredCode) {
  EXPECT_THAT(DecodeQrCodes(DrawCode(kUrl, {.mirrored = true})),
              ElementsAre(kUrl));
}

TEST(ZephyrusQrDecodeTest, FindsTwoCodesAndDropsDuplicates) {
  const SkBitmap a = DrawCode("first");
  const SkBitmap b = DrawCode("second");
  SkBitmap both;
  both.allocN32Pixels(a.width() * 3 + b.width(), a.height());
  both.eraseColor(SK_ColorWHITE);
  SkCanvas canvas(both);
  canvas.drawImage(a.asImage(), 0, 0);
  canvas.drawImage(a.asImage(), a.width(), 0);
  canvas.drawImage(b.asImage(), a.width() * 3, 0);
  EXPECT_THAT(DecodeQrCodes(both), testing::UnorderedElementsAre("first",
                                                                 "second"));
}

TEST(ZephyrusQrDecodeTest, KeepsUtf8) {
  const std::string upi =
      "upi://pay?pa=chai@okbank&pn=Ch\xC3\xA4i Wala&am=20&cu=INR";
  EXPECT_THAT(DecodeQrCodes(DrawCode(upi)), ElementsAre(upi));
}

TEST(ZephyrusQrDecodeTest, RefusesAnOversizedImage) {
  SkBitmap huge;
  huge.setInfo(SkImageInfo::MakeN32Premul(kMaxSide + 1, 8));
  EXPECT_THAT(DecodeQrCodes(huge), IsEmpty());
}

TEST(ZephyrusQrPayloadTest, BytesWithoutEciAreUtf8WhenValid) {
  EXPECT_EQ(PayloadToUtf8(base::as_byte_span(std::string_view("caf\xC3\xA9")),
                          0, false),
            "caf\xC3\xA9");
}

TEST(ZephyrusQrPayloadTest, BytesWithoutEciFallBackToLatin1) {
  EXPECT_EQ(
      PayloadToUtf8(base::as_byte_span(std::string_view("caf\xE9")), 0, false),
      "caf\xC3\xA9");
}

TEST(ZephyrusQrPayloadTest, KanjiIsShiftJis) {
  // "日本" in Shift-JIS.
  EXPECT_EQ(PayloadToUtf8(base::as_byte_span(std::string_view("\x93\xFA\x96\x7B")),
                          0, true),
            "\xE6\x97\xA5\xE6\x9C\xAC");
}

TEST(ZephyrusQrPayloadTest, DeclaredUtf8ThatIsNotFallsBackToLatin1) {
  EXPECT_EQ(
      PayloadToUtf8(base::as_byte_span(std::string_view("\xFF")), 26, false),
      "\xC3\xBF");
}

// Through a real mojo pipe, so the generated bindings are under test too.
TEST(ZephyrusQrServiceTest, DecodesAPngOverMojo) {
  base::test::TaskEnvironment env;
  mojo::Remote<mojom::QrDecoder> remote;
  QrDecoderService service(remote.BindNewPipeAndPassReceiver());

  auto png = gfx::PNGCodec::EncodeBGRASkBitmap(DrawCode(kUrl),
                                               /*discard_transparency=*/false);
  ASSERT_TRUE(png.has_value());

  base::RunLoop run;
  remote->Decode(mojo_base::BigBuffer(*png),
                 base::BindLambdaForTesting(
                     [&](bool image_ok, const std::vector<std::string>& got) {
                       EXPECT_TRUE(image_ok);
                       EXPECT_THAT(got, ElementsAre(kUrl));
                       run.Quit();
                     }));
  run.Run();
}

// A PNG over BigBuffer's inline limit (64 KB) travels in shared memory, and
// the service must read it from there. Found on the hidden desktop: the
// photo-sized images crashed the decoder process while small ones worked.
TEST(ZephyrusQrServiceTest, DecodesAPngLargerThanTheInlineLimit) {
  base::test::TaskEnvironment env;
  mojo::Remote<mojom::QrDecoder> remote;
  QrDecoderService service(remote.BindNewPipeAndPassReceiver());

  base::FilePath data;
  ASSERT_TRUE(base::PathService::Get(base::DIR_SRC_TEST_DATA_ROOT, &data));
  const std::optional<std::vector<uint8_t>> png = base::ReadFileToBytes(
      data.AppendASCII("chrome/services/zephyrus_qr/test/data/photo_link.png"));
  ASSERT_TRUE(png.has_value());
  ASSERT_GT(png->size(), 64u * 1024);
  mojo_base::BigBuffer buffer(*png);
  ASSERT_EQ(buffer.storage_type(),
            mojo_base::BigBuffer::StorageType::kSharedMemory);

  base::RunLoop run;
  remote->Decode(std::move(buffer),
                 base::BindLambdaForTesting(
                     [&](bool image_ok, const std::vector<std::string>& got) {
                       EXPECT_TRUE(image_ok);
                       EXPECT_THAT(got, ElementsAre(kUrl));
                       run.Quit();
                     }));
  run.Run();
}

TEST(ZephyrusQrServiceTest, RejectsBytesThatAreNotAPng) {
  base::test::TaskEnvironment env;
  mojo::Remote<mojom::QrDecoder> remote;
  QrDecoderService service(remote.BindNewPipeAndPassReceiver());

  const std::vector<uint8_t> junk = {'n', 'o', 't', ' ', 'p', 'n', 'g'};
  base::RunLoop run;
  remote->Decode(mojo_base::BigBuffer(junk),
                 base::BindLambdaForTesting(
                     [&](bool image_ok, const std::vector<std::string>& got) {
                       EXPECT_FALSE(image_ok);
                       EXPECT_THAT(got, IsEmpty());
                       run.Quit();
                     }));
  run.Run();
}

// "Scan QR code on this page": the browser sends its own capture of the
// viewport as a bitmap. A page-sized picture with two codes among other dark
// shapes, both read, in the order quirc finds them.
TEST(ZephyrusQrServiceTest, DecodesAPageSizedBitmapOverMojo) {
  base::test::TaskEnvironment env;
  mojo::Remote<mojom::QrDecoder> remote;
  QrDecoderService service(remote.BindNewPipeAndPassReceiver());

  SkBitmap page;
  page.allocN32Pixels(1280, 800);
  page.eraseColor(SkColorSetRGB(0xF2, 0xF2, 0xF2));
  // Text-like bars and a dark banner, so the codes are not alone.
  for (int y = 40; y < 760; y += 24) {
    page.erase(SkColorSetRGB(0x30, 0x30, 0x30),
               SkIRect::MakeXYWH(600, y, 560, 10));
  }
  page.erase(SK_ColorBLACK, SkIRect::MakeXYWH(0, 0, 1280, 24));
  SkCanvas canvas(page);
  canvas.drawImage(DrawCode(kUrl, {.module_px = 3}).asImage(), 60, 80);
  canvas.drawImage(DrawCode("second code", {.module_px = 3}).asImage(), 300,
                   500);

  base::RunLoop run;
  remote->DecodeBitmap(
      page, base::BindLambdaForTesting(
                [&](bool image_ok, const std::vector<std::string>& got) {
                  EXPECT_TRUE(image_ok);
                  EXPECT_THAT(got, ::testing::UnorderedElementsAre(
                                       kUrl, "second code"));
                  run.Quit();
                }));
  run.Run();
}

// The size rule holds for bitmaps as it does for PNGs.
TEST(ZephyrusQrServiceTest, RejectsABitmapWiderThanTheLimit) {
  base::test::TaskEnvironment env;
  mojo::Remote<mojom::QrDecoder> remote;
  QrDecoderService service(remote.BindNewPipeAndPassReceiver());

  SkBitmap wide;
  wide.allocN32Pixels(kMaxSide + 1, 8);
  wide.eraseColor(SK_ColorWHITE);
  base::RunLoop run;
  remote->DecodeBitmap(
      wide, base::BindLambdaForTesting(
                [&](bool image_ok, const std::vector<std::string>& got) {
                  EXPECT_FALSE(image_ok);
                  EXPECT_THAT(got, IsEmpty());
                  run.Quit();
                }));
  run.Run();
}

// Not a test: writes the clean codes the photo fixtures in test/data are made
// from (see test/data/README.md). Run with
//   --gtest_also_run_disabled_tests --gtest_filter=*WriteFixtureSources
// and ZEPHYRUS_QR_FIXTURE_DIR set to an existing directory.
TEST(ZephyrusQrFixtures, DISABLED_WriteFixtureSources) {
  const std::optional<std::string> dir =
      base::Environment::Create()->GetVar("ZEPHYRUS_QR_FIXTURE_DIR");
  ASSERT_TRUE(dir.has_value());
  const std::pair<const char*, std::string> codes[] = {
      {"link", kUrl},
      {"upi", "upi://pay?pa=chaiwala@okaxis&pn=Ramu%20Chai&am=20&cu=INR"},
      {"upi_bait",
       "upi://pay?pa=refunds.desk@ybl&pn=Refund%20Desk&am=4999&tn=Scan%20to%20"
       "receive%20your%20refund"},
      {"wifi", "WIFI:T:WPA;S:Zephyrus Cafe;P:chai-and-code;;"},
      {"contact",
       "BEGIN:VCARD\nVERSION:3.0\nFN:Asha Sharma\nORG:Lazarus\n"
       "TEL:+91 98765 43210\nEMAIL:asha@example.com\nEND:VCARD"},
      {"text", "Table 12. Wi-Fi is on the menu."},
      {"lookalike", "https://www.sbi.co.in@login-verify.example/kyc"},
  };
  for (const auto& [name, text] : codes) {
    auto png = gfx::PNGCodec::EncodeBGRASkBitmap(
        DrawCode(text, {.module_px = 8}), /*discard_transparency=*/true);
    ASSERT_TRUE(png.has_value());
    ASSERT_TRUE(base::WriteFile(
        base::FilePath::FromUTF8Unsafe(*dir).AppendASCII(
            base::StrCat({name, ".png"})),
        *png));
  }
}

// Codes as a phone camera sees them: tilted in perspective, blurred, noisy and
// through JPEG at quality 40, on a textured background. Made from the clean
// codes above by test/data/make_photos.py, so the decoder is tested on more
// than perfect pixels.
TEST(ZephyrusQrDecodeTest, DecodesPhotographedCodes) {
  base::FilePath data;
  ASSERT_TRUE(base::PathService::Get(base::DIR_SRC_TEST_DATA_ROOT, &data));
  data = data.AppendASCII("chrome/services/zephyrus_qr/test/data");
  const std::pair<const char*, const char*> photos[] = {
      {"photo_link.png", kUrl},
      {"photo_upi.png",
       "upi://pay?pa=chaiwala@okaxis&pn=Ramu%20Chai&am=20&cu=INR"},
      {"photo_wifi.png", "WIFI:T:WPA;S:Zephyrus Cafe;P:chai-and-code;;"},
  };
  for (const auto& [file, expected] : photos) {
    const std::optional<std::vector<uint8_t>> bytes =
        base::ReadFileToBytes(data.AppendASCII(file));
    ASSERT_TRUE(bytes.has_value()) << file;
    const SkBitmap bitmap = gfx::PNGCodec::Decode(*bytes);
    ASSERT_FALSE(bitmap.drawsNothing()) << file;
    EXPECT_THAT(DecodeQrCodes(bitmap), ElementsAre(expected)) << file;
  }
}

// Negative control for the photos: the same kind of photo with no code in it.
TEST(ZephyrusQrDecodeTest, PhotoWithoutACodeFindsNothing) {
  base::FilePath data;
  ASSERT_TRUE(base::PathService::Get(base::DIR_SRC_TEST_DATA_ROOT, &data));
  const std::optional<std::vector<uint8_t>> bytes = base::ReadFileToBytes(
      data.AppendASCII("chrome/services/zephyrus_qr/test/data/photo_none.png"));
  ASSERT_TRUE(bytes.has_value());
  EXPECT_THAT(DecodeQrCodes(gfx::PNGCodec::Decode(*bytes)), IsEmpty());
}

}  // namespace
}  // namespace zephyrus::qr
