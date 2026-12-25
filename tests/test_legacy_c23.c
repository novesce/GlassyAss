// SPDX-License-Identifier: GPL-3.0-only
// Comprehensive host C23 unit tests for src/legacy/ and shim/os_bridge_jni.c.
#include "../src/legacy/legacy_compat.h"
#include "../src/legacy/legacy_workspace.h"
#include "../shim/os_bridge_jni.h"

#include <assert.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int32_t ref_fast_plan(int32_t width, int32_t height, int32_t density, int32_t heap) {
    unsigned columns = width < 288 ? 3u : width < 460 ? 4u : width < 540 ? 5u :
                       width < 640 ? 6u : width < 720 ? 7u : 8u;
    unsigned dp = (height < 360 || width < 288) ? 36u : 52u;
    unsigned scale = density < 64 ? 64u : density > 2048 ? 2048u : (unsigned)density;
    unsigned px = (scale * dp + 128u) >> 8;
    unsigned max_px = heap < 24 ? 48u : 80u;
    if (px < 20u) px = 20u;
    if (px > max_px) px = max_px;
    unsigned kb = heap < 16 ? 128u : heap < 32 ? 256u : heap < 64 ? 512u : 1024u;
    unsigned count = kb >> (px <= 32u ? 2u : px <= 45u ? 3u : px <= 64u ? 4u : 5u);
    if (count > 96u) count = 96u;
    return (int32_t)(columns | (px << 8) | (count << 16));
}

static void test_plan_edge_cases(void) {
    const int32_t widths[]    = { 120, 240, 287, 288, 320, 459, 460, 539, 540, 639, 640, 719, 720, 1280 };
    const int32_t heights[]   = { 240, 359, 360, 480, 800, 1200 };
    const int32_t densities[] = { 16, 64, 192, 256, 384, 512, 768, 1024, 2048, 4096 };
    const int32_t heaps[]     = { 8, 15, 16, 23, 24, 31, 32, 63, 64, 128, 512 };

    for (size_t wi = 0; wi < sizeof(widths) / sizeof(widths[0]); ++wi) {
        for (size_t hi = 0; hi < sizeof(heights) / sizeof(heights[0]); ++hi) {
            for (size_t di = 0; di < sizeof(densities) / sizeof(densities[0]); ++di) {
                for (size_t pi = 0; pi < sizeof(heaps) / sizeof(heaps[0]); ++pi) {
                    int32_t got = ga_legacy_plan(widths[wi], heights[hi], densities[di], heaps[pi]);
                    int32_t exp = ref_fast_plan(widths[wi], heights[hi], densities[di], heaps[pi]);
                    assert(got == exp);
                }
            }
        }
    }

    // Spot checks matching Workspace.javaPlan comments.
    int32_t tiny = ga_legacy_plan(240, 320, 192, 16);
    assert((tiny & 255) == 3);
    assert(((tiny >> 8) & 255) == 27);
    assert(((tiny >> 16) & 255) == 64);

    int32_t phone = ga_legacy_plan(412, 915, 672, 256);
    assert((phone & 255) == 4);
    assert(((phone >> 8) & 255) == 80);
    assert(((phone >> 16) & 255) == 32);

    int32_t tablet = ga_legacy_plan(800, 1280, 512, 512);
    assert((tablet & 255) == 8);
    assert(((tablet >> 8) & 255) == 80);
    assert(((tablet >> 16) & 255) == 32);
    printf("[PASS] test_plan_edge_cases\n");
}

static void test_palettes(void) {
    struct exp_pal {
        const char *name;
        uint32_t base;
        uint32_t light;
    };
    const struct exp_pal expected[6] = {
        { "Original",   0xff0a142cu, 0xffe0f5ffu },
        { "Midnight",   0xff101932u, 0xffa3c7ffu },
        { "Lagoon",     0xff093a39u, 0xff9aefd4u },
        { "Orchid",     0xff392456u, 0xffe2c5ffu },
        { "Terracotta", 0xff572d27u, 0xffffc49bu },
        { "Graphite",   0xff17181du, 0xffd0d4dfu },
    };

    for (int32_t i = 0; i < 6; ++i) {
        struct ga_legacy_palette p = ga_legacy_palette_get(i);
        assert(strcmp(p.name, expected[i].name) == 0);
        assert(p.base_argb == expected[i].base);
        assert(p.light_argb == expected[i].light);
    }
    assert(ga_legacy_palette_get(-5).base_argb == expected[0].base);
    assert(ga_legacy_palette_get(99).base_argb == expected[5].base);
    printf("[PASS] test_palettes\n");
}

