// Copyright 2026 The Zephyrus Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/ui/views/frame/zephyrus_qr_bubble.h"

#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "base/functional/bind.h"
#include "base/functional/callback_helpers.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/no_destructor.h"
#include "base/strings/strcat.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/string_util.h"
#include "base/strings/utf_string_conversions.h"
#include "base/task/sequenced_task_runner.h"
#include "base/time/time.h"
#include "base/timer/timer.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/image_editor/screenshot_flow.h"
#include "chrome/browser/safe_browsing/safe_browsing_service.h"
#include "chrome/browser/ui/color/zephyrus_color_mixer.h"
#include "chrome/browser/ui/views/frame/zephyrus_bubble_style.h"
#include "chrome/browser/ui/views/frame/zephyrus_m3.h"
#include "chrome/browser/ui/views/frame/zephyrus_m3_controls.h"
#include "chrome/browser/zephyrus/qr/qr_payload.h"
#include "chrome/browser/zephyrus/threat/zephyrus_database_manager.h"
#include "chrome/common/chrome_render_frame.mojom.h"
#include "components/lens/lens_metadata.mojom.h"
#include "components/viz/common/frame_sinks/copy_output_result.h"
#include "chrome/services/zephyrus_qr/public/mojom/qr_decoder.mojom.h"
#include "content/public/browser/global_routing_id.h"
#include "content/public/browser/page_navigator.h"
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/render_widget_host_view.h"
#include "content/public/browser/service_process_host.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/web_contents_observer.h"
#include "mojo/public/cpp/base/big_buffer.h"
#include "mojo/public/cpp/bindings/associated_remote.h"
#include "mojo/public/cpp/bindings/callback_helpers.h"
#include "mojo/public/cpp/bindings/remote.h"
#include "third_party/skia/include/core/SkBitmap.h"
#include "third_party/blink/public/common/associated_interfaces/associated_interface_provider.h"
#include "ui/base/clipboard/scoped_clipboard_writer.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/mojom/dialog_button.mojom.h"
#include "ui/base/page_transition_types.h"
#include "ui/base/window_open_disposition.h"
#include "ui/gfx/geometry/point.h"
#include "ui/gfx/geometry/rect.h"
#include "ui/gfx/geometry/size_conversions.h"
#include "ui/gfx/text_elider.h"
#include "ui/views/bubble/bubble_dialog_delegate_view.h"
#include "ui/views/controls/button/md_text_button.h"
#include "ui/views/controls/label.h"
#include "ui/views/controls/styled_label.h"
#include "ui/views/layout/box_layout.h"
#include "ui/views/layout/box_layout_view.h"
#include "ui/views/view_class_properties.h"
#include "ui/views/widget/widget.h"

