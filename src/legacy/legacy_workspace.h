// SPDX-License-Identifier: GPL-3.0-only
// 100% Pure C23 Port of Legacy Workspace, Home, MotionEffects, SoftKeys, and fast.c.
#pragma once

#include "../core/ipc_protocol.h"
#include "legacy_compat.h"
#include <stdbool.h>
#include <stdint.h>

enum {
    GA_LEGACY_PALETTE_COUNT = 6u,
    GA_LEGACY_MAX_APPS      = 512u,
};

struct ga_legacy_palette {
    const char *name;
    uint32_t base_argb;
    uint32_t light_argb;
};

struct ga_legacy_app_input {
    const char *component;
    const char *label;
    uint64_t    app_id;
};

struct ga_legacy_app {
    uint64_t app_id;
    char     component[GA_MAX_COMPONENT_BYTES];
    char     name[GA_MAX_LABEL_BYTES];
    char     search_lower[GA_MAX_LABEL_BYTES];
};

enum ga_legacy_pin_result : int32_t {
    GA_PIN_INVALID = -1,
    GA_PIN_FULL    = 0,
    GA_PIN_ADDED   = 1,
    GA_PIN_REMOVED = 2,
};

enum ga_legacy_touch_action : uint8_t {
    GA_LTOUCH_DOWN   = 0,
    GA_LTOUCH_MOVE   = 1,
    GA_LTOUCH_UP     = 2,
    GA_LTOUCH_CANCEL = 3,
};

enum ga_legacy_gesture_action : uint8_t {
    GA_GESTURE_NONE         = 0,
    GA_GESTURE_CONSUMED     = 1,
    GA_GESTURE_NEXT_PAGE    = 2,
    GA_GESTURE_PREV_PAGE    = 3,
    GA_GESTURE_OPEN_LIBRARY = 4,
};

struct ga_legacy_state {
    // Display & plan metrics
    int32_t width_px;
    int32_t height_px;
    float   density;
    int32_t heap_mb;
    int32_t api_level;

    int32_t auto_cols;
    int32_t edge_px;
    int32_t cache_limit;
    int32_t icon_dp;

    // Style parameters
    int32_t palette;
    int32_t requested_cols;
    int32_t scale_pct;
    bool    show_labels;

    // Derived layout metrics
    int32_t columns;
    int32_t icon_side;
    int32_t cell_height;
    int32_t rows;
    int32_t page_size;
    int32_t grid_height_px;

    // Runtime capabilities & navigation state
    bool    library;
    bool    search_focused;
    bool    motion_enabled;
    bool    softkeys_available;
    bool    early_canvas;

    int32_t first;
    int32_t current_page;
    int32_t total_pages;
    bool    prev_visible;
    bool    next_visible;

    char    search_query[GA_MAX_LABEL_BYTES];
    char    page_label[64];
    char    empty_label[48];

    // App catalog & filtered/paged indices (zero heap allocations)
    uint32_t all_count;
    struct ga_legacy_app all[GA_LEGACY_MAX_APPS];

    uint32_t desktop_count;
    uint16_t desktop_idx[GA_LEGACY_MAX_APPS];

    uint32_t match_count;
    uint16_t match_idx[GA_LEGACY_MAX_APPS];

    // Dock pins (capped at GA_LEGACY_MAX_PINS = 4)
    bool     has_saved_pins;
    uint32_t pin_count;
    char     pins[GA_LEGACY_MAX_PINS][GA_MAX_COMPONENT_BYTES];
    uint16_t pin_app_idx[GA_LEGACY_MAX_PINS];

    // Icon cache accounting (for ga_legacy_trim)
    uint32_t icon_cache_count;
    uint32_t generation;

    // Touch gesture state
    float    down_x;
    float    down_y;
    bool     gesture_cancelled;
};

// Bit-for-bit C23 port of legacy/native/fast.c and Workspace.javaPlan().
// Bits 0..7 = columns, 8..15 = icon edge px, 16..23 = icon LRU cache limit.
GA_NODISCARD int32_t ga_legacy_plan(
    int32_t width_dp,
    int32_t height_dp,
    int32_t density_q8,
    int32_t heap_mb) GA_UNSEQUENCED;

// Returns palette definition for index [0..5] (clamped safely).
GA_NODISCARD struct ga_legacy_palette ga_legacy_palette_get(int32_t palette_idx) GA_UNSEQUENCED;

// Initialize legacy workspace state for display metrics and runtime environment.
void ga_legacy_init(
    struct ga_legacy_state *st,
    int32_t width_px,
    int32_t height_px,
    float density,
    int32_t heap_mb,
    int32_t api_level);

// Apply style settings and recompute columns, icon_side, rows, cell_height, page_size.
void ga_legacy_apply_style(
    struct ga_legacy_state *st,
    int32_t palette,
    int32_t requested_cols,
    int32_t scale_pct,
    bool show_labels,
    int32_t grid_height_px);

// Load and alphabetically sort installed apps, then refresh pins, desktop, and active page.
void ga_legacy_set_apps(
    struct ga_legacy_state *st,
    const struct ga_legacy_app_input *apps,
    uint32_t count);

// Seed up to 4 dock pins by exact legacy role matching:
// .dialer, .messaging/.mms, .browser/.chrome, .camera/.camera2.
void ga_legacy_seed_pins(struct ga_legacy_state *st);

// Load explicit saved pins (e.g. from ga_legacy_migrate_prefs) and refresh dock/desktop.
void ga_legacy_set_saved_pins(
    struct ga_legacy_state *st,
    const char (*pins)[GA_MAX_COMPONENT_BYTES],
    uint32_t pin_count);

// Pin or unpin a component on the dock (max 4 pins).
GA_NODISCARD enum ga_legacy_pin_result ga_legacy_toggle_pin(
    struct ga_legacy_state *st,
    const char *component);

// Show a desktop page or switch to/from the vertical app library.
void ga_legacy_show_page(struct ga_legacy_state *st, int32_t offset, bool vertical);

// Update search query and switch to vertical library page 0.
void ga_legacy_filter_search(struct ga_legacy_state *st, const char *query);

// Process touch gesture on workspace grid (horizontal swipe > 32dp, swipe-up > 36dp).
GA_NODISCARD enum ga_legacy_gesture_action ga_legacy_gesture(
    struct ga_legacy_state *st,
    enum ga_legacy_touch_action action,
    float x,
    float y);

// Exact C23 port of MotionEffects.ready() + enabled().
GA_NODISCARD bool ga_legacy_motion_ready(
    int32_t api_level,
    bool low_ram,
    int32_t heap_mb,
    int32_t cpus,
    uint64_t total_ram_bytes,
    bool low_memory,
    bool power_save,
    float animator_scale,
    float transition_scale,
    bool for_launch) GA_UNSEQUENCED;

// Exact C23 port of SoftKeys / Workspace.keyboard() API level guard (API >= 3).
GA_NODISCARD bool ga_legacy_softkeys_supported(int32_t api_level) GA_UNSEQUENCED;

// Back button handling (returns true if consumed by resetting to page 0 Home).
GA_NODISCARD bool ga_legacy_back(struct ga_legacy_state *st);

// Reset search, focus, and return to Home page 0.
void ga_legacy_reset(struct ga_legacy_state *st);

// Clear icon cache counters on low-memory trim.
void ga_legacy_trim(struct ga_legacy_state *st);

// Number of items visible on the current page (or total matches in library mode).
GA_NODISCARD uint32_t ga_legacy_visible_count(const struct ga_legacy_state *st) GA_REPRODUCIBLE;