static void test_workspace_roles_pins_search_gestures(void) {
    struct ga_legacy_state *st = calloc(1, sizeof(*st));
    assert(st != nullptr);

    // 400x800 px @ density 1.0 -> 4 cols, icon_dp 52, grid_height 400 -> rows = 400/(52+36)=4, page_size=16.
    ga_legacy_init(st, 400, 800, 1.0f, 128, 26);
    ga_legacy_apply_style(st, 2, 0, 100, true, 180); // rows=2 -> page_size=8
    assert(st->columns == 4);
    assert(st->rows == 2);
    assert(st->page_size == 8);
    assert(st->palette == 2);
    assert(st->softkeys_available);
    assert(!st->early_canvas);

    struct ga_legacy_app_input apps[15] = {
        { "com.android.mms/.UiActivity",           "Messages",    1 },
        { "com.android.dialer/.DialerActivity",    "Phone",       2 },
        { "com.android.chrome/.Main",              "Chrome",      3 },
        { "com.android.camera2/.CameraActivity",   "Camera",      4 },
        { "org.example.alpha/.Main",               "Alpha",       5 },
        { "org.example.beta/.Main",                "Beta",        6 },
        { "org.example.gamma/.Main",               "Gamma",       7 },
        { "org.example.delta/.Main",               "Delta",       8 },
        { "org.example.epsilon/.Main",             "Epsilon",     9 },
        { "org.example.zeta/.Main",                "Zeta",       10 },
        { "org.example.eta/.Main",                 "Eta",        11 },
        { "org.example.theta/.Main",               "Theta",      12 },
        { "org.example.iota/.Main",                "Iota",       13 },
        { "org.example.kappa/.Main",               "Kappa",      14 },
        { "org.example.notes/.Editor",             "Quick Notes",15 },
    };

    ga_legacy_set_apps(st, apps, 15u);

    // Verify alphabetical sort of all_count
    assert(st->all_count == 15u);
    assert(strcmp(st->all[0].name, "Alpha") == 0);
    assert(strcmp(st->all[st->all_count - 1u].name, "Zeta") == 0);

    // Verify exact dock role seeding order: dialer, mms, chrome, camera2
    assert(st->pin_count == 4u);
    assert(strcmp(st->pins[0], "com.android.dialer/.DialerActivity") == 0);
    assert(strcmp(st->pins[1], "com.android.mms/.UiActivity") == 0);
    assert(strcmp(st->pins[2], "com.android.chrome/.Main") == 0);
    assert(strcmp(st->pins[3], "com.android.camera2/.CameraActivity") == 0);

    // Desktop excludes the 4 pinned apps -> 11 desktop apps across 2 pages (8 + 3)
    assert(st->desktop_count == 11u);
    assert(st->total_pages == 2);
    assert(st->current_page == 0);
    assert(ga_legacy_visible_count(st) == 8u);
    assert(!st->prev_visible);
    assert(st->next_visible);

    // Toggle pin cap-4 enforcement
    assert(ga_legacy_toggle_pin(st, "org.example.alpha/.Main") == GA_PIN_FULL);
    assert(ga_legacy_toggle_pin(st, "com.android.chrome/.Main") == GA_PIN_REMOVED);
    assert(st->pin_count == 3u);
    assert(st->desktop_count == 12u);
    assert(ga_legacy_toggle_pin(st, "org.example.alpha/.Main") == GA_PIN_ADDED);
    assert(st->pin_count == 4u);
    assert(st->desktop_count == 11u);
    assert(ga_legacy_toggle_pin(st, "com.missing/.None") == GA_PIN_INVALID);

    // Gesture: sub-threshold movement should not trigger page turn
    assert(ga_legacy_gesture(st, GA_LTOUCH_DOWN, 200.0f, 300.0f) == GA_GESTURE_NONE);
    assert(ga_legacy_gesture(st, GA_LTOUCH_MOVE, 180.0f, 295.0f) == GA_GESTURE_NONE);
    assert(ga_legacy_gesture(st, GA_LTOUCH_UP,   175.0f, 295.0f) == GA_GESTURE_NONE);
    assert(st->current_page == 0);

    // Gesture: horizontal swipe left > 32dp -> next page
    assert(ga_legacy_gesture(st, GA_LTOUCH_DOWN, 200.0f, 300.0f) == GA_GESTURE_NONE);
    assert(ga_legacy_gesture(st, GA_LTOUCH_MOVE, 150.0f, 302.0f) == GA_GESTURE_NEXT_PAGE);
    assert(ga_legacy_gesture(st, GA_LTOUCH_UP,   140.0f, 302.0f) == GA_GESTURE_CONSUMED);
    assert(st->current_page == 1);
    assert(st->first == 8);
    assert(ga_legacy_visible_count(st) == 3u);
    assert(st->prev_visible);
    assert(!st->next_visible);

    // Back from page 1 returns to page 0
    assert(ga_legacy_back(st) == true);
    assert(st->current_page == 0);
    assert(st->first == 0);
    // Back at Home page 0 with no search/focus returns false
    assert(ga_legacy_back(st) == false);

    // Gesture: swipe right on page 1 -> prev page
    ga_legacy_show_page(st, 8, false);
    assert(st->current_page == 1);
    assert(ga_legacy_gesture(st, GA_LTOUCH_DOWN, 100.0f, 300.0f) == GA_GESTURE_NONE);
    assert(ga_legacy_gesture(st, GA_LTOUCH_UP,   160.0f, 305.0f) == GA_GESTURE_PREV_PAGE);
    assert(st->current_page == 0);

    // Gesture: swipe up > 36dp -> vertical library
    assert(ga_legacy_gesture(st, GA_LTOUCH_DOWN, 200.0f, 400.0f) == GA_GESTURE_NONE);
    assert(ga_legacy_gesture(st, GA_LTOUCH_MOVE, 198.0f, 350.0f) == GA_GESTURE_OPEN_LIBRARY);
    assert(ga_legacy_gesture(st, GA_LTOUCH_UP,   198.0f, 340.0f) == GA_GESTURE_CONSUMED);
    assert(st->library == true);
    assert(strcmp(st->page_label, "Back to Home") == 0);
    assert(ga_legacy_visible_count(st) == 15u);

    // Search filtering (case-insensitive + trimmed)
    ga_legacy_filter_search(st, "  NOTES ");
    assert(st->library == true);
    assert(st->match_count == 1u);
    assert(strcmp(st->all[st->match_idx[0]].name, "Quick Notes") == 0);

    ga_legacy_filter_search(st, "zzzz_no_match");
    assert(st->match_count == 0u);
    assert(strcmp(st->empty_label, "No matching apps") == 0);

    // Back resets library & search
    assert(ga_legacy_back(st) == true);
    assert(!st->library);
    assert(st->search_query[0] == '\0');
    assert(st->first == 0);

    // Trim clears icon cache count and bumps generation
    st->icon_cache_count = 42u;
    uint32_t gen_before = st->generation;
    ga_legacy_trim(st);
    assert(st->icon_cache_count == 0u);
    assert(st->generation == gen_before + 1u);

    free(st);
    printf("[PASS] test_workspace_roles_pins_search_gestures\n");
}