namespace {

using zephyrus::qr::Kind;
using zephyrus::qr::QrContent;

constexpr int kWidth = 360;
constexpr int kBodyInset = 20;
constexpr int kTextWidth = kWidth - 2 * kBodyInset;

// What the renderer is asked for. The decoder refuses more than 4096 a side;
// 2048 keeps the transfer small and is plenty for any code a person can scan.
constexpr int kMaxImageSide = 2048;

// The decoder refuses a picture larger than this on a side
// (zephyrus_qr/qr_decode.h kMaxSide). A capture of a bigger viewport is
// scaled down to it rather than refused.
constexpr int kMaxCaptureSide = 4096;

// A decode that has not answered by now is abandoned (and dropping the remote
// ends the decoder process).
constexpr base::TimeDelta kDecodeTimeout = base::Seconds(10);

// A PNG of kMaxImageSide squared is far smaller than this. Anything bigger
// came from a renderer that is not following the protocol and is not copied
// into another process.
constexpr size_t kMaxImageBytes = 32u * 1024 * 1024;

// The decoder is untrusted too: it has just parsed a hostile image. Its reply
// is held to what an honest decoder can send (8 codes of at most 8896 bytes,
// each at most tripled by the conversion to UTF-8).
constexpr size_t kMaxCodes = 8;
constexpr size_t kMaxPayloadBytes = 8896 * 3;

// Longest text shown in the card. Copy always copies all of it.
constexpr size_t kMaxShownChars = 600;

constexpr char16_t kRupee = 0x20B9;
constexpr char16_t kEllipsis = 0x2026;

std::u16string Shorten(const std::u16string& text) {
  if (text.size() <= kMaxShownChars) {
    return text;
  }
  return text.substr(0, kMaxShownChars) + std::u16string(1, kEllipsis);
}

std::u16string ContactAsText(const zephyrus::qr::ContactInfo& contact) {
  std::vector<std::u16string> lines;
  if (!contact.name.empty()) {
    lines.push_back(contact.name);
  }
  if (!contact.organization.empty()) {
    lines.push_back(contact.organization);
  }
  lines.insert(lines.end(), contact.phones.begin(), contact.phones.end());
  lines.insert(lines.end(), contact.emails.begin(), contact.emails.end());
  return base::JoinString(lines, u"\n");
}

std::u16string WifiSecurityText(const std::string& security,
                                bool has_password) {
  if (security == "NOPASS" || (security.empty() && !has_password)) {
    return u"Open network (no password)";
  }
  if (security == "WEP") {
    return u"WEP (old and easy to break)";
  }
  if (security.empty()) {
    return u"Password protected";
  }
  return base::ASCIIToUTF16(security);
}

void CopyToClipboard(const std::u16string& text) {
  ui::ScopedClipboardWriter(ui::ClipboardBuffer::kCopyPaste).WriteText(text);
}

// The bitmap mojo type carries only N32 pixels. A capture is N32 in practice;
// anything else is converted rather than sent as something it is not.
SkBitmap AsN32(const SkBitmap& bitmap) {
  if (bitmap.colorType() == kN32_SkColorType) {
    return bitmap;
  }
  SkBitmap n32;
  if (!n32.tryAllocPixels(bitmap.info().makeColorType(kN32_SkColorType)) ||
      !bitmap.readPixels(n32.pixmap())) {
    return SkBitmap();
  }
  return n32;
}

// What was scanned: the image under the menu, everything the page is showing,
// or an area the person dragged out.
enum class Source { kImage, kPage, kArea };

std::u16string ReadingText(Source source) {
  constexpr char16_t kDots[] = {kEllipsis, 0};
  switch (source) {
    case Source::kImage:
      return std::u16string(u"Reading the image") + kDots;
    case Source::kPage:
      return std::u16string(u"Looking for QR codes on this page") + kDots;
    case Source::kArea:
      return std::u16string(u"Reading the selected area") + kDots;
  }
}

std::u16string NotFoundText(Source source) {
  switch (source) {
    case Source::kImage:
      return u"No QR code found in this image.";
    case Source::kPage:
      return u"No QR code found on this page.";
    case Source::kArea:
      return u"No QR code found in the selected area.";
  }
}

std::u16string UnreadableText(Source source) {
  return source == Source::kImage ? u"Couldn't read this image."
                                  : u"Couldn't read the page.";
}

}  // namespace

