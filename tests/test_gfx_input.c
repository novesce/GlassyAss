// SPDX-License-Identifier: GPL-3.0-only
// Comprehensive Host C23 Unit Tests for src/gfx/ and src/input/.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "../src/gfx/atlas_packer.h"
#include "../src/gfx/ui_renderer.h"
#include "../src/gfx/vulkan_renderer.h"
#include "../src/input/input_engine.h"
#include "../src/input/pacing.h"

#include <assert.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static int g_upload_calls = 0;
static uint32_t g_upload_rects = 0;

static bool test_upload_cb(void *ctx,
                           const struct ga_atlas_dirty_rect *rects,
                           uint32_t count,
                           const uint8_t *tex_bytes) {
    (void)ctx;
    assert(rects != nullptr);
    assert(tex_bytes != nullptr);
    assert(count > 0u);
    g_upload_calls++;
    g_upload_rects += count;
    return true;
}

static void test_astc_and_etc2_encoders(void) {
    // 1. Solid uniform block -> exact ASTC void-extent round-trip for 4x4, 6x6, 8x8
    uint8_t solid[8 * 8 * 4];
    for (int i = 0; i < 64; ++i) {
        solid[i * 4 + 0] = 42u;
        solid[i * 4 + 1] = 173u;
        solid[i * 4 + 2] = 231u;
        solid[i * 4 + 3] = 200u;
    }
    static constexpr uint32_t k_dims[3] = {4u, 6u, 8u};
    for (int d = 0; d < 3; ++d) {
        uint32_t bw = k_dims[d];
        uint8_t blk[16];
        ga_encode_astc_block(solid, bw * 4u, bw, bw, 0u, 0u, bw, bw, blk);
        // Verify void-extent signature bytes
        assert(blk[0] == 0xFCu && blk[1] == 0xFDu);

        uint8_t dec[8 * 8 * 4];
        memset(dec, 0, sizeof(dec));
        ga_decode_astc_block(blk, bw, bw, dec, bw * 4u);
        for (uint32_t i = 0; i < bw * bw; ++i) {
            assert(dec[i * 4 + 0] == 42u);
            assert(dec[i * 4 + 1] == 173u);
            assert(dec[i * 4 + 2] == 231u);
            assert(dec[i * 4 + 3] == 200u);
        }
    }

    // 2. Non-uniform gradient block -> ASTC CEM=12 4x4/6x6/8x8 reconstruction check
    uint8_t grad[8 * 8 * 4];
    for (uint32_t y = 0; y < 8u; ++y) {
        for (uint32_t x = 0; x < 8u; ++x) {
            uint8_t v = (uint8_t)(20u + (x + y) * 15u);
            uint8_t *p = grad + (y * 8u + x) * 4u;
            p[0] = v; p[1] = v; p[2] = v; p[3] = 255u;
        }
    }
    for (int d = 0; d < 3; ++d) {
        uint32_t bw = k_dims[d];
        uint8_t blk[16];
        ga_encode_astc_block(grad, 8u * 4u, 8u, 8u, 0u, 0u, bw, bw, blk);
        // Verify non-void-extent CEM=12 block_mode=0x042
        uint32_t mode = (uint32_t)blk[0] | (((uint32_t)blk[1] & 0x07u) << 8);
        assert(mode == 0x042u);

        uint8_t dec[8 * 8 * 4];
        ga_decode_astc_block(blk, bw, bw, dec, bw * 4u);
        uint32_t max_err = 0u;
        for (uint32_t y = 0; y < bw; ++y) {
            for (uint32_t x = 0; x < bw; ++x) {
                int32_t e = abs((int32_t)dec[(y * bw + x) * 4u] - (int32_t)grad[(y * 8u + x) * 4u]);
                if ((uint32_t)e > max_err) max_err = (uint32_t)e;
            }
        }
        assert(max_err <= 45u);
    }

    // 3. ETC2 RGBA8 block round-trip (alpha ramp + RGB gradient)
    uint8_t etc_src[4 * 4 * 4];
    for (uint32_t y = 0; y < 4u; ++y) {
        for (uint32_t x = 0; x < 4u; ++x) {
            uint8_t *p = etc_src + (y * 4u + x) * 4u;
            p[0] = (uint8_t)(60u + y * 40u);
            p[1] = (uint8_t)(120u + x * 20u);
            p[2] = 180u;
            p[3] = (uint8_t)(80u + (y * 4u + x) * 10u);
        }
    }
    uint8_t etc_blk[16];
    uint8_t etc_dec[4 * 4 * 4];
    ga_encode_etc2_rgba_block(etc_src, 16u, 4u, 4u, 0u, 0u, etc_blk);
    ga_decode_etc2_rgba_block(etc_blk, etc_dec);
    for (uint32_t i = 0; i < 16u; ++i) {
        int32_t er = abs((int32_t)etc_dec[i * 4 + 0] - (int32_t)etc_src[i * 4 + 0]);
        int32_t eg = abs((int32_t)etc_dec[i * 4 + 1] - (int32_t)etc_src[i * 4 + 1]);
        int32_t eb = abs((int32_t)etc_dec[i * 4 + 2] - (int32_t)etc_src[i * 4 + 2]);
        int32_t ea = abs((int32_t)etc_dec[i * 4 + 3] - (int32_t)etc_src[i * 4 + 3]);
        assert(er <= 36 && eg <= 36 && eb <= 36 && ea <= 32);
    }
    printf("[PASS] ASTC (4x4, 6x6, 8x8) & ETC2 RGBA8 block encoders/decoders\n");
}