static void test_motion_and_softkeys(void) {
    constexpr uint64_t ONE_GIB = 1ULL << 30;
    assert(ga_legacy_motion_ready(21, false, 96, 2, ONE_GIB + 1u, false, false, 1.0f, 1.0f, true));
    assert(!ga_legacy_motion_ready(20, false, 96, 2, ONE_GIB + 1u, false, false, 1.0f, 1.0f, false));
    assert(!ga_legacy_motion_ready(26, true,  96, 2, ONE_GIB + 1u, false, false, 1.0f, 1.0f, false));
    assert(!ga_legacy_motion_ready(26, false, 95, 2, ONE_GIB + 1u, false, false, 1.0f, 1.0f, false));
    assert(!ga_legacy_motion_ready(26, false, 96, 1, ONE_GIB + 1u, false, false, 1.0f, 1.0f, false));
    assert(!ga_legacy_motion_ready(26, false, 96, 2, ONE_GIB,      false, false, 1.0f, 1.0f, false));
    assert(!ga_legacy_motion_ready(26, false, 96, 2, ONE_GIB + 1u, true,  false, 1.0f, 1.0f, false));
    assert(!ga_legacy_motion_ready(26, false, 96, 2, ONE_GIB + 1u, false, true,  1.0f, 1.0f, false));
    assert(!ga_legacy_motion_ready(26, false, 96, 2, ONE_GIB + 1u, false, false, 0.0f, 1.0f, false));
    assert(ga_legacy_motion_ready(26, false, 96, 2, ONE_GIB + 1u, false, false, 1.0f, 0.0f, false));
    assert(!ga_legacy_motion_ready(26, false, 96, 2, ONE_GIB + 1u, false, false, 1.0f, 0.0f, true));

    assert(!ga_legacy_softkeys_supported(1));
    assert(!ga_legacy_softkeys_supported(2));
    assert(ga_legacy_softkeys_supported(3));
    assert(ga_legacy_softkeys_supported(26));
    assert(ga_legacy_softkeys_supported(36));
    printf("[PASS] test_motion_and_softkeys\n");
}

