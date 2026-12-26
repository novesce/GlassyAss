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
GA_PORT_INLINE bool port_customize_has_row(int32_t v_start, int32_t v_size) {
    return (v_start < v_size);
}
GA_PORT_INLINE int32_t port_customize_used(int32_t v_count, int32_t v_size, int32_t v_start) {
    return gp_min(v_count, ((int32_t)((uint32_t)(v_size) - (uint32_t)(v_start))));
}
GA_PORT_INLINE bool port_customize_valid(int32_t v_i, int32_t v_used) {
    return (v_i < v_used);
}
GA_PORT_INLINE int32_t port_customize_index(int32_t v_start, int32_t v_i) {
    return ((int32_t)((uint32_t)(v_start) + (uint32_t)(v_i)));
}
GA_PORT_INLINE bool port_customize_has_gap(int32_t v_used, int32_t v_count) {
    return (v_used < v_count);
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
GA_PORT_INLINE int32_t port_widget_filter_words(int32_t v_count) {
    return ((int32_t)((uint32_t)(v_count) + (uint32_t)(((int32_t)((uint32_t)(2) * (uint32_t)((((int32_t)((uint32_t)(v_count) + (uint32_t)(31))) / 32)))))));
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