class ZephyrusQrBubble : public views::BubbleDialogDelegateView,
                         public content::WebContentsObserver {
  METADATA_HEADER(ZephyrusQrBubble, views::BubbleDialogDelegateView)

 public:
  ZephyrusQrBubble(content::WebContents* web_contents,
                   const gfx::Rect& anchor_rect,
                   Source source)
      : views::BubbleDialogDelegateView(nullptr,
                                        views::BubbleBorder::TOP_LEFT),
        content::WebContentsObserver(web_contents),
        source_(source) {
    zephyrus::ConfigureBubble(this);
    SetAnchorRect(anchor_rect);
    set_parent_window(web_contents->GetNativeView());
    set_margins(gfx::Insets::TLBR(4, kBodyInset, 16, kBodyInset));
    set_fixed_width(kWidth);
    SetBackgroundColor(ui::ColorVariant(kColorZephyrusSurfaceContainer));
    SetButtons(static_cast<int>(ui::mojom::DialogButton::kNone));
    SetShowCloseButton(true);
    SetTitle(u"Scan QR code");
    SetLayoutManager(std::make_unique<views::BoxLayout>(
        views::BoxLayout::Orientation::kVertical, gfx::Insets(), 8));
    ShowMessage(ReadingText(source_));
  }

  ZephyrusQrBubble(const ZephyrusQrBubble&) = delete;
  ZephyrusQrBubble& operator=(const ZephyrusQrBubble&) = delete;
  ~ZephyrusQrBubble() override = default;

  static base::WeakPtr<ZephyrusQrBubble>& Current() {
    static base::NoDestructor<base::WeakPtr<ZephyrusQrBubble>> current;
    return *current;
  }

  base::WeakPtr<ZephyrusQrBubble> GetWeakPtr() {
    return weak_factory_.GetWeakPtr();
  }

  // Asks `frame` for the image under the context menu.
  void StartImage(content::RenderFrameHost* frame) {
    frame->GetRemoteAssociatedInterfaces()->GetInterface(&frame_);
    frame_.reset_on_disconnect();
    frame_->RequestImageForContextNode(
        /*image_min_area_pixels=*/0,
        gfx::Size(kMaxImageSide, kMaxImageSide),
        chrome::mojom::ImageFormat::PNG, chrome::mojom::kDefaultQuality,
        mojo::WrapCallbackWithDefaultInvokeIfNotRun(
            base::BindOnce(&ZephyrusQrBubble::OnImage, GetWeakPtr()),
            std::vector<uint8_t>(), gfx::Size(), gfx::Size(), std::string(),
            std::vector<lens::mojom::LatencyLogPtr>()));
    timeout_.Start(FROM_HERE, kDecodeTimeout,
                   base::BindOnce(&ZephyrusQrBubble::OnTimeout, GetWeakPtr()));
  }

  // Takes a picture of `area` of the page (view coordinates, in DIPs; empty
  // means all of what the page is showing) and decodes that. The picture is
  // of what is on screen, so a code drawn on a canvas, in a video frame or in
  // a CSS background is found as readily as one in an <img>.
  void StartCapture(const gfx::Rect& area) {
    content::RenderWidgetHostView* view =
        web_contents() ? web_contents()->GetRenderWidgetHostView() : nullptr;
    if (!view) {
      Finish(UnreadableText(source_));
      return;
    }
    const gfx::Rect showing(view->GetViewBounds().size());
    const gfx::Rect wanted =
        area.IsEmpty() ? showing : gfx::IntersectRects(area, showing);
    if (wanted.IsEmpty()) {
      Finish(UnreadableText(source_));
      return;
    }
    // Device pixels, so a small code keeps every pixel it has on screen.
    gfx::Size size =
        gfx::ScaleToCeiledSize(wanted.size(), view->GetDeviceScaleFactor());
    const int longest = std::max(size.width(), size.height());
    if (longest > kMaxCaptureSide) {
      size = gfx::ScaleToFlooredSize(
          size, static_cast<float>(kMaxCaptureSide) / longest);
      size.SetToMax(gfx::Size(1, 1));
    }
    timeout_.Start(FROM_HERE, kDecodeTimeout,
                   base::BindOnce(&ZephyrusQrBubble::OnTimeout, GetWeakPtr()));
    view->CopyFromSurface(
        area.IsEmpty() ? gfx::Rect() : wanted, size, kDecodeTimeout,
        base::BindOnce(&ZephyrusQrBubble::OnCaptured, GetWeakPtr()));
  }

  // Lets the person drag out the part of the page to scan. The card stays up
  // as the instruction, and Esc (to the page or to the card) cancels.
  void StartAreaSelection() {
    if (!web_contents()) {
      return;
    }
    timeout_.Stop();
    frame_.reset();
    decoder_.reset();
    results_.clear();
    source_ = Source::kArea;
    // The first press on the page deactivates the card; it must survive that
    // to show the result.
    set_close_on_deactivate(false);
    SetTitle(u"Select an area");
    ShowMessage(u"Drag around the QR code. Press Esc to cancel.");
    // Out of the way of the page: centred under its top edge.
    const gfx::Rect page = web_contents()->GetContainerBounds();
    SetArrow(views::BubbleBorder::TOP_CENTER);
    SetAnchorRect(gfx::Rect(page.x(), page.y() + 8, page.width(), 0));
    area_flow_ =
        std::make_unique<image_editor::ScreenshotFlow>(web_contents());
    area_flow_->StartForRegionSelection(
        base::BindOnce(&ZephyrusQrBubble::OnAreaSelected, GetWeakPtr()));
  }

  // content::WebContentsObserver: the card describes an image on THIS page,
  // so it goes when the page does or stops being shown.
  void PrimaryPageChanged(content::Page& page) override { CloseCard(); }
  void OnVisibilityChanged(content::Visibility visibility) override {
    if (visibility == content::Visibility::HIDDEN) {
      CloseCard();
    }
  }
  void WebContentsDestroyed() override { CloseCard(); }

 private:
  void CloseCard() {
    if (GetWidget()) {
      GetWidget()->Close();
    }
  }

  // Starts area selection from a button press, outside the press (it
  // rebuilds the card, and the pressed button is one of the views it removes).
  void StartAreaSelectionSoon() {
    base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
        FROM_HERE, base::BindOnce(&ZephyrusQrBubble::StartAreaSelection,
                                  GetWeakPtr()));
  }

  void OnAreaSelected(const image_editor::RegionSelectionResult& result) {
    // This runs inside the flow's own event handling; it is dropped after
    // that has unwound, never here.
    base::SequencedTaskRunner::GetCurrentDefault()->DeleteSoon(
        FROM_HERE, std::move(area_flow_));
    if (result.result_code !=
            image_editor::ScreenshotCaptureResultCode::SUCCESS ||
        result.selected_rect.IsEmpty() || !web_contents()) {
      CloseCard();
      return;
    }
    set_close_on_deactivate(true);
    SetTitle(u"Scan QR code");
    ShowMessage(ReadingText(source_));
    // Beside what was selected, as the image card sits beside its image.
    gfx::Rect anchor = result.selected_rect;
    anchor.Offset(web_contents()->GetContainerBounds().OffsetFromOrigin());
    SetArrow(views::BubbleBorder::TOP_LEFT);
    SetAnchorRect(anchor);
    StartCapture(result.selected_rect);
  }

  void OnCaptured(const content::CopyFromSurfaceResult& result) {
    if (!result.has_value() || result.value().bitmap.drawsNothing()) {
      Finish(UnreadableText(source_));
      return;
    }
    const SkBitmap bitmap = AsN32(result.value().bitmap);
    if (bitmap.drawsNothing()) {
      Finish(UnreadableText(source_));
      return;
    }
    LaunchDecoder();
    decoder_->DecodeBitmap(
        bitmap, mojo::WrapCallbackWithDefaultInvokeIfNotRun(
                    base::BindOnce(&ZephyrusQrBubble::OnDecoded, GetWeakPtr()),
                    false, std::vector<std::string>()));
  }

  void LaunchDecoder() {
    content::ServiceProcessHost::Launch<zephyrus::qr::mojom::QrDecoder>(
        decoder_.BindNewPipeAndPassReceiver(),
        content::ServiceProcessHost::Options()
            .WithDisplayName(u"Zephyrus QR Decoder")
            .Pass());
  }

  void OnImage(const std::vector<uint8_t>& png,
               const gfx::Size& original_size,
               const gfx::Size& downscaled_size,
               const std::string& mime_type,
               std::vector<lens::mojom::LatencyLogPtr> log_data) {
    frame_.reset();
    if (png.size() > kMaxImageBytes) {
      Finish(u"This image is too large to scan.");
      return;
    }
    if (png.empty()) {
      Finish(u"Couldn't get this image from the page.");
      return;
    }
    LaunchDecoder();
    // If the decoder dies (a hostile image crashing it is exactly what the
    // sandbox is for), mojo drops the reply; this turns that into an answer.
    decoder_->Decode(mojo_base::BigBuffer(png),
                     mojo::WrapCallbackWithDefaultInvokeIfNotRun(
                         base::BindOnce(&ZephyrusQrBubble::OnDecoded,
                                        GetWeakPtr()),
                         false, std::vector<std::string>()));
  }

  void OnDecoded(bool image_ok, const std::vector<std::string>& payloads) {
    decoder_.reset();
    timeout_.Stop();
    if (!image_ok) {
      Finish(UnreadableText(source_));
      return;
    }
    if (payloads.empty()) {
      ShowNotFound();
      return;
    }
    for (const std::string& payload : payloads) {
      if (results_.size() == kMaxCodes) {
        break;
      }
      if (payload.size() <= kMaxPayloadBytes) {
        results_.push_back(zephyrus::qr::ClassifyPayload(payload));
      }
    }
    if (results_.empty()) {
      Finish(UnreadableText(source_));
      return;
    }
    ShowResult(0);
  }

  void OnTimeout() {
    frame_.reset();
    decoder_.reset();
    Finish(UnreadableText(source_));
  }

  void Finish(const std::u16string& message) {
    timeout_.Stop();
    ShowMessage(message);
  }

  // Rebuilding happens from button presses, and the pressed button is one of
  // the views being removed: post it, never run it inside the press.
  void ShowResultSoon(size_t index) {
    base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
        FROM_HERE, base::BindOnce(&ZephyrusQrBubble::ShowResult, GetWeakPtr(),
                                  index));
  }

  void Relayout() {
    if (GetWidget()) {
      SizeToContents();
    }
  }

  views::Label* AddText(views::View* parent,
                        const std::u16string& text,
                        zephyrus::m3::Type type,
                        bool emphasized = false) {
    auto* label = parent->AddChildView(std::make_unique<views::Label>(text));
    label->SetFontList(zephyrus::m3::Font(type, emphasized));
    label->SetMultiLine(true);
    label->SetMaximumWidth(kTextWidth);
    label->SetHorizontalAlignment(gfx::ALIGN_LEFT);
    label->SetAllowCharacterBreak(true);
    return label;
  }

  // "Label: value" as a small section label over the value.
  void AddField(views::View* parent,
                const std::u16string& name,
                const std::u16string& value) {
    if (value.empty()) {
      return;
    }
    // The name sits tight over its value; fields are spaced by the body.
    auto* field = parent->AddChildView(std::make_unique<views::BoxLayoutView>());
    field->SetOrientation(views::BoxLayout::Orientation::kVertical);
    field->SetBetweenChildSpacing(2);
    views::Label* label =
        AddText(field, name, zephyrus::m3::Type::kLabelMedium);
    label->SetEnabledColor(kColorZephyrusOnSurfaceVariant);
    AddText(field, Shorten(value), zephyrus::m3::Type::kBodyLarge);
  }

  // A tinted card for warnings. `strong` uses the error container: reserved
  // for "do not do this", so it keeps meaning something.
  void AddWarning(views::View* parent,
                  const std::u16string& text,
                  bool strong) {
    // Card lays its child out inside this padding itself.
    auto* card = parent->AddChildView(
        std::make_unique<zephyrus::m3::Card>(gfx::Insets::VH(12, 16)));
    card->SetProperty(views::kMarginsKey, gfx::Insets::VH(4, 0));
    views::Label* label = AddText(card, text, zephyrus::m3::Type::kBodyMedium,
                                  /*emphasized=*/strong);
    label->SetMaximumWidth(kTextWidth - 32);
    if (strong) {
      label->SetEnabledColor(kColorZephyrusError);
    }
  }

  views::MdTextButton* AddButton(views::View* row,
                                 const std::u16string& text,
                                 base::RepeatingClosure on_press,
                                 bool primary = false) {
    auto* button = row->AddChildView(
        std::make_unique<views::MdTextButton>(std::move(on_press), text));
    button->SetStyle(primary ? ui::ButtonStyle::kProminent
                             : ui::ButtonStyle::kTonal);
    return button;
  }

  // A Copy button that says "Copied" once it has.
  void AddCopyButton(views::View* row,
                     const std::u16string& label,
                     const std::u16string& text) {
    auto* button = AddButton(row, label, base::DoNothing());
    button->SetCallback(base::BindRepeating(
        [](views::MdTextButton* self, std::u16string value) {
          CopyToClipboard(value);
          self->SetText(u"Copied");
        },
        base::Unretained(button), text));
  }

  views::View* AddButtonRow() {
    auto* row = AddChildView(std::make_unique<views::BoxLayoutView>());
    row->SetOrientation(views::BoxLayout::Orientation::kHorizontal);
    row->SetMainAxisAlignment(views::BoxLayout::MainAxisAlignment::kEnd);
    row->SetBetweenChildSpacing(8);
    row->SetProperty(views::kMarginsKey, gfx::Insets::TLBR(8, 0, 0, 0));
    return row;
  }

  void ShowMessage(const std::u16string& message) {
    RemoveAllChildViews();
    AddText(this, message, zephyrus::m3::Type::kBodyMedium);
    Relayout();
  }

  // Nothing found: offer the narrower look. A code too small or too busy to
  // find in the whole picture is often found in a tight area around it.
  void ShowNotFound() {
    timeout_.Stop();
    RemoveAllChildViews();
    AddText(this, NotFoundText(source_), zephyrus::m3::Type::kBodyMedium);
    AddButton(AddButtonRow(),
              source_ == Source::kArea ? u"Select another area"
                                       : u"Select an area",
              base::BindRepeating(&ZephyrusQrBubble::StartAreaSelectionSoon,
                                  base::Unretained(this)));
    Relayout();
  }

  void ShowResult(size_t index) {
    if (index >= results_.size()) {
      return;
    }
    RemoveAllChildViews();
    const QrContent& c = results_[index];
    switch (c.kind) {
      case Kind::kLink:
        SetTitle(u"Link");
        BuildLink(c);
        break;
      case Kind::kUpi:
        SetTitle(u"UPI payment request");
        BuildUpi(c);
        break;
      case Kind::kWifi:
        SetTitle(u"Wi-Fi network");
        BuildWifi(c);
        break;
      case Kind::kContact:
        SetTitle(u"Contact");
        BuildContact(c);
        break;
      case Kind::kText:
        SetTitle(u"Text");
        AddText(this, Shorten(c.text), zephyrus::m3::Type::kBodyLarge);
        AddCopyButton(AddButtonRow(), u"Copy", c.text);
        break;
    }
    if (results_.size() > 1) {
      auto* row = AddButtonRow();
      AddText(row,
              base::UTF8ToUTF16(base::StrCat(
                  {"Code ", base::NumberToString(index + 1), " of ",
                   base::NumberToString(results_.size())})),
              zephyrus::m3::Type::kBodySmall);
      AddButton(row, u"Next code",
                base::BindRepeating(&ZephyrusQrBubble::ShowResultSoon,
                                    base::Unretained(this),
                                    (index + 1) % results_.size()));
    }
    Relayout();
  }

  void BuildLink(const QrContent& c) {
    const zephyrus::qr::LinkInfo& link = c.link;
    // The site, with the part that decides who owns it in bold: that is the
    // part to check, and the part a look-alike gets wrong.
    auto* site = AddChildView(std::make_unique<views::StyledLabel>());
    site->SetText(link.origin);
    site->SetDefaultTextStyle(views::style::STYLE_PRIMARY);
    site->SizeToFit(kTextWidth);
    const std::u16string domain = base::UTF8ToUTF16(link.registrable_domain);
    const size_t at =
        domain.empty() ? std::u16string::npos : link.origin.rfind(domain);
    views::StyledLabel::RangeStyleInfo plain;
    plain.custom_font = zephyrus::m3::Font(zephyrus::m3::Type::kTitleLarge);
    views::StyledLabel::RangeStyleInfo bold;
    bold.custom_font = zephyrus::m3::Font(zephyrus::m3::Type::kTitleLarge,
                                          /*emphasized=*/true);
    if (at == std::u16string::npos) {
      site->AddStyleRange(gfx::Range(0, link.origin.size()), plain);
    } else {
      const size_t end = at + domain.size();
      if (at > 0) {
        site->AddStyleRange(gfx::Range(0, at), plain);
      }
      site->AddStyleRange(gfx::Range(at, end), bold);
      if (end < link.origin.size()) {
        site->AddStyleRange(gfx::Range(end, link.origin.size()), plain);
      }
    }

    views::Label* full = AddText(this, Shorten(c.text),
                                 zephyrus::m3::Type::kBodySmall);
    full->SetEnabledColor(kColorZephyrusOnSurfaceVariant);
    full->SetMaxLines(3);

    // Shield's local list. Instant and offline; opening the link still runs
    // the full check, Shield DNS included when it is on.
    std::optional<bool> listed;
    if (auto* sb = g_browser_process->safe_browsing_service()) {
      if (auto manager = sb->database_manager()) {
        // Desktop always builds Zephyrus's manager
        // (ServicesDelegateDesktop::CreateDatabaseManager).
        listed = static_cast<zephyrus_threat::ZephyrusDatabaseManager*>(
                     manager.get())
                     ->IsListedLocally(link.url);
      }
    }
    const bool dangerous = listed.value_or(false);
    if (dangerous) {
      AddWarning(this,
                 u"Shield: this site is on the list of known phishing and "
                 u"malware sites. Don't open it.",
                 /*strong=*/true);
    }
    if (link.has_user_info) {
      AddWarning(this,
                 u"The address hides its real site behind an \"@\". It goes "
                 u"to the site in bold above.",
                 /*strong=*/true);
    }
    if (link.ip_address) {
      AddWarning(this,
                 u"Goes to a bare number address, not a named site.", false);
    }
    if (link.international) {
      AddWarning(this,
                 u"The site name uses international letters. Check it isn't "
                 u"a look-alike of a site you know.",
                 false);
    }
    if (link.not_https) {
      AddWarning(this, u"Not a secure (https) connection.", false);
    }
    if (!dangerous) {
      views::Label* shield = AddText(
          this,
          !listed.has_value()
              ? u"Shield's list is still loading. Opening the link checks it."
              : u"Not on Shield's list of known dangerous sites.",
          zephyrus::m3::Type::kBodySmall);
      shield->SetEnabledColor(kColorZephyrusOnSurfaceVariant);
    }

    auto* row = AddButtonRow();
    AddCopyButton(row, u"Copy link", base::UTF8ToUTF16(link.url.spec()));
    if (!dangerous) {
      AddButton(row, u"Open in new tab",
                base::BindRepeating(&ZephyrusQrBubble::OpenLink,
                                    base::Unretained(this), link.url),
                /*primary=*/true);
    }
  }

  void OpenLink(const GURL& url) {
    // Only ever an http(s) address (ClassifyPayload never makes another kind
    // a link), opened with no referrer: the page that showed the code is not
    // told where it led.
    if (!url.SchemeIsHTTPOrHTTPS() || !web_contents()) {
      return;
    }
    web_contents()->OpenURL(
        content::OpenURLParams(url, content::Referrer(),
                               WindowOpenDisposition::NEW_FOREGROUND_TAB,
                               ui::PAGE_TRANSITION_LINK,
                               /*is_renderer_initiated=*/false),
        /*navigation_handle_callback=*/{});
    CloseCard();
  }

  void BuildUpi(const QrContent& c) {
    const zephyrus::qr::UpiInfo& upi = c.upi;
    if (!upi.amount.empty()) {
      const std::u16string amount =
          upi.currency == "INR"
              ? std::u16string(1, kRupee) + base::ASCIIToUTF16(upi.amount)
              : base::ASCIIToUTF16(upi.amount + " " + upi.currency);
      AddText(this, amount, zephyrus::m3::Type::kHeadlineSmall,
              /*emphasized=*/true);
    }
    AddField(this, u"Name in the code", upi.payee_name);
    AddField(this, u"UPI ID", base::UTF8ToUTF16(upi.payee_id));
    if (upi.amount.empty()) {
      AddField(this, u"Amount", u"Not set; you type it in your UPI app");
    }
    AddField(this, u"Note", upi.note);
    if (upi.claims_you_receive) {
      AddWarning(this,
                 u"This code says you will receive money. That is a scam: a "
                 u"UPI code can only take money from you, and you never "
                 u"enter your PIN to receive.",
                 /*strong=*/true);
    } else {
      AddWarning(this,
                 u"Scanning a UPI code can only send money from you. Only pay "
                 u"if you know who this is. The name above is typed by whoever "
                 u"made the code; your UPI app shows the real one.",
                 /*strong=*/false);
    }
    AddCopyButton(AddButtonRow(), u"Copy UPI ID",
                  base::UTF8ToUTF16(upi.payee_id));
  }

  void BuildWifi(const QrContent& c) {
    const zephyrus::qr::WifiInfo& wifi = c.wifi;
    AddText(this, Shorten(wifi.ssid), zephyrus::m3::Type::kTitleLarge,
            /*emphasized=*/true);
    AddField(this, u"Security",
             WifiSecurityText(wifi.security, !wifi.password.empty()));
    if (wifi.hidden) {
      AddField(this, u"Visibility",
               u"Hidden network: add it by name in Wi-Fi settings");
    }
    auto* row = AddButtonRow();
    AddCopyButton(row, u"Copy name", wifi.ssid);
    if (!wifi.password.empty()) {
      AddCopyButton(row, u"Copy password", wifi.password);
    }
  }

  void BuildContact(const QrContent& c) {
    const zephyrus::qr::ContactInfo& contact = c.contact;
    if (!contact.name.empty()) {
      AddText(this, Shorten(contact.name), zephyrus::m3::Type::kTitleLarge,
              /*emphasized=*/true);
    }
    AddField(this, u"Organisation", contact.organization);
    AddField(this, u"Phone", base::JoinString(contact.phones, u"\n"));
    AddField(this, u"Email", base::JoinString(contact.emails, u"\n"));
    AddCopyButton(AddButtonRow(), u"Copy", ContactAsText(contact));
  }

  Source source_;
  // Owned here so closing the card (Esc, the close button, the page going
  // away) ends the selection too.
  std::unique_ptr<image_editor::ScreenshotFlow> area_flow_;
  mojo::AssociatedRemote<chrome::mojom::ChromeRenderFrame> frame_;
  mojo::Remote<zephyrus::qr::mojom::QrDecoder> decoder_;
  base::OneShotTimer timeout_;
  std::vector<QrContent> results_;
  base::WeakPtrFactory<ZephyrusQrBubble> weak_factory_{this};
};

