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