static void test_atlas_packing_staging_eviction_and_cache(void) {
    // 1. Staging threshold & ASTC 8x8 atlas + glyphs + disk cache round-trip
    struct ga_atlas_packer atlas;
    assert(ga_atlas_init(&atlas, 256u, GA_TEX_ASTC_8x8, 0xCAFEBABE12345678ull, true));
    assert(atlas.dim == 256u);
    assert(atlas.staging.threshold == TUNED_STAGING_BATCH_THRESH);

    uint8_t icon[32 * 32 * 4];
    for (uint32_t i = 0; i < 32u * 32u; ++i) {
        icon[i * 4 + 0] = (uint8_t)(i & 0xFFu);
        icon[i * 4 + 1] = 140u;
        icon[i * 4 + 2] = 220u;
        icon[i * 4 + 3] = 255u;
    }

    g_upload_calls = 0;
    g_upload_rects = 0;
    for (uint32_t i = 0; i < TUNED_STAGING_BATCH_THRESH - 1u; ++i) {
        struct ga_atlas_entry e;
        assert(ga_atlas_insert_rgba(&atlas, 1000ull + i, 1ull, icon, 32u, 32u, 0u, &e));
        assert(e.w == 32u && e.h == 32u);
        assert(ga_atlas_flush_staging(&atlas, false, test_upload_cb, nullptr) == 0u);
    }
    assert(g_upload_calls == 0);

    // 16th insertion hits TUNED_STAGING_BATCH_THRESH and flushes
    assert(ga_atlas_insert_rgba(&atlas, 1000ull + TUNED_STAGING_BATCH_THRESH, 1ull, icon, 32u, 32u, 0u, nullptr));
    uint32_t flushed = ga_atlas_flush_staging(&atlas, false, test_upload_cb, nullptr);
    assert(flushed == TUNED_STAGING_BATCH_THRESH);
    assert(g_upload_calls == 1);
    assert(g_upload_rects == TUNED_STAGING_BATCH_THRESH);

    // Native 8x16 and 16x24 glyph rasterization & packing
    const struct ga_atlas_entry *gA = ga_atlas_get_glyph(&atlas, 'A', 0u);
    const struct ga_atlas_entry *gDeg = ga_atlas_get_glyph(&atlas, 0x00B0u, 1u);
    assert(gA != nullptr && gA->w == 8u && gA->h == 16u);
    assert(gDeg != nullptr && gDeg->w == 16u && gDeg->h == 24u);
    float uv[4];
    ga_atlas_entry_uv(&atlas, gA, uv);
    assert(uv[0] >= 0.0f && uv[2] <= 1.0f && uv[2] > uv[0]);

    // Save cache and reload via mmap
    const char *cache_path = "/tmp/ga_test_atlas_cache.bin";
    assert(ga_atlas_save_cache(&atlas, cache_path));
    uint32_t orig_count = atlas.header.entry_count;
    ga_atlas_destroy(&atlas);

    struct ga_atlas_packer loaded;
    assert(ga_atlas_load_cache_mmap(&loaded, cache_path, 0xCAFEBABE12345678ull, true));
    assert(loaded.entry_count == orig_count);
    assert(ga_atlas_find(&loaded, 1000ull) != nullptr);
    assert(ga_atlas_find(&loaded, ga_glyph_key('A', 0u)) != nullptr);
    ga_atlas_advise_cache(&loaded, false);
    ga_atlas_advise_cache(&loaded, true);
    ga_atlas_destroy(&loaded);

    // Corrupt 1 byte and verify checksum rejects cache
    FILE *f = fopen(cache_path, "r+b");
    assert(f != nullptr);
    assert(fseek(f, 80, SEEK_SET) == 0);
    uint8_t byte = 0;
    assert(fread(&byte, 1, 1, f) == 1);
    byte ^= 0x55u;
    assert(fseek(f, 80, SEEK_SET) == 0);
    assert(fwrite(&byte, 1, 1, f) == 1);
    fclose(f);
    assert(!ga_atlas_load_cache_mmap(&loaded, cache_path, 0xCAFEBABE12345678ull, false));
    unlink(cache_path);

    // 2. Overflow / LRU eviction safety on small 128x128 atlas
    struct ga_atlas_packer small_atlas;
    assert(ga_atlas_init(&small_atlas, 128u, GA_TEX_RGBA8888, 1ull, false));
    for (uint32_t i = 0; i < 64u; ++i) {
        assert(ga_atlas_insert_rgba(&small_atlas, 5000ull + i, 1ull, icon, 32u, 32u, 0u, nullptr));
    }
    assert(small_atlas.evictions > 0u);
    assert(ga_atlas_find(&small_atlas, 5063ull) != nullptr);
    ga_atlas_destroy(&small_atlas);

    printf("[PASS] Atlas packing, staging threshold, LRU eviction, glyphs, mmap cache\n");
}

