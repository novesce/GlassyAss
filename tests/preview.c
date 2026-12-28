// SPDX-License-Identifier: GPL-3.0-only
#include "preview.h"
#include "look.h"
#include <math.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>

static void frames(void) {
    float old[PREVIEW_FRAME], next[PREVIEW_FRAME];
    for (int effect = 1; effect <= 5; ++effect) {
        for (int i = 0; i < PREVIEW_FRAME; ++i) old[i] = NAN;
        for (int t = 0; t <= 120; ++t) {
            preview_frame(next, 317, 569, effect, t / 120.f);
            unsigned changed = preview_changes(old, next);
            if (!t) assert(changed == preview_changes(nullptr, next));
            assert(!t ? changed == 0x3fff : (changed & 129) == 129);
            if (t && effect == 1) assert(changed == 129);
            for (int i = 0; i < PREVIEW_FRAME; ++i)
                if (changed & (1u << i)) old[i] = next[i];
            assert(!memcmp(old, next, sizeof old));
            assert(!preview_changes(old, next));
        }
    }
}

static void scenes(void) {
    int32_t v[LK_OFFSET] = {}, defaults[LK_DIAL - LK_INK];
    for (int i = LK_INK; i < LK_DIAL; ++i) defaults[i-LK_INK] = 0xff112200u + i;
    struct preview_theme theme = {0xff654321, 0xff123456, 0xffffffff};
    struct preview_scene p;
    struct preview_sample sample = {737, 309, 467, 863, LK_DOCK, -1, 2.625f, false};
    v[LK_LABELS] = 1; v[LK_WEIGHT] = 2; v[LK_SHADOW] = 3;
    v[LK_FONT] = 107; v[LK_SIZE] = 113; v[LK_WASH] = 49;
    v[LK_INK] = 0xff232323; v[LK_SKY] = 0xffabcdef;
    for (int i = 1; i < 600; i++) {
        float w = sample.width = 81 + 3*i, b = sample.height = 47 + i;
        float d = sample.density = .75f + (i % 65) / 16.f, m = 9*d;
        assert(preview_look(&p, sample, v, defaults, theme) == PV_MAX);
        assert((uint32_t)p.wash == 0x7cabcdef && p.bold && p.blur == 3*d);
        assert(p.sky_top == b - fmaxf(b, w*863/467) && p.margin == m);
        assert(p.right == w-m && p.bottom == b-m && p.inner_w == w-2*m && p.inner_h == b-2*m);
        assert(p.radius == fminf(24*d, b*.24f));
        float cell = (w-2*m)/4, side = fminf(cell*.66f,b*.44f)*113/100;
        for (int j = 0; j < 4; ++j) {
            float x = m + cell*(j+.5f), y = b*.405f;
            int k = 2*j;
            assert(p.attrs[k][0] == PV_ICON && p.attrs[k][2] == j && p.attrs[k+1][0] == PV_LABEL);
            assert(p.coords[k][0] == x-side/2 && p.coords[k][1] == y-side/2);
            assert(p.coords[k][2] == x+side/2 && p.coords[k][3] == y+side/2 && p.coords[k][4] == side*.25f);
            assert(p.attrs[k+1][1] == v[LK_INK] && p.coords[k+1][2] == fminf(12*d,cell*.17f)*107/100);
            assert(p.coords[k+1][3] == x-cell*.47f && p.coords[k+1][4] == x+cell*.47f);
        }
    }
    v[LK_LABELS] = 0;
    sample.sky_width = 0;
    assert(preview_look(&p, sample, v, defaults, theme) == 4 && !p.sky_top);
    sample.area = LK_LEFT;
    sample.key = LK_ACCENT;
    v[LK_SECONDS] = 1;
    assert(!preview_settings(sample.area, sample.key));
    assert(preview_look(&p, sample, v, defaults, theme) == 7);
    assert(p.attrs[1][0] == PV_MARKS && p.attrs[1][2] == 12 && p.coords[1][4] == 30);
    assert(p.attrs[2][2] == PV_TWELVE && p.attrs[5][1] == defaults[LK_HAND-LK_INK]);
    assert(p.attrs[6][2] == PV_CLOCK && p.attrs[6][1] == v[LK_INK]);
    sample.lite = true;
    v[LK_DIAL] = 1;
    assert(preview_look(&p, sample, v, defaults, theme) == 5 && p.attrs[2][0] == PV_LINE);
    v[LK_DIAL] = 2;
    assert(preview_look(&p, sample, v, defaults, theme) == 2);
    assert(p.attrs[0][2] == PV_TIME && p.attrs[0][1] == -1);
    sample.area = LK_RIGHT;
    assert(preview_look(&p, sample, v, defaults, theme) == 6);
    assert(p.attrs[3][2] == PV_17 && p.attrs[5][2] == PV_CALENDAR);
    sample.area = LK_SEARCH;
    for (int key = -1; key < LK_OFFSET; ++key) {
        sample.key = key;
        int count = preview_look(&p, sample, v, defaults, theme);
        if ((key >= LK_ACCENT && key <= LK_METER) || (key >= LK_PANEL && key <= LK_SUB)) {
            assert(count == 7 && p.attrs[0][1] == theme.panel && p.attrs[1][1] == theme.card);
            assert(p.attrs[2][1] == theme.ink && (uint32_t)p.attrs[3][1] == 0xff8b8b8b);
            int field = key == LK_RADIO || key == LK_METER ? key : LK_SWITCH;
            assert(p.attrs[4][1] == defaults[field-LK_INK] && p.attrs[6][2] == PV_EDIT);
        } else {
            assert(count == 4 && p.attrs[0][2] == PV_SEARCH);
            assert(p.attrs[0][1] == defaults[(key == LK_RESULT ? LK_RESULT : LK_PEBBLE)-LK_INK]);
            assert(p.coords[2][2] == 4*sample.density);
        }
    }
}

