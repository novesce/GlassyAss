// SPDX-License-Identifier: GPL-3.0-only
// Unit test for pure C23 TrueType parser & anti-aliased rasterizer against GNU FreeSans.
#include "../src/gfx/ttf_font.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t *read_all(const char *path, size_t *out_len) {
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

static void test_font(const char *path, const char *label) {
    size_t len = 0;
    uint8_t *raw = read_all(path, &len);
    struct ga_ttf_font font = {0};
    assert(ga_ttf_init(&font, raw, len, false));
    assert(font.loaded);
    assert(font.units_per_em > 0);
    assert(font.num_glyphs > 100);

    float asc = 0.0f, desc = 0.0f, gap = 0.0f;
    ga_ttf_vmetrics(&font, 16.0f, &asc, &desc, &gap);
    assert(asc > 8.0f && asc < 20.0f);
    assert(desc < 0.0f);

    float w_hello = ga_ttf_measure_utf8(&font, "Welcome to GlassyAss", 24.0f);
    assert(w_hello > 100.0f && w_hello < 400.0f);

    // Check individual glyphs rasterize with non-zero coverage
    const char *sample = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789";
    for (const char *p = sample; *p; p++) {
        const struct ga_ttf_glyph *g = ga_ttf_get_glyph(&font, (uint32_t)(unsigned char)*p, 18.0f);
        assert(g != nullptr && g->valid);
        assert(g->advance > 0.0f);
        assert(g->w > 0 && g->h > 0);
        uint64_t sum = 0;
        const uint8_t *alpha = font.alpha_pool + g->pool_offset;
        for (uint32_t i = 0; i < (uint32_t)g->w * (uint32_t)g->h; i++) sum += alpha[i];
        assert(sum > 0);
    }

    // Render into an RGBA8888 buffer and verify pixels changed
    const uint32_t W = 320, H = 80;
    uint32_t *fb = (uint32_t *)calloc(W * H, sizeof(uint32_t));
    assert(fb != nullptr);
    ga_ttf_draw_utf8_shadow(&font, fb, W, H, W, 160.0f, 36.0f, 22.0f,
                            0xFFFFFFFFu, 0x99000000u, 1.5f, 1, 300.0f,
                            "Welcome to GlassyAss");
    ga_ttf_draw_utf8(&font, fb, W, H, W, 160.0f, 64.0f, 13.0f,
                     0xFFE0E0FFu, 1, 300.0f,
                     "DECEMBER  25  Search  App Library");

    uint32_t non_zero = 0;
    for (uint32_t i = 0; i < W * H; i++) {
        if ((fb[i] >> 24) > 0) non_zero++;
    }
    assert(non_zero > 400);
    printf("[ttf_test] %s: upem=%u glyphs=%u w24=%.1fpx lit_px=%u pool=%uB OK\n",
           label, font.units_per_em, font.num_glyphs, (double)w_hello,
           non_zero, font.pool_used);

    free(fb);
    ga_ttf_destroy(&font);
    free(raw);
}

int main(void) {
    test_font("res/font/freesans.ttf", "FreeSans Regular");
    test_font("res/font/freesans_bold.ttf", "FreeSans Bold");
    printf("test_ttf_font: ALL PASSED\n");
    return 0;
}
