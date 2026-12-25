// SPDX-License-Identifier: GPL-3.0-only
// C23 Runtime API Compatibility, Dynamic NDK Symbol Loader, Icon Tile/Badge
// Compositor, and Legacy SharedPreferences XML Migrator.
#pragma once

#include "../core/ipc_protocol.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// ABI-identical layout to Android NDK AHardwareBuffer_Desc (40 bytes).
struct ga_ahb_desc {
    uint32_t width;
    uint32_t height;
    uint32_t layers;
    uint32_t format;
    uint64_t usage;
    uint32_t stride;
    uint32_t rfu0;
    uint64_t rfu1;
};
_Static_assert(sizeof(struct ga_ahb_desc) == 40, "ga_ahb_desc must match AHardwareBuffer_Desc");

typedef void (*ga_choreographer_cb64_fn)(int64_t frame_time_nanos, void *data);
typedef void (*ga_vk_void_fn)(void);

typedef void     (*ga_pfn_choreographer_post64)(void *choreographer, ga_choreographer_cb64_fn cb, void *data);
typedef void *   (*ga_pfn_perf_get_manager)(void);
typedef void *   (*ga_pfn_perf_create_session)(void *manager, const int32_t *tids, size_t count, int64_t target_ns);
typedef int      (*ga_pfn_perf_update_target)(void *session, int64_t target_ns);
typedef int      (*ga_pfn_perf_report_actual)(void *session, int64_t actual_ns);
typedef void     (*ga_pfn_perf_close_session)(void *session);
typedef int      (*ga_pfn_ahb_allocate)(const struct ga_ahb_desc *desc, void **out_buffer);
typedef void     (*ga_pfn_ahb_release)(void *buffer);
typedef void     (*ga_pfn_ahb_describe)(const void *buffer, struct ga_ahb_desc *out_desc);
typedef int32_t  (*ga_pfn_window_set_frame_rate)(void *window, float frame_rate, int8_t compatibility);
typedef void     (*ga_pfn_trace_begin)(const char *section_name);
typedef void     (*ga_pfn_trace_end)(void);
typedef bool     (*ga_pfn_trace_is_enabled)(void);
typedef ga_vk_void_fn (*ga_pfn_vk_get_instance_proc_addr)(void *instance, const char *name);
typedef int      (*ga_pfn_android_log_write)(int prio, const char *tag, const char *text);

struct ga_compat_table {
    int32_t api_level;
    void *lib_android;
    void *lib_vulkan;
    void *lib_log;

    // libandroid.so
    ga_pfn_choreographer_post64     choreographer_post_frame_callback64;
    ga_pfn_perf_get_manager         perf_hint_get_manager;
    ga_pfn_perf_create_session      perf_hint_create_session;
    ga_pfn_perf_update_target       perf_hint_update_target_work_duration;
    ga_pfn_perf_report_actual       perf_hint_report_actual_work_duration;
    ga_pfn_perf_close_session       perf_hint_close_session;
    ga_pfn_ahb_allocate             ahb_allocate;
    ga_pfn_ahb_release              ahb_release;
    ga_pfn_ahb_describe             ahb_describe;
    ga_pfn_window_set_frame_rate    window_set_frame_rate;
    ga_pfn_trace_begin              trace_begin_section;
    ga_pfn_trace_end                trace_end_section;
    ga_pfn_trace_is_enabled         trace_is_enabled;

    // libvulkan.so
    ga_pfn_vk_get_instance_proc_addr vk_get_instance_proc_addr;

    // liblog.so
    ga_pfn_android_log_write        android_log_write;
};

// Runtime API level detection (android_get_device_api_level() on Android, 36 on host).
GA_NODISCARD int32_t ga_compat_api_level(void);

// Dynamic loader initialization & teardown (safe null fallbacks on unavailable libs/symbols).
void ga_compat_init(struct ga_compat_table *tbl);
void ga_compat_shutdown(struct ga_compat_table *tbl);

// Null-safe helper wrappers.
void ga_compat_trace_begin(const struct ga_compat_table *tbl, const char *section_name);
void ga_compat_trace_end(const struct ga_compat_table *tbl);
GA_NODISCARD bool ga_compat_trace_enabled(const struct ga_compat_table *tbl);
int ga_compat_log_write(const struct ga_compat_table *tbl, int prio, const char *tag, const char *text);
int32_t ga_compat_set_frame_rate(const struct ga_compat_table *tbl, void *window, float hz, int8_t compat);

// Pure C23 port of Workspace.tile():
// Composites an RGBA8888 app icon into a rounded-square tile with 23% corner radius,
// 10% inset gap, and 0xfff4f8ff backing plate. Zero heap allocations.
void ga_legacy_round_tile_rgba(
    uint8_t *dst_rgba,
    int32_t tile_size,
    const uint8_t *src_rgba,
    int32_t src_w,
    int32_t src_h,
    int32_t src_stride_bytes);

// Pure C23 work-profile briefcase badge (bottom-right) and/or notification badge
// dot/counter (top-right) composited directly onto an RGBA8888 icon buffer.
void ga_legacy_compose_badge_rgba(
    uint8_t *rgba,
    int32_t size,
    int32_t stride_bytes,
    bool work_profile,
    uint32_t badge_count);

// Migrated legacy + regular SharedPreferences state.
enum {
    GA_LEGACY_MAX_PINS = 4u,
};

struct ga_legacy_prefs {
    int32_t palette;        // 0..5 (paletteLegacy / palette)
    bool    labels;         // labelsLegacy / labels (default true)
    int32_t columns;        // 0 = Auto, else 2..8 (columnsLegacy / columns)
    int32_t scale;          // 80..110% (scaleLegacy / scale, default 100)
    bool    has_pins;       // true if <string name="pins"> was present
    uint32_t pin_count;
    char    pins[GA_LEGACY_MAX_PINS][GA_MAX_COMPONENT_BYTES];

    // Regular launcher preferences migrated alongside legacy keys.
    bool    dark_mode;
    bool    legacy_mode;
    int32_t grid_cols;
    int32_t grid_rows;
    int32_t icon_size_dp;
    int32_t dock_count;
    uint32_t parsed_key_count;
};

void ga_legacy_prefs_defaults(struct ga_legacy_prefs *out);

// Zero-allocation Android SharedPreferences XML parser & migrator.
// Returns number of recognized keys parsed into `out`.
GA_NODISCARD uint32_t ga_legacy_migrate_prefs(
    const char *xml,
    size_t xml_len,
    struct ga_legacy_prefs *out);
