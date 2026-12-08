# QR decoder test images

`photo_*.png` are real QR codes made to look photographed: tilted in
perspective, blurred, noisy and saved through JPEG at quality 40.
`photo_none.png` has the same treatment and no code (the negative control).

To remake them:

1. Write the clean codes (made by Chromium's own QR generator):

       set ZEPHYRUS_QR_FIXTURE_DIR=<an empty directory>
       out\Check\zephyrus_qr_service_unittests --gtest_also_run_disabled_tests --gtest_filter=*WriteFixtureSources

2. `python -I make_photos.py <that directory>` (needs Pillow and numpy).