static void chips(void) {
    int32_t sizes[2 * PV_CHIPS];
    float plan[PV_CHIP * PV_CHIPS + 1], reference[PV_CHIP];
    for (int count = 1; count <= PV_CHIPS; ++count) {
        // Include unfilled saved slots, alternating weighted columns, and
        // unique sizes to exercise both the copy and projection paths.
        for (int i = 0; i < count; ++i) {
            sizes[2*i] = i % 7 ? 113 + i % 2 : 0;
            sizes[2*i+1] = i % 7 ? (i < 14 ? 70 : i + 80) : 0;
        }
        for (int sky = 0; sky <= 2; ++sky) {
            int sw = sky * 537, sh = sky == 1 ? 965 : 370;
            float d = .75f + count * .125f;
            plan[count * PV_CHIP] = -123;
            preview_chips(plan, sizes, count, sw, sh, d);
            assert(plan[count * PV_CHIP] == -123);
            for (int i = 0; i < count; ++i) {
                preview_chip(reference, sizes[2*i], sizes[2*i+1], sw, sh, d);
                assert(!memcmp(reference, plan + i * PV_CHIP, sizeof reference));
            }
        }
    }
}

// Compare the exact triples Android would convert, including unrounded
// values from hex input. A pasted RGB sample cannot substitute for HSV.
static void ramps(void) {
    float before[] = {-1, 0, 0};
    float initial[] = {60, 1, 1};
    assert(preview_ramps(before, initial, false) == (PV_CONVERT | PV_SATURATION << 2));
    for (int h = 0; h <= 360; ++h) {
        for (int s = 0; s <= 100; ++s) {
            for (unsigned bits = 0; bits < 16; ++bits) {
                bool slider = bits & 1;
                float hsv[] = {h, s / 100.f, bits & 2 ? 1.f : .99999994f};
                before[0] = bits & 4 ? h : h + .0625f;
                before[1] = bits & 8 ? hsv[1] : .377123f;
                unsigned plan = preview_ramps(before, hsv, slider);
                unsigned sat = plan & 3, value = plan >> 2;
                assert((sat == PV_KEEP) == (before[0] == hsv[0]));
                assert((value == PV_KEEP) == (before[0] == hsv[0] && before[1] == hsv[1]));
                if (sat == PV_SAMPLE) assert(slider && hsv[1] == 1 && hsv[2] == 1);
                if (value == PV_SAMPLE) assert(slider && hsv[2] == 1);
                if (value == PV_SATURATION) assert(hsv[1] == 1);
                assert(sat != PV_SATURATION && value <= PV_SATURATION);
            }
        }
    }
}

int main(void) {
    frames();
    scenes();
    chips();
    ramps();
    float tiles[PREVIEW_WORDS * PREVIEW_TILES];
    float sample[PREVIEW_WORDS * PREVIEW_TILES];
    int full = preview_tiles(tiles, 144, 288, 4, -1);
    int loose = preview_tiles(sample, 144, 288, 4, -2);
    assert(loose == full - 2);
    for (int i = 0; i < loose; ++i)
        for (int f = 0; f < PREVIEW_WORDS; ++f)
            assert(sample[i * PREVIEW_WORDS + f] == tiles[(i + (i >= 3) + (i >= 6)) * PREVIEW_WORDS + f]);
    assert(!preview_tiles(tiles, 0, 200, 4, 3));
    assert(!preview_tiles(tiles, 112, 200, 0, 3));
    for (int cols = 4; cols <= 6; ++cols) {
        for (int widgets = -1; widgets <= 3; ++widgets) {
            int n = preview_tiles(tiles, 112, 200, cols, widgets);
            assert(n > 0 && n <= PREVIEW_TILES);
            int used = widgets < 0 ? 0 : !!(widgets & 1) + !!(widgets & 2);
            assert((n - used) % cols == 0);
            for (int i = 0; i < n; ++i) {
                float *t = tiles + i * PREVIEW_WORDS;
                assert(t[0] >= 0 && t[1] >= 0 && t[2] <= 112 && t[3] <= 200 && t[4] > 0);
            }
        }
        for (int size = 80; size <= 120; ++size)
            for (int labels = 0; labels < 3; ++labels) {
                struct display d = {.top = 111, .bottom = 42, .columns = cols,
                                    .fixed_labels = labels == 1, .hide_labels = labels == 2};
                struct grid g = grid_profile(1080, 2340, 2.8125f, d, true, size);
                struct cell_metrics m = cell_metrics(1080, g.cell_w, g.scale, true, size,
                                                     d.fixed_labels, d.hide_labels);
                assert(m.icon == g.icon && m.label == g.label);
                assert((m.label == 0) == d.hide_labels && m.icon < g.cell_w);
            }
    }
    for (int effect = 1; effect <= 5; ++effect) {
        float f[PREVIEW_FRAME];
        preview_frame(f, 112, 200, effect, .25f);
        assert(f[0] == -28 && f[7] == 84);
        assert(f[3] == (effect == 2 ? 5 : 0) && f[11] == (effect == 3 ? -30 : 0));
        assert(f[5] == (effect == 4 ? .875f : 1));
        assert(f[13] == (effect == 5 ? .25f : effect == 4 ? .625f : 1));
    }
    puts("Settings grid, icon sizes, captions, page transitions, preview chips and color ramps passed");
}
