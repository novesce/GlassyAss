// SPDX-License-Identifier: GPL-3.0-only
#include "preview.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
    float tiles[PREVIEW_WORDS * PREVIEW_TILES];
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
    puts("Settings grid, icon sizes, captions and page transitions passed");
}
