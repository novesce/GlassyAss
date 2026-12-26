// SPDX-License-Identifier: GPL-3.0-only
#include "custom.h"
#include "look.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void hex(void) {
    char code[8] = {};
    uint16_t text[7];
    for (uint32_t rgb = 0; rgb <= 0xffffff; rgb += 127) {
        custom_code(code, rgb | 0x12000000);
        char reference[8];
        snprintf(reference, sizeof reference, "#%06X", rgb);
        assert(!strcmp(code, reference));
        for (int i = 0; i < 7; ++i) text[i] = code[i];
        assert(custom_parse(text, 7) == (0xff000000 | rgb));
        for (int i = 1; i < 7; i += 2) if (text[i] >= 'A') text[i] += 32;
        assert(custom_parse(text + 1, 6) == (0xff000000 | rgb));
    }
    assert(!custom_parse(NULL, 6));
    assert(!custom_parse(text, 8) && !custom_parse(text, 5));
    assert(custom_parse(u"#ffffff", 7) == 0xffffffff);
    assert(custom_parse(u"000000", 6) == 0xff000000);
    assert(!custom_parse(u"0xffffff", 8) && !custom_parse(u" 00FFF", 6));
    assert(!custom_parse(u"##00000", 7) && !custom_parse(u"#00000", 6));
    assert(!custom_parse(u"１２３４５６", 6) && !custom_parse(u"abcd\0f", 6));
    for (int c = 0; c <= 65535; ++c) {
        text[0] = '#';
        text[3] = c;
        assert(!!custom_parse(text, 7) == ((c >= '0' && c <= '9') ||
            (c >= 'A' && c <= 'F') || (c >= 'a' && c <= 'f')));
    }
}

static void picker(void) {
    float hsv[] = {359.51f, .042937f, .125f};
    struct custom_picker p = custom_picker(hsv, -1, 0);
    assert(p.progress[0] == 360 && p.progress[1] == 4 && p.progress[2] == 13);
    for (int i = 0; i < 3; ++i) {
        int max = i ? 100 : 360;
        for (int n = 0; n <= max; ++n) {
            p = custom_picker(hsv, i, n);
            assert(p.progress[i] == n);
            assert(p.hsv[i] == (i ? n / 100.f : n));
            for (int j = 0; j < 3; ++j) if (i != j) assert(hsv[j] == p.hsv[j]);
            assert(p.saturation[0] == p.hsv[0] && p.brightness[0] == p.hsv[0]);
            assert(p.saturation[1] == 1 && p.saturation[2] == 1);
            assert(p.brightness[1] == p.hsv[1] && p.brightness[2] == 1);
        }
    }
    p = custom_picker(hsv, 2, 0);
    p = custom_picker(p.hsv, 0, 360);
    p = custom_picker(p.hsv, 2, 100);
    assert(p.hsv[0] == 360 && p.hsv[1] == hsv[1] && p.hsv[2] == 1);
}

static void controls(void) {
    LookValues draft;
    for (int i = 0; i < LK_COUNT; ++i) draft[i] = i;
    static constexpr int keys[] = {LK_OPACITY, LK_SHINE, LK_ANGLE, LK_CURVE, LK_STROKE,
        LK_DEPTH, LK_GRAIN, LK_WASH, LK_FRAME, LK_SIZE, LK_FONT};
    static constexpr int low[] = {0, 0, 0, 0, 0, 0, 3, 0, 0, 80, 80};
    static constexpr int high[] = {100, 100, 360, 100, 50, 100, 128, 100, 16, 120, 115};
    for (int area = LK_ALL; area < LK_AREAS; ++area)
        for (int mode = area ? -1 : LK_ORIGINAL; mode <= LK_CLAY; ++mode) {
            int start = LK_OFFSET + area * LK_STRIDE;
            draft[start] = mode;
            if (mode < 0) start = LK_OFFSET;
            int resolved = draft[start];
            int flags = mode < 0 ? LK_LINKED : 0;
            bool edges = resolved != LK_ORIGINAL && resolved != LK_BARE;
            if (edges) flags |= LK_EDGES;
            if (edges && resolved != LK_OUTLINE) flags |= LK_PALETTE;
            struct custom_panel p = custom_panel(draft, area, flags, 1);
            assert(p.mode == resolved && p.pattern == draft[start + LK_PATTERN]);
            assert(p.photo == draft[start + LK_PHOTO]);
            assert(!!(p.actions & CUSTOM_PROMPT_COLORS) == !edges);
            assert(!!(p.actions & CUSTOM_PROMPT_TEXTURE) == (!edges || resolved == LK_OUTLINE));
            assert(!!(p.actions & CUSTOM_LINK_ONE) == (area && mode >= 0));
            assert(!!(p.actions & CUSTOM_LINK_ALL) == !area);
            for (int i = 0; i < CUSTOM_SLIDERS; ++i) {
                struct custom_slider s = p.sliders[i];
                int min = i == CUSTOM_STROKE && resolved == LK_OUTLINE ? 1 : low[i];
                assert(s.minimum == min && s.range == high[i] - min);
                assert(s.op == (i < CUSTOM_WASH ? LK_SET : LK_GLOBAL) && s.key == keys[i]);
                assert(s.value == draft[(i < CUSTOM_WASH ? start : 0) + keys[i]]);
            }
        }
    assert(!(custom_panel(draft, LK_ALL, 0, 0).actions & CUSTOM_LINK_ALL));
    assert(!custom_panel(draft, LK_AREAS, 0, 0).actions);
}

int main(void) {
    controls();
    hex();
    picker();
    for (int k = 8; k <= 64; ++k) {
        float d = k / 16.f;
        int wide = (int)floor(340*d + .5), tall = (int)floor(490*d + .5) + 37;
        struct custom_layout a = custom_layout(wide, tall, 37, d, 1.19f);
        assert(a.pinned && a.columns == 3 && a.height == tall / 6);
        a = custom_layout(wide - 1, tall - 1, 37, d, 1);
        assert(!a.pinned && a.columns == 2 && a.height == (int)floor(106*d + .5));
        a = custom_layout(wide, 4000, 0, d, 1.2f);
        assert(a.pinned && a.columns == 2 && a.height == (int)floor(132*d + .5));
    }
    puts("Hex input, picker precision, ramps and customization layout passed");
}
