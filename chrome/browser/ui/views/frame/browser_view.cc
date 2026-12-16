// Copyright 2012 The Chromium Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/ui/views/frame/zephyrus_browser_compat.h"
#include "chrome/browser/ui/views/frame/browser_view.h"

#include "chrome/browser/zephyrus/buildflags/dev_switches.h"
#include "build/buildflag.h"
#include <stdint.h>

#include <algorithm>
#include <memory>
#include <optional>
#include <set>
#include <utility>

#include "base/auto_reset.h"
#include "base/byte_size.h"
#include "base/check.h"
#include "base/check_deref.h"
#include "base/check_op.h"
#include "base/command_line.h"
#include "base/containers/flat_set.h"
#include "base/feature_list.h"
#include "base/functional/bind.h"
#include "base/functional/callback_helpers.h"
#include "base/i18n/rtl.h"
#include "base/location.h"
#include "base/memory/raw_ptr.h"
#include "base/numerics/safe_conversions.h"
#include "base/memory/raw_ref.h"
#include "base/memory/weak_ptr.h"
#include "base/metrics/histogram_functions.h"
#include "base/metrics/histogram_macros.h"
#include "base/metrics/user_metrics.h"
#include "base/notreached.h"
#include "base/scoped_observation.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/stringprintf.h"
#include "base/task/sequenced_task_runner.h"
#include "base/task/single_thread_task_runner.h"
#include "base/trace_event/trace_event.h"
#include "build/build_config.h"
#include "chrome/app/chrome_command_ids.h"
#include "chrome/browser/actor/ui/actor_overlay_web_view.h"
#include "chrome/browser/app_mode/app_mode_utils.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/browsing_data/browsing_data_important_sites_util.h"
#include "chrome/browser/desktop_to_mobile_promos/promos_utils.h"
#include "chrome/browser/devtools/devtools_ui_controller.h"
#include "chrome/browser/devtools/devtools_window.h"
#include "chrome/browser/enterprise/data_protection/data_protection_navigation_observer.h"
#include "chrome/browser/enterprise/data_protection/data_protection_overlay_view.h"
#include "chrome/browser/enterprise/watermark/settings.h"
#include "chrome/browser/extensions/browser_extension_window_controller.h"
#include "chrome/browser/extensions/extension_util.h"
#include "chrome/browser/feature_engagement/tracker_factory.h"
#include "chrome/browser/glic/public/features.h"
#include "chrome/browser/headless/headless_mode_util.h"
#include "chrome/browser/platform_util.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/profiles/profile_attributes_entry.h"
#include "chrome/browser/profiles/profile_avatar_icon_util.h"
#include "chrome/browser/profiles/profile_manager.h"
#include "chrome/browser/profiles/profile_window.h"
#include "chrome/browser/profiles/profiles_state.h"
#include "chrome/browser/sessions/tab_restore_service_factory.h"
#include "chrome/browser/sharing_hub/sharing_hub_features.h"
#include "chrome/browser/signin/chrome_signin_helper.h"
#include "chrome/browser/sync/sync_service_factory.h"
#include "chrome/browser/themes/theme_properties.h"
#include "chrome/browser/themes/theme_service.h"
#include "chrome/browser/themes/theme_service_factory.h"
#include "chrome/browser/translate/chrome_translate_client.h"
#include "chrome/browser/ui/accelerator_table.h"
#include "chrome/browser/ui/actions/chrome_action_id.h"
#include "chrome/browser/ui/actions/chrome_action_properties.h"
#include "chrome/browser/ui/animation/browser_animation_controller.h"
#include "chrome/browser/ui/autofill/autofill_bubble_base.h"
#include "chrome/browser/ui/autofill/payments/save_card_ui.h"
#include "chrome/browser/ui/bookmarks/bookmark_bar_controller.h"
#include "chrome/browser/ui/bookmarks/bookmark_stats.h"
#include "chrome/browser/ui/bookmarks/controllers/bookmark_bar_ui_controller.h"
#include "chrome/browser/ui/browser_actions.h"
#include "chrome/browser/ui/browser_active_state_manager/browser_active_state_manager.h"
#include "chrome/browser/ui/browser_command_controller.h"
#include "chrome/browser/ui/browser_commands.h"
#include "chrome/browser/ui/browser_element_identifiers.h"
#include "chrome/browser/ui/browser_init_state.h"
#include "chrome/browser/ui/browser_tabstrip.h"
#include "chrome/browser/ui/browser_window/public/browser_window_features.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/browser_window/public/create_browser_window.h"
#include "chrome/browser/ui/browser_window/public/global_browser_collection.h"
#include "chrome/browser/ui/browser_window_state.h"
#include "chrome/browser/ui/browser_window_theme_observer.h"
#include "chrome/browser/ui/color/chrome_color_id.h"
#include "chrome/browser/ui/dialogs/browser_dialogs.h"
#include "chrome/browser/ui/exclusive_access/exclusive_access_bubble_type.h"
#include "chrome/browser/ui/exclusive_access/exclusive_access_context.h"
#include "chrome/browser/ui/exclusive_access/exclusive_access_manager.h"
#include "chrome/browser/ui/exclusive_access/fullscreen_tab_params.h"
#include "chrome/browser/ui/find_bar/find_bar.h"
#include "chrome/browser/ui/focus/browser_focus_controller.h"
#include "chrome/browser/ui/fullscreen/browser_window_fullscreen_controller.h"
#include "chrome/browser/ui/global_error/global_error.h"
#include "chrome/browser/ui/global_error/global_error_service.h"
#include "chrome/browser/ui/global_error/global_error_service_factory.h"
#include "chrome/browser/ui/layout_constants.h"
#include "chrome/browser/ui/location_bar/location_bar.h"
#include "chrome/browser/ui/navigator/browser_navigator.h"
#include "chrome/browser/ui/omnibox/omnibox_next_features.h"
#include "chrome/browser/ui/omnibox/omnibox_popup_view.h"
#include "chrome/browser/ui/omnibox/omnibox_view.h"
#include "chrome/browser/ui/page_action/page_action_icon_type.h"
#include "chrome/browser/ui/performance_controls/tab_resource_usage_tab_helper.h"
#include "chrome/browser/ui/qrcode_generator/qrcode_generator_bubble_controller.h"
#include "chrome/browser/ui/recently_audible_helper.h"
#include "chrome/browser/ui/sad_tab_helper.h"
#include "chrome/browser/ui/sharing_hub/sharing_hub_bubble_controller.h"
#include "chrome/browser/ui/sharing_hub/sharing_hub_bubble_view.h"
#include "chrome/browser/ui/side_panel/side_panel_action_callback.h"
#include "chrome/browser/ui/side_panel/side_panel_enums.h"
#include "chrome/browser/ui/side_panel/side_panel_registry.h"
#include "chrome/browser/ui/side_panel/side_panel_ui.h"
#include "chrome/browser/ui/tabs/alert/tab_alert_controller.h"
#include "chrome/browser/ui/tabs/features.h"
#include "chrome/browser/ui/tabs/organizer/organizer_panel_controller.h"
#include "chrome/browser/ui/tabs/public/tab_dialog_manager.h"
#include "chrome/browser/ui/tabs/saved_tab_groups/collaboration_messaging_tab_data.h"
#include "chrome/browser/ui/tabs/tab_change_type.h"
#include "chrome/browser/ui/tabs/tab_enums.h"
#include "chrome/browser/ui/tabs/tab_group_model.h"
#include "chrome/browser/ui/tabs/tab_strip_api/tab_strip_service_feature.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/browser/ui/tabs/tab_strip_prefs.h"
#include "chrome/browser/ui/tabs/tab_utils.h"
#include "chrome/browser/ui/tabs/vertical_tab_strip_metrics.h"
#include "chrome/browser/ui/tabs/vertical_tab_strip_state_controller.h"
#include "chrome/browser/ui/toolbar/app_menu_model.h"
#include "chrome/browser/ui/toolbar/chrome_labs/chrome_labs_utils.h"
#include "chrome/browser/ui/toolbar/toolbar_pref_names.h"
#include "chrome/browser/ui/ui_controller_factory.h"
#include "chrome/browser/ui/ui_features.h"
#include "chrome/browser/ui/unload_controller.h"
#include "chrome/browser/ui/user_education/browser_user_education_interface.h"
#include "chrome/browser/ui/view_ids.h"
#include "chrome/browser/ui/views/accessibility/accessibility_focus_highlight.h"
#include "chrome/browser/ui/views/accessibility/caret_browsing_dialog_delegate.h"
#include "chrome/browser/ui/views/autofill/autofill_bubble_handler_impl.h"
#include "chrome/browser/ui/views/bookmarks/bookmark_bar_view.h"
#include "chrome/browser/ui/views/bookmarks/bookmark_bubble_view.h"
#include "chrome/browser/ui/views/bookmarks/bookmark_page_action_controller.h"
#include "chrome/browser/ui/views/bubble_anchor_util_views.h"
#include "chrome/browser/ui/views/color_provider_browser_helper.h"
#include "chrome/browser/ui/views/download/download_in_progress_dialog_view.h"
#include "chrome/browser/ui/views/exclusive_access/exclusive_access_bubble_views.h"
#include "chrome/browser/ui/views/exclusive_access/exclusive_access_bubble_views_context.h"
#include "chrome/browser/ui/views/extensions/extension_keybinding_registry_views.h"
#include "chrome/browser/ui/views/extensions/extensions_toolbar_desktop.h"
#include "chrome/browser/ui/views/eye_dropper/eye_dropper.h"
#include "chrome/browser/ui/views/find_bar_host.h"
#include "chrome/browser/ui/views/find_bar_owner.h"
#include "chrome/browser/ui/views/frame/app_menu_button.h"
#include "chrome/browser/ui/views/frame/browser_frame_view.h"
#include "chrome/browser/ui/views/frame/browser_native_widget.h"
#include "chrome/browser/ui/views/frame/browser_widget.h"
#include "cc/paint/paint_flags.h"
#include "chrome/browser/ui/views/frame/contents_container_outline.h"
#include "chrome/browser/ui/views/frame/contents_container_view.h"
#include "ui/views/background.h"
#include "chrome/browser/ui/views/frame/contents_separator.h"
#include "chrome/browser/ui/views/frame/contents_web_view.h"
#include "chrome/browser/ui/views/frame/custom_floating_corner.h"
#include "chrome/browser/ui/views/frame/horizontal_tab_strip_region_view.h"
#include "chrome/browser/ui/views/frame/layout/browser_view_layout.h"
#include "chrome/browser/ui/views/frame/layout/browser_view_layout_delegate_impl.h"
#include "chrome/browser/ui/views/frame/main_background_region_view.h"
#include "chrome/browser/ui/views/frame/contents_web_view.h"
#include "chrome/browser/ui/views/frame/multi_contents_view.h"
#include "ui/gfx/geometry/rounded_corners_f.h"
#include "chrome/browser/ui/views/frame/multi_contents_view_delegate.h"
#include "chrome/browser/ui/views/frame/multi_contents_view_drop_target_controller.h"
#include "chrome/browser/ui/views/frame/multi_contents_view_mini_toolbar.h"
#include "chrome/browser/ui/views/frame/safe_invoke/safe_invoke.h"
#include "chrome/browser/ui/views/frame/scrim_view.h"
#include "chrome/browser/ui/views/frame/shadow_overlay_view.h"
#include "chrome/browser/ui/views/frame/tab_modal_dialog_host.h"
#include "chrome/browser/ui/views/frame/tab_strip_region_view.h"
#include "chrome/browser/ui/views/frame/top_container_view.h"
#include "chrome/browser/ui/views/frame/zephyrus_gradient_view.h"
#include "chrome/browser/ui/views/frame/zephyrus_card_bevel_view.h"
#include "chrome/browser/zephyrus/gradient/gradient_presets.h"
#include "chrome/browser/ui/views/frame/zephyrus_empty_background.h"
#include "chrome/browser/ui/views/frame/zephyrus_m3.h"
#include "chrome/browser/ui/views/frame/zephyrus_window_backdrop.h"
// ZEPHYRUS PROFILES FRONTEND - DISABLED.
// #include "chrome/browser/ui/views/frame/zephyrus_profile_switcher.h"
#include "chrome/browser/ui/views/frame/zephyrus_glance_controller.h"
#include "chrome/browser/ui/views/frame/zephyrus_glance_view.h"
#include "chrome/browser/ui/views/frame/zephyrus_search_overlay.h"
#include "chrome/browser/ui/views/frame/zephyrus_agent_mascot_overlay.h"
#include "chrome/browser/ui/views/frame/zephyrus_onboarding.h"
#include "chrome/browser/ui/views/frame/zephyrus_privacy_popup.h"
#include "chrome/browser/ui/views/frame/zephyrus_arc_import.h"
#include "chrome/browser/ui/views/frame/zephyrus_workspace_setup.h"
#include "chrome/browser/ui/views/frame/zephyrus_settings_popup.h"
#include "chrome/browser/ui/views/frame/zephyrus_hands_free.h"
#include "chrome/browser/ui/views/frame/zephyrus_mascot_bubble.h"
#include "chrome/browser/ui/views/frame/zephyrus_voice_setup.h"
#include "chrome/browser/ui/views/frame/zephyrus_agent_panel.h"
#include "chrome/browser/ui/views/frame/zephyrus_agent_settings.h"
#include "chrome/browser/ui/views/frame/zephyrus_search_engine_picker.h"
#include "chrome/browser/ui/views/frame/zephyrus_sidebar_view.h"
#include "chrome/browser/ui/views/frame/zephyrus_tab_strip.h"
#include "chrome/browser/ui/views/frame/zephyrus_ui_layout.h"
#include "chrome/browser/ui/views/frame/zephyrus_tab_switcher.h"
#include "chrome/browser/ui/views/frame/zephyrus_workspace_manager.h"
#include "chrome/browser/ui/views/frame/top_controls_slide_controller.h"
#include "chrome/browser/ui/views/frame/vertical_tab_strip_background_blur_backdrop.h"
#include "chrome/browser/ui/views/frame/vertical_tab_strip_region_view.h"
#include "chrome/browser/ui/views/frame/web_contents_close_handler.h"
#include "chrome/browser/ui/views/fullscreen_control/fullscreen_control_host.h"
#include "chrome/browser/ui/views/glic/glic_button_interface.h"
#include "chrome/browser/ui/views/global_media_controls/media_toolbar_button_view.h"
#include "chrome/browser/ui/views/hats/hats_next_web_dialog.h"
#include "chrome/browser/ui/views/incognito_clear_browsing_data_dialog_coordinator.h"
#include "chrome/browser/ui/views/infobars/infobar_container_view.h"
#include "chrome/browser/ui/views/intent_picker_bubble_view.h"
#include "chrome/browser/ui/views/interaction/browser_elements_views.h"
#include "chrome/browser/ui/views/interaction/browser_elements_views_impl.h"
#include "chrome/browser/ui/views/location_bar/location_bar_view.h"
#include "chrome/browser/ui/views/new_tab_footer/footer_web_view.h"
#include "chrome/browser/ui/views/omnibox/omnibox_popup_closer.h"
#include "chrome/browser/ui/views/omnibox/omnibox_popup_view_browser_view.h"
#include "chrome/browser/ui/views/omnibox/omnibox_view_views.h"
#include "chrome/browser/ui/views/page_action/page_action_view.h"
#include "chrome/browser/ui/views/permissions/chip/permission_dashboard_view.h"
#include "chrome/browser/ui/views/profiles/avatar_toolbar_button.h"
#include "chrome/browser/ui/views/profiles/profile_menu_coordinator.h"
#include "chrome/browser/ui/views/qrcode_generator/qrcode_generator_bubble.h"
#include "chrome/browser/ui/views/send_tab_to_self/send_tab_to_self_bubble_view.h"
#include "chrome/browser/ui/views/send_tab_to_self/send_tab_to_self_device_picker_bubble_view.h"
#include "chrome/browser/ui/views/send_tab_to_self/send_tab_to_self_promo_bubble_view.h"
#include "chrome/browser/ui/views/sharing/sharing_dialog_view.h"
#include "chrome/browser/ui/views/sharing_hub/screenshot/screenshot_captured_bubble.h"
#include "chrome/browser/ui/views/sharing_hub/sharing_hub_bubble_view_impl.h"
#include "chrome/browser/ui/views/side_panel/side_panel.h"
#include "chrome/browser/ui/views/side_panel/side_panel_animation_content_view.h"
#include "chrome/browser/ui/views/side_panel/side_panel_coordinator.h"
#include "chrome/browser/ui/views/status_bubble_views.h"
#include "chrome/browser/ui/views/tab_contents/chrome_web_contents_view_focus_helper.h"
#include "chrome/browser/ui/views/tab_search_bubble_host.h"
#include "chrome/browser/ui/views/tabs/browser_tab_strip_controller.h"
#include "chrome/browser/ui/views/tabs/new_tab_button.h"
#include "chrome/browser/ui/views/tabs/organizer/organizer_panel_view.h"
#include "chrome/browser/ui/views/tabs/organizer/organizer_tray_view.h"
#include "chrome/browser/ui/views/tabs/shared/tab_strip_combo_button.h"
#include "chrome/browser/ui/views/tabs/shared/tab_strip_flat_edge_button.h"
#include "chrome/browser/ui/views/tabs/tab.h"
#include "chrome/browser/ui/views/tabs/tab/tab_accessibility.h"
#include "chrome/browser/ui/views/tabs/tab_strip.h"
#include "chrome/browser/ui/views/tabs/vertical/vertical_tab_strip_top_container.h"
#include "chrome/browser/ui/views/theme_copying_widget.h"
#include "chrome/browser/ui/views/toolbar/app_menu_control.h"
#include "chrome/browser/ui/views/toolbar/avatar_toolbar_button_interface.h"
#include "chrome/browser/ui/views/toolbar/browser_app_menu_button.h"
#include "chrome/browser/ui/views/toolbar/chrome_labs/chrome_labs_coordinator.h"
#include "chrome/browser/ui/views/toolbar/pinned_toolbar_actions_container.h"
#include "chrome/browser/ui/views/toolbar/reload_control.h"
#include "chrome/browser/ui/views/toolbar/toolbar_view.h"
#include "chrome/browser/ui/views/translate/translate_bubble_controller.h"
#include "chrome/browser/ui/views/translate/translate_bubble_view.h"
#include "chrome/browser/ui/views/update_recommended_message_box.h"
#include "chrome/browser/ui/views/user_education/browser_user_education_service.h"
#include "chrome/browser/ui/views/web_apps/frame_toolbar/web_app_frame_toolbar_view.h"
#include "chrome/browser/ui/waap/initial_web_ui_manager.h"
#include "chrome/browser/ui/waap/initial_webui_window_metrics_manager.h"
#include "chrome/browser/ui/web_applications/app_browser_controller.h"
#include "chrome/browser/ui/webui/top_chrome/webui_contents_preload_manager.h"
#include "chrome/browser/ui/window_feature_controller/window_feature_controller.h"
#include "chrome/browser/ui/window_metadata/window_metadata_controller.h"
#include "chrome/browser/ui/window_sizer/window_sizer.h"
#include "chrome/browser/ui/zoom/browser_window_zoom_observer.h"
#include "chrome/browser/user_education/user_education_service.h"
#include "chrome/browser/user_education/user_education_service_factory.h"
#include "chrome/common/channel_info.h"
#include "chrome/common/chrome_switches.h"
#include "chrome/common/pref_names.h"
#include "chrome/common/url_constants.h"
#include "chrome/grit/branded_strings.h"
#include "chrome/grit/generated_resources.h"
#include "chrome/grit/theme_resources.h"
#include "components/autofill/core/common/autofill_payments_features.h"
#include "components/collaboration/public/messaging/message.h"
#include "components/content_settings/core/common/features.h"
#include "components/enterprise/buildflags/buildflags.h"
#include "components/feature_engagement/public/event_constants.h"
#include "components/feature_engagement/public/feature_constants.h"
#include "components/feature_engagement/public/tracker.h"
#include "components/infobars/content/content_infobar_manager.h"
#include "components/javascript_dialogs/app_modal_dialog_controller.h"
#include "components/javascript_dialogs/app_modal_dialog_queue.h"
#include "components/javascript_dialogs/app_modal_dialog_view.h"
#include "components/performance_manager/public/features.h"
#include "components/permissions/permission_request_manager.h"
#include "components/prefs/pref_service.h"
#include "components/reading_list/core/reading_list_pref_names.h"
#include "components/safe_browsing/core/browser/password_protection/metrics_util.h"
#include "components/saved_tab_groups/public/features.h"
#include "components/search/ntp_features.h"
#include "components/sessions/core/tab_restore_service.h"
#include "components/split_tabs/split_tab_id.h"
#include "components/split_tabs/split_tab_visual_data.h"
#include "components/startup_metric_utils/browser/startup_metric_utils.h"
#include "components/sync/service/sync_service.h"
#include "components/tabs/public/split_tab_data.h"
#include "components/tabs/public/tab_alert.h"
#include "components/tabs/public/tab_group.h"
#include "components/tabs/public/tab_interface.h"
#include "components/translate/core/browser/language_state.h"
#include "components/translate/core/browser/translate_manager.h"
#include "components/user_education/common/feature_promo/feature_promo_handle.h"
#include "components/user_education/common/feature_promo/feature_promo_result.h"
#include "components/user_education/common/help_bubble/help_bubble_factory_registry.h"
#include "components/user_education/common/new_badge/new_badge_controller.h"
#include "components/user_education/common/user_education_features.h"
#include "components/user_education/views/help_bubble_view.h"
#include "components/version_info/channel.h"
#include "components/web_modal/web_contents_modal_dialog_manager.h"
#include "content/public/browser/browser_accessibility_state.h"
#include "content/public/browser/desktop_capture_pip_utils.h"
#include "content/public/browser/download_manager.h"
#include "content/public/browser/keyboard_event_processing_result.h"
#include "content/public/browser/navigation_entry.h"
#include "content/public/browser/navigation_handle.h"
#include "content/public/browser/permission_controller.h"
#include "content/public/browser/permission_descriptor_util.h"
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/render_view_host.h"
#include "content/public/browser/render_widget_host.h"
#include "content/public/browser/render_widget_host_view.h"
#include "content/public/browser/web_contents.h"
#include "content/public/common/content_features.h"
#include "content/public/common/content_switches.h"
#include "content/public/common/drop_data.h"
#include "extensions/common/command.h"
#include "media/capture/capture_switches.h"
#include "third_party/blink/public/common/features.h"
#include "third_party/blink/public/common/permissions/permission_utils.h"
#include "ui/accessibility/ax_enums.mojom-shared.h"
#include "ui/accessibility/ax_node_data.h"
#include "ui/accessibility/platform/assistive_tech.h"
#include "ui/accessibility/platform/ax_mode_observer.h"
#include "ui/accessibility/platform/ax_platform.h"
#include "ui/base/accelerators/accelerator.h"
#include "ui/base/dragdrop/os_exchange_data.h"
#include "ui/base/hit_test.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/models/image_model.h"
#include "ui/base/mojom/window_show_state.mojom.h"
#include "ui/base/resource/resource_bundle.h"
#include "ui/base/text/bytes_formatting.h"
#include "ui/base/theme_provider.h"
#include "ui/base/ui_base_features.h"
#include "ui/base/window_open_disposition.h"
#include "ui/base/window_open_disposition_utils.h"
#include "ui/color/color_id.h"
#include "ui/compositor/debug_utils.h"
#include "ui/compositor/layer.h"
#include "ui/compositor/paint_recorder.h"
#include "ui/content_accelerators/accelerator_util.h"
#include "ui/display/screen.h"
#include "ui/display/types/display_constants.h"
#include "ui/events/event_utils.h"
#include "ui/gfx/animation/animation_runner.h"
#include "ui/compositor/scoped_layer_animation_settings.h"
#include "ui/gfx/animation/animation.h"
#include "ui/gfx/animation/tween.h"
#include "third_party/skia/include/core/SkPathBuilder.h"
#include "ui/gfx/canvas.h"
#include "ui/gfx/color_utils.h"
#include "ui/gfx/geometry/outsets.h"
#include "ui/gfx/geometry/point.h"
#include "ui/gfx/geometry/rect.h"
#include "ui/gfx/geometry/rect_conversions.h"
#include "ui/gfx/geometry/size.h"
#include "ui/gfx/scoped_canvas.h"
#include "ui/gfx/scrollbar_size.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/accessibility/view_accessibility_utils.h"
#include "ui/views/animation/compositor_animation_runner.h"
#include "ui/views/bubble/bubble_dialog_delegate_view.h"
#include "ui/views/controls/button/menu_button.h"
#include "ui/views/controls/textfield/textfield.h"
#include "ui/views/controls/webview/webview.h"
#include "ui/views/focus/focus_manager.h"
#include "ui/views/interaction/element_tracker_views.h"
#include "ui/views/interaction/view_subregion_anchor.h"
#include "ui/views/layout/fill_layout.h"
#include "ui/views/view.h"
#include "ui/views/view_class_properties.h"
#include "ui/views/view_utils.h"
#include "ui/views/views_features.h"
#include "ui/views/widget/native_widget.h"
#include "ui/views/widget/root_view.h"
#include "ui/views/widget/sublevel_manager.h"
#include "ui/views/widget/widget.h"
#include "ui/views/window/dialog_delegate.h"
#include "ui/views/window/hit_test_utils.h"

#if BUILDFLAG(IS_CHROMEOS)
#include "ash/constants/ash_switches.h"
#include "ash/public/cpp/accelerators.h"
#include "ash/public/cpp/metrics_util.h"
#include "ash/wm/window_properties.h"
#include "chrome/browser/ash/boca/on_task/on_task_locked_controller.h"
#include "chrome/browser/ui/views/frame/browser_frame_view_chromeos.h"
#include "chrome/browser/ui/views/frame/immersive_mode_controller_chromeos.h"
#include "chrome/browser/ui/views/frame/top_controls_slide_controller_chromeos.h"
#include "chrome/grit/chrome_unscaled_resources.h"
#include "chromeos/components/mgs/managed_guest_session_utils.h"
#include "chromeos/ui/base/window_properties.h"
#include "chromeos/ui/frame/caption_buttons/frame_caption_button_container_view.h"
#include "chromeos/ui/frame/caption_buttons/frame_size_button.h"
#include "chromeos/ui/wm/desks/desks_helper.h"
#include "ui/compositor/compositor_metrics_tracker.h"
#else
#include "chrome/browser/ui/signin/signin_view_controller.h"
#include "chrome/browser/ui/views/download/bubble/download_toolbar_ui_controller.h"
#endif  // BUILDFLAG(IS_CHROMEOS)

#if BUILDFLAG(IS_MAC)
#include "chrome/browser/global_keyboard_shortcuts_mac.h"
#include "chrome/browser/ui/fullscreen_util_mac.h"
#include "chrome/browser/ui/views/frame/immersive_mode_overlay_views_mac.h"
#include "components/remote_cocoa/app_shim/application_bridge.h"
#include "components/remote_cocoa/browser/application_host.h"
#endif

#if defined(USE_AURA)
#include "chrome/browser/ui/views/theme_profile_key.h"
#include "ui/aura/client/window_parenting_client.h"
#include "ui/aura/window.h"
#include "ui/aura/window_tree_host.h"
#endif

#if BUILDFLAG(IS_WIN)
#include "chrome/browser/taskbar/taskbar_decorator_win.h"
#include "chrome/browser/win/jumplist.h"
#include "chrome/browser/win/jumplist_factory.h"
#include "ui/gfx/color_palette.h"
#include "ui/gfx/win/hwnd_util.h"
#include "ui/native_theme/native_theme_win.h"
#include "ui/views/win/scoped_fullscreen_visibility.h"

// To avoid conflicts with the macro from the Windows SDK...
#undef LoadAccelerators
#endif

using base::UserMetricsAction;
using content::WebContents;
using input::NativeWebKeyboardEvent;
using web_modal::WebContentsModalDialogHost;

namespace {

// The visible height of the shadow above the tabs. Clicks in this area are
// treated as clicks to the frame, rather than clicks to the tab.
const int kTabShadowSize = 2;

#if BUILDFLAG(IS_CHROMEOS)
// UMA histograms that record animation smoothness for tab loading animation.
constexpr char kTabLoadingSmoothnessHistogramName[] =
    "Chrome.Tabs.AnimationSmoothness.TabLoading";

void RecordTabLoadingSmoothness(int smoothness) {
  UMA_HISTOGRAM_PERCENTAGE(kTabLoadingSmoothnessHistogramName, smoothness);
}
#endif

// See SetDisableRevealerDelayForTesting().
bool g_disable_revealer_delay_for_testing = false;

#if DCHECK_IS_ON()

std::string FocusListToString(views::View* view) {
  std::ostringstream result;
  base::flat_set<views::View*> seen_views;

  while (view) {
    if (seen_views.contains(view)) {
      result << "*CYCLE TO " << view->GetClassName() << "*";
      break;
    }
    seen_views.insert(view);
    result << view->GetClassName() << " ";

    view = view->GetNextFocusableView();
  }

  return result.str();
}

void CheckFocusListForCycles(views::View* const start_view) {
  views::View* view = start_view;

  base::flat_set<views::View*> seen_views;

  while (view) {
    DCHECK(!seen_views.contains(view)) << FocusListToString(start_view);
    seen_views.insert(view);

    views::View* next_view = view->GetNextFocusableView();
    if (next_view) {
      DCHECK_EQ(view, next_view->GetPreviousFocusableView())
          << view->GetClassName();
    }

    view = next_view;
  }
}

#endif  // DCHECK_IS_ON()

bool GetGestureCommand(ui::GestureEvent* event, int* command) {
  DCHECK(command);
  *command = 0;
#if BUILDFLAG(IS_MAC)
  if (event->details().type() == ui::EventType::kGestureSwipe) {
    if (event->details().swipe_left()) {
      *command = IDC_BACK;
      return true;
    } else if (event->details().swipe_right()) {
      *command = IDC_FORWARD;
      return true;
    }
  }
#endif  // BUILDFLAG(IS_MAC)
  return false;
}

bool WidgetHasChildModalDialog(views::Widget* parent_widget) {
  views::Widget::Widgets widgets =
      views::Widget::GetAllChildWidgets(parent_widget->GetNativeView());
  for (views::Widget* widget : widgets) {
    if (widget == parent_widget) {
      continue;
    }
    if (widget->IsModal()) {
      return true;
    }
  }
  return false;
}

#if BUILDFLAG(IS_CHROMEOS)
// Returns whether immmersive fullscreen should replace fullscreen. This
// should only occur for "browser-fullscreen" for tabbed-typed windows (not
// for tab-fullscreen and not for app/popup type windows).
bool ShouldUseImmersiveFullscreenForUrl(ExclusiveAccessBubbleType type) {
  // Kiosk mode needs the whole screen.
  if (IsRunningInAppMode()) {
    return false;
  }
  // An empty URL signifies browser fullscreen. Immersive is used for browser
  // fullscreen only.
  return type ==
         EXCLUSIVE_ACCESS_BUBBLE_TYPE_BROWSER_FULLSCREEN_EXIT_INSTRUCTION;
}
#endif

// Overlay view that owns TopContainerView in some cases (such as during
// immersive fullscreen reveal).
class TopContainerOverlayView : public views::View {
  METADATA_HEADER(TopContainerOverlayView, views::View)

 public:
  explicit TopContainerOverlayView(base::WeakPtr<BrowserView> browser_view)
      : browser_view_(std::move(browser_view)) {}
  ~TopContainerOverlayView() override = default;

  void ChildPreferredSizeChanged(views::View* child) override {
    // When a child of BrowserView changes its preferred size, it
    // invalidates the BrowserView's layout as well. When a child is
    // reparented under this overlay view, this doesn't happen since the
    // overlay view is owned by NonClientView.
    //
    // BrowserView's layout logic still applies in this case. To ensure
    // it is used, we must invalidate BrowserView's layout.
    if (browser_view_) {
      browser_view_->InvalidateLayout();
    }
  }

 private:
  // The BrowserView this overlay is created for. WeakPtr is used since
  // this view is held in a different hierarchy.
  base::WeakPtr<BrowserView> browser_view_;
};

BEGIN_METADATA(TopContainerOverlayView)
END_METADATA

// A view targeter for the overlay view, which makes sure the overlay view
// itself is never a target for events, but its children (i.e. top_container)
// may be.
class OverlayViewTargeterDelegate : public views::ViewTargeterDelegate {
 public:
  OverlayViewTargeterDelegate() = default;
  OverlayViewTargeterDelegate(const OverlayViewTargeterDelegate&) = delete;
  OverlayViewTargeterDelegate& operator=(const OverlayViewTargeterDelegate&) =
      delete;
  ~OverlayViewTargeterDelegate() override = default;

  bool DoesIntersectRect(const views::View* target,
                         const gfx::Rect& rect) const override {
    const auto& children = target->children();
    const auto hits_child = [target, rect](const views::View* child) {
      gfx::RectF child_rect(rect);
      views::View::ConvertRectToTarget(target, child, &child_rect);
      return child->HitTestRect(gfx::ToEnclosingRect(child_rect));
    };
    return std::ranges::any_of(children, hits_child);
  }
};

bool ShouldShowWindowIcon(const BrowserWindowInterface* browser,
                          bool app_uses_window_controls_overlay,
                          bool app_uses_tabbed) {
#if BUILDFLAG(IS_CHROMEOS)
  // For Chrome OS only, trusted windows (apps and settings) do not show a
  // window icon, crbug.com/40175496. Child windows (i.e. popups) do show an
  // icon.
  if (WindowFeatureController::From(browser)->IsTrustedSource() ||
      app_uses_window_controls_overlay) {
    return false;
  }
#else
  if (app_uses_tabbed) {
    return false;
  }
#endif
  return WindowFeatureController::From(browser)->SupportsWindowFeature(
      WindowFeatureController::WindowFeature::kFeatureTitleBar);
}

#if BUILDFLAG(IS_MAC)

void GetAnyTabAudioStates(const BrowserWindowInterface* browser,
                          bool* any_tab_playing_audio,
                          bool* any_tab_playing_muted_audio) {
  const TabStripModel* model = browser->GetTabStripModel();
  for (int i = 0; i < model->count(); i++) {
    auto* contents = model->GetWebContentsAt(i);
    auto* helper = RecentlyAudibleHelper::FromWebContents(contents);
    if (helper && helper->WasRecentlyAudible()) {
      if (contents->IsAudioMuted()) {
        *any_tab_playing_muted_audio = true;
      } else {
        *any_tab_playing_audio = true;
      }
    }
  }
}

#else  // BUILDFLAG(IS_MAC)

// Calls |method| which is either WebContents::Cut, ::Copy, or ::Paste on
// the given WebContents, returning true if it consumed the event.
bool DoCutCopyPasteForWebContents(content::WebContents* contents,
                                  void (content::WebContents::*method)()) {
  // It's possible for a non-null WebContents to have a null RWHV if it's
  // crashed or otherwise been killed.
  content::RenderWidgetHostView* rwhv = contents->GetRenderWidgetHostView();
  if (!rwhv || !rwhv->HasFocus()) {
    return false;
  }
  // Calling |method| rather than using a fake key event is important since a
  // fake event might be consumed by the web content.
  (contents->*method)();
  return true;
}

#endif  // BUILDFLAG(IS_MAC)

// Combines View::ConvertPointToTarget and View::HitTest for a given |point|.
// Converts |point| from |src| to |dst| and hit tests it against |dst|. The
// converted |point| can then be retrieved and used for additional tests.
bool ConvertedHitTest(views::View* src, views::View* dst, gfx::Point* point) {
  DCHECK(src);
  DCHECK(dst);
  DCHECK(point);
  views::View::ConvertPointToTarget(src, dst, point);
  return dst->HitTestPoint(*point);
}

// Clipping layout: what a cover (the sidebar over the page's leading edge, the
// title bar over its top edge) cuts off the page card leaves a STRAIGHT edge
// with square corners, where the card itself is rounded. This draws the
// missing curves: a small concave patch, in the colour of the chrome that is
// covering, at each corner of the visible part of the card. It sits above the
// page and below the sidebar and the title bar, and takes no input.
constexpr int kZephyrusClipCornersViewId = 0x5a430001;

class ZephyrusClipCornersView : public views::View {
  METADATA_HEADER(ZephyrusClipCornersView, views::View)

 public:
  struct Patch {
    gfx::Point corner;  // In this view's coordinates.
    int dx;             // +1 when the patch extends to the right of the corner.
    int dy;             // +1 when it extends downward.
    SkColor color;
    bool operator==(const Patch&) const = default;
  };
  struct Fill {
    gfx::Rect rect;  // In this view's coordinates.
    SkColor color;
    bool operator==(const Fill&) const = default;
  };

  ZephyrusClipCornersView() {
    SetID(kZephyrusClipCornersViewId);
    SetCanProcessEventsWithinSubtree(false);
    GetViewAccessibility().SetIsIgnored(true);
    SetPaintToLayer();
    layer()->SetFillsBoundsOpaquely(false);
    SetVisible(false);
  }

  void Update(const gfx::Rect& bounds_in_parent,
              std::vector<Fill> fills,
              std::vector<Patch> patches,
              int radius) {
    SetVisible(!patches.empty() || !fills.empty());
    if (bounds() != bounds_in_parent) {
      SetBoundsRect(bounds_in_parent);
    }
    if (fills_ == fills && patches_ == patches && radius_ == radius) {
      return;
    }
    fills_ = std::move(fills);
    patches_ = std::move(patches);
    radius_ = radius;
    SchedulePaint();
  }

  // views::View:
  void OnPaint(gfx::Canvas* canvas) override {
    for (const Fill& fill : fills_) {
      canvas->FillRect(fill.rect, fill.color);
    }
    const float r = static_cast<float>(radius_);
    for (const Patch& patch : patches_) {
      cc::PaintFlags flags;
      flags.setAntiAlias(true);
      flags.setColor(patch.color);
      const float cx = static_cast<float>(patch.corner.x());
      const float cy = static_cast<float>(patch.corner.y());
      const float dx = static_cast<float>(patch.dx);
      const float dy = static_cast<float>(patch.dy);
      // The corner, along one edge to where the curve starts, round the curve
      // (a quarter circle, as a conic with the corner as its control point),
      // and back along the other edge.
      SkPathBuilder path;
      path.moveTo(cx, cy);
      path.lineTo(cx + dx * r, cy);
      path.conicTo(cx, cy, cx, cy + dy * r, 0.70710678f);
      path.close();
      canvas->DrawPath(path.detach(), flags);
    }
  }

 private:
  std::vector<Fill> fills_;
  std::vector<Patch> patches_;
  int radius_ = 0;
};

BEGIN_METADATA(ZephyrusClipCornersView)
END_METADATA

// Works out which corners of the page card the covers cut, and hands them to
// the overlay. Called from every layout pass, after the title bar and the
// sidebar have been placed for the frame.
//
// `ground` is the plane the card floats in (the margin around it); `bar` is the
// title bar's colour.
//
// The sidebar covers like classic's does when it is docked: not touching the
// card, with the same margin of ground between them, so the card is surrounded
// by one ring of ground and its curves have ground behind them. The title bar
// DOES touch the card (the card is married to it when docked), so its curves
// show the bar's colour.
void UpdateZephyrusClipCorners(BrowserView* view,
                               ZephyrusSidebarView* sidebar,
                               SkColor ground,
                               SkColor bar_color) {
  ZephyrusClipCornersView* overlay = nullptr;
  for (views::View* child : view->children()) {
    if (child->GetID() == kZephyrusClipCornersViewId) {
      overlay = static_cast<ZephyrusClipCornersView*>(child);
      break;
    }
  }
  if (!overlay) {
    return;
  }
  std::vector<ZephyrusClipCornersView::Fill> fills;
  std::vector<ZephyrusClipCornersView::Patch> patches;
  gfx::Rect overlay_bounds;
  ContentsContainerView* const contents = view->GetActiveContentsContainerView();
  const bool clipping =
      zephyrus::GetUiLayout(view->browser()->GetProfile()->GetPrefs()) ==
      zephyrus::UiLayout::kClippingSidebar;
  if (clipping && contents && sidebar && !view->IsFullscreen()) {
    const gfx::Insets margin = contents->GetZephyrusContentMargin();
    if (!margin.IsEmpty()) {
      overlay_bounds = views::View::ConvertRectToTarget(
          contents, view, contents->GetLocalBounds());
      gfx::Rect card = overlay_bounds;
      card.Inset(margin);

      // Where the visible part of the card starts: past whatever covers it.
      int left = card.x();
      int top = card.y();
      int sidebar_right = card.x();
      if (!view->IsZephyrusSidebarAttached() && sidebar->GetVisible()) {
        sidebar_right =
            sidebar->bounds().x() +
            base::ClampFloor(sidebar->GetSidebarWidth() *
                             view->ZephyrusSidebarRevealAmount());
        left = std::max(left, sidebar_right + margin.left());
      }
      views::View* const bar = view->top_container();
      if (!view->IsZephyrusTitlebarPinned() && bar && bar->GetVisible() &&
          bar->height() > 0) {
        top = std::max(top, bar->bounds().bottom());
      }
      const bool cut_left = left > card.x();
      const bool cut_top = top > card.y();
      // The card's own rounding covers the corners nothing has cut.
      const gfx::Vector2d origin = overlay_bounds.OffsetFromOrigin();
      if (cut_left) {
        // The margin between the covering sidebar and the card.
        fills.push_back(
            {gfx::Rect(sidebar_right, top, left - sidebar_right,
                       std::max(0, card.bottom() - top)) -
                 origin,
             ground});
      }
      if (cut_left || cut_top) {
        patches.push_back({gfx::Point(left, top) - origin, 1, 1,
                           cut_top ? bar_color : ground});
      }
      if (cut_left) {
        patches.push_back(
            {gfx::Point(left, card.bottom()) - origin, 1, -1, ground});
      }
      if (cut_top) {
        patches.push_back(
            {gfx::Point(card.right(), top) - origin, -1, 1, bar_color});
      }
    }
  }
  overlay->Update(overlay_bounds, std::move(fills), std::move(patches),
                  ContentsContainerOutline::kCornerRadius);
}

}  // namespace

// Implements the exclusive access context and bubble context.
class BrowserView::ExclusiveAccessContextImpl
    : public ExclusiveAccessContext,
      public ExclusiveAccessBubbleViewsContext {
 public:
  explicit ExclusiveAccessContextImpl(BrowserView& browser_view)
      : browser_view_(browser_view) {}
  ExclusiveAccessContextImpl(const ExclusiveAccessContextImpl&) = delete;
  void operator=(const ExclusiveAccessContextImpl&) = delete;
  ~ExclusiveAccessContextImpl() override = default;

  ExclusiveAccessBubbleViews* exclusive_access_bubble() {
    return exclusive_access_bubble_.get();
  }

  bool IsFullscreen() const override { return browser_view_->IsFullscreen(); }

  Profile* GetProfile() override { return browser_view_->GetProfile(); }

  void UpdateUIForTabFullscreen() override {
    browser_view_->GetFrameView()->UpdateFullscreenTopUI();
    // Layout can change in vertical tabstrip mode when going from fullscreen
    // to tab fullscreen and vice-versa.
    browser_view_->InvalidateLayout();
  }

  WebContents* GetWebContentsForExclusiveAccess() override {
    return browser_view_->GetActiveWebContents();
  }

  bool CanUserEnterFullscreen() const override {
    return browser_view_->CanFullscreen();
  }

  bool CanUserExitFullscreen() const override {
#if BUILDFLAG(IS_CHROMEOS)
    return !platform_util::IsBrowserLockedFullscreen(browser_view_->browser());
#else
    return true;
#endif
  }

  ExclusiveAccessManager* GetExclusiveAccessManager() override {
    return ExclusiveAccessManager::From(browser_view_->browser());
  }

  ui::AcceleratorProvider* GetAcceleratorProvider() override {
    return &browser_view_.get();
  }

  gfx::NativeView GetBubbleParentView() const override {
    return browser_view_->GetWidget()->GetNativeView();
  }

  gfx::Rect GetClientAreaBoundsInScreen() const override {
    return browser_view_->GetWidget()->GetClientAreaBoundsInScreen();
  }

  bool IsImmersiveModeEnabled() const override {
    return ImmersiveModeController::From(browser_view_->browser())->IsEnabled();
  }

  gfx::Rect GetTopContainerBoundsInScreen() override {
    return browser_view_->top_container_->GetBoundsInScreen();
  }

  void DestroyAnyExclusiveAccessBubble() override {
    exclusive_access_bubble_.reset();
    exclusive_access_bubble_destruction_task_id_.reset();
  }

  void EnterFullscreen(const url::Origin& origin,
                       ExclusiveAccessBubbleType bubble_type,
                       FullscreenTabParams fullscreen_tab_params) override {
    int64_t display_id = fullscreen_tab_params.display_id;
    if (base::FeatureList::IsEnabled(features::kAsyncFullscreenWindowState)) {
      browser_view_->RequestFullscreen(true, display_id);
    } else {
      auto* screen = display::Screen::Get();
      auto display =
          screen->GetDisplayNearestWindow(browser_view_->GetNativeWindow());
      const bool requesting_another_screen =
          display_id != display.id() &&
          display_id != display::kInvalidDisplayId;
      if (IsFullscreen() && !requesting_another_screen) {
        // Nothing to do.
        return;
      }
      browser_view_->ProcessFullscreen(true, display_id);
    }
  }

  void ExitFullscreen() override {
    if (BrowserWindowFullscreenController::From(browser_view_->browser())
            ->IsForceFullscreen()) {
      return;
    }

    if (base::FeatureList::IsEnabled(features::kAsyncFullscreenWindowState)) {
      browser_view_->RequestFullscreen(false, display::kInvalidDisplayId);
    } else {
      if (!IsFullscreen()) {
        return;  // Nothing to do.
      }
      browser_view_->ProcessFullscreen(false, display::kInvalidDisplayId);
    }
  }

  void UpdateExclusiveAccessBubble(
      const ExclusiveAccessBubbleParams& params,
      ExclusiveAccessBubbleHideCallback first_hide_callback) override {
    // Whether we should remove the bubble if it exists, or not show the bubble.
    // TODO(jamescook): Figure out what to do with mouse-lock.
    bool should_close_bubble = false;
#if BUILDFLAG(IS_CHROMEOS)
    // Trusted pinned mode does not allow to escape. So do not show the bubble.
    should_close_bubble =
        platform_util::IsBrowserLockedFullscreen(browser_view_->browser_.get());
#endif
    if (!params.has_download) {
      // ...TYPE_NONE indicates deleting the bubble, except when used with
      // download.
      should_close_bubble |= params.type == EXCLUSIVE_ACCESS_BUBBLE_TYPE_NONE;
#if BUILDFLAG(IS_CHROMEOS)
      // Immersive mode allows the toolbar to be shown, so do not show the
      // bubble. However, do show the bubble in a managed guest session (see
      // crbug.com/741069).
      // Immersive mode logic for downloads is handled by the download
      // controller.
      should_close_bubble |= ShouldUseImmersiveFullscreenForUrl(params.type) &&
                             !chromeos::IsManagedGuestSession();
#endif
    }

    if (should_close_bubble) {
      if (first_hide_callback) {
        std::move(first_hide_callback)
            .Run(ExclusiveAccessBubbleHideReason::kNotShown);
      }

      // If we intend to close the bubble but it has already been deleted no
      // action is needed.
      if (!exclusive_access_bubble_) {
        return;
      }
      // Exit if we've already queued up a task to close the bubble.
      if (exclusive_access_bubble_destruction_task_id_) {
        return;
      }
      // `HideImmediately()` will trigger a callback for the current bubble with
      // `ExclusiveAccessBubbleHideReason::kInterrupted` if available.
      exclusive_access_bubble_->HideImmediately();

      // Perform the destroy async. State updates in the exclusive access bubble
      // view may call back into this method. This otherwise results in
      // premature deletion of the bubble view and UAFs. See crbug.com/40063714.
      exclusive_access_bubble_destruction_task_id_ =
          exclusive_access_bubble_cancelable_task_tracker_.PostTask(
              base::SingleThreadTaskRunner::GetCurrentDefault().get(),
              FROM_HERE,
              base::BindOnce(
                  &ExclusiveAccessContextImpl::DestroyAnyExclusiveAccessBubble,
                  weak_ptr_factory_.GetWeakPtr()));
      return;
    }

    if (exclusive_access_bubble_) {
      if (exclusive_access_bubble_destruction_task_id_) {
        // We previously posted a destruction task, but now we want to reuse the
        // bubble. Cancel the destruction task.
        exclusive_access_bubble_cancelable_task_tracker_.TryCancel(
            exclusive_access_bubble_destruction_task_id_.value());
        exclusive_access_bubble_destruction_task_id_.reset();
      }
      exclusive_access_bubble_->Update(params, std::move(first_hide_callback));
      return;
    }

    exclusive_access_bubble_ = std::make_unique<ExclusiveAccessBubbleViews>(
        this, params, std::move(first_hide_callback));
  }

  bool IsExclusiveAccessBubbleDisplayed() const override {
    return exclusive_access_bubble_ && (exclusive_access_bubble_->IsShowing() ||
                                        exclusive_access_bubble_->IsVisible());
  }

  void OnExclusiveAccessUserInput() override {
    if (exclusive_access_bubble_.get()) {
      exclusive_access_bubble_->OnUserInput();
    }
  }

 private:
  const raw_ref<BrowserView> browser_view_;
  std::unique_ptr<ExclusiveAccessBubbleViews> exclusive_access_bubble_;
  // Tracks the task to asynchronously destroy the exclusive access bubble.
  base::CancelableTaskTracker exclusive_access_bubble_cancelable_task_tracker_;
  std::optional<base::CancelableTaskTracker::TaskId>
      exclusive_access_bubble_destruction_task_id_;
  base::WeakPtrFactory<ExclusiveAccessContextImpl> weak_ptr_factory_{this};
};

#if BUILDFLAG(IS_WIN)
class BrowserView::PipExclusionObserverImpl
    : public content::desktop_capture::PipScreenCaptureExclusionObserver {
 public:
  explicit PipExclusionObserverImpl(views::Widget* widget) : widget_(widget) {
    CHECK(widget_);
    content::desktop_capture::AddPipExclusionObserver(this);
  }

  PipExclusionObserverImpl(const PipExclusionObserverImpl&) = delete;
  PipExclusionObserverImpl& operator=(const PipExclusionObserverImpl&) = delete;

  ~PipExclusionObserverImpl() override {
    content::desktop_capture::RemovePipExclusionObserver(this);
  }

  // content::desktop_capture::PipScreenCaptureExclusionObserver:
  void OnExcludeFromScreenCaptureChanged(bool is_excluded) override {
    widget_->SetExcludeFromScreenCapture(is_excluded);
  }

 private:
  const raw_ptr<views::Widget> widget_;
};
#endif

///////////////////////////////////////////////////////////////////////////////
// BrowserView, public:

BrowserView::BrowserView(BrowserWindowInterface* browser)
    : views::ClientView(nullptr, nullptr),
      exclusive_access_context_(
          std::make_unique<ExclusiveAccessContextImpl>(*this)),
      browser_(browser) {
  if (auto* manager = InitialWebUIWindowMetricsManager::From(browser_.get())) {
    manager->OnBrowserWindowCreated();
  }

  SetShowIcon(::ShouldShowWindowIcon(
      browser_.get(), AppUsesWindowControlsOverlay(), AppUsesTabbed()));

  // Layout deferral during startup is only intended for normal browser windows
  // (which experience redundant layout passes while loading the WebUI toolbar).
  // Non-normal windows (popups, app windows, etc.) do not use the WebUI toolbar
  // and must not defer layout while invisible.
  if (!GetIsNormalType()) {
    startup_layout_state_ = StartupLayoutState::kDisabled;
  }

  // In forced app mode, all size controls are always disabled. Otherwise, use
  // `create_params` to enable/disable specific size controls.
  if (IsRunningInForcedAppMode()) {
    SetHasWindowSizeControls(false);
  } else if (GetIsPictureInPictureType()) {
    // Picture in picture windows must always have a title, can never minimize,
    // and can never maximize regardless of what the params say.
    SetShowTitle(true);
    SetCanMinimize(false);
    SetCanMaximize(false);
    SetCanFullscreen(false);
    SetCanResize(true);
  } else {
    SetCanResize(
        BrowserInitState::From(&*browser_)->create_params().can_resize);
    SetCanMaximize(
        BrowserInitState::From(&*browser_)->create_params().can_maximize);
    SetCanFullscreen(
        BrowserInitState::From(&*browser_)->create_params().can_fullscreen);
    SetCanMinimize(true);
  }

  SetProperty(views::kElementIdentifierKey, kBrowserViewElementId);

  browser_->GetTabStripModel()->AddObserver(this);

  main_background_region_ =
      AddChildView(std::make_unique<MainBackgroundRegionView>(*this));
  main_background_region_->SetProperty(
      views::kElementIdentifierKey,
      BrowserViewLayoutViews::kMainBackgroundRegionElementId);

  // Zephyrus: the cinematic gradient is the window ground -- the first view
  // after the plain background, so every surface of the chrome paints on top
  // of it. Not in a private window, whose flat grey is how you know it is one.
  if (zephyrus::IsTypeNormal(browser_) &&
      !browser_->GetProfile()->IsOffTheRecord()) {
    zephyrus_gradient_ =
        AddChildView(std::make_unique<zephyrus::ZephyrusGradientView>(this));
  }

  top_container_ = AddChildView(std::make_unique<TopContainerView>(this));
  top_container_insertion_index_ = GetIndexOf(top_container_.get());

  toolbar_ = top_container_->AddChildView(
      std::make_unique<ToolbarView>(browser_.get(), this));

  top_container_separator_ = top_container_->AddChildView(
      ContentsSeparator::CreateContentsSeparator());
  top_container_separator_->SetProperty(views::kElementIdentifierKey,
                                        kContentsSeparatorTopEdgeElementId);

  auto multi_contents_view = std::make_unique<MultiContentsView>(
      this, std::make_unique<MultiContentsViewDelegateImpl>(*browser_));
  multi_contents_view_ = AddChildView(std::move(multi_contents_view));
  // Zephyrus: the page card's shadow, rim and bevel, directly above the page
  // and below everything added after it (sidebar, overlays). Normal windows
  // only, as the gradient: a private window keeps its plain look.
  if (zephyrus::IsTypeNormal(browser_) &&
      !browser_->GetProfile()->IsOffTheRecord()) {
    zephyrus_card_bevel_ =
        AddChildView(std::make_unique<zephyrus::ZephyrusCardBevelView>());
  }

  set_contents_view(multi_contents_view_);

  // Zephyrus: floating tab/workspace sidebar, overlaying the left edge of the
  // content area for normal tabbed windows. The hot-zone is added first (lower
  // z-order) so the revealed sidebar paints/handles input above it.
  if (zephyrus::IsTypeNormal(browser_)) {
    zephyrus_workspace_manager_ =
        std::make_unique<ZephyrusWorkspaceManager>(
            zephyrus::AsBrowser(browser_.get()));
    zephyrus_sidebar_hotzone_ =
        AddChildView(std::make_unique<ZephyrusSidebarHotZone>(
            base::BindRepeating(
                [](BrowserView* browser_view) {
                  if (browser_view->zephyrus_sidebar_) {
                    browser_view->zephyrus_sidebar_->Reveal();
                  }
                },
                base::Unretained(this))));
    // The curves a cover leaves off the page card (clipping layout); above the
    // page, below the sidebar.
    AddChildView(std::make_unique<ZephyrusClipCornersView>());
    zephyrus_sidebar_ =
        AddChildView(std::make_unique<ZephyrusSidebarView>(this));
    // The horizontal-tabs layout's strip. Made for every normal window and
    // shown only in that layout (OnZephyrusUiLayoutChanged), so switching
    // layout is a visibility change rather than a rebuild of the window.
    zephyrus_tab_strip_ =
        AddChildView(std::make_unique<ZephyrusTabStrip>(this));
    zephyrus_tab_strip_->SetVisible(false);

    // The agent's panel mirrors the sidebar on the other edge. Added here
    // so it shares the sidebar's lifetime and the same normal-window test:
    // a popup or app window has neither.
    zephyrus_agent_panel_ = AddChildView(
        std::make_unique<zephyrus::agent::ZephyrusAgentPanel>(this));

    // The first-run screens. Added BEFORE the mascot so the mascot, which
    // FitToParent keeps last, is drawn over them and can react to each step.
    zephyrus_onboarding_ = AddChildView(
        std::make_unique<zephyrus::ZephyrusOnboarding>(this));

    // The agent's mascot: a transparent layer over the whole window that is
    // also the agent's pointer. Kept on top by FitToParent, which the layout
    // calls, so it stays above anything added after it.
    zephyrus_agent_mascot_ = AddChildView(
        std::make_unique<zephyrus::agent::ZephyrusAgentMascotOverlay>(this));
    zephyrus_agent_mascot_->RefreshPresence();
    // What it says, above it. A sibling ABOVE the overlay, not a child of it: the
    // overlay passes every click through, and the bubble has to catch the ones
    // aimed at its own buttons.
    zephyrus_mascot_bubble_ = AddChildView(
        std::make_unique<zephyrus::agent::ZephyrusMascotBubble>());
    zephyrus_agent_mascot_->SetBubble(zephyrus_mascot_bubble_);

    // The theming panel shares that column. Only one is open at a time,
    // so the window never has to be wide enough for both.
    zephyrus_customize_panel_ = AddChildView(
        std::make_unique<zephyrus::ZephyrusCustomizePanel>(this));

    // Added after the sidebar so it sits above the panel, and above the
    // contents container it also overlaps -- the seam it grabs spans both.
    zephyrus_sidebar_resize_handle_ =
        AddChildView(std::make_unique<ZephyrusSidebarResizeHandle>(
            base::BindRepeating(
                [](BrowserView* bv) {
                  return bv->zephyrus_sidebar_
                             ? bv->zephyrus_sidebar_->GetSidebarWidth()
                             : ZephyrusSidebarView::kDefaultSidebarWidth;
                },
                base::Unretained(this)),
            base::BindRepeating(
                [](BrowserView* bv, int w) {
                  if (bv->zephyrus_sidebar_) {
                    bv->zephyrus_sidebar_->OnResizeDragged(w);
                  }
                },
                base::Unretained(this)),
            base::BindRepeating(
                [](BrowserView* bv) {
                  if (bv->zephyrus_sidebar_) {
                    bv->zephyrus_sidebar_->OnResizeFinished();
                  }
                },
                base::Unretained(this)),
            base::BindRepeating(
                [](BrowserView* bv) {
                  if (bv->zephyrus_sidebar_) {
                    bv->zephyrus_sidebar_->ResetWidthToDefault();
                  }
                },
                base::Unretained(this))));
    // Right-clicking the panel edge must still open the sidebar menu. The
    // handle now covers 9px of the panel, and without this that band would
    // silently lose its context menu -- the handle is a child of BrowserView,
    // so an unhandled press there does NOT fall through to the sidebar.
    // ZephyrusSidebarView is itself the controller, and it degrades correctly
    // for a non-row source: AsViewClass<ZephyrusTabRow> returns null and only
    // the sidebar-level items are shown.
    zephyrus_sidebar_resize_handle_->set_context_menu_controller(
        zephyrus_sidebar_);
    zephyrus_sidebar_resize_handle_->SetVisible(false);

    // The Ctrl+T search card. Added after the sidebar so it sits above it, and
    // it starts hidden: Show() toggles it. It sizes itself to the window when
    // revealed, so it needs no slot in BrowserView's layout.
    zephyrus_search_overlay_ =
        AddChildView(std::make_unique<ZephyrusSearchOverlay>(this));
    zephyrus_tab_switcher_ =
        AddChildView(std::make_unique<ZephyrusTabSwitcher>(this));
    // Glance: the card that previews an Alt+clicked link. Hidden until one is
    // opened; it sizes itself to the page area (see Layout()).
    zephyrus_glance_ =
        AddChildView(std::make_unique<ZephyrusGlanceView>(this));
    zephyrus_glance_controller_ =
        std::make_unique<ZephyrusGlanceController>(this, zephyrus_glance_);
  }

  // InfoBarContainer needs to be added as a child here for drop-shadow, but
  // needs to come after toolbar in focus order (see EnsureFocusOrder()).
  infobar_container_ =
      AddChildView(std::make_unique<InfoBarContainerView>(this));

  // This frames some/all of the top container plus infobars, contents, and
  // contents-height side panel when the toolbar-height side panel is visible.
  // It must render after those elements.
  main_shadow_overlay_ =
      AddChildView(std::make_unique<ShadowOverlayView>(*this));
  main_shadow_overlay_->SetProperty(
      views::kElementIdentifierKey,
      BrowserViewLayoutViews::kShadowOverlayElementId);

  side_panel_ = AddChildView(std::make_unique<SidePanel>(this));

  // Tabstrip comes basically last because it should be before toolbar in the
  // focus order but also needs to paint on top of everything.
  horizontal_tab_strip_region_view_ =
      AddChildView(CreateHorizontalTabStripRegionView(this));
  horizontal_tab_strip_region_insertion_index_ =
      GetIndexOf(horizontal_tab_strip_region_view_.get());

  auto* const vertical_tab_strip_state_controller =
      tabs::VerticalTabStripStateController::From(browser_);
  if (vertical_tab_strip_state_controller) {
    auto vertical_tab_strip_container =
        std::make_unique<VerticalTabStripRegionView>(
            vertical_tab_strip_state_controller,
            BrowserActions::From(browser_)->root_action_item(), this);

    if (features::IsGlassFrameEnabled()) {
      vertical_tab_strip_background_blur_backdrop_ = AddChildView(
          std::make_unique<VerticalTabStripBackgroundBlurBackdrop>());
    }
    vertical_tab_strip_region_view_ =
        AddChildView(std::move(vertical_tab_strip_container));

    vertical_tab_strip_top_corner_ =
        AddChildView(std::make_unique<CustomFloatingCorner>(
            *this, CornerOrientation::kTopLeading,
            views::ShapeContextTokens::kContentSeparatorRadius,
            CustomFloatingCorner::FrameTheme(), kColorVerticalTabStripShadow,
            /*is_vertical_window_edge=*/true));
    vertical_tab_strip_top_corner_->SetProperty(
        views::kElementIdentifierKey,
        BrowserViewLayoutViews::kVerticalTabStripTopCornerElementId);
    vertical_tab_strip_bottom_corner_ =
        AddChildView(std::make_unique<CustomFloatingCorner>(
            *this, CornerOrientation::kBottomLeading,
            views::ShapeContextTokens::kContentSeparatorRadius,
            CustomFloatingCorner::FrameTheme(), kColorVerticalTabStripShadow,
            /*is_vertical_window_edge=*/true));
    vertical_tab_strip_bottom_corner_->SetProperty(
        views::kElementIdentifierKey,
        BrowserViewLayoutViews::kVerticalTabStripBottomCornerElementId);
  } else {
    horizontal_tab_strip_region_view_->InitializeTabStrip();
  }

  if (auto* const organizer_panel_controller =
          OrganizerPanelController::From(browser_)) {
    organizer_tray_ =
        AddChildView(std::make_unique<OrganizerTrayView>(*browser_, this));
    organizer_panel_controller->SetPanelView(
        base::PassKey<BrowserView>(), OrganizerPanelView::Create(*browser_));
  }

  // Create do-nothing view for the sake of controlling the z-order of the find
  // bar widget.
  find_bar_host_view_ = AddChildView(std::make_unique<View>());

  // Zephyrus: M3's SCRIM -- the `scrim` role, which is neutral 0 (black) in
  // both themes, at the spec's 32%.
  //
  // This was the retired palette's ground at 85%, on the grounds that a black
  // scrim does nothing over a black page. That is true, and M3's answer is the
  // dialog, not the scrim: the dialog sits on surfaceContainerHigh, which is
  // distinguishable from black by tone. At 85% the scrim hid the page instead
  // of dimming it. It was also captured once, at construction, so after a
  // theme change it kept the OLD theme's ground; black needs no refresh.
  // It covers the whole client area, so the toolbar and sidebar recede with
  // the page.
  constexpr SkAlpha kM3ScrimOpacity = 0x52;  // 32%
  window_scrim_view_ = AddChildView(std::make_unique<ScrimView>(
      SkColorSetA(SK_ColorBLACK, kM3ScrimOpacity)));
  window_scrim_view_->layer()->SetName("BrowserView:WindowScrimView");

  side_panel_content_transition_scrim_view_ =
      AddChildView(std::make_unique<ScrimView>(kColorToolbar));
  side_panel_content_transition_scrim_view_->layer()->SetOpacity(0.0f);
  side_panel_content_transition_scrim_view_->SetVisible(false);

#if BUILDFLAG(IS_WIN)
  // Create a custom JumpList and add it to an observer of TabRestoreService
  // so we can update the custom JumpList when a tab is added or removed.
  // JumpList is created asynchronously with a low priority to not delay the
  // startup.
  if (JumpList::Enabled()) {
    content::BrowserThread::PostBestEffortTask(
        FROM_HERE, base::SingleThreadTaskRunner::GetCurrentDefault(),
        base::BindOnce(&BrowserView::CreateJumpList,
                       weak_ptr_factory_.GetWeakPtr()));
  }
#endif

  registrar_.Init(GetProfile()->GetPrefs());
  registrar_.Add(
      prefs::kFullscreenAllowed,
      base::BindRepeating(&BrowserView::UpdateFullscreenAllowedFromPolicy,
                          base::Unretained(this), CanFullscreen()));
  UpdateFullscreenAllowedFromPolicy(CanFullscreen());
  if (zephyrus_gradient_) {
    for (const char* pref :
         {zephyrus::gradient::kPresetPref, zephyrus::gradient::kMotionPref}) {
      registrar_.Add(pref, base::BindRepeating(
                               &BrowserView::OnZephyrusGradientPrefChanged,
                               base::Unretained(this)));
    }
    OnZephyrusGradientPrefChanged();
  }
  if (zephyrus_tab_strip_) {
    // Every window follows the layout live, the same moment it is picked.
    registrar_.Add(zephyrus::kUiLayoutPref,
                   base::BindRepeating(&BrowserView::OnZephyrusUiLayoutChanged,
                                       base::Unretained(this)));
    OnZephyrusUiLayoutChanged();
  }

  WebUIContentsPreloadManager::GetInstance()->WarmupForBrowser(browser_.get());

  browser_->GetFeatures().InitPostBrowserViewConstruction(this);

  if (auto* theme_observer = BrowserWindowThemeObserver::From(browser_.get())) {
    theme_changed_subscription_ =
        theme_observer->RegisterThemeChangedCallback(base::BindRepeating(
            &BrowserView::UserChangedTheme, base::Unretained(this)));
  }

  if (auto* zoom_observer = BrowserWindowZoomObserver::From(browser_.get())) {
    zoom_changed_subscription_ =
        zoom_observer->RegisterZoomChangedCallback(base::BindRepeating(
            &BrowserView::ZoomChangedForActiveTab, base::Unretained(this)));
  }

  if (vertical_tab_strip_state_controller) {
    vertical_tab_subscription_ =
        vertical_tab_strip_state_controller->RegisterOnModeChanged(
            base::BindRepeating(&BrowserView::OnVerticalTabStripModeChanged,
                                base::Unretained(this)));
  }

  GetViewAccessibility().SetRole(ax::mojom::Role::kClient);

  if (GetFocusManager()) {
    focus_manager_observation_.Observe(GetFocusManager());
  }

  if (auto* global_error_service =
          GlobalErrorServiceFactory::GetForProfile(GetProfile())) {
    global_error_observation_.Observe(global_error_service);
  }

#if BUILDFLAG(IS_CHROMEOS)
  on_locked_task_subscription_ =
      ash::boca::OnTaskLockedController::From(browser_)
          ->AddLockedForOnTaskUpdatedCallback(base::BindRepeating(
              &BrowserView::OnLockedForOnTaskUpdated, base::Unretained(this)));
#endif

  // This must be set before BrowserView::AddedToWidget() which relies on
  // a fully-initialized BrowserAnimationController for initial layout setup.
  auto* const animation_controller = BrowserAnimationController::From(browser_);
  CHECK(animation_controller);
  animation_controller->set_browser_view(this);
}

BrowserView::~BrowserView() {
  // Remove the layout manager to avoid dangling. This needs to be earlier than
  // other cleanups that destroy views referenced in the layout manager.
  SetLayoutManager(nullptr);

  tab_search_bubble_host_.reset();

  global_error_observation_.Reset();

  // Destroy the top controls slide controller first as it depends on the
  // tabstrip model and the browser frame.
  top_controls_slide_controller_.reset();

  // All the tabs should have been destroyed already. If we were closed by the
  // OS with some tabs than the BrowserNativeWidget should have destroyed them.
  DCHECK_EQ(0, browser_->GetTabStripModel()->count());

  // Stop the animation timer explicitly here to avoid running it in a nested
  // message loop, which may run by Browser destructor.
  loading_animation_timer_.Stop();

  // Reset autofill bubble handler to make sure it does not out-live toolbar,
  // since it is responsible for showing autofill related bubbles from toolbar's
  // child views and it is an observer for avatar toolbar button if any.
  autofill_bubble_handler_.reset();

  // These are raw pointers to child views, so they need to be set to null
  // before `RemoveAllChildViews()` is called to avoid dangling.
  browser_widget_ = nullptr;
  main_background_region_ = nullptr;
  top_container_ = nullptr;
  zephyrus_gradient_ = nullptr;
  web_app_frame_toolbar_ = nullptr;
  web_app_window_title_ = nullptr;
  horizontal_tab_strip_region_view_ = nullptr;

  toolbar_ = nullptr;
  top_container_separator_ = nullptr;
  find_bar_host_view_ = nullptr;
  infobar_container_ = nullptr;
  multi_contents_view_ = nullptr;
  zephyrus_card_bevel_ = nullptr;
  main_shadow_overlay_ = nullptr;
  window_scrim_view_ = nullptr;
  side_panel_content_transition_scrim_view_ = nullptr;
  vertical_tab_strip_region_view_ = nullptr;
  vertical_tab_strip_background_blur_backdrop_ = nullptr;
  vertical_tab_strip_top_corner_ = nullptr;
  vertical_tab_strip_bottom_corner_ = nullptr;
  organizer_tray_ = nullptr;
  side_panel_ = nullptr;

#if BUILDFLAG(IS_MAC)
  tab_overlay_view_ = nullptr;

  overlay_widget_.reset();
  tab_overlay_widget_.reset();
#endif

  // Child views maintain PrefMember attributes that point to
  // OffTheRecordProfile's PrefService which gets deleted by ~Browser.
  RemoveAllChildViews();
}

// static
BrowserWindow* BrowserWindow::FindBrowserWindowWithWebContents(
    content::WebContents* web_contents) {
  // Check first to see if the we can find a top level widget for the
  // `web_contents`. This covers the case of searching for the browser window
  // associated with a non-tab contents and the active tab contents. Fall back
  // to searching the tab strip model for a tab contents match. This later
  // search is necessary as a tab contents can be swapped out of the browser
  // window's ContentWebView on a tab switch and may disassociate with its top
  // level NativeView.
  if (const auto* widget = views::Widget::GetTopLevelWidgetForNativeView(
          web_contents->GetNativeView())) {
    return BrowserView::GetBrowserViewForNativeWindow(
        widget->GetNativeWindow());
  }
  const auto* browser =
      GlobalBrowserCollection::GetInstance()->FindBrowserWithTab(web_contents);
  return browser ? BrowserView::GetBrowserViewForBrowser(browser) : nullptr;
}

// static
BrowserView* BrowserView::GetBrowserViewForNativeWindow(
    gfx::NativeWindow window) {
  views::Widget* widget = views::Widget::GetWidgetForNativeWindow(window);
  return widget ? reinterpret_cast<BrowserView*>(
                      widget->GetNativeWindowProperty(kBrowserViewKey))
                : nullptr;
}

// static
BrowserView* BrowserView::GetBrowserViewForBrowser(
    const BrowserWindowInterface* browser) {
  // In unit tests, the BrowserWindow may not be a BrowserView even
  // in Views Browser builds. Always go through the ForNativeWindow path, which
  // is robust against being given any kind of native window.
  //
  // Also, tests don't always have a non-null NativeWindow backing the
  // BrowserWindow, so be sure to check for that as well.
  //
  // Lastly note that this function can be called during construction of
  // Browser, at which point `browser->GetWindow()` might return nullptr.
  if (!browser->GetWindow() || !browser->GetWindow()->GetNativeWindow()) {
    return nullptr;
  }
  return GetBrowserViewForNativeWindow(browser->GetWindow()->GetNativeWindow());
}

// static
void BrowserView::SetDisableRevealerDelayForTesting(bool disable) {
  g_disable_revealer_delay_for_testing = disable;
}

gfx::Rect BrowserView::GetFindBarBoundingBox() const {
  gfx::Rect contents_bounds = multi_contents_view_->ConvertRectToWidget(
      multi_contents_view_->GetLocalBounds());

  // If the location bar is visible use it to position the bounding box,
  // otherwise use the contents container.
  auto* const immersive_mode_controller =
      ImmersiveModeController::From(browser());
  if (!immersive_mode_controller->IsEnabled() ||
      immersive_mode_controller->IsRevealed()) {
    const gfx::Rect bounding_box =
        ToolbarButtonProvider::From(browser_)->GetFindBarBoundingBox(
            contents_bounds.bottom());
    if (!bounding_box.IsEmpty()) {
      return bounding_box;
    }
  }

  contents_bounds.Inset(gfx::Insets::TLBR(0, 0, 0, gfx::scrollbar_size()));
  return multi_contents_view_->GetMirroredRect(contents_bounds);
}

ClientFrameElementInfo BrowserView::GetFrameElementInfo() const {
  // We want to return tabstrip_->height(), but we might be called in the midst
  // of layout, when that hasn't yet been updated to reflect the current state.
  // So return what the tabstrip height _ought_ to be right now.
  ClientFrameElementInfo info;
  info.tabstrip_preferred_height =
      ShouldDrawTabStrip() && !ShouldDrawVerticalTabStrip() &&
              horizontal_tab_strip_region_view_ &&
              horizontal_tab_strip_region_view_->GetTabStripView()
          ? horizontal_tab_strip_region_view_->GetTabStripView()
                ->GetPreferredSize()
                .height()
          : 0;
  if (toolbar_ && ShouldDrawVerticalTabStrip()) {
    info.toolbar_minimum_height = toolbar_->GetMinimumSize().height();
  } else if (web_app_frame_toolbar_ && ShouldDrawWebAppFrameToolbar()) {
    info.toolbar_minimum_height =
        web_app_frame_toolbar_->GetMinimumSize().height();
  }
  if (toolbar_ && IsToolbarVisible()) {
    info.toolbar_preferred_height = toolbar_->GetPreferredSize().height();
  }
  return info;
}

gfx::Size BrowserView::GetWebAppFrameToolbarPreferredSize() const {
  return web_app_frame_toolbar_ ? web_app_frame_toolbar_->GetPreferredSize()
                                : gfx::Size();
}

SidePanelAnimationContentView* BrowserView::SetSidePanelAnimationContent(
    std::unique_ptr<SidePanelAnimationContentView> content) {
  CHECK(!content || !GetSidePanelAnimationContent());
  SidePanelAnimationContentView* content_ptr = content.get();
  SidePanelAnimationContentView* current = GetSidePanelAnimationContent();
  GetBrowserViewLayout()->set_side_panel_animation_content(content_ptr);
  if (content) {
    // Insert the animation content at the scrim's index so that the scrim
    // covers the animation content when it is visible.
    const std::optional<size_t> scrim_index =
        GetIndexOf(side_panel_content_transition_scrim_view_.get());
    CHECK(scrim_index.has_value());
    AddChildViewAt(std::move(content), *scrim_index);
  } else if (current) {
    RemoveChildViewT(current);
  }
  return content_ptr;
}

SidePanelAnimationContentView* BrowserView::GetSidePanelAnimationContent() {
  return GetBrowserViewLayout()->side_panel_animation_content();
}

ContentsContainerView* BrowserView::GetActiveContentsContainerView() {
  return multi_contents_view_->GetActiveContentsContainerView();
}

ContentsContainerView* BrowserView::GetContentsContainerViewFor(
    content::WebContents* web_contents) {
  return multi_contents_view_->GetContentsContainerViewFor(web_contents);
}

std::vector<raw_ptr<ContentsContainerView, DanglingUntriaged>>
BrowserView::GetContentsContainerViews() {
  return multi_contents_view_->contents_container_views();
}

TabStrip* BrowserView::horizontal_tab_strip_for_testing() {
  if (views::IsViewClass<HorizontalTabStripRegionViewOld>(
          horizontal_tab_strip_region_view_)) {
    return static_cast<HorizontalTabStripRegionViewOld*>(
               horizontal_tab_strip_region_view_)
        ->tab_strip();
  }
  return nullptr;
}

views::View* BrowserView::contents_container() {
  return multi_contents_view_;
}

TabStripRegionView* BrowserView::tab_strip_view() const {
  auto* controller = tabs::VerticalTabStripStateController::From(browser_);
  if (vertical_tab_strip_region_view_ && controller &&
      controller->ShouldDisplayVerticalTabs()) {
    return vertical_tab_strip_region_view_.get();
  }

  return horizontal_tab_strip_region_view_.get();
}

ContentsWebView* BrowserView::contents_web_view_for_testing() {
  return static_cast<ContentsWebView*>(GetContentsView());
}

views::LabelButton* BrowserView::GetGlicButton() {
  auto* controller = tabs::VerticalTabStripStateController::From(browser_);
  if ((vertical_tab_strip_region_view_ && controller &&
       controller->ShouldDisplayVerticalTabs()) ||
      base::FeatureList::IsEnabled(features::kGlicHorizontalTabToolbarButton)) {
    return toolbar()->GetGlicButton();
  }

  return BrowserElementsViews::From(browser_.get())
      ->GetViewAs<views::LabelButton>(kGlicButtonElementId);
}

TabSearchBubbleHost* BrowserView::GetTabSearchBubbleHost() {
  return tab_search_bubble_host_.get();
}

ExclusiveAccessBubbleViews* BrowserView::GetExclusiveAccessBubble() {
  return exclusive_access_context_->exclusive_access_bubble();
}

ExclusiveAccessBubbleViewsContext*
BrowserView::GetExclusiveAccessBubbleViewsContextForTesting() {
  return exclusive_access_context_.get();
}

bool BrowserView::GetTabStripVisible() const {
  if (!ShouldDrawTabStrip()) {
    return false;
  }

  // In non-fullscreen the tabstrip should always be visible.
  auto* const immersive_mode_controller =
      ImmersiveModeController::From(browser());
  if (!immersive_mode_controller || !immersive_mode_controller->IsEnabled()) {
    return true;
  }

  return immersive_mode_controller->IsRevealed();
}

bool BrowserView::ShouldDrawTabStrokes() const {
#if BUILDFLAG(IS_CHROMEOS)
  return false;
#else   // BUILDFLAG(IS_CHROMEOS)

  if (web_app::AppBrowserController::From(browser()) &&
      !web_app::AppBrowserController::From(browser())->has_tab_strip()) {
    // Web apps only draw strokes when there is a TabStrip.
    return false;
  }

  if (ShouldDrawVerticalTabStrip()) {
    // Strokes are not drawn in VerticalTabs.
    return false;
  }

  bool using_system_theme = false;
  if (GetProfile()) {
    auto* theme_service = ThemeServiceFactory::GetForProfile(GetProfile());
    using_system_theme =
        theme_service->IsSystemThemeDistinctFromDefaultTheme() &&
        theme_service->UsingSystemTheme();
  }

  if (!using_system_theme) {
    // Strokes are only supported for system themes.
    return false;
  }

  // The tabstrip normally avoids strokes and relies on the active tab
  // contrasting sufficiently with the frame background.  When there isn't
  // enough contrast, fall back to a stroke.  Always compute the contrast ratio
  // against the active frame color, to avoid toggling the stroke on and off as
  // the window activation state changes.
  constexpr float kMinimumContrastRatioForOutlines = 1.3f;
  const SkColor background_color = TabStyle::Get()->GetTabBackgroundColor(
      TabStyle::TabSelectionState::kActive, /*hovered=*/false,
      /*frame_active=*/true, GetColorProvider());
  const SkColor frame_color =
      GetFrameView()->GetFrameColor(BrowserFrameActiveState::kActive);
  const float contrast_ratio =
      color_utils::GetContrastRatio(background_color, frame_color);
  return contrast_ratio < kMinimumContrastRatioForOutlines;
#endif  // !BUILDFLAG(IS_CHROMEOS)
}

bool BrowserView::ShouldDrawTabStrip() const {
  // Zephyrus: the horizontal tab strip is replaced by the floating sidebar
  // (Phase 4), so it is never drawn for normal tabbed browser windows. Tabs
  // remain fully functional via the TabStripModel; only the horizontal strip
  // view is hidden. Popups/apps/devtools are unaffected.
  if (zephyrus::IsTypeNormal(browser_) && horizontal_tab_strip_region_view_) {
    return false;
  }

  // Return false if this window does not normally display a tabstrip or if the
  // tabstrip is currently hidden, e.g. because we're in fullscreen.
  if (!WindowFeatureController::From(browser_)->SupportsWindowFeature(
          WindowFeatureController::WindowFeature::kFeatureTabStrip)) {
    return false;
  }

  // Return false if the tabstrip has not yet been created (by InitViews()),
  // since callers may otherwise try to access it.
  // Under the TabStripUnification feature, we only initialize the tab strip
  // region view that is active (horizontal or vertical). When the feature is
  // disabled, the horizontal tab strip is created unconditionally.
  if (base::FeatureList::IsEnabled(tabs::kTabStripUnification)) {
    const auto* controller =
        tabs::VerticalTabStripStateController::From(browser_);
    const bool displays_vertical_tabs =
        controller && controller->ShouldDisplayVerticalTabs() &&
        browser_->GetType() == BrowserWindowInterface::Type::TYPE_NORMAL;

    if (displays_vertical_tabs) {
      return vertical_tab_strip_region_view_ &&
             vertical_tab_strip_region_view_->GetTabStripView() != nullptr;
    }

    return horizontal_tab_strip_region_view_ &&
           horizontal_tab_strip_region_view_->GetTabStripView() != nullptr;
  }

  return horizontal_tab_strip_region_view_->GetTabStripView() != nullptr;
}

bool BrowserView::ShouldDrawVerticalTabStrip() const {
  auto* controller = tabs::VerticalTabStripStateController::From(browser_);
  return ShouldDrawTabStrip() && controller &&
         controller->ShouldDisplayVerticalTabs() &&
         browser_->GetType() == BrowserWindowInterface::Type::TYPE_NORMAL;
}

bool BrowserView::ShouldDrawWebAppFrameToolbar() const {
  return !IsUnframedModeEnabled() &&
         GetFrameView()->ShouldShowWebAppFrameToolbar();
}

bool BrowserView::IsVerticalTabStripCollapsed() const {
  if (auto* const controller =
          tabs::VerticalTabStripStateController::From(browser_)) {
    return controller->IsCollapsed();
  }
  return false;
}

bool BrowserView::GetIncognito() const {
  return browser_->GetProfile()->IsIncognitoProfile();
}

bool BrowserView::GetEnterpriseIsolatedMode() const {
  return browser_->GetProfile()->IsEnterpriseIsolatedModeProfile();
}

bool BrowserView::GetGuestSession() const {
  return browser_->GetProfile()->IsGuestSession();
}

bool BrowserView::GetRegularOrGuestSession() const {
  return profiles::IsRegularOrGuestSession(browser_.get());
}

bool BrowserView::GetAccelerator(int cmd_id,
                                 ui::Accelerator* accelerator) const {
  // Different command IDs are used for the task manager for telemetry
  // purpose. Map thees commands to the Task Manager shortcut ID.
  if (cmd_id == IDC_TASK_MANAGER || cmd_id == IDC_TASK_MANAGER_APP_MENU ||
      cmd_id == IDC_TASK_MANAGER_CONTEXT_MENU ||
      cmd_id == IDC_TASK_MANAGER_MAIN_MENU) {
    cmd_id = IDC_TASK_MANAGER_SHORTCUT;
  }

#if BUILDFLAG(IS_MAC)
  // On macOS, most accelerators are defined in MainMenu.xib and are user
  // configurable. Furthermore, their values and enabled state depends on the
  // key window. Views code relies on a static mapping that is not dependent on
  // the key window. Thus, we provide the default Mac accelerator for each
  // CommandId, which is static. This may be inaccurate, but is at least
  // sufficiently well defined for Views to use.
  if (GetDefaultMacAcceleratorForCommandId(cmd_id, accelerator)) {
    return true;
  }
#else
  // We retrieve the accelerator information for standard accelerators
  // for cut, copy and paste.
  if (GetStandardAcceleratorForCommandId(cmd_id, accelerator)) {
    return true;
  }
#endif
  // Else, we retrieve the accelerator information from the accelerator table.
  for (const auto& it : accelerator_table_) {
    if (it.second == cmd_id) {
      *accelerator = it.first;
      return true;
    }
  }
  return false;
}

bool BrowserView::IsAcceleratorRegistered(const ui::Accelerator& accelerator) {
  return accelerator_table_.find(accelerator) != accelerator_table_.end();
}

WebContents* BrowserView::GetActiveWebContents() {
  return browser_->GetTabStripModel()->GetActiveWebContents();
}

bool BrowserView::GetSupportsTabStrip() const {
  return WindowFeatureController::From(browser_)->CanSupportWindowFeature(
      WindowFeatureController::WindowFeature::kFeatureTabStrip);
}

bool BrowserView::GetIsNormalType() const {
  return browser_->GetType() == BrowserWindowInterface::Type::TYPE_NORMAL;
}

bool BrowserView::GetIsWebAppType() const {
  return web_app::AppBrowserController::IsWebApp(browser_.get());
}

bool BrowserView::GetIsPictureInPictureType() const {
  return browser_->GetType() ==
         BrowserWindowInterface::Type::TYPE_PICTURE_IN_PICTURE;
}

std::optional<blink::mojom::PictureInPictureWindowOptions>
BrowserView::GetDocumentPictureInPictureOptions() const {
  return BrowserInitState::From(&*browser_)->create_params().pip_options;
}

bool BrowserView::GetTopControlsSlideBehaviorEnabled() const {
  return top_controls_slide_controller_ &&
         top_controls_slide_controller_->IsEnabled();
}

float BrowserView::GetTopControlsSlideBehaviorShownRatio() const {
  if (top_controls_slide_controller_) {
    return top_controls_slide_controller_->GetShownRatio();
  }

  return 1.f;
}

views::Widget* BrowserView::GetWidgetForAnchoring() {
#if BUILDFLAG(IS_MAC)
  if (WindowFeatureController::From(browser())->UsesImmersiveFullscreenMode()) {
    return IsFullscreen() ? overlay_widget_.get() : GetWidget();
  }
#endif
  return GetWidget();
}

bool BrowserView::IsInSplitView() const {
  return multi_contents_view_->IsInSplitView();
}

void BrowserView::OnVerticalTabStripModeChanged(
    tabs::VerticalTabStripStateController* controller) {
  // Clear selection model
  if (auto* active_tab = browser_->GetTabStripModel()->GetActiveTab()) {
    tabs::TabStripModelSelectionState selection_state(
        browser_->GetTabStripModel());
    selection_state.SetActiveTab(active_tab);
    selection_state.SetAnchorTab(active_tab);
    selection_state.set_focused_group(
        browser_->GetTabStripModel()->GetFocusedGroup());
    browser_->GetTabStripModel()->SetSelectionFromModel(
        std::move(selection_state));
  }

  if (controller->ShouldDisplayVerticalTabs()) {
    horizontal_tab_strip_region_view_->ResetTabStrip();
    vertical_tab_strip_region_view_->InitializeTabStrip();
  } else {
    vertical_tab_strip_region_view_->ResetTabStrip();
    horizontal_tab_strip_region_view_->InitializeTabStrip();
  }

  GetFrameView()->OnTabStripStateChanged();

  UpdateTabSearchBubbleHost();
  InvalidateLayout();
}

///////////////////////////////////////////////////////////////////////////////
// BrowserView, BrowserWindow implementation:

void BrowserView::Show() {
  // Attempts to show closed windows should no-op.
  if (browser_widget_->IsClosed()) {
    return;
  }

  if (auto* manager = InitialWebUIManager::From(browser())) {
    if (manager->RequestDeferShow(base::BindOnce(
            &BrowserView::Show, weak_ptr_factory_.GetWeakPtr()))) {
      return;
    }
  }

#if !BUILDFLAG(IS_WIN) && !BUILDFLAG(IS_CHROMEOS)
  // The Browser associated with this browser window must become the active
  // browser at the time |Show()| is called. This is the natural behavior under
  // Windows and Chrome OS, but other platforms will not trigger
  // OnWidgetActivationChanged() until we return to the runloop. Therefore any
  // calls to Browser::GetLastActive() will return the wrong result if we do not
  // explicitly set it here.
  BrowserActiveStateManager::From(browser())->DidBecomeActive();
#endif

  // If the window is already visible, just activate it.
  if (browser_widget_->IsVisible()) {
    browser_widget_->Activate();
    return;
  }

  // Only set |restore_focus_on_activation_| when it is not set so that restore
  // focus on activation only happen once for the very first Show() call.
  if (!restore_focus_on_activation_.has_value()) {
    restore_focus_on_activation_ = true;
  }

  if (base::FeatureList::IsEnabled(features::kArtificialUIDelay)) {
    base::PlatformThread::Sleep(features::kViewsUIDelayDuration.Get());
  }

  // Guard against destruction by platform event handlers called during Show().
  auto weak_ptr = weak_ptr_factory_.GetWeakPtr();
  browser_widget_->Show();
  if (!weak_ptr) {
    return;
  }

  OnWindowDidShow();

  // Zephyrus: first launch asks the user to name their profile. Posted so the
  // window is fully up before the dialog anchors to it, and a no-op once setup
  // has been completed (a local-state pref), so this is not a startup picker.
  // ZEPHYRUS PROFILES FRONTEND - DISABLED until Google auth lands. This was
  // the first-run "name your profile" prompt; with the profiles UI withdrawn
  // there is nothing for it to set up, and leaving it would show a dialog for
  // a feature the user cannot otherwise reach.
#if 0
  if (browser()->is_type_normal()) {
    base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
        FROM_HERE,
        base::BindOnce(
            [](base::WeakPtr<BrowserView> view) {
              if (view && view->browser()) {
                ZephyrusProfileSwitcher::GetInstance()->MaybeShowFirstRunSetup(
                    view->browser());
              }
            },
            weak_ptr_factory_.GetWeakPtr()));
  }
#endif  // ZEPHYRUS PROFILES FRONTEND - DISABLED

  // The fullscreen transition clears out focus, but there are some cases (for
  // example, new window in Mac fullscreen with toolbar showing) where we need
  // restore it.
  if (browser_widget_->IsFullscreen() &&
      !GetFrameView()->ShouldHideTopUIInFullscreen() && GetFocusManager() &&
      !GetFocusManager()->GetFocusedView()) {
    SetFocusToLocationBar(false);
  }

#if !BUILDFLAG(IS_CHROMEOS)
  if (!accessibility_focus_highlight_) {
    accessibility_focus_highlight_ =
        std::make_unique<AccessibilityFocusHighlight>(this);
  }
#endif  // !BUILDFLAG(IS_CHROMEOS)
}

void BrowserView::ShowInactive() {
  if (!browser_widget_->IsVisible()) {
    browser_widget_->ShowInactive();
  }
}

void BrowserView::Hide() {
  browser_widget_->Hide();
}

bool BrowserView::IsVisible() const {
  return browser_widget_->IsVisible();
}

void BrowserView::SetBounds(const gfx::Rect& bounds) {
  if (BrowserWindowFullscreenController::From(browser())->IsForceFullscreen()) {
    return;
  }

  auto weak_ptr = weak_ptr_factory_.GetWeakPtr();
  exclusive_access_context_->ExitFullscreen();
  if (!weak_ptr) {
    return;
  }

  // If the BrowserFrameView has been created, give it a chance to handle the
  // BrowserWidget's bounds change.
  if (auto* const frame_view = GetFrameView()) {
    frame_view->SetFrameBounds(bounds);
  } else {
    browser_widget_->SetBounds(bounds);
  }
}

void BrowserView::Close() {
  browser_widget_->Close();
}

void BrowserView::Activate() {
  if (browser_widget_->IsClosed()) {
    // Since the activation is asynchronous, it's possible that the browser has
    // been closed before the activation is ready, in this case, we don't have
    // to continue.
    return;
  }

  if (auto* manager = InitialWebUIManager::From(browser())) {
    if (manager->RequestDeferShow(base::BindOnce(
            &BrowserView::Activate, weak_ptr_factory_.GetWeakPtr()))) {
      return;
    }
  }

#if !BUILDFLAG(IS_WIN) && !BUILDFLAG(IS_CHROMEOS)
  // Update the list managed by `BrowserList` synchronously the same way
  // `BrowserView::Show()` does.
  BrowserActiveStateManager::From(browser_)->DidBecomeActive();
#endif
  browser_widget_->Activate();
}

void BrowserView::Deactivate() {
  browser_widget_->Deactivate();
}

bool BrowserView::IsActive() const {
  return browser_widget_->IsActive();
}

void BrowserView::FlashFrame(bool flash) {
  browser_widget_->FlashFrame(flash);
}

ui::ZOrderLevel BrowserView::GetZOrderLevel() const {
  return browser_widget_->GetZOrderLevel();
}

void BrowserView::SetZOrderLevel(ui::ZOrderLevel level) {
  browser_widget_->SetZOrderLevel(level);
}

gfx::NativeWindow BrowserView::GetNativeWindow() const {
  // While the browser destruction is going on, the widget can already be gone,
  // but utility functions like BrowserCollection::FindBrowserWithWindow will
  // still call this.
  return GetWidget() ? GetWidget()->GetNativeWindow() : gfx::NativeWindow();
}

bool BrowserView::IsOnCurrentWorkspace() const {
  // In tests, the native window can be nullptr.
  gfx::NativeWindow native_win = GetNativeWindow();
  if (!native_win) {
    return true;
  }

#if BUILDFLAG(IS_CHROMEOS)
  return chromeos::DesksHelper::Get()->BelongsToActiveDesk(native_win);
#elif BUILDFLAG(IS_WIN)
  std::optional<bool> on_current_workspace =
      native_win->GetHost()->on_current_workspace();
  if (on_current_workspace.has_value()) {
    return on_current_workspace.value();
  }

  // If the window is not cloaked, it is not on another desktop because
  // windows on another virtual desktop are always cloaked.
  if (!gfx::IsWindowCloaked(native_win->GetHost()->GetAcceleratedWidget())) {
    return true;
  }

  Microsoft::WRL::ComPtr<IVirtualDesktopManager> virtual_desktop_manager;
  if (!SUCCEEDED(::CoCreateInstance(_uuidof(VirtualDesktopManager), nullptr,
                                    CLSCTX_ALL,
                                    IID_PPV_ARGS(&virtual_desktop_manager)))) {
    return true;
  }
  // If a IVirtualDesktopManager method failed, we assume the window is on
  // the current virtual desktop.
  return gfx::IsWindowOnCurrentVirtualDesktop(
             native_win->GetHost()->GetAcceleratedWidget(),
             virtual_desktop_manager) != false;
#else
  return true;
#endif  // BUILDFLAG(IS_CHROMEOS)
}

bool BrowserView::IsVisibleOnScreen() const {
#if BUILDFLAG(IS_MAC) || BUILDFLAG(IS_WIN)
  // TODO(crbug.com/405283740): currently only works for mac and windows. See
  // comments around Widget::IsVisibleOnScreen() for more details. Eventually
  // this should work for all platforms.
  return browser_widget_->IsVisibleOnScreen();
#else
  return IsOnCurrentWorkspace();
#endif
}

void BrowserView::SetTopControlsShownRatio(content::WebContents* web_contents,
                                           float ratio) {
  if (top_controls_slide_controller_) {
    top_controls_slide_controller_->SetShownRatio(web_contents, ratio);
  }
}

bool BrowserView::DoBrowserControlsShrinkRendererSize(
    const content::WebContents* contents) const {
  return top_controls_slide_controller_ &&
         top_controls_slide_controller_->DoBrowserControlsShrinkRendererSize(
             contents);
}

ui::NativeTheme* BrowserView::GetNativeTheme() {
  return views::ClientView::GetNativeTheme();
}

const ui::ThemeProvider* BrowserView::GetThemeProvider() const {
  return views::ClientView::GetThemeProvider();
}

const ui::ColorProvider* BrowserView::GetColorProvider() const {
  return views::ClientView::GetColorProvider();
}

ui::ElementContext BrowserView::GetElementContext() {
  return views::ElementTrackerViews::GetContextForView(this);
}

int BrowserView::GetTopControlsHeight() const {
  if (top_controls_slide_controller_ &&
      top_controls_slide_controller_->IsEnabled()) {
    return top_container_->bounds().height();
  }

  // If the top controls slide feature is disabled, we must give the renderers
  // a value of 0, so as they don't get confused thinking that they need to move
  // the top controls first before the pages start scrolling.
  return 0.f;
}

void BrowserView::SetTopControlsGestureScrollInProgress(bool in_progress) {
  if (top_controls_slide_controller_) {
    top_controls_slide_controller_->SetTopControlsGestureScrollInProgress(
        in_progress);
  }
}

std::vector<StatusBubble*> BrowserView::GetStatusBubbles() {
  std::vector<StatusBubble*> status_bubbles;
  for (auto* contents_web_view : GetAllVisibleContentsWebViews()) {
    if (StatusBubble* bubble = contents_web_view->GetStatusBubble()) {
      status_bubbles.push_back(bubble);
    }
  }
  return status_bubbles;
}

void BrowserView::UpdateTitleBar() {
  browser_widget_->UpdateWindowTitle();
  if (web_app_window_title_) {
    DCHECK(GetIsWebAppType());
    web_app_window_title_->SetText(GetWindowTitle());
    InvalidateLayout();
  }
  if (!IsLoadingAnimationRunning() && CanChangeWindowIcon()) {
    browser_widget_->UpdateWindowIcon();
  }
}

void BrowserView::OnBookmarkBarStateChanged(
    BookmarkBar::AnimateChangeType change_type) {
  if (bookmark_bar_view_.get()) {
    BookmarkBar::State new_state = bookmark_bar_state();
    bookmark_bar_view_->SetBookmarkBarState(new_state, change_type);
  }

  if (MaybeShowBookmarkBar(GetActiveWebContents())) {
    // TODO(crbug.com/326362544): Once BrowserViewLayout extends from
    // LayoutManagerBase we should be able to remove this call as
    // LayoutManagerBase will handle invalidating layout when children are added
    // and removed.
    InvalidateLayout();
  }
}

void BrowserView::UpdateLoadingAnimations(bool is_visible) {
  // Zephyrus: the omnibox loading ring follows the same signal the tab
  // throbber does. Browser calls this on every change to loading state AND to
  // whether that loading deserves UI -- which is what keeps the ring off while
  // an ad iframe reloads on a page that finished long ago. MEASURED before
  // this: the ring ran for the whole of a 20 s trace on theguardian.com. An
  // invisible (minimized, occluded) window animates nothing.
  if (LocationBarView* location_bar = GetLocationBarView()) {
    content::WebContents* active = GetActiveWebContents();
    location_bar->SetZephyrusLoading(is_visible && active &&
                                     active->ShouldShowLoadingUI());
  }

  const bool tabs_need_loading_ui =
      browser_->GetTabStripModel()->TabsNeedLoadingUI();
  const bool should_animate = is_visible && tabs_need_loading_ui;

  if (should_animate == IsLoadingAnimationRunning()) {
    return;
  }

  if (should_animate) {
    loading_animation_start_ = base::TimeTicks::Now();
  }

  if (!loading_animation_state_change_closure_.is_null()) {
    std::move(loading_animation_state_change_closure_).Run();
  }

  if (should_animate) {
    if (!loading_animation_timer_.IsRunning()) {
#if BUILDFLAG(IS_CHROMEOS)
      loading_animation_tracker_.emplace(
          GetWidget()->GetCompositor()->RequestNewCompositorMetricsTracker());
      loading_animation_tracker_->Start(ash::metrics_util::ForSmoothnessV3(
          base::BindRepeating(&RecordTabLoadingSmoothness)));
#endif
      static constexpr base::TimeDelta kAnimationUpdateInterval =
          base::Milliseconds(30);
      loading_animation_timer_.Start(
          FROM_HERE, kAnimationUpdateInterval, this,
          &BrowserView::LoadingAnimationTimerCallback);
    }
  } else {
    if (loading_animation_timer_.IsRunning()) {
      loading_animation_timer_.Stop();
#if BUILDFLAG(IS_CHROMEOS)
      loading_animation_tracker_->Stop();
#endif
    }
    // Loads are now complete, update the state if a task was scheduled.
    loading_animation_start_ = base::TimeTicks();
    LoadingAnimationCallback(base::TimeTicks::Now());
  }
}

void BrowserView::SetLoadingAnimationStateChangeClosureForTesting(
    base::OnceClosure closure) {
  loading_animation_state_change_closure_ = std::move(closure);
}

gfx::Point BrowserView::GetThemeOffsetFromBrowserView() const {
  gfx::Point browser_view_origin;
  const views::View* root_view = this;
  while (root_view->parent()) {
    root_view = root_view->parent();
  }
  views::View::ConvertPointToTarget(this, root_view, &browser_view_origin);
  return gfx::Point(
      -browser_view_origin.x(),
      ThemeProperties::kFrameHeightAboveTabs - browser_view_origin.y());
}

bool BrowserView::IsLoadingAnimationRunning() const {
  return !loading_animation_start_.is_null();
}

void BrowserView::OnActiveTabChanged(content::WebContents* old_contents,
                                     content::WebContents* new_contents,
                                     int index,
                                     int reason) {
  DCHECK(new_contents);
  TRACE_EVENT0("ui", "BrowserView::OnActiveTabChanged");
  views::WebView* active_contents_view = GetActiveContentsWebView();
  bool tab_change_in_split_view =
      IsTabChangeInSplitView(old_contents, new_contents);

  if (old_contents && !old_contents->IsBeingDestroyed()) {
    // We do not store the focus when closing the tab to work-around bug 4633.
    // Some reports seem to show that the focus manager and/or focused view can
    // be garbage at that point, it is not clear why.
    old_contents->StoreFocus();
  }

  WebContentsObserver::Observe(new_contents);

  // Zephyrus: tint the title bar with the newly active page's color, and sync
  // the omnibox loading ring to the newly active tab's loading state.
  UpdateZephyrusTitlebarColor();
  if (LocationBarView* location_bar = GetLocationBarView()) {
    location_bar->SetZephyrusLoading(new_contents &&
                                     new_contents->ShouldShowLoadingUI());
  }

  // If |contents_web_view| already has the correct WebContents, we can save
  // some work.  This also prevents extra events from being reported by the
  // Visibility API under Windows, as ChangeWebContents will briefly hide
  // the WebContents window.
  bool change_tab_contents =
      active_contents_view->web_contents() != new_contents &&
      !tab_change_in_split_view;

#if BUILDFLAG(IS_MAC)
  // Widget::IsActive is inconsistent between Mac and Aura, so don't check for
  // it on Mac. The check is also unnecessary for Mac, since restoring focus
  // won't activate the widget on that platform.
  bool will_restore_focus = !browser_->GetTabStripModel()->closing_all() &&
                            GetWidget()->IsVisible() &&
                            !tab_change_in_split_view;
#else
  bool will_restore_focus =
      !browser_->GetTabStripModel()->closing_all() && GetWidget()->IsActive() &&
      GetWidget()->IsVisible() && !tab_change_in_split_view;
#endif
  // Update various elements that are interested in knowing the current
  // WebContents.

  // When we toggle the NTP floating bookmarks bar and/or the info bar,
  // we don't want any WebContents to be attached, so that we
  // avoid an unnecessary resize and re-layout of a WebContents.
  if (change_tab_contents) {
    if (will_restore_focus) {
      // Manually clear focus before setting focus behavior so that the focus
      // is not temporarily advanced to an arbitrary place in the UI via
      // SetFocusBehavior(FocusBehavior::NEVER), confusing screen readers.
      // The saved focus for new_contents is restored after it is attached.
      // In addition, this ensures that the next RestoreFocus() will be
      // read out to screen readers, even if focus doesn't actually change.
      GetWidget()->GetFocusManager()->ClearFocus();
    }

    multi_contents_view_->GetInactiveContentsView()->SetWebContents(nullptr);
    active_contents_view->SetWebContents(nullptr);
  }

  // Do this before updating InfoBarContainer as the InfoBarContainer may
  // callback to us and trigger layout.
  if (bookmark_bar_view_.get()) {
    bookmark_bar_view_->SetBookmarkBarState(
        bookmark_bar_state(), BookmarkBar::DONT_ANIMATE_STATE_CHANGE);
  }

  infobar_container_->ChangeInfoBarManager(
      infobars::ContentInfoBarManager::FromWebContents(new_contents));

  // When switching tabs within a split, we want to layout to be done
  // asynchronously in order to ensure the input events are triggered at the
  // expected position.
  UpdateUIForContents(new_contents, !tab_change_in_split_view);

  if (!IsFullscreen() || !tab_change_in_split_view) {
    RevealTopContainerIfNeeded();
  }

  if (change_tab_contents) {
    // When the location bar or other UI focus will be restored, first send a
    // transient root focus so that screen readers announce the current page
    // title before the restored UI focus.
    if (will_restore_focus) {
      ChromeWebContentsViewFocusHelper* focus_helper =
          ChromeWebContentsViewFocusHelper::FromWebContents(new_contents);
      if (focus_helper &&
          focus_helper->GetStoredFocus() != active_contents_view) {
        GetWidget()->UpdateAccessibleNameForRootView();
        GetWidget()
            ->GetRootView()
            ->GetViewAccessibility()
            .NotifyTransientFocus();
      }
    }

    multi_contents_view_->ExecuteOnEachVisibleContentsView(
        base::BindRepeating([](ContentsWebView* contents_view) {
          contents_view->GetWebContentsCloseHandler()->ActiveTabChanged();
        }));

    const tabs::TabInterface* active_tab =
        tabs::TabInterface::GetFromContents(new_contents);
    if (active_tab->IsSplit()) {
      ShowSplitView(/*focus_active_view=*/false);
    } else {
      if (multi_contents_view_->IsInSplitView()) {
        HideSplitView();
      }
      multi_contents_view_->GetActiveContentsView()->SetWebContents(
          new_contents);
    }

    tabs::TabInterface* tab =
        tabs::TabInterface::MaybeGetFromContents(new_contents);
    SadTabHelper* sad_tab_helper = tab ? SadTabHelper::From(tab) : nullptr;
    if (sad_tab_helper) {
      sad_tab_helper->ReinstallInWebView();
    }

    // Temporarily disable fast resize to ensure that the new active tab
    // updates its layout.
    const bool original_fast_resize =
        multi_contents_view_->GetActiveContentsView()->GetFastResize();
    UpdateFastResizeForContentViews(false);
    multi_contents_view_->DeprecatedLayoutImmediately();
    UpdateFastResizeForContentViews(original_fast_resize);
  } else if (tab_change_in_split_view) {
    UpdateActiveTabInSplitView();
  }

  MaybeUpdateStoredFocusForWebContents(new_contents);

  if (will_restore_focus) {
    // We only restore focus if our window is visible, to avoid invoking blur
    // handlers when we are eventually shown.
    new_contents->RestoreFocus();
  } else if (!GetWidget()->IsActive()) {
    // When the window is inactive during tab switch, restore focus for the
    // active web content on activation.
    GetFocusManager()->SetStoredFocusView(nullptr);
    restore_focus_on_activation_ = true;
  }

  // Update all the UI bits.
  UpdateTitleBar();

  // Zephyrus: after the split view has been shown or hidden above, so the
  // pages reported are the ones actually on show.

  CHECK_DEREF(TranslateBubbleController::From(browser_.get())).CloseBubble();
}

void BrowserView::OnTabDetached(content::WebContents* contents,
                                bool was_active) {
  DCHECK(contents);
  if (!was_active) {
    return;
  }

  // This is to unsubscribe the Window Management permission subscriber.
  if (window_management_subscription_id_) {
    contents->GetPrimaryMainFrame()
        ->GetBrowserContext()
        ->GetPermissionController()
        ->UnsubscribeFromPermissionResultChange(
            window_management_subscription_id_.value());
    window_management_subscription_id_.reset();
  }

  // We need to reset the current tab contents to null before it gets
  // freed. This is because the focus manager performs some operations
  // on the selected WebContents when it is removed.
  multi_contents_view_->ExecuteOnEachVisibleContentsView(
      base::BindRepeating([](ContentsWebView* contents_view) {
        contents_view->GetWebContentsCloseHandler()->ActiveTabChanged();
      }));

  GetActiveContentsWebView()->SetWebContents(nullptr);
  infobar_container_->ChangeInfoBarManager(nullptr);
}

void BrowserView::ZoomChangedForActiveTab(bool can_show_bubble) {
  auto* app_menu_control = toolbar_button_provider()->GetAppMenuControl();
  bool app_menu_showing = app_menu_control && app_menu_control->IsMenuShowing();
  toolbar_button_provider()->ZoomChangedForActiveTab(can_show_bubble &&
                                                     !app_menu_showing);
}

gfx::Rect BrowserView::GetRestoredBounds() const {
  gfx::Rect bounds;
  ui::mojom::WindowShowState state = ui::mojom::WindowShowState::kDefault;
  browser_widget_->GetWindowPlacement(&bounds, &state);
  return bounds;
}

ui::mojom::WindowShowState BrowserView::GetRestoredState() const {
  gfx::Rect bounds;
  ui::mojom::WindowShowState state = ui::mojom::WindowShowState::kDefault;
  browser_widget_->GetWindowPlacement(&bounds, &state);
  return state;
}

gfx::Rect BrowserView::GetBounds() const {
  return browser_widget_->GetWindowBoundsInScreen();
}

gfx::Size BrowserView::GetContentsSize() const {
  DCHECK(initialized_);
  return multi_contents_view_->GetActiveContentsContainerView()->size();
}

void BrowserView::SetContentsSize(const gfx::Size& size) {
  DCHECK(!GetContentsSize().IsEmpty());

  int width_diff = size.width() - GetContentsSize().width();
  int height_diff = size.height() - GetContentsSize().height();

  // Resizing the window may be expensive, so only do it if the size is wrong.
  if (width_diff == 0 && height_diff == 0) {
    return;
  }

  // If in split view, the size diff needs to be scaled by the split ratio to
  // account for the combined width of both contents views.
  if (multi_contents_view_->IsInSplitView()) {
    const double split_ratio = multi_contents_view_->GetSplitRatio();
    CHECK(split_ratio > 0.0 && split_ratio < 1.0);
    const double divider = multi_contents_view_->GetActiveIndex() == 0
                               ? split_ratio
                               : (1.0 - split_ratio);
    if (multi_contents_view_->GetSplitLayout() ==
        split_tabs::SplitTabLayout::kSideBySide) {
      width_diff = std::round(width_diff / divider);
    } else {
      height_diff = std::round(height_diff / divider);
    }
  }

  gfx::Rect bounds = GetBounds();
  bounds.set_width(bounds.width() + width_diff);
  bounds.set_height(bounds.height() + height_diff);

  // Constrain the final bounds to the current screen's available area. Bounds
  // enforcement applied earlier does not know the specific frame dimensions.
  // Changes to the window size should not generally trigger screen changes.
  auto display =
      display::Screen::Get()->GetDisplayNearestWindow(GetNativeWindow());
  bounds.AdjustToFit(display.work_area());
  SetBounds(bounds);
}

bool BrowserView::IsMaximized() const {
  return browser_widget_->IsMaximized();
}

bool BrowserView::IsMinimized() const {
  return browser_widget_->IsMinimized();
}

void BrowserView::Maximize() {
  browser_widget_->Maximize();
}

void BrowserView::Minimize() {
  browser_widget_->Minimize();
}

void BrowserView::Restore() {
  browser_widget_->Restore();
}

bool BrowserView::IsFullscreen() const {
  return browser_widget_->IsFullscreen();
}

void BrowserView::RestoreFocus() {
  WebContents* selected_web_contents = GetActiveWebContents();
  if (selected_web_contents) {
    selected_web_contents->RestoreFocus();
  }
}

void BrowserView::FullscreenStateChanging() {
  // Skip view changes during close, especially to avoid making new OS requests.
  if (browser_widget_->IsClosed()) {
    return;
  }

  if (base::FeatureList::IsEnabled(features::kAsyncFullscreenWindowState)) {
    PrepareFullscreen(IsFullscreen());
  } else {
    ProcessFullscreen(IsFullscreen(), display::kInvalidDisplayId);
  }
}

void BrowserView::FullscreenStateChanged() {
#if BUILDFLAG(IS_CHROMEOS)
  const auto* frame_view =
      views::AsViewClass<BrowserFrameViewChromeOS>(GetFrameView());
  ImmersiveModeController::From(browser())->SetEnabled(
      frame_view->ShouldEnableImmersiveModeController());
#endif

#if !BUILDFLAG(IS_MAC)
  if (AppUsesWindowControlsOverlay()) {
    // Defer the refresh: the fullscreen transition resizes the HWND
    // synchronously, and updating layer state mid-paint trips
    // cc::Layer::IsPropertyChangeAllowed().
    base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
        FROM_HERE,
        base::BindOnce(
            &BrowserView::RefreshWindowControlsOverlayAfterFullscreenTransition,
            GetAsWeakPtr()));
  }
#endif

#if BUILDFLAG(IS_MAC)
  if (AppUsesWindowControlsOverlay()) {
    UpdateWindowControlsOverlayEnabled();
  }

  // In mac fullscreen the toolbar view is hosted in the overlay widget that has
  // a higher z-order level. This overlay widget should be used for anchoring
  // secondary UIs, otherwise they will be covered by the toolbar.
  views::Widget* widget_for_anchoring =
      WindowFeatureController::From(browser())->UsesImmersiveFullscreenMode() &&
              IsFullscreen()
          ? overlay_widget_.get()
          : nullptr;

  multi_contents_view_->SetProperty(views::kWidgetForAnchoringKey,
                                    widget_for_anchoring);
  GetFrameView()->OnFullscreenStateChanged();

#endif  // BUILDFLAG(IS_MAC)

  ExclusiveAccessManager::From(browser_)
      ->fullscreen_controller()
      ->WindowFullscreenStateChanged();

  if (base::FeatureList::IsEnabled(features::kAsyncFullscreenWindowState)) {
    ToolbarSizeChanged(false);
    GetFrameView()->OnFullscreenStateChanged();

    // Reshow the split view after completing the toolbar sizing.
    const tabs::TabInterface* active_tab =
        browser_->GetTabStripModel()->GetActiveTab();
    if (!IsFullscreen() && active_tab && active_tab->IsSplit()) {
      ShowSplitView(GetActiveContentsWebView()->HasFocus() ||
                    !GetFocusManager()->GetFocusedView());
    }
  }
}

ToolbarButtonProvider* BrowserView::toolbar_button_provider() {
  return ToolbarButtonProvider::From(browser_);
}

autofill::AutofillBubbleHandler* BrowserView::GetAutofillBubbleHandler() {
  return autofill_bubble_handler_.get();
}

LocationBar* BrowserView::GetLocationBar() const {
  return toolbar_ ? toolbar_->location_bar() : nullptr;
}

ui::AcceleratorProvider* BrowserView::GetAcceleratorProvider() {
  return this;
}

PinnedToolbarActions* BrowserView::GetPinnedToolbarActions() {
  if (browser_->GetType() != BrowserWindowInterface::Type::TYPE_NORMAL) {
    return nullptr;
  }
  // The provider is registered by the toolbar, so it is absent for windows
  // that have no toolbar and during window teardown.
  ToolbarButtonProvider* const provider = toolbar_button_provider();
  return provider ? provider->GetPinnedToolbarActions() : nullptr;
}

void BrowserView::SetFocusToLocationBar(bool is_user_initiated) {
  // On Windows, changing focus to the location bar causes the browser window to
  // become active. This can steal focus if the user has another window open
  // already. On Chrome OS, changing focus makes a view believe it has a focus
  // even if the widget doens't have a focus. Either cases, we need to ignore
  // this when the browser window isn't active.
#if BUILDFLAG(IS_WIN) || BUILDFLAG(IS_CHROMEOS)
  if (!IsActive()) {
    return;
  }
#endif
  if (!IsLocationBarVisible()) {
    // Zephyrus: the address bar is on the title bar, and a hidden title bar
    // takes it out of sight. Ctrl+L brings the bar out, then focuses the
    // address once it is on screen (the reveal is a short slide).
    if (!zephyrus_titlebar_pinned_ && toolbar_ &&
        WindowFeatureController::From(browser_)->SupportsWindowFeature(
            WindowFeatureController::WindowFeature::kFeatureLocationBar)) {
      RevealZephyrusTitlebarForEdit();
      base::SequencedTaskRunner::GetCurrentDefault()->PostDelayedTask(
          FROM_HERE,
          base::BindOnce(
              [](base::WeakPtr<BrowserView> self, bool user_initiated) {
                if (self && self->IsLocationBarVisible()) {
                  self->SetFocusToLocationBar(user_initiated);
                }
              },
              weak_ptr_factory_.GetWeakPtr(), is_user_initiated),
          base::Milliseconds(60));
    }
    return;
  }

  LocationBar* location_bar = GetLocationBar();
  location_bar->FocusLocation(is_user_initiated,
                              /*clear_focus_if_failed=*/true);
}

void BrowserView::UpdateReloadStopState(bool is_loading, bool force) {
  ReloadControl::Mode mode =
      is_loading ? ReloadControl::Mode::kStop : ReloadControl::Mode::kReload;
  ReloadControl* reload_button =
      ToolbarButtonProvider::From(browser_)->GetReloadButton();
  if (reload_button) {
    reload_button->ChangeMode(mode, force);
  }
}

void BrowserView::UpdateToolbar(content::WebContents* contents) {
  // We may end up here during destruction.
  if (toolbar_) {
    toolbar_->Update(contents);
  }
  for (ContentsContainerView* contents_container :
       multi_contents_view_->contents_container_views()) {
    contents_container->mini_toolbar()->UpdateContents();
  }
}

bool BrowserView::UpdateToolbarSecurityState() {
  // We may end up here during destruction.
  if (toolbar_) {
    return toolbar_->UpdateSecurityState();
  }

  return false;
}

void BrowserView::UpdateCustomTabBarVisibility(bool visible, bool animate) {
  if (toolbar_) {
    toolbar_->UpdateCustomTabBarVisibility(visible, animate);
  }
}

void BrowserView::ResetToolbarTabState(content::WebContents* contents) {
  // We may end up here during destruction.
  if (toolbar_) {
    toolbar_->ResetTabState(contents);
  }
}

void BrowserView::FocusToolbar() {
  // Temporarily reveal the top-of-window views (if not already revealed) so
  // that the toolbar is visible and is considered focusable. If the
  // toolbar gains focus, ImmersiveModeController will keep the top-of-window
  // views revealed.
  std::unique_ptr<ImmersiveRevealedLock> focus_reveal_lock =
      ImmersiveModeController::From(browser())->GetRevealedLock(
          ImmersiveModeController::ANIMATE_REVEAL_YES);

  // Start the traversal within the main toolbar. SetPaneFocus stores
  // the current focused view before changing focus.
  ToolbarButtonProvider::From(browser_)->FocusToolbar();
}

void BrowserView::ToolbarSizeChanged(bool is_animating) {
  // No need to re-layout if the browser has already closed. This is unnecessary
  // and dangerous. For tab modal, its modal dialog manager have already gone.
  // Layout will cause CHECK failure due to missing modal dialog manager.
  if (browser()->IsDeleteScheduled()) {
    return;
  }

  if (is_animating) {
    UpdateFastResizeForContentViews(true);
  }
  UpdateUIForContents(GetActiveWebContents());

  // Do nothing if we're currently participating in a tab dragging process. The
  // fast resize bit will be reset and the web contents will get re-layed out
  // after the tab dragging ends.
  if (browser_widget()->tab_drag_kind() != TabDragKind::kNone) {
    return;
  }

  if (is_animating) {
    UpdateFastResizeForContentViews(false);
  }

  // When transitioning from animating to not animating we need to make sure the
  // multi_contents_view_ gets laid out. If we don't do this and the bounds
  // haven't changed multi_contents_view_ won't get a Layout and we'll end up
  // with a gray rect because the clip wasn't updated.
  if (!is_animating) {
    for (auto* contents_web_view : GetAllVisibleContentsWebViews()) {
      contents_web_view->InvalidateLayout();
    }
    multi_contents_view_->DeprecatedLayoutImmediately();
  }

  // Web apps that use Window Controls Overlay (WCO) revert back to the
  // standalone style title bar when infobars are visible. Update the enabled
  // state of WCO when the size of the toolbar changes since this indicates
  // that the visibility of the infobar may have changed.
  if (AppUsesWindowControlsOverlay()) {
    UpdateWindowControlsOverlayEnabled();
  }

  if (AppUsesUnframedMode()) {
    UpdateUnframedModeEnabled();
  }
}

void BrowserView::TabDraggingStatusChanged(bool is_dragging) {
#if !BUILDFLAG(IS_LINUX)
  UpdateFastResizeForContentViews(is_dragging);

  if (!is_dragging) {
    // When tab dragging is ended, we need to make sure the web contents get
    // re-layed out. Otherwise we may see web contents get clipped to the window
    // size that was used during dragging.
    for (auto* contents_web_view : GetAllVisibleContentsWebViews()) {
      contents_web_view->InvalidateLayout();
    }
    multi_contents_view_->DeprecatedLayoutImmediately();
  }
#endif
}

TabDragTarget* BrowserView::GetTabDragTarget(
    const gfx::Point& point_in_screen) {
  if (ShouldDrawVerticalTabStrip()) {
    if (vertical_tab_strip_region_view_) {
      if (auto* target = vertical_tab_strip_region_view_->GetTabDragTarget(
              point_in_screen)) {
        return target;
      }
    }
  } else if (base::FeatureList::IsEnabled(tabs::kTabStripUnification) &&
             horizontal_tab_strip_region_view_) {
    if (auto* target = horizontal_tab_strip_region_view_->GetTabDragTarget(
            point_in_screen)) {
      return target;
    }
  }
  if (multi_contents_view_->IsInSplitView() ||
      !multi_contents_view_->IsDragAndDropEnabled()) {
    return nullptr;
  }
  if (!multi_contents_view_->GetBoundsInScreen().Contains(point_in_screen)) {
    return nullptr;
  }
  return &multi_contents_view_->drop_target_controller();
}

#if BUILDFLAG(IS_CHROMEOS)

void BrowserView::OnLockedForOnTaskUpdated(bool locked_for_on_task) {
  // Use immersive mode for tabbed PWA.
  if (WindowFeatureController::From(browser())->CanSupportWindowFeature(
          WindowFeatureController::WindowFeature::kFeatureTabStrip)) {
    CHECK_NE(
        GetNativeWindow()->GetProperty(chromeos::kUseImmersiveInTrustedPinned),
        locked_for_on_task);
    GetNativeWindow()->SetProperty(chromeos::kUseImmersiveInTrustedPinned,
                                   locked_for_on_task);
  }
  // TODO(crbug.com/429215055): Move this logic to window manager.
  SetCanMinimize(!locked_for_on_task);
  SetShowCloseButton(!locked_for_on_task);
}

bool BrowserView::IsLockedFullscreen() const {
  const auto* frame_view =
      views::AsViewClass<BrowserFrameViewChromeOS>(GetFrameView());
  return frame_view->IsLockedFullscreen();
}

#endif

base::CallbackListSubscription BrowserView::AddOnLinkOpeningFromGestureCallback(
    OnLinkOpeningFromGestureCallback callback) {
  return link_opened_from_gesture_callbacks_.Add(callback);
}

void BrowserView::LinkOpeningFromGesture(WindowOpenDisposition disposition) {
  link_opened_from_gesture_callbacks_.Notify(disposition);
}

bool BrowserView::AppUsesWindowControlsOverlay() const {
  auto* const app_controller = web_app::AppBrowserController::From(browser());
  return app_controller && app_controller->AppUsesWindowControlsOverlay();
}

bool BrowserView::AppUsesTabbed() const {
  auto* const app_controller = web_app::AppBrowserController::From(browser());
  return app_controller && app_controller->AppUsesTabbed();
}

bool BrowserView::IsWindowControlsOverlayEnabled() const {
  return window_controls_overlay_enabled_;
}

void BrowserView::UpdateWindowControlsOverlayEnabled() {
  UpdateWindowControlsOverlayAvailable();

  // Window Controls Overlay (WCO) is enabled when it is available in the window
  // and declared in the app manifest. Additionally, if the
  // `kDesktopPWAsWindowControlsOverlayWithNoToggle` feature flag is disabled,
  // the user must also enable WCO via the toggle; otherwise, no further user
  // action is required. See `UpdateWindowControlsOverlayAvailable()` for the
  // conditions under which WCO is available.
  auto* const app_controller = web_app::AppBrowserController::From(browser());
  bool enabled = is_window_controls_overlay_available_ && app_controller &&
                 app_controller->IsWindowControlsOverlayEnabled();

  if (enabled == window_controls_overlay_enabled_) {
    return;
  }

  window_controls_overlay_enabled_ = enabled;

  // Clear the title-bar-area rect when window controls overlay is disabled.
  if (!window_controls_overlay_enabled_) {
    // The web contents can be null while the window is closing, but possibly
    // also at other times. See https://crbug.com/40924318.
    SafeInvoke(GetActiveWebContents())
        .Then(&content::WebContents::UpdateWindowControlsOverlay, gfx::Rect());
  }

  if (web_app_frame_toolbar()) {
    web_app_frame_toolbar()->OnWindowControlsOverlayEnabledChanged();
  }

  SafeInvoke(browser_widget_.get())
      .Then(&BrowserWidget::GetFrameView)
      .Then(&BrowserFrameView::WindowControlsOverlayEnabledChanged);

  // When Window Controls Overlay is enabled or disabled, the browser window
  // needs to be re-layed out to make sure the title bar and web contents appear
  // in the correct locations.
  InvalidateLayout();

  const std::u16string& state_change_text =
      IsWindowControlsOverlayEnabled()
          ? l10n_util::GetStringUTF16(
                IDS_WEB_APP_WINDOW_CONTROLS_OVERLAY_ENABLED_ALERT)
          : l10n_util::GetStringUTF16(
                IDS_WEB_APP_WINDOW_CONTROLS_OVERLAY_DISABLED_ALERT);
#if BUILDFLAG(IS_MAC)
  if (browser_widget_) {
    browser_widget_->browser_native_widget()->AnnounceTextInInProcessWindow(
        state_change_text);
  }
#else
  GetViewAccessibility().AnnounceText(state_change_text);
#endif
}

void BrowserView::RefreshWindowControlsOverlayAfterFullscreenTransition() {
  UpdateWindowControlsOverlayEnabled();
  // Schedule (don't force) a layout; a synchronous layout here can mutate
  // compositor state while a frame is still being painted.
  InvalidateLayout();
}

void BrowserView::OnWindowDidShow() {
  if (window_has_shown_) {
    return;
  }
  window_has_shown_ = true;

  startup_metric_utils::GetBrowser().RecordBrowserWindowDisplay(
      base::TimeTicks::Now());

  // Nothing to do for non-tabbed windows.
  if (browser_->GetType() != BrowserWindowInterface::Type::TYPE_NORMAL) {
    return;
  }

  // Show any pending global error bubble.
  GlobalErrorService* service =
      GlobalErrorServiceFactory::GetForProfile(browser_->GetProfile());
  GlobalError* error = service->GetFirstGlobalErrorWithBubbleView();
  if (error) {
    error->ShowBubbleView(browser_);
  }
}

void BrowserView::UpdateWindowControlsOverlayAvailable() {
  bool available = AppUsesWindowControlsOverlay();

  // An empty InfoBarContainerView should not disable WCO, even before layout
  // updates visibility.
  if ((toolbar_ && toolbar_->custom_tab_bar() &&
       toolbar_->custom_tab_bar()->GetVisible()) ||
      (infobar_container_ && !infobar_container_->IsEmpty())) {
    available = false;
  }

  if (ImmersiveModeController::From(browser())->IsEnabled()) {
    available = false;
  }

#if BUILDFLAG(IS_MAC)
  // On macOS, when in fullscreen mode, window controls (the menu bar, title
  // bar, and toolbar) are attached to a separate NSView that slides down from
  // the top of the screen, independent of, and overlapping the WebContents.
  // Disable WCO when in fullscreen, because this space is inaccessible to
  // WebContents. https://crbug.com/41431787.
  if (browser_widget_ && IsFullscreen()) {
    available = false;
  }
#endif

  if (available == is_window_controls_overlay_available_) {
    return;
  }

  DCHECK(AppUsesWindowControlsOverlay());
  is_window_controls_overlay_available_ = available;

  if (web_app_frame_toolbar()) {
    web_app_frame_toolbar()->SetWindowControlsOverlayToggleVisible(available);
  }
}

void BrowserView::UpdateUnframedModeEnabled() {
  bool unframed_mode_enabled = AppUsesUnframedMode();

  // The final visibility of both the CustomTabBarView and the
  // InfobarContainerView is determined by BrowserView::Layout() - initially
  // they will start as visible by default. However BrowserView::Layout() is
  // also dependent on the state of `unframed_mode_enabled_`. To ensure these
  // visibility checks are performed once both views have reached a valid state
  // we must wait for BrowserView::Layout() to resolve first.
  // TODO(crbug.com/429093006): This circular dependency should be resolved and
  // checks against the existence of the custom tab bar or infobar container
  // should be independent of layout state.
  if (!needs_layout() && toolbar_ && toolbar_->custom_tab_bar() &&
      toolbar_->custom_tab_bar()->GetVisible()) {
    unframed_mode_enabled = false;
  } else if (!needs_layout() && infobar_container_ &&
             infobar_container_->GetVisible()) {
    unframed_mode_enabled = false;
  } else if (ImmersiveModeController::From(browser())->IsEnabled()) {
    unframed_mode_enabled = false;
  }

  if (auto* web_contents = GetActiveWebContents()) {
    // Last committed URL is null when PWA is opened from chrome://apps.
    url::Origin origin = url::Origin::Create(web_contents->GetVisibleURL());
    if (!origin.opaque()) {
      blink::mojom::PermissionStatus status =
          web_contents->GetPrimaryMainFrame()
              ->GetBrowserContext()
              ->GetPermissionController()
              ->GetPermissionResultForOriginWithoutContext(
                  content::PermissionDescriptorUtil::
                      CreatePermissionDescriptorForPermissionType(
                          blink::PermissionType::WINDOW_MANAGEMENT),
                  origin)
              .status;

      window_management_permission_granted_ =
          status == blink::mojom::PermissionStatus::GRANTED;
    }

    auto* const app_controller = web_app::AppBrowserController::From(browser());
    if (unframed_mode_enabled && app_controller &&
        !app_controller->UrlMatchesUnframedPattern(
            web_contents->GetVisibleURL())) {
      unframed_mode_enabled = false;
    }
  } else {
    // Defaults to the value of `unframed_mode_enabled` if web contents are
    // null. These get overridden when the app is launched and its web contents
    // are ready.
    window_management_permission_granted_ = unframed_mode_enabled;
  }

  if (unframed_mode_enabled == unframed_mode_enabled_) {
    return;
  }
  unframed_mode_enabled_ = unframed_mode_enabled;

  if (web_app_frame_toolbar()) {
    web_app_frame_toolbar()->UpdateUnframedModeEnabled();
  }
}

void BrowserView::UpdateWindowManagementPermission(
    content::PermissionResult result) {
  window_management_permission_granted_ =
      result.status == blink::mojom::PermissionStatus::GRANTED;

  // The layout has to update to reflect the unframed mode view change.
  InvalidateLayout();
}

void BrowserView::SetWindowManagementPermissionSubscriptionForUnframedMode(
    content::WebContents* web_contents) {
  content::RenderFrameHost* rfh = web_contents->GetPrimaryMainFrame();
  auto* controller = rfh->GetBrowserContext()->GetPermissionController();

  // Last committed URL is null when PWA is opened from chrome://apps.
  url::Origin origin = url::Origin::Create(web_contents->GetVisibleURL());
  if (origin.opaque()) {
    // Permission check should not be tied to an empty origin. This can happen
    // when opening popups from unframed IWAs.
    return;
  }

  UpdateWindowManagementPermission(
      controller->GetPermissionResultForOriginWithoutContext(
          content::PermissionDescriptorUtil::
              CreatePermissionDescriptorForPermissionType(
                  blink::PermissionType::WINDOW_MANAGEMENT),
          origin));

  // It is safe to bind base::Unretained(this) because WebContents is
  // owned by BrowserView.
  window_management_subscription_id_ =
      controller->SubscribeToPermissionResultChange(
          content::PermissionDescriptorUtil::
              CreatePermissionDescriptorForPermissionType(
                  blink::PermissionType::WINDOW_MANAGEMENT),
          /*render_process_host*/ nullptr, rfh, origin.GetURL(),
          /*should_include_device_status=*/false,
          base::BindRepeating(&BrowserView::UpdateWindowManagementPermission,
                              base::Unretained(this)));
}

void BrowserView::ToggleWindowControlsOverlayEnabled(base::OnceClosure done) {
  web_app::AppBrowserController::From(browser())
      ->ToggleWindowControlsOverlayEnabled(
          base::BindOnce(&BrowserView::UpdateWindowControlsOverlayEnabled,
                         weak_ptr_factory_.GetWeakPtr())
              .Then(std::move(done)));
}

bool BrowserView::WidgetOwnedByAnchorContainsPoint(
    const gfx::Point& point_in_browser_view_coords) {
  const auto point_in_screen_coords =
      views::View::ConvertPointToScreen(this, point_in_browser_view_coords);

  auto* anchor_widget = GetWidgetForAnchoring();

  views::Widget::Widgets widgets =
      views::Widget::GetAllOwnedWidgets(anchor_widget->GetNativeView());
  return std::ranges::any_of(widgets, [point_in_screen_coords,
                                       anchor_widget](views::Widget* widget) {
    return widget != anchor_widget && widget->IsVisible() &&
           widget->GetWindowBoundsInScreen().Contains(point_in_screen_coords);
  });
}

bool BrowserView::IsUnframedModeEnabled() const {
  return unframed_mode_enabled_ && window_management_permission_granted_;
}

void BrowserView::ShowChromeLabs() {
  CHECK(IsChromeLabsEnabled());
  ChromeLabsCoordinator::From(browser_)->ShowOrHide();
}

views::WebView* BrowserView::GetActiveContentsWebView() {
  return multi_contents_view_->GetActiveContentsView();
}

BrowserView* BrowserView::AsBrowserView() {
  return this;
}

bool BrowserView::AppUsesUnframedMode() const {
  auto* const app_controller = web_app::AppBrowserController::From(browser());
  return app_controller && app_controller->AppUsesUnframedMode();
}

bool BrowserView::AreDraggableRegionsEnabled() const {
  return IsWindowControlsOverlayEnabled() || IsUnframedModeEnabled();
}

void BrowserView::OnFocusBookmarksToolbar() {
  if (bookmark_bar_view_ && bookmark_bar_view_->GetVisible() &&
      bookmark_bar_view_->GetPreferredSize().height() != 0) {
    bookmark_bar_view_->SetPaneFocusAndFocusDefault();
  }
}

void BrowserView::FocusAppMenu() {
  // Chrome doesn't have a traditional menu bar, but it has a menu button in the
  // main toolbar that plays the same role.  If the user presses a key that
  // would typically focus the menu bar, tell the toolbar to focus the menu
  // button.  If the user presses the key again, return focus to the previous
  // location.
  //
  // Not used on the Mac, which has a normal menu bar.
  if (toolbar_->GetAppMenuFocused()) {
    RestoreFocus();
  } else {
    DCHECK(!ImmersiveModeController::From(browser())->IsEnabled());
    toolbar_->SetPaneFocusAndFocusAppMenu();
  }
}

void BrowserView::TryNotifyWindowBoundsChanged(const gfx::Rect& widget_bounds) {
  if (interactive_resize_in_progress_ || last_widget_bounds_ == widget_bounds) {
    return;
  }

  last_widget_bounds_ = widget_bounds;

  // `extensions::BrowserExtensionWindowController::From()` may be null if we
  // are in the process of creating the Browser. In that case, skip the
  // notification.
  if (auto* const controller =
          extensions::BrowserExtensionWindowController::From(browser())) {
    controller->NotifyWindowBoundsChanged();
  }
}

void BrowserView::OnWidgetVisibilityChanged(views::Widget* widget,
                                            bool visible) {
  UpdateLoadingAnimations(visible);

  if (visible &&
      base::FeatureList::IsEnabled(
          features::kDeferLayoutDuringBrowserStartup) &&
      startup_layout_state_ != StartupLayoutState::kDisabled) {
    // Once the browser window becomes visible for the first time during
    // startup, transition to the disabled state and flush any layouts
    // deferred while invisible to ensure the screen paints with correct
    // bounds. InvalidateLayout() marks the hierarchy dirty, and
    // Widget::LayoutRootViewIfNecessary() lays it out synchronously so that
    // callers or tests inspecting child view bounds immediately after Show()
    // receive up-to-date geometry before the next paint tick.
    startup_layout_state_ = StartupLayoutState::kDisabled;
    if (layout_deferred_while_invisible_) {
      layout_deferred_while_invisible_ = false;
      InvalidateLayout();
      widget->LayoutRootViewIfNecessary();
    }
  }
}

std::optional<bool> BrowserView::GetWebApiWindowResizable() const {
  return resizable_from_web_api_;
}

bool BrowserView::GetCanResize() {
  return CanResize();
}

// TODO(laurila, crbug.com/40276534): Map into new `ui::DisplayState` enum
// instead of `ui::mojom::WindowShowState`.
ui::mojom::WindowShowState BrowserView::GetWindowShowState() const {
  if (IsMaximized()) {
    return ui::mojom::WindowShowState::kMaximized;
  } else if (IsMinimized()) {
    return ui::mojom::WindowShowState::kMinimized;
  } else if (IsFullscreen()) {
    return ui::mojom::WindowShowState::kFullscreen;
  } else {
    return ui::mojom::WindowShowState::kDefault;
  }
}

void BrowserView::SetResizableFromWebApi(std::optional<bool> resizable) {
  // The API is allowed only for PWAs and IWAs
  CHECK(web_app::AppBrowserController::From(browser()));
  if (resizable == resizable_from_web_api_) {
    return;
  }
  resizable_from_web_api_ = resizable;
  NotifyWidgetSizeConstraintsChanged();
  InvalidateLayout();  // To show/hide the maximize button.
}

void BrowserView::SynchronizeRenderWidgetHostVisualPropertiesForMainFrame() {
  if (!base::FeatureList::IsEnabled(
          blink::features::kDesktopPWAsAdditionalWindowingControls)) {
    return;
  }
  content::WebContents* web_contents = GetActiveWebContents();
  if (!web_contents || !web_contents->GetPrimaryMainFrame()) {
    return;
  }

  if (content::RenderWidgetHost* render_widget_host =
          web_contents->GetPrimaryMainFrame()->GetRenderWidgetHost()) {
    render_widget_host->SynchronizeVisualProperties();
  }
}

void BrowserView::NotifyWidgetSizeConstraintsChanged() {
  if (!GetWidget()) {
    return;
  }

  // TODO(crbug.com/40943569): Undo changes in this CL and return to use
  // `WidgetObserver::OnWidgetSizeConstraintsChanged` once zoom levels are
  // refactored so that visual properties can be updated during page load.
  GetWidget()->OnSizeConstraintsChanged();

  // `resizable` @media feature value in renderer needs to be updated.
  SynchronizeRenderWidgetHostVisualPropertiesForMainFrame();
}

void BrowserView::OnWidgetShowStateChanged(views::Widget* widget) {
  // `display-state` @media feature value in renderer needs to be updated.
  SynchronizeRenderWidgetHostVisualPropertiesForMainFrame();
}

void BrowserView::FadeOutZephyrusScrim(base::TimeDelta duration) {
  if (!window_scrim_view_ || !window_scrim_view_->GetVisible() ||
      !window_scrim_view_->layer()) {
    return;
  }
  if (!gfx::Animation::ShouldRenderRichAnimation()) {
    window_scrim_view_->layer()->SetOpacity(0.0f);
    return;
  }
  ui::ScopedLayerAnimationSettings settings(
      window_scrim_view_->layer()->GetAnimator());
  settings.SetTransitionDuration(duration);
  settings.SetTweenType(gfx::Tween::EASE_OUT);
  window_scrim_view_->layer()->SetOpacity(0.0f);
}

void BrowserView::OnWidgetWindowModalVisibilityChanged(views::Widget* widget,
                                                       bool visible) {
#if !BUILDFLAG(IS_MAC)
  // MacOS does not need views window scrim. We use sheets to show window modals
  // (-[NSWindow beginSheet:]), which natively draw a scrim.
  window_scrim_view_->SetVisible(visible);
  // Zephyrus: fade the scrim in rather than snapping, so it arrives with the
  // dialog's own 200ms entrance instead of flashing ahead of it. Only the
  // entrance is animated — on dismissal the dialog vanishes at once, so a
  // lingering scrim would be the thing that looks wrong.
  if (visible && window_scrim_view_->layer() &&
      gfx::Animation::ShouldRenderRichAnimation()) {
    window_scrim_view_->layer()->SetOpacity(0.0f);
    ui::ScopedLayerAnimationSettings settings(
        window_scrim_view_->layer()->GetAnimator());
    settings.SetTransitionDuration(base::Milliseconds(200));
    settings.SetTweenType(gfx::Tween::EASE_OUT_3);
    window_scrim_view_->layer()->SetOpacity(1.0f);
  } else if (window_scrim_view_->layer()) {
    window_scrim_view_->layer()->SetOpacity(1.0f);
  }
#endif
}

void BrowserView::TitleWasSet(content::NavigationEntry* entry) {
  UpdateAccessibleNameForRootView();
}

void BrowserView::DidFinishNavigation(
    content::NavigationHandle* navigation_handle) {
  if (!navigation_handle->IsInPrimaryMainFrame() ||
      !navigation_handle->HasCommitted()) {
    return;
  }

  if (AppUsesUnframedMode() && !window_management_subscription_id_) {
    SetWindowManagementPermissionSubscriptionForUnframedMode(
        navigation_handle->GetWebContents());
  }

  // Zephyrus: a navigation may change the page color; refresh the title bar.
  UpdateZephyrusTitlebarColor();
}

void BrowserView::DidChangeThemeColor() {
  UpdateZephyrusTitlebarColor();
}

void BrowserView::OnBackgroundColorChanged() {
  UpdateZephyrusTitlebarColor();
}

void BrowserView::DidFirstVisuallyNonEmptyPaint() {
  // The page's background color is reliable once it has painted.
  UpdateZephyrusTitlebarColor();
}

void BrowserView::DidStartLoading() {
  // ShouldShowLoadingUI, not "loading": a subframe starting to load is not the
  // page loading, and the ring used to spin for every ad refresh.
  if (LocationBarView* location_bar = GetLocationBarView()) {
    location_bar->SetZephyrusLoading(web_contents() &&
                                     web_contents()->ShouldShowLoadingUI());
  }
}

bool BrowserView::IsZephyrusGroundBackgroundFor(const views::View* view) const {
  if (!zephyrus_gradient_ || !zephyrus_gradient_->IsShowing()) {
    return false;
  }
  // The title bar and toolbar -- unless the bar is floating over the page in
  // its own layer (a hover reveal in the clipping layout), where a missing fill
  // would show the page through it.
  if (view == toolbar_ || view == top_container_) {
    return top_container_ && !top_container_->layer();
  }
  // The docked sidebar column: the glow shows through it. Floating over the page
  // it stays opaque, or the page's text would run through the tab list.
  if (view == zephyrus_sidebar_) {
    return zephyrus_sidebar_attached_;
  }
  // The band the horizontal layout's tab strip owns, between the bar and the
  // page card.
  if (view == zephyrus_tab_strip_) {
    return !top_container_ || !top_container_->layer();
  }
  return false;
}

void BrowserView::UpdateZephyrusGround() {
  if (zephyrus_card_bevel_ && GetWidget()) {
    zephyrus_card_bevel_->SetBoundsRect(GetLocalBounds());
    std::vector<zephyrus::ZephyrusCardBevelView::Card> bevel;
    // Full screen, or a window with no margin round the page: the page IS
    // the window and there is no sheet to stand up.
    if (!IsFullscreen()) {
      for (const auto& [rect, radius] : ZephyrusPageCards(/*as_drawn=*/true)) {
        bevel.push_back({rect, radius});
      }
    }
    zephyrus_card_bevel_->SetCards(std::move(bevel));
  }
  if (!zephyrus_gradient_) {
    return;
  }
  // The surfaces the gradient stands in for decide whether to paint their own fill
  // when they PAINT, and a view that has not been invalidated does not paint
  // again: the docked sidebar's layer kept the opaque fill it painted while it
  // was still floating, and hid the glow behind a stale slab. So the moment
  // "does the gradient stand in for this view" changes, that view repaints.
  const std::array<views::View*, 3> stand_ins = {
      top_container_, zephyrus_sidebar_.get(), zephyrus_tab_strip_.get()};
  for (size_t i = 0; i < stand_ins.size(); ++i) {
    const bool now = stand_ins[i] && IsZephyrusGroundBackgroundFor(stand_ins[i]);
    if (now != zephyrus_ground_stand_in_[i]) {
      zephyrus_ground_stand_in_[i] = now;
      stand_ins[i]->SchedulePaint();
      if (i == 0 && toolbar_) {
        toolbar_->SchedulePaint();
      }
    }
  }
  zephyrus_gradient_->SetBoundsRect(GetLocalBounds());
  // A split view paints an opaque slab behind its two pages; with the gradient
  // showing the slab goes, so the glow reaches the gap and the margin round each
  // page. And every pane's container, not just the active one: the other pane's
  // container keeps whatever ground it was last given, and that would hide it.
  if (multi_contents_view_) {
    multi_contents_view_->SetZephyrusBackgroundHidden(
        zephyrus_gradient_->IsShowing());
  }
  if (zephyrus_gradient_->IsShowing() && multi_contents_view_) {
    for (const auto& container :
         multi_contents_view_->contents_container_views()) {
      if (container && container->background()) {
        container->SetBackground(nullptr);
      }
    }
  }
  // The glass follows the gradient. Also set here, after every layout,
  // because the location bar does not exist yet when the pref is first read.
  if (LocationBarView* location_bar = GetLocationBarView()) {
    location_bar->SetZephyrusGlass(zephyrus_gradient_->IsShowing());
  }
  if (zephyrus_sidebar_) {
    zephyrus_sidebar_->SetZephyrusGlass(zephyrus_gradient_->IsShowing());
  }
  if (!GetWidget()) {
    return;
  }

  std::vector<zephyrus::ZephyrusGradientView::Card> cards;
  for (const auto& [rect, radius] : ZephyrusPageCards()) {
    cards.push_back({rect, radius});
  }
  zephyrus_gradient_->SetCards(std::move(cards));
}

std::vector<std::pair<gfx::Rect, float>> BrowserView::ZephyrusPageCards(
    bool as_drawn) const {
  // Every page card on show: one, or two in a split view.
  std::vector<std::pair<gfx::Rect, float>> cards;
  if (multi_contents_view_ && multi_contents_view_->GetVisible()) {
    const gfx::RoundedCornersF& radii = multi_contents_view_->GetBackgroundRadii();
    const float radius =
        std::max({radii.upper_left(), radii.upper_right(), radii.lower_left(),
                  radii.lower_right(), as_drawn ? 0.0f : 12.0f});
    // Each visible page is a card: one, or two side by side in a split view.
    for (const auto& container :
         multi_contents_view_->contents_container_views()) {
      views::View* contents = container ? container->contents_view() : nullptr;
      if (!contents || !contents->GetVisible() ||
          contents->bounds().IsEmpty()) {
        continue;
      }
      gfx::Rect card = views::View::ConvertRectToTarget(
          contents, this, contents->GetLocalBounds());
      // A sidebar floating over the page (hover reveal, not docked) covers the
      // card's leading edge, so the visible card starts where the sidebar ends.
      // Without this the glow would run on along the top edge above the sidebar
      // and stop dead against it.
      if (!as_drawn && zephyrus_sidebar_ && !zephyrus_sidebar_attached_ &&
          zephyrus_sidebar_->GetVisible()) {
        const int covered_right =
            zephyrus_sidebar_->bounds().x() +
            base::ClampFloor(zephyrus_sidebar_->GetSidebarWidth() *
                             ZephyrusSidebarRevealAmount());
        if (covered_right > card.x()) {
          card.Inset(gfx::Insets::TLBR(
              0, std::min(covered_right - card.x(), card.width()), 0, 0));
        }
      }
      if (card.IsEmpty()) {
        continue;
      }
      // As drawn: the radius the page's own layer is clipped to, which is
      // where the visible curve comes from (ContentsContainerView rounds the
      // ContentsWebView's layer; the background radii can read 0).
      float drawn_radius = radius;
      if (as_drawn && contents->layer()) {
        const gfx::RoundedCornersF& r =
            contents->layer()->rounded_corner_radii();
        drawn_radius = std::max({r.upper_left(), r.upper_right(),
                                 r.lower_left(), r.lower_right()});
      }
      cards.emplace_back(card, drawn_radius);
    }
  }
  return cards;
}

void BrowserView::OnZephyrusGradientPrefChanged() {
  if (!zephyrus_gradient_) {
    return;
  }
  PrefService* prefs = browser_->GetProfile()->GetPrefs();
  zephyrus_gradient_->SetPreset(
      prefs->GetInteger(zephyrus::gradient::kPresetPref));
  zephyrus_gradient_->SetMotion(
      prefs->GetBoolean(zephyrus::gradient::kMotionPref));
  // Every surface the gradient stands in for has to pick its own fill up
  // again (or put it down): the page card's margin has to be re-decided, and
  // everything repaints.
  const bool glass = zephyrus_gradient_->IsShowing();
  if (zephyrus_sidebar_) {
    zephyrus_sidebar_->SetZephyrusGlass(glass);
  }
  if (LocationBarView* location_bar = GetLocationBarView()) {
    location_bar->SetZephyrusGlass(glass);
  }
  zephyrus_last_contents_container_ = 0;
  UpdateZephyrusTitlebarColor();
  UpdateZephyrusGround();
  SchedulePaint();
}

void BrowserView::DidStopLoading() {
  if (LocationBarView* location_bar = GetLocationBarView()) {
    location_bar->SetZephyrusLoading(false);
  }
}

SkColor BrowserView::GetZephyrusThemeColor() const {
  // Private Workspace wears a different base color, and because every Zephyrus
  // surface derives from this one value, changing it here recolors the title
  // bar, toolbar, omnibox, sidebar, and the contents notch together. That
  // whole-window shift is the point: a privacy mode you can mistake for normal
  // browsing is worse than no privacy mode.
  const bool is_private =
      browser_ && browser_->GetProfile() && browser_->GetProfile()->IsOffTheRecord();
  // Private keeps its own grey, deliberately outside the theme: the entire job
  // of that colour is to be unmistakably not-the-normal-window, and a private
  // window that follows the user's theme lands wherever every other window
  // already is.
  if (is_private) {
    return ZephyrusGround(true);
  }

  // This is the WINDOW PLANE -- the frame. Not the base.
  //
  // The distinction is the whole lesson of 2026-09-10, when this returned the
  // base colour and every Zephyrus surface derived from it: the toolbar, the
  // sidebar and the field the content card floats in all became the same
  // colour as the card itself, and the window went flat. The structure was
  // still there, it had simply become invisible.
  //
  // Helium's answer, which this now follows: surfaces read DIFFERENT tokens and
  // the theme moves them together. kColorFrameActive is the plane the card
  // floats in; the card and the panels are kColorSysBase; the toolbar is
  // kColorToolbar (which material_chrome_color_mixer.cc now maps to the frame
  // in dark mode). Two planes, and they stay two planes at every seed colour.
  if (GetWidget()) {
    return GetColorProvider()->GetColor(ui::kColorFrameActive);
  }
  // No widget yet: the fixed ground is the only answer available, and
  // OnThemeChanged() corrects it as soon as there is one.
  return ZephyrusGround(false);
}

void BrowserView::UpdateZephyrusTitlebarColor() {
  if (!zephyrus::IsTypeNormal(browser_) || !toolbar_) {
    return;
  }
  // Zephyrus: PERMANENT theme. The chrome no longer adapts to the active page
  // and does not switch between light and dark — every surface derives from the
  // one fixed base below, so the browser looks identical on every site.
  const std::optional<SkColor> color = GetZephyrusThemeColor();
  // This runs on every navigation/paint signal (including subframes), so skip
  // the downstream rebuilds (toolbar backgrounds, omnibox refresh, sidebar
  // recolor) when the effective color did not actually change.
  const bool color_changed = color != zephyrus_page_color_;
  zephyrus_page_color_ = color;
  if (color_changed) {
    // The toolbar gets its OWN token, not the frame colour.
    //
    // On the default palette these are the same value in dark mode, so nothing
    // moves; under a theme they separate, which is the point. Feeding the
    // toolbar the frame colour is what merged the bar into the window.
    std::optional<SkColor> toolbar_color = color;
    if (GetWidget() && !(browser_ && browser_->GetProfile() &&
                         browser_->GetProfile()->IsOffTheRecord())) {
      toolbar_color = GetColorProvider()->GetColor(kColorToolbar);
    }
    toolbar_->SetZephyrusTitlebarColor(toolbar_color);
    if (zephyrus_sidebar_) {
      // THE SAME COLOUR AS THE TOOLBAR, not the page colour.
      //
      // This used to pass `color` -- the PAGE's colour -- while the toolbar
      // three lines above was deliberately given kColorToolbar instead. Two
      // surfaces that sit directly against each other, fed different inputs on
      // purpose, so they only agreed when a page happened to have no colour.
      // Under a theme the sidebar went page-tinted (pale blue on the NTP) while
      // the title bar stayed on the theme role, and the seam between them was
      // plainly visible.
      //
      // M3 settles which of the two is right: a navigation surface and a
      // toolbar are BOTH surface-container. They are not merely similar, they
      // are the same role -- so they now take the same value by construction
      // and cannot drift apart again.
      //
      // Incognito is unaffected: `toolbar_color` stays `color` there, so both
      // surfaces still receive the same thing.
      //
      // What this gives up is the sidebar tinting toward the page. That was a
      // Nothing-OS-era flourish and it is what caused this mismatch; the title
      // bar had already stopped doing it.
      zephyrus_sidebar_->SetZephyrusColor(toolbar_color);
    }
  }
  // Paint the contents container in the theme color so it shows through the
  // rounded top corners of the web contents (the notch), making the title bar
  // appear to curve into the page. The container view can differ per tab, so
  // refresh it when either the color or the active container changes.
  if (ContentsContainerView* contents_container =
          GetActiveContentsContainerView()) {
    const uintptr_t container_id =
        reinterpret_cast<uintptr_t>(contents_container);
    if (color_changed || container_id != zephyrus_last_contents_container_) {
      // Zephyrus: with the DWM backdrop active this fill is the LARGEST thing
      // covering the glass -- it spans the whole client area behind the page
      // card. Leaving it unpainted is what lets the backdrop show in the margin
      // around the card and beside the sidebar.
      if (zephyrus::HasWindowBackdrop(GetWidget()) ||
          (zephyrus_gradient_ && zephyrus_gradient_->IsShowing())) {
        contents_container->SetBackground(nullptr);
      } else {
        contents_container->SetBackground(
            views::CreateSolidBackground(GetZephyrusThemeColor()));
      }
      zephyrus_last_contents_container_ = container_id;
    }
  }
}

void BrowserView::UpdateZephyrusEmptyState() {
  if (!contents_container() || !browser_->tab_strip_model()) {
    return;
  }
  const bool empty = browser_->tab_strip_model()->empty();
  if (empty == zephyrus_showing_empty_state_) {
    return;
  }
  zephyrus_showing_empty_state_ = empty;

  if (empty) {
    // No tabs: the blurred desktop wallpaper stands in for the missing page.
    // The contents views must also be hidden — a WebContents that has gone away
    // leaves its last painted frame on screen (stock Chromium never has an
    // empty tab strip, so nothing else clears it), and that stale page would
    // cover the wallpaper entirely.
    zephyrus::InstallEmptyWindowBackground(contents_container());
    if (multi_contents_view_) {
      multi_contents_view_->SetVisible(false);
    }
    // Hiding the focused web contents makes the FocusManager advance focus to
    // the next focusable view — the first sidebar row — which then paints its
    // focus ring permanently, because in an empty window nothing ever takes
    // focus back. Nothing should own focus here, so drop it.
    if (views::FocusManager* focus_manager = GetFocusManager()) {
      focus_manager->ClearFocus();
    }
    // The omnibox keeps whatever the last tab showed, because nothing tells it
    // the contents went away — stock Chromium never has a tabless window to
    // refresh. An empty window must not still read "github.com".
    if (toolbar_) {
      toolbar_->Update(nullptr);
      // Update(nullptr) alone leaves "about:blank": with no WebContents the
      // location bar model falls back to that, which is still text in a window
      // that has nothing open. Blank it so only the placeholder shows.
      if (LocationBarView* location_bar = toolbar_->location_bar_view()) {
        if (OmniboxView* omnibox = location_bar->GetOmniboxView()) {
          omnibox->SetUserText(std::u16string(), /*update_popup=*/false);
        }
      }
    }
  } else {
    // Zephyrus: the SECOND place this fill is set, and the one that spans the
    // whole client area. Suppressed under the DWM backdrop for the same reason
    // as the one in UpdateZephyrusTitlebarColor -- an opaque fill here hides
    // the glass everywhere except the non-client edge.
    if (zephyrus::HasWindowBackdrop(GetWidget()) ||
        (zephyrus_gradient_ && zephyrus_gradient_->IsShowing())) {
      contents_container()->SetBackground(nullptr);
    } else {
      contents_container()->SetBackground(
          views::CreateSolidBackground(GetZephyrusThemeColor()));
    }
    if (multi_contents_view_) {
      multi_contents_view_->SetVisible(true);
    }
  }
  contents_container()->SchedulePaint();
}

int BrowserView::ZephyrusSidebarOpenWidth() const {
  if (!zephyrus_sidebar_attached_) {
    return 0;
  }
  return base::ClampFloor(ZephyrusSidebarColumnWidth() *
                          ZephyrusSidebarRevealAmount());
}

double BrowserView::ZephyrusSidebarRevealAmount() const {
  return zephyrus_sidebar_ ? zephyrus_sidebar_->reveal_amount() : 0.0;
}

int BrowserView::ZephyrusSidebarColumnWidth() const {
  // Falls back to the default only before the sidebar exists (early layout
  // during construction); once it does, its width is authoritative.
  return ZephyrusSidebarMargin() +
         (zephyrus_sidebar_ ? zephyrus_sidebar_->GetSidebarWidth()
                            : ZephyrusSidebarView::kDefaultSidebarWidth);
}

void BrowserView::SetZephyrusSidebarAttached(bool attached) {
  if (zephyrus_sidebar_attached_ == attached) {
    return;
  }
  zephyrus_sidebar_attached_ = attached;
  // Relayout moves the contents container off (or back onto) the column. This
  // is the single resize per transition; the panel's own slide is a layer
  // transform and costs nothing.
  InvalidateLayout();
}

void BrowserView::ApplyZephyrusSidebarReveal() {
  // Only the panel. The page's visible rect comes from the layout (which insets
  // by the animated width) and its renderer size from the pin set in
  // UpdateZephyrusSidebarPin — both established BEFORE the layout pass runs, so
  // the pass sees one self-consistent set of values and does not have to be
  // dirtied again mid-flight.
  if (!zephyrus_sidebar_) {
    return;
  }
  // Derived as column MINUS the layout's own value, using the layout's own
  // rounding (ClampFloor), so the panel's right edge and the page's left edge
  // are the same integer at every ratio. Computing this independently with
  // ClampRound disagreed by a pixel at some ratios and opened a hairline seam.
  //
  // Only an ATTACHED (pinned) panel shares that seam with the page. A hover
  // reveal floats over the page and reserves nothing, so there the panel's
  // position comes from the reveal amount alone -- with the same rounding, so
  // the motion is identical either way.
  const int column = ZephyrusSidebarColumnWidth();
  const int shown =
      zephyrus_sidebar_attached_
          ? ZephyrusSidebarOpenWidth()
          : base::ClampFloor(column * ZephyrusSidebarRevealAmount());
  const int shift = column - shown;
  gfx::Transform transform;
  transform.Translate(-shift, 0);
  zephyrus_sidebar_->layer()->SetTransform(transform);
}

void BrowserView::UpdateZephyrusSidebarPin() {
  // Pin the renderer to the width it has with the sidebar CLOSED, and clip the
  // part the sidebar now covers. The page therefore keeps ONE size for the
  // whole slide however far its visible edge has travelled, and resizes once at
  // the end when the pin is cleared.
  //
  // Called from the animation tick, deliberately NOT from inside the layout.
  // SetTargetContentBounds invalidates layout; doing that from BeforeApplyLayout
  // (which is what setting clip_content_for_animation ends up doing) re-dirties
  // the pass that is already running, every frame, with a value that changes
  // every frame. That is the layout storm behind the original stutter — not the
  // cost of a single pass.
  ContentsContainerView* const contents = GetActiveContentsContainerView();
  if (!contents) {
    return;
  }
  const int column = ZephyrusSidebarColumnWidth();
  const int open = ZephyrusSidebarOpenWidth();
  if (!zephyrus_sidebar_attached_ || open >= column) {
    // Settled either way: the laid-out size IS the real size, so stop pinning.
    // Clearing it is the single resize of the interaction.
    contents->SetTargetContentBounds(std::nullopt);
    return;
  }
  // POSITIVE outset on the leading edge: grow the web contents left, back under
  // the panel, and clip it there.
  //
  // Set on the ContentsContainerView directly, NOT via MultiContentsView.
  // MultiContentsView::BeforeApplyLayout negates what it is given
  // (-clipped_area.ToOutsets()), so routing through it inverted the sign and
  // SHRANK the contents away from the container's left edge instead — which is
  // the grey strip that appeared between the panel and the page.
  contents->SetTargetContentBounds(gfx::Outsets::TLBR(0, open, 0, 0));
}

int BrowserView::ZephyrusAgentPanelWidth() const {
  return zephyrus_agent_panel_ ? zephyrus_agent_panel_->GetReservedWidth() : 0;
}

int BrowserView::ZephyrusCustomizePanelWidth() const {
  return zephyrus_customize_panel_
             ? zephyrus_customize_panel_->GetReservedWidth()
             : 0;
}

void BrowserView::UpdateZephyrusCustomizePanelBounds() {
  // Bounds derived from the content card, exactly as the agent panel
  // does: the page's right edge IS this panel's left edge, at every
  // scale factor.
  if (!zephyrus_customize_panel_ || !contents_container()) {
    return;
  }
  // Visible, not open: during the slide out the panel is closed but still on
  // screen, and it still needs correct bounds if a layout runs mid-flight.
  if (!zephyrus_customize_panel_->GetVisible()) {
    return;
  }

  // Matched to the CONTENT CARD, not to its container.
  //
  // contents_container() spans the whole client area and applies the card's
  // margin to its own children, so taking its bounds directly put the panel
  // level with the window rather than with the page -- overhanging it at the
  // top, the bottom and the outer edge. That was the layout leaking out past
  // the card beside it.
  //
  // A flush, full-height version of this was tried on 2026-09-10 and reverted:
  // the panel is a CARD, the same as the sidebar and the agent panel, and it
  // has to agree with the page's edges rather than the window's.
  //
  // The leading edge is deliberately NOT inset: the content card's own
  // trailing margin is already the channel between the two, and insetting both
  // would double it.
  constexpr int kMargin = ContentsContainerView::kZephyrusContentMargin;
  const gfx::Rect content_bounds = contents_container()->bounds();

  // Read the card's ACTUAL rectangle rather than recomputing it.
  //
  // Every previous version of this replicated ContentsContainerView's margin
  // rule -- a flat 4px, then the titlebar-attachment rule -- and every one of
  // them was a guess about a value that view already knows. It applies
  // GetZephyrusContentMargin() to its own local bounds, so asking it directly
  // is both exact and immune to that rule changing later.
  gfx::Rect card = content_bounds;
  if (multi_contents_view_) {
    if (ContentsContainerView* active =
            multi_contents_view_->GetActiveContentsContainerView()) {
      gfx::Rect local = active->GetLocalBounds();
      local.Inset(active->GetZephyrusContentMargin());
      gfx::RectF in_browser_view(local);
      views::View::ConvertRectToTarget(active, this, &in_browser_view);
      const gfx::Rect visible = gfx::ToEnclosingRect(in_browser_view);
      if (!visible.IsEmpty()) {
        card = visible;
      }
    }
  }

  // Top and height come straight from the card, so the two agree by
  // construction. The right edge keeps its own margin off the window.
  const int panel_x = card.right() + kMargin;
  const int panel_right =
      content_bounds.right() +
      zephyrus::ZephyrusCustomizePanel::kDefaultWidth - kMargin;

  // One dp further left than the card's edge, which the panel paints back in as
  // its own inset: maximized, the page's 1px edge showed through the hairline
  // between the container's ground and the panel (a 1px column of the page, 5px
  // from the card). The panel's ground layer now overlaps that column.
  constexpr int kEdgeOverlap = 1;
  zephyrus_customize_panel_->SetBounds(
      panel_x - kEdgeOverlap + zephyrus_customize_panel_->SlideOffset(),
      card.y(), std::max(0, panel_right - panel_x) + kEdgeOverlap,
      card.height());
}

void BrowserView::UpdateZephyrusAgentPanelBounds() {
  if (!zephyrus_agent_panel_ || !contents_container()) {
    return;
  }
  if (!zephyrus_agent_panel_->is_open()) {
    return;
  }
  // The layout has already taken this width off the right of the contents, so
  // the page's right edge IS the panel's left edge. Deriving it from the
  // container rather than from the client area keeps the two in step at every
  // scale factor, which is what the sidebar had to be corrected to do.
  const gfx::Rect content_bounds = contents_container()->bounds();
  // One dp further left, painted back in as the panel's own inset (see
  // UpdateZephyrusCustomizePanelBounds): covers the hairline between the
  // container's ground and the panel that a maximized window showed the page
  // through.
  constexpr int kEdgeOverlap = 1;
  zephyrus_agent_panel_->SetBounds(
      content_bounds.right() + kZephyrusSidebarGap - kEdgeOverlap,
      content_bounds.y() + kZephyrusSidebarGap,
      std::max(0, zephyrus_agent_panel_->GetReservedWidth() -
                      2 * kZephyrusSidebarGap) +
          kEdgeOverlap,
      std::max(0, content_bounds.height() - 2 * kZephyrusSidebarGap));
}

void BrowserView::UpdateZephyrusSidebarBounds() {
  if (!zephyrus_sidebar_ || !contents_container()) {
    return;
  }
  constexpr int kHotZoneWidth = 5;
  const gfx::Rect content_bounds = contents_container()->bounds();
  // Anchor to the CLIENT AREA, not to the contents container. Once attached
  // the container has been pushed right by the column, and anchoring to it
  // would carry the sidebar along with the page it just made room for.
  //
  // Subtract exactly what the layout reserved THIS frame. The layout insets by
  // the animated width, so subtracting the full column here would drag the
  // panel's origin left as the column opens — and with the transform applying
  // its own offset on top, the panel would travel twice the distance and open a
  // gap against the page. This resolves to a constant client_left.
  const int client_left = content_bounds.x() - ZephyrusSidebarOpenWidth();

  // The sidebar always occupies its revealed position; the slide in/out is done
  // via a layer transform on the view itself.
  //
  // A floating CARD: the page card's margin off the window edge, top and
  // bottom, so the two cards sit in one frame of window ground.
  const int margin = ZephyrusSidebarMargin();
  zephyrus_sidebar_->SetBounds(
      client_left + margin, content_bounds.y() + margin,
      zephyrus_sidebar_->GetSidebarWidth(),
      std::max(0, content_bounds.height() - 2 * margin));
  UpdateZephyrusClipCorners(
      this, zephyrus_sidebar_, GetZephyrusThemeColor(),
      zephyrus_sidebar_->background() && GetColorProvider()
          ? zephyrus_sidebar_->background()->color().ResolveToSkColor(
                GetColorProvider())
          : GetZephyrusThemeColor());
  if (zephyrus_sidebar_hotzone_) {
    zephyrus_sidebar_hotzone_->SetBounds(client_left, content_bounds.y(),
                                         kHotZoneWidth, content_bounds.height());
  }

  if (zephyrus_sidebar_resize_handle_) {
    // Straddle the seam. The panel's right edge and the contents container's
    // left edge are flush (kZephyrusSidebarGap is 0), but the web content card
    // is inset another kZephyrusContentMargin inside that container, so the
    // line the user actually sees and aims at is the channel just OUTSIDE the
    // panel. A grab area sitting only inside the panel is invisible to them --
    // that was the original bug.
    //
    // kSeamGrabOutside mirrors kZephyrusContentMargin (4) in
    // contents_container_view.cc, plus a pixel of slack. It is duplicated
    // rather than shared because that constant is file-local there; if the
    // content margin changes, widen this to match.
    // Inward is bounded by the panel's own padding: the sidebar's BoxLayout
    // insets its children by 10, so the rightmost 10px is empty padding and a
    // grab area up to that stays clear of every row's close and mute button.
    // 9 leaves a pixel of margin against that limit.
    //
    // Outward is bounded by the page: past the 4px content-card margin lies
    // real web content, and a grab strip over it would swallow clicks on links
    // near the left edge. 6 covers the margin plus the card's own border, and
    // no more.
    // One pixel short of the panel's padding, which differs by layout:
    // 8 for the floating card (concentric with its 24dp corner), 10 for the
    // classic column.
    const int kSeamGrabInside = IsZephyrusFloatingSidebar() ? 7 : 9;
    constexpr int kSeamGrabOutside = 6;
    const int panel_right =
        client_left + margin + zephyrus_sidebar_->GetSidebarWidth();
    zephyrus_sidebar_resize_handle_->SetBounds(
        panel_right - kSeamGrabInside, content_bounds.y(),
        kSeamGrabInside + kSeamGrabOutside, content_bounds.height());
    // Only grabbable once the panel is all the way out. During the slide the
    // seam is still moving, and a resize cursor over a panel that is animating
    // invites a drag against a target that is not where it will end up.
    zephyrus_sidebar_resize_handle_->SetVisible(
        zephyrus_sidebar_attached_ && ZephyrusSidebarRevealAmount() >= 1.0);
  }
}

bool BrowserView::IsZephyrusHorizontalLayout() const {
  return zephyrus_tab_strip_ &&
         zephyrus::GetUiLayout(browser_->GetProfile()->GetPrefs()) ==
             zephyrus::UiLayout::kHorizontalTabs;
}

bool BrowserView::IsZephyrusOneStripLayout() const {
  return zephyrus_tab_strip_ &&
         zephyrus::GetUiLayout(browser_->GetProfile()->GetPrefs()) ==
             zephyrus::UiLayout::kOneStrip;
}

namespace {

// Whether the window is in the CLIPPING layout, where a hover reveal (of the
// sidebar, or of a hidden title bar) covers the page instead of resizing it.
bool IsClippingLayout(const PrefService* prefs) {
  return zephyrus::GetUiLayout(prefs) == zephyrus::UiLayout::kClippingSidebar;
}

// Gives the title bar what it needs to slide OVER the page while it is hidden
// in the clipping layout (a layer to be drawn above the page, and a place above
// it in the stack), and takes it back otherwise. Safe to call whenever the layout
// or the pin changes.
void SyncZephyrusTitlebarOverlay(BrowserView* view) {
  views::View* const top = view->top_container();
  if (!top) {
    return;
  }
  const bool overlay = !view->IsZephyrusTitlebarPinned() &&
                       IsClippingLayout(view->browser()->GetProfile()->GetPrefs());
  if (overlay) {
    if (!top->layer()) {
      top->SetPaintToLayer();
      top->layer()->SetFillsBoundsOpaquely(false);
    }
    view->ReorderChildView(top, view->children().size() - 1);
  } else if (top->layer()) {
    top->DestroyLayer();
  }
}

}  // namespace

bool BrowserView::IsZephyrusFloatingSidebar() const {
  // The floating card is gone (the clipping layout replaced it). Kept, false,
  // until the header can be cleaned up without rebuilding everything.
  return false;
}

int BrowserView::ZephyrusSidebarMargin() const {
  return 0;
}

int BrowserView::ZephyrusTabStripHeight() const {
  if (!zephyrus_tab_strip_ || !zephyrus_tab_strip_->GetVisible()) {
    return 0;
  }
  // In the title bar itself: no band of its own above the page.
  if (IsZephyrusOneStripLayout()) {
    return 0;
  }
  // Under the title bar the bar's own bottom padding is the gap above the
  // tabs; adding the strip's as well made it twice the gap below them.
  //
  // In the clipping layout this is decided by whether the title bar is DOCKED,
  // not by whether it is on screen at the moment: a hover reveal overlays the
  // page and must not change the strip's height, or the page would move with it.
  const bool title_bar_above =
      IsClippingLayout(browser_->GetProfile()->GetPrefs())
          ? zephyrus_titlebar_pinned_
          : IsZephyrusTitlebarShowing();
  return ZephyrusTabStrip::kBandHeight +
         (title_bar_above ? 0 : ZephyrusTabStrip::kTopInsetAlone);
}

void BrowserView::OnZephyrusUiLayoutChanged() {
  const bool horizontal = IsZephyrusHorizontalLayout();
  const bool one_strip = IsZephyrusOneStripLayout();
  // Either way the tabs are in a strip, not in the sidebar.
  const bool strip_layout = horizontal || one_strip;
  // One strip keeps compact mode: unpinned, the whole strip (tabs included)
  // hides with the title bar and comes back on a top-edge hover, the same as
  // the horizontal layout. Nothing is lent to the sidebar in either.
  // The strip ends in its own "+", right where new tabs appear; a second one
  // in the title bar would be the same control twice. Set before the sidebar
  // runs below, since its compact chrome only adopts a VISIBLE button.
  if (toolbar_ && toolbar_->zephyrus_new_tab_button()) {
    toolbar_->zephyrus_new_tab_button()->SetVisible(!strip_layout);
  }
  // The sidebar first: it hands the title bar's lent controls back, and they
  // must be home before the strip's layout pass runs.
  if (zephyrus_sidebar_) {
    zephyrus_sidebar_->OnUiLayoutChanged(
        zephyrus::GetUiLayout(browser_->GetProfile()->GetPrefs()));
  }
  if (zephyrus_sidebar_hotzone_) {
    zephyrus_sidebar_hotzone_->SetVisible(!strip_layout);
  }
  if (zephyrus_sidebar_resize_handle_ && strip_layout) {
    zephyrus_sidebar_resize_handle_->SetVisible(false);
  }
  if (zephyrus_tab_strip_) {
    // Where the strip lives: in the title bar's row (taking the omnibox's place
    // and hosting it) for one strip, under the title bar otherwise. Before the
    // toolbar has been initialised the move is refused and happens on the
    // second application of the layout, once it has (see Init).
    zephyrus_tab_strip_->SetOneStrip(one_strip);
    if (one_strip) {
      if (toolbar_) {
        toolbar_->EnterZephyrusOneStrip(zephyrus_tab_strip_);
      }
    } else if (toolbar_ && toolbar_->IsZephyrusOneStrip()) {
      toolbar_->ExitZephyrusOneStrip(this);
    }
    zephyrus_tab_strip_->SetVisible(strip_layout);
  }
  if (toolbar_) {
    toolbar_->UpdateZephyrusPinButton();
  }
  SyncZephyrusTitlebarOverlay(this);
  InvalidateLayout();
}

void BrowserView::UpdateZephyrusTabStripBounds() {
  // One strip: the toolbar lays the strip out, in its own row.
  if (!zephyrus_tab_strip_ || !zephyrus_tab_strip_->GetVisible() ||
      !contents_container() || zephyrus_tab_strip_->parent() != this) {
    return;
  }
  // The band the layout left above the page (GetZephyrusTabStripHeight), at
  // the page's own width -- the strip's tabs start at the page's edge.
  const gfx::Rect content = contents_container()->bounds();
  const int height = ZephyrusTabStripHeight();
  zephyrus_tab_strip_->SetTopInset(height - ZephyrusTabStrip::kBandHeight);
  zephyrus_tab_strip_->SetBounds(content.x(), content.y() - height,
                                 content.width(), height);
}

void BrowserView::RevealZephyrusTitlebarForEdit() {
  if (!zephyrus_titlebar_pinned_ && zephyrus_titlebar_anim_target_ < 1.0) {
    StartZephyrusTitlebarAnim(1.0);
  }
}

void BrowserView::OnZephyrusCompactOmniboxFocusChanged() {
  if (zephyrus_sidebar_) {
    zephyrus_sidebar_->OnOmniboxFocusChanged();
  }
}

void BrowserView::OnZephyrusTargetURL(content::WebContents* source,
                                      const GURL& url) {
  if (zephyrus_glance_controller_) {
    zephyrus_glance_controller_->OnTargetUrl(source, url);
  }
}

void BrowserView::ToggleZephyrusTitlebarPinned() {
  zephyrus_titlebar_pinned_ = !zephyrus_titlebar_pinned_;
  // The title bar hides and reveals exactly as it always did -- the reveal
  // poll and the slide are unchanged. What is new is that while it is hidden
  // its controls are LENT to the sidebar, so they stay reachable without
  // hovering the top edge for them.
  if (zephyrus_titlebar_pinned_) {
    // Snap fully shown and stop polling/animating.
    zephyrus_titlebar_reveal_timer_.Stop();
    zephyrus_titlebar_anim_timer_.Stop();
    zephyrus_titlebar_anim_t_ = 1.0;
    zephyrus_titlebar_anim_target_ = 1.0;
    SyncZephyrusTitlebarOverlay(this);
    InvalidateLayout();
  } else {
    // In the clipping layout it can now slide over the page, which needs a layer
    // to be drawn above it and a place above it in the stack.
    SyncZephyrusTitlebarOverlay(this);
    // Poll the cursor so the title bar can reveal on a top-edge hover (move
    // events don't reliably reach views sitting over web contents), and slide
    // the title bar out now.
    zephyrus_titlebar_reveal_timer_.Start(
        FROM_HERE, base::Milliseconds(100), this,
        &BrowserView::OnZephyrusTitlebarRevealPoll);
    StartZephyrusTitlebarAnim(0.0);
  }
  // The sidebar borrows the controls, or hands them back.
  if (zephyrus_sidebar_) {
    zephyrus_sidebar_->OnCompactModeChanged();
  }
  if (toolbar_) {
    toolbar_->UpdateZephyrusPinButton();
  }
}

void BrowserView::OnZephyrusTitlebarRevealPoll() {
  if (zephyrus_titlebar_pinned_ || !GetWidget()) {
    return;
  }
  // Nothing to reveal/hide when the window isn't on screen; skip the cursor
  // and display queries entirely.
  if (GetWidget()->IsMinimized() || !GetWidget()->IsVisible()) {
    return;
  }
  const gfx::Point cursor = display::Screen::Get()->GetCursorScreenPoint();
  // Measure from the window's *visible* top edge. A maximized window extends a
  // few pixels off-screen (negative y), so a band tied to window.y() would sit
  // above the screen and never be reachable; intersect with the work area.
  gfx::Rect visible = GetWidget()->GetWindowBoundsInScreen();
  const gfx::Rect work_area =
      display::Screen::Get()
          ->GetDisplayNearestWindow(GetWidget()->GetNativeWindow())
          .work_area();
  visible.Intersect(work_area);
  if (visible.IsEmpty()) {
    visible = GetWidget()->GetWindowBoundsInScreen();
  }
  const bool cursor_in_x =
      cursor.x() >= visible.x() && cursor.x() < visible.right();

  if (zephyrus_titlebar_anim_target_ < 1.0) {
    // Hidden/hiding: reveal when the pointer reaches the very top edge.
    constexpr int kTopZone = 6;
    if (GetWidget()->IsActive() && cursor_in_x && cursor.y() >= visible.y() &&
        cursor.y() < visible.y() + kTopZone) {
      StartZephyrusTitlebarAnim(1.0);
    }
    return;
  }

  // Shown/showing: keep it while the pointer is over the title bar or the
  // toolbar holds focus (e.g. typing in the omnibox); otherwise hide it.
  const int reveal_bottom = (toolbar_ && toolbar_->GetVisible())
                                ? toolbar_->GetBoundsInScreen().bottom()
                                : visible.y() + 40;
  const views::View* focused =
      GetFocusManager() ? GetFocusManager()->GetFocusedView() : nullptr;
  const bool toolbar_focused =
      toolbar_ && focused && toolbar_->Contains(focused);
  if (!toolbar_focused && (!cursor_in_x || cursor.y() > reveal_bottom)) {
    StartZephyrusTitlebarAnim(0.0);
  }
}

void BrowserView::StartZephyrusTitlebarAnim(double target) {
  zephyrus_titlebar_anim_target_ = target;
  if (zephyrus_titlebar_anim_t_ == target) {
    return;
  }
  if (!zephyrus_titlebar_anim_timer_.IsRunning()) {
    zephyrus_titlebar_anim_timer_.Start(
        FROM_HERE, base::Milliseconds(15), this,
        &BrowserView::OnZephyrusTitlebarAnimTick);
  }
}

void BrowserView::OnZephyrusTitlebarAnimTick() {
  // ~15ms tick over a ~165ms slide.
  constexpr double kStep = 15.0 / 165.0;
  if (zephyrus_titlebar_anim_t_ < zephyrus_titlebar_anim_target_) {
    zephyrus_titlebar_anim_t_ =
        std::min(zephyrus_titlebar_anim_target_, zephyrus_titlebar_anim_t_ + kStep);
  } else {
    zephyrus_titlebar_anim_t_ =
        std::max(zephyrus_titlebar_anim_target_, zephyrus_titlebar_anim_t_ - kStep);
  }
  if (zephyrus_titlebar_anim_t_ == zephyrus_titlebar_anim_target_) {
    zephyrus_titlebar_anim_timer_.Stop();
  }
  InvalidateLayout();
}

double BrowserView::ZephyrusTitlebarRevealRatio() const {
  return gfx::Tween::CalculateValue(gfx::Tween::EASE_IN_OUT,
                                    zephyrus_titlebar_anim_t_);
}

void BrowserView::ApplyZephyrusTitlebarReveal() {
  if (zephyrus_titlebar_pinned_ || !top_container_ || !contents_container()) {
    return;
  }
  const double ratio = ZephyrusTitlebarRevealRatio();

  if (IsClippingLayout(browser_->GetProfile()->GetPrefs())) {
    // CLIPPING layout: HIDDEN means hidden, and revealing it is an OVERLAY. The
    // page keeps the geometry it has with the title bar away -- full height, up
    // to the top of the client area -- whatever the title bar is doing, and the
    // title bar slides down over its top edge and back. The page is never
    // resized or reflowed by a hover. (Pinning the title bar, which docks it
    // above the page, is the one thing that changes the page's height, and it
    // does it once.) The layout pass itself already leaves the page that
    // geometry (ZephyrusTopContainerOverlaysContents); fixing it up here
    // instead resized the page twice per pass -- to the docked height, then
    // back -- and the page shook on every pass.
    const int full = top_container_->height();
    if (full <= 0) {
      return;
    }
    // The title bar itself: off the top edge by what the reveal has not yet
    // brought in. Fully revealed it sits in its docked place, over the page.
    const int shift = base::ClampRound((1.0 - ratio) * full);
    if (shift > 0) {
      gfx::Rect top_bounds = top_container_->bounds();
      top_bounds.set_y(top_bounds.y() - shift);
      top_container_->SetBoundsRect(top_bounds);
    }
    return;
  }

  // Classic and horizontal: the page follows the title bar, as it always did.
  if (ratio >= 1.0) {
    return;  // Fully shown: laid out normally.
  }
  const int shift =
      base::ClampRound((1.0 - ratio) * top_container_->height());
  if (shift <= 0) {
    return;
  }
  // Slide the title bar up off the top edge...
  gfx::Rect top_bounds = top_container_->bounds();
  top_bounds.set_y(top_bounds.y() - shift);
  top_container_->SetBoundsRect(top_bounds);
  // ...and pull the contents up to follow its bottom edge, growing to fill the
  // freed space so the page reflows smoothly rather than snapping.
  gfx::Rect contents_bounds = contents_container()->bounds();
  contents_bounds.set_y(contents_bounds.y() - shift);
  contents_bounds.set_height(contents_bounds.height() + shift);
  contents_container()->SetBoundsRect(contents_bounds);
}

void BrowserView::TouchModeChanged() {
#if BUILDFLAG(IS_CHROMEOS)
  if (ui::TouchUiController::Get()->touch_ui()) {
    ReparentTabStripAndWebAppViewsToTopContainer(
        TabStripAndWebAppViewsReparentedState::kTouchMode);
  } else {
    ReparentTabStripAndWebAppViewsToBrowserView(
        TabStripAndWebAppViewsReparentedState::kTouchMode);
  }
#endif  // BUILDFLAG(IS_CHROMEOS)
}

void BrowserView::MaybeShowReadingListInSidePanelIPH() {
  // TODO(dfried): This promo is potentially superfluous since the pref is never
  // set; remove.
  const PrefService* const pref_service = browser()->GetProfile()->GetPrefs();
  if (pref_service &&
      pref_service->GetBoolean(
          reading_list::prefs::kReadingListDesktopFirstUseExperienceShown)) {
    BrowserUserEducationInterface::From(browser())->MaybeShowFeaturePromo(
        feature_engagement::kIPHReadingListInSidePanelFeature);
  }
}

bool BrowserView::IsBookmarkBarVisible() const {
  if (!WindowFeatureController::From(browser_)->SupportsWindowFeature(
          WindowFeatureController::WindowFeature::kFeatureBookmarkBar)) {
    return false;
  }
  if (!bookmark_bar_view_) {
    return false;
  }
  if (!bookmark_bar_view_->parent()) {
    return false;
  }
  if (bookmark_bar_view_->GetPreferredSize().height() == 0) {
    return false;
  }
#if !BUILDFLAG(IS_CHROMEOS)
  auto* const immersive_mode_controller =
      ImmersiveModeController::From(browser());
  if (immersive_mode_controller->IsEnabled() &&
      !immersive_mode_controller->IsRevealed()) {
    return false;
  }
#endif  // !BUILDFLAG(IS_CHROMEOS)
  return true;
}

bool BrowserView::IsBookmarkBarAnimating() const {
  return bookmark_bar_view_.get() &&
         bookmark_bar_view_->size_animation().is_animating();
}

bool BrowserView::IsTabStripEditable() const {
  return tab_strip_view()->IsTabStripEditable();
}

void BrowserView::DisableTabStripEditingForTesting() {
  tab_strip_view()->DisableTabStripEditingForTesting();  // IN-TEST
}

bool BrowserView::IsToolbarVisible() const {
#if BUILDFLAG(IS_MAC)
  // Immersive full screen makes it possible to display the toolbar when
  // kShowFullscreenToolbar is not set.
  if (!WindowFeatureController::From(browser())
           ->UsesImmersiveFullscreenMode()) {
    if (IsFullscreen() &&
        !fullscreen_utils::IsAlwaysShowToolbarEnabled(browser())) {
      return false;
    }
  }
#endif

  // Zephyrus: the toolbar doubles as the title bar for normal windows; when it
  // is unpinned and not currently revealed by a top-edge hover, hide it so the
  // web page fills the whole window.
  if (zephyrus::IsTypeNormal(browser_) && !IsZephyrusTitlebarShowing()) {
    return false;
  }

  // It's possible to reach here before we've been notified of being added to a
  // widget, so |toolbar_| is still null.  Return false in this case so callers
  // don't assume they can access the toolbar yet.
  return (WindowFeatureController::From(browser_)->SupportsWindowFeature(
              WindowFeatureController::WindowFeature::kFeatureToolbar) ||
          WindowFeatureController::From(browser_)->SupportsWindowFeature(
              WindowFeatureController::WindowFeature::kFeatureLocationBar)) &&
         toolbar_;
}

bool BrowserView::IsToolbarShowing() const {
  return GetTabStripVisible();
}

bool BrowserView::IsLocationBarVisible() const {
  return WindowFeatureController::From(browser_)->SupportsWindowFeature(
             WindowFeatureController::WindowFeature::kFeatureLocationBar) &&
         GetLocationBar()->IsVisible();
}

void BrowserView::ShowUpdateChromeDialog() {
  UpdateRecommendedMessageBox::Show(GetNativeWindow());
}

void BrowserView::ShowIntentPickerBubble(
    std::vector<IntentPickerBubbleView::AppInfo> app_info,
    bool show_stay_in_chrome,
    bool show_remember_selection,
    apps::IntentPickerBubbleType bubble_type,
    const std::optional<url::Origin>& initiating_origin,
    IntentPickerResponse callback) {
  toolbar_->ShowIntentPickerBubble(std::move(app_info), show_stay_in_chrome,
                                   show_remember_selection, bubble_type,
                                   initiating_origin, std::move(callback));
}

void BrowserView::ShowBookmarkBubble(const GURL& url, bool already_bookmarked) {
  toolbar_->ShowBookmarkBubble(url, already_bookmarked);
}

#if BUILDFLAG(IS_CHROMEOS)
void BrowserView::ToggleMultitaskMenu() {
  auto* frame_view =
      views::AsViewClass<BrowserFrameViewChromeOS>(GetFrameView());
  if (!frame_view) {
    return;
  }
  auto* size_button = static_cast<chromeos::FrameSizeButton*>(
      frame_view->caption_button_container()->size_button());
  if (size_button && size_button->GetVisible()) {
    size_button->ToggleMultitaskMenu();
  }
}
#endif  // BUILDFLAG(IS_CHROMEOS)

ShowTranslateBubbleResult BrowserView::ShowTranslateBubble(
    content::WebContents* web_contents,
    translate::TranslateStep step,
    const std::string& source_language,
    const std::string& target_language,
    translate::TranslateErrors error_type,
    bool is_user_gesture) {
  views::View* contents_view = GetActiveContentsWebView();

  if (contents_view->HasFocus() && !GetLocationBar()->IsMouseHovered() &&
      web_contents->IsFocusedElementEditable()) {
    return ShowTranslateBubbleResult::kEditableFieldIsActive;
  }

  ChromeTranslateClient::FromWebContents(web_contents)
      ->GetTranslateManager()
      ->GetLanguageState()
      ->SetTranslateEnabled(true);

  if (IsMinimized()) {
    return ShowTranslateBubbleResult::kBrowserWindowMinimized;
  }

  std::optional<ui::ElementIdentifier> highlight_element =
      kTranslatePageActionElementId;

  views::BubbleAnchor anchor =
      toolbar_button_provider()->GetBubbleAnchor(kActionShowTranslate);
  if (bubble_anchor_util::IsHighlightable(anchor)) {
    // No need for a separate highlight.
    highlight_element = std::nullopt;
  }
  CHECK_DEREF(TranslateBubbleController::From(browser_.get()))
      .ShowTranslateBubble(web_contents, anchor, highlight_element, step,
                           source_language, target_language, error_type,
                           is_user_gesture ? TranslateBubbleView::USER_GESTURE
                                           : TranslateBubbleView::AUTOMATIC);

  return ShowTranslateBubbleResult::kSuccess;
}

DownloadBubbleUIController* BrowserView::GetDownloadBubbleUIController() {
#if !BUILDFLAG(IS_CHROMEOS)
  if (auto* download_controller =
          DownloadToolbarUIController::From(browser_.get())) {
    return download_controller->bubble_controller();
  }
#endif
  return nullptr;
}

void BrowserView::ConfirmBrowserCloseWithPendingDownloads(
    int download_count,
    UnloadController::DownloadCloseType dialog_type,
    base::OnceCallback<void(bool)> callback) {
  // The dialog eats mouse events which results in the close button
  // getting stuck in the hover state. Reset the window controls to
  // prevent this.
  browser_widget()->non_client_view()->ResetWindowControls();
  DownloadInProgressDialogView::Show(GetNativeWindow(), download_count,
                                     dialog_type, std::move(callback));
}

void BrowserView::UserChangedTheme(BrowserThemeChangeType theme_change_type) {
  browser_widget()->UserChangedTheme(theme_change_type);
  // Because the theme change may cause the browser frame to be regenerated,
  // which can mess with tutorials (which expect their bubble anchors to remain
  // visible), this event is sent after the theme change. It can be used to
  // advance a tutorial that expects a theme change.
  if (theme_change_type == BrowserThemeChangeType::kBrowserTheme) {
    views::ElementTrackerViews::GetInstance()->NotifyCustomEvent(
        kBrowserThemeChangedEventId, this);
  }
}

void BrowserView::ShowAppMenu() {
  auto* control = ToolbarButtonProvider::From(browser_)->GetAppMenuControl();
  if (!control) {
    return;
  }

  // Keep the top-of-window views revealed as long as the app menu is visible.
  std::unique_ptr<ImmersiveRevealedLock> revealed_lock =
      ImmersiveModeController::From(browser())->GetRevealedLock(
          ImmersiveModeController::ANIMATE_REVEAL_NO);

  control->ShowMenu();
}

content::KeyboardEventProcessingResult BrowserView::PreHandleKeyboardEvent(
    const NativeWebKeyboardEvent& event) {
  if ((event.GetType() != blink::WebInputEvent::Type::kRawKeyDown) &&
      (event.GetType() != blink::WebInputEvent::Type::kKeyUp)) {
    return content::KeyboardEventProcessingResult::NOT_HANDLED;
  }

  views::FocusManager* focus_manager = GetFocusManager();
  DCHECK(focus_manager);

  if (focus_manager->shortcut_handling_suspended()) {
    return content::KeyboardEventProcessingResult::NOT_HANDLED;
  }

  ui::Accelerator accelerator =
      ui::GetAcceleratorFromNativeWebKeyboardEvent(event);

  // What we have to do here is as follows:
  // - If the |browser_| is for an app, do nothing.
  // - On CrOS if |accelerator| is deprecated, we allow web contents to consume
  //   it if needed.
  // - If the |browser_| is not for an app, and the |accelerator| is not
  //   associated with the browser (e.g. an Ash shortcut), process it.
  // - If the |browser_| is not for an app, and the |accelerator| is associated
  //   with the browser, and it is a reserved one (e.g. Ctrl+w), process it.
  // - If the |browser_| is not for an app, and the |accelerator| is associated
  //   with the browser, and it is not a reserved one, do nothing.

  if (browser_->GetType() == BrowserWindowInterface::Type::TYPE_APP ||
      browser_->GetType() == BrowserWindowInterface::Type::TYPE_APP_POPUP) {
    // Let all keys fall through to a v1 app's web content, even accelerators.
    // We don't use NOT_HANDLED_IS_SHORTCUT here. If we do that, the app
    // might not be able to see a subsequent Char event. See
    // blink::WidgetBaseInputHandler::HandleInputEvent for details.
    return content::KeyboardEventProcessingResult::NOT_HANDLED;
  }

#if BUILDFLAG(IS_CHROMEOS)
  if (ash::AcceleratorController::Get()->IsDeprecated(accelerator)) {
    return (event.GetType() == blink::WebInputEvent::Type::kRawKeyDown)
               ? content::KeyboardEventProcessingResult::NOT_HANDLED_IS_SHORTCUT
               : content::KeyboardEventProcessingResult::NOT_HANDLED;
  }
#endif  // BUILDFLAG(IS_CHROMEOS)

  content::KeyboardEventProcessingResult result =
      browser_widget_->PreHandleKeyboardEvent(event);
  if (result != content::KeyboardEventProcessingResult::NOT_HANDLED) {
    return result;
  }

  int id;
  if (!FindCommandIdForAccelerator(accelerator, &id)) {
    // |accelerator| is not a browser command, it may be handled by ash (e.g.
    // F4-F10). Report if we handled it.
    if (focus_manager->ProcessAccelerator(accelerator)) {
      return content::KeyboardEventProcessingResult::HANDLED;
    }
    // Otherwise, it's not an accelerator.
    return content::KeyboardEventProcessingResult::NOT_HANDLED;
  }

  // If it's a known browser command, we decide whether to consume it now, i.e.
  // reserved by browser.
  chrome::BrowserCommandController* controller =
      chrome::BrowserCommandController::From(browser_);
  // Executing the command may cause |this| object to be destroyed.
  if (controller->IsReservedCommandOrKey(id, event)) {
    UpdateAcceleratorMetrics(accelerator, id);
    return focus_manager->ProcessAccelerator(accelerator)
               ? content::KeyboardEventProcessingResult::HANDLED
               : content::KeyboardEventProcessingResult::NOT_HANDLED;
  }

  // BrowserView does not register RELEASED accelerators. So if we can find the
  // command id from |accelerator_table_|, it must be a keydown event. This
  // DCHECK ensures we won't accidentally return NOT_HANDLED for a later added
  // RELEASED accelerator in BrowserView.
  DCHECK_EQ(event.GetType(), blink::WebInputEvent::Type::kRawKeyDown);
  // |accelerator| is a non-reserved browser shortcut (e.g. Ctrl+f).
  return content::KeyboardEventProcessingResult::NOT_HANDLED_IS_SHORTCUT;
}

void BrowserView::PreHandleDragUpdate(const content::DropData& drop_data,
                                      const gfx::PointF& point) {
  if (multi_contents_view_->IsDragAndDropEnabled()) {
    // Read the split state from the active tab because when BrowserView is in
    // full screen it may not be rendering a split, even though the active tab
    // is in a split.
    const bool is_in_split_view =
        browser_->GetTabStripModel()->GetActiveTab()->IsSplit();
    const gfx::Point point_in_multi_contents_view =
        views::View::ConvertPointToTarget(GetActiveContentsContainerView(),
                                          multi_contents_view_,
                                          gfx::ToRoundedPoint(point));
    multi_contents_view_->drop_target_controller().OnWebContentsDragUpdate(
        drop_data, point_in_multi_contents_view, is_in_split_view);
  }
}

void BrowserView::PreHandleDragExit() {
  if (multi_contents_view_->IsDragAndDropEnabled()) {
    multi_contents_view_->drop_target_controller().OnWebContentsDragExit();
  }
}

void BrowserView::HandleDragEnded() {
  if (multi_contents_view_->IsDragAndDropEnabled()) {
    multi_contents_view_->drop_target_controller().OnWebContentsDragEnded();
  }
}

bool BrowserView::HandleKeyboardEvent(const NativeWebKeyboardEvent& event) {
  if (browser_widget_->HandleKeyboardEvent(event)) {
    return true;
  }

  return unhandled_keyboard_event_handler_.HandleKeyboardEvent(
      event, GetFocusManager());
}

#if BUILDFLAG(IS_MAC)
namespace {
remote_cocoa::mojom::CutCopyPasteCommand CommandFromBrowserCommand(
    int command_id) {
  if (command_id == IDC_CUT) {
    return remote_cocoa::mojom::CutCopyPasteCommand::kCut;
  }
  if (command_id == IDC_COPY) {
    return remote_cocoa::mojom::CutCopyPasteCommand::kCopy;
  }
  CHECK_EQ(command_id, IDC_PASTE);
  return remote_cocoa::mojom::CutCopyPasteCommand::kPaste;
}

}  // namespace
#endif

void BrowserView::Cut() {
  base::RecordAction(UserMetricsAction("Cut"));
  CutCopyPaste(IDC_CUT);
}
void BrowserView::Copy() {
  base::RecordAction(UserMetricsAction("Copy"));
  CutCopyPaste(IDC_COPY);
}
void BrowserView::Paste() {
  base::RecordAction(UserMetricsAction("Paste"));
  CutCopyPaste(IDC_PASTE);
}

// TODO(devint): http://b/issue?id=1117225 Cut, Copy, and Paste are always
// enabled in the page menu regardless of whether the command will do
// anything. When someone selects the menu item, we just act as if they hit
// the keyboard shortcut for the command by sending the associated key press
// to windows. The real fix to this bug is to disable the commands when they
// won't do anything. We'll need something like an overall clipboard command
// manager to do that.
void BrowserView::CutCopyPaste(int command_id) {
#if BUILDFLAG(IS_MAC)
  auto command = CommandFromBrowserCommand(command_id);
  auto* application_host =
      GetWidget() ? remote_cocoa::ApplicationHost::GetForNativeView(
                        GetWidget()->GetNativeView())
                  : nullptr;
  if (application_host) {
    application_host->GetApplication()->ForwardCutCopyPaste(command);
  } else {
    remote_cocoa::ApplicationBridge::ForwardCutCopyPasteToNSApp(command);
  }
#else
  // If a WebContents is focused, call its member method.
  //
  // We could make WebContents register accelerators and then just use the
  // plumbing for accelerators below to dispatch these, but it's not clear
  // whether that would still allow keypresses of ctrl-X/C/V to be sent as
  // key events (and not accelerators) to the WebContents so it can give the web
  // page a chance to override them.
  WebContents* contents = browser_->GetTabStripModel()->GetActiveWebContents();
  if (contents) {
    void (WebContents::*method)();
    if (command_id == IDC_CUT) {
      method = &content::WebContents::Cut;
    } else if (command_id == IDC_COPY) {
      method = &content::WebContents::Copy;
    } else {
      method = &content::WebContents::Paste;
    }
    if (DoCutCopyPasteForWebContents(contents, method)) {
      return;
    }

    WebContents* devtools =
        DevToolsWindow::GetInTabWebContents(contents, nullptr);
    if (devtools && DoCutCopyPasteForWebContents(devtools, method)) {
      return;
    }
  }

  // If a native View (such as the Omnibox or FindBar) is focused, execute the
  // accelerator directly on it rather than processing through FocusManager
  // (which would re-enter BrowserView and ActionItems).
  views::View* focused_view = GetFocusManager()->GetFocusedView();
  if (focused_view) {
    ui::Accelerator accelerator;
    if (GetAccelerator(command_id, &accelerator) &&
        focused_view->CanHandleAccelerators() &&
        focused_view->AcceleratorPressed(accelerator)) {
      return;
    }
  }
#endif  // BUILDFLAG(IS_MAC)
}

std::unique_ptr<FindBar> BrowserView::CreateFindBar() {
  return std::make_unique<FindBarHost>(FindBarOwner::From(browser_.get()));
}

WebContentsModalDialogHost* BrowserView::GetWebContentsModalDialogHost() {
  return GetBrowserViewLayout()->GetWebContentsModalDialogHost();
}

WebContentsModalDialogHost* BrowserView::GetWebContentsModalDialogHostFor(
    content::WebContents* web_contents) {
  ContentsContainerView* const contents_container_view =
      multi_contents_view_->GetContentsContainerViewFor(web_contents);
  // `contents_container_view` can be null in cases where a modal dialog is
  // being created for a tab that was just created but isn't attached to the
  // view yet.
  if (contents_container_view) {
    return contents_container_view->web_contents_modal_dialog_host();
  } else {
    return GetActiveContentsContainerView()->web_contents_modal_dialog_host();
  }
}

BookmarkBarView* BrowserView::GetBookmarkBarView() const {
  return bookmark_bar_view_.get();
}

LocationBarView* BrowserView::GetLocationBarView() const {
  return toolbar_ ? toolbar_->location_bar_view() : nullptr;
}

///////////////////////////////////////////////////////////////////////////////
// BrowserView, TabStripModelObserver implementation:

void BrowserView::OnSplitTabChanged(const SplitTabChange& change) {
  switch (change.type) {
    case SplitTabChange::Type::kAdded: {
      const tabs::TabInterface* active_tab =
          browser_->GetTabStripModel()->GetActiveTab();
      if (active_tab->IsSplit()) {
        ShowSplitView(GetActiveContentsWebView()->HasFocus() ||
                      !GetFocusManager()->GetFocusedView());
      }
      break;
    }

    case SplitTabChange::Type::kVisualsChanged: {
      const tabs::TabInterface* active_tab =
          browser_->GetTabStripModel()->GetActiveTab();

      if (active_tab->GetSplit() == change.split_id) {
        multi_contents_view_->UpdateSplitVisualData(
            change.GetVisualsChange()->new_visual_data());
      }

      if (change.GetVisualsChange()->reason() ==
          SplitTabChange::SplitVisualChangeReason::kLayoutUpdated) {
        gfx::Range split_indices_range = browser_->GetTabStripModel()
                                             ->GetSplitData(change.split_id)
                                             ->GetIndexRange();
        for (size_t i = split_indices_range.start();
             i < split_indices_range.end(); ++i) {
          UpdateAccessibleNameForTabAt(i);
        }
      }
      break;
    }

    case SplitTabChange::Type::kContentsChanged: {
      const tabs::TabInterface* active_tab =
          browser_->GetTabStripModel()->GetActiveTab();

      if (active_tab->GetSplit() == change.split_id) {
        multi_contents_view_->SwapContentsInSplitView();
      }
      break;
    }

    case SplitTabChange::Type::kRemoved: {
      content::WebContents* active_web_contents =
          multi_contents_view_->GetActiveContentsView()->web_contents();

      if (std::any_of(change.GetRemovedChange()->tabs().begin(),
                      change.GetRemovedChange()->tabs().end(),
                      [active_web_contents](
                          const std::pair<tabs::TabInterface*, int>& pair) {
                        return pair.first->GetContents() == active_web_contents;
                      })) {
        HideSplitView();
      }
      break;
    }
  }

  // TabDialogManager handles updates based on web contents resizing.
  if (change.type != SplitTabChange::Type::kVisualsChanged) {
    UpdateTabModalDialogHost();
  }

  // Zephyrus: a split was made, unmade or had its pages swapped.
  if (change.type != SplitTabChange::Type::kVisualsChanged) {
  }
}

void BrowserView::OnTabChangedAt(tabs::TabInterface* tab,
                                 TabChangeType change_type) {
  content::WebContents* contents = tab->GetContents();

  if (change_type == TabChangeType::kBlockedOnly) {
    if (auto* container =
            multi_contents_view_->GetContentsContainerViewFor(contents)) {
      container->contents_view()->UpdateIsBlockedByModal();
    }
  }

  if (change_type != TabChangeType::kLoadingOnly || contents->IsLoading()) {
    return;
  }

  if (contents != GetActiveWebContents()) {
    return;
  }

  UpdateAccessibleURLForRootView(contents->GetURL());
}

void BrowserView::OnTabStripModelChanged(
    TabStripModel* tab_strip_model,
    const TabStripModelChange& change,
    const TabStripSelectionChange& selection) {
  // Zephyrus: a window with no tabs stays open on the empty state, so refresh
  // what the content area paints whenever the tab count crosses zero.
  UpdateZephyrusEmptyState();

  // When the active tab changes, elements in the omnibox can change, which
  // can change its preferred size. Re-lay-out the toolbar to reflect the
  // possible change.
  if (selection.active_tab_changed()) {
    toolbar_->InvalidateLayout();

    // Update the accessible URL when the selected tab changes. This ensures
    // that the accessibility document URL is updated for both keyboard and
    // mouse tab switching, not just when tabs finish loading.
    WebContents* active_contents = GetActiveWebContents();
    if (active_contents) {
      UpdateAccessibleURLForRootView(active_contents->GetURL());
    }
  }

  if (change.type() != TabStripModelChange::kInserted) {
    return;
  }

  for ([[maybe_unused]] const auto& contents : change.GetInsert()->contents) {
#if defined(USE_AURA)
    // WebContents inserted in tabs might not have been added to the root
    // window yet. Per http://crbug.com/41089037 add them now since drawing the
    // WebContents requires root window specific data - information about
    // the screen the WebContents is drawn on, for example.
    if (!contents.contents->GetNativeView()->GetRootWindow()) {
      aura::Window* window = contents.contents->GetNativeView();
      aura::Window* root_window = GetNativeWindow()->GetRootWindow();
      aura::client::ParentWindowWithContext(window, root_window,
                                            root_window->GetBoundsInScreen(),
                                            display::kInvalidDisplayId);
      DCHECK(contents.contents->GetNativeView()->GetRootWindow());
    }
#endif
    multi_contents_view_->ExecuteOnEachVisibleContentsView(
        base::BindRepeating([](ContentsWebView* contents_view) {
          contents_view->GetWebContentsCloseHandler()->TabInserted();
        }));
  }

  UpdateAccessibleNameForRootView();
}

void BrowserView::TabStripEmpty() {
  // Make sure all optional UI is removed before we are destroyed, otherwise
  // there will be consequences (since our view hierarchy will still have
  // references to freed views).
  UpdateUIForContents(nullptr);
}

void BrowserView::WillCloseAllTabs(TabStripModel* tab_strip_model) {
  multi_contents_view_->ExecuteOnEachVisibleContentsView(
      base::BindRepeating([](ContentsWebView* contents_view) {
        contents_view->GetWebContentsCloseHandler()->WillCloseAllTabs();
      }));
}

void BrowserView::CloseAllTabsStopped(TabStripModel* tab_strip_model,
                                      CloseAllStoppedReason reason) {
  if (reason != kCloseAllCanceled) {
    return;
  }
  multi_contents_view_->ExecuteOnEachVisibleContentsView(
      base::BindRepeating([](ContentsWebView* contents_view) {
        contents_view->GetWebContentsCloseHandler()->CloseAllTabsCanceled();
      }));
}

///////////////////////////////////////////////////////////////////////////////
// BrowserView, ui::AcceleratorProvider implementation:

bool BrowserView::GetAcceleratorForCommandId(
    int command_id,
    ui::Accelerator* accelerator) const {
  // Let's let the ToolbarView own the canonical implementation of this method.
  return toolbar_->GetAcceleratorForCommandId(command_id, accelerator);
}

///////////////////////////////////////////////////////////////////////////////
// BrowserView, views::WidgetDelegate implementation:

bool BrowserView::CanResize() const {
  return WidgetDelegate::CanResize() &&
         GetWebApiWindowResizable().value_or(true);
}

bool BrowserView::CanFullscreen() const {
  return WidgetDelegate::CanFullscreen() &&
         GetWebApiWindowResizable().value_or(true);
}

bool BrowserView::CanMaximize() const {
  return WidgetDelegate::CanMaximize() &&
         GetWebApiWindowResizable().value_or(true);
}

bool BrowserView::CanActivate() const {
  javascript_dialogs::AppModalDialogQueue* queue =
      javascript_dialogs::AppModalDialogQueue::GetInstance();
  if (!queue->active_dialog() || !queue->active_dialog()->view() ||
      !queue->active_dialog()->view()->IsShowing()) {
    return true;
  }

  // If another browser is app modal, flash and activate the modal browser. This
  // has to be done in a post task, otherwise if the user clicked on a window
  // that doesn't have the modal dialog the windows keep trying to get the focus
  // from each other on Windows. http://crbug.com/40256884.
  base::SingleThreadTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE, base::BindOnce(&BrowserView::ActivateAppModalDialog,
                                weak_ptr_factory_.GetWeakPtr()));
  return false;
}

std::u16string BrowserView::GetWindowTitle() const {
  std::u16string title =
      WindowMetadataController::From(browser_.get())
          ->GetWindowTitleForCurrentTab(true /* include_app_name */);
#if BUILDFLAG(IS_MAC)
  bool any_tab_playing_audio = false;
  bool any_tab_playing_muted_audio = false;
  GetAnyTabAudioStates(browser_.get(), &any_tab_playing_audio,
                       &any_tab_playing_muted_audio);
  if (any_tab_playing_audio) {
    title = l10n_util::GetStringFUTF16(IDS_WINDOW_AUDIO_PLAYING_MAC, title,
                                       u"\U0001F50A");
  } else if (any_tab_playing_muted_audio) {
    title = l10n_util::GetStringFUTF16(IDS_WINDOW_AUDIO_MUTING_MAC, title,
                                       u"\U0001F507");
  }
#endif
  return title;
}

std::u16string BrowserView::GetAccessibleWindowTitle() const {
  // If there is a focused and visible tab-modal dialog, report the dialog's
  // title instead of the page title.
  views::Widget* tab_modal =
      views::ViewAccessibilityUtils::GetFocusedChildWidgetForAccessibility(
          this);
  if (tab_modal) {
    return tab_modal->widget_delegate()->GetAccessibleWindowTitle();
  }

  return GetAccessibleWindowTitleForChannelAndProfile(chrome::GetChannel(),
                                                      browser_->GetProfile());
}

std::u16string BrowserView::GetAccessibleWindowTitleForChannelAndProfile(
    version_info::Channel channel,
    Profile* profile) const {
  // Start with the tab title, which includes properties of the tab
  // like playing audio or network error.
  int active_index = browser_->GetTabStripModel()->active_index();
  std::u16string title;
  if (active_index > -1) {
    title = tabs::GetAccessibleTabLabel(
        browser_->GetTabStripModel()->GetActiveTab(),
        /*is_for_tab=*/false);
  } else {
    title = WindowMetadataController::From(browser_.get())
                ->GetWindowTitleForCurrentTab(false /* include_app_name */);
  }

  // Add the name of the browser, unless this is an app window.
  if (browser()->GetType() == BrowserWindowInterface::Type::TYPE_NORMAL ||
      browser()->GetType() == BrowserWindowInterface::Type::TYPE_POPUP) {
    int message_id;
    switch (channel) {
      case version_info::Channel::CANARY:
        message_id = IDS_ACCESSIBLE_CANARY_BROWSER_WINDOW_TITLE_FORMAT;
        break;
      case version_info::Channel::DEV:
        message_id = IDS_ACCESSIBLE_DEV_BROWSER_WINDOW_TITLE_FORMAT;
        break;
      case version_info::Channel::BETA:
        message_id = IDS_ACCESSIBLE_BETA_BROWSER_WINDOW_TITLE_FORMAT;
        break;
      default:
        // Stable or unknown.
        message_id = IDS_ACCESSIBLE_BROWSER_WINDOW_TITLE_FORMAT;
        break;
    }
    title = l10n_util::GetStringFUTF16(message_id, title);
  }

  // Finally annotate with the user - add Incognito or guest if it's an
  // incognito or guest window, otherwise use the avatar name.
  ProfileManager* profile_manager = g_browser_process->profile_manager();
  if (profile->IsGuestSession()) {
    title = l10n_util::GetStringFUTF16(IDS_ACCESSIBLE_GUEST_WINDOW_TITLE_FORMAT,
                                       title);
  } else if (profile->IsIncognitoProfile()) {
    title = l10n_util::GetStringFUTF16(
        IDS_ACCESSIBLE_INCOGNITO_WINDOW_TITLE_FORMAT, title);
  } else if (profile->IsEnterpriseIsolatedModeProfile()) {
    title = l10n_util::GetStringFUTF16(
        IDS_ACCESSIBLE_ISOLATED_WINDOW_TITLE_FORMAT, title);
  } else if (!profile->IsOffTheRecord() &&
             profile_manager->GetNumberOfProfiles() > 1) {
    std::u16string profile_name =
        profiles::GetAvatarNameForProfile(profile->GetPath());
    if (!profile_name.empty()) {
      title = l10n_util::GetStringFUTF16(
          IDS_ACCESSIBLE_WINDOW_TITLE_WITH_PROFILE_FORMAT, title, profile_name);
    }
  }

  return title;
}

std::vector<views::NativeViewHost*>
BrowserView::GetNativeViewHostsForTopControlsSlide() {
  std::vector<views::NativeViewHost*> results;

  for (auto* contents_web_view : GetAllVisibleContentsWebViews()) {
    results.push_back(contents_web_view->holder());
  }

  return results;
}

void BrowserView::ReparentTopContainerForStartOfImmersive() {
  top_container()->SetPaintToLayer();
  top_container()->layer()->SetFillsBoundsOpaquely(false);

  ReparentTabStripAndWebAppViewsToTopContainer(
      TabStripAndWebAppViewsReparentedState::kImmersiveMode);

  CHECK(overlay_view_tracker_);

  // Note: while `BrowserViewLayout` is responsible for positioning controls in
  // the top container, these controls can still internally invalidate. When the
  // top container is not in the browser view, invalidations are not propagated
  // up to the browser view, and the layout is not triggered.
  //
  // Therefore, let the top container lay itself out when it is not parented to
  // the browser view.
  //
  // A more correct solution would be to let invalidations in the top container
  // transfer over to the browser. See https://crbug.com/520458975 for analysis.
  if (!Contains(overlay_view_tracker_.view())) {
    top_container()->SetProperty(views::kViewDoesNotLayOutChildren, false);
  }

  overlay_view_tracker_.view()->AddChildView(top_container());

  overlay_view_tracker_.view()->SetVisible(true);
}

void BrowserView::ReparentTopContainerForEndOfImmersive() {
  if (top_container()->parent() == this && tab_strip_view()->parent() == this) {
    return;
  }

  overlay_view_tracker_.view()->SetVisible(false);
  top_container()->DestroyLayer();

  // The top container must be placed in the same position before the
  // reparenting to maintain the correct Z-order to ensure it can receive mouse
  // events. See crbug.com/454852658.
  DCHECK(top_container_insertion_index_);
  AddChildViewAt(top_container_.get(), top_container_insertion_index_.value());

  ReparentTabStripAndWebAppViewsToBrowserView(
      TabStripAndWebAppViewsReparentedState::kImmersiveMode);

  EnsureFocusOrder();

  // See comment in `ReparentTopContainerForStartOfImmersive()`; this isn't
  // strictly necessary on all platforms but doesn't break anything either as
  // this is the default state.
  top_container()->SetProperty(views::kViewDoesNotLayOutChildren, true);
}

void BrowserView::ReparentTabStripAndWebAppViewsToTopContainer(
    TabStripAndWebAppViewsReparentedState mode) {
  const bool needs_reparenting = tab_strip_web_apps_reparented_state_.empty();
  tab_strip_web_apps_reparented_state_.Put(mode);

  if (!needs_reparenting) {
    return;
  }

#if BUILDFLAG(IS_MAC)
  if (!WindowFeatureController::From(browser())
           ->UsesImmersiveFullscreenTabbedMode()) {
    top_container()->AddChildViewAt(horizontal_tab_strip_region_view_.get(), 0);
  }
#endif  // BUILDFLAG(IS_MAC)

#if BUILDFLAG(IS_CHROMEOS)
  // Only reparent if the tab_strip_region_view_ is parented to browser_view.
  top_container()->AddChildViewAt(horizontal_tab_strip_region_view_.get(), 0);
#endif  // BUILDFLAG(IS_CHROMEOS)

  if (web_app_frame_toolbar_ &&
      web_app_frame_toolbar_->parent() != top_container()) {
    top_container()->AddChildView(web_app_frame_toolbar_);
  }
  if (web_app_window_title_ &&
      web_app_window_title_->parent() != top_container()) {
    top_container()->AddChildView(web_app_window_title_);
  }
}

void BrowserView::ReparentTabStripAndWebAppViewsToBrowserView(
    TabStripAndWebAppViewsReparentedState mode) {
  // If nothing has moved off browser_view as a parent, no need to do any work.
  if (tab_strip_web_apps_reparented_state_.empty()) {
    return;
  }

  // Remove this mode and only continue if reparented state is empty, meaning
  // all states requiring the reparenting have been exited.
  tab_strip_web_apps_reparented_state_.Remove(mode);
  if (!tab_strip_web_apps_reparented_state_.empty()) {
    return;
  }

  // The TabStrip must be placed in the same position before the reparenting
  // to maintain the correct Z-order to ensure it can receive mouse events.
  // See crbug.com/454852658.
  DCHECK(horizontal_tab_strip_region_insertion_index_);
  AddChildViewAt(horizontal_tab_strip_region_view_.get(),
                 horizontal_tab_strip_region_insertion_index_.value());

  // Reparent PWA views that were moved for immersive and ChromeOS tablet
  // mode.
  if (web_app_frame_toolbar_ && web_app_frame_toolbar_->parent() != this) {
    AddChildView(web_app_frame_toolbar_.get());
  }
  if (web_app_window_title_ && web_app_window_title_->parent() != this) {
    AddChildView(web_app_window_title_.get());
  }
}

void BrowserView::EnsureFocusOrder() {
  // We want the infobar to come before the content pane, but after the bookmark
  // bar (if present) or top container (i.e. toolbar, again if present).
  if (bookmark_bar_view_ && bookmark_bar_view_->parent() == this) {
    infobar_container_->InsertAfterInFocusList(bookmark_bar_view_.get());
  } else if (top_container_->parent() == this) {
    infobar_container_->InsertAfterInFocusList(top_container_);
  }

#if DCHECK_IS_ON()
  // Make sure we didn't create any cycles in the focus order.
  CheckFocusListForCycles(top_container_);
#endif
}

bool BrowserView::CanChangeWindowIcon() const {
  // The logic of this function needs to be same as GetWindowIcon().
  if (browser_->GetType() == BrowserWindowInterface::Type::TYPE_DEVTOOLS) {
    return false;
  }
  if (web_app::AppBrowserController::From(browser_)) {
    return true;
  }
#if BUILDFLAG(IS_CHROMEOS)
  // On ChromeOS, the tabbed browser always use a static image for the window
  // icon. See GetWindowIcon().
  if (browser_->GetType() == BrowserWindowInterface::Type::TYPE_NORMAL) {
    return false;
  }
#endif
  return true;
}

views::View* BrowserView::GetInitiallyFocusedView() {
  return nullptr;
}

bool BrowserView::ShouldShowWindowTitle() const {
  return WindowFeatureController::From(browser_)->SupportsWindowFeature(
      WindowFeatureController::WindowFeature::kFeatureTitleBar);
}

bool BrowserView::ShouldShowWindowIcon() const {
#if !BUILDFLAG(IS_CHROMEOS)
  if (GetIsWebAppType() && !GetSupportsTabStrip()) {
    return true;
  }
#endif
  return WidgetDelegate::ShouldShowWindowIcon();
}

ui::ImageModel BrowserView::GetWindowAppIcon() {
  web_app::AppBrowserController* app_controller =
      web_app::AppBrowserController::From(browser());
  return app_controller ? app_controller->GetWindowAppIcon() : GetWindowIcon();
}

ui::ImageModel BrowserView::GetWindowIcon() {
  // Use the default icon for devtools.
  if (browser_->GetType() == BrowserWindowInterface::Type::TYPE_DEVTOOLS) {
    return ui::ImageModel();
  }

  // Hosted apps always show their app icon.
  web_app::AppBrowserController* app_controller =
      web_app::AppBrowserController::From(browser());
  if (app_controller) {
    return app_controller->GetWindowIcon();
  }

#if BUILDFLAG(IS_CHROMEOS)
  ui::ResourceBundle& rb = ui::ResourceBundle::GetSharedInstance();
  if (browser_->GetType() == BrowserWindowInterface::Type::TYPE_NORMAL) {
    return ui::ImageModel::FromImage(rb.GetImageNamed(IDR_CHROME_APP_ICON_192));
  }
  auto* window = GetNativeWindow();
  int override_window_icon_resource_id =
      window ? window->GetProperty(ash::kOverrideWindowIconResourceIdKey) : -1;
  if (override_window_icon_resource_id >= 0) {
    return ui::ImageModel::FromImage(
        rb.GetImageNamed(override_window_icon_resource_id));
  }
#endif

  if (browser_->GetType() != BrowserWindowInterface::Type::TYPE_NORMAL) {
    return ui::ImageModel::FromImage(
        WindowMetadataController::From(browser_.get())->GetCurrentPageIcon());
  }

  return ui::ImageModel();
}

bool BrowserView::ExecuteWindowsCommand(int command_id) {
  // Translate WM_APPCOMMAND command ids into a command id that the browser
  // knows how to handle.
  int command_id_from_app_command = GetCommandIDForAppCommandID(command_id);
  if (command_id_from_app_command != -1) {
    command_id = command_id_from_app_command;
  }

  // Because Windows does not go through the SystemMenuModelDelegate's
  // ExecuteCommand, we intercept the execution here.
  if (command_id == IDC_TOGGLE_VERTICAL_TABS) {
    auto* controller = tabs::VerticalTabStripStateController::From(browser_);
    if (controller) {
      // State is flipped because controller has not been updated yet.
      const bool is_vertical = !controller->ShouldDisplayVerticalTabs();
      tabs::RecordVerticalTabStripModeChanged(
          is_vertical, tabs::VerticalTabStripEntryPoint::kSystemContextMenu);
    }
  }

  return chrome::ExecuteCommand(browser_.get(), command_id);
}

std::string BrowserView::GetWindowName() const {
  return chrome::GetWindowName(browser_.get());
}

bool BrowserView::ShouldSaveWindowPlacement() const {
  // If IsFullscreen() is true, we've just changed into fullscreen mode, and
  // we're catching the going-into-fullscreen sizing and positioning calls,
  // which we want to ignore.
  return !IsFullscreen() && browser_widget_->ShouldSaveWindowPlacement() &&
         chrome::ShouldSaveWindowPlacement(browser_.get());
}

void BrowserView::SaveWindowPlacement(const gfx::Rect& bounds,
                                      ui::mojom::WindowShowState show_state) {
  DCHECK(ShouldSaveWindowPlacement());

  WidgetDelegate::SaveWindowPlacement(bounds, show_state);
  gfx::Rect saved_bounds = bounds;
  if (chrome::SavedBoundsAreContentBounds(browser_.get())) {
    // Invert the transformation done in GetSavedWindowPlacement().
    gfx::Size client_size = GetFrameView()->GetBoundsForClientView().size();
    if (IsToolbarVisible()) {
      client_size.Enlarge(0, -toolbar_->GetPreferredSize().height());
    }
    saved_bounds.set_size(client_size);
  }
  chrome::SaveWindowPlacement(browser_.get(), saved_bounds, show_state);
}

bool BrowserView::GetSavedWindowPlacement(
    const views::Widget* widget,
    gfx::Rect* bounds,
    ui::mojom::WindowShowState* show_state) const {
  chrome::GetSavedWindowBoundsAndShowState(browser_.get(), bounds, show_state);
  // TODO(crbug.com/40092782): Generalize this code for app and non-app popups?
  if (chrome::SavedBoundsAreContentBounds(browser_.get()) &&
      browser_->GetType() == BrowserWindowInterface::Type::TYPE_POPUP) {
    // This is normal non-app popup window. The value passed in |bounds|
    // represents two pieces of information:
    // - the position of the window, in screen coordinates (outer position).
    // - the size of the content area (inner size).
    // We need to use these values to determine the appropriate size and
    // position of the resulting window.
    if (IsToolbarVisible()) {
      // If we're showing the toolbar, we need to adjust |*bounds| to include
      // its desired height, since the toolbar is considered part of the
      // window's client area as far as GetWindowBoundsForClientBounds is
      // concerned...
      bounds->set_height(bounds->height() +
                         toolbar_->GetPreferredSize().height());
    }

    gfx::Rect rect =
        browser_widget_->non_client_view()->GetWindowBoundsForClientBounds(
            *bounds);
    rect.set_origin(bounds->origin());

    // Set a default popup origin if the x/y coordinates are 0 and the original
    // values were not known to be explicitly specified via window.open() in JS.
    if (rect.origin().IsOrigin() &&
        BrowserInitState::From(&*browser_)
                ->create_params()
                .initial_origin_specified !=
            BrowserWindowCreateParams::ValueSpecified::kSpecified) {
      rect.set_origin(WindowSizer::GetDefaultPopupOrigin(rect.size()));
    }

    // Constrain the final bounds to the target screen's available area. Bounds
    // enforcement applied earlier does not know the specific frame dimensions,
    // but generally yields bounds on the appropriate screen.
    auto display = display::Screen::Get()->GetDisplayMatching(rect);
    rect.AdjustToFit(display.work_area());

    *bounds = rect;
    *show_state = ui::mojom::WindowShowState::kNormal;
  }

  // We return true because we can _always_ locate reasonable bounds using the
  // WindowSizer, and we don't want to trigger the Window's built-in "size to
  // default" handling because the browser window has no default preferred size.
  return true;
}

views::View* BrowserView::GetContentsView() {
  return multi_contents_view_->GetActiveContentsView();
}

views::ClientView* BrowserView::CreateClientView(views::Widget* widget) {
  return this;
}

views::View* BrowserView::CreateOverlayView() {
  auto* overlay_view =
      new TopContainerOverlayView(weak_ptr_factory_.GetWeakPtr());
  overlay_view_tracker_.SetView(overlay_view);
  overlay_view->SetVisible(false);
  overlay_view->SetEventTargeter(std::make_unique<views::ViewTargeter>(
      std::make_unique<OverlayViewTargeterDelegate>()));
  return overlay_view;
}

#if BUILDFLAG(IS_MAC)
views::View* BrowserView::CreateMacOverlayView() {
  DCHECK(
      WindowFeatureController::From(browser())->UsesImmersiveFullscreenMode());

  // Create the toolbar overlay widget.
  overlay_widget_ = OverlayWidgetMac::Create(this, GetWidget());

  // Create a new TopContainerOverlayView. The tab strip, omnibox, bookmarks
  // etc. will be contained within this view. Right clicking on the blank space
  // that is not taken up by the child views should show the context menu. Set
  // the BrowserWidget as the context menu controller to handle displaying the
  // top container context menu.
  std::unique_ptr<TopContainerOverlayView> overlay_view =
      std::make_unique<TopContainerOverlayView>(weak_ptr_factory_.GetWeakPtr());
  overlay_view->set_context_menu_controller(browser_widget());

  overlay_view->SetEventTargeter(std::make_unique<views::ViewTargeter>(
      std::make_unique<OverlayViewTargeterDelegate>()));
  overlay_view_tracker_.SetView(overlay_view.get());
  // crbug.com/457473745: Set the overlay view as the widget's contents view
  // to ensure it's sized to the widget. This prevents the overlay from having
  // empty bounds during layout, which might hide its children.
  overlay_widget_->SetContentsView(std::move(overlay_view));

  if (WindowFeatureController::From(browser())
          ->UsesImmersiveFullscreenTabbedMode()) {
    // Create the tab overlay widget as a child of overlay_widget_.
    tab_overlay_widget_ = OverlayWidgetMac::Create(this, overlay_widget_.get());
    auto tab_overlay_view = std::make_unique<TabContainerOverlayViewMac>(
        weak_ptr_factory_.GetWeakPtr());
    tab_overlay_view->set_context_menu_controller(browser_widget());
    tab_overlay_view->SetEventTargeter(std::make_unique<views::ViewTargeter>(
        std::make_unique<OverlayViewTargeterDelegate>()));
    tab_overlay_view_ = tab_overlay_view.get();
    tab_overlay_widget_->SetContentsView(std::move(tab_overlay_view));
  }

  return overlay_view_tracker_.view();
}
#endif  // IS_MAC

void BrowserView::OnWidgetDestroying(views::Widget* widget) {
  DCHECK(widget_observation_.IsObservingSource(widget));
  widget_observation_.Reset();

  // Permanently suppress layout during teardown to avoid running layout on
  // destroying child views or widgets.
  suppress_layout_for_teardown_ = true;

  // Destroy any remaining WebContents early on. Doing so may result in
  // calling back to one of the Views/LayoutManagers or supporting classes of
  // BrowserView. By destroying here we ensure all said classes are valid.
  // Note: The BrowserViewTest tests rely on the contents being destroyed in the
  // order that they were present in the tab strip.
  while (browser()->GetTabStripModel()->count()) {
    browser()->GetTabStripModel()->DetachAndDeleteWebContentsAt(0);
  }

  // Also destroy WebUI toolbar WebContents early so that its renderer process
  // halts script execution and does not try to query browser IPC services
  // (such as Windows DirectWrite font proxy) after teardown begins.
  if (toolbar_) {
    toolbar_->DestroyWebUIToolbarWebContents();
  }
}

void BrowserView::OnWidgetActivationChanged(views::Widget* widget,
                                            bool active) {
  // Zephyrus: the cursor polls that reveal the title bar and the sidebar only
  // matter while this window is the one being used -- both already refused to
  // reveal an inactive window, but kept waking the CPU 10 and 20 times a
  // second to find that out, for every open window, forever. Stopped while
  // inactive; resumed on activation.
  if (!zephyrus_titlebar_pinned_) {
    if (active) {
      if (!zephyrus_titlebar_reveal_timer_.IsRunning()) {
        zephyrus_titlebar_reveal_timer_.Start(
            FROM_HERE, base::Milliseconds(100), this,
            &BrowserView::OnZephyrusTitlebarRevealPoll);
      }
    } else {
      zephyrus_titlebar_reveal_timer_.Stop();
    }
  }
  if (zephyrus_sidebar_) {
    zephyrus_sidebar_->OnWindowActivationChanged(active);
  }
  // The active window's workspace owns the live theme; see
  // ZephyrusWorkspaceStore::MirrorAppearance.
  if (active && zephyrus_workspace_manager_) {
    zephyrus_workspace_manager_->OnWindowActivated();
  }

  // Rule 2 audit, off unless --zephyrus-audit-shape is set. Activation is the
  // hook because by then the window has laid out at least once, so every child
  // has real bounds to measure a padding from -- during construction they are
  // all empty and every comparison would be meaningless.
  if (active) {
    zephyrus::m3::AuditConcentricity(*this);
  }
  // The first-run screens decide once, at the first activation, because only now
  // does the window have its browser and profile.
  if (active && zephyrus_onboarding_ && !zephyrus_onboarding_checked_) {
    zephyrus_onboarding_checked_ = true;
    zephyrus_onboarding_->ShowIfDue();
    InvalidateLayout();
  }
  // Warm the settings popup's GPU pipelines a few seconds in, so its first open
  // is not the one that pays for compiling them. Once per process, and only for
  // normal windows (zephyrus_onboarding_ exists only for those).
  if (active && zephyrus_onboarding_) {
    ZephyrusSettingsPopup::SchedulePrewarm(weak_ptr_factory_.GetWeakPtr());
  }
  // Dev only: --zephyrus-test-compact starts the window in compact mode with
  // the sidebar pinned out, so the panel's chrome can be inspected without
  // hovering for it. Any value also focuses the address bar after 2s,
  // =omnibox-type types into it too, and =menu opens the three-dots menu.
  if (zephyrus::DevSwitchesEnabled() && active &&
      !zephyrus_test_compact_applied_ && zephyrus_sidebar_ &&
      base::CommandLine::ForCurrentProcess()->HasSwitch(
          "zephyrus-test-compact")) {
    zephyrus_test_compact_applied_ = true;
    if (zephyrus_titlebar_pinned_) {
      ToggleZephyrusTitlebarPinned();
    }
    if (!zephyrus_sidebar_->is_pinned()) {
      zephyrus_sidebar_->TogglePinned();
    }
    if (base::CommandLine::ForCurrentProcess()->GetSwitchValueASCII(
            "zephyrus-test-compact") != "") {
      base::SequencedTaskRunner::GetCurrentDefault()->PostDelayedTask(
          FROM_HERE,
          base::BindOnce(
              [](base::WeakPtr<BrowserView> view) {
                if (view && view->toolbar_ &&
                    view->toolbar_->location_bar_view()) {
                  // A window launched from a background process is often
                  // not active, and focus in an inactive widget is only
                  // stored, never given.
                  view->GetWidget()->Activate();
                  view->toolbar_->location_bar_view()->FocusLocation(
                      /*is_user_initiated=*/true,
                      /*clear_focus_if_failed=*/false);
                  // =flip switches the UI layout, to exercise a live switch.
                  if (base::CommandLine::ForCurrentProcess()
                          ->GetSwitchValueASCII("zephyrus-test-compact") ==
                      "flip") {
                    PrefService* prefs = view->browser()->GetProfile()->GetPrefs();
                    zephyrus::SetUiLayout(
                        prefs, zephyrus::GetUiLayout(prefs) ==
                                       zephyrus::UiLayout::kHorizontalTabs
                                   ? zephyrus::UiLayout::kClassicSidebar
                                   : zephyrus::UiLayout::kHorizontalTabs);
                    return;
                  }
                  // =engine opens the search-engine picker, to inspect it.
                  if (base::CommandLine::ForCurrentProcess()
                          ->GetSwitchValueASCII("zephyrus-test-compact") ==
                      "engine") {
                    if (views::View* pill = view->toolbar_->location_bar_view()
                                                ->zephyrus_engine_pill()) {
                      ZephyrusSearchEnginePicker::Show(
                          view->browser()->GetProfile(), pill, base::DoNothing());
                    }
                    return;
                  }
                  // =agent-panel opens the agent panel and nothing else, to
                  // inspect it as a person first sees it.
                  if (base::CommandLine::ForCurrentProcess()
                          ->GetSwitchValueASCII("zephyrus-test-compact") ==
                      "agent-panel") {
                    if (auto* panel = view->zephyrus_agent_panel()) {
                      panel->Open();
                    }
                    return;
                  }
                  // =voice-setup opens the "Hey Zep and voices" dialog.
                  if (base::CommandLine::ForCurrentProcess()
                          ->GetSwitchValueASCII("zephyrus-test-compact") ==
                      "voice-setup") {
                    if (auto* panel = view->zephyrus_agent_panel()) {
                      panel->Open();
                      base::SequencedTaskRunner::GetCurrentDefault()
                          ->PostDelayedTask(
                              FROM_HERE,
                              base::BindOnce(
                                  [](base::WeakPtr<BrowserView> later) {
                                    if (later && later->zephyrus_agent_panel()) {
                                      zephyrus::ShowVoiceSetup(
                                          later.get(),
                                          later->zephyrus_agent_panel()
                                              ->voice_button());
                                    }
                                  },
                                  view),
                              base::Milliseconds(800));
                    }
                    return;
                  }
                  // =panel just opens the agent panel.
                  if (base::CommandLine::ForCurrentProcess()
                          ->GetSwitchValueASCII("zephyrus-test-compact") ==
                      "panel") {
                    if (auto* panel = view->zephyrus_agent_panel()) {
                      panel->Open();
                    }
                    return;
                  }
                  // =mascot-drag picks the mascot up, swings it round and puts
                  // it down (see StartDragDemoForTesting).
                  if (base::CommandLine::ForCurrentProcess()
                          ->GetSwitchValueASCII("zephyrus-test-compact") ==
                      "mascot-drag") {
                    if (auto* panel = view->zephyrus_agent_panel()) {
                      panel->Open();
                    }
                    if (auto* overlay = view->zephyrus_agent_mascot()) {
                      overlay->SetPresent(true);
                      overlay->StartDragDemoForTesting();
                    }
                    return;
                  }
                  // =mascot-click plays an agent click (see
                  // StartClickDemoForTesting).
                  if (base::CommandLine::ForCurrentProcess()
                          ->GetSwitchValueASCII("zephyrus-test-compact") ==
                      "mascot-click") {
                    if (auto* overlay = view->zephyrus_agent_mascot()) {
                      overlay->SetPresent(true);
                      overlay->StartClickDemoForTesting();
                    }
                    return;
                  }
                  // =voice-light turns the microphone light on, to check it
                  // shows with the mascot switched off.
                  if (base::CommandLine::ForCurrentProcess()
                          ->GetSwitchValueASCII("zephyrus-test-compact") ==
                      "voice-light") {
                    if (auto* overlay = view->zephyrus_agent_mascot()) {
                      overlay->SetListening(true);
                    }
                    return;
                  }
                  // =voice-hands-free feeds a spoken command from
                  // --zephyrus-test-voice-dir through the real hands-free path.
                  if (base::CommandLine::ForCurrentProcess()
                          ->GetSwitchValueASCII("zephyrus-test-compact") ==
                      "voice-hands-free") {
                    if (auto* panel = view->zephyrus_agent_panel()) {
                      if (auto* hands_free = panel->hands_free()) {
                        hands_free->RunTestScenario(
                            base::CommandLine::ForCurrentProcess()
                                ->GetSwitchValueASCII(
                                    "zephyrus-test-voice-dir"));
                      }
                    }
                    return;
                  }
                  // --zephyrus-test-agent-task=<text> runs an agent task, to
                  // exercise the whole path from the panel down.
                  if (base::CommandLine::ForCurrentProcess()->HasSwitch(
                          "zephyrus-test-agent-task")) {
                    if (auto* panel = view->zephyrus_agent_panel()) {
                      panel->Open();
                      panel->StartTaskForTesting(
                          base::CommandLine::ForCurrentProcess()
                              ->GetSwitchValueASCII("zephyrus-test-agent-task"));
                    }
                    return;
                  }
                  // =agent-settings opens the agent panel and its model
                  // settings, to inspect them.
                  if (base::CommandLine::ForCurrentProcess()
                          ->GetSwitchValueASCII("zephyrus-test-compact") ==
                      "agent-settings") {
                    if (auto* panel = view->zephyrus_agent_panel()) {
                      panel->Open();
                      base::SequencedTaskRunner::GetCurrentDefault()
                          ->PostDelayedTask(
                              FROM_HERE,
                              base::BindOnce(
                                  [](base::WeakPtr<BrowserView> later) {
                                    if (later && later->zephyrus_agent_panel()) {
                                      zephyrus::ShowAgentSettings(
                                          later.get(),
                                          later->zephyrus_agent_panel()
                                              ->settings_button());
                                    }
                                  },
                                  view),
                              base::Milliseconds(800));
                    }
                    return;
                  }
                  // More surfaces, opened by name for the website's replica
                  // to be checked against: =settings, =customize, =search,
                  // =switcher, =setup (new workspace), =privacy, and =titlebar
                  // (title bar pinned again, sidebar still pinned).
                  {
                    const std::string what =
                        base::CommandLine::ForCurrentProcess()
                            ->GetSwitchValueASCII("zephyrus-test-compact");
                    if (what == "arc") {
                      zephyrus::StartArcImport(
                          zephyrus::AsBrowser(view->browser()));
                      return;
                    }
                    if (what == "settings") {
                      ZephyrusSettingsPopup::MaybeShow(
                          zephyrus::AsBrowser(view->browser()),
                          ZephyrusSettingsPopup::Section::kSettings);
                      return;
                    }
                    if (what == "customize" && view->zephyrus_customize_panel()) {
                      view->zephyrus_customize_panel()->Open();
                      return;
                    }
                    if (what == "search") {
                      ZephyrusSearchOverlay::Show(zephyrus::AsBrowser(view->browser()));
                      return;
                    }
                    if (what == "switcher") {
                      ZephyrusTabSwitcher::CycleOrShow(zephyrus::AsBrowser(view->browser()), true);
                      return;
                    }
                    if (what == "setup") {
                      zephyrus::ShowWorkspaceSetup(
                          view.get(), view->toolbar_->location_bar_view(), 0);
                      return;
                    }
                    if (what == "privacy") {
                      zephyrus_privacy::ShowPrivacyPopup(zephyrus::AsBrowser(view->browser()),
                                       view->toolbar_->location_bar_view());
                      return;
                    }
                    // =demo-tabs: a pinned tab, a two-tab set and two more
                    // workspaces, to see how the sidebar draws them.
                    if (what == "demo-tabs" || what == "demo-tabs-titlebar") {
                      TabStripModel* model = view->browser()->GetTabStripModel();
                      if (model->count() >= 4) {
                        model->SetTabPinned(0, true);
                        model->AddToNewGroup({2, 3});
                      }
                      if (auto* ws = view->zephyrus_workspace_manager()) {
                        ZephyrusWorkspaceOptions work;
                        work.name = u"Work";
                        work.glyph = u"briefcase";
                        work.seed = SkColorSetRGB(0x3b, 0x6f, 0xd8);
                        work.dark = false;
                        ws->AddWorkspace(work);
                        ZephyrusWorkspaceOptions study;
                        study.name = u"Study";
                        study.glyph = u"book";
                        study.seed = SkColorSetRGB(0x0f, 0x8f, 0x86);
                        study.dark = false;
                        ws->AddWorkspace(study);
                        ws->SwitchToWorkspaceByIndex(0);
                      }
                      if (what == "demo-tabs-titlebar") {
                        view->ToggleZephyrusTitlebarPinned();
                      }
                      return;
                    }
                    if (what == "titlebar") {
                      view->ToggleZephyrusTitlebarPinned();
                      return;
                    }
                    // =pins: every tab but the last pinned, sidebar docked,
                    // to see the favourites grid.
                    if (what == "pins") {
                      TabStripModel* model =
                          view->browser()->GetTabStripModel();
                      for (int i = 0; i + 1 < model->count(); ++i) {
                        model->SetTabPinned(i, true);
                      }
                      view->ToggleZephyrusTitlebarPinned();
                      return;
                    }
                  }
                  // =menu opens the three-dots menu instead, to inspect it.
                  if (base::CommandLine::ForCurrentProcess()
                          ->GetSwitchValueASCII("zephyrus-test-compact") ==
                      "menu") {
                    chrome::ExecuteCommand(view->browser(), IDC_SHOW_APP_MENU);
                    return;
                  }
                  // =omnibox-type also types, to bring up the suggestions.
                  if (base::CommandLine::ForCurrentProcess()
                          ->GetSwitchValueASCII("zephyrus-test-compact") ==
                      "omnibox-type") {
                    view->toolbar_->location_bar_view()
                        ->omnibox_view()
                        ->SetUserText(u"example", /*update_popup=*/true);
                  }
                }
              },
              weak_ptr_factory_.GetWeakPtr()),
          base::Seconds(2));
    }
  }
  if (browser_->GetWindow()) {
    if (active) {
      if (restore_focus_on_activation_.has_value() &&
          restore_focus_on_activation_.value()) {
        restore_focus_on_activation_ = false;

        // Set initial focus change on the first activation if there is no
        // modal dialog.
        if (!WidgetHasChildModalDialog(GetWidget())) {
          RestoreFocus();
        }
      }
    }
  }

  ExtensionKeybindingRegistryViews::From(browser_)->OnHostActivationChanged(
      active);
}

void BrowserView::OnWidgetBoundsChanged(views::Widget* widget,
                                        const gfx::Rect& new_bounds) {
  TryNotifyWindowBoundsChanged(new_bounds);
}

void BrowserView::OnWindowBeginUserBoundsChange() {
  if (interactive_resize_in_progress_) {
    return;
  }
  WebContents* web_contents = GetActiveWebContents();
  if (!web_contents) {
    return;
  }
  interactive_resize_in_progress_ = true;
}

void BrowserView::OnWindowEndUserBoundsChange() {
  interactive_resize_in_progress_ = false;
  TryNotifyWindowBoundsChanged(GetWidget()->GetWindowBoundsInScreen());
}

void BrowserView::OnWidgetMove() {
  if (!initialized_) {
    // Creating the widget can trigger a move. Ignore it until we've initialized
    // things.
    return;
  }

  // There may be no status bubbles if this is invoked during construction.
  std::vector<StatusBubble*> status_bubbles = GetStatusBubbles();
  for (StatusBubble* status_bubble : status_bubbles) {
    static_cast<StatusBubbleViews*>(status_bubble)->Reposition();
  }

  BookmarkBubbleView::Hide();

  // Close the omnibox popup, if any.
  if (auto* popup_closer = omnibox::OmniboxPopupCloser::From(browser())) {
    popup_closer->CloseWithReason(
        omnibox::PopupCloseReason::kBrowserWidgetMoved);
  }
}

views::Widget* BrowserView::GetWidget() {
  return View::GetWidget();
}

const views::Widget* BrowserView::GetWidget() const {
  return View::GetWidget();
}

void BrowserView::CreateTabSearchBubble() {
  if (auto* tab_search_host = GetTabSearchBubbleHost()) {
    tab_search_host->ShowTabSearchBubble(true);
  }
}

void BrowserView::CloseTabSearchBubble() {
  if (auto* tab_search_host = GetTabSearchBubbleHost()) {
    tab_search_host->CloseTabSearchBubble();
  }
}

void BrowserView::DeleteBrowserWindow() {
  CHECK(browser_widget_);

  // Window placement is expected to be saved when the window closes.
  // Determination for whether placement should be saved depends on the
  // BrowserWidget object. `SaveWindowPlacementIfNeeded()` must be called here
  // before the frame is destroyed to mitigate UAF risk.
  browser_widget_->SaveWindowPlacementIfNeeded();

  browser_widget_.reset();
  // BrowserWidget owns BrowserView in its views::View hierarchy and `this` will
  // not be valid after this returns.
}

void BrowserView::SetForceShowBookmarkBarFlag(
    BookmarkBarController::ForceShowFlag flag) {
  BookmarkBarController::From(browser_.get())
      ->SetForceShowBookmarkBarFlag(flag);
}

void BrowserView::ClearForceShowBookmarkBarFlag(
    BookmarkBarController::ForceShowFlag flag) {
  BookmarkBarController::From(browser_.get())
      ->ClearForceShowBookmarkBarFlag(flag);
}

BookmarkBar::State BrowserView::bookmark_bar_state() const {
  return BookmarkBarController::From(browser_.get())->bookmark_bar_state();
}

void BrowserView::UpdateTabSearchBubbleHost() {
  if (!GetIsNormalType()) {
    return;
  }

  auto* vertical_tab_strip_state_controller =
      tabs::VerticalTabStripStateController::From(browser_);
  if (vertical_tab_strip_state_controller &&
      vertical_tab_strip_state_controller->ShouldDisplayVerticalTabs()) {
    auto* combo_button =
        vertical_tab_strip_region_view_->GetTopContainer()->GetComboButton();
    tab_search_bubble_host_ = std::make_unique<TabSearchBubbleHost>(
        combo_button->end_button(), browser_.get());
    combo_button->SetTabSearchBubbleHost(tab_search_bubble_host_.get());
  } else {
    auto* combo_button =
        BrowserElementsViews::From(browser_.get())
            ->GetViewAs<TabStripComboButton>(kTabStripComboButtonElementId);
    tab_search_bubble_host_ = std::make_unique<TabSearchBubbleHost>(
        combo_button->end_button(), browser_.get());
    combo_button->SetTabSearchBubbleHost(tab_search_bubble_host_.get());
  }
}

void BrowserView::ShowSplitView(bool focus_active_view) {
  const int active_index = browser_->GetTabStripModel()->active_index();

  std::optional<split_tabs::SplitTabId> split_tab_id =
      browser_->GetTabStripModel()->GetTabAtIndex(active_index)->GetSplit();

  CHECK(split_tab_id.has_value());
  split_tabs::SplitTabData* split_data =
      browser_->GetTabStripModel()->GetSplitData(split_tab_id.value());

  std::vector<tabs::TabInterface*> split_tabs = split_data->ListTabs();

  for (size_t i = 0; tabs::TabInterface* tab : split_tabs) {
    multi_contents_view_->SetWebContentsAtIndex(tab->GetContents(), i++);
  }
  const int first_split_tab_index =
      browser_->GetTabStripModel()->GetIndexOfTab(split_tabs[0]);
  const int relative_active_position = active_index - first_split_tab_index;
  multi_contents_view_->SetActiveIndex(relative_active_position);

  multi_contents_view_->UpdateSplitVisualData(*split_data->visual_data());

  // Set focus to the active contents avoid reentrency when setting the web
  // contents within MultiContentsView. See crbug.com/458189541 and
  // crbug.com/447369458
  if (focus_active_view) {
    if (!GetWidget()->IsActive()) {
      GetFocusManager()->SetStoredFocusView(
          multi_contents_view_->GetActiveContentsView());
      restore_focus_on_activation_ = true;
    } else {
      multi_contents_view_->GetActiveContentsView()->RequestFocus();
    }
  }
}

void BrowserView::HideSplitView() {
  multi_contents_view_->CloseSplitView();
}

void BrowserView::UpdateActiveTabInSplitView() {
  CHECK(multi_contents_view_->IsInSplitView());
  const int active_index = browser_->GetTabStripModel()->active_index();

  std::optional<split_tabs::SplitTabId> split_tab_id =
      browser_->GetTabStripModel()->GetTabAtIndex(active_index)->GetSplit();

  CHECK(split_tab_id.has_value());

  tabs::TabInterface* first_tab = browser_->GetTabStripModel()
                                      ->GetSplitData(split_tab_id.value())
                                      ->ListTabs()[0];
  const int first_split_tab_index =
      browser_->GetTabStripModel()->GetIndexOfTab(first_tab);
  const int relative_active_position = active_index - first_split_tab_index;
  multi_contents_view_->SetActiveIndex(relative_active_position);

  // When active tab changes inside a split, it's generally due to focus change.
  // However, there are cases where inactive tab can be activated without a
  // focus change e.g. using tab shortcuts and in these cases update focus.
  if (GetWidget()->IsActive() &&
      multi_contents_view_->GetInactiveContentsView()->HasFocus()) {
    multi_contents_view_->GetActiveContentsView()->RequestFocus();
  }
}

bool BrowserView::IsTabChangeInSplitView(content::WebContents* old_contents,
                                         content::WebContents* new_contents) {
  return multi_contents_view_->IsInSplitView() &&
         multi_contents_view_->GetActiveContentsView()->web_contents() ==
             old_contents &&
         multi_contents_view_->GetInactiveContentsView()->web_contents() ==
             new_contents;
}

void BrowserView::UpdateTabModalDialogHost() {
  multi_contents_view_->ExecuteOnEachVisibleContentsView(
      base::BindRepeating([](ContentsWebView* contents_view) {
        SafeInvoke(contents_view->web_contents())
            .Then(Overload<content::WebContents*>(
                &tabs::TabInterface::GetFromContents))
            .Then(Overload<>(&tabs::TabInterface::GetTabFeatures))
            .Then(&tabs::TabFeatures::tab_dialog_manager)
            .Then(&tabs::TabDialogManager::UpdateModalDialogHost);
      }));
}

void BrowserView::MaybeUpdateStoredFocusForWebContents(
    content::WebContents* web_contents) {
  ChromeWebContentsViewFocusHelper* focus_helper =
      ChromeWebContentsViewFocusHelper::FromWebContents(web_contents);
  if (!focus_helper) {
    return;
  }

  views::View* stored_focus = focus_helper->GetStoredFocus();
  if (!stored_focus) {
    return;
  }

  ContentsContainerView* container = GetActiveContentsContainerView();

  const MultiContentsView::FocusableViewMap* view_map =
      multi_contents_view_->GetFocusableViewsMapFor(container);

  // In the case that the last focused view of the WebContents is a
  // focusable in the content container view, but not corresponding to the right
  // webcontents itself, we must reset the stored focus to prevent incorrect tab
  // activation behavior when the split view is swapped in during a tab switch.
  auto it = view_map->find(stored_focus->GetClassName());
  if (it != view_map->end()) {
    views::View* current_instance = it->second;
    if (stored_focus != current_instance) {
      focus_helper->SetStoredFocusView(current_instance);
    }
  }
}

std::vector<ContentsWebView*> BrowserView::GetAllVisibleContentsWebViews() {
  std::vector<ContentsWebView*> contents_views;
  contents_views.push_back(multi_contents_view_->GetActiveContentsView());
  ContentsWebView* inactive_contents_view =
      multi_contents_view_->GetInactiveContentsView();
  if (multi_contents_view_->IsInSplitView()) {
    contents_views.push_back(inactive_contents_view);
  }
  return contents_views;
}

void BrowserView::RevealTopContainerIfNeeded() {
  auto* const immersive_mode_controller =
      ImmersiveModeController::From(browser());
  if (!immersive_mode_controller->IsEnabled()) {
    return;
  }

  // With vertical tab strip, the tab strip isn't in the immersive bar so it
  // only needs to be shown if the toolbar or location bar had focus.
  if (auto* vertical_tab_strip_state_controller =
          tabs::VerticalTabStripStateController::From(browser());
      vertical_tab_strip_state_controller &&
      vertical_tab_strip_state_controller->ShouldDisplayVerticalTabs()) {
    return;
  }

  std::unique_ptr<ImmersiveRevealedLock> revealer =
      immersive_mode_controller->GetRevealedLock(
          ImmersiveModeController::ANIMATE_REVEAL_YES);
  constexpr auto kDefaultDelay = base::Seconds(1);
  constexpr auto kZeroDelay = base::Seconds(0);
  base::SingleThreadTaskRunner::GetCurrentDefault()->PostDelayedTask(
      FROM_HERE, base::DoNothingWithBoundArgs(std::move(revealer)),
      g_disable_revealer_delay_for_testing ? kZeroDelay : kDefaultDelay);
}

void BrowserView::GetAccessiblePanes(std::vector<views::View*>* panes) {
  // This should be in the order of pane traversal of the panes using F6
  // (Windows) or Ctrl+Back/Forward (Chrome OS).  If one of these is
  // invisible or has no focusable children, it will be automatically
  // skipped.
  // If activity indicators or a permission request chip is visible, it must be
  // in the first position in the pane traversal order to be easily accessible
  // for keyboard users.
  if (base::FeatureList::IsEnabled(
          content_settings::features::kLeftHandSideActivityIndicators)) {
    if (toolbar_ && toolbar_->location_bar_view() &&
        toolbar_->location_bar_view()->permission_dashboard_view() &&
        toolbar_->location_bar_view()
            ->permission_dashboard_view()
            ->GetVisible()) {
      panes->push_back(
          toolbar_->location_bar_view()->permission_dashboard_view());
    }
  } else if (toolbar_ && toolbar_->location_bar() &&
             toolbar_->location_bar()->GetChipController() &&
             toolbar_->location_bar()
                 ->GetChipController()
                 ->IsPermissionPromptChipVisible()) {
    // TODO(crbug.com/495419742): For WebUI, chip_view() will return nullptr
    // and individual chips won't be added here. Instead, the WebUI container
    // itself will act as the pane, and DOM focus management will handle
    // traversing the internal chips.
    if (GetLocationBarView() && GetLocationBarView()->chip_view()) {
      panes->push_back(GetLocationBarView()->chip_view());
    }
  }

  panes->push_back(
      ToolbarButtonProvider::From(browser_)->GetAsAccessiblePaneView());
  if (horizontal_tab_strip_region_view_) {
    panes->push_back(horizontal_tab_strip_region_view_);
  }
  if (vertical_tab_strip_region_view_) {
    panes->push_back(vertical_tab_strip_region_view_);
  }
  if (toolbar_ && toolbar_->custom_tab_bar()) {
    panes->push_back(toolbar_->custom_tab_bar());
  }
  if (bookmark_bar_view_.get()) {
    panes->push_back(bookmark_bar_view_.get());
  }
  if (infobar_container_) {
    panes->push_back(infobar_container_);
  }
  if (side_panel_) {
    panes->push_back(side_panel_);
  }
  for (views::View* pane : multi_contents_view_->GetAccessiblePanes()) {
    panes->push_back(pane);
  }
}

bool BrowserView::ShouldDescendIntoChildForEventHandling(
    gfx::NativeView child,
    const gfx::Point& location) {
  // Window for PWAs with window-controls-overlay display override should claim
  // mouse events that fall within the draggable region.
  web_app::AppBrowserController* controller =
      web_app::AppBrowserController::From(browser());
  if (AreDraggableRegionsEnabled() && controller &&
      controller->draggable_region().has_value()) {
    gfx::Point point_in_browser_view_coords(location);
    views::View::ConvertPointToTarget(GetWidget()->GetRootView(), this,
                                      &point_in_browser_view_coords);

    // Draggable regions are defined relative to the web contents.
    gfx::Point point_in_contents_web_view_coords(location);
    views::View::ConvertPointToTarget(GetWidget()->GetRootView(),
                                      GetActiveContentsWebView(),
                                      &point_in_contents_web_view_coords);

    // Draggable regions should be ignored for clicks into any browser view's
    // owned widgets, for example alerts, permission prompts or find bar.
    return !controller->draggable_region()->contains(
               point_in_contents_web_view_coords.x(),
               point_in_contents_web_view_coords.y()) ||
           WidgetOwnedByAnchorContainsPoint(point_in_browser_view_coords);
  }

  return true;
}

bool BrowserView::RotatePaneFocusFromView(views::View* focused_view,
                                          bool forward,
                                          bool enable_wrapping) {
  // If an inactive bubble is showing this intentionally focuses that dialog to
  // provide an easy access method to these dialogs without requiring additional
  // keyboard shortcuts or commands. To get back out to pane cycling the dialog
  // needs to be accepted or dismissed.
  if (BrowserFocusController::From(browser())
          ->ActivateFirstInactiveBubbleForAccessibility()) {
    // We only want to signal that we have performed a rotation once for an
    // accessibility bubble. This is important for ChromeOS because the result
    // of this operation is used to determine whether or not we should rotate
    // focus out of the browser.
    // |enable_wrapping| is overloaded with the start of a rotation. Therefore,
    // we can use it to ensure that we only return that we have rotated once to
    // the caller.
    // TODO(crbug.com/40274273): the overloaded |enable_wrapping| is not
    // intuitive and confusing. Refactor this so that start of rotation is more
    // clear and not mangled up with wrapping.
    return enable_wrapping;
  }

  return views::WidgetDelegate::RotatePaneFocusFromView(focused_view, forward,
                                                        enable_wrapping);
}

///////////////////////////////////////////////////////////////////////////////
// BrowserView, views::ClientView overrides:

views::CloseRequestResult BrowserView::OnWindowCloseRequested() {
  // You cannot close a frame for which there is an active originating drag
  // session.
  if (tab_strip_view() && !tab_strip_view()->IsTabStripCloseable()) {
    return views::CloseRequestResult::kCannotClose;
  }

  // Give beforeunload handlers, the user, or policy the chance to cancel the
  // close before we hide the window below.
  if (!UnloadController::From(browser_)->HandleBeforeClose()) {
    return views::CloseRequestResult::kCannotClose;
  }

  views::CloseRequestResult result = views::CloseRequestResult::kCanClose;
  if (!browser_->GetTabStripModel()->empty()) {
    // Tab strip isn't empty.  Hide the frame (so it appears to have closed
    // immediately) and close all the tabs, allowing the renderers to shut
    // down. When the tab strip is empty we'll be called back again.
    browser_widget_->Hide();
    result = views::CloseRequestResult::kCannotClose;
  }

  // Layout must be suppressed during teardown permanently once window closing
  // has started to prevent any subsequent layout passes while tabs and child
  // views are torn down.
  suppress_layout_for_teardown_ = true;

  UnloadController::From(browser_)->OnWindowClosing();
  return result;
}

int BrowserView::NonClientHitTest(const gfx::Point& point) {
#if BUILDFLAG(IS_MAC)
  // The top container while in immersive fullscreen on macOS lives in another
  // Widget (OverlayWidgetMac). This means that BrowserView does not need to
  // consult BrowserViewLayout::NonClientHitTest() to calculate the hit test.
  //
  // Note that this can occasionally be hit during teardown, so check if the
  // controller still exists.
  if (auto* controller = ImmersiveModeController::From(browser());
      controller && controller->IsEnabled()) {
    // Handle hits on the overlay widget when it is hovering overtop of the
    // content view.
    gfx::Point screen_point(point);
    View::ConvertPointToScreen(this, &screen_point);
    if (tab_overlay_widget() && tab_overlay_widget()->IsVisible() &&
        tab_overlay_widget()->GetWindowBoundsInScreen().Contains(
            screen_point)) {
      return HTCAPTION;
    } else if (overlay_widget() && overlay_widget()->IsVisible() &&
               overlay_widget()->GetWindowBoundsInScreen().Contains(
                   screen_point)) {
      return HTCLIENT;
    }

    // The vertical tabstrip is not part of the overlay in immersive mode and
    // must be tested separately.
    if (vertical_tab_strip_region_view_ &&
        vertical_tab_strip_region_view_->GetVisible()) {
      gfx::Point test_point(point);
      if (ConvertedHitTest(parent(), vertical_tab_strip_region_view_,
                           &test_point)) {
        if (vertical_tab_strip_region_view_->IsPositionInWindowCaption(
                test_point)) {
          return HTCAPTION;
        }
        return HTCLIENT;
      }
    }

    return views::ClientView::NonClientHitTest(point);
  }
#endif  // BUILDFLAG(IS_MAC)

  // Since the TabStrip only renders in some parts of the top of the window,
  // the un-obscured area is considered to be part of the non-client caption
  // area of the window. So we need to treat hit-tests in these regions as
  // hit-tests of the titlebar.
  gfx::Point point_in_browser_view_coords(point);
  views::View::ConvertPointToTarget(parent(), this,
                                    &point_in_browser_view_coords);

  // Check if the point is in the web_app_frame_toolbar_. Because this toolbar
  // can entirely be within the window controls overlay area, this check needs
  // to be done before the window controls overlay area check below.
  if (web_app_frame_toolbar_) {
    int web_app_component =
        views::GetHitTestComponent(web_app_frame_toolbar_, point);
    if (web_app_component != HTNOWHERE) {
      return web_app_component;
    }
  }

  // Let the frame handle any events that fall within the bounds of the window
  // controls overlay.
  if (IsWindowControlsOverlayEnabled() && GetActiveWebContents()) {
    // The window controls overlays are to the left and/or right of the
    // |titlebar_area_rect|.
    gfx::Rect titlebar_area_rect =
        GetActiveWebContents()->GetWindowsControlsOverlayRect();

    // The top area rect is the same height as the |titlebar_area_rect| but
    // fills the full width of the browser view.
    gfx::Rect top_area_rect(0, titlebar_area_rect.y(), width(),
                            titlebar_area_rect.height());

    // If the point is within the top_area_rect but not the titlebar_area_rect,
    // then it must be in the window controls overlay.
    if (top_area_rect.Contains(point_in_browser_view_coords) &&
        !titlebar_area_rect.Contains(point_in_browser_view_coords)) {
      return HTNOWHERE;
    }
  }

  // See if the mouse pointer is within the bounds of the
  // OrganizerPanelView.
  if (organizer_tray_ && organizer_tray_->GetVisible()) {
    gfx::Point test_point(point);
    if (ConvertedHitTest(parent(), organizer_tray_, &test_point)) {
      if (organizer_tray_->IsPositionInWindowCaption(test_point)) {
        return HTCAPTION;
      }
      return HTCLIENT;
    }
  }

  if (vertical_tab_strip_region_view_ &&
      vertical_tab_strip_region_view_->GetVisible()) {
    // See if the mouse pointer is within the bounds of the
    // VerticalTabStripRegionView.
    gfx::Point test_point(point);
    if (ConvertedHitTest(parent(), vertical_tab_strip_region_view_,
                         &test_point)) {
      if (vertical_tab_strip_region_view_->IsPositionInWindowCaption(
              test_point)) {
        // We return HTNOWHERE so that the caller will hit-test the window
        // controls before finally falling back to HTCAPTION.
        return HTNOWHERE;
      }
      return HTCLIENT;
    } else {
      gfx::Point test_point2(point);
      if (ConvertedHitTest(parent(), top_container_, &test_point2) &&
          top_container_->IsPositionInWindowCaption(test_point2)) {
        // We return HTNOWHERE so that the caller will hit-test the window
        // controls before finally falling back to HTCAPTION.
        return HTNOWHERE;
      }
    }
  } else if (GetTabStripVisible()) {
    // Determine if the Horizontal TabStrip exists and is capable of being
    // clicked on. We might be a popup window without a TabStrip. Use
    // `GetTabStripVisible` as the tabstrip might have been hidden in immersive
    // mode.

    // See if the mouse pointer is within the bounds of the
    // HorizontalTabStripRegionView.
    gfx::Point test_point(point);
    if (ConvertedHitTest(parent(), horizontal_tab_strip_region_view_,
                         &test_point)) {
      if (horizontal_tab_strip_region_view_->IsPositionInWindowCaption(
              test_point)) {
        return HTCAPTION;
      }
      return HTCLIENT;
    }

    // The top few pixels of the TabStrip are a drop-shadow - as we're pretty
    // starved of draggable area, let's give it to window dragging (this also
    // makes sense visually).
    // TODO(tluk): Investigate the impact removing this has on draggable area
    // given the tab strip no longer uses shadows.
    views::Widget* widget = GetWidget();
    if (!(widget->IsMaximized() || widget->IsFullscreen()) &&
        (point_in_browser_view_coords.y() <
         (horizontal_tab_strip_region_view_->y() + kTabShadowSize))) {
      // We return HTNOWHERE as this is a signal to our containing
      // NonClientView that it should figure out what the correct hit-test
      // code is given the mouse position...
      return HTNOWHERE;
    }
  }

  // For apps with window-controls-overlay or unframed display mode, see if
  // we're in an app defined draggable region so we can return `HTCAPTION`.
  web_app::AppBrowserController* controller =
      web_app::AppBrowserController::From(browser());

  if (AreDraggableRegionsEnabled() && controller &&
      controller->draggable_region().has_value()) {
    // Draggable regions are defined relative to the web contents.
    gfx::Point point_in_contents_web_view_coords(point_in_browser_view_coords);
    views::View::ConvertPointToTarget(this, GetContentsView(),
                                      &point_in_contents_web_view_coords);

    if (controller->draggable_region()->contains(
            point_in_contents_web_view_coords.x(),
            point_in_contents_web_view_coords.y())) {
      // Draggable regions should be ignored for clicks into any browser view's
      // owned widgets, for example alerts, permission prompts or find bar.
      return WidgetOwnedByAnchorContainsPoint(point_in_browser_view_coords)
                 ? HTCLIENT
                 : HTCAPTION;
    }
  }

  // Zephyrus: the toolbar doubles as the title bar for normal windows. Empty
  // toolbar areas (not over an interactive control) are draggable caption.
  if (zephyrus::IsTypeNormal(browser_) && !GetTabStripVisible() && toolbar_ &&
      toolbar_->GetVisible()) {
    gfx::Point toolbar_point(point);
    views::View::ConvertPointToTarget(parent(), toolbar_, &toolbar_point);
    if (toolbar_->HitTestPoint(toolbar_point)) {
      views::View* handler = toolbar_->GetEventHandlerForPoint(toolbar_point);
      // The one-strip tab strip lives in this row; what is left of it between
      // its chips is title bar too.
      const bool empty_strip =
          zephyrus_tab_strip_ && handler == zephyrus_tab_strip_ &&
          zephyrus_tab_strip_->parent() == toolbar_;
      return (handler == toolbar_ || empty_strip) ? HTCAPTION : HTCLIENT;
    }
  }

  // If the point's y coordinate is below the top of the topmost view and
  // otherwise within the bounds of this view, the point is considered to be
  // within the client area.
  gfx::Rect bounds_from_toolbar_top = bounds();
  bounds_from_toolbar_top.Inset(gfx::Insets::TLBR(GetClientAreaTop(), 0, 0, 0));
  if (bounds_from_toolbar_top.Contains(point)) {
    return HTCLIENT;
  }

  // If the point's y coordinate is above the top of the toolbar, but not
  // over the tabstrip (per previous checking in this function), then we
  // consider it in the window caption (e.g. the area to the right of the
  // tabstrip underneath the window controls). However, note that we DO NOT
  // return HTCAPTION here, because when the window is maximized the window
  // controls will fall into this space (since the BrowserView is sized to
  // entire size of the window at that point), and the HTCAPTION value will
  // cause the window controls not to work. So we return HTNOWHERE so that the
  // caller will hit-test the window controls before finally falling back to
  // HTCAPTION.
  gfx::Rect tabstrip_background_bounds = bounds();
  gfx::Point toolbar_origin = toolbar_->origin();
  views::View::ConvertPointToTarget(top_container_, this, &toolbar_origin);
  tabstrip_background_bounds.set_height(toolbar_origin.y());
  if (tabstrip_background_bounds.Contains(point)) {
    return HTNOWHERE;
  }

  // If the point is somewhere else, delegate to the default implementation.
  return views::ClientView::NonClientHitTest(point);
}

gfx::Size BrowserView::GetMinimumSize() const {
  auto* const layout = GetBrowserViewLayout();
  return layout ? layout->GetMinimumSize(this) : gfx::Size();
}

///////////////////////////////////////////////////////////////////////////////
// BrowserView, views::View overrides:

void BrowserView::Layout(PassKey) {
  TRACE_EVENT0("ui", "BrowserView::Layout");
  // Do not perform layout if the view is not yet initialized, in fullscreen
  // transition, shutting down, or if the underlying widget has already closed.
  if (!initialized_ || in_process_fullscreen_ ||
      suppress_layout_for_teardown_ ||
      (browser_widget_ && browser_widget_->IsClosed())) {
    return;
  }

  if (base::FeatureList::IsEnabled(
          features::kDeferLayoutDuringBrowserStartup) &&
      startup_layout_state_ == StartupLayoutState::kDeferring &&
      browser_widget_ && !browser_widget_->IsVisible()) {
    // If the browser window is invisible during early startup, defer any layout
    // requests that occur after the first initial layout pass. This absorbs the
    // storm of redundant layout calculations triggered by asynchronously
    // loading components (such as the WebUI Toolbar) before they are painted.
    //
    // Note that the first initial layout pass (where state is kInitial) is NOT
    // deferred. This initial pass establishes the starting bounds for all child
    // views, including WebUIToolbarWebView (which sizes its child
    // views::WebView via FillLayout). Subsequent layouts while invisible are
    // safe to skip because the window size has not changed, meaning the initial
    // bounds remain valid.
    //
    // However, if the window size changed since the last layout pass, do not
    // defer; child views must be laid out to match the new window size.
    //
    // Also, if the active contents container has not yet received its
    // initial non-empty bounds (e.g. during tab restore or when the first tab
    // is added to the window), allow this layout pass so that the web contents
    // gets properly sized before it starts loading.
    const bool size_changed = size() != last_laid_out_size_;
    if (!size_changed && (size().IsEmpty() || !GetContentsSize().IsEmpty())) {
      layout_deferred_while_invisible_ = true;
      return;
    }
  }

  // Allow only a single layout operation once top controls sliding begins.
  if (top_controls_slide_controller_ &&
      top_controls_slide_controller_->IsEnabled() &&
      top_controls_slide_controller_->IsTopControlsSlidingInProgress()) {
    if (did_first_layout_while_top_controls_are_sliding_) {
      return;
    }
    did_first_layout_while_top_controls_are_sliding_ = true;
  } else {
    did_first_layout_while_top_controls_are_sliding_ = false;
  }

  LayoutSuperclass<views::View>(this);

  // Zephyrus: slide the (unpinned) title bar in/out and reflow contents to it.
  ApplyZephyrusTitlebarReveal();

  // Zephyrus: position the sidebar, then apply its slide. Bounds first — it
  // reads the contents container's static, fully-open position, which the
  // reveal below then shifts.
  UpdateZephyrusSidebarBounds();
  UpdateZephyrusTabStripBounds();
  UpdateZephyrusAgentPanelBounds();
  if (zephyrus_onboarding_ && zephyrus_onboarding_->showing()) {
    zephyrus_onboarding_->FitToParent();
  }
  if (zephyrus_glance_ && zephyrus_glance_->showing()) {
    zephyrus_glance_->FitToContents();
  }
  if (zephyrus_agent_mascot_) {
    zephyrus_agent_mascot_->FitToParent();
  }
  UpdateZephyrusCustomizePanelBounds();
  ApplyZephyrusSidebarReveal();
  // The gradient's card shadows follow the cards, frame by frame while they
  // slide.
  UpdateZephyrusGround();

  // Zephyrus: stop here while the sidebar column is sliding.
  //
  // The children are already laid out — LayoutSuperclass and the two calls
  // above have run. Everything BELOW recomputes state that cannot change
  // during a 200ms slide: focus behaviour, the frame's minimum size, the
  // permission-bubble anchor, the modal-dialog anchor position, and a user
  // education service lookup. Running all of it on every animation frame is
  // what was left of the stutter once the geometry was fixed.
  //
  // Safe because the animation ends with its own InvalidateLayout(), so the
  // settled layout runs this tail exactly once, with the final bounds. The
  // worst case is an anchored bubble sitting still for the length of the
  // slide instead of tracking it.
  if (zephyrus_sidebar_ && zephyrus_sidebar_->is_revealing_or_tucking()) {
    return;
  }

  // TODO(jamescook): Why was this in the middle of layout code?
  // Zephyrus: in compact mode the title bar is hidden but the omnibox is not
  // -- it is lent to the sidebar. Tying its focusability to the title bar made
  // it NEVER-focusable there: a click in it did nothing and Ctrl+L went
  // nowhere, which is why the address bar was unusable in compact mode.
  toolbar_->location_bar()->UpdateFocusBehavior(
      IsToolbarVisible() || toolbar_->IsZephyrusCompact());
  GetFrameView()->UpdateMinimumSize();

  if (omnibox::IsWebUIOmniboxInBrowserViewEnabled()) {
    // When the WebUI Omnibox is embedded directly in the `BrowserView` (instead
    // of being a separate popup widget), its layout depends on the position of
    // the `LocationBarView`. We must update its layout after the
    // `BrowserView` layout to ensure it aligns correctly with the location bar.
    SafeInvoke(toolbar_->location_bar())
        .Then(&LocationBar::GetOmniboxPopupView)
        .Then(&OmniboxPopupView::AsOmniboxPopupViewBrowserView)
        .Then(&OmniboxPopupViewBrowserView::UpdateLayout);
  }

  // Some of the situations when the BrowserView is laid out are:
  // - Enter/exit immersive fullscreen mode.
  // - Enter/exit tablet mode.
  // - At the beginning/end of the top controls slide behavior in tablet mode.
  // The above may result in a change in the location bar's position, to which a
  // permission bubble may be anchored. For that we must update its anchor
  // position.
  WebContents* contents = browser_->GetTabStripModel()->GetActiveWebContents();
  if (contents &&
      permissions::PermissionRequestManager::FromWebContents(contents)) {
    permissions::PermissionRequestManager::FromWebContents(contents)
        ->UpdateAnchor();
  }

  // Update dialog and bubble anchors.

  if (dialog_anchor_ || fallback_popup_anchor_) {
    // This needs to be enough that any bubble is visually overlapping the
    // toolbar, to keep it from rendering entirely in the contents area.
    constexpr int kAdditionalDialogToolbarOverlap = 3;
    gfx::Rect rect(GetBrowserViewLayout()
                       ->GetWebContentsModalDialogHost()
                       ->GetDialogPosition(gfx::Size()),
                   gfx::Size());
    // Move up and make its size nonzero.
    rect.Outset(gfx::Outsets::TLBR(1, 1, 0, 1));

    if (fallback_popup_anchor_) {
      fallback_popup_anchor_->MaybeUpdateAnchor(rect);
    }

    if (dialog_anchor_) {
      rect.Offset(0, -kAdditionalDialogToolbarOverlap);
      // When the dialog anchor is still within the bounds of the contents
      // container, it is hidden. This handles immersive fullscreen cases,
      // including "always show toolbar" mode on Mac, where it is not possible
      // to position the dialog safely.
      dialog_anchor_->SetHidden(
          multi_contents_view_->bounds().Contains(rect.bottom_center()));
      dialog_anchor_->MaybeUpdateAnchor(rect);
    }
  }

  if (auto* const user_education =
          UserEducationServiceFactory::GetForBrowserContext(GetProfile())) {
    user_education->help_bubble_factory_registry().NotifyAnchorBoundsChanged(
        GetElementContext());
  }

  // Mark the first layout pass as complete. This initial layout allows the
  // window to calculate its starting bounds. Subsequent layouts while the
  // window is invisible can then be safely deferred.
  if (startup_layout_state_ == StartupLayoutState::kInitial) {
    startup_layout_state_ = StartupLayoutState::kDeferring;
  }

  layout_deferred_while_invisible_ = false;
  last_laid_out_size_ = size();
}

void BrowserView::OnGestureEvent(ui::GestureEvent* event) {
  int command;
  if (GetGestureCommand(event, &command) &&
      chrome::IsCommandEnabled(browser(), command)) {
    chrome::ExecuteCommandWithDisposition(
        browser(), command, ui::DispositionFromEventFlags(event->flags()));
    return;
  }

  ClientView::OnGestureEvent(event);
}

void BrowserView::ViewHierarchyChanged(
    const views::ViewHierarchyChangedDetails& details) {
  // Override here in order to suppress the call to
  // views::ClientView::ViewHierarchyChanged();
}

void BrowserView::AddedToWidget() {
  // BrowserView may be added to a widget more than once if the user changes
  // themes after starting the browser. Do not re-initialize BrowserView in
  // this case.
  if (initialized_) {
    return;
  }

  views::ClientView::AddedToWidget();

#if BUILDFLAG(IS_WIN)
  // Register for screen capture exclusion updates. This is specific to
  // Document PiP windows, which are fully-fledged BrowserViews.
  if (GetIsPictureInPictureType() &&
      base::FeatureList::IsEnabled(features::kExcludePipFromScreenCapture)) {
    pip_exclusion_observer_ =
        std::make_unique<PipExclusionObserverImpl>(GetWidget());
    bool is_excluded =
        content::desktop_capture::IsPipExcludedFromScreenCapture();
    GetWidget()->SetExcludeFromScreenCapture(is_excluded);
  }
#endif

  widget_observation_.Observe(GetWidget());

  auto* browser_elements =
      BrowserElements::From(browser_)->AsA<BrowserElementsViewsImpl>();
  browser_elements->Init(this);
  browser_elements->AddRetrievalCallback(
      kActiveContentsWebViewRetrievalId,
      base::BindRepeating(&BrowserView::GetActiveContentsWebView,
                          base::Unretained(this)));

  // Stow a pointer to this object onto the window handle so that we can get at
  // it later when all we have is a native view.
  GetWidget()->SetNativeWindowProperty(kBrowserViewKey, this);

  // Stow a pointer to the browser's profile onto the window handle so that we
  // can get it later when all we have is a native view.
  GetWidget()->SetNativeWindowProperty(Profile::kProfileKey,
                                       browser_->GetProfile());

#if defined(USE_AURA)
  // Stow a pointer to the browser's profile onto the window handle so
  // that windows will be styled with the appropriate NativeTheme.
  SetThemeProfileForWindow(GetNativeWindow(), browser_->GetProfile());
#endif

  toolbar_->Init();
  // Again, now the toolbar's controls exist: the first application ran in the
  // constructor, before the title bar's "+" had been built, so the horizontal
  // layout's hide of it found nothing to hide.
  if (zephyrus_tab_strip_) {
    OnZephyrusUiLayoutChanged();
  }

  if (omnibox::IsWebUIOmniboxInBrowserViewEnabled()) {
    // When the WebUI Omnibox is embedded directly in the `BrowserView` (instead
    // of being a separate popup widget), the popup view needs a reference to
    // `BrowserView` to add the popup frame as a child view. We inject it here
    // after the toolbar (and location bar) have been initialized.
    SafeInvoke(toolbar_->location_bar())
        .Then(&LocationBar::GetOmniboxPopupView)
        .Then(&OmniboxPopupView::AsOmniboxPopupViewBrowserView)
        .Then(&OmniboxPopupViewBrowserView::SetBrowserView, this);
  }

  UpdateTabSearchBubbleHost();

#if BUILDFLAG(IS_CHROMEOS)
  // TopControlsSlideController must be initialized here in AddedToWidget()
  // rather than Init() as it depends on the browser frame being ready.
  // It also needs to be after the |toolbar_| had been initialized since it uses
  // the omnibox.
  if (GetIsNormalType()) {
    DCHECK(browser_widget_);
    DCHECK(toolbar_);
    top_controls_slide_controller_ =
        std::make_unique<TopControlsSlideControllerChromeOS>(this);
  }
#endif

  LoadAccelerators();

  // ImmersiveModeController may depend on the presence of a Widget, so it
  // is initialized here.
  auto* const immersive_mode_controller =
      ImmersiveModeController::From(browser());
  immersive_mode_controller->Init(this);
  immersive_mode_controller->AddObserver(this);

  // WebAppFrameToolbarView depends on ImmersiveModeController so initialize it
  // here.
  if (GetIsWebAppType()) {
    web_app_frame_toolbar_ =
        AddChildView(std::make_unique<WebAppFrameToolbarView>(this));
    if (ShouldShowWindowTitle()) {
      web_app_window_title_ =
          AddChildView(std::make_unique<views::Label>(GetWindowTitle()));
      web_app_window_title_->SetID(VIEW_ID_WINDOW_TITLE);
    }
  }

#if BUILDFLAG(IS_CHROMEOS)
  // If in tablet mode, reparent web app views since they have different
  // parent requirements.
  if (ui::TouchUiController::Get()->touch_ui()) {
    ReparentTabStripAndWebAppViewsToTopContainer(
        TabStripAndWebAppViewsReparentedState::kTouchMode);
  }
#endif  // BUILDFLAG(IS_CHROMEOS)

  UpdateWindowControlsOverlayEnabled();
  UpdateUnframedModeEnabled();

  // TODO(crbug.com/40664862): Remove BrowserViewLayout dependence on
  // Widget and move to the constructor.
  BrowserViewLayoutViews layout_views;

  // LINT.IfChange(BrowserViewLayoutViews)
  layout_views.browser_view = this;
  layout_views.window_scrim = window_scrim_view_;
  layout_views.side_panel_content_transition_scrim =
      side_panel_content_transition_scrim_view_;
  layout_views.main_shadow_overlay = main_shadow_overlay_;
  layout_views.main_background_region = main_background_region_;
  layout_views.top_container = top_container_;
  layout_views.web_app_frame_toolbar = web_app_frame_toolbar_;
  layout_views.web_app_window_title = web_app_window_title_;
  layout_views.horizontal_tab_strip_region_view =
      horizontal_tab_strip_region_view_;
  layout_views.vertical_tab_strip_region_view = vertical_tab_strip_region_view_;
  layout_views.vertical_tab_strip_background_blur_backdrop =
      vertical_tab_strip_background_blur_backdrop_;
  layout_views.vertical_tab_strip_bottom_corner =
      vertical_tab_strip_bottom_corner_;
  layout_views.vertical_tab_strip_top_corner = vertical_tab_strip_top_corner_;
  layout_views.organizer_tray = organizer_tray_;
  layout_views.toolbar = toolbar_;
  layout_views.infobar_container = infobar_container_;
  layout_views.multi_contents_view = multi_contents_view_;
  layout_views.side_panel = side_panel_;
  layout_views.top_container_separator = top_container_separator_;
  // LINT.ThenChange(//chrome/browser/ui/views/frame/layout/browser_view_layout.h:BrowserViewLayoutViews)

  SetLayoutManager(BrowserViewLayout::CreateLayout(
      std::make_unique<BrowserViewLayoutDelegateImpl>(*this), browser(),
      std::move(layout_views)));

  EnsureFocusOrder();

  // At this point a ToolbarButtonProvider must have been set. It is set only
  // once per browser instance.
  auto* toolbar_button_provider = ToolbarButtonProvider::From(browser_);
  CHECK(toolbar_button_provider);

  // `AutofillBubbleHandlerImpl` depends on the ToolbarButtonProvider so it must
  // be constructed following the check above.
  autofill_bubble_handler_ =
      std::make_unique<autofill::AutofillBubbleHandlerImpl>(
          browser_.get(), toolbar_button_provider);

  auto* const frame_view = GetFrameView();
  frame_view->OnBrowserViewInitViewsComplete();
  frame_view->UpdateMinimumSize();
  using_native_frame_ = browser_widget_->ShouldUseNativeFrame();

  MaybeShowSignInBenefitsIPH();

  // Want to show this promo, but not right at startup.
  base::SequencedTaskRunner::GetCurrentDefault()->PostDelayedTask(
      FROM_HERE,
      base::BindOnce(&BrowserView::MaybeShowReadingListInSidePanelIPH,
                     GetAsWeakPtr()),
      base::Minutes(5));

  // Accessible name of the tab is dependent on the visibility state of the chip
  // view, so it needs to be made aware of any changes.
  if (auto* chip = SafeInvoke(toolbar_.get())
                       .Then(&ToolbarView::location_bar)
                       .Then(&LocationBar::GetChipController)
                       .Then(&ChipController::chip)
                       .get()) {
    chip_visibility_subscription_ = chip->AddVisibilityCallback(
        base::BindRepeating(&BrowserView::UpdateAccessibleNameForAllTabs,
                            weak_ptr_factory_.GetWeakPtr()));
  }

  if (auto* const vertical_tab_strip_state_controller =
          tabs::VerticalTabStripStateController::From(browser_)) {
    if (vertical_tab_strip_state_controller->ShouldDisplayVerticalTabs()) {
      vertical_tab_strip_region_view_->InitializeTabStrip();
    } else {
      horizontal_tab_strip_region_view_->InitializeTabStrip();
    }
  }

  dialog_anchor_ = std::make_unique<views::ViewSubregionAnchor>(
      kBrowserDialogAnchorElementId, *this);
  fallback_popup_anchor_ = std::make_unique<views::ViewSubregionAnchor>(
      kFallbackPopupAnchorElementId, *this);

  initialized_ = true;
}

void BrowserView::RemovedFromWidget() {
  CHECK(GetFocusManager());
#if BUILDFLAG(IS_WIN)
  pip_exclusion_observer_.reset();
#endif

  focus_manager_observation_.Reset();
}

void BrowserView::PaintChildren(const views::PaintInfo& paint_info) {
  if (GetWidget()) {
    GetWidget()->GetCompositor()->RequestSuccessfulPresentationTimeForNextFrame(
        base::BindOnce(&BrowserView::OnFirstPresentation,
                       weak_ptr_factory_.GetWeakPtr()));
  }

  views::ClientView::PaintChildren(paint_info);

  static bool did_first_paint = false;
  if (!did_first_paint) {
    did_first_paint = true;
    startup_metric_utils::GetBrowser().RecordBrowserWindowFirstPaint(
        base::TimeTicks::Now());
  }
}

void BrowserView::OnThemeChanged() {
  views::ClientView::OnThemeChanged();
  if (!initialized_) {
    return;
  }

  // Zephyrus: repaint our own chrome on a theme change.
  //
  // GetZephyrusThemeColor() reads the ColorProvider now, so a Customize Chrome
  // colour gives a different answer -- but nothing was asking again, and this
  // is the only signal that fires. Clearing the cache first forces the whole
  // refresh: the toolbar's token can move even when the frame's does not.
  zephyrus_page_color_.reset();
  UpdateZephyrusTitlebarColor();
  UpdateZephyrusGround();

  // Publish the resolved palette for every Zephyrus surface that cannot reach a
  // ColorProvider of its own.
  //
  // The popups, dialogs and sheets read their colours from free helpers with no
  // View in scope (zephyrus::Ground(), Ink(), Accent()...). Without this they
  // stay on the hardcoded tables forever and a themed browser has a stack of
  // un-themed surfaces sitting on top of it. See zephyrus::Current().
  //
  // NOT from a private window: its grey is deliberately outside the theme, and
  // publishing it would repaint a normal window's popups grey.
  if (GetWidget() && !(browser_ && browser_->GetProfile() &&
                       browser_->GetProfile()->IsOffTheRecord())) {
    const bool palette_changed =
        zephyrus::PublishThemePalette(zephyrus::PaletteFrom(*GetColorProvider()));

    // A SECOND pass, because this one arrived too late for our own children.
    //
    // View::PropagateThemeChanged() walks children before the parent, and
    // BrowserView is the parent of all of them -- so every descendant that
    // reads a colour during its own OnThemeChanged already read the PREVIOUS
    // palette by the time we get here. That is not hypothetical:
    // ZephyrusSidebarView::OnThemeChanged() calls RebuildTabList(), which reads
    // zephyrus::Surface(), and the toolbar's button refreshers do the same.
    //
    // Re-propagating with the new palette in place gives them the right value.
    // It terminates after exactly one extra pass: the nested call publishes the
    // same palette, palette_changed comes back false, and no third pass runs.
    // The guard is belt-and-braces against a view that changes colours from
    // inside OnThemeChanged.
    //
    // Posted rather than run here: 156's View::PropagateThemeChanged() checks,
    // after OnThemeChanged() returns, that THIS view's call chain ran, and a
    // nested pass over the same view resets the bookkeeping it checks.
    if (palette_changed && !zephyrus_republishing_theme_) {
      base::SingleThreadTaskRunner::GetCurrentDefault()->PostTask(
          FROM_HERE,
          base::BindOnce(
              [](base::WeakPtr<BrowserView> self) {
                if (!self || !self->GetWidget()) {
                  return;
                }
                base::AutoReset<bool> guard(&self->zephyrus_republishing_theme_,
                                            true);
                self->GetWidget()->ThemeChanged();
              },
              weak_ptr_factory_.GetWeakPtr()));
    }
  }

  FrameColorsChanged();
}

bool BrowserView::GetDropFormats(
    int* formats,
    std::set<ui::ClipboardFormatType>* format_types) {
  return views::ClientView::GetDropFormats(formats, format_types);
}

bool BrowserView::AreDropTypesRequired() {
  return true;
}

bool BrowserView::CanDrop(const ui::OSExchangeData& data) {
  return false;
}

void BrowserView::OnDragEntered(const ui::DropTargetEvent& event) {
  // TODO(421465978): Investigate if these drag related methods are necessary
  // without WebUITabStrip.
}

views::View* BrowserView::GetViewByElementId(ui::ElementIdentifier element_id) {
  NOTREACHED()
      << "Use BrowserElements isntead when searching the entire browser";
}

const views::View* BrowserView::GetViewByElementId(
    ui::ElementIdentifier element_id) const {
  NOTREACHED()
      << "Use BrowserElements isntead when searching the entire browser";
}

///////////////////////////////////////////////////////////////////////////////
// BrowserView, ui::AcceleratorTarget overrides:

bool BrowserView::AcceleratorPressed(const ui::Accelerator& accelerator) {
  NativeWebKeyboardEvent native_event(accelerator.ToKeyEvent());
  if (ExclusiveAccessManager::From(browser_)->HandleUserKeyEvent(
          native_event)) {
    return true;
  }

  int command_id;
  // Though AcceleratorManager should not send unknown |accelerator| to us, it's
  // still possible the command cannot be executed now.
  if (!FindCommandIdForAccelerator(accelerator, &command_id)) {
    return false;
  }

  UpdateAcceleratorMetrics(accelerator, command_id);

  if (command_id == IDC_CLEAR_BROWSING_DATA) {
    views::ElementTrackerViews::GetInstance()->NotifyCustomEvent(
        browsing_data_important_sites_util::
            kOpenClearBrowsingDataDialogViaAcceleratorEventId,
        this);
  }

  actions::ActionInvocationContext context;
  context.SetProperty(chrome::kActionInvocationSourceKey,
                      chrome::ActionInvocationSource::kKeyboardShortcut);

  if (command_id == IDC_SHOW_READING_MODE_SIDE_PANEL) {
    context.SetProperty(
        kSidePanelOpenTriggerKey,
        static_cast<std::underlying_type_t<SidePanelOpenTrigger>>(
            SidePanelOpenTrigger::kReadAnythingKeyboardShortcut));
  }

  return chrome::ExecuteCommandWithContext(
      browser_.get(), command_id, std::move(context), accelerator.time_stamp());
}

///////////////////////////////////////////////////////////////////////////////
// BrowserView, infobars::InfoBarContainer::Delegate overrides:

void BrowserView::InfoBarContainerStateChanged(bool is_animating) {
  ToolbarSizeChanged(is_animating);
}

void BrowserView::LoadingAnimationTimerCallback() {
  LoadingAnimationCallback(base::TimeTicks::Now());
}

void BrowserView::LoadingAnimationCallback(base::TimeTicks timestamp) {
  // Loading callbacks may trigger during Widget destruction after it has closed
  // (in response to visibility change callbacks for e.g.). In such cases early
  // return to avoid dereferencing partially torn-down state.
  if (!GetWidget() || GetWidget()->IsClosed()) {
    return;
  }

  if (GetSupportsTabStrip()) {
    // Loading animations are shown in the tab for tabbed windows. Update them
    // even if the tabstrip isn't currently visible so they're in the right
    // state when it returns.
    tab_strip_view()->UpdateLoadingAnimations(timestamp -
                                              loading_animation_start_);
  }

  if (ShouldShowWindowIcon()) {
    WebContents* web_contents =
        browser_->GetTabStripModel()->GetActiveWebContents();
    // GetActiveWebContents can return null for example under Purify when
    // the animations are running slowly and this function is called on a timer
    // through LoadingAnimationCallback.
    GetFrameView()->UpdateThrobber(web_contents && web_contents->IsLoading());
  }
}

#if BUILDFLAG(IS_WIN)
void BrowserView::CreateJumpList() {
  // Ensure that this browser's Profile has a JumpList so that the JumpList is
  // kept up to date.
  JumpListFactory::GetForProfile(browser_->GetProfile());
}
#endif

bool BrowserView::ShouldShowAvatarToolbarIPH() {
  if (GetGuestSession() || GetIncognito() || GetEnterpriseIsolatedMode()) {
    return false;
  }
  AvatarToolbarButtonInterface* avatar_button =
      ToolbarButtonProvider::From(browser_)->GetAvatarToolbarButtonInterface();
  return avatar_button != nullptr;
}

BrowserFrameView* BrowserView::GetFrameView() {
  return browser_widget_ ? browser_widget_->GetFrameView() : nullptr;
}

const BrowserFrameView* BrowserView::GetFrameView() const {
  return browser_widget_ ? browser_widget_->GetFrameView() : nullptr;
}

BrowserViewLayout* BrowserView::GetBrowserViewLayout() const {
  return static_cast<BrowserViewLayout*>(GetLayoutManager());
}

bool BrowserView::MaybeShowBookmarkBar(WebContents* contents) {
  const bool show_bookmark_bar =
      contents &&
      WindowFeatureController::From(browser_)->SupportsWindowFeature(
          WindowFeatureController::WindowFeature::kFeatureBookmarkBar);
  if (!show_bookmark_bar && !bookmark_bar_view_) {
    return false;
  }

  if (!bookmark_bar_view_) {
    auto* factory = UIControllerFactory::From(browser_.get());
    auto controller = factory->CreateBookmarkBarController();
    detached_bookmark_bar_view_ = std::make_unique<BookmarkBarView>(
        browser_.get(), std::move(controller), this);
    bookmark_bar_view_ = detached_bookmark_bar_view_.get();
    bookmark_bar_view_->SetBookmarkBarState(
        bookmark_bar_state(), BookmarkBar::DONT_ANIMATE_STATE_CHANGE);
    GetBrowserViewLayout()->set_bookmark_bar(bookmark_bar_view_);
  }

  // BrowserViewLayout is responsible for handling the final visibility and
  // animation of the BookmarkBar.
  bool needs_layout = false;
  if (show_bookmark_bar && detached_bookmark_bar_view_) {
    // Add the bookmark bar to the view hierarchy if it might be shown.
    top_container_->AddChildView(std::move(detached_bookmark_bar_view_));
    // Make sure the contents separator is painted last as the background for
    // BookmarkVieBar may paint over it otherwise.
    top_container_->ReorderChildView(top_container_separator_,
                                     top_container_->children().size());
    needs_layout = true;
  } else if (!show_bookmark_bar && !detached_bookmark_bar_view_) {
    // Remove the bookmark bar from the view hierarchy if it should be hidden.
    detached_bookmark_bar_view_ =
        top_container_->RemoveChildViewT(bookmark_bar_view_);
    needs_layout = true;
  }

  // Check for updates to the desired size.
  if (bookmark_bar_view_->GetPreferredSize().height() !=
      bookmark_bar_view_->height()) {
    needs_layout = true;
  }

  return needs_layout;
}

bool BrowserView::MaybeShowInfoBar(WebContents* contents) {
  // TODO(beng): Remove this function once the interface between
  //             InfoBarContainer and WebContents and this
  //             view is sorted out.
  return true;
}

bool BrowserView::MaybeUpdateSplitView(content::WebContents* contents) {
  const bool current_state = multi_contents_view_->IsInSplitView();
  const tabs::TabInterface* const new_tab =
      contents ? tabs::TabInterface::GetFromContents(contents) : nullptr;
  const bool updated_state =
      new_tab && new_tab->IsSplit() &&
      !exclusive_access_context_->GetExclusiveAccessManager()
           ->fullscreen_controller()
           ->IsTabFullscreen();

  if (updated_state) {
    split_tabs::SplitTabData* split_data =
        browser_->GetTabStripModel()->GetSplitData(new_tab->GetSplit().value());
    multi_contents_view_->ShowSplitView(*split_data->visual_data());
  } else if (current_state != updated_state) {
    multi_contents_view_->CloseSplitView();
  } else {
    return false;
  }

  return true;
}

bool BrowserView::MaybeUpdateDevtools(content::WebContents* contents) {
  const tabs::TabInterface* const new_tab =
      contents ? tabs::TabInterface::GetFromContents(contents) : nullptr;
  auto* devtools_ui_controller = DevtoolsUIController::From(browser_.get());
  if (!devtools_ui_controller) {
    return false;
  }

  bool devtools_layout_updated = false;
  if (IsInSplitView()) {
    std::optional<split_tabs::SplitTabId> split_tab_id = new_tab->GetSplit();
    CHECK(split_tab_id.has_value());
    split_tabs::SplitTabData* split_data =
        browser_->GetTabStripModel()->GetSplitData(split_tab_id.value());
    std::vector<tabs::TabInterface*> split_tabs = split_data->ListTabs();
    for (tabs::TabInterface* tab : split_tabs) {
      devtools_layout_updated |=
          devtools_ui_controller->UpdateDevtools(tab->GetContents(), false);
    }
  } else {
    devtools_layout_updated =
        devtools_ui_controller->UpdateDevtools(contents, false);
  }
  return devtools_layout_updated;
}

void BrowserView::UpdateUIForContents(WebContents* contents,
                                      bool should_layout_immediately) {
  TRACE_EVENT0("ui", "BrowserView::UpdateUIForContents");
  bool needs_layout = MaybeShowBookmarkBar(contents);

  // TODO(jamescook): This function always returns true. Remove it and figure
  // out when layout is actually required.
  needs_layout |= MaybeShowInfoBar(contents);

  needs_layout |= MaybeUpdateSplitView(contents);

  needs_layout |= MaybeUpdateDevtools(contents);

  if (needs_layout) {
    if (should_layout_immediately) {
      DeprecatedLayoutImmediately();
    } else {
      InvalidateLayout();
    }
  }
}

void BrowserView::UpdateFastResizeForContentViews(bool fast_resize) {
  for (auto* contents_web_view : GetAllVisibleContentsWebViews()) {
    contents_web_view->SetFastResize(fast_resize);
  }
}

int BrowserView::GetClientAreaTop() {
  views::View* top_view = toolbar_;

  // Get the top of the top view in browser view coordinates.
  return views::View::ConvertPointToTarget(top_view, this, top_view->origin())
      .y();
}

void BrowserView::PrepareFullscreen(bool fullscreen) {
  if (top_controls_slide_controller_) {
    top_controls_slide_controller_->OnBrowserFullscreenStateWillChange(
        fullscreen);
  }

  // Reduce jankiness during the following position changes by:
  //   * Hiding the window until it's in the final position
  //   * Ignoring all intervening layout attempts, which would resize the
  //     webpage and thus are slow and look ugly (enforced via
  //     |in_process_fullscreen_|).
  if (fullscreen) {
    // Move focus out of the location bar if necessary.
    LocationBar* location_bar = GetLocationBar();
    if (location_bar && location_bar->IsFocusWithin()) {
      views::FocusManager* focus_manager = GetFocusManager();
      DCHECK(focus_manager);
      focus_manager->ClearFocus();
    }

    if (auto* const fullscreen_control_host =
            FullscreenControlHost::From(browser_.get())) {
      fullscreen_control_host->OnEnterFullscreen();
    }
  } else {
    // Hide the fullscreen bubble as soon as possible, since the mode toggle can
    // take enough time for the user to notice.
    exclusive_access_context_->DestroyAnyExclusiveAccessBubble();

    if (auto* const fullscreen_control_host =
            FullscreenControlHost::From(browser_.get())) {
      fullscreen_control_host->OnExitFullscreen();
    }

    // Clear the active web contents when exiting a tab fullscreen to prepare
    // to reshow the split view after toolbar sizing.
    const tabs::TabInterface* active_tab =
        browser_->GetTabStripModel()->GetActiveTab();
    if (!IsInSplitView() && active_tab && active_tab->IsSplit()) {
      multi_contents_view_->GetActiveContentsView()->SetWebContents(nullptr);
    }
  }
}

void BrowserView::ProcessFullscreen(bool fullscreen, const int64_t display_id) {
  CHECK(!base::FeatureList::IsEnabled(features::kAsyncFullscreenWindowState));

  if (in_process_fullscreen_) {
    return;
  }
  in_process_fullscreen_ = true;

  PrepareFullscreen(fullscreen);

  // TODO(b/40276379): Move this out from ProcessFullscreen.
  // RequestFullscreen() executes lower-layer platform widget and window manager
  // operations. On some platforms or window configurations, synchronous event
  // processing during window resize or display transitions can result in window
  // closure and the destruction of `this`. Capture a WeakPtr to verify that
  // `this` remains valid before continuing with post-transition processing and
  // layout updates.
  base::WeakPtr<BrowserView> weak_this = GetAsWeakPtr();
  RequestFullscreen(fullscreen, display_id);
  if (!weak_this) {
    return;
  }

#if !BUILDFLAG(IS_MAC)
  // On Mac platforms, FullscreenStateChanged() is invoked from
  // BrowserNativeWidgetMac::OnWindowFullscreenTransitionComplete when the
  // asynchronous fullscreen transition is complete. On other platforms, there
  // is no asynchronous transition so we synchronously invoke the function.
  FullscreenStateChanged();
#endif

  // Undo our anti-jankiness hacks and force a re-layout.
  in_process_fullscreen_ = false;
  ToolbarSizeChanged(false);
  GetFrameView()->OnFullscreenStateChanged();

  // Reshow the split view after completing the toolbar sizing.
  const tabs::TabInterface* active_tab =
      browser_->GetTabStripModel()->GetActiveTab();
  if (!fullscreen && active_tab && active_tab->IsSplit()) {
    ShowSplitView(GetActiveContentsWebView()->HasFocus() ||
                  !GetFocusManager()->GetFocusedView());
  }
}

void BrowserView::RequestFullscreen(bool fullscreen, int64_t display_id) {
#if BUILDFLAG(IS_MAC) || BUILDFLAG(IS_WIN) || BUILDFLAG(IS_CHROMEOS)
  // Request target display fullscreen from lower layers on supported platforms.
  browser_widget_->SetFullscreen(fullscreen, display_id);
#else   // BUILDFLAG(IS_MAC) || BUILDFLAG(IS_WIN) || BUILDFLAG(IS_CHROMEOS)
  // TODO(crbug.com/40111909): Reimplement this at lower layers on all
  // platforms.
  if (fullscreen && display_id != display::kInvalidDisplayId) {
    display::Screen* screen = display::Screen::Get();
    display::Display display;
    display::Display current_display =
        screen->GetDisplayNearestWindow(GetNativeWindow());
    if (screen && screen->GetDisplayWithDisplayId(display_id, &display) &&
        current_display.id() != display_id) {
      // Fullscreen windows must exit fullscreen to move to another display.
      if (IsFullscreen()) {
        browser_widget_->SetFullscreen(false);

        // Activate the window to give it input focus and bring it to the front
        // of the z-order. This prevents an inactive fullscreen window from
        // occluding the active window receiving key events on Linux, and also
        // prevents an inactive fullscreen window and its exit bubble from being
        // occluded by the active window on Chrome OS.
        Activate();
      }

      const bool was_maximized = IsMaximized();
      if (restore_pre_fullscreen_bounds_callback_.is_null()) {
        // Use GetBounds(), rather than GetRestoredBounds(), when the window is
        // not maximized, to restore snapped window bounds on fullscreen exit.
        // TODO(crbug.com/40111909): Support lower-layer fullscreen-on-display.
        const gfx::Rect bounds_to_restore =
            was_maximized ? GetRestoredBounds() : GetBounds();
        restore_pre_fullscreen_bounds_callback_ = base::BindOnce(
            [](base::WeakPtr<BrowserView> view, const gfx::Rect& bounds,
               bool maximize) {
              if (view && view->browser_widget()) {
                // Adjust restored bounds to be on-screen, in case the original
                // screen was disconnected or repositioned during fullscreen.
                view->browser_widget()->SetBoundsConstrained(bounds);
                if (maximize) {
                  view->Maximize();
                }
              }
            },
            weak_ptr_factory_.GetWeakPtr(), bounds_to_restore, was_maximized);
      }

      // Restore the window as needed, so it can be moved to the target display.
      // TODO(crbug.com/40111909): Support lower-layer fullscreen-on-display.
      if (was_maximized) {
        Restore();
      }
      SetBounds({display.work_area().origin(),
                 browser_widget_->GetWindowBoundsInScreen().size()});
    }
  }
  browser_widget_->SetFullscreen(fullscreen);
  if (!fullscreen && restore_pre_fullscreen_bounds_callback_) {
    std::move(restore_pre_fullscreen_bounds_callback_).Run();
  }
#endif  // BUILDFLAG(IS_MAC) || BUILDFLAG(IS_WIN) || BUILDFLAG(IS_CHROMEOS)
}

void BrowserView::LoadAccelerators() {
  views::FocusManager* focus_manager = GetFocusManager();
  DCHECK(focus_manager);

  // Let's fill our own accelerator table.
  const bool is_app_mode = IsRunningInForcedAppMode();
#if BUILDFLAG(IS_CHROMEOS)
  const bool is_captive_portal_signin_window =
      browser_->GetProfile()->IsOffTheRecord() &&
      browser_->GetProfile()->GetOTRProfileID().IsCaptivePortal();
#endif
  const std::vector<AcceleratorMapping> accelerator_list(GetAcceleratorList());
  for (const auto& entry : accelerator_list) {
    // In app mode, only allow accelerators of allowlisted commands to pass
    // through.
    if (is_app_mode &&
        !IsCommandAllowedInAppMode(
            entry.command_id,
            browser()->GetType() == BrowserWindowInterface::Type::TYPE_POPUP)) {
      continue;
    }

#if BUILDFLAG(IS_CHROMEOS)
    if (is_captive_portal_signin_window) {
      int command = entry.command_id;
      // Captive portal signin uses an OTR profile without history.
      if (command == IDC_SHOW_HISTORY) {
        continue;
      }
      // The NewTab command expects navigation to occur in the same browser
      // window. For captive portal signin this is not the case, so hide these
      // to reduce confusion.
      if (command == IDC_NEW_TAB || command == IDC_NEW_TAB_TO_RIGHT ||
          command == IDC_CREATE_NEW_TAB_GROUP) {
        continue;
      }
    }
#endif

    ui::Accelerator accelerator(entry.keycode, entry.modifiers);
    accelerator_table_[accelerator] = entry.command_id;

    // Also register with the focus manager.
    focus_manager->RegisterAccelerator(
        accelerator, ui::AcceleratorManager::kNormalPriority, this);
  }

  // Register the Esc accelerators (both press and release) to ensure they are
  // sent to the ExclusiveAccessManager for press-and-hold fullscreen exit.
  ui::Accelerator escape_pressed(ui::VKEY_ESCAPE, ui::EF_NONE,
                                 ui::Accelerator::KeyState::PRESSED);
  if (accelerator_table_.find(escape_pressed) == accelerator_table_.end()) {
    focus_manager->RegisterAccelerator(
        escape_pressed, ui::AcceleratorManager::kNormalPriority, this);
  }

  ui::Accelerator escape_released(ui::VKEY_ESCAPE, ui::EF_NONE,
                                  ui::Accelerator::KeyState::RELEASED);
  if (accelerator_table_.find(escape_released) == accelerator_table_.end()) {
    focus_manager->RegisterAccelerator(
        escape_released, ui::AcceleratorManager::kNormalPriority, this);
  }
}

int BrowserView::GetCommandIDForAppCommandID(int app_command_id) const {
#if BUILDFLAG(IS_WIN)
  switch (app_command_id) {
    // NOTE: The order here matches the APPCOMMAND declaration order in the
    // Windows headers.
    case APPCOMMAND_BROWSER_BACKWARD:
      return IDC_BACK;
    case APPCOMMAND_BROWSER_FORWARD:
      return IDC_FORWARD;
    case APPCOMMAND_BROWSER_REFRESH:
      return IDC_RELOAD;
    case APPCOMMAND_BROWSER_HOME:
      return IDC_HOME;
    case APPCOMMAND_BROWSER_STOP:
      return IDC_STOP;
    case APPCOMMAND_BROWSER_SEARCH:
      return IDC_FOCUS_SEARCH;
    case APPCOMMAND_HELP:
      return IDC_HELP_PAGE_VIA_KEYBOARD;
    case APPCOMMAND_NEW:
      return IDC_NEW_TAB;
    case APPCOMMAND_OPEN:
      return IDC_OPEN_FILE;
    case APPCOMMAND_CLOSE:
      return IDC_CLOSE_TAB;
    case APPCOMMAND_SAVE:
      return IDC_SAVE_PAGE;
    case APPCOMMAND_PRINT:
      return IDC_PRINT;
    case APPCOMMAND_COPY:
      return IDC_COPY;
    case APPCOMMAND_CUT:
      return IDC_CUT;
    case APPCOMMAND_PASTE:
      return IDC_PASTE;

      // TODO(pkasting): http://b/1113069 Handle these.
    case APPCOMMAND_UNDO:
    case APPCOMMAND_REDO:
    case APPCOMMAND_SPELL_CHECK:
    default:
      return -1;
  }
#else
  // App commands are Windows-specific so there's nothing to do here.
  return -1;
#endif
}

void BrowserView::UpdateAcceleratorMetrics(const ui::Accelerator& accelerator,
                                           int command_id) {
  if (!accelerator.IsRepeat()) {
    base::UmaHistogramSparse("Browser.Shortcuts.TriggeredCommandId",
                             command_id);
  }

  const ui::KeyboardCode key_code = accelerator.key_code();
  if (command_id == IDC_HELP_PAGE_VIA_KEYBOARD && key_code == ui::VKEY_F1) {
    base::RecordAction(UserMetricsAction("ShowHelpTabViaF1"));
  }

  if (command_id == IDC_BOOKMARK_THIS_TAB) {
    UMA_HISTOGRAM_ENUMERATION("Bookmarks.EntryPoint",
                              BookmarkEntryPoint::kAccelerator);
  }
  if (command_id == IDC_NEW_TAB &&
      WindowFeatureController::From(browser_)->SupportsWindowFeature(
          WindowFeatureController::WindowFeature::kFeatureTabStrip)) {
    TabStripModel* const model = browser_->GetTabStripModel();
    const auto group_id = model->GetTabGroupForTab(model->active_index());
    if (group_id.has_value()) {
      base::RecordAction(base::UserMetricsAction("Accel_NewTabInGroup"));
    }
  }

  if (command_id == IDC_NEW_INCOGNITO_WINDOW) {
    base::RecordAction(base::UserMetricsAction("Accel_NewIncognitoWindow"));
  }

  if (command_id == IDC_FULLSCREEN) {
    if (browser_->GetWindow()->IsFullscreen()) {
      base::RecordAction(base::UserMetricsAction("ExitFullscreen_Accelerator"));
    } else {
      base::RecordAction(
          base::UserMetricsAction("EnterFullscreen_Accelerator"));
    }
  }

#if BUILDFLAG(IS_CHROMEOS)
  // Collect information about the relative popularity of various accelerators
  // on Chrome OS.
  switch (command_id) {
    case IDC_BACK:
      if (key_code == ui::VKEY_BROWSER_BACK) {
        base::RecordAction(UserMetricsAction("Accel_Back_F1"));
      } else if (key_code == ui::VKEY_LEFT) {
        base::RecordAction(UserMetricsAction("Accel_Back_Left"));
      }
      break;
    case IDC_FORWARD:
      if (key_code == ui::VKEY_BROWSER_FORWARD) {
        base::RecordAction(UserMetricsAction("Accel_Forward_F2"));
      } else if (key_code == ui::VKEY_RIGHT) {
        base::RecordAction(UserMetricsAction("Accel_Forward_Right"));
      }
      break;
    case IDC_RELOAD:
    case IDC_RELOAD_BYPASSING_CACHE:
      if (key_code == ui::VKEY_R) {
        base::RecordAction(UserMetricsAction("Accel_Reload_R"));
      } else if (key_code == ui::VKEY_BROWSER_REFRESH) {
        base::RecordAction(UserMetricsAction("Accel_Reload_F3"));
      }
      break;
    case IDC_FOCUS_LOCATION:
      if (key_code == ui::VKEY_D) {
        base::RecordAction(UserMetricsAction("Accel_FocusLocation_D"));
      } else if (key_code == ui::VKEY_L) {
        base::RecordAction(UserMetricsAction("Accel_FocusLocation_L"));
      }
      break;
    case IDC_FOCUS_SEARCH:
      if (key_code == ui::VKEY_E) {
        base::RecordAction(UserMetricsAction("Accel_FocusSearch_E"));
      } else if (key_code == ui::VKEY_K) {
        base::RecordAction(UserMetricsAction("Accel_FocusSearch_K"));
      }
      break;
    default:
      // Do nothing.
      break;
  }
#endif
}

void BrowserView::ShowAvatarBubbleFromAvatarButton(bool is_source_accelerator) {
  // TODO(b/323362927): rename the function and equivalent shortcut ID name to
  // be more precise -- about being the same as button being pressed instead of
  // just showing the avatar bubble since the action can be modified within the
  // button itself, like dismissing some other bubbles.
  if (AvatarToolbarButtonInterface* avatar_button =
          ToolbarButtonProvider::From(browser_)
              ->GetAvatarToolbarButtonInterface()) {
    avatar_button->ButtonPressed(is_source_accelerator);
    return;
  }

  // Default behavior -- show the profile menu.
  ProfileMenuCoordinator::From(browser())->Show(is_source_accelerator);
}

void BrowserView::MaybeShowProfileSwitchIPH() {
  if (!ShouldShowAvatarToolbarIPH()) {
    return;
  }
  ToolbarButtonProvider::From(browser_)
      ->GetAvatarToolbarButtonInterface()
      ->MaybeShowProfileSwitchIPH();
}

void BrowserView::MaybeShowSupervisedUserProfileSignInIPH() {
#if BUILDFLAG(IS_WIN) || BUILDFLAG(IS_MAC) || BUILDFLAG(IS_LINUX)
  if (!ShouldShowAvatarToolbarIPH()) {
    return;
  }
  ToolbarButtonProvider::From(browser_)
      ->GetAvatarToolbarButtonInterface()
      ->MaybeShowSupervisedUserSignInIPH();
#endif
}

void BrowserView::MaybeShowSignInBenefitsIPH() {
#if BUILDFLAG(IS_WIN) || BUILDFLAG(IS_MAC) || BUILDFLAG(IS_LINUX)
  if (!ShouldShowAvatarToolbarIPH()) {
    return;
  }
  ToolbarButtonProvider::From(browser_)
      ->GetAvatarToolbarButtonInterface()
      ->MaybeShowSignInBenefitsIPH();
#endif  // BUILDFLAG(IS_WIN) || BUILDFLAG(IS_MAC) || BUILDFLAG(IS_LINUX)
}

void BrowserView::ShowHatsDialog(
    const std::string& site_id,
    const std::optional<std::string>& hats_histogram_name,
    const std::optional<uint64_t> hats_survey_ukm_id,
    base::OnceClosure success_callback,
    base::OnceClosure failure_callback,
    const SurveyBitsData& product_specific_bits_data,
    const SurveyStringData& product_specific_string_data) {
  // Self deleting on close.
  new HatsNextWebDialog(browser(), site_id, hats_histogram_name,
                        hats_survey_ukm_id, std::move(success_callback),
                        std::move(failure_callback), product_specific_bits_data,
                        product_specific_string_data);
}

void BrowserView::ShowIncognitoClearBrowsingDataDialog() {
  CHECK(ToolbarButtonProvider::From(browser_));
  IncognitoClearBrowsingDataDialogCoordinator::From(browser())->Show(
      IncognitoClearBrowsingDataDialogInterface::Type::kDefaultBubble,
      ToolbarButtonProvider::From(browser_)
          ->GetAvatarToolbarButtonInterface()
          ->GetBubbleAnchor(*browser()));
}

void BrowserView::ShowIncognitoHistoryDisclaimerDialog() {
  CHECK(ToolbarButtonProvider::From(browser_));
  IncognitoClearBrowsingDataDialogCoordinator::From(browser())->Show(
      IncognitoClearBrowsingDataDialogInterface::Type::kHistoryDisclaimerBubble,
      ToolbarButtonProvider::From(browser_)
          ->GetAvatarToolbarButtonInterface()
          ->GetBubbleAnchor(*browser()));
}

void BrowserView::UpdateWebAppStatusIconsVisiblity() {
  if (web_app_frame_toolbar()) {
    web_app_frame_toolbar()->UpdateStatusIconsVisibility();
  }
}

ExclusiveAccessContext* BrowserView::GetExclusiveAccessContext() {
  return exclusive_access_context_.get();
}

std::string BrowserView::GetWorkspace() const {
  return browser_widget_->GetWorkspace();
}

bool BrowserView::IsVisibleOnAllWorkspaces() const {
  return browser_widget_->IsVisibleOnAllWorkspaces();
}

void BrowserView::ShowEmojiPanel() {
  // Unlike modal dialogs (which drop fullscreen via SetWebContentsBlocked),
  // the emoji panel is non-modal UI that can interfere with the fullscreen
  // bubble. Drop fullscreen when showing the emoji panel to prevent UI
  // spoofing.
  base::WeakPtr<BrowserView> weak_this = GetAsWeakPtr();
  if (content::WebContents* web_contents = GetActiveWebContents()) {
    if (!web_contents->ForSecurityDropFullscreen(display::kInvalidDisplayId)) {
      return;
    }
  }
  if (!weak_this || !GetWidget() || GetWidget()->IsClosed()) {
    return;
  }
  GetWidget()->ShowEmojiPanel();
}

void BrowserView::ShowCaretBrowsingDialog() {
  CaretBrowsingDialogDelegate::Show(GetNativeWindow(),
                                    GetProfile()->GetPrefs());
}

std::unique_ptr<content::EyeDropper> BrowserView::OpenEyeDropper(
    content::RenderFrameHost* frame,
    content::EyeDropperListener* listener) {
  return ShowEyeDropper(frame, listener);
}

void BrowserView::ActivateAppModalDialog() const {
  // If another browser is app modal, flash and activate the modal browser.
  javascript_dialogs::AppModalDialogController* active_dialog =
      javascript_dialogs::AppModalDialogQueue::GetInstance()->active_dialog();
  if (!active_dialog) {
    return;
  }

  BrowserWindowInterface* modal_browser =
      GlobalBrowserCollection::GetInstance()->FindBrowserWithTab(
          active_dialog->web_contents());
  if (modal_browser && (browser_.get() != modal_browser)) {
    modal_browser->GetWindow()->FlashFrame(true);
    modal_browser->GetWindow()->Activate();
  }

  javascript_dialogs::AppModalDialogQueue::GetInstance()->ActivateModalDialog();
}

bool BrowserView::FindCommandIdForAccelerator(
    const ui::Accelerator& accelerator,
    int* command_id) const {
  auto iter = accelerator_table_.find(accelerator);
  if (iter == accelerator_table_.end()) {
    return false;
  }

  *command_id = iter->second;
  if (accelerator.IsRepeat() && !IsCommandRepeatable(*command_id)) {
    return false;
  }

  return true;
}

///////////////////////////////////////////////////////////////////////////////
// BrowserView, ExclusiveAccessContext implementation:
Profile* BrowserView::GetProfile() const {
  return browser_->GetProfile();
}

void BrowserView::OnGlobalErrorsChanged() {
  if (auto* provider = toolbar_button_provider()) {
    if (auto* control = provider->GetAppMenuControl()) {
      control->CloseMenu();
    }
  }
}

///////////////////////////////////////////////////////////////////////////////
// BrowserView, ImmersiveModeController::Observer implementation:
void BrowserView::OnImmersiveFullscreenEntered() {
  if (auto* controller =
          tabs::VerticalTabStripStateController::From(browser())) {
    vertical_tabs_enable_state_lock_ = controller->GetEnableStateLock();
  }

  if (auto* control = toolbar_button_provider()->GetAppMenuControl()) {
    control->CloseMenu();
  }

  ReparentTopContainerForStartOfImmersive();

  InvalidateLayout();
  GetWidget()->GetRootView()->DeprecatedLayoutImmediately();
}

void BrowserView::OnImmersiveFullscreenExited() {
#if BUILDFLAG(IS_CHROMEOS)
  // Ensure that entering/exiting tablet mode on ChromeOS also updates Window
  // Controls Overlay (WCO). This forces a re-check of the immersive mode flag.
  // Tablet mode implies immersive mode, so if tablet mode is enabled, this will
  // automatically disable WCO, and vice versa.
  if (AppUsesWindowControlsOverlay()) {
    UpdateWindowControlsOverlayEnabled();
  }
#endif  // BUILDFLAG(IS_CHROMEOS)

  ReparentTopContainerForEndOfImmersive();

  InvalidateLayout();
  GetWidget()->GetRootView()->DeprecatedLayoutImmediately();

  vertical_tabs_enable_state_lock_.reset();
}

void BrowserView::OnImmersiveModeControllerDestroyed() {
  ReparentTopContainerForEndOfImmersive();

  vertical_tabs_enable_state_lock_.reset();
}

void BrowserView::OnWillChangeFocus(View* focused_before, View* focused_now) {
  UpdateAccessibleNameForRootView();
}
void BrowserView::OnDidChangeFocus(View* focused_before, View* focused_now) {
  UpdateAccessibleNameForRootView();
}

WebAppFrameToolbarView* BrowserView::web_app_frame_toolbar() {
  return web_app_frame_toolbar_;
}

const WebAppFrameToolbarView* BrowserView::web_app_frame_toolbar() const {
  return web_app_frame_toolbar_;
}

void BrowserView::PaintAsActiveChanged() {
  // Do not propagate Browser active state changes if the Browser has already
  // been scheduled for destruction.
  if (browser_->IsDeleteScheduled()) {
    return;
  }

  const bool is_active = browser_widget_->ShouldPaintAsActive();

  // TODO: Unify semantics of "active" between the BrowserList and
  // BrowserWindowInterface clients. The latter is more accurate definition
  // where the top level window or any of its child widgets can have focus.
  if (is_active) {
    BrowserActiveStateManager::From(browser_)->DidBecomeActive();
  } else {
    BrowserActiveStateManager::From(browser_)->DidBecomeInactive();
  }

  if (web_app_frame_toolbar()) {
    web_app_frame_toolbar()->SetPaintAsActive(is_active);
  }
  FrameColorsChanged();
}

void BrowserView::FrameColorsChanged() {
  if (web_app_window_title_) {
    SkColor frame_color =
        GetFrameView()->GetFrameColor(BrowserFrameActiveState::kUseCurrent);
    SkColor caption_color =
        GetFrameView()->GetCaptionColor(BrowserFrameActiveState::kUseCurrent);
    web_app_window_title_->SetBackgroundColor(frame_color);
    web_app_window_title_->SetEnabledColor(caption_color);
  }
  // The native brush is an opaque fallback while the compositor starts.
  // The Windows host separately controls compositor alpha and the DWM backdrop.
  GetWidget()->SetBackgroundColor(kColorToolbar);
}

void BrowserView::UpdateAccessibleNameForAllTabs() {
  for (int i = 0; i < browser()->GetTabStripModel()->count(); ++i) {
    UpdateAccessibleNameForTabAt(i);
  }
}

// TODO(crbug.com/529834985): See if we can consolidate the logic here and in
// TabView::UpdateAccessibleName/TabView::UpdateAccessibleName.
void BrowserView::UpdateAccessibleNameForTabAt(int index) {
  tabs::TabInterface* tab_interface =
      browser()->GetTabStripModel()->GetTabAtIndex(index);
  std::u16string accessible_title =
      tabs::GetAccessibleTabLabel(tab_interface, /*is_for_tab=*/true);
  views::View* tab =
      tab_strip_view()->GetTabAnchorView(tab_interface->GetHandle());
  CHECK(tab);
  if (accessible_title.empty()) {
    // Under the right conditions GetAccessibleTabLabel can return an empty
    // string.
    tab->GetViewAccessibility().SetName(
        std::string(), ax::mojom::NameFrom::kAttributeExplicitlyEmpty);
  } else {
    tab->GetViewAccessibility().SetName(accessible_title);
  }
}

void BrowserView::UpdateAccessibleNameForRootView() {
  if (GetWidget()) {
    GetWidget()->UpdateAccessibleNameForRootView();
  }
}

void BrowserView::UpdateAccessibleURLForRootView(const GURL& url) {
  if (GetWidget()) {
    GetWidget()->UpdateAccessibleURLForRootView(url);
  }
}

void BrowserView::UpdateFullscreenAllowedFromPolicy(
    bool allowed_without_policy) {
  auto* fullscreen_pref_path = prefs::kFullscreenAllowed;
  if (GetProfile()->GetPrefs()->HasPrefPath(fullscreen_pref_path)) {
    SetCanFullscreen(
        allowed_without_policy &&
        GetProfile()->GetPrefs()->GetBoolean(fullscreen_pref_path));
  }
}

void BrowserView::OnFirstPresentation(
    const viz::FrameTimingDetails& frame_timing_details) {
  if (auto* manager = InitialWebUIWindowMetricsManager::From(browser_)) {
    manager->OnBrowserWindowFirstPresentation(
        frame_timing_details.presentation_feedback.timestamp);
  }
}

#if BUILDFLAG(ENTERPRISE_SCREENSHOT_PROTECTION)
void BrowserView::ApplyScreenshotSettings(bool allow) {
#if BUILDFLAG(IS_WIN)
  DCHECK_NE(GetWidget()->GetNativeWindow()->GetHost()->GetAcceleratedWidget(),
            gfx::kNullAcceleratedWidget);
#endif  // BUILDFLAG(IS_WIN)
  GetWidget()->SetAllowScreenshots(allow);
}
#endif  // BUILDFLAG(ENTERPRISE_SCREENSHOT_PROTECTION)

BEGIN_METADATA(BrowserView)
ADD_READONLY_PROPERTY_METADATA(gfx::Rect, FindBarBoundingBox)
ADD_READONLY_PROPERTY_METADATA(bool, TabStripVisible)
ADD_READONLY_PROPERTY_METADATA(bool, Incognito)
ADD_READONLY_PROPERTY_METADATA(bool, GuestSession)
ADD_READONLY_PROPERTY_METADATA(bool, RegularOrGuestSession)
ADD_READONLY_PROPERTY_METADATA(bool, SupportsTabStrip)
ADD_READONLY_PROPERTY_METADATA(bool, IsNormalType)
ADD_READONLY_PROPERTY_METADATA(bool, IsWebAppType)
ADD_READONLY_PROPERTY_METADATA(bool, TopControlsSlideBehaviorEnabled)
ADD_READONLY_PROPERTY_METADATA(float, TopControlsSlideBehaviorShownRatio)
END_METADATA
