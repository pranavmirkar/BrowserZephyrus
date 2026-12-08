// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/services/zephyrus_qr/qr_decoder_service.h"

#include <utility>

#include "chrome/services/zephyrus_qr/qr_decode.h"
#include "third_party/skia/include/core/SkBitmap.h"
#include "ui/gfx/codec/png_codec.h"

namespace zephyrus::qr {

QrDecoderService::QrDecoderService(
    mojo::PendingReceiver<mojom::QrDecoder> receiver)
    : receiver_(this, std::move(receiver)) {}

QrDecoderService::~QrDecoderService() = default;

void QrDecoderService::Decode(mojo_base::BigBuffer png,
                              DecodeCallback callback) {
  Answer(gfx::PNGCodec::Decode(base::span(png)), std::move(callback));
}

void QrDecoderService::DecodeBitmap(const SkBitmap& bitmap,
                                    DecodeBitmapCallback callback) {
  Answer(bitmap, std::move(callback));
}

// static
void QrDecoderService::Answer(const SkBitmap& bitmap,
                              DecodeCallback callback) {
  if (bitmap.drawsNothing() || bitmap.width() > kMaxSide ||
      bitmap.height() > kMaxSide) {
    std::move(callback).Run(/*image_ok=*/false, {});
    return;
  }
  std::move(callback).Run(/*image_ok=*/true, DecodeQrCodes(bitmap));
}

}  // namespace zephyrus::qr
