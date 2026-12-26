// SPDX-License-Identifier: GPL-3.0-only
// Generated from tools/port/Reviewed.java by tools/port/review.sh.
#pragma once
#include "../../native/port_int.h"
GA_PORT_INLINE int32_t port_legacy_min_columns(int32_t v_columns) {
    return gp_max(4, v_columns);
}
GA_PORT_INLINE bool port_legacy_custom_size(int32_t v_requested, int32_t v_scale) {
    return ((v_requested != 0) || (v_scale != 100));
}
GA_PORT_INLINE int32_t port_legacy_limit_side(int32_t v_side, int32_t v_max) {
    return gp_min(v_side, v_max);
}
GA_PORT_INLINE bool port_legacy_view_changed(bool v_vertical, int32_t v_state) {
    return (v_vertical != ((v_state & ((int32_t)2)) != 0));
}
GA_PORT_INLINE bool port_legacy_labels(bool v_vertical, int32_t v_state) {
    return (v_vertical || ((v_state & ((int32_t)8)) != 0));
}
GA_PORT_INLINE int32_t port_legacy_first(int32_t v_state, int32_t v_old, int32_t v_current, int32_t v_size) {
    return (((v_state & ((int32_t)16)) != 0) ? v_old : ((int32_t)((uint32_t)(v_current) * (uint32_t)(v_size))));
}
GA_PORT_INLINE int32_t port_legacy_visible(bool v_vertical, int32_t v_count, int32_t v_size, int32_t v_first) {
    return (v_vertical ? v_count : gp_min(v_size, gp_max(0, ((int32_t)((uint32_t)(v_count) - (uint32_t)(v_first))))));
}
GA_PORT_INLINE bool port_legacy_has_next(bool v_vertical, int32_t v_current, int32_t v_total) {
    return ((!(v_vertical)) && (((int32_t)((uint32_t)(v_current) + (uint32_t)(1))) < v_total));
}
GA_PORT_INLINE int32_t port_legacy_nav(bool v_vertical, int32_t v_total) {
    return (v_vertical ? 2 : ((v_total == 1) ? 0 : 1));
}
GA_PORT_INLINE int32_t port_legacy_app_mode(int32_t v_state, bool v_vertical) {
    return (((v_state & ((int32_t)4)) == 0) ? 0 : (v_vertical ? 1 : 2));
}
GA_PORT_INLINE int32_t port_legacy_redraw(bool v_changed, int32_t v_old, int32_t v_first, int32_t v_count) {
    return ((v_changed || (v_old != v_first)) ? ((v_count == 0) ? 2 : 1) : 0);
}
GA_PORT_INLINE int32_t port_legacy_columns(int32_t v_w) {
    return ((v_w < 288) ? 3 : ((v_w < 460) ? 4 : ((v_w < 540) ? 5 : ((v_w < 640) ? 6 : ((v_w < 720) ? 7 : 8)))));
}
GA_PORT_INLINE int32_t port_legacy_icon_dp(int32_t v_h, int32_t v_w) {
    return (((v_h < 360) || (v_w < 288)) ? 36 : 52);
}
GA_PORT_INLINE int32_t port_legacy_scale(int32_t v_density, int32_t v_dp) {
    return ((int32_t)((int32_t)(((int32_t)((uint32_t)(((int32_t)((uint32_t)(gp_max(64, gp_min(2048, v_density))) * (uint32_t)(v_dp)))) + (uint32_t)(128)))) >> ((8) & 31)));
}
GA_PORT_INLINE int32_t port_legacy_icon_px(int32_t v_heap, int32_t v_px) {
    return gp_max(20, gp_min(((v_heap < 24) ? 48 : 80), v_px));
}
GA_PORT_INLINE int32_t port_legacy_cache_kb(int32_t v_heap) {
    return ((v_heap < 16) ? 128 : ((v_heap < 32) ? 256 : ((v_heap < 64) ? 512 : 1024)));
}
GA_PORT_INLINE int32_t port_legacy_capacity(int32_t v_kb, int32_t v_px) {
    return ((int32_t)((int32_t)(v_kb) >> ((((v_px <= 32) ? 2 : ((v_px <= 45) ? 3 : ((v_px <= 64) ? 4 : 5)))) & 31)));
}
GA_PORT_INLINE int32_t port_legacy_layout(int32_t v_cols, int32_t v_px, int32_t v_count) {
    return ((v_cols | ((int32_t)((uint32_t)(v_px) << ((8) & 31)))) | ((int32_t)((uint32_t)(gp_min(96, v_count)) << ((16) & 31))));
}
GA_PORT_INLINE int32_t port_legacy_icon_size(int32_t v_sizes) {
    return (((int32_t)((int32_t)(v_sizes) >> ((8) & 31))) & 255);
}
GA_PORT_INLINE int32_t port_legacy_icon_end(int32_t v_edge) {
    return ((int32_t)((uint32_t)(v_edge) - (uint32_t)((v_edge / 10))));
}
GA_PORT_INLINE int32_t port_legacy_cache_limit(int32_t v_sizes) {
    return ((int32_t)((int32_t)(v_sizes) >> ((16) & 31)));
}
GA_PORT_INLINE int32_t port_legacy_unpack_columns(int32_t v_sizes) {
    return (v_sizes & 255);
}
GA_PORT_INLINE int32_t port_legacy_motion(int32_t v_flags, int32_t v_a, int32_t v_b) {
    return (((((v_flags & ((int32_t)1)) == 0) && (v_a >= 96)) && (v_b >= 2)) ? 1 : 0);
}
GA_PORT_INLINE bool port_legacy_power(int32_t v_flags) {
    return (((v_flags & ((int32_t)4)) != 0) && ((v_flags & ((int32_t)2)) == 0));
}
GA_PORT_INLINE int32_t port_legacy_center(int32_t v_a, int32_t v_edge) {
    return (((int32_t)((uint32_t)(v_a) - (uint32_t)(v_edge))) / 2);
}
GA_PORT_INLINE int32_t port_legacy_inset(int32_t v_padding, int32_t v_b, int32_t v_edge) {
    return gp_min(v_padding, ((int32_t)((uint32_t)(v_b) - (uint32_t)(v_edge))));
}
GA_PORT_INLINE int32_t port_legacy_catalog_header(int32_t v_count) {
    return ((int32_t)((uint32_t)(28) + (uint32_t)(((int32_t)((uint32_t)(16) * (uint32_t)(v_count))))));
}
GA_PORT_INLINE int32_t port_legacy_catalog_bytes(int32_t v_header, int32_t v_units) {
    return ((int32_t)((uint32_t)(v_header) + (uint32_t)(((int32_t)((uint32_t)(2) * (uint32_t)(v_units))))));
}
GA_PORT_INLINE int32_t port_legacy_catalog_order(int32_t v_count) {
    return ((int32_t)((uint32_t)(8) + (uint32_t)(((int32_t)((uint32_t)(8) * (uint32_t)(v_count))))));
}
GA_PORT_INLINE int32_t port_legacy_catalog_scratch(int32_t v_order, int32_t v_count) {
    return ((int32_t)((uint32_t)(v_order) + (uint32_t)(((int32_t)((uint32_t)(4) * (uint32_t)(v_count))))));
}
GA_PORT_INLINE int32_t port_legacy_catalog_text_start(int32_t v_header) {
    return (v_header / 2);
}
GA_PORT_INLINE bool port_legacy_cycle_continues(int32_t v_src, int32_t v_i) {
    return (v_src != v_i);
}
GA_PORT_INLINE bool port_legacy_row_outside(int32_t v_i, int32_t v_count) {
    return ((v_i < 0) || (v_i >= v_count));
}
GA_PORT_INLINE int32_t port_legacy_desktop_slot(int32_t v_i) {
    return ((int32_t)((uint32_t)(5) + (uint32_t)(v_i)));
}
GA_PORT_INLINE bool port_legacy_input_library(int32_t v_state) {
    return ((v_state & ((int32_t)1)) != 0);
}
GA_PORT_INLINE bool port_legacy_input_text(int32_t v_action) {
    return (v_action == ((int32_t)-6));
}
GA_PORT_INLINE int32_t port_legacy_text_command(int32_t v_state) {
    return (((v_state & ((int32_t)16)) != 0) ? 0 : (((int32_t)8) | ((int32_t)16)));
}
GA_PORT_INLINE bool port_legacy_input_open_search(int32_t v_action, bool v_library) {
    return ((v_action == ((int32_t)-3)) && (!(v_library)));
}
GA_PORT_INLINE bool port_legacy_input_unhandled_back(int32_t v_action, int32_t v_first, int32_t v_state) {
    return (((v_action == ((int32_t)-4)) && (v_first == 0)) && ((v_state & ((((int32_t)1) | ((int32_t)8)) | ((int32_t)4))) == 0));
}
GA_PORT_INLINE bool port_legacy_input_home(int32_t v_action) {
    return (((v_action == ((int32_t)-5)) || (v_action == ((int32_t)-4))) || (v_action == ((int32_t)-3)));
}
GA_PORT_INLINE int32_t port_legacy_home_command(bool v_library, int32_t v_state) {
    return ((((((int32_t)8) | ((int32_t)512)) | (v_library ? ((int32_t)64) : 0)) | (((v_state & ((int32_t)8)) != 0) ? ((int32_t)128) : 0)) | (((v_state & ((int32_t)4)) != 0) ? ((int32_t)256) : 0));
}
GA_PORT_INLINE bool port_legacy_input_pointer(int32_t v_action) {
    return ((v_action != ((int32_t)-1)) && (v_action != ((int32_t)-2)));
}
GA_PORT_INLINE bool port_legacy_input_cancelled(int32_t v_state) {
    return ((v_state & ((int32_t)2)) != 0);
}
GA_PORT_INLINE bool port_legacy_no_swipe(bool v_swipe, bool v_up) {
    return ((!(v_swipe)) && (!(v_up)));
}
GA_PORT_INLINE int32_t port_legacy_swipe_library(int32_t v_flags) {
    return (v_flags | ((int32_t)16));
}
GA_PORT_INLINE int32_t port_legacy_turn_offset(int32_t v_action, int32_t v_first, int32_t v_size) {
    return ((v_action == ((int32_t)-2)) ? ((int32_t)((uint32_t)(v_first) + (uint32_t)(v_size))) : ((int32_t)((uint32_t)(v_first) - (uint32_t)(v_size))));
}
GA_PORT_INLINE bool port_legacy_auto_columns(int32_t v_requested) {
    return (v_requested == 0);
}
GA_PORT_INLINE int32_t port_legacy_grid_capacity(int32_t v_rows, int32_t v_columns) {
    return ((int32_t)((uint32_t)(v_rows) * (uint32_t)(v_columns)));
}
GA_PORT_INLINE int32_t port_legacy_cell_space(int32_t v_height, int32_t v_side) {
    return ((int32_t)((uint32_t)(v_height) - (uint32_t)(v_side)));
}
GA_PORT_INLINE int32_t port_legacy_stage_layout(int32_t v_state) {
    return (v_state | ((int32_t)16));
}
GA_PORT_INLINE bool port_legacy_frame_library(int32_t v_state) {
    return ((v_state & ((int32_t)1)) != 0);
}
GA_PORT_INLINE bool port_legacy_frame_empty(int32_t v_count) {
    return (v_count == 0);
}
GA_PORT_INLINE int32_t port_legacy_last_row(int32_t v_count) {
    return ((int32_t)((uint32_t)(v_count) - (uint32_t)(1)));
}
GA_PORT_INLINE int32_t port_legacy_last_page(int32_t v_total) {
    return ((int32_t)((uint32_t)(v_total) - (uint32_t)(1)));
}
GA_PORT_INLINE int32_t port_legacy_page_number(int32_t v_current) {
    return ((int32_t)((uint32_t)(v_current) + (uint32_t)(1)));
}
GA_PORT_INLINE bool port_legacy_has_previous(int32_t v_current) {
    return (v_current > 0);
}
GA_PORT_INLINE int32_t port_legacy_row_height(bool v_vertical, int32_t v_libraryHeight, int32_t v_height) {
    return (v_vertical ? v_libraryHeight : v_height);
}
GA_PORT_INLINE int32_t port_legacy_row_top(bool v_vertical, int32_t v_libraryTop, int32_t v_top) {
    return (v_vertical ? v_libraryTop : v_top);
}
GA_PORT_INLINE int32_t port_legacy_label_shadow(bool v_labels, int32_t v_shadow) {
    return (v_labels ? v_shadow : 0);
}
GA_PORT_INLINE int32_t port_legacy_label_shade(bool v_labels) {
    return (v_labels ? -1728053248 : 0);
}
GA_PORT_INLINE bool port_legacy_original_hint(int32_t v_palette) {
    return (v_palette == 0);
}
GA_PORT_INLINE int32_t port_legacy_glass_top(int32_t v_palette) {
    return ((v_palette == 0) ? 1429034619 : 1157627903);
}
GA_PORT_INLINE bool port_legacy_original_glass_bottom(int32_t v_palette) {
    return (v_palette == 0);
}
GA_PORT_INLINE int32_t port_legacy_baked_backdrop(int32_t v_palette) {
    return ((v_palette == 0) ? 1 : 0);
}
GA_PORT_INLINE int32_t port_legacy_scroll_enabled(bool v_vertical) {
    return (v_vertical ? 1 : 0);
}
GA_PORT_INLINE bool port_legacy_style_toggle(int32_t v_action) {
    return (v_action == 3);
}
GA_PORT_INLINE int32_t port_legacy_toggle_labels(bool v_names) {
    return (v_names ? 0 : 1);
}
GA_PORT_INLINE bool port_legacy_style_reset(int32_t v_action) {
    return (v_action == 4);
}
GA_PORT_INLINE bool port_legacy_style_missing_choice(int32_t v_choice) {
    return (v_choice < 0);
}
GA_PORT_INLINE bool port_legacy_style_palette_limit(int32_t v_action) {
    return (v_action == 0);
}
GA_PORT_INLINE bool port_legacy_style_palette(int32_t v_action) {
    return (v_action == 0);
}
GA_PORT_INLINE bool port_legacy_style_columns(int32_t v_action) {
    return (v_action == 1);
}
GA_PORT_INLINE int32_t port_legacy_style_column_value(int32_t v_choice) {
    return ((v_choice == 0) ? 0 : ((int32_t)((uint32_t)(v_choice) + (uint32_t)(2))));
}
GA_PORT_INLINE int32_t port_legacy_style_scale(int32_t v_action, int32_t v_choice) {
    return ((v_action == 2) ? ((int32_t)((uint32_t)(80) + (uint32_t)(((int32_t)((uint32_t)(v_choice) * (uint32_t)(10)))))) : -1);
}
GA_PORT_INLINE int32_t port_legacy_pixel_slot(int32_t v_i) {
    return ((int32_t)((uint32_t)(((int32_t)8)) + (uint32_t)(v_i)));
}
GA_PORT_INLINE int32_t port_legacy_enable_animation(bool v_animate) {
    return (v_animate ? 1 : 0);
}
GA_PORT_INLINE int32_t port_legacy_attach_edge(int32_t v_sizes) {
    return (((int32_t)((int32_t)(v_sizes) >> ((8) & 31))) & 255);
}
GA_PORT_INLINE int32_t port_legacy_original_index(int32_t v_word) {
    return (v_word & 65535);
}
GA_PORT_INLINE bool port_legacy_projection_outside(int32_t v_i, int32_t v_count) {
    return ((v_i < 0) || (v_i >= v_count));
}
GA_PORT_INLINE bool port_legacy_projection_desktop(bool v_search) {
    return (!(v_search));
}
GA_PORT_INLINE int32_t port_legacy_projection_slot(int32_t v_i) {
    return ((int32_t)((uint32_t)(5) + (uint32_t)(v_i)));
}
GA_PORT_INLINE bool port_legacy_search_failed(int32_t v_n) {
    return (v_n < 0);
}
GA_PORT_INLINE bool port_legacy_check_dock_space(bool v_remove) {
    return (!(v_remove));
}
GA_PORT_INLINE bool port_legacy_add_pin(bool v_remove) {
    return (!(v_remove));
}
GA_PORT_INLINE int32_t port_legacy_pin_feedback(bool v_library, bool v_remove) {
    return ((!(v_library)) ? ((int32_t)32) : (v_remove ? ((int32_t)24) : ((int32_t)16)));
}
GA_PORT_INLINE bool port_legacy_has_pin_target(int32_t v_target) {
    return (v_target >= 0);
}
GA_PORT_INLINE bool port_legacy_remove_target(int32_t v_target) {
    return (v_target >= 0);
}
GA_PORT_INLINE bool port_legacy_pin_rejected(int32_t v_feedback) {
    return (v_feedback < 0);
}
GA_PORT_INLINE bool port_legacy_dock_full(int32_t v_feedback) {
    return (v_feedback == ((int32_t)8));
}
GA_PORT_INLINE bool port_legacy_more_pins(int32_t v_i, int32_t v_count) {
    return (v_i < v_count);
}
GA_PORT_INLINE int32_t port_legacy_adapter_row(int32_t v_first, int32_t v_i) {
    return ((int32_t)((uint32_t)(v_first) + (uint32_t)(v_i)));
}
