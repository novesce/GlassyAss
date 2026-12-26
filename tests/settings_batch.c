// SPDX-License-Identifier: GPL-3.0-only
#include "custom.h"
#include "look.h"
#include "preview.h"
#include "setting_plan.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static void grids(void) {
    int32_t cells[CUSTOM_CELLS * 5 + 1];
    for (int n = 1; n <= CUSTOM_CELLS; ++n)
        for (int cols = 1; cols <= CUSTOM_CELLS; ++cols)
            for (int active = -1; active <= n; ++active)
                for (int base = -1; base <= 13; ++base) {
                    cells[5*n] = 99;
                    assert(custom_grid(cells, n, cols, active, base));
                    for (int i = 0; i < n; ++i) {
                        int32_t *c = cells + 5*i;
                        assert(c[0] == (i % cols == 0));
                        assert(c[1] == (i == n-1 ? (cols - n%cols)%cols : 0));
                        assert(c[2] == (i == active));
                        assert((uint32_t)c[3] == (i == active ? 0xff224c48 : 0xff2b2f3c));
                        assert(c[4] == (base < 0 ? -1 : i + base));
                    }
                    assert(cells[5*n] == 99);
                }
    assert(!custom_grid(cells, 15, 2, 0, -1));
    assert(!custom_grid(cells, 1, 0, 0, -1));
}

static void choices(void) {
    int32_t data[SET_CHOICE_WORDS + 1] = {[SET_CHOICE_WORDS] = 91};
    for (int mask = 0; mask < 8; ++mask) {
        bool style = mask & 1, dark = mask & 2, enabled = mask & 4;
        for (int m = -1; m <= 1440; ++m) {
            float d = (m + 80) / 160.f;
            int mode = m % 5;
            setting_choices(data, style, dark, enabled, mode, d, m, 1439-m);
            for (int i = 0; i < 2; ++i) {
                int k = i*5, minutes = i ? 1439-m : m;
                assert(data[k] == roundf((i ? 20 : 32)*d));
                assert(data[k+1] == roundf((i ? 32 : 20)*d));
                assert(data[k+2] == ((style ? dark : i) ? -14671840 : -1));
                assert(data[k+3] == ((style ? enabled : !dark) == !i));
                assert(data[k+4] == i+1);
                assert(data[14+2*i] == minutes/60 && data[15+2*i] == minutes%60);
            }
            assert(data[10] == 3 && data[11] == (mode == 3));
            assert(!data[12] && data[13] == (mode == 0) && data[18] == 91);
        }
    }
}

int main(void) {
    float tiles[PREVIEW_TILES * PREVIEW_WORDS];
    for (int w = 1; w <= 8192; ++w) {
        assert(preview_tiles(tiles, w, 2*w, 4, 3) <= 22);
        assert(preview_tiles(tiles, w, w*200/112, 4, 3) <= 22);
    }
    grids();
    choices();
    for (unsigned mask = 0; mask < 1u << PREVIEW_FRAME; ++mask) {
        uint64_t updates = preview_updates(mask);
        for (int k = 0; k < PREVIEW_FRAME; ++k) if (mask & (1u << k)) {
            assert((int)(updates & 15) == k + 1);
            updates >>= 4;
        }
        assert(!updates);
    }
    LookValues v = {};
    for (int page = LK_LOOKS; page <= LK_MORE; ++page)
        for (int i = 0; i < 4; ++i) {
            struct look_editor e = {.cursor = (i & 1) | ((i >> 1) << 8)};
            look_plan(&e, v, v, (struct look_action){.page = page, .slot = i & 1});
            assert(!!(e.flags & LK_CAN_UNDO) == (i & 1));
            assert(!!(e.flags & LK_CAN_REDO) == (i >> 1));
            assert(!!(e.flags & LK_CONTROLS) == (page >= LK_MATERIALS && page <= LK_ICONS));
            if (page == LK_WIDGETS) assert(e.target == LK_LEFT + (i & 1));
        }
    puts("Settings choices, editor grids, action flags and all transition masks passed");
}