static void test_round_tile_and_badges(void) {
    constexpr int32_t S = 64;
    uint8_t src[16 * 16 * 4];
    for (int i = 0; i < 16 * 16; ++i) {
        src[i * 4 + 0] = 0x10;
        src[i * 4 + 1] = 0x80;
        src[i * 4 + 2] = 0x20;
        src[i * 4 + 3] = 0xff;
    }

    uint8_t tile[S * S * 4];
    memset(tile, 0xaa, sizeof(tile));
    ga_legacy_round_tile_rgba(tile, S, src, 16, 16, 16 * 4);

    // Outer corner (0,0) must be transparent due to 23% rounded corner radius.
    assert(tile[3] == 0);

    // Inset border inside plate (x=32, y=2) must be exact 0xfff4f8ff backing plate (R=0xf4,G=0xf8,B=0xff,A=0xff).
    const uint8_t *plate_px = &tile[(2 * S + 32) * 4];
    assert(plate_px[0] == 0xf4 && plate_px[1] == 0xf8 && plate_px[2] == 0xff && plate_px[3] == 0xff);

    // Center pixel (32,32) must reflect the opaque green source icon.
    const uint8_t *center_px = &tile[(32 * S + 32) * 4];
    assert(center_px[0] == 0x10 && center_px[1] == 0x80 && center_px[2] == 0x20 && center_px[3] == 0xff);

    // Apply both work-profile badge (bottom-right) and notification badge (top-right).
    ga_legacy_compose_badge_rgba(tile, S, S * 4, true, 5u);

    // Check bottom-right quadrant has work-profile blue (#1A73E8) pixels.
    int blue_hits = 0;
    for (int y = 40; y < S; ++y) {
        for (int x = 40; x < S; ++x) {
            const uint8_t *p = &tile[(y * S + x) * 4];
            if (p[2] > 200 && p[0] < 60 && p[3] > 200) blue_hits++;
        }
    }
    assert(blue_hits > 10);

    // Check top-right quadrant has notification coral-red (#FF3B30) pixels.
    int red_hits = 0;
    for (int y = 0; y < 24; ++y) {
        for (int x = 40; x < S; ++x) {
            const uint8_t *p = &tile[(y * S + x) * 4];
            if (p[0] > 220 && p[1] < 90 && p[2] < 90 && p[3] > 200) red_hits++;
        }
    }
    assert(red_hits > 10);
    printf("[PASS] test_round_tile_and_badges\n");
}

static void test_xml_prefs_migration(void) {
    const char *xml =
        "<?xml version='1.0' encoding='utf-8' standalone='yes' ?>\n"
        "<map>\n"
        "  <!-- Legacy preferences -->\n"
        "  <int name=\"palette\" value=\"1\" />\n"
        "  <int name=\"paletteLegacy\" value=\"4\" />\n"
        "  <boolean name=\"labelsLegacy\" value=\"false\" />\n"
        "  <int name=\"columnsLegacy\" value=\"5\" />\n"
        "  <int name=\"scaleLegacy\" value=\"90\" />\n"
        "  <string name=\"pins\">com.android.dialer/.Dialer&#10;com.android.mms/.Ui&amp;Main\ncom.android.chrome/.Main</string>\n"
        "  <boolean name=\"darkMode\" value=\"true\" />\n"
        "  <boolean name=\"legacyMode\" value=\"true\" />\n"
        "  <int name=\"gridCols\" value=\"6\" />\n"
        "  <int name=\"gridRows\" value=\"7\" />\n"
        "  <int name=\"iconSizeDp\" value=\"48\" />\n"
        "  <int name=\"dockCount\" value=\"5\" />\n"
        "</map>\n";

    struct ga_legacy_prefs prefs;
    uint32_t parsed = ga_legacy_migrate_prefs(xml, strlen(xml), &prefs);
    assert(parsed >= 11u);
    assert(prefs.palette == 4);
    assert(prefs.labels == false);
    assert(prefs.columns == 5);
    assert(prefs.scale == 90);
    assert(prefs.has_pins == true);
    assert(prefs.pin_count == 3u);
    assert(strcmp(prefs.pins[0], "com.android.dialer/.Dialer") == 0);
    assert(strcmp(prefs.pins[1], "com.android.mms/.Ui&Main") == 0);
    assert(strcmp(prefs.pins[2], "com.android.chrome/.Main") == 0);
    assert(prefs.dark_mode == true);
    assert(prefs.legacy_mode == true);
    assert(prefs.grid_cols == 6);
    assert(prefs.grid_rows == 7);
    assert(prefs.icon_size_dp == 48);
    assert(prefs.dock_count == 5);
    printf("[PASS] test_xml_prefs_migration\n");
}

