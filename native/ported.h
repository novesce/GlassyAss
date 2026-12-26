// SPDX-License-Identifier: GPL-3.0-only
// Generated from tools/port/Reviewed.java by tools/port/review.sh.
#pragma once
#include "port_semantics.h"
GA_PORT_INLINE float port_icon_extent(bool v_fills, int32_t v_edge) {
    return (v_fills ? v_edge : (0x1.75c29p-1f * v_edge));
}
GA_PORT_INLINE float port_icon_right(int32_t v_edge, float v_l) {
    return (v_edge - v_l);
}
GA_PORT_INLINE float port_icon_bottom(int32_t v_edge, float v_t) {
    return (v_edge - v_t);
}
GA_PORT_INLINE int32_t port_catalog_counts(int32_t v_start, int32_t v_m) {
    return ((int32_t)((uint32_t)(v_start) + (uint32_t)(((int32_t)((uint32_t)(((int32_t)5)) * (uint32_t)(v_m))))));
}
GA_PORT_INLINE int32_t port_catalog_order(int32_t v_counts) {
    return ((int32_t)((uint32_t)(v_counts) + (uint32_t)(12)));
}
GA_PORT_INLINE int32_t port_catalog_members(int32_t v_order, int32_t v_m) {
    return ((int32_t)((uint32_t)(((int32_t)((uint32_t)(v_order) + (uint32_t)(v_m)))) + (uint32_t)(3)));
}
GA_PORT_INLINE int32_t port_catalog_headings(int32_t v_members, int32_t v_n) {
    return ((int32_t)((uint32_t)(v_members) + (uint32_t)(v_n)));
}
GA_PORT_INLINE int32_t port_catalog_offers(int32_t v_headings, int32_t v_n) {
    return ((int32_t)((uint32_t)(v_headings) + (uint32_t)(v_n)));
}
GA_PORT_INLINE int32_t port_catalog_app(int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)8)) * (uint32_t)(v_i)));
}
GA_PORT_INLINE int32_t port_catalog_group(int32_t v_order, int32_t v_i) {
    return ((int32_t)((uint32_t)(v_order) + (uint32_t)(v_i)));
}
GA_PORT_INLINE int32_t port_catalog_end(int32_t v_at) {
    return ((int32_t)((uint32_t)(v_at) + (uint32_t)(3)));
}
GA_PORT_INLINE int32_t port_catalog_start(int32_t v_at) {
    return ((int32_t)((uint32_t)(v_at) + (uint32_t)(2)));
}
GA_PORT_INLINE bool port_catalog_suggest(int32_t v_group) {
    return (v_group == ((int32_t)-3));
}
GA_PORT_INLINE bool port_catalog_hidden(int32_t v_group) {
    return (v_group == ((int32_t)-2));
}
GA_PORT_INLINE bool port_catalog_recent(int32_t v_group) {
    return (v_group == ((int32_t)-1));
}
GA_PORT_INLINE int32_t port_catalog_newest(int32_t v_counts) {
    return ((int32_t)((uint32_t)(v_counts) + (uint32_t)(4)));
}
GA_PORT_INLINE int32_t port_catalog_recent_count(int32_t v_counts) {
    return ((int32_t)((uint32_t)(v_counts) + (uint32_t)(1)));
}
GA_PORT_INLINE int32_t port_catalog_heading_count(int32_t v_counts) {
    return ((int32_t)((uint32_t)(v_counts) + (uint32_t)(2)));
}
GA_PORT_INLINE int32_t port_catalog_offer_count(int32_t v_counts) {
    return ((int32_t)((uint32_t)(v_counts) + (uint32_t)(3)));
}
GA_PORT_INLINE bool port_coating_clay(int32_t v_mode) {
    return (v_mode == ((int32_t)12));
}
GA_PORT_INLINE float port_coating_quarter(float v_w) {
    return (v_w * 0x1.0p-2f);
}
GA_PORT_INLINE float port_coating_span(float v_w, float v_x, float v_h, float v_y) {
    return (((v_w * fabsf(v_x)) + (v_h * fabsf(v_y))) * 0x1.0p-1f);
}
GA_PORT_INLINE float port_coating_center_x(float v_w) {
    return (v_w * 0x1.0p-1f);
}
GA_PORT_INLINE float port_coating_center_y(float v_h) {
    return (v_h * 0x1.0p-1f);
}
GA_PORT_INLINE float port_coating_start_x(float v_xx, float v_x, float v_span) {
    return (v_xx - (v_x * v_span));
}
GA_PORT_INLINE float port_coating_start_y(float v_yy, float v_y, float v_span) {
    return (v_yy - (v_y * v_span));
}
GA_PORT_INLINE float port_coating_end_x(float v_xx, float v_x, float v_span) {
    return (v_xx + (v_x * v_span));
}
GA_PORT_INLINE float port_coating_end_y(float v_yy, float v_y, float v_span) {
    return (v_yy + (v_y * v_span));
}
GA_PORT_INLINE float port_coating_spacing(float v_w, float v_h) {
    return (gp_fmin(v_w, v_h) / 0x1.8p3f);
}
GA_PORT_INLINE bool port_coating_layer(int32_t v_i) {
    return (v_i < 3);
}
GA_PORT_INLINE float port_coating_pad(int32_t v_i, float v_step) {
    return ((v_i + 0x1.0p-1f) * v_step);
}
GA_PORT_INLINE float port_coating_right(float v_w, float v_pad) {
    return (v_w - v_pad);
}
GA_PORT_INLINE float port_coating_bottom(float v_h, float v_pad) {
    return (v_h - v_pad);
}
GA_PORT_INLINE bool port_edit_failed(int32_t v_result) {
    return (v_result < 0);
}
GA_PORT_INLINE int32_t port_edit_count(int32_t v_result) {
    return (v_result & 15);
}
GA_PORT_INLINE bool port_edit_changed(int32_t v_result) {
    return ((v_result & ((int32_t)((uint32_t)(1) << ((16) & 31)))) != 0);
}
GA_PORT_INLINE int32_t port_edit_mask(int32_t v_result) {
    return (((int32_t)((uint32_t)(v_result) >> ((4) & 31))) & 4095);
}
GA_PORT_INLINE bool port_edit_in_limit(int32_t v_i) {
    return (v_i < ((int32_t)12));
}
GA_PORT_INLINE bool port_edit_available(int32_t v_mask, int32_t v_i) {
    return ((v_mask & ((int32_t)((uint32_t)(1) << ((v_i) & 31)))) == 0);
}
GA_PORT_INLINE bool port_edit_selected(int32_t v_i, int32_t v_count) {
    return (v_i < v_count);
}
GA_PORT_INLINE bool port_edit_separator(int32_t v_i, int32_t v_count) {
    return (v_i == v_count);
}
GA_PORT_INLINE bool port_edit_has_previous(int32_t v_index) {
    return (v_index > 0);
}
GA_PORT_INLINE bool port_edit_has_next(int32_t v_index, int32_t v_count) {
    return (((int32_t)((uint32_t)(v_index) + (uint32_t)(1))) < v_count);
}
GA_PORT_INLINE int32_t port_edit_previous(int32_t v_index) {
    return ((int32_t)((uint32_t)(v_index) - (uint32_t)(1)));
}
GA_PORT_INLINE int32_t port_edit_next(int32_t v_index) {
    return ((int32_t)((uint32_t)(v_index) + (uint32_t)(1)));
}
GA_PORT_INLINE bool port_preview_is_control(int32_t v_id) {
    return (v_id == 12);
}
GA_PORT_INLINE bool port_preview_is_first_page(int32_t v_id, int32_t v_page) {
    return ((v_id == 13) && (v_page == 0));
}
GA_PORT_INLINE int32_t port_preview_left(float v_x) {
    return gp_cast(v_x);
}
GA_PORT_INLINE int32_t port_preview_top(float v_y) {
    return gp_cast(v_y);
}
GA_PORT_INLINE int32_t port_preview_right(float v_right) {
    return gp_cast(v_right);
}
GA_PORT_INLINE int32_t port_preview_bottom(float v_bottom) {
    return gp_cast(v_bottom);
}
GA_PORT_INLINE bool port_preview_title(int32_t v_op) {
    return (v_op == ((int32_t)3));
}
GA_PORT_INLINE int32_t port_control_level_angle(int32_t v_n) {
    return ((int32_t)((uint32_t)(3) * (uint32_t)(v_n)));
}
GA_PORT_INLINE float port_control_level_radius(int32_t v_n) {
    return (0x1.266666p2f - (0x1.47ae14p-5f * v_n));
}
GA_PORT_INLINE float port_control_level_y(int32_t v_n) {
    return (3 + (((int32_t)((uint32_t)(15) * (uint32_t)(v_n))) / 0x1.9p6f));
}
GA_PORT_INLINE int32_t port_control_music_changes(int32_t v_changed) {
    return (v_changed & (((((int32_t)2048) | ((int32_t)16384)) | ((int32_t)4096)) | ((int32_t)8192)));
}
GA_PORT_INLINE bool port_battery_changed(int32_t v_changed) {
    return ((v_changed & ((int32_t)256)) != 0);
}
GA_PORT_INLINE int32_t port_battery_level(int32_t v_battery) {
    return gp_max(0, v_battery);
}
GA_PORT_INLINE bool port_skip_timeout(int32_t v_changed) {
    return ((v_changed & ((int32_t)512)) == 0);
}
GA_PORT_INLINE bool port_uses_seconds(int32_t v_sec) {
    return (v_sec < 60);
}
GA_PORT_INLINE int32_t port_timeout_minutes(int32_t v_sec) {
    return (v_sec / 60);
}
GA_PORT_INLINE bool port_valid_signal_bar(int32_t v_i) {
    return (v_i < 4);
}
GA_PORT_INLINE bool port_signal_bar_lit(int32_t v_active, int32_t v_i, int32_t v_reception) {
    return (((v_active & 1) == 0) && (v_i < v_reception));
}
GA_PORT_INLINE bool port_airplane_changed(int32_t v_changed) {
    return ((v_changed & 1) != 0);
}
GA_PORT_INLINE bool port_airplane_active(int32_t v_active) {
    return ((v_active & 1) != 0);
}
GA_PORT_INLINE bool port_wifi_changed(int32_t v_changed) {
    return ((v_changed & 2) != 0);
}
GA_PORT_INLINE bool port_wifi_active(int32_t v_active) {
    return ((v_active & 2) != 0);
}
GA_PORT_INLINE bool port_lock_changed(int32_t v_changed) {
    return ((v_changed & ((int32_t)64)) != 0);
}
GA_PORT_INLINE bool port_lock_active(int32_t v_active) {
    return ((v_active & ((int32_t)64)) != 0);
}
GA_PORT_INLINE bool port_mute_changed(int32_t v_changed) {
    return ((v_changed & ((int32_t)128)) != 0);
}
GA_PORT_INLINE bool port_mute_active(int32_t v_active) {
    return ((v_active & ((int32_t)128)) != 0);
}
GA_PORT_INLINE bool port_update_battery(int32_t v_changed, int32_t v_battery) {
    return (((v_changed & ((int32_t)256)) != 0) && (v_battery >= 0));
}
GA_PORT_INLINE bool port_low_battery(int32_t v_battery) {
    return (v_battery <= 15);
}
GA_PORT_INLINE bool port_skip_radio(int32_t v_changed, int32_t v_i) {
    return ((v_changed & ((int32_t)((uint32_t)(1) << ((v_i) & 31)))) == 0);
}
GA_PORT_INLINE bool port_radio_active(int32_t v_active, int32_t v_i) {
    return ((v_active & ((int32_t)((uint32_t)(1) << ((v_i) & 31)))) != 0);
}
GA_PORT_INLINE bool port_skip_playback(int32_t v_changed) {
    return ((v_changed & ((int32_t)1024)) == 0);
}
GA_PORT_INLINE bool port_pending_progress(int32_t v_pending) {
    return ((v_pending & ((int32_t)2048)) != 0);
}
GA_PORT_INLINE bool port_pending_clock(int32_t v_pending) {
    return ((v_pending & ((int32_t)16384)) != 0);
}
GA_PORT_INLINE bool port_pending_elapsed(int32_t v_pending) {
    return ((v_pending & ((int32_t)4096)) != 0);
}
GA_PORT_INLINE bool port_pending_remaining(int32_t v_pending) {
    return ((v_pending & ((int32_t)8192)) != 0);
}
GA_PORT_INLINE int32_t port_control_slider_tint(bool v_sound) {
    return (v_sound ? -10169601 : -10742);
}
GA_PORT_INLINE int32_t port_control_brightness(int32_t v_n) {
    return (((int32_t)((uint32_t)(v_n) * (uint32_t)(255))) / 100);
}
GA_PORT_INLINE bool port_control_has_page(int32_t v_i) {
    return (v_i < 3);
}
GA_PORT_INLINE float port_control_dot_alpha(int32_t v_i, int32_t v_n) {
    return ((v_i == v_n) ? 1 : 0x1.0p-1f);
}
GA_PORT_INLINE float port_control_dot_scale(int32_t v_i, int32_t v_n) {
    return ((v_i == v_n) ? 0x1.8p0f : 1);
}
GA_PORT_INLINE bool port_control_selected(int32_t v_i, int32_t v_n) {
    return (v_i == v_n);
}
GA_PORT_INLINE int32_t port_control_page_accessibility(int32_t v_i, int32_t v_n) {
    return ((v_i == v_n) ? ((int32_t)0) : ((int32_t)4));
}
GA_PORT_INLINE int32_t port_customize_color(bool v_selected) {
    return (v_selected ? -14529464 : ((int32_t)-13947076));
}
GA_PORT_INLINE int32_t port_customize_index(int32_t v_start, int32_t v_i) {
    return ((int32_t)((uint32_t)(v_start) + (uint32_t)(v_i)));
}
GA_PORT_INLINE int32_t port_customize_gap(int32_t v_count, int32_t v_used) {
    return ((int32_t)((uint32_t)(v_count) - (uint32_t)(v_used)));
}
GA_PORT_INLINE bool port_customize_selected(int32_t v_i, int32_t v_selected) {
    return (v_i == v_selected);
}
GA_PORT_INLINE int32_t port_customize_tile_color(int32_t v_i, int32_t v_selected) {
    return ((v_i == v_selected) ? -14529464 : ((int32_t)-13947076));
}
GA_PORT_INLINE int32_t port_folder_gap_words(int32_t v_pages, int32_t v_pageSize) {
    return ((int32_t)((uint32_t)(((int32_t)((uint32_t)(gp_min(v_pages, 3)) * (uint32_t)(v_pageSize)))) * (uint32_t)(((int32_t)5))));
}
GA_PORT_INLINE int32_t port_folder_panel_background(bool v_darkPanel) {
    return (v_darkPanel ? -1489356223 : -839321348);
}
GA_PORT_INLINE int32_t port_folder_strip_width(int32_t v_width, int32_t v_pages) {
    return ((int32_t)((uint32_t)(v_width) * (uint32_t)(v_pages)));
}
GA_PORT_INLINE bool port_folder_has_pages(int32_t v_pages) {
    return (v_pages > 1);
}
GA_PORT_INLINE int32_t port_folder_initial_offset(int32_t v_initial, int32_t v_width) {
    return ((int32_t)((uint32_t)(v_initial) * (uint32_t)(v_width)));
}
GA_PORT_INLINE int32_t port_folder_visible_page(int32_t v_current, int32_t v_firstPage) {
    return ((int32_t)((uint32_t)(v_current) - (uint32_t)(v_firstPage)));
}
GA_PORT_INLINE bool port_folder_is_mini(int32_t v_i) {
    return (v_i < ((int32_t)9));
}
GA_PORT_INLINE int32_t port_folder_mini_index(int32_t v_i) {
    return ((int32_t)((uint32_t)(v_i) * (uint32_t)(6)));
}
GA_PORT_INLINE bool port_folder_after_minis(int32_t v_i) {
    return (v_i >= ((int32_t)9));
}
GA_PORT_INLINE int32_t port_folder_tile_index(int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)5)) + (uint32_t)(((int32_t)((uint32_t)(v_i) * (uint32_t)(4))))));
}
GA_PORT_INLINE int32_t port_folder_tile_target(bool v_open, int32_t v_offset) {
    return (v_open ? ((int32_t)47) : v_offset);
}
GA_PORT_INLINE int32_t port_folder_panel_target(bool v_open) {
    return (v_open ? ((int32_t)47) : ((int32_t)0));
}
GA_PORT_INLINE int32_t port_folder_items_left(int32_t v_limit, int32_t v_index) {
    return ((int32_t)((uint32_t)(v_limit) - (uint32_t)(v_index)));
}
GA_PORT_INLINE int32_t port_folder_label_shadow(bool v_darkPanel) {
    return (v_darkPanel ? -939524096 : -587202561);
}
GA_PORT_INLINE int32_t port_folder_pose_words(int32_t v_pageSize) {
    return ((int32_t)((uint32_t)(v_pageSize) * (uint32_t)(((int32_t)((uint32_t)(((int32_t)3)) + (uint32_t)(((int32_t)6)))))));
}
GA_PORT_INLINE int32_t port_folder_page_start(int32_t v_current, int32_t v_pageSize) {
    return ((int32_t)((uint32_t)(v_current) * (uint32_t)(v_pageSize)));
}
GA_PORT_INLINE int32_t port_folder_next_page(int32_t v_current) {
    return ((int32_t)((uint32_t)(v_current) + (uint32_t)(1)));
}
GA_PORT_INLINE int32_t port_folder_dot_color(bool v_darkPanel) {
    return (v_darkPanel ? -1 : -16777216);
}
GA_PORT_INLINE int32_t port_folder_scroll_origin(int32_t v_current, int32_t v_width) {
    return ((int32_t)((uint32_t)(v_current) * (uint32_t)(v_width)));
}
GA_PORT_INLINE float port_folder_min_touch(int32_t v_width) {
    return (((int32_t)(0u - (uint32_t)(v_width))) / 0x1.0p1f);
}
GA_PORT_INLINE float port_folder_max_touch(int32_t v_width) {
    return (0x1.8p0f * v_width);
}
GA_PORT_INLINE int32_t port_gallery_decode_size(bool v_small, int32_t v_tile) {
    return (v_small ? v_tile : 2048);
}
GA_PORT_INLINE bool port_gallery_thumbnail(bool v_small, int32_t v_SDK_INT) {
    return (v_small && (v_SDK_INT >= 29));
}
GA_PORT_INLINE bool port_gallery_image_decoder(int32_t v_SDK_INT) {
    return (v_SDK_INT >= 28);
}
GA_PORT_INLINE int32_t port_glass_folder_flag(bool v_folder) {
    return (v_folder ? 2 : 0);
}
GA_PORT_INLINE int32_t port_pane_opaque_fill(int32_t v_fill) {
    return (v_fill | -16777216);
}
GA_PORT_INLINE float port_pane_left(int32_t v_pad, float v_k, int32_t v_x) {
    return (v_pad - (v_k * v_x));
}
GA_PORT_INLINE float port_pane_top(int32_t v_pad, float v_k, int32_t v_y) {
    return (v_pad - (v_k * v_y));
}
GA_PORT_INLINE int32_t port_pane_pad(int32_t v_pad) {
    return ((int32_t)((uint32_t)(2) * (uint32_t)(v_pad)));
}
GA_PORT_INLINE float port_pane_width(float v_k, int32_t v_fullW) {
    return (v_k * v_fullW);
}
GA_PORT_INLINE float port_pane_height(float v_k, int32_t v_fullH) {
    return (v_k * v_fullH);
}
GA_PORT_INLINE float port_pane_radius(float v_k, float v_radius) {
    return (v_k * v_radius);
}
GA_PORT_INLINE float port_pane_dest_width(int32_t v_w) {
    return ((float)(v_w));
}
GA_PORT_INLINE float port_pane_dest_height(int32_t v_height) {
    return ((float)(v_height));
}
GA_PORT_INLINE int32_t port_dp(float v_v, float v_density) {
    return gp_round((v_v * v_density));
}
GA_PORT_INLINE float port_sheet_dim(bool v_floating) {
    return (v_floating ? 0x1.ae147ap-2f : 0x1.0a3d7p-2f);
}
GA_PORT_INLINE bool port_sheet_framed(bool v_floating) {
    return (!(v_floating));
}
GA_PORT_INLINE int32_t port_sheet_height(bool v_tall) {
    return (v_tall ? -1 : -2);
}
GA_PORT_INLINE bool port_menu_has_owner(int32_t v_owner) {
    return (v_owner >= 0);
}
GA_PORT_INLINE bool port_menu_missing(int32_t v_pos) {
    return (v_pos < 0);
}
GA_PORT_INLINE bool port_menu_placed(int32_t v_pos) {
    return (v_pos >= 0);
}
GA_PORT_INLINE int32_t port_appearance_scale_index(int32_t v_percent) {
    return ((int32_t)((uint32_t)((v_percent / 10)) - (uint32_t)(8)));
}
GA_PORT_INLINE int32_t port_appearance_scale(int32_t v_i) {
    return ((int32_t)((uint32_t)(80) + (uint32_t)(((int32_t)((uint32_t)(v_i) * (uint32_t)(10))))));
}
GA_PORT_INLINE int32_t port_appearance_column_index(int32_t v_columns) {
    return ((v_columns == 0) ? 0 : ((int32_t)((uint32_t)(v_columns) - (uint32_t)(3))));
}
GA_PORT_INLINE int32_t port_appearance_columns(int32_t v_i) {
    return ((v_i == 0) ? 0 : ((int32_t)((uint32_t)(v_i) + (uint32_t)(3))));
}
GA_PORT_INLINE bool port_rim_empty(int32_t v_w, int32_t v_h) {
    return ((v_w < 1) || (v_h < 1));
}
GA_PORT_INLINE int32_t port_rim_width(int32_t v_w, float v_k) {
    return gp_max(1, gp_round((v_w * v_k)));
}
GA_PORT_INLINE int32_t port_rim_height(int32_t v_h, float v_k) {
    return gp_max(1, gp_round((v_h * v_k)));
}
GA_PORT_INLINE float port_rim_radius(float v_r, float v_k) {
    return (v_r * v_k);
}
GA_PORT_INLINE float port_rim_density(float v_d, float v_k) {
    return (v_d * v_k);
}
GA_PORT_INLINE int32_t port_library_coverage_words(int32_t v_slots) {
    return ((int32_t)((uint32_t)(16) * (uint32_t)(v_slots)));
}
GA_PORT_INLINE bool port_library_needs_space(int32_t v_needed, int32_t v_capacity) {
    return (v_needed > v_capacity);
}
GA_PORT_INLINE int32_t port_library_float_count(bool v_legacy, int32_t v_capacity) {
    return ((int32_t)((uint32_t)((v_legacy ? 2 : ((int32_t)338))) * (uint32_t)(v_capacity)));
}
GA_PORT_INLINE int32_t port_library_index_count(int32_t v_capacity) {
    return ((int32_t)((uint32_t)(((int32_t)864)) * (uint32_t)(v_capacity)));
}
GA_PORT_INLINE int32_t port_library_rect_words(int32_t v_size) {
    return ((int32_t)((uint32_t)(((int32_t)6)) + (uint32_t)(((int32_t)((uint32_t)(4) * (uint32_t)(v_size))))));
}
GA_PORT_INLINE int32_t port_library_group_count(int32_t v_direct, int32_t v_minis) {
    return ((int32_t)((uint32_t)(v_direct) + (uint32_t)(((v_minis > 0) ? 1 : 0))));
}
GA_PORT_INLINE int32_t port_library_group_items(int32_t v_i, int32_t v_direct, int32_t v_minis) {
    return ((v_i == v_direct) ? v_minis : 1);
}
GA_PORT_INLINE bool port_library_on_right(int32_t v_i) {
    return ((v_i % 2) == 1);
}
GA_PORT_INLINE bool port_library_lower_row(int32_t v_i) {
    return (v_i >= 2);
}
GA_PORT_INLINE int32_t port_library_mini_column(int32_t v_j) {
    return ((int32_t)((uint32_t)(((int32_t)2)) + (uint32_t)((v_j % 2))));
}
GA_PORT_INLINE int32_t port_library_mini_row(int32_t v_j) {
    return ((int32_t)((uint32_t)(((int32_t)2)) + (uint32_t)((v_j / 2))));
}
GA_PORT_INLINE int32_t port_library_mini_index(int32_t v_j, int32_t v_direct) {
    return ((int32_t)((uint32_t)(v_j) + (uint32_t)(v_direct)));
}
GA_PORT_INLINE int32_t port_library_row_index(int32_t v_i, int32_t v_columns) {
    return ((int32_t)((uint32_t)(((int32_t)((uint32_t)(v_i) - (uint32_t)(1)))) * (uint32_t)(v_columns)));
}
GA_PORT_INLINE float port_library_opposite_center(int32_t v_width, float v_center) {
    return (v_width - v_center);
}
GA_PORT_INLINE float port_library_midpoint(int32_t v_height) {
    return (v_height * 0x1.0p-1f);
}
GA_PORT_INLINE float port_library_button_inset(float v_radius) {
    return (v_radius * 0x1.70a3d8p-2f);
}
GA_PORT_INLINE float port_library_button_left(float v_x, float v_d) {
    return (v_x - v_d);
}
GA_PORT_INLINE float port_library_button_top(float v_y, float v_d) {
    return (v_y - v_d);
}
GA_PORT_INLINE float port_library_button_right(float v_x, float v_d) {
    return (v_x + v_d);
}
GA_PORT_INLINE float port_library_button_bottom(float v_y, float v_d) {
    return (v_y + v_d);
}
GA_PORT_INLINE float port_library_button_stroke(float v_radius) {
    return (v_radius * 0x1.99999ap-3f);
}
GA_PORT_INLINE int32_t port_library_index_width(int32_t v_widest, int32_t v_gutter) {
    return ((int32_t)((uint32_t)(v_widest) + (uint32_t)(v_gutter)));
}
GA_PORT_INLINE float port_library_index_left_center(int32_t v_gutter, int32_t v_widest) {
    return (v_gutter + (v_widest / 0x1.0p1f));
}
GA_PORT_INLINE float port_library_index_right_center(int32_t v_widest) {
    return (v_widest / 0x1.0p1f);
}
GA_PORT_INLINE int32_t port_library_index_baseline(int32_t v_i, int32_t v_pitch, int32_t v_ascent) {
    return ((int32_t)((uint32_t)(((int32_t)((uint32_t)(v_i) * (uint32_t)(v_pitch)))) + (uint32_t)(v_ascent)));
}
GA_PORT_INLINE int32_t port_lock_indicator_value(bool v_on) {
    return (v_on ? 1 : 0);
}
GA_PORT_INLINE int32_t port_lock_indicator_alpha(bool v_on) {
    return (v_on ? 255 : 0);
}
GA_PORT_INLINE int32_t port_lock_indicator_ink(bool v_on) {
    return (v_on ? ((int32_t)-16745729) : -2138338421);
}
GA_PORT_INLINE int32_t port_lock_indicator_radius(bool v_on) {
    return (v_on ? 10 : 9);
}
GA_PORT_INLINE bool port_lock_first(int32_t v_i) {
    return ((v_i & ((int32_t)1)) != 0);
}
GA_PORT_INLINE bool port_lock_last(int32_t v_i) {
    return ((v_i & ((int32_t)2)) != 0);
}
GA_PORT_INLINE int32_t port_lock_button(bool v_primary, bool v_dark) {
    return (v_primary ? ((int32_t)-16745729) : (v_dark ? 452984831 : 301989888));
}
GA_PORT_INLINE int32_t port_lock_glass(bool v_dark) {
    return (v_dark ? 352321535 : -1711276033);
}
GA_PORT_INLINE int32_t port_lock_stroke(bool v_dark) {
    return (v_dark ? 872415231 : 1308622847);
}
GA_PORT_INLINE int32_t port_lock_select_offset(bool v_select) {
    return (v_select ? 0 : 68);
}
GA_PORT_INLINE int32_t port_lock_header(int32_t v_flags) {
    return (((v_flags & ((int32_t)4)) != 0) ? ((int32_t)0) : ((int32_t)8));
}
GA_PORT_INLINE bool port_lock_recommended(int32_t v_flags) {
    return ((v_flags & ((int32_t)8)) != 0);
}
GA_PORT_INLINE int32_t port_lock_header_gap(int32_t v_flags, int32_t v_radius) {
    return (((v_flags & ((int32_t)16)) == 0) ? 0 : v_radius);
}
GA_PORT_INLINE int32_t port_lock_corners(int32_t v_flags) {
    return (v_flags & (((int32_t)1) | ((int32_t)2)));
}
GA_PORT_INLINE int32_t port_lock_divider(int32_t v_flags) {
    return (((v_flags & ((int32_t)2)) != 0) ? ((int32_t)8) : ((int32_t)0));
}
GA_PORT_INLINE int32_t port_lock_indication(bool v_on, bool v_dark, int32_t v_card) {
    return (v_on ? (v_dark ? -13158601 : -1184275) : v_card);
}
GA_PORT_INLINE int32_t port_lock_scrim(bool v_confirm) {
    return (v_confirm ? 1711276032 : 1409286144);
}
GA_PORT_INLINE int32_t port_lock_inset(bool v_confirm) {
    return (v_confirm ? 32 : 16);
}
GA_PORT_INLINE int32_t port_lock_radius(bool v_confirm) {
    return (v_confirm ? 36 : 24);
}
GA_PORT_INLINE int32_t port_lock_fill(bool v_dark) {
    return (v_dark ? -232249304 : -218103809);
}
GA_PORT_INLINE int32_t port_lock_outline(bool v_dark) {
    return (v_dark ? 872415231 : 1895825407);
}
GA_PORT_INLINE int32_t port_lock_nav_ink(bool v_current, int32_t v_ink) {
    return (v_current ? ((int32_t)-16745729) : v_ink);
}
GA_PORT_INLINE int32_t port_lock_nav_line(bool v_current, int32_t v_line) {
    return (v_current ? v_line : 0);
}
GA_PORT_INLINE int32_t port_lock_nav_fill(bool v_dark) {
    return (v_dark ? -1725882079 : -1711276033);
}
GA_PORT_INLINE int32_t port_lock_mark_end(int32_t v_id) {
    return ((int32_t)((uint32_t)(v_id) + (uint32_t)(1)));
}
GA_PORT_INLINE bool port_lock_mark_valid(int32_t v_i, int32_t v_end) {
    return (v_i < v_end);
}
GA_PORT_INLINE int32_t port_lock_mark_arg1(int32_t v_i) {
    return ((int32_t)((uint32_t)(v_i) + (uint32_t)(1)));
}
GA_PORT_INLINE int32_t port_lock_mark_arg2(int32_t v_i) {
    return ((int32_t)((uint32_t)(v_i) + (uint32_t)(2)));
}
GA_PORT_INLINE int32_t port_lock_mark_arg3(int32_t v_i) {
    return ((int32_t)((uint32_t)(v_i) + (uint32_t)(3)));
}
GA_PORT_INLINE int32_t port_lock_mark_arg4(int32_t v_i) {
    return ((int32_t)((uint32_t)(v_i) + (uint32_t)(4)));
}
GA_PORT_INLINE int32_t port_lock_mark_arg5(int32_t v_i) {
    return ((int32_t)((uint32_t)(v_i) + (uint32_t)(5)));
}
GA_PORT_INLINE bool port_lock_dot(int32_t v_op, int32_t v_i, int32_t v_start, bool v_enlarge) {
    return ((v_op == ((int32_t)4)) && ((v_i == v_start) || v_enlarge));
}
GA_PORT_INLINE bool port_lock_nonrect(int32_t v_op) {
    return (v_op != ((int32_t)2));
}
GA_PORT_INLINE bool port_lock_white_rect(int32_t v_op) {
    return (v_op == ((int32_t)6));
}
GA_PORT_INLINE bool port_lock_filled(int32_t v_op) {
    return (v_op == ((int32_t)5));
}
GA_PORT_INLINE int32_t port_panel_tint(int32_t v_kind) {
    return ((v_kind == ((int32_t)2)) ? ((int32_t)-1728053248) : 1711276032);
}
GA_PORT_INLINE bool port_panel_new_touch(int32_t v_event) {
    return ((v_event == ((int32_t)0)) || (v_event == ((int32_t)1)));
}
GA_PORT_INLINE bool port_panel_move(int32_t v_event) {
    return (v_event == ((int32_t)2));
}
GA_PORT_INLINE bool port_panel_draw(int32_t v_action) {
    return (((v_action == ((int32_t)4)) || (v_action == ((int32_t)3))) || (v_action == ((int32_t)5)));
}
GA_PORT_INLINE bool port_panel_covered(bool v_sampled, int32_t v_frameFlags) {
    return (v_sampled && ((v_frameFlags & ((int32_t)512)) != 0));
}
GA_PORT_INLINE bool port_panel_sample(bool v_sampled, bool v_covered) {
    return (v_sampled && (!(v_covered)));
}
GA_PORT_INLINE int32_t port_settings_divider(bool v_icon) {
    return (v_icon ? 70 : 16);
}
GA_PORT_INLINE float port_settings_image_radius(bool v_large) {
    return ((v_large ? 56 : 34) * 0x1.d70a3ep-3f);
}
GA_PORT_INLINE int32_t port_settings_item_inset(bool v_hero) {
    return (v_hero ? 12 : 20);
}
GA_PORT_INLINE int32_t port_settings_item_size(bool v_hero) {
    return (v_hero ? 18 : 16);
}
GA_PORT_INLINE float port_sky_inset(float v_skyExtra, int32_t v_height) {
    return ((v_skyExtra * v_height) * 0x1.0p-1f);
}
GA_PORT_INLINE float port_sky_start(float v_skyLeft, int32_t v_width) {
    return (v_skyLeft * v_width);
}
GA_PORT_INLINE float port_sky_top(float v_extra) {
    return (-(v_extra));
}
GA_PORT_INLINE float port_sky_end(float v_skyLeft, float v_skyExtra, int32_t v_width) {
    return (((1 + v_skyLeft) + v_skyExtra) * v_width);
}
GA_PORT_INLINE float port_sky_bottom(int32_t v_height, float v_extra) {
    return (v_height + v_extra);
}
GA_PORT_INLINE float port_dial_bold_weight(bool v_icon) {
    return (v_icon ? 0x1.a9fbe8p-7f : 0x1.26e978p-6f);
}
GA_PORT_INLINE float port_dial_light_weight(bool v_icon) {
    return (v_icon ? 0x1.0624dep-7f : 0x1.26e978p-6f);
}
GA_PORT_INLINE int32_t port_dial_number_step(bool v_icon) {
    return (v_icon ? 3 : 1);
}
GA_PORT_INLINE bool port_dial_valid_number(int32_t v_i) {
    return (v_i <= 12);
}
GA_PORT_INLINE int32_t port_dial_number_x(int32_t v_i) {
    return ((int32_t)((uint32_t)(240) + (uint32_t)(((int32_t)((uint32_t)(((int32_t)((uint32_t)(v_i) - (uint32_t)(1)))) * (uint32_t)(2))))));
}
GA_PORT_INLINE int32_t port_dial_number_y(int32_t v_index) {
    return ((int32_t)((uint32_t)(v_index) + (uint32_t)(1)));
}
GA_PORT_INLINE float port_dial_text_size(bool v_icon, float v_scale) {
    return ((v_icon ? 0x1.1cac08p-3f : 0x1.c28f5cp-3f) * v_scale);
}
GA_PORT_INLINE bool port_is_weekday_index(int32_t v_i) {
    return (v_i < 7);
}
GA_PORT_INLINE int32_t port_weekday_x(int32_t v_i) {
    return ((int32_t)((uint32_t)(2) * (uint32_t)(v_i)));
}
GA_PORT_INLINE int32_t port_weekday_y(int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)((uint32_t)(2) * (uint32_t)(v_i)))) + (uint32_t)(1)));
}
GA_PORT_INLINE int32_t port_weekday_color(int32_t v_i, int32_t v_weekend, int32_t v_ink) {
    return ((v_i >= 5) ? v_weekend : v_ink);
}
GA_PORT_INLINE bool port_is_month_day(int32_t v_i, int32_t v_monthDays) {
    return (v_i <= v_monthDays);
}
GA_PORT_INLINE int32_t port_date_label(int32_t v_i) {
    return ((int32_t)((uint32_t)(2) + (uint32_t)(v_i)));
}
GA_PORT_INLINE int32_t port_date_position(int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)((uint32_t)(v_i) + (uint32_t)(6)))) * (uint32_t)(2)));
}
GA_PORT_INLINE int32_t port_date_y(int32_t v_index) {
    return ((int32_t)((uint32_t)(v_index) + (uint32_t)(1)));
}
GA_PORT_INLINE bool port_is_today(int32_t v_role) {
    return (v_role == 2);
}
GA_PORT_INLINE int32_t port_date_ink(int32_t v_role, int32_t v_weekend, int32_t v_ink) {
    return ((v_role == 1) ? v_weekend : v_ink);
}
GA_PORT_INLINE bool port_invalid_scene(int32_t v_w, int32_t v_h, int32_t v_backdropWidth, int32_t v_backdropHeight) {
    return ((((v_w < 1) || (v_h < 1)) || (v_backdropWidth < 1)) || (v_backdropHeight < 1));
}
GA_PORT_INLINE float port_scene_x_scale(int32_t v_backdropWidth, int32_t v_w) {
    return (((float)(v_backdropWidth)) / v_w);
}
GA_PORT_INLINE float port_scene_y_scale(int32_t v_backdropHeight, int32_t v_h) {
    return (((float)(v_backdropHeight)) / v_h);
}
GA_PORT_INLINE bool port_scene_has_travel(float v_skyExtra) {
    return (v_skyExtra > 0);
}
GA_PORT_INLINE bool port_scene_command(int32_t v_i, int32_t v_commandCount) {
    return (v_i < v_commandCount);
}
GA_PORT_INLINE bool port_scene_culled(float v_x, float v_size, int32_t v_w, float v_y, int32_t v_h) {
    return ((((((v_x + v_size) <= 0) || (v_x >= v_w)) || ((v_y + v_size) <= 0)) || (v_y >= v_h)) || (v_size <= 0));
}
GA_PORT_INLINE bool port_scene_item(int32_t v_kind, int32_t v_slot) {
    return ((v_kind == 1) && (v_slot >= 0));
}
GA_PORT_INLINE bool port_scene_widget(int32_t v_kind) {
    return ((v_kind == 3) || (v_kind == 4));
}
GA_PORT_INLINE int32_t port_scene_widget_index(int32_t v_kind) {
    return ((int32_t)((uint32_t)(v_kind) - (uint32_t)(3)));
}
GA_PORT_INLINE float port_scene_widget_height(float v_size, float v_height) {
    return gp_fmin(v_size, v_height);
}
GA_PORT_INLINE bool port_texture_row(int32_t v_y, int32_t v_px) {
    return (v_y < v_px);
}
GA_PORT_INLINE int32_t port_texture_line_color(int32_t v_y) {
    return (((v_y % 6) == 0) ? 654311423 : 335544320);
}
GA_PORT_INLINE int32_t port_texture_next(int32_t v_y) {
    return ((int32_t)((uint32_t)(v_y) + (uint32_t)(1)));
}
GA_PORT_INLINE int32_t port_weather_inputs(int32_t v_n) {
    return ((int32_t)((uint32_t)(v_n) * (uint32_t)(((int32_t)166))));
}
GA_PORT_INLINE int32_t port_weather_times(int32_t v_n) {
    return ((int32_t)((uint32_t)(v_n) * (uint32_t)(((int32_t)34))));
}
GA_PORT_INLINE bool port_weather_kind_valid(int32_t v_kind) {
    return (v_kind >= 0);
}
GA_PORT_INLINE int32_t port_weather_kind_bit(int32_t v_kind) {
    return ((int32_t)((uint32_t)(1) << ((v_kind) & 31)));
}
GA_PORT_INLINE int32_t port_weather_input_offset(int32_t v_city) {
    return ((int32_t)((uint32_t)(v_city) * (uint32_t)(((int32_t)166))));
}
GA_PORT_INLINE int32_t port_weather_time_offset(int32_t v_city) {
    return ((int32_t)((uint32_t)(v_city) * (uint32_t)(((int32_t)34))));
}
GA_PORT_INLINE bool port_valid_forecast_hour(int32_t v_i) {
    return (v_i < ((int32_t)24));
}
GA_PORT_INLINE int32_t port_forecast_hour_row(int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)((uint32_t)(v_i) + (uint32_t)(1)))) * (uint32_t)(((int32_t)5))));
}
GA_PORT_INLINE int32_t port_forecast_hour(int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)4)) + (uint32_t)(v_i)));
}
GA_PORT_INLINE int32_t port_forecast_condition(int32_t v_k) {
    return ((int32_t)((uint32_t)(v_k) + (uint32_t)(2)));
}
GA_PORT_INLINE int32_t port_forecast_rain(int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)83)) + (uint32_t)(v_i)));
}
GA_PORT_INLINE int32_t port_forecast_temperature(int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)((uint32_t)(((int32_t)38)) + (uint32_t)(1)))) + (uint32_t)(v_i)));
}
GA_PORT_INLINE bool port_valid_forecast_day(int32_t v_i) {
    return (v_i < ((int32_t)10));
}
GA_PORT_INLINE int32_t port_forecast_day_row(int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)((uint32_t)(((int32_t)((uint32_t)(1) + (uint32_t)(((int32_t)24))))) + (uint32_t)(v_i)))) * (uint32_t)(((int32_t)5))));
}
GA_PORT_INLINE int32_t port_forecast_day(int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)28)) + (uint32_t)(v_i)));
}
GA_PORT_INLINE int32_t port_forecast_low(int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)63)) + (uint32_t)(v_i)));
}
GA_PORT_INLINE int32_t port_forecast_high(int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)73)) + (uint32_t)(v_i)));
}
GA_PORT_INLINE int32_t port_forecast_min_index(int32_t v_day) {
    return ((int32_t)((uint32_t)(4) + (uint32_t)(((int32_t)((uint32_t)(2) * (uint32_t)(v_day))))));
}
GA_PORT_INLINE int32_t port_forecast_max_index(int32_t v_day) {
    return ((int32_t)((uint32_t)(5) + (uint32_t)(((int32_t)((uint32_t)(2) * (uint32_t)(v_day))))));
}
GA_PORT_INLINE bool port_welcome_has_previous(int32_t v_page) {
    return (v_page > 0);
}
GA_PORT_INLINE int32_t port_welcome_previous(int32_t v_page) {
    return ((int32_t)((uint32_t)(v_page) - (uint32_t)(1)));
}
GA_PORT_INLINE int32_t port_welcome_next(int32_t v_page) {
    return ((int32_t)((uint32_t)(v_page) + (uint32_t)(1)));
}
GA_PORT_INLINE bool port_welcome_second(int32_t v_index) {
    return (v_index == 1);
}
GA_PORT_INLINE bool port_welcome_third(int32_t v_index) {
    return (v_index == 2);
}
GA_PORT_INLINE bool port_welcome_last_page(int32_t v_page) {
    return (v_page == 3);
}
GA_PORT_INLINE bool port_welcome_done(bool v_last, bool v_isHome) {
    return (v_last && v_isHome);
}
GA_PORT_INLINE bool port_welcome_primary_action(int32_t v_page, bool v_last, bool v_isHome) {
    return ((v_page == 3) || (v_last && (!(v_isHome))));
}
GA_PORT_INLINE bool port_welcome_selected(int32_t v_i, int32_t v_page) {
    return (v_i == v_page);
}
GA_PORT_INLINE int32_t port_widget_action_start(bool v_rail) {
    return (v_rail ? -1 : 0);
}
GA_PORT_INLINE int32_t port_widget_action_end(bool v_rail) {
    return (v_rail ? 0 : 1);
}
GA_PORT_INLINE int32_t port_widget_empty_visibility(bool v_any) {
    return (v_any ? ((int32_t)8) : ((int32_t)0));
}
GA_PORT_INLINE bool port_widget_remaining(int32_t v_left) {
    return (v_left > 0);
}
GA_PORT_INLINE int32_t port_widget_next(int32_t v_i) {
    return ((int32_t)((uint32_t)(v_i) + (uint32_t)(1)));
}
GA_PORT_INLINE bool port_widget_mask_present(int32_t v_bits) {
    return (v_bits != 0);
}
GA_PORT_INLINE int32_t port_widget_mask_predecessor(int32_t v_bits) {
    return ((int32_t)((uint32_t)(v_bits) - (uint32_t)(1)));
}
GA_PORT_INLINE int32_t port_widget_index(int32_t v_offset, int32_t v_bit) {
    return ((int32_t)((uint32_t)(v_offset) + (uint32_t)(v_bit)));
}
GA_PORT_INLINE int32_t port_widget_bit(int32_t v_bit) {
    return ((int32_t)((uint32_t)(1) << ((v_bit) & 31)));
}
GA_PORT_INLINE bool port_widget_same_mode(bool v_editing, bool v_enabled) {
    return (v_editing == v_enabled);
}
GA_PORT_INLINE int32_t port_widget_accessibility(bool v_enabled) {
    return (v_enabled ? ((int32_t)4) : ((int32_t)0));
}
GA_PORT_INLINE int32_t port_widget_focus(bool v_enabled) {
    return (v_enabled ? ((int32_t)393216) : ((int32_t)262144));
}
GA_PORT_INLINE int32_t port_widget_slot_bit(int32_t v_index) {
    return ((int32_t)((uint32_t)(1) << ((v_index) & 31)));
}
GA_PORT_INLINE bool port_widget_valid_slot(int32_t v_i) {
    return (v_i < 2);
}
GA_PORT_INLINE bool port_widget_slot_hidden(int32_t v_shown, int32_t v_i) {
    return ((v_shown & ((int32_t)((uint32_t)(1) << ((v_i) & 31)))) == 0);
}
GA_PORT_INLINE bool port_widget_size_dirty(int32_t v_dirty) {
    return ((v_dirty & ((int32_t)1)) != 0);
}
GA_PORT_INLINE int32_t port_offset_1(int32_t v_index) {
    return ((int32_t)((uint32_t)(v_index) + (uint32_t)(1)));
}
GA_PORT_INLINE int32_t port_offset_2(int32_t v_index) {
    return ((int32_t)((uint32_t)(v_index) + (uint32_t)(2)));
}
GA_PORT_INLINE int32_t port_offset_3(int32_t v_index) {
    return ((int32_t)((uint32_t)(v_index) + (uint32_t)(3)));
}
GA_PORT_INLINE int32_t port_offset_4(int32_t v_index) {
    return ((int32_t)((uint32_t)(v_index) + (uint32_t)(4)));
}
GA_PORT_INLINE int32_t port_offset_5(int32_t v_index) {
    return ((int32_t)((uint32_t)(v_index) + (uint32_t)(5)));
}
GA_PORT_INLINE int32_t port_offset_6(int32_t v_index) {
    return ((int32_t)((uint32_t)(v_index) + (uint32_t)(6)));
}
GA_PORT_INLINE int32_t port_offset_7(int32_t v_index) {
    return ((int32_t)((uint32_t)(v_index) + (uint32_t)(7)));
}
GA_PORT_INLINE int32_t port_offset_8(int32_t v_index) {
    return ((int32_t)((uint32_t)(v_index) + (uint32_t)(8)));
}
GA_PORT_INLINE int32_t port_offset_9(int32_t v_index) {
    return ((int32_t)((uint32_t)(v_index) + (uint32_t)(9)));
}
GA_PORT_INLINE int32_t port_offset_10(int32_t v_index) {
    return ((int32_t)((uint32_t)(v_index) + (uint32_t)(10)));
}
GA_PORT_INLINE int32_t port_offset_21(int32_t v_index) {
    return ((int32_t)((uint32_t)(v_index) + (uint32_t)(21)));
}
GA_PORT_INLINE int32_t port_offset_22(int32_t v_index) {
    return ((int32_t)((uint32_t)(v_index) + (uint32_t)(22)));
}
GA_PORT_INLINE int32_t port_artwork_resource_density(int32_t v_edge) {
    return ((v_edge > 144) ? 640 : 480);
}
GA_PORT_INLINE bool port_artwork_invalid_intrinsic(int32_t v_w, int32_t v_h) {
    return ((v_w <= 0) || (v_h <= 0));
}
GA_PORT_INLINE float port_artwork_source_scale(int32_t v_edge, int32_t v_w, int32_t v_h) {
    return (v_edge / ((float)(gp_max(v_w, v_h))));
}
GA_PORT_INLINE int32_t port_artwork_source_width(int32_t v_w, float v_scale) {
    return gp_max(1, gp_round((v_w * v_scale)));
}
GA_PORT_INLINE int32_t port_artwork_source_height(int32_t v_h, float v_scale) {
    return gp_max(1, gp_round((v_h * v_scale)));
}
GA_PORT_INLINE int32_t port_artwork_source_left(int32_t v_edge, int32_t v_w) {
    return (((int32_t)((uint32_t)(v_edge) - (uint32_t)(v_w))) / 2);
}
GA_PORT_INLINE int32_t port_artwork_source_top(int32_t v_edge, int32_t v_h) {
    return (((int32_t)((uint32_t)(v_edge) - (uint32_t)(v_h))) / 2);
}
GA_PORT_INLINE int32_t port_artwork_source_right(int32_t v_l, int32_t v_w) {
    return ((int32_t)((uint32_t)(v_l) + (uint32_t)(v_w)));
}
GA_PORT_INLINE int32_t port_artwork_source_bottom(int32_t v_t, int32_t v_h) {
    return ((int32_t)((uint32_t)(v_t) + (uint32_t)(v_h)));
}
GA_PORT_INLINE float port_artwork_layer_inset(int32_t v_edge) {
    return (v_edge * 0x1.0p-2f);
}
GA_PORT_INLINE float port_artwork_layer_left(float v_inset) {
    return (-(v_inset));
}
GA_PORT_INLINE float port_artwork_layer_top(float v_inset) {
    return (-(v_inset));
}
GA_PORT_INLINE float port_artwork_layer_right(int32_t v_edge, float v_inset) {
    return (v_edge + v_inset);
}
GA_PORT_INLINE float port_artwork_layer_bottom(int32_t v_edge, float v_inset) {
    return (v_edge + v_inset);
}
GA_PORT_INLINE float port_artwork_corner_radius(float v_e) {
    return (v_e * 0x1.322d0ep-2f);
}
GA_PORT_INLINE float port_artwork_corner_control(float v_e) {
    return (v_e * 0x1.78d4fep-4f);
}
GA_PORT_INLINE float port_artwork_top_end(float v_e, float v_r) {
    return (v_e - v_r);
}
GA_PORT_INLINE float port_artwork_top_control(float v_e, float v_k) {
    return (v_e - v_k);
}
GA_PORT_INLINE float port_artwork_right_end(float v_e, float v_r) {
    return (v_e - v_r);
}
GA_PORT_INLINE float port_artwork_right_control(float v_e, float v_k) {
    return (v_e - v_k);
}
GA_PORT_INLINE float port_artwork_bottom_control(float v_e, float v_k) {
    return (v_e - v_k);
}
GA_PORT_INLINE float port_artwork_bottom_start(float v_e, float v_r) {
    return (v_e - v_r);
}
GA_PORT_INLINE float port_artwork_left_control(float v_e, float v_k) {
    return (v_e - v_k);
}
GA_PORT_INLINE float port_artwork_left_start(float v_e, float v_r) {
    return (v_e - v_r);
}
GA_PORT_INLINE int32_t port_calculator_style_start(int32_t v_i) {
    return ((int32_t)((uint32_t)(v_i) * (uint32_t)(4)));
}
GA_PORT_INLINE int32_t port_calculator_measure_offset(int32_t v_i) {
    return ((int32_t)((uint32_t)(v_i) * (uint32_t)(4)));
}
GA_PORT_INLINE int32_t port_calculator_layout_offset(int32_t v_i) {
    return ((int32_t)((uint32_t)(4) * (uint32_t)(v_i)));
}
GA_PORT_INLINE bool port_catalog_invalid_plan(int32_t v_plan) {
    return (v_plan < 0);
}
GA_PORT_INLINE int32_t port_catalog_sheet_groups(int32_t v_plan) {
    return ((int32_t)((uint32_t)(v_plan) + (uint32_t)(((int32_t)0))));
}
GA_PORT_INLINE int32_t port_catalog_sheet_row(int32_t v_plan, int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)((uint32_t)(v_plan) + (uint32_t)(((int32_t)5))))) + (uint32_t)(((int32_t)((uint32_t)(((int32_t)3)) * (uint32_t)(v_i))))));
}
GA_PORT_INLINE int32_t port_catalog_sheet_length(int32_t v_at) {
    return ((int32_t)((uint32_t)(v_at) + (uint32_t)(((int32_t)2))));
}
GA_PORT_INLINE int32_t port_catalog_sheet_offset(int32_t v_at) {
    return ((int32_t)((uint32_t)(v_at) + (uint32_t)(((int32_t)1))));
}
GA_PORT_INLINE bool port_catalog_more_members(int32_t v_k, int32_t v_length) {
    return (v_k < v_length);
}
GA_PORT_INLINE int32_t port_catalog_member_index(int32_t v_offset, int32_t v_k) {
    return ((int32_t)((uint32_t)(v_offset) + (uint32_t)(v_k)));
}
GA_PORT_INLINE int32_t port_catalog_sheet_headings(int32_t v_plan) {
    return ((int32_t)((uint32_t)(v_plan) + (uint32_t)(((int32_t)1))));
}
GA_PORT_INLINE int32_t port_catalog_sheet_headings_end(int32_t v_plan) {
    return ((int32_t)((uint32_t)(v_plan) + (uint32_t)(((int32_t)2))));
}
GA_PORT_INLINE int32_t port_catalog_sheet_offer_count(int32_t v_plan) {
    return ((int32_t)((uint32_t)(v_plan) + (uint32_t)(((int32_t)4))));
}
GA_PORT_INLINE int32_t port_catalog_sheet_offers(int32_t v_plan) {
    return ((int32_t)((uint32_t)(v_plan) + (uint32_t)(((int32_t)3))));
}
GA_PORT_INLINE int32_t port_coating_texture_count(bool v_textures) {
    return (v_textures ? ((int32_t)14) : 0);
}
GA_PORT_INLINE bool port_coating_is_preset(int32_t v_i, int32_t v_n) {
    return (v_i < v_n);
}
GA_PORT_INLINE int32_t port_coating_saved_index(int32_t v_i, int32_t v_n) {
    return ((int32_t)((uint32_t)(v_i) - (uint32_t)(v_n)));
}
GA_PORT_INLINE int32_t port_coating_gallery_offset(int32_t v_i, int32_t v_prefix) {
    return ((int32_t)((uint32_t)(v_i) * (uint32_t)(v_prefix)));
}
GA_PORT_INLINE int32_t port_coating_page_words(int32_t v_count) {
    return ((int32_t)((uint32_t)(((int32_t)31)) * (uint32_t)(v_count)));
}
GA_PORT_INLINE int32_t port_coating_page_floats(int32_t v_count) {
    return ((int32_t)((uint32_t)(((int32_t)8)) * (uint32_t)(v_count)));
}
GA_PORT_INLINE int32_t port_coating_wash_index(int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)((uint32_t)(((int32_t)31)) * (uint32_t)(v_i)))) + (uint32_t)(((int32_t)30))));
}
GA_PORT_INLINE int32_t port_coating_plan_offset(int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)31)) * (uint32_t)(v_i)));
}
GA_PORT_INLINE int32_t port_coating_dim_offset(int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)8)) * (uint32_t)(v_i)));
}
GA_PORT_INLINE bool port_coating_has_gradient(int32_t v_count) {
    return (v_count != 0);
}
GA_PORT_INLINE bool port_coating_clay_stops(int32_t v_mode) {
    return (v_mode == ((int32_t)12));
}
GA_PORT_INLINE int32_t port_picker_channel_max(int32_t v_i) {
    return ((v_i == 0) ? 360 : 100);
}
GA_PORT_INLINE bool port_picker_more_channels(int32_t v_i) {
    return (v_i < 3);
}
GA_PORT_INLINE bool port_picker_is_hue(int32_t v_i) {
    return (v_i == 0);
}
GA_PORT_INLINE float port_background_width(int32_t v_w) {
    return ((float)(v_w));
}
GA_PORT_INLINE float port_background_height(int32_t v_ht) {
    return ((float)(v_ht));
}
GA_PORT_INLINE float port_background_right(int32_t v_w, float v_x) {
    return (v_w - v_x);
}
GA_PORT_INLINE float port_background_bottom(int32_t v_ht, float v_y) {
    return (v_ht - v_y);
}
GA_PORT_INLINE int32_t port_background_icon_x(int32_t v_i) {
    return ((int32_t)((uint32_t)(13) + (uint32_t)(((int32_t)((uint32_t)((v_i % 4)) * (uint32_t)(22))))));
}
GA_PORT_INLINE int32_t port_background_icon_y(int32_t v_i) {
    return ((int32_t)((uint32_t)(128) + (uint32_t)(((int32_t)((uint32_t)((v_i / 4)) * (uint32_t)(22))))));
}
GA_PORT_INLINE int32_t port_background_center_x(int32_t v_i) {
    return ((int32_t)((uint32_t)(17) + (uint32_t)(((int32_t)((uint32_t)((v_i % 4)) * (uint32_t)(22))))));
}
GA_PORT_INLINE int32_t port_background_center_y(int32_t v_i) {
    return ((int32_t)((uint32_t)(132) + (uint32_t)(((int32_t)((uint32_t)((v_i / 4)) * (uint32_t)(22))))));
}
GA_PORT_INLINE int32_t port_background_preview_height(int32_t v_width) {
    return ((int32_t)((uint32_t)(v_width) * (uint32_t)(2)));
}
GA_PORT_INLINE bool port_overlay_drag_decided(int32_t v_decision) {
    return (v_decision != 0);
}
GA_PORT_INLINE bool port_overlay_drag_open(int32_t v_decision) {
    return (v_decision > 0);
}
GA_PORT_INLINE int32_t port_control_board_short_side(int32_t v_width, int32_t v_available) {
    return gp_min(v_width, v_available);
}
GA_PORT_INLINE bool port_control_board_has_slot(int32_t v_i) {
    return (v_i < ((int32_t)12));
}
GA_PORT_INLINE int32_t port_control_board_left_word(int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)11)) + (uint32_t)(((int32_t)((uint32_t)(2) * (uint32_t)(v_i))))));
}
GA_PORT_INLINE int32_t port_control_board_top_word(int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)((uint32_t)(((int32_t)11)) + (uint32_t)(((int32_t)((uint32_t)(2) * (uint32_t)(v_i))))))) + (uint32_t)(1)));
}
GA_PORT_INLINE bool port_control_preview_meter(int32_t v_op) {
    return (v_op == ((int32_t)1));
}
GA_PORT_INLINE bool port_control_preview_title(int32_t v_op) {
    return (v_op == ((int32_t)3));
}
GA_PORT_INLINE int32_t port_control_glyph_level_stride(int32_t v_n) {
    return ((int32_t)((uint32_t)(3) * (uint32_t)(v_n)));
}
GA_PORT_INLINE bool port_control_glyph_below_zero(int32_t v_n) {
    return (v_n < 0);
}
GA_PORT_INLINE bool port_control_glyph_above_full(int32_t v_n) {
    return (v_n > 100);
}
GA_PORT_INLINE bool port_control_glyph_valid_level(int32_t v_n) {
    return ((v_n >= 0) && (v_n <= 100));
}
GA_PORT_INLINE bool port_control_glyph_use_center(int32_t v_op) {
    return (v_op == 8);
}
GA_PORT_INLINE int32_t port_control_layout_bytes(int32_t v_slotWords) {
    return ((int32_t)((uint32_t)(((int32_t)((uint32_t)(((int32_t)((uint32_t)(v_slotWords) + (uint32_t)(((int32_t)84))))) + (uint32_t)(((int32_t)245))))) * (uint32_t)(4)));
}
GA_PORT_INLINE int32_t port_control_layout_slot_count(int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)9)) + (uint32_t)(v_i)));
}
GA_PORT_INLINE int32_t port_control_slot_offset(int32_t v_slot) {
    return ((int32_t)((uint32_t)(1) + (uint32_t)(((int32_t)((uint32_t)(v_slot) * (uint32_t)(4))))));
}
GA_PORT_INLINE int32_t port_control_radio_offset(int32_t v_j) {
    return ((int32_t)((uint32_t)(((int32_t)42)) + (uint32_t)(((int32_t)((uint32_t)(v_j) * (uint32_t)(((int32_t)7)))))));
}
GA_PORT_INLINE bool port_control_radio_has_row(int32_t v_i) {
    return (v_i < 6);
}
GA_PORT_INLINE float port_control_diagram_outer_rx(float v_d) {
    return (9 * v_d);
}
GA_PORT_INLINE float port_control_diagram_outer_ry(float v_d) {
    return (9 * v_d);
}
GA_PORT_INLINE float port_control_diagram_left(float v_d) {
    return (2 * v_d);
}
GA_PORT_INLINE float port_control_diagram_top(float v_d) {
    return (2 * v_d);
}
GA_PORT_INLINE float port_control_diagram_right(float v_d) {
    return (2 * v_d);
}
GA_PORT_INLINE float port_control_diagram_bottom(float v_d) {
    return (2 * v_d);
}
GA_PORT_INLINE float port_control_diagram_inner_rx(float v_d) {
    return (7 * v_d);
}
GA_PORT_INLINE float port_control_diagram_inner_ry(float v_d) {
    return (7 * v_d);
}
GA_PORT_INLINE int32_t port_control_diagram_grip_x(int32_t v_side) {
    return ((v_side == 3) ? 3 : ((v_side == 4) ? 33 : 21));
}
GA_PORT_INLINE int32_t port_control_diagram_grip_y(int32_t v_side) {
    return ((v_side == 1) ? 3 : ((v_side == 2) ? 65 : 15));
}
GA_PORT_INLINE float port_control_diagram_grip_left(float v_x, float v_d) {
    return (v_x * v_d);
}
GA_PORT_INLINE float port_control_diagram_grip_top(float v_y, float v_d) {
    return (v_y * v_d);
}
GA_PORT_INLINE float port_control_diagram_grip_right(float v_x, int32_t v_side, float v_d) {
    return ((v_x + ((v_side <= 2) ? 16 : 4)) * v_d);
}
GA_PORT_INLINE float port_control_diagram_grip_bottom(float v_y, int32_t v_side, float v_d) {
    return ((v_y + ((v_side <= 2) ? 4 : 24)) * v_d);
}
GA_PORT_INLINE float port_control_diagram_grip_rx(float v_d) {
    return (2 * v_d);
}
GA_PORT_INLINE float port_control_diagram_grip_ry(float v_d) {
    return (2 * v_d);
}
GA_PORT_INLINE int32_t port_control_style_accent(bool v_dark) {
    return (v_dark ? -16087809 : -16745729);
}
GA_PORT_INLINE int32_t port_control_style_ripple(bool v_dark) {
    return (v_dark ? 872415231 : 855638016);
}
GA_PORT_INLINE int32_t port_control_style_stroke(bool v_dark) {
    return (v_dark ? 1157627903 : -1073741825);
}
GA_PORT_INLINE int32_t port_control_style_hint(bool v_dark) {
    return (v_dark ? -4276539 : -10921631);
}
GA_PORT_INLINE int32_t port_control_style_note(bool v_dark) {
    return (v_dark ? -4276539 : -10921631);
}
GA_PORT_INLINE int32_t port_control_style_arrow(bool v_back, int32_t v_ink) {
    return (v_back ? v_ink : ((int32_t)-7631989));
}
GA_PORT_INLINE bool port_custom_changes_draft(int32_t v_op) {
    return (v_op != ((int32_t)14));
}
GA_PORT_INLINE bool port_custom_widget_page(int32_t v_page) {
    return (v_page == ((int32_t)3));
}
GA_PORT_INLINE bool port_custom_has_controls(int32_t v_page) {
    return ((((v_page == ((int32_t)1)) || (v_page == ((int32_t)2))) || (v_page == ((int32_t)3))) || (v_page == ((int32_t)4)));
}
GA_PORT_INLINE bool port_custom_more_cells(int32_t v_i, int32_t v_size) {
    return (v_i < v_size);
}
GA_PORT_INLINE bool port_custom_is_bare(int32_t v_mode) {
    return (v_mode == ((int32_t)11));
}
GA_PORT_INLINE bool port_custom_is_glass(int32_t v_mode) {
    return (v_mode == ((int32_t)1));
}
GA_PORT_INLINE bool port_custom_is_clay(int32_t v_mode) {
    return (v_mode == ((int32_t)12));
}
GA_PORT_INLINE bool port_custom_image_pattern(int32_t v_current) {
    return (v_current == ((int32_t)14));
}
GA_PORT_INLINE int32_t port_custom_widget_target(int32_t v_slot) {
    return ((int32_t)((uint32_t)(((int32_t)7)) + (uint32_t)(v_slot)));
}
GA_PORT_INLINE bool port_custom_clock_slot(int32_t v_slot) {
    return (v_slot == 0);
}
GA_PORT_INLINE bool port_widget_glyph_fill(float v_stroke) {
    return (v_stroke == 0);
}
GA_PORT_INLINE bool port_widget_glyph_has_width(float v_stroke) {
    return (v_stroke != 0);
}
GA_PORT_INLINE bool port_widget_glyph_more(int32_t v_i, int32_t v_end) {
    return (v_i < v_end);
}
GA_PORT_INLINE int32_t port_folder_measured_page(int32_t v_i) {
    return ((int32_t)((uint32_t)(1) << ((v_i) & 31)));
}
GA_PORT_INLINE bool port_folder_gap_has_cell(int32_t v_at, int32_t v_words) {
    return (v_at < v_words);
}
GA_PORT_INLINE bool port_folder_gap_keep(int32_t v_delay) {
    return (v_delay == -2);
}
GA_PORT_INLINE bool port_folder_gap_animated(int32_t v_delay) {
    return (v_delay >= 0);
}
GA_PORT_INLINE int32_t port_folder_window_state(int32_t v_effects) {
    return (v_effects & (((int32_t)1) | ((int32_t)2)));
}
GA_PORT_INLINE bool port_folder_rename_pending(int32_t v_effects) {
    return ((v_effects & ((int32_t)4)) != 0);
}
GA_PORT_INLINE bool port_folder_restore_strip(int32_t v_effects) {
    return ((v_effects & ((int32_t)1024)) != 0);
}
GA_PORT_INLINE bool port_folder_drag_leaving(int32_t v_event) {
    return (v_event == ((int32_t)2));
}
GA_PORT_INLINE bool port_folder_hide_panel(int32_t v_effects) {
    return ((v_effects & ((int32_t)512)) != 0);
}
GA_PORT_INLINE bool port_folder_opening(int32_t v_effects) {
    return ((v_effects & ((int32_t)8)) != 0);
}
GA_PORT_INLINE bool port_folder_instant(int32_t v_effects) {
    return ((v_effects & ((int32_t)32)) == 0);
}
GA_PORT_INLINE bool port_folder_apply_alpha(int32_t v_effects) {
    return ((v_effects & (((int32_t)8) | ((int32_t)16))) != 0);
}
GA_PORT_INLINE int32_t port_folder_panel_alpha(bool v_open) {
    return (v_open ? 1 : 0);
}
GA_PORT_INLINE int32_t port_folder_name_alpha(bool v_open) {
    return (v_open ? 1 : 0);
}
GA_PORT_INLINE int32_t port_folder_backdrop_alpha(bool v_open) {
    return (v_open ? 255 : 0);
}
GA_PORT_INLINE bool port_folder_dismiss_now(int32_t v_effects) {
    return ((v_effects & ((int32_t)256)) != 0);
}
GA_PORT_INLINE bool port_folder_snap_now(int32_t v_effects) {
    return ((v_effects & ((int32_t)128)) != 0);
}
GA_PORT_INLINE bool port_folder_reset_pose(int32_t v_effects) {
    return ((v_effects & ((int32_t)64)) != 0);
}
GA_PORT_INLINE bool port_folder_has_motion(int32_t v_at, int32_t v_words) {
    return (v_at < v_words);
}
GA_PORT_INLINE bool port_folder_fade_only(int32_t v_collapsed) {
    return (v_collapsed == ((int32_t)-1));
}
GA_PORT_INLINE int32_t port_folder_drag_event(bool v_drop) {
    return (v_drop ? ((int32_t)4) : ((int32_t)1));
}
GA_PORT_INLINE bool port_folder_drag_accept(bool v_drop, int32_t v_actions) {
    return ((!(v_drop)) || ((v_actions & ((int32_t)32)) != 0));
}
GA_PORT_INLINE bool port_folder_drag_idle(int32_t v_actions) {
    return (v_actions == 0);
}
GA_PORT_INLINE bool port_folder_drag_reset_timer(int32_t v_actions) {
    return ((v_actions & ((int32_t)1)) != 0);
}
GA_PORT_INLINE bool port_folder_drag_scroll(int32_t v_actions) {
    return ((v_actions & ((int32_t)2)) != 0);
}
GA_PORT_INLINE bool port_folder_drag_hint(int32_t v_actions) {
    return ((v_actions & ((int32_t)4)) != 0);
}
GA_PORT_INLINE bool port_folder_drag_preview(int32_t v_actions) {
    return ((v_actions & ((int32_t)8)) != 0);
}
GA_PORT_INLINE bool port_folder_drag_collapse(int32_t v_actions) {
    return ((v_actions & ((int32_t)16)) != 0);
}
GA_PORT_INLINE bool port_folder_drag_alarm(int32_t v_delay) {
    return (v_delay > 0);
}
GA_PORT_INLINE bool port_folder_drag_commit(int32_t v_actions) {
    return ((v_actions & ((int32_t)64)) != 0);
}
GA_PORT_INLINE bool port_folder_empty_slot(int32_t v_index, int32_t v_limit) {
    return (v_index >= v_limit);
}
GA_PORT_INLINE bool port_folder_has_page_edits(int32_t v_words) {
    return (v_words > 10);
}
GA_PORT_INLINE bool port_folder_has_insertion(int32_t v_i, int32_t v_words) {
    return (v_i < v_words);
}
GA_PORT_INLINE bool port_gallery_selected_access(int32_t v_SDK_INT) {
    return (v_SDK_INT >= 34);
}
GA_PORT_INLINE int32_t port_gallery_name_fields(int32_t v_rows) {
    return ((int32_t)((uint32_t)(v_rows) * (uint32_t)(2)));
}
GA_PORT_INLINE int32_t port_gallery_filename_end(int32_t v_at) {
    return ((int32_t)((uint32_t)(2) * (uint32_t)(v_at)));
}
GA_PORT_INLINE int32_t port_gallery_folder_end(int32_t v_at) {
    return ((int32_t)((uint32_t)(((int32_t)((uint32_t)(2) * (uint32_t)(v_at)))) + (uint32_t)(1)));
}
GA_PORT_INLINE bool port_gallery_forward_request(int32_t v_page) {
    return (v_page != ((int32_t)4));
}
GA_PORT_INLINE bool port_gallery_finish_page(int32_t v_page) {
    return (v_page < 0);
}
GA_PORT_INLINE bool port_gallery_reset_scroll(int32_t v_page, int32_t v_mode) {
    return (v_page != v_mode);
}
GA_PORT_INLINE bool port_gallery_clear_query(int32_t v_mode) {
    return (v_mode != ((int32_t)3));
}
GA_PORT_INLINE bool port_gallery_collections_tab(int32_t v_mode) {
    return ((v_mode == ((int32_t)1)) || (v_mode == ((int32_t)2)));
}
GA_PORT_INLINE bool port_gallery_library_tab(bool v_collections) {
    return (!(v_collections));
}
GA_PORT_INLINE bool port_gallery_single_album(int32_t v_count) {
    return (v_count == 1);
}
GA_PORT_INLINE bool port_gallery_has_albums(int32_t v_count) {
    return (v_count > 0);
}
GA_PORT_INLINE int32_t port_gallery_album_selection(int32_t v_first, int32_t v_count) {
    return gp_min(v_first, ((int32_t)((uint32_t)(v_count) - (uint32_t)(1))));
}
GA_PORT_INLINE int32_t port_gallery_request_edge(bool v_small) {
    return (v_small ? ((int32_t)86) : ((int32_t)87));
}
GA_PORT_INLINE bool port_gallery_before_first(int32_t v_position) {
    return (v_position < 0);
}
GA_PORT_INLINE bool port_gallery_past_last(int32_t v_position, int32_t v_photoCount) {
    return (v_position >= v_photoCount);
}
GA_PORT_INLINE int32_t port_gallery_previous_photo(int32_t v_index) {
    return ((int32_t)((uint32_t)(v_index) - (uint32_t)(1)));
}
GA_PORT_INLINE bool port_gallery_show_strip(int32_t v_photoCount) {
    return (v_photoCount > 1);
}
GA_PORT_INLINE int32_t port_gallery_control_visibility(bool v_hide) {
    return (v_hide ? ((int32_t)4) : ((int32_t)0));
}
GA_PORT_INLINE bool port_gallery_insets_controller(int32_t v_SDK_INT) {
    return (v_SDK_INT >= 30);
}
GA_PORT_INLINE int32_t port_gallery_system_flags(bool v_hide) {
    return (v_hide ? ((((int32_t)4) | ((int32_t)2)) | ((int32_t)4096)) : ((int32_t)0));
}
GA_PORT_INLINE int32_t port_gallery_strip_bit(int32_t v_j) {
    return ((int32_t)((uint32_t)(1) << ((v_j) & 31)));
}
GA_PORT_INLINE int32_t port_gallery_strip_position(int32_t v_j) {
    return ((int32_t)((uint32_t)(6) + (uint32_t)(v_j)));
}
GA_PORT_INLINE bool port_gallery_swipe_moved(int32_t v_step) {
    return (v_step != 0);
}
GA_PORT_INLINE int32_t port_gallery_swipe_target(int32_t v_index, int32_t v_step) {
    return ((int32_t)((uint32_t)(v_index) + (uint32_t)(v_step)));
}
GA_PORT_INLINE bool port_gallery_transform_changed(int32_t v_action) {
    return (((v_action == ((int32_t)4)) || (v_action == ((int32_t)5))) || (v_action == ((int32_t)6)));
}
GA_PORT_INLINE float port_pane_cell_radius(int32_t v_size) {
    return (0x1.0p-2f * v_size);
}
GA_PORT_INLINE int32_t port_pane_cell_right(int32_t v_x, int32_t v_size) {
    return ((int32_t)((uint32_t)(v_x) + (uint32_t)(v_size)));
}
GA_PORT_INLINE int32_t port_pane_cell_bottom(int32_t v_y, int32_t v_size) {
    return ((int32_t)((uint32_t)(v_y) + (uint32_t)(v_size)));
}
GA_PORT_INLINE bool port_pane_shallow(float v_depth) {
    return (v_depth <= 0x1.99999ap-4f);
}
GA_PORT_INLINE bool port_pane_deep(float v_depth) {
    return (v_depth >= 0x1.333334p-2f);
}
GA_PORT_INLINE bool port_pane_observe_scroll(int32_t v_panelScrim, bool v_blurContainer) {
    return ((v_panelScrim == 0) && (!(v_blurContainer)));
}
GA_PORT_INLINE bool port_pane_panel(int32_t v_panelScrim) {
    return (v_panelScrim != 0);
}
GA_PORT_INLINE int32_t port_pane_folder_bit(bool v_blurContainer) {
    return (v_blurContainer ? ((int32_t)2) : 0);
}
GA_PORT_INLINE int32_t port_pane_navigation_bit(bool v_navigation) {
    return (v_navigation ? ((int32_t)8) : 0);
}
GA_PORT_INLINE bool port_pane_frost(float v_depth) {
    return (v_depth == 0);
}
GA_PORT_INLINE bool port_pane_has_scrim(int32_t v_panelScrim) {
    return (v_panelScrim != 0);
}
GA_PORT_INLINE int32_t port_scan_dp(float v_v, float v_density) {
    return gp_round((v_v * v_density));
}
GA_PORT_INLINE float port_scan_pixels(int32_t v_budget) {
    return (v_budget / 0x1.0p2f);
}
GA_PORT_INLINE int32_t port_scan_fast_edge(int32_t v_edge) {
    return gp_min(64, v_edge);
}
GA_PORT_INLINE int32_t port_scan_tiny_edge(int32_t v_edge) {
    return gp_min(80, v_edge);
}
GA_PORT_INLINE int32_t port_find_field_tint(bool v_glass) {
    return (v_glass ? -1711276033 : -7631989);
}
GA_PORT_INLINE float port_find_lens_alpha(bool v_glass) {
    return (v_glass ? 0x1.666666p-1f : 0x1.0p0f);
}
GA_PORT_INLINE int32_t port_find_hit_ripple(bool v_glass) {
    return (v_glass ? 872415231 : 436207616);
}
GA_PORT_INLINE bool port_find_toggle_rows(bool v_expanded) {
    return (!(v_expanded));
}
GA_PORT_INLINE int32_t port_find_count_index(bool v_expanded) {
    return (v_expanded ? 1 : 0);
}
GA_PORT_INLINE bool port_find_more_rows(int32_t v_i, int32_t v_count) {
    return (v_i < v_count);
}
GA_PORT_INLINE bool port_find_first_result(int32_t v_i) {
    return (v_i == 0);
}
GA_PORT_INLINE bool port_find_row_divider(int32_t v_i, int32_t v_count) {
    return (v_i < ((int32_t)((uint32_t)(v_count) - (uint32_t)(1))));
}
GA_PORT_INLINE int32_t port_find_arrival_bit(int32_t v_position) {
    return ((int32_t)((uint32_t)(1) << ((v_position) & 31)));
}
GA_PORT_INLINE int32_t port_icon_pair_offset(int32_t v_offset) {
    return ((int32_t)((uint32_t)(2) * (uint32_t)(v_offset)));
}
GA_PORT_INLINE int32_t port_icon_pair_length(int32_t v_count) {
    return ((int32_t)((uint32_t)(2) * (uint32_t)(v_count)));
}
GA_PORT_INLINE int32_t port_icon_reuse_bits(int32_t v_plan) {
    return ((int32_t)((uint32_t)(v_plan) >> ((((int32_t)12)) & 31)));
}
GA_PORT_INLINE bool port_icon_more_reuse(int32_t v_bits) {
    return (v_bits != 0);
}
GA_PORT_INLINE int32_t port_icon_next_reuse(int32_t v_bits) {
    return ((int32_t)((uint32_t)(v_bits) - (uint32_t)(1)));
}
GA_PORT_INLINE int32_t port_icon_clear_reused(int32_t v_i) {
    return (~(((int32_t)((uint32_t)(1) << ((v_i) & 31)))));
}
GA_PORT_INLINE bool port_icon_no_hits(int32_t v_hits) {
    return (v_hits == 0);
}
GA_PORT_INLINE bool port_icon_more_hits(int32_t v_bits) {
    return (v_bits != 0);
}
GA_PORT_INLINE int32_t port_icon_next_hit(int32_t v_bits) {
    return ((int32_t)((uint32_t)(v_bits) - (uint32_t)(1)));
}
GA_PORT_INLINE bool port_icon_short_read(int32_t v_used, int32_t v_capacity) {
    return (v_used < v_capacity);
}
GA_PORT_INLINE bool port_icon_more_entries(int32_t v_i, int32_t v_count) {
    return (v_i < v_count);
}
GA_PORT_INLINE bool port_icon_eligible(int32_t v_eligible, int32_t v_i) {
    return ((v_eligible & ((int32_t)((uint32_t)(1) << ((v_i) & 31)))) != 0);
}
GA_PORT_INLINE int32_t port_icon_pending_tile(int32_t v_offset, int32_t v_row) {
    return ((int32_t)((uint32_t)(v_offset) + (uint32_t)(v_row)));
}
GA_PORT_INLINE int32_t port_launch_frame_offset(float v_t, int32_t v_duration) {
    return ((int32_t)((uint32_t)(((int32_t)5)) + (uint32_t)(((int32_t)((uint32_t)(gp_round((v_t * v_duration))) * (uint32_t)(((int32_t)11)))))));
}
GA_PORT_INLINE bool port_launch_frame_changed(int32_t v_pos, int32_t v_next) {
    return (v_pos != v_next);
}
GA_PORT_INLINE bool port_launch_after_first(int32_t v_i) {
    return (v_i != ((int32_t)5));
}
GA_PORT_INLINE int32_t port_shelf_card_fill(bool v_night) {
    return (v_night ? -1422707917 : 1845164794);
}
GA_PORT_INLINE int32_t port_shelf_icon_slot_start(int32_t v_i) {
    return ((int32_t)((uint32_t)(4) * (uint32_t)(v_i)));
}
GA_PORT_INLINE bool port_shelf_exposure_failed(int32_t v_exposedIndices) {
    return (v_exposedIndices < 0);
}
GA_PORT_INLINE int32_t port_shelf_origin_x(int32_t v_i) {
    return ((int32_t)((uint32_t)(2) * (uint32_t)(v_i)));
}
GA_PORT_INLINE int32_t port_shelf_origin_y(int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)((uint32_t)(2) * (uint32_t)(v_i)))) + (uint32_t)(1)));
}
GA_PORT_INLINE bool port_shelf_has_indices(int32_t v_indices) {
    return (v_indices > 0);
}
GA_PORT_INLINE bool port_shelf_compact_faces(bool v_skip, int32_t v_exposedIndices, int32_t v_indices) {
    return ((v_skip && (v_exposedIndices >= 0)) && (v_exposedIndices < v_indices));
}
GA_PORT_INLINE int32_t port_shelf_draw_indices(bool v_compact, int32_t v_exposedIndices, int32_t v_indices) {
    return (v_compact ? v_exposedIndices : v_indices);
}
GA_PORT_INLINE int32_t port_shelf_group_offset(int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)8)) * (uint32_t)(v_i)));
}
GA_PORT_INLINE bool port_shelf_more_groups(int32_t v_i, int32_t v_count) {
    return (v_i < v_count);
}
GA_PORT_INLINE int32_t port_shelf_row_start_slot(int32_t v_at) {
    return ((int32_t)((uint32_t)(v_at) + (uint32_t)(((int32_t)0))));
}
GA_PORT_INLINE int32_t port_shelf_cell_width(int32_t v_r, int32_t v_l) {
    return ((int32_t)((uint32_t)(v_r) - (uint32_t)(v_l)));
}
GA_PORT_INLINE int32_t port_shelf_cell_height(int32_t v_b, int32_t v_t) {
    return ((int32_t)((uint32_t)(v_b) - (uint32_t)(v_t)));
}
GA_PORT_INLINE int32_t port_shelf_rect_start(int32_t v_offset) {
    return ((int32_t)((uint32_t)(v_offset) + (uint32_t)(((int32_t)6))));
}
GA_PORT_INLINE bool port_shelf_more_tiles(int32_t v_i, int32_t v_n) {
    return (v_i < v_n);
}
GA_PORT_INLINE bool port_shelf_has_dirty_cell(int32_t v_dirtyCell) {
    return (v_dirtyCell >= 0);
}
GA_PORT_INLINE int32_t port_shelf_group_cells_slot(int32_t v_at) {
    return ((int32_t)((uint32_t)(v_at) + (uint32_t)(((int32_t)3))));
}
GA_PORT_INLINE bool port_shelf_more_cells(int32_t v_i, int32_t v_cells) {
    return (v_i < v_cells);
}
GA_PORT_INLINE int32_t port_shelf_cell_offset_slot(int32_t v_at, int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)((uint32_t)(v_at) + (uint32_t)(((int32_t)4))))) + (uint32_t)(v_i)));
}
GA_PORT_INLINE int32_t port_shelf_direct_slot(int32_t v_at) {
    return ((int32_t)((uint32_t)(v_at) + (uint32_t)(((int32_t)1))));
}
GA_PORT_INLINE int32_t port_shelf_minis_slot(int32_t v_at) {
    return ((int32_t)((uint32_t)(v_at) + (uint32_t)(((int32_t)2))));
}
GA_PORT_INLINE int32_t port_shelf_mini_x_slot(int32_t v_q) {
    return ((int32_t)((uint32_t)(v_q) + (uint32_t)(((int32_t)4))));
}
GA_PORT_INLINE int32_t port_shelf_mini_y_slot(int32_t v_q) {
    return ((int32_t)((uint32_t)(v_q) + (uint32_t)(((int32_t)5))));
}
GA_PORT_INLINE int32_t port_shelf_mini_item_slot(int32_t v_q) {
    return ((int32_t)((uint32_t)(v_q) + (uint32_t)(((int32_t)6))));
}
GA_PORT_INLINE int32_t port_shelf_quadrant_start(int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)37)) + (uint32_t)(((int32_t)((uint32_t)(v_i) * (uint32_t)(((int32_t)7)))))));
}
GA_PORT_INLINE int32_t port_shelf_corner_slot(int32_t v_q) {
    return ((int32_t)((uint32_t)(v_q) + (uint32_t)(((int32_t)0))));
}
GA_PORT_INLINE int32_t port_shelf_pad_start_slot(int32_t v_q) {
    return ((int32_t)((uint32_t)(v_q) + (uint32_t)(((int32_t)1))));
}
GA_PORT_INLINE int32_t port_shelf_pad_top_slot(int32_t v_q) {
    return ((int32_t)((uint32_t)(v_q) + (uint32_t)(((int32_t)2))));
}
GA_PORT_INLINE int32_t port_shelf_pad_bottom_slot(int32_t v_q) {
    return ((int32_t)((uint32_t)(v_q) + (uint32_t)(((int32_t)3))));
}
GA_PORT_INLINE int32_t port_shelf_category_first(int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)5)) + (uint32_t)(v_i)));
}
GA_PORT_INLINE int32_t port_shelf_category_end(int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)((uint32_t)(((int32_t)5)) + (uint32_t)(v_i)))) + (uint32_t)(1)));
}
GA_PORT_INLINE bool port_shelf_cache_home(int32_t v_layers) {
    return ((v_layers & 65536) != 0);
}
GA_PORT_INLINE bool port_shelf_no_slide_layers(int32_t v_layers) {
    return (v_layers == 0);
}
GA_PORT_INLINE int32_t port_shelf_scroll_padding(bool v_legacy, int32_t v_end) {
    return (v_legacy ? 0 : v_end);
}
GA_PORT_INLINE int32_t port_shelf_cancel_cap(int32_t v_span) {
    return (v_span / 2);
}
GA_PORT_INLINE int32_t port_shelf_search_color(bool v_night) {
    return (v_night ? -2143075517 : 1728053247);
}
GA_PORT_INLINE int32_t port_shelf_clear_visibility(bool v_query) {
    return (v_query ? ((int32_t)0) : ((int32_t)8));
}
GA_PORT_INLINE int32_t port_shelf_field_padding_slot(bool v_query) {
    return (v_query ? ((int32_t)29) : ((int32_t)22));
}
GA_PORT_INLINE int32_t port_shelf_index_visibility(bool v_query) {
    return (v_query ? ((int32_t)8) : ((int32_t)0));
}
GA_PORT_INLINE int32_t port_shelf_grid_accessibility(bool v_list) {
    return (v_list ? ((int32_t)4) : ((int32_t)0));
}
GA_PORT_INLINE int32_t port_shelf_results_accessibility(bool v_list) {
    return (v_list ? ((int32_t)0) : ((int32_t)4));
}
GA_PORT_INLINE int32_t port_shelf_label_width_slot(int32_t v_i) {
    return ((int32_t)((uint32_t)(2) + (uint32_t)(v_i)));
}
GA_PORT_INLINE int32_t port_shelf_label_baseline_slot(int32_t v_i) {
    return ((int32_t)((uint32_t)(2) + (uint32_t)(v_i)));
}
GA_PORT_INLINE int32_t port_lock_rest_track(bool v_on) {
    return (v_on ? 3 : 0);
}
GA_PORT_INLINE int32_t port_lock_rest_selection(bool v_on) {
    return (v_on ? 3 : 0);
}
GA_PORT_INLINE int32_t port_lock_corner_top(int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)143)) + (uint32_t)(((int32_t)((uint32_t)(2) * (uint32_t)(v_i))))));
}
GA_PORT_INLINE int32_t port_lock_corner_bottom(int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)((uint32_t)(((int32_t)143)) + (uint32_t)(((int32_t)((uint32_t)(2) * (uint32_t)(v_i))))))) + (uint32_t)(1)));
}
GA_PORT_INLINE bool port_lock_cached_dp(int32_t v_value) {
    return ((v_value >= 0) && (v_value < ((int32_t)119)));
}
GA_PORT_INLINE bool port_lock_summary_empty(int32_t v_n) {
    return (v_n == 0);
}
GA_PORT_INLINE bool port_lock_status_empty(int32_t v_n) {
    return (v_n == 0);
}
GA_PORT_INLINE bool port_lock_status_single(int32_t v_n) {
    return (v_n == 1);
}
GA_PORT_INLINE bool port_lock_filter_selected(bool v_locked, bool v_on) {
    return (v_locked == v_on);
}
GA_PORT_INLINE int32_t port_lock_filter_fill(bool v_locked, bool v_on, int32_t v_line) {
    return ((v_locked == v_on) ? v_line : 0);
}
GA_PORT_INLINE bool port_lock_empty_unlocked(bool v_locked) {
    return (!(v_locked));
}
GA_PORT_INLINE bool port_lock_action_lock(bool v_locked) {
    return (!(v_locked));
}
GA_PORT_INLINE bool port_lock_action_empty(int32_t v_n) {
    return (v_n == 0);
}
GA_PORT_INLINE bool port_lock_action_single(int32_t v_n) {
    return (v_n == 1);
}
GA_PORT_INLINE bool port_lock_action_enabled(int32_t v_n) {
    return (v_n != 0);
}
GA_PORT_INLINE float port_lock_action_alpha(int32_t v_n) {
    return ((v_n == 0) ? 0x1.99999ap-2f : 1);
}
GA_PORT_INLINE bool port_lock_confirm_empty(int32_t v_n) {
    return (v_n == 0);
}
GA_PORT_INLINE bool port_lock_confirm_quoted(int32_t v_n) {
    return (v_n == 1);
}
GA_PORT_INLINE bool port_lock_confirm_number(bool v_all, int32_t v_n) {
    return (v_all || (v_n > 3));
}
GA_PORT_INLINE bool port_lock_confirm_singular(int32_t v_n) {
    return (v_n == 1);
}
GA_PORT_INLINE bool port_lock_confirm_name(int32_t v_n) {
    return (v_n == 1);
}
GA_PORT_INLINE int32_t port_lock_confirm_last(int32_t v_n) {
    return ((int32_t)((uint32_t)(v_n) - (uint32_t)(1)));
}
GA_PORT_INLINE bool port_lock_confirm_keep(bool v_all) {
    return (!(v_all));
}
GA_PORT_INLINE bool port_lock_feedback_single(int32_t v_n) {
    return (v_n == 1);
}
GA_PORT_INLINE bool port_lock_glyph_more(int32_t v_i, int32_t v_end) {
    return (v_i < v_end);
}
GA_PORT_INLINE int32_t port_look_color_index(int32_t v_key) {
    return ((int32_t)((uint32_t)(v_key) - (uint32_t)(((int32_t)11))));
}
GA_PORT_INLINE int32_t port_look_record_start(int32_t v_area) {
    return ((int32_t)((uint32_t)(((int32_t)41)) + (uint32_t)(((int32_t)((uint32_t)(v_area) * (uint32_t)(((int32_t)15)))))));
}
GA_PORT_INLINE bool port_look_can_link(int32_t v_area) {
    return (v_area != ((int32_t)0));
}
GA_PORT_INLINE bool port_look_more_variants(int32_t v_i, int32_t v_count) {
    return (v_i < v_count);
}
GA_PORT_INLINE bool port_look_can_undo(int32_t v_cursor) {
    return ((v_cursor & 255) != 0);
}
GA_PORT_INLINE bool port_look_can_redo(int32_t v_cursor) {
    return ((v_cursor & 65280) != 0);
}
GA_PORT_INLINE int32_t port_look_history_direction(bool v_redo) {
    return (v_redo ? 1 : -1);
}
GA_PORT_INLINE float port_look_preview_sky_top(int32_t v_b, int32_t v_w, int32_t v_sh, int32_t v_sw) {
    return (v_b - gp_fmax(v_b, ((((float)(v_w)) * v_sh) / v_sw)));
}
GA_PORT_INLINE float port_look_preview_right(int32_t v_w, float v_m) {
    return (v_w - v_m);
}
GA_PORT_INLINE float port_look_preview_bottom(int32_t v_b, float v_m) {
    return (v_b - v_m);
}
GA_PORT_INLINE float port_look_preview_inner_width(int32_t v_w, float v_m) {
    return (v_w - (2 * v_m));
}
GA_PORT_INLINE float port_look_preview_inner_height(int32_t v_b, float v_m) {
    return (v_b - (2 * v_m));
}
GA_PORT_INLINE bool port_mini_park_owner(int32_t v_plan) {
    return ((v_plan & ((int32_t)2)) != 0);
}
GA_PORT_INLINE bool port_mini_release_task(int32_t v_plan) {
    return ((v_plan & ((int32_t)4)) != 0);
}
GA_PORT_INLINE bool port_mini_attach_task(int32_t v_plan) {
    return ((v_plan & ((int32_t)8)) != 0);
}
GA_PORT_INLINE bool port_mini_restore_dialog(int32_t v_plan) {
    return ((v_plan & ((int32_t)16)) != 0);
}
GA_PORT_INLINE bool port_mini_reopen_task(int32_t v_plan) {
    return ((v_plan & (((int32_t)32) | ((int32_t)128))) != 0);
}
GA_PORT_INLINE bool port_mini_wait_home(int32_t v_plan) {
    return (v_plan == ((int32_t)0));
}
GA_PORT_INLINE bool port_mini_close_task(int32_t v_plan) {
    return ((v_plan & ((int32_t)64)) != 0);
}
GA_PORT_INLINE bool port_mini_resume_panel(int32_t v_plan) {
    return ((v_plan & (((int32_t)32) | ((int32_t)128))) != 0);
}
GA_PORT_INLINE bool port_mini_setup_controls(int32_t v_plan) {
    return ((v_plan & ((int32_t)128)) != 0);
}
GA_PORT_INLINE int32_t port_panel_backdrop_offset(bool v_sampled) {
    return (v_sampled ? ((int32_t)10) : ((int32_t)8));
}
GA_PORT_INLINE bool port_panel_shortcut_move(int32_t v_result) {
    return ((v_result == ((int32_t)7)) || (v_result == ((int32_t)8)));
}
GA_PORT_INLINE bool port_panel_shortcut_up(int32_t v_result) {
    return (v_result == ((int32_t)7));
}
GA_PORT_INLINE bool port_panel_move_settle(int32_t v_result) {
    return (v_result == ((int32_t)5));
}
GA_PORT_INLINE bool port_panel_move_control(int32_t v_result) {
    return (v_result == ((int32_t)6));
}
GA_PORT_INLINE bool port_panel_move_capture(int32_t v_result) {
    return (v_result == ((int32_t)3));
}
GA_PORT_INLINE bool port_panel_move_display(int32_t v_result) {
    return ((v_result == ((int32_t)3)) || (v_result == ((int32_t)4)));
}
GA_PORT_INLINE bool port_panel_move_block(int32_t v_result) {
    return (v_result == ((int32_t)1));
}
GA_PORT_INLINE bool port_settings_main_selected(bool v_functionsSelected) {
    return (!(v_functionsSelected));
}
GA_PORT_INLINE bool port_settings_more_choices(int32_t v_i) {
    return (v_i < 2);
}
GA_PORT_INLINE bool port_settings_left_choice(int32_t v_i) {
    return (v_i == 0);
}
GA_PORT_INLINE int32_t port_settings_choice_base(int32_t v_i) {
    return ((int32_t)((uint32_t)(v_i) * (uint32_t)(((int32_t)5))));
}
GA_PORT_INLINE bool port_settings_right_choice(bool v_left) {
    return (!(v_left));
}
GA_PORT_INLINE int32_t port_settings_schedule_hour(int32_t v_minutes) {
    return (v_minutes / 60);
}
GA_PORT_INLINE int32_t port_settings_schedule_minute(int32_t v_minutes) {
    return (v_minutes % 60);
}
GA_PORT_INLINE bool port_settings_light_selected(bool v_dark) {
    return (!(v_dark));
}
GA_PORT_INLINE int32_t port_settings_column_index(int32_t v_index) {
    return ((int32_t)((uint32_t)(((int32_t)5)) + (uint32_t)(v_index)));
}
GA_PORT_INLINE int32_t port_settings_row_index(int32_t v_row) {
    return ((int32_t)((uint32_t)(((int32_t)9)) + (uint32_t)(v_row)));
}
GA_PORT_INLINE bool port_settings_natural_grid(int32_t v_rows, int32_t v_offset) {
    return ((v_rows == 0) && (v_offset == 0));
}
GA_PORT_INLINE bool port_settings_natural_card(int32_t v_height) {
    return (v_height < 0);
}
GA_PORT_INLINE int32_t port_settings_preview_surface(bool v_dark) {
    return (v_dark ? -12369085 : -1513240);
}
GA_PORT_INLINE int32_t port_settings_preview_ink(bool v_dark) {
    return (v_dark ? -14671840 : -1);
}
GA_PORT_INLINE int32_t port_settings_card_stops(bool v_homeStyle) {
    return (v_homeStyle ? 3 : 2);
}
GA_PORT_INLINE bool port_preview_has_changes(int32_t v_changed) {
    return (v_changed != 0);
}
GA_PORT_INLINE int32_t port_preview_transform_base(int32_t v_i) {
    return ((int32_t)((uint32_t)(v_i) * (uint32_t)(7)));
}
GA_PORT_INLINE bool port_preview_translate_changed(int32_t v_changed) {
    return ((v_changed & 1) != 0);
}
GA_PORT_INLINE bool port_preview_pivot_x_changed(int32_t v_changed) {
    return ((v_changed & 2) != 0);
}
GA_PORT_INLINE bool port_preview_pivot_y_changed(int32_t v_changed) {
    return ((v_changed & 4) != 0);
}
GA_PORT_INLINE bool port_preview_rotation_changed(int32_t v_changed) {
    return ((v_changed & 8) != 0);
}
GA_PORT_INLINE bool port_preview_rotation_y_changed(int32_t v_changed) {
    return ((v_changed & 16) != 0);
}
GA_PORT_INLINE bool port_preview_scale_changed(int32_t v_changed) {
    return ((v_changed & 32) != 0);
}
GA_PORT_INLINE bool port_preview_alpha_changed(int32_t v_changed) {
    return ((v_changed & 64) != 0);
}
GA_PORT_INLINE int32_t port_shortcut_row_index(int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)24)) + (uint32_t)(((int32_t)((uint32_t)(v_i) * (uint32_t)(((int32_t)3)))))));
}
GA_PORT_INLINE bool port_shortcut_opening(float v_target) {
    return (v_target == 1);
}
GA_PORT_INLINE bool port_shortcut_instant(int32_t v_duration) {
    return (v_duration <= 0);
}
GA_PORT_INLINE bool port_shortcut_detach(int32_t v_duration) {
    return (v_duration < 0);
}
GA_PORT_INLINE float port_surface_sky_inset(float v_skyExtra, int32_t v_height) {
    return ((v_skyExtra * v_height) * 0x1.0p-1f);
}
GA_PORT_INLINE float port_surface_sky_left(float v_skyLeft, int32_t v_width) {
    return (v_skyLeft * v_width);
}
GA_PORT_INLINE float port_surface_sky_top(float v_extra) {
    return (-(v_extra));
}
GA_PORT_INLINE float port_surface_sky_right(float v_skyLeft, float v_skyExtra, int32_t v_width) {
    return (((1 + v_skyLeft) + v_skyExtra) * v_width);
}
GA_PORT_INLINE float port_surface_sky_bottom(int32_t v_height, float v_extra) {
    return (v_height + v_extra);
}
GA_PORT_INLINE bool port_surface_retained_more(int32_t v_i, int32_t v_start, int32_t v_count) {
    return (v_i < ((int32_t)((uint32_t)(v_start) + (uint32_t)(v_count))));
}
GA_PORT_INLINE int32_t port_surface_retained_row(int32_t v_i) {
    return ((int32_t)((uint32_t)(v_i) * (uint32_t)(((int32_t)32))));
}
GA_PORT_INLINE int32_t port_surface_rim_size(int32_t v_iconSize) {
    return gp_min(512, v_iconSize);
}
GA_PORT_INLINE bool port_surface_title_more(int32_t v_i) {
    return (v_i < 2);
}
GA_PORT_INLINE int32_t port_surface_title_span(int32_t v_i) {
    return ((int32_t)((uint32_t)(32) + (uint32_t)(((int32_t)((uint32_t)(v_i) * (uint32_t)(4))))));
}
GA_PORT_INLINE int32_t port_surface_title_adjustment(int32_t v_span, int32_t v_cellWidth) {
    return ((int32_t)((uint32_t)(((int32_t)((uint32_t)(v_span) - (uint32_t)(2)))) * (uint32_t)(v_cellWidth)));
}
GA_PORT_INLINE int32_t port_surface_launcher_blur(float v_k) {
    return gp_max(1, gp_round((25 * v_k)));
}
GA_PORT_INLINE int32_t port_surface_fallback_width(int32_t v_sw) {
    return ((int32_t)((uint32_t)(v_sw) * (uint32_t)(4)));
}
GA_PORT_INLINE int32_t port_surface_fallback_height(int32_t v_sh) {
    return ((int32_t)((uint32_t)(v_sh) * (uint32_t)(4)));
}
GA_PORT_INLINE int32_t port_surface_pane_size_index(int32_t v_at) {
    return ((int32_t)((uint32_t)(v_at) + (uint32_t)(((int32_t)11))));
}
GA_PORT_INLINE bool port_surface_pane_original(int32_t v_op) {
    return ((v_op & ((int32_t)64)) == 0);
}
GA_PORT_INLINE bool port_surface_pane_aero(int32_t v_op) {
    return ((v_op & ((int32_t)1024)) != 0);
}
GA_PORT_INLINE int32_t port_surface_pane_slot(bool v_small) {
    return (v_small ? 1 : 0);
}
GA_PORT_INLINE int32_t port_surface_aero_left(float v_x) {
    return gp_round(v_x);
}
GA_PORT_INLINE int32_t port_surface_aero_top(float v_y) {
    return gp_round(v_y);
}
GA_PORT_INLINE int32_t port_surface_aero_right(float v_x, float v_w) {
    return gp_round((v_x + v_w));
}
GA_PORT_INLINE int32_t port_surface_aero_bottom(float v_y, float v_h) {
    return gp_round((v_y + v_h));
}
GA_PORT_INLINE float port_surface_pane_right(float v_x, float v_w) {
    return (v_x + v_w);
}
GA_PORT_INLINE float port_surface_pane_bottom(float v_y, float v_h) {
    return (v_y + v_h);
}
GA_PORT_INLINE bool port_surface_pane_solid(int32_t v_op) {
    return ((v_op & (((int32_t)512) | ((int32_t)2048))) != 0);
}
GA_PORT_INLINE bool port_surface_pane_frost(int32_t v_op) {
    return ((v_op & ((int32_t)2048)) != 0);
}
GA_PORT_INLINE int32_t port_surface_pane_solid_rim(bool v_frost) {
    return (v_frost ? 1442840575 : 1624042239);
}
GA_PORT_INLINE bool port_surface_pane_lens(int32_t v_op) {
    return ((v_op & ((int32_t)4096)) != 0);
}
GA_PORT_INLINE bool port_surface_pane_launcher(int32_t v_op) {
    return ((v_op & ((int32_t)8192)) != 0);
}
GA_PORT_INLINE bool port_surface_pane_clip(bool v_launcher, int32_t v_op) {
    return (v_launcher || ((v_op & ((int32_t)16384)) != 0));
}
GA_PORT_INLINE bool port_surface_pane_flat(int32_t v_op) {
    return ((v_op & ((int32_t)32768)) != 0);
}
GA_PORT_INLINE int32_t port_surface_pane_border(int32_t v_at) {
    return ((int32_t)((uint32_t)(v_at) + (uint32_t)(((int32_t)9))));
}
GA_PORT_INLINE int32_t port_surface_pane_rim(bool v_flat) {
    return (v_flat ? 536870911 : 1090519039);
}
GA_PORT_INLINE float port_surface_pane_inset_x(float v_border) {
    return (v_border * 0x1.0p-1f);
}
GA_PORT_INLINE float port_surface_pane_inset_y(float v_border) {
    return (v_border * 0x1.0p-1f);
}
GA_PORT_INLINE int32_t port_surface_clock_data(int32_t v_row) {
    return ((int32_t)((uint32_t)(v_row) + (uint32_t)(((int32_t)9))));
}
GA_PORT_INLINE int32_t port_surface_clock_tick(int32_t v_second) {
    return ((int32_t)((uint32_t)(v_second) * (uint32_t)(((int32_t)5))));
}
GA_PORT_INLINE bool port_surface_clock_digital(int32_t v_op) {
    return ((v_op & ((int32_t)512)) != 0);
}
GA_PORT_INLINE float port_surface_clock_text_size(float v_w) {
    return (v_w * 0x1.1eb852p-2f);
}
GA_PORT_INLINE bool port_surface_clock_bitmap(int32_t v_op) {
    return ((v_op & ((int32_t)1024)) != 0);
}
GA_PORT_INLINE int32_t port_surface_clock_layers(int32_t v_op) {
    return (((v_op & ((int32_t)256)) == 0) ? 3 : 4);
}
GA_PORT_INLINE bool port_surface_clock_more(int32_t v_i, int32_t v_layers) {
    return (v_i < v_layers);
}
GA_PORT_INLINE bool port_surface_clock_full_size(int32_t v_i) {
    return (v_i < 2);
}
GA_PORT_INLINE int32_t port_surface_clock_inset(int32_t v_at, int32_t v_i) {
    return ((int32_t)((uint32_t)(v_at) + (uint32_t)(((v_i == 2) ? ((int32_t)19) : ((int32_t)20)))));
}
GA_PORT_INLINE bool port_surface_clock_base(int32_t v_i) {
    return (v_i == 0);
}
GA_PORT_INLINE int32_t port_surface_clock_angle(int32_t v_tick, int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)((uint32_t)(((int32_t)((uint32_t)(v_tick) + (uint32_t)(((int32_t)2))))) + (uint32_t)(v_i)))) - (uint32_t)(1)));
}
GA_PORT_INLINE float port_surface_clock_left(float v_x, float v_inset) {
    return (v_x + v_inset);
}
GA_PORT_INLINE float port_surface_clock_top(float v_y, float v_inset) {
    return (v_y + v_inset);
}
GA_PORT_INLINE float port_surface_clock_right(float v_x, float v_w, float v_inset) {
    return ((v_x + v_w) - v_inset);
}
GA_PORT_INLINE float port_surface_clock_bottom(float v_y, float v_w, float v_inset) {
    return ((v_y + v_w) - v_inset);
}
GA_PORT_INLINE bool port_surface_clock_bare(int32_t v_op) {
    return ((v_op & ((int32_t)2048)) != 0);
}
GA_PORT_INLINE int32_t port_surface_hour_angle(int32_t v_tick) {
    return ((int32_t)((uint32_t)(v_tick) + (uint32_t)(((int32_t)0))));
}
GA_PORT_INLINE int32_t port_surface_minute_angle(int32_t v_tick) {
    return ((int32_t)((uint32_t)(v_tick) + (uint32_t)(((int32_t)1))));
}
GA_PORT_INLINE bool port_surface_clock_no_seconds(int32_t v_op) {
    return ((v_op & ((int32_t)256)) == 0);
}
GA_PORT_INLINE int32_t port_surface_second_angle(int32_t v_tick) {
    return ((int32_t)((uint32_t)(v_tick) + (uint32_t)(((int32_t)4))));
}
GA_PORT_INLINE float port_surface_month_right(float v_x, float v_w) {
    return (v_x + v_w);
}
GA_PORT_INLINE float port_surface_month_bottom(float v_y, float v_h) {
    return (v_y + v_h);
}
GA_PORT_INLINE int32_t port_surface_app_data(int32_t v_row) {
    return ((int32_t)((uint32_t)(v_row) + (uint32_t)(((int32_t)9))));
}
GA_PORT_INLINE bool port_surface_folder_lens(int32_t v_op) {
    return ((v_op & ((int32_t)4096)) != 0);
}
GA_PORT_INLINE int32_t port_surface_folder_left(float v_x) {
    return gp_round(v_x);
}
GA_PORT_INLINE int32_t port_surface_folder_top(float v_y) {
    return gp_round(v_y);
}
GA_PORT_INLINE int32_t port_surface_folder_size(float v_w) {
    return gp_round(v_w);
}
GA_PORT_INLINE float port_surface_folder_right(float v_x, float v_w) {
    return (v_x + v_w);
}
GA_PORT_INLINE float port_surface_folder_bottom(float v_y, float v_w) {
    return (v_y + v_w);
}
GA_PORT_INLINE bool port_surface_empty_replay(int32_t v_end) {
    return (v_end == 0);
}
GA_PORT_INLINE bool port_surface_replay_app(int32_t v_kind) {
    return (v_kind == 1);
}
GA_PORT_INLINE int32_t port_surface_replay_row(int32_t v_i) {
    return ((int32_t)((uint32_t)(v_i) * (uint32_t)(((int32_t)32))));
}
GA_PORT_INLINE int32_t port_surface_replay_opcode(int32_t v_row) {
    return ((int32_t)((uint32_t)(v_row) + (uint32_t)(((int32_t)0))));
}
GA_PORT_INLINE int32_t port_surface_plate_slot(int32_t v_kind) {
    return ((int32_t)((uint32_t)(v_kind) - (uint32_t)(3)));
}
GA_PORT_INLINE int32_t port_surface_plate_fill(float v_border) {
    return ((v_border == 0) ? -14869217 : -266527457);
}
GA_PORT_INLINE float port_surface_plate_right(float v_x, float v_w) {
    return (v_x + v_w);
}
GA_PORT_INLINE float port_surface_plate_bottom(float v_y, float v_h) {
    return (v_y + v_h);
}
GA_PORT_INLINE int32_t port_surface_tile_opacity(float v_alpha) {
    return ((v_alpha == 1) ? ((int32_t)3211263) : ((gp_cast((255 * v_alpha)) | ((int32_t)((uint32_t)(gp_round((255 * v_alpha))) << ((8) & 31)))) | ((int32_t)((uint32_t)(gp_round((48 * v_alpha))) << ((16) & 31)))));
}
GA_PORT_INLINE bool port_surface_frame_repeat(int32_t v_result) {
    return (v_result < 0);
}
GA_PORT_INLINE int32_t port_surface_frame_count(int32_t v_result) {
    return gp_abs(v_result);
}
GA_PORT_INLINE bool port_surface_frame_waiting(int32_t v_count) {
    return (v_count > 0);
}
GA_PORT_INLINE bool port_surface_frame_animating(int32_t v_result) {
    return (v_result < 0);
}
GA_PORT_INLINE int32_t port_surface_frame_delay(int32_t v_wait) {
    return ((v_wait > 0) ? v_wait : -1);
}
GA_PORT_INLINE bool port_surface_frame_haptic(int32_t v_count) {
    return (v_count > 0);
}
GA_PORT_INLINE bool port_surface_frame_no_left(int32_t v_count) {
    return (v_count == 0);
}
GA_PORT_INLINE bool port_surface_frame_no_pan(int32_t v_count) {
    return (v_count == 0);
}
GA_PORT_INLINE bool port_surface_frame_no_focus(int32_t v_count) {
    return (v_count == 0);
}
GA_PORT_INLINE bool port_surface_frame_invalidate(int32_t v_shade, int32_t v_locateSlot) {
    return ((v_shade != 0) || (v_locateSlot >= 0));
}
GA_PORT_INLINE bool port_surface_frame_more(int32_t v_i, int32_t v_count) {
    return (v_i < v_count);
}
GA_PORT_INLINE int32_t port_surface_frame_row(int32_t v_i) {
    return ((int32_t)((uint32_t)(v_i) * (uint32_t)(((int32_t)32))));
}
GA_PORT_INLINE int32_t port_surface_frame_data(int32_t v_row) {
    return ((int32_t)((uint32_t)(v_row) + (uint32_t)(((int32_t)9))));
}
GA_PORT_INLINE int32_t port_surface_frame_opcode(int32_t v_row) {
    return ((int32_t)((uint32_t)(v_row) + (uint32_t)(((int32_t)0))));
}
GA_PORT_INLINE bool port_surface_frame_skip(int32_t v_op) {
    return (v_op == 0);
}
GA_PORT_INLINE int32_t port_surface_frame_kind(int32_t v_op) {
    return (v_op & ((int32_t)15));
}
GA_PORT_INLINE bool port_surface_frame_restore(int32_t v_kind) {
    return (v_kind == 9);
}
GA_PORT_INLINE bool port_surface_frame_retained(int32_t v_kind) {
    return (v_kind == 10);
}
GA_PORT_INLINE bool port_surface_frame_app(int32_t v_kind) {
    return (v_kind == 1);
}
GA_PORT_INLINE bool port_surface_frame_focus(int32_t v_op) {
    return ((v_op & ((int32_t)32)) != 0);
}
GA_PORT_INLINE bool port_surface_page_start(int32_t v_kind) {
    return (v_kind == 8);
}
GA_PORT_INLINE bool port_surface_page_rotate(int32_t v_op) {
    return ((v_op & ((int32_t)262144)) != 0);
}
GA_PORT_INLINE bool port_surface_page_flip(int32_t v_op) {
    return ((v_op & ((int32_t)524288)) != 0);
}
GA_PORT_INLINE float port_surface_camera_z(float v_d) {
    return (-8 * v_d);
}
GA_PORT_INLINE float port_surface_camera_rotation(float v_h) {
    return (-(v_h));
}
GA_PORT_INLINE float port_surface_camera_x(float v_x) {
    return (-(v_x));
}
GA_PORT_INLINE float port_surface_camera_y(float v_y) {
    return (-(v_y));
}
GA_PORT_INLINE bool port_surface_page_scale(int32_t v_op) {
    return ((v_op & ((int32_t)1048576)) != 0);
}
GA_PORT_INLINE bool port_surface_widget_hosted(int32_t v_op) {
    return ((v_op & ((int32_t)64)) != 0);
}
GA_PORT_INLINE float port_surface_widget_side(float v_w, float v_h) {
    return gp_fmin(v_w, v_h);
}
GA_PORT_INLINE int32_t port_surface_widget_corner(int32_t v_at) {
    return ((int32_t)((uint32_t)(v_at) + (uint32_t)(((int32_t)10))));
}
GA_PORT_INLINE int32_t port_surface_widget_edge(int32_t v_at) {
    return ((int32_t)((uint32_t)(v_at) + (uint32_t)(((int32_t)11))));
}
GA_PORT_INLINE bool port_surface_widget_clock(int32_t v_kind) {
    return (v_kind == 3);
}
GA_PORT_INLINE int32_t port_surface_drop_color(int32_t v_op) {
    return (((v_op & ((int32_t)4194304)) == 0) ? -1056964609 : -7670308);
}
GA_PORT_INLINE float port_texture_dot_x(int32_t v_px) {
    return (v_px * 0x1.0p-1f);
}
GA_PORT_INLINE float port_texture_dot_y(int32_t v_px) {
    return (v_px * 0x1.0p-1f);
}
GA_PORT_INLINE int32_t port_weather_dp_slot(int32_t v_n) {
    return ((int32_t)((uint32_t)(((int32_t)16)) + (uint32_t)(v_n)));
}
GA_PORT_INLINE bool port_weather_skip_bitmap(int32_t v_mask, int32_t v_i) {
    return ((v_mask & ((int32_t)((uint32_t)(1) << ((v_i) & 31)))) == 0);
}
GA_PORT_INLINE int32_t port_weather_bitmap_bit(int32_t v_i) {
    return ((int32_t)((uint32_t)(1) << ((v_i) & 31)));
}
GA_PORT_INLINE bool port_weather_more_cards(int32_t v_i, int32_t v_n) {
    return (v_i < v_n);
}
GA_PORT_INLINE int32_t port_weather_card_condition(int32_t v_index) {
    return ((int32_t)((uint32_t)(3) * (uint32_t)(v_index)));
}
GA_PORT_INLINE int32_t port_weather_card_degrees(int32_t v_index) {
    return ((int32_t)((uint32_t)(((int32_t)((uint32_t)(3) * (uint32_t)(v_index)))) + (uint32_t)(1)));
}
GA_PORT_INLINE int32_t port_weather_card_range(int32_t v_index) {
    return ((int32_t)((uint32_t)(((int32_t)((uint32_t)(3) * (uint32_t)(v_index)))) + (uint32_t)(2)));
}
GA_PORT_INLINE bool port_weather_read_hour(int32_t v_i) {
    return (v_i < ((int32_t)24));
}
GA_PORT_INLINE int32_t port_weather_hour_time(int32_t v_offset, int32_t v_i) {
    return ((int32_t)((uint32_t)(v_offset) + (uint32_t)(v_i)));
}
GA_PORT_INLINE bool port_weather_read_day(int32_t v_i) {
    return (v_i < ((int32_t)10));
}
GA_PORT_INLINE int32_t port_weather_day_time(int32_t v_offset, int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)((uint32_t)(v_offset) + (uint32_t)(((int32_t)24))))) + (uint32_t)(v_i)));
}
GA_PORT_INLINE bool port_weather_more_hour_rows(int32_t v_at) {
    return (v_at < ((int32_t)237));
}
GA_PORT_INLINE int32_t port_weather_hour_label_slot(int32_t v_at) {
    return ((int32_t)((uint32_t)(v_at) + (uint32_t)(((int32_t)0))));
}
GA_PORT_INLINE int32_t port_weather_hour_icon_slot(int32_t v_at) {
    return ((int32_t)((uint32_t)(v_at) + (uint32_t)(((int32_t)1))));
}
GA_PORT_INLINE int32_t port_weather_hour_chance_slot(int32_t v_at) {
    return ((int32_t)((uint32_t)(v_at) + (uint32_t)(((int32_t)2))));
}
GA_PORT_INLINE int32_t port_weather_hour_degrees_slot(int32_t v_at) {
    return ((int32_t)((uint32_t)(v_at) + (uint32_t)(((int32_t)3))));
}
GA_PORT_INLINE bool port_weather_more_day_rows(int32_t v_at) {
    return (v_at < ((int32_t)297));
}
GA_PORT_INLINE int32_t port_weather_day_label_slot(int32_t v_at) {
    return ((int32_t)((uint32_t)(v_at) + (uint32_t)(((int32_t)0))));
}
GA_PORT_INLINE int32_t port_weather_day_icon_slot(int32_t v_at) {
    return ((int32_t)((uint32_t)(v_at) + (uint32_t)(((int32_t)1))));
}
GA_PORT_INLINE int32_t port_weather_day_low_slot(int32_t v_at) {
    return ((int32_t)((uint32_t)(v_at) + (uint32_t)(((int32_t)2))));
}
GA_PORT_INLINE int32_t port_weather_day_high_slot(int32_t v_at) {
    return ((int32_t)((uint32_t)(v_at) + (uint32_t)(((int32_t)3))));
}
GA_PORT_INLINE int32_t port_weather_band_left_slot(int32_t v_row) {
    return ((int32_t)((uint32_t)(v_row) + (uint32_t)(((int32_t)4))));
}
GA_PORT_INLINE int32_t port_weather_band_right_slot(int32_t v_row) {
    return ((int32_t)((uint32_t)(v_row) + (uint32_t)(((int32_t)5))));
}
GA_PORT_INLINE bool port_widget_inventory_positive(int32_t v_id) {
    return (v_id > 0);
}
GA_PORT_INLINE int32_t port_widget_provider_category(int32_t v_i) {
    return ((int32_t)((uint32_t)(2) * (uint32_t)(v_i)));
}
GA_PORT_INLINE int32_t port_widget_provider_features(int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)((uint32_t)(2) * (uint32_t)(v_i)))) + (uint32_t)(1)));
}
GA_PORT_INLINE bool port_widget_provider_more(int32_t v_i, int32_t v_count) {
    return (v_i < v_count);
}
GA_PORT_INLINE int32_t port_widget_picker_capacity(int32_t v_count) {
    return ((int32_t)((uint32_t)(((int32_t)((uint32_t)(((int32_t)((uint32_t)(v_count) + (uint32_t)(((int32_t)((uint32_t)(2) * (uint32_t)((((int32_t)((uint32_t)(v_count) + (uint32_t)(31))) / 32)))))))) + (uint32_t)(1)))) + (uint32_t)(v_count)));
}
GA_PORT_INLINE bool port_widget_update_more(int32_t v_i) {
    return (v_i < 2);
}
GA_PORT_INLINE bool port_widget_update_hidden(int32_t v_shown, int32_t v_i) {
    return ((v_shown & ((int32_t)((uint32_t)(1) << ((v_i) & 31)))) == 0);
}
GA_PORT_INLINE bool port_widget_update_size(int32_t v_dirty) {
    return ((v_dirty & ((int32_t)1)) != 0);
}
GA_PORT_INLINE bool port_widget_update_publish(int32_t v_dirty) {
    return ((v_dirty & ((int32_t)65536)) != 0);
}
GA_PORT_INLINE bool port_widget_update_edit(int32_t v_dirty) {
    return ((v_dirty & ((int32_t)131072)) != 0);
}
GA_PORT_INLINE bool port_widget_update_pose(int32_t v_dirty) {
    return ((v_dirty & ((int32_t)128)) != 0);
}
GA_PORT_INLINE bool port_widget_update_position(int32_t v_dirty) {
    return ((v_dirty & ((int32_t)2)) != 0);
}
GA_PORT_INLINE bool port_widget_update_pivot(int32_t v_dirty) {
    return ((v_dirty & ((int32_t)4)) != 0);
}
GA_PORT_INLINE bool port_widget_update_rotation(int32_t v_dirty) {
    return ((v_dirty & ((int32_t)8)) != 0);
}
GA_PORT_INLINE bool port_widget_update_tilt(int32_t v_dirty) {
    return ((v_dirty & ((int32_t)16)) != 0);
}
GA_PORT_INLINE bool port_widget_update_scale(int32_t v_dirty) {
    return ((v_dirty & ((int32_t)32)) != 0);
}
GA_PORT_INLINE bool port_widget_update_alpha(int32_t v_dirty) {
    return ((v_dirty & ((int32_t)64)) != 0);
}
GA_PORT_INLINE int32_t port_feed_span_offset(int32_t v_span, int32_t v_key) {
    return ((int32_t)((uint32_t)(((int32_t)((uint32_t)(v_span) + (uint32_t)(v_key)))) * (uint32_t)(4)));
}
GA_PORT_INLINE bool port_feed_ignored(int32_t v_effects) {
    return (v_effects == 0);
}
GA_PORT_INLINE bool port_feed_hide_picker(int32_t v_effects) {
    return ((v_effects & ((int32_t)4)) != 0);
}
GA_PORT_INLINE bool port_feed_scroll_top(int32_t v_effects) {
    return ((v_effects & ((int32_t)16)) != 0);
}
GA_PORT_INLINE bool port_feed_persist(int32_t v_effects) {
    return ((v_effects & ((int32_t)8)) != 0);
}
GA_PORT_INLINE bool port_feed_open_picker(int32_t v_effects) {
    return ((v_effects & ((int32_t)2)) != 0);
}
GA_PORT_INLINE bool port_feed_fade_out(int32_t v_effects) {
    return ((v_effects & ((int32_t)64)) != 0);
}
GA_PORT_INLINE bool port_feed_render_now(int32_t v_effects) {
    return ((v_effects & ((int32_t)1)) != 0);
}
GA_PORT_INLINE bool port_feed_fade_in(int32_t v_effects) {
    return ((v_effects & ((int32_t)32)) != 0);
}
GA_PORT_INLINE bool port_feed_wrap_clock(int32_t v_effects) {
    return ((v_effects & ((int32_t)128)) != 0);
}
GA_PORT_INLINE bool port_feed_empty_row(int32_t v_effects) {
    return ((v_effects & ((int32_t)256)) != 0);
}
