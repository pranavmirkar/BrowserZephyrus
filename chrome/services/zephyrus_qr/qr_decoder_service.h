// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_SERVICES_ZEPHYRUS_QR_QR_DECODER_SERVICE_H_
#define CHROME_SERVICES_ZEPHYRUS_QR_QR_DECODER_SERVICE_H_

#include "chrome/services/zephyrus_qr/public/mojom/qr_decoder.mojom.h"
#include "mojo/public/cpp/bindings/receiver.h"
#include "third_party/skia/include/core/SkBitmap.h"

namespace zephyrus::qr {

// Runs in the sandboxed utility process. Decodes the PNG and the QR codes in
// it; see qr_decoder.mojom.
class QrDecoderService : public mojom::QrDecoder {
 public:
  explicit QrDecoderService(mojo::PendingReceiver<mojom::QrDecoder> receiver);
  QrDecoderService(const QrDecoderService&) = delete;
  QrDecoderService& operator=(const QrDecoderService&) = delete;
  ~QrDecoderService() override;

  // mojom::QrDecoder:
  void Decode(mojo_base::BigBuffer png, DecodeCallback callback) override;
  void DecodeBitmap(const SkBitmap& bitmap,
                    DecodeBitmapCallback callback) override;

 private:
  // Both methods end here: one size rule and one decoder for every source.
  // (DecodeCallback and DecodeBitmapCallback are the same type.)
  static void Answer(const SkBitmap& bitmap, DecodeCallback callback);

  mojo::Receiver<mojom::QrDecoder> receiver_;
};

}  // namespace zephyrus::qr

#endif  // CHROME_SERVICES_ZEPHYRUS_QR_QR_DECODER_SERVICE_H_