static void populate_demo_snapshot(struct ga_ui_snapshot *s) {
    memset(s, 0, sizeof(*s));
    s->width = 360u;
    s->height = 640u;
    s->density = 1.0f;
    s->inset_top = 24;
    s->inset_bottom = 16;
    s->surface_mode = GA_SURFACE_LIQUID_GLASS;
    s->wallpaper_top = ga_rgba(18, 36, 82, 255);
    s->wallpaper_bottom = ga_rgba(68, 118, 184, 255);
    s->glass_tint = ga_rgba(255, 255, 255, 48);
    s->accent_color = ga_rgba(64, 156, 255, 255);
    s->glass_blur = 0.65f;
    s->grid_cols = 4u;
    s->grid_rows = 6u;
    s->page_count = 3u;
    s->current_page = 0u;
    s->locate_icon_idx = -1;
    s->drag_icon_idx = -1;
    s->drop_target_slot = -1;

    // Clock & Calendar widgets
    s->widgets[0] = (struct ga_ui_widget_slot){.kind = 1u, .col = 0u, .row = 0u, .span_x = 2u, .span_y = 2u};
    s->widgets[1] = (struct ga_ui_widget_slot){.kind = 2u, .col = 2u, .row = 0u, .span_x = 2u, .span_y = 2u};
    s->clock_hour = 10u; s->clock_min = 9u; s->clock_sec = 30u;
    s->cal_year = 2026u; s->cal_month = 12u; s->cal_day = 25u;
    s->cal_first_weekday = 2u; s->cal_days_in_month = 31u;

    // Home icons + badges + folder + work profile
    s->home_icon_count = 8u;
    for (uint16_t i = 0; i < 8u; ++i) {
        s->home_icons[i].app_id = 100ull + i;
        s->home_icons[i].page = 0u;
        s->home_icons[i].slot = (uint16_t)(8u + i);
        s->home_icons[i].accent_color = ga_rgba((uint8_t)(80 + i * 20), (uint8_t)(120 + i * 12), 230u, 255u);
        s->home_icons[i].badge_count = (i == 1u) ? 5u : 0u;
        s->home_icons[i].is_folder = (i == 2u);
        s->home_icons[i].is_work_profile = (i == 3u);
        snprintf(s->home_icons[i].label, sizeof(s->home_icons[i].label), "App %u", (unsigned)(i + 1u));
    }

    // Dock pins
    s->dock_count = 4u;
    for (uint8_t i = 0; i < 4u; ++i) {
        s->dock_icons[i].app_id = 200ull + i;
        s->dock_icons[i].accent_color = ga_rgba(60u, (uint8_t)(140 + i * 25), 240u, 255u);
    }

    // Folder
    s->folder.open = true;
    s->folder.grid_dim = 3u;
    s->folder.page_count = 2u;
    s->folder.item_count = 6u;
    snprintf(s->folder.title, sizeof(s->folder.title), "Utilities");
    for (uint16_t i = 0; i < 6u; ++i) {
        s->folder.items[i] = s->home_icons[i];
    }

    // Library
    s->library_cat_count = 4u;
    snprintf(s->library_cats[0].name, sizeof(s->library_cats[0].name), "Social");
    snprintf(s->library_cats[1].name, sizeof(s->library_cats[1].name), "Productivity");
    snprintf(s->library_cats[2].name, sizeof(s->library_cats[2].name), "Media");
    snprintf(s->library_cats[3].name, sizeof(s->library_cats[3].name), "Tools");

    // Search
    snprintf(s->search_query, sizeof(s->search_query), "Calc");
    s->search_result_count = 3u;
    for (uint8_t i = 0; i < 3u; ++i) {
        snprintf(s->search_results[i].label, sizeof(s->search_results[i].label), "Result %u", (unsigned)(i + 1u));
        snprintf(s->search_results[i].subtitle, sizeof(s->search_results[i].subtitle), "Page 1");
        s->search_results[i].can_locate = true;
    }

    // Control Center
    s->control_center.brightness = 0.72f;
    s->control_center.volume = 0.55f;
    s->control_center.media_playing = true;
    s->control_center.media_progress = 0.4f;
    snprintf(s->control_center.media_title, sizeof(s->control_center.media_title), "Midnight City");
    snprintf(s->control_center.media_artist, sizeof(s->control_center.media_artist), "M83");
    for (uint32_t i = 0; i < GA_MAX_CC_SHORTCUTS; ++i) {
        snprintf(s->control_center.tiles[i].label, sizeof(s->control_center.tiles[i].label), "T%u", i + 1u);
        s->control_center.tiles[i].active = ((i & 1u) == 0u);
    }

    // Settings
    s->settings_count = 5u;
    snprintf(s->settings_items[0].title, sizeof(s->settings_items[0].title), "Liquid Glass");
    s->settings_items[0].kind = 0u; s->settings_items[0].toggle_on = true;
    snprintf(s->settings_items[1].title, sizeof(s->settings_items[1].title), "Blur Strength");
    s->settings_items[1].kind = 1u; s->settings_items[1].slider_val = 0.65f;
    snprintf(s->settings_items[2].title, sizeof(s->settings_items[2].title), "Icon Size");
    s->settings_items[2].kind = 2u; snprintf(s->settings_items[2].value_text, 24u, "100%%");
    snprintf(s->settings_items[3].title, sizeof(s->settings_items[3].title), "App Lock");
    s->settings_items[3].kind = 0u; s->settings_items[3].toggle_on = false;
    snprintf(s->settings_items[4].title, sizeof(s->settings_items[4].title), "Legacy Home");
    s->settings_items[4].kind = 2u; snprintf(s->settings_items[4].value_text, 24u, "Open");

    // Look Editor
    s->look_editor.preset_idx = 2u;
    s->look_editor.surface_mode = 0u;
    s->look_editor.texture_idx = 5u;
    s->look_editor.tint_r = 0.35f; s->look_editor.tint_g = 0.60f;
    s->look_editor.tint_b = 0.95f; s->look_editor.tint_a = 0.32f;
    s->look_editor.blur_intensity = 0.75f;

    // Calculator
    snprintf(s->calc.expression, sizeof(s->calc.expression), "128 x 4");
    snprintf(s->calc.display, sizeof(s->calc.display), "512");
    s->calc.pressed_key = 19;

    // Gallery
    s->gallery.item_count = 12u;

    // Weather
    snprintf(s->weather.city, sizeof(s->weather.city), "Tokyo");
    s->weather.current_temp = 21;
    snprintf(s->weather.condition, sizeof(s->weather.condition), "Partly Cloudy");
    for (int i = 0; i < GA_UI_WEATHER_HOURS; ++i) {
        s->weather.hourly_hour[i] = (uint8_t)i;
        s->weather.hourly_temp[i] = (int16_t)(16 + (i % 8));
    }
    for (int i = 0; i < GA_UI_WEATHER_DAYS; ++i) {
        snprintf(s->weather.daily_name[i], sizeof(s->weather.daily_name[i]), "D%u", (unsigned)(i + 1) & 15u);
        s->weather.daily_lo[i] = (int16_t)(12 + (i % 4));
        s->weather.daily_hi[i] = (int16_t)(22 + (i % 5));
    }
}