static void mock_drain_cb(void *ctx) {
    int *drains = (int *)ctx;
    (*drains)++;
    struct ga_ipc_shm_header *hdr = ga_os_bridge_shm();
    uint32_t head = atomic_load_explicit(&hdr->c23_head, memory_order_acquire);
    atomic_store_explicit(&hdr->c23_tail, head, memory_order_release);
}

static void test_compat_and_bridge_mock(void) {
    assert(ga_compat_api_level() == 36);
    struct ga_compat_table tbl;
    ga_compat_init(&tbl);
    assert(tbl.api_level == 36);
    // All helper calls must be null-safe on host Linux.
    ga_compat_trace_begin(&tbl, "frame");
    ga_compat_trace_end(&tbl);
    assert(ga_compat_trace_enabled(&tbl) == false);
    assert(ga_compat_log_write(&tbl, 4, "GlassyAss", "hello") == 0);
    assert(ga_compat_set_frame_rate(&tbl, nullptr, 120.0f, 0) == 0);
    ga_compat_shutdown(&tbl);

    // Host mock IPC ring + hot-path JNI violation enforcement test.
    uint8_t *shm_buf = aligned_alloc(64u, GA_IPC_TOTAL_BYTES);
    assert(shm_buf != nullptr);
    int drain_count = 0;
    assert(ga_os_bridge_bind_host_mock(shm_buf, GA_IPC_TOTAL_BYTES, "/tmp/files", "/tmp/cache",
                                       mock_drain_cb, &drain_count));
    assert(ga_os_bridge_is_bound());
    assert(strcmp(ga_os_bridge_files_dir(), "/tmp/files") == 0);
    assert(strcmp(ga_os_bridge_cache_dir(), "/tmp/cache") == 0);

    // Empty command ring -> flush returns 0 and does not call drain.
    assert(ga_os_bridge_flush_commands() == 0);
    assert(drain_count == 0);

    // Push command and flush off hot path -> drain executes once.
    const char *comp = "com.example/.App";
    assert(ga_os_bridge_push_cmd(GA_CMD_LAUNCH_APP, 0, 0, 0, comp, strlen(comp) + 1u));
    assert(ga_os_bridge_flush_commands() == 1);
    assert(drain_count == 1);

    // Attempting flush on hot path MUST fail and record a violation!
    assert(ga_os_bridge_push_cmd(GA_CMD_SCAN_APPS, 0, 0, 0, nullptr, 0));
    ga_os_bridge_enter_hot_path();
    assert(ga_os_bridge_flush_commands() == -1);
    assert(drain_count == 1);
    assert(atomic_load(&ga_os_bridge_shm()->hot_path_jni_violations) == 1u);
    ga_os_bridge_leave_hot_path();
    assert(ga_os_bridge_flush_commands() == 1);
    assert(drain_count == 2);

    // Push OS -> C23 event and pop it cleanly.
    uint32_t marker = 0x12345678u;
    assert(ga_os_bridge_push_os_event(GA_MSG_INTENT_HOME_NEW, 7u, 16u, 4u, &marker, sizeof(marker)));
    struct ga_ipc_slot slot;
    assert(ga_os_bridge_pop_event(&slot));
    assert(slot.type == GA_MSG_INTENT_HOME_NEW);
    assert(slot.flags == 7u);
    assert(slot.bulk_offset == 16u);
    assert(slot.bulk_length == 4u);
    uint32_t read_marker = 0u;
    memcpy(&read_marker, slot.payload, sizeof(read_marker));
    assert(read_marker == marker);
    assert(!ga_os_bridge_pop_event(&slot));

    ga_os_bridge_unbind();
    free(shm_buf);
    printf("[PASS] test_compat_and_bridge_mock\n");
}

int main(void) {
    test_plan_edge_cases();
    test_palettes();
    test_workspace_roles_pins_search_gestures();
    test_motion_and_softkeys();
    test_round_tile_and_badges();
    test_xml_prefs_migration();
    test_compat_and_bridge_mock();
    printf("ALL LEGACY & OS BRIDGE C23 TESTS PASSED!\n");
    return 0;
}
