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
    assert(p.changed == 31);
    assert(p.progress[0] == 360 && p.progress[1] == 4 && p.progress[2] == 13);
    for (int i = 0; i < 3; ++i) {
        int max = i ? 100 : 360;
        for (int n = 0; n <= max; ++n) {
            p = custom_picker(hsv, i, n);
            assert(p.progress[i] == n);
            assert((p.changed & 7) == (1 << i));
            assert(!!(p.changed & CUSTOM_SAT_RAMP) == (i == 0));
            assert(!!(p.changed & CUSTOM_VALUE_RAMP) == (i < 2));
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

static void swatches(void) {
    int32_t defaults[LK_DIAL - LK_INK];
    for (int i = LK_INK; i < LK_DIAL; ++i) defaults[i-LK_INK] = 0xff102000u + i;
    LookValues v = {};
    struct custom_swatch s[CUSTOM_SWATCHES];
    for (int pass = 0; pass < 2; ++pass) {
        if (pass) for (int i = LK_INK; i < LK_DIAL; ++i) v[i] = 0xff223300u + i;
        int n = custom_swatches(s, v, defaults, LK_COLORS, LK_ALL, 0, 0, false);
        assert(n == 17 && s[0].op == LK_MATCH && s[0].reset == LK_MATCH && !s[0].automatic);
        assert(s[0].value == (pass ? v[LK_ACCENT] : defaults[LK_ACCENT-LK_INK]));
        uint64_t used = 0;
        for (int i = 1; i < n; ++i) {
            int key = s[i].key;
            assert(key >= LK_INK && key < LK_DIAL && !(used & (1ull << key)));
            used |= 1ull << key;
            assert(s[i].op == LK_GLOBAL && s[i].reset == LK_GLOBAL && s[i].automatic == !pass);
            assert(s[i].value == (pass ? v[key] : defaults[key-LK_INK]));
        }
        assert(s[1].key == LK_SKY && s[9].key == LK_RADIO && s[16].key == LK_SUB);
    }
    v[LK_OFFSET+LK_STRIDE] = -1;
    v[LK_OFFSET+LK_TINT] = 0xff003344;
    v[LK_OFFSET+LK_PIGMENT] = 0xff203040;
    int flags = LK_EDGES | LK_PALETTE | LK_SECOND | LK_HAS_TEXTURE;
    assert(custom_swatches(s, v, defaults, LK_MATERIALS, LK_DOCK, flags, 0, false) == 5);
    assert(s[0].value == v[LK_OFFSET+LK_TINT] && !s[0].automatic);
    assert(s[1].key == LK_END && !s[1].automatic && s[1].value == 0);
    assert(s[2].key == LK_PIGMENT && !s[2].automatic && s[2].value == v[LK_OFFSET+LK_PIGMENT]);
    assert(s[3].key == LK_LIGHT && s[3].automatic && s[3].value == -1);
    for (int i = 0; i < 5; ++i) assert(s[i].op == LK_SET && s[i].reset == LK_DEFAULT_FIELD);
    assert(custom_swatches(s, v, defaults, LK_MATERIALS, LK_DOCK, LK_EDGES, 0, false) == 1);
    assert(s[0].key == LK_EDGE);
    assert(!custom_swatches(s, v, defaults, LK_MATERIALS, LK_ALL, 0, 0, false));
    flags = LK_WIDGET_NAMES | LK_CLOCK_FACE | LK_SECOND_HAND;
    assert(custom_swatches(s, v, defaults, LK_WIDGETS, 0, flags, 0, false) == 5);
    assert(s[3].key == LK_HAND && s[4].key == LK_WIDGET_INK);
    assert(custom_swatches(s, v, defaults, LK_WIDGETS, 0, 0, 0, false) == 1 && s[0].key == LK_CLOCK);
    assert(custom_swatches(s, v, defaults, LK_WIDGETS, 0, flags, 1, false) == 5 && s[0].key == LK_MONTH);
    assert(custom_swatches(s, v, defaults, LK_WIDGETS, 0, flags, 1, true) == 1 && s[0].key == LK_WIDGET_INK);
    flags = LK_ICON_TINT | LK_ICON_NAMES | LK_SHADOW_COLOR;
    assert(custom_swatches(s, v, defaults, LK_ICONS, 0, flags, 0, false) == 3);
    assert(s[0].key == LK_ICON && s[1].key == LK_INK && s[2].key == LK_SHADE);
    assert(!custom_swatches(s, v, defaults, LK_ICONS, 0, 0, 0, false));
}

// Compare the editor plan with the original view hierarchy rules. In
// particular an enabled color alone must not reveal a hidden group.
static void bindings(void) {
    const char *titles[CUSTOM_BINDINGS];
    int32_t b[CUSTOM_BINDINGS];
    assert(!custom_titles(-1, titles) && !custom_titles(LK_MORE+1, titles));
    for (int page=LK_MATERIALS; page<=LK_MORE; ++page) {
        int captions=custom_titles(page,titles);
        assert(captions>0 && captions<=CUSTOM_BINDINGS);
        for (int bits=0; bits<4096; ++bits) {
            int state=page==LK_MATERIALS ? ((bits&63)<<3) | ((bits&448)<<11) : (bits&127)<<9;
            int slot=(bits>>9)&1;
            bool active=bits&1024, lite=bits&2048;
            int n=custom_bind(b,page,state,slot,active,lite,bits&1 ? LK_BARE : LK_ORIGINAL);
            assert(n>0 && n<=captions);
            int last=-1, inks=0, grids=0, sliders=0, textures=0;
            for (int i=0;i<n;++i) {
                int id=b[i]>>16, kind=(b[i]>>8)&255, key=b[i]&255;
                assert(id>last && id<captions && titles[id] && *titles[id]);
                last=id;
                assert(kind<=CE_RESET);
                if (kind==CE_INK) {
                    ++inks;
                    assert(page==LK_MATERIALS ? key<LK_STRIDE :
                           key==0 || (key>=LK_INK && key<LK_DIAL));
                }
                if (kind==CE_LINK) assert(key<CE_LINK_COUNT);
                if (kind==CE_SLIDER) { assert(key<CUSTOM_SLIDERS); ++sliders; }
                if (kind==CE_OPTIONS) ++grids;
                if (kind==CE_TEXTURES) ++textures;
            }
            switch(page) {
            case LK_MATERIALS: {
                bool edges=state&LK_EDGES, palette=edges && (state&LK_PALETTE);
                assert(textures==palette);
                assert(inks==edges + (palette ? 2+!!(state&LK_SECOND)+!!(state&LK_HAS_TEXTURE) : 0));
                assert(sliders==(edges ? 2+!!(state&LK_RADIUS) : 0) +
                       (palette ? 2+!!(state&LK_HAS_TEXTURE)+!!(state&LK_TILE_SIZE) : 0));
                break;
            }
            case LK_WIDGETS:
                assert(grids==1+(!slot && !active ? 1+!!(state&LK_CLOCK_FACE) : 0));
                assert(sliders==active);
                assert(inks==!!(state&LK_WIDGET_NAMES)+(active ? 0 : slot ? 4 :
                       state&LK_CLOCK_FACE ? 3+!!(state&LK_SECOND_HAND) : 1));
                break;
            case LK_ICONS:
                assert(grids==(state&LK_ICON_NAMES ? 4 : 2));
                assert(inks==!!(state&LK_ICON_TINT)+(state&LK_ICON_NAMES ? 1+!!(state&LK_SHADOW_COLOR) : 0));
                break;
            case LK_COLORS: assert(inks==CUSTOM_SWATCHES && sliders==1); break;
            case LK_MOTION: assert(grids==4 && n==7); break;
            case LK_MORE: assert(n==13 && (b[n-1]&255)==CE_GENERAL); break;
            }
        }
    }
}

int main(void) {
    bindings();
    swatches();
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
