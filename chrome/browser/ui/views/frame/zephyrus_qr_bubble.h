// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_FRAME_ZEPHYRUS_QR_BUBBLE_H_
#define CHROME_BROWSER_UI_VIEWS_FRAME_ZEPHYRUS_QR_BUBBLE_H_

namespace content {
class RenderFrameHost;
class WebContents;
}  // namespace content

namespace gfx {
class Point;
}  // namespace gfx

namespace zephyrus {

// "Scan QR code" on an image's context menu.
//
// Asks `frame` for the image the menu opened on, decodes it in the sandboxed
// QR decoder process (//chrome/services/zephyrus_qr), and shows what the code
// says in a card at `point_in_root_view` (the menu's position, in the root
// view's coordinates, as ContextMenuParams gives it). Nothing in the code is
// acted on until the person presses a button that says what it does; a link
// is opened only by "Open in new tab", and only an http(s) one.
void ScanQrCodeInImage(content::RenderFrameHost* frame,
                       const gfx::Point& point_in_root_view);

// "Scan QR code on this page": the same, for everything the page is showing.
// The browser takes a picture of the page's view (what is on screen, not the
// page's source) and the decoder looks for every code in it. When none is
// found, or from any "Select an area" button, the person can drag out the
// part of the page to look at instead.
void ScanQrCodesOnPage(content::WebContents* web_contents,
                       const gfx::Point& point_in_root_view);

// "Select an area to scan QR code": straight to the region picker, without
// looking at the whole page first. The card opens as the instruction, then
// reads what the person drags out; Esc or the close button cancels both.
void ScanQrCodeInArea(content::WebContents* web_contents,
                      const gfx::Point& point_in_root_view);

}  // namespace zephyrus

#endif  // CHROME_BROWSER_UI_VIEWS_FRAME_ZEPHYRUS_QR_BUBBLE_H_