static void test_renderer_and_all_ui_screens(void) {
    // 1. Software GPU detection & format chooser & preTransform matrix
    assert(ga_gfx_is_software_device_name("SwiftShader Device (LLVM 16.0)"));
    assert(ga_gfx_is_software_device_name("llvmpipe (LLVM 18.1, 256 bits)"));
    assert(ga_gfx_is_software_device_name("Mesa Software Rasterizer"));
    assert(!ga_gfx_is_software_device_name("Adreno (TM) 750"));
    assert(!ga_gfx_is_software_device_name("Mali-G715-Immortalis MC11"));

    struct ga_vk_caps caps = {0};
    caps.has_astc_ldr = true;
    assert(ga_gfx_choose_atlas_format(&caps) == GA_TEX_ASTC_8x8);
    caps.has_astc_ldr = false;
    caps.has_etc2 = true;
    assert(ga_gfx_choose_atlas_format(&caps) == GA_TEX_ETC2_RGBA);
    caps.is_software_gpu = true;
    assert(ga_gfx_choose_atlas_format(&caps) == GA_TEX_RGBA8888);

    float m[4];
    ga_vk_pretransform_matrix(GA_TRANSFORM_ROTATE_90_BIT, m);
    assert(fabsf(m[0]) < 1e-5f && fabsf(m[1] - 1.0f) < 1e-5f &&
           fabsf(m[2] + 1.0f) < 1e-5f && fabsf(m[3]) < 1e-5f);

    // 2. Render ALL 12 screens + overlays through the software framebuffer fallback
    struct ga_gfx_renderer gfx;
    assert(ga_gfx_init(&gfx, nullptr, 360u, 640u, "/tmp", true));
    assert(gfx.backend == GA_GFX_SOFTWARE);

    struct ga_ui_snapshot *snap = (struct ga_ui_snapshot *)calloc(1u, sizeof(*snap));
    struct ga_draw_list *list = (struct ga_draw_list *)calloc(1u, sizeof(*list));
    assert(snap && list);
    populate_demo_snapshot(snap);

    for (uint8_t scr = 0; scr <= GA_UI_SCREEN_LEGACY_HOME; ++scr) {
        snap->screen = (enum ga_ui_screen)scr;
        snap->edit_mode = (scr == GA_UI_SCREEN_HOME);
        snap->dragging = (scr == GA_UI_SCREEN_HOME);
        snap->drag_icon_idx = (scr == GA_UI_SCREEN_HOME) ? 0 : -1;
        snap->drag_x = 180.0f; snap->drag_y = 300.0f;
        snap->drop_target_slot = (scr == GA_UI_SCREEN_HOME) ? 10 : -1;
        snap->locate_icon_idx = (scr == GA_UI_SCREEN_HOME) ? 4 : -1;
        snap->locate_pulse = 0.5f;

        // Also test overlays on Home & Settings
        snap->context_menu.open = (scr == GA_UI_SCREEN_HOME);
        snap->context_menu.anchor_x = 120.0f; snap->context_menu.anchor_y = 260.0f;
        snap->context_menu.shortcut_count = 2u;
        snprintf(snap->context_menu.shortcuts[0], 32u, "New Message");
        snprintf(snap->context_menu.shortcuts[1], 32u, "Pinned Chat");

        snap->app_lock.open = (scr == GA_UI_SCREEN_SETTINGS);
        snap->app_lock.pin_length = 4u;
        snap->app_lock.entered_digits = 2u;
        snprintf(snap->app_lock.target_label, 32u, "Vault");

        ga_ui_build_draw_list(snap, list);
        assert(list->quad_count > 10u);
        assert(list->dropped_quads == 0u);

        assert(ga_gfx_begin_frame(&gfx));
        ga_gfx_submit_quads(&gfx, list, nullptr);
        assert(ga_gfx_end_frame(&gfx, list, nullptr));

        // Verify framebuffer has real non-uniform rendered pixels
        uint32_t first = gfx.sw_framebuffer[0];
        uint32_t diffs = 0u;
        for (uint32_t i = 0; i < 360u * 640u; i += 17u) {
            if (gfx.sw_framebuffer[i] != first) diffs++;
        }
        assert(diffs > 100u);
    }

    // Test resize / surface teardown & recreate
    assert(ga_gfx_on_window_resized(&gfx, 480u, 800u));
    assert(gfx.width == 480u && gfx.height == 800u);
    ga_gfx_on_window_destroyed(&gfx);
    assert(!gfx.surface_valid);
    assert(ga_gfx_on_window_created(&gfx, nullptr, 360u, 640u));
    assert(gfx.surface_valid);

    free(snap);
    free(list);
    ga_gfx_destroy(&gfx);
    printf("[PASS] Vulkan caps/preTransform + UI compositor & SW rasterizer (all 12 screens + overlays)\n");
}