BEGIN_METADATA(ZephyrusQrBubble)
END_METADATA

namespace {

// Opens the one card (closing any earlier one) at the context menu's point.
ZephyrusQrBubble* OpenCard(content::WebContents* web_contents,
                           const gfx::Point& point_in_root_view,
                           Source source) {
  if (!web_contents || !web_contents->GetRenderWidgetHostView()) {
    return nullptr;
  }
  if (auto& current = ZephyrusQrBubble::Current()) {
    if (current->GetWidget()) {
      current->GetWidget()->CloseNow();
    }
  }
  const gfx::Rect view_bounds =
      web_contents->GetRenderWidgetHostView()->GetViewBounds();
  const gfx::Rect anchor(view_bounds.origin() +
                             point_in_root_view.OffsetFromOrigin(),
                         gfx::Size(1, 1));
  auto bubble =
      std::make_unique<ZephyrusQrBubble>(web_contents, anchor, source);
  ZephyrusQrBubble* raw = bubble.get();
  ZephyrusQrBubble::Current() = raw->GetWeakPtr();
  views::BubbleDialogDelegateView::CreateBubble(std::move(bubble))->Show();
  return raw;
}

}  // namespace

namespace zephyrus {

void ScanQrCodeInImage(content::RenderFrameHost* frame,
                       const gfx::Point& point_in_root_view) {
  if (!frame || !frame->IsRenderFrameLive()) {
    return;
  }
  if (ZephyrusQrBubble* card =
          OpenCard(content::WebContents::FromRenderFrameHost(frame),
                   point_in_root_view, Source::kImage)) {
    card->StartImage(frame);
  }
}

void ScanQrCodesOnPage(content::WebContents* web_contents,
                       const gfx::Point& point_in_root_view) {
  if (ZephyrusQrBubble* card =
          OpenCard(web_contents, point_in_root_view, Source::kPage)) {
    card->StartCapture(gfx::Rect());
  }
}

void ScanQrCodeInArea(content::WebContents* web_contents,
                      const gfx::Point& point_in_root_view) {
  if (ZephyrusQrBubble* card =
          OpenCard(web_contents, point_in_root_view, Source::kArea)) {
    card->StartAreaSelection();
  }
}

}  // namespace zephyrus
