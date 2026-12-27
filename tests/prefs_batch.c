// SPDX-License-Identifier: GPL-3.0-only
#include "custom.h"
#include "look.h"
#include "setting_plan.h"
#include <assert.h>
#include <stdio.h>

static int grid(const int32_t *data, int at, int size, int columns, int selected, int base, bool transition) {
    for (int i = 0; i < size; ++i) {
        bool active = selected == i;
        assert(data[at++] == (i % columns == 0));
        assert(data[at++] == (i+1 == size ? columns-1-i%columns : 0));
        assert(data[at++] == active);
        assert((uint32_t)data[at++] == (active ? 0xff224c48 : 0xff2b2f3c));
        int value = base > 0 ? base+i : active ? -1 : i+transition;
        assert(data[at++] == value);
    }
    return at;
}

static void pages(void) {
    int32_t data[CUSTOM_PAGE_WORDS+1], defaults[LK_DIAL-LK_INK] = {};
    struct custom_swatch rows[CUSTOM_SWATCHES];
    LookValues v = {};
    for (int cols = 2; cols <= 3; ++cols)
    for (int k = -1; k <= 14; ++k)
    for (int bits = 0; bits < 32; ++bits)
    for (int page = LK_MATERIALS; page <= LK_MOTION; ++page) {
        int slot = bits & 1;
        bool active = bits & 2, face = bits & 4, names = bits & 8, palette = bits & 16;
        int flags = (face ? LK_CLOCK_FACE : 0) | (names ? LK_ICON_NAMES : 0) |
                    (palette ? LK_EDGES | LK_PALETTE | LK_HAS_TEXTURE : 0);
        for (int i = 0; i < LK_COUNT; ++i) v[i] = (k+i)%9;
        v[LK_OFFSET] = k;
        v[LK_OFFSET+LK_PATTERN] = 14-k;
        v[LK_TRANSITION] = k;
        struct custom_panel p = custom_panel(v, 0, flags, 0);
        int count = custom_swatches(rows, v, defaults, page, 0, flags, slot, active);
        int at = -1;
        data[CUSTOM_PAGE_WORDS] = 123;
        int n = custom_page(data, v, &p, rows, count, page, cols, flags, slot, active, &at);
        assert(n <= CUSTOM_PAGE_WORDS && data[CUSTOM_PAGE_WORDS] == 123);
        assert(at == (page == LK_MOTION ? 0 : page == LK_MATERIALS ? 104 : 170));
        for (int i = 0; i < count; ++i) {
            int j = 59 + 3 * rows[i].key;
            assert(data[j] == rows[i].value && data[j+1] == rows[i].op && data[j+2] == rows[i].reset);
        }
        if (page == LK_MATERIALS) {
            at = grid(data, at, 13, cols, k, 0, false);
            if (palette) at = grid(data, at, 14, cols, 14-k, 13, false);
        } else if (page == LK_WIDGETS) {
            at = grid(data, at, 2, 2, slot, -1, false);
            if (!active && !slot) {
                at = grid(data, at, 3, cols, v[LK_DIAL], -1, false);
                if (face) at = grid(data, at, 2, 2, v[LK_SECONDS], -1, false);
            }
            at = grid(data, at, 2, 2, v[LK_CAPTIONS], -1, false);
        } else if (page == LK_ICONS) {
            at = grid(data, at, 3, cols, v[LK_ICON_MODE], -1, false);
            at = grid(data, at, 2, 2, v[LK_LABELS], -1, false);
            if (names) {
                at = grid(data, at, 3, cols, v[LK_WEIGHT], -1, false);
                at = grid(data, at, 4, cols, v[LK_SHADOW], -1, false);
            }
        } else if (page == LK_MOTION) {
            at = grid(data, at, 7, cols, v[LK_UP], -1, false);
            at = grid(data, at, 7, cols, v[LK_DOWN], -1, false);
            at = grid(data, at, 5, cols, k-1, -1, true);
            at = grid(data, at, 2, 2, v[LK_REDUCED], -1, false);
        }
        assert(n == at);
    }
}

int main(void) {
    pages();
    float hsv[] = {359.9f, .53f, .789f};
    for (int channel = -1; channel < 3; ++channel)
    for (int progress = 0; progress <= 360; ++progress) {
        struct custom_picker p = custom_picker(hsv, channel, progress);
        uint64_t list = custom_picker_updates(&p);
        for (int i = 0; i < 5; ++i) if (p.changed & (1 << i)) {
            assert((int)(list & 7) == i+1);
            if (i < 3) assert((int)((list >> 3) & 511) == p.progress[i]);
            list >>= 12;
        }
        assert(!list);
    }
    int32_t data[3 * SET_ENTRIES];
    for (int i = 0; i < 36; ++i) data[i] = i;
    setting_styles(data);
    assert(data[SET_FONT_MIN] == 80 && data[SET_FONT_RANGE] == 35);
    int index[] = {19,22,28,29,17,30,18,21,25,26,16,27};
    for (int i = 0; i < 12; ++i) assert(data[36+i] == index[i]);
    for (int k = 0; k < 16; ++k) {
        struct setting_row rows[SET_ENTRIES];
        int n = setting_rows(rows, k&1, k&2, k&4, k&8);
        setting_bindings(data, rows, n);
        for (int i = 0; i < n; ++i) {
            assert(data[3*i] == rows[i].action && data[3*i+1] == rows[i].group);
            assert(data[3*i+2] == (rows[i].flags & 1 ? 42 : rows[i].flags != 0));
        }
    }
    puts("Editor page grids, swatches, picker commands and presentation styles passed");
}