static void test_input_engine_and_gestures(void) {
    struct ga_input_engine eng;
    assert(ga_input_init(&eng, 1080, 2400, 3.0f)); // 3x density: palm > 96px, slop = 24px

    // 1. Insets, cutout, IME safe rect
    struct ga_insets_payload ins = {
        .width = 1080, .height = 2400,
        .top = 96, .bottom = 72, .left = 0, .right = 0,
        .cutout_top = 112, .cutout_bottom = 0, .cutout_left = 0, .cutout_right = 0,
        .ime_bottom = 840, .density = 3.0f, .smallest_dp = 360,
    };
    ga_insets_apply(&eng, &ins);
    struct ga_safe_rect sr_no_ime = ga_insets_safe_rect(&eng.insets, false);
    struct ga_safe_rect sr_ime    = ga_insets_safe_rect(&eng.insets, true);
    assert(sr_no_ime.top == 112 && sr_no_ime.bottom == 2328);
    assert(sr_ime.bottom == 1560);
    assert(ga_insets_point_in_cutout(&eng.insets, 540.0f, 50.0f));
    assert(!ga_insets_point_in_cutout(&eng.insets, 540.0f, 200.0f));
    assert(ga_insets_ime_visible(&eng.insets));

    // 2. Palm rejection: oversized contact (> 32dp = 96px)
    int64_t t = 1000000000LL;
    ga_input_feed_touch(&eng, GA_TOUCH_DOWN, 0, 500.0f, 1000.0f, 120.0f, 110.0f, t);
    ga_input_feed_touch(&eng, GA_TOUCH_UP,   0, 500.0f, 1000.0f, 120.0f, 110.0f, t + 50000000LL);
    assert(eng.palm_rejections == 1u);
    struct ga_input_event ev;
    assert(!ga_input_poll_event(&eng, &ev));

    // 3. Tap & Double-Tap
    t += 200000000LL;
    ga_input_feed_touch(&eng, GA_TOUCH_DOWN, 1, 500.0f, 900.0f, 24.0f, 24.0f, t);
    ga_input_feed_touch(&eng, GA_TOUCH_UP,   1, 504.0f, 902.0f, 24.0f, 24.0f, t + 40000000LL);
    assert(ga_input_poll_event(&eng, &ev) && ev.type == GA_EVT_TAP);

    t += 120000000LL;
    ga_input_feed_touch(&eng, GA_TOUCH_DOWN, 1, 505.0f, 904.0f, 24.0f, 24.0f, t);
    ga_input_feed_touch(&eng, GA_TOUCH_UP,   1, 506.0f, 905.0f, 24.0f, 24.0f, t + 40000000LL);
    assert(ga_input_poll_event(&eng, &ev) && ev.type == GA_EVT_DOUBLE_TAP);

    // 4. Long-Press (300ms) + Reorder Dwell (650ms) + Drag Move & Drop + Edge Palm Rejection during drag
    t += 500000000LL;
    ga_input_feed_touch(&eng, GA_TOUCH_DOWN, 2, 400.0f, 800.0f, 22.0f, 22.0f, t);
    ga_input_tick(&eng, t + 310000000LL);
    assert(ga_input_poll_event(&eng, &ev) && ev.type == GA_EVT_LONG_PRESS);
    ga_input_tick(&eng, t + 660000000LL);
    assert(ga_input_poll_event(&eng, &ev) && ev.type == GA_EVT_REORDER_DWELL);

    // Move past slop -> DRAG_START + DRAG_MOVE
    ga_input_feed_touch(&eng, GA_TOUCH_MOVE, 2, 480.0f, 860.0f, 22.0f, 22.0f, t + 700000000LL);
    assert(ga_input_poll_event(&eng, &ev) && ev.type == GA_EVT_DRAG_START);
    assert(ga_input_poll_event(&eng, &ev) && ev.type == GA_EVT_DRAG_MOVE);

    // Accidental edge palm while finger 2 is dragging -> rejected!
    ga_input_feed_touch(&eng, GA_TOUCH_DOWN, 3, 10.0f, 1200.0f, 30.0f, 25.0f, t + 710000000LL);
    assert(eng.palm_rejections == 2u);
    ga_input_feed_touch(&eng, GA_TOUCH_UP, 3, 10.0f, 1200.0f, 30.0f, 25.0f, t + 720000000LL);

    // Drop finger 2
    ga_input_feed_touch(&eng, GA_TOUCH_UP, 2, 560.0f, 920.0f, 22.0f, 22.0f, t + 760000000LL);
    assert(ga_input_poll_event(&eng, &ev) && ev.type == GA_EVT_DRAG_DROP);

    // 5. Horizontal Swipe Left & Right-Edge Control Center Pull-Down
    t += 1000000000LL;
    ga_input_feed_touch(&eng, GA_TOUCH_DOWN, 4, 800.0f, 1200.0f, 20.0f, 20.0f, t);
    ga_input_feed_touch(&eng, GA_TOUCH_MOVE, 4, 500.0f, 1205.0f, 20.0f, 20.0f, t + 40000000LL);
    float vx = 0.0f, vy = 0.0f;
    ga_input_pointer_velocity(&eng, 4, &vx, &vy);
    assert(vx < -1000.0f);
    ga_input_feed_touch(&eng, GA_TOUCH_UP,   4, 300.0f, 1210.0f, 20.0f, 20.0f, t + 80000000LL);
    assert(ga_input_poll_event(&eng, &ev) && ev.type == GA_EVT_SWIPE_LEFT);

    // Right-edge top pull-down -> GA_EVT_CONTROL_CENTER_PULL
    t += 500000000LL;
    ga_input_feed_touch(&eng, GA_TOUCH_DOWN, 5, 920.0f, 140.0f, 20.0f, 20.0f, t);
    ga_input_feed_touch(&eng, GA_TOUCH_MOVE, 5, 915.0f, 340.0f, 20.0f, 20.0f, t + 50000000LL);
    ga_input_feed_touch(&eng, GA_TOUCH_UP,   5, 910.0f, 460.0f, 20.0f, 20.0f, t + 90000000LL);
    assert(ga_input_poll_event(&eng, &ev) && ev.type == GA_EVT_CONTROL_CENTER_PULL);

    // 6. 2-Finger Pinch & Key Events & epoll wakeup
    t += 500000000LL;
    ga_input_feed_touch(&eng, GA_TOUCH_DOWN, 6, 400.0f, 1000.0f, 20.0f, 20.0f, t);
    ga_input_feed_touch(&eng, GA_TOUCH_DOWN, 7, 600.0f, 1000.0f, 20.0f, 20.0f, t + 1000000LL);
    ga_input_feed_touch(&eng, GA_TOUCH_MOVE, 7, 800.0f, 1000.0f, 20.0f, 20.0f, t + 30000000LL);
    assert(ga_input_poll_event(&eng, &ev) && ev.type == GA_EVT_PINCH && ev.scale > 1.8f);
    ga_input_feed_touch(&eng, GA_TOUCH_UP,   6, 400.0f, 1000.0f, 20.0f, 20.0f, t + 40000000LL);
    ga_input_feed_touch(&eng, GA_TOUCH_UP,   7, 800.0f, 1000.0f, 20.0f, 20.0f, t + 40000000LL);

    ga_input_feed_key(&eng, 4, 0u, true, t + 50000000LL); // BACK
    assert(ga_input_poll_event(&eng, &ev) && ev.type == GA_EVT_KEY_BACK);

    ga_input_wake(&eng);
    assert(ga_input_wait(&eng, 50) > 0);

    ga_input_destroy(&eng);
    printf("[PASS] Input engine: multi-touch, palm rejection, gestures, insets/IME, epoll wakeup\n");
}

