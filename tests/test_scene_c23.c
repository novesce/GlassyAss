// SPDX-License-Identifier: GPL-3.0-only
// Integration test for the pixel-faithful C23 scene renderer, FreeSans TTF,
// native/ optics/layout/widgets/roles/calculator, and zero-JNI hot-path guard.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "../shim/os_bridge_jni.h"
#include "../src/core/launcher_state.h"
#include "../src/gfx/ui_renderer.h"
#include "../src/gfx/vulkan_renderer.h"
#include "../src/legacy/legacy_workspace.h"

#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t *load_file(const char *path, size_t *out_len) {
    FILE *fp = fopen(path, "rb");
    assert(fp != nullptr);
    assert(fseek(fp, 0, SEEK_END) == 0);
    long sz = ftell(fp);
    assert(sz > 0);
    assert(fseek(fp, 0, SEEK_SET) == 0);
    uint8_t *buf = (uint8_t *)malloc((size_t)sz);
    assert(buf != nullptr);
    assert(fread(buf, 1, (size_t)sz, fp) == (size_t)sz);
    fclose(fp);
    *out_len = (size_t)sz;
    return buf;
}

int main(void) {
    void *shm = calloc(1u, GA_IPC_TOTAL_BYTES);
    assert(shm != nullptr);
    assert(ga_os_bridge_bind_host_mock(shm, GA_IPC_TOTAL_BYTES, "/tmp", "/tmp", nullptr, nullptr));

    struct ga_launcher_state *st = (struct ga_launcher_state *)calloc(1u, sizeof(*st));
    struct ga_legacy_state *legacy = (struct ga_legacy_state *)calloc(1u, sizeof(*legacy));
    struct ga_scene_engine *se = (struct ga_scene_engine *)calloc(1u, sizeof(*se));
    struct ga_gfx_renderer *gfx = (struct ga_gfx_renderer *)calloc(1u, sizeof(*gfx));
    assert(st && legacy && se && gfx);

    assert(ga_launcher_init(st, nullptr));
    ga_legacy_init(legacy, 320, 640, 1.0f, 128, 26);
    st->look.current.active_preset = 4u; // Night default
    st->widgets.slots[0].kind = GA_WIDGET_CLOCK;
    st->widgets.slots[1].kind = GA_WIDGET_CALENDAR;
    st->settings.icon_pack_mode = GA_ICON_PACK_WHITESUR;
    st->settings.grid_cols = 4u;
    st->cc.handle_enabled = 1u;
    st->cc.brightness = 0.5f;
    st->cc.volume = 0.6f;

    assert(ga_scene_init(se, 320u, 640u, 1.0f));
    assert(ga_gfx_init(gfx, nullptr, 320u, 640u, "/tmp", true));

    // Load real GNU FreeSans Regular & Bold
    size_t len_reg = 0, len_bold = 0;
    uint8_t *ttf_reg = load_file("res/font/freesans.ttf", &len_reg);
    uint8_t *ttf_bold = load_file("res/font/freesans_bold.ttf", &len_bold);
    assert(ga_scene_load_font(se, false, ttf_reg, len_reg));
    assert(ga_scene_load_font(se, true, ttf_bold, len_bold));
    free(ttf_reg);
    free(ttf_bold);

    ga_scene_rebuild_workspace(se, st);
    assert(se->item_count >= 7);
    ga_scene_bake_if_needed(se, st);
    assert(se->scene_baked);

    // Exercise Calculator 7 + 8 = 15
    assert(calculator_press(&se->calc, '7'));
    assert(calculator_press(&se->calc, '+'));
    assert(calculator_press(&se->calc, '8'));
    assert(calculator_press(&se->calc, '='));
    assert(strcmp(se->calc.display, "15") == 0);

    // Render every screen inside strict hot-path guard and verify zero JNI violations + non-black pixels
    const enum ga_screen screens[] = {
        GA_SCREEN_WELCOME, GA_SCREEN_HOME, GA_SCREEN_CONTROL_CENTER,
        GA_SCREEN_SEARCH, GA_SCREEN_LIBRARY, GA_SCREEN_SETTINGS,
        GA_SCREEN_CALCULATOR, GA_SCREEN_WEATHER, GA_SCREEN_GALLERY,
        GA_SCREEN_APP_LOCK, GA_SCREEN_LEGACY_HOME,
    };
    for (size_t i = 0; i < sizeof(screens) / sizeof(screens[0]); i++) {
        st->screen = screens[i];
        ga_os_bridge_enter_hot_path();
        ga_scene_render_frame(se, st, legacy, 1000000000ULL + (uint64_t)i * 16666667ULL);
        assert(ga_gfx_begin_frame(gfx));
        assert(ga_gfx_present_pixels(gfx, se->fb_rgba, se->width, se->height));
        ga_os_bridge_leave_hot_path();
        assert(se->hit_count > 0u);
        uint64_t sum = 0u;
        for (uint32_t p = 0u; p < se->width * se->height; p += 17u) {
            sum += (gfx->sw_framebuffer[p] & 0xFFFFFFu);
        }
        assert(sum > 0u);
    }

    assert(ga_os_bridge_shm()->hot_path_jni_violations == 0u);

    ga_gfx_destroy(gfx);
    ga_scene_destroy(se);
    ga_launcher_destroy(st);
    ga_os_bridge_unbind();
    free(gfx);
    free(se);
    free(legacy);
    free(st);
    free(shm);
    printf("test_scene_c23: ALL 11 SCREENS + FREESANS + ZERO-HOT-PATH-JNI PASSED\n");
    return 0;
}