static int g_vsync_cb_count = 0;
static void test_vsync_cb(int64_t frame_time_ns, void *ctx) {
    (void)frame_time_ns;
    (void)ctx;
    g_vsync_cb_count++;
}

static void test_pacing_engine(void) {
    assert(ga_pacing_quantize_hz(16666667LL) == 60u);
    assert(ga_pacing_quantize_hz(11111111LL) == 90u);
    assert(ga_pacing_quantize_hz(8333333LL) == 120u);
    assert(ga_pacing_quantize_hz(6944444LL) == 144u);

    assert(ga_pacing_configure_thread(GA_THREAD_RENDER));
    char tname[16] = {0};
    assert(pthread_getname_np(pthread_self(), tname, sizeof(tname)) == 0);
    assert(strcmp(tname, "ga-render") == 0);

    struct ga_pacing_engine p;
    assert(ga_pacing_init(&p, 60u, nullptr, 0u));
    assert(ga_pacing_request_vsync(&p, test_vsync_cb, nullptr));

    // Simulate transition from 60Hz -> 120Hz (8.333ms VSync ticks)
    int64_t t = 1000000000LL;
    for (int i = 0; i < 12; ++i) {
        ga_pacing_on_vsync(&p, t);
        ga_pacing_begin_frame(&p, t + 200000LL);
        // Make frame 5 jank (14ms > 1.25 * 8.333ms)
        int64_t work = (i == 10) ? 14000000LL : 3200000LL;
        ga_pacing_end_frame(&p, t + 200000LL + work);
        t += 8333333LL;
    }

    struct ga_pacing_stats st = ga_pacing_get_stats(&p);
    assert(g_vsync_cb_count == 12);
    assert(st.detected_hz == 120u);
    assert(st.vsync_period_ns == 8333333LL);
    assert(st.target_work_ns == (8333333LL * 3LL) / 4LL);
    assert(st.next_vsync_ns > st.render_deadline_ns);
    assert(st.total_frames == 12u);
    assert(st.jank_frames == 1u);
    assert(st.max_frame_work_ns == 14000000LL);

    // Now transition to 144Hz (6.944ms VSync ticks)
    for (int i = 0; i < 12; ++i) {
        ga_pacing_on_vsync(&p, t);
        t += 6944444LL;
    }
    st = ga_pacing_get_stats(&p);
    assert(st.detected_hz == 144u);

    ga_pacing_destroy(&p);
    printf("[PASS] Pacing engine: thread naming, 60/90/120/144Hz detection, VSync deadlines, jank telemetry\n");
}

int main(void) {
    test_astc_and_etc2_encoders();
    test_atlas_packing_staging_eviction_and_cache();
    test_renderer_and_all_ui_screens();
    test_input_engine_and_gestures();
    test_pacing_engine();
    printf("ALL GFX & INPUT C23 TESTS PASSED!\n");
    return 0;
}
