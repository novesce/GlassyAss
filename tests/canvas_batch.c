// SPDX-License-Identifier: GPL-3.0-only
#include "surface_plan.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    enum { LAST = MAX_COMMANDS - 1 };
    struct dial_buffer f = {.scene = {
        {ICON, 1, 24.125f, 44.25f, 97.25f, 81.5f, .58f, 0},
        {DOCK, -1, 12, 442.75f, 520, 105.125f, 1, 0},
        {CLOCK, OPEN_CLOCK, 0, 42.5f, 180, 169.75f, 1, 0},
        {GRID_RUN, 1, 0, 0, 600, 990, -110.75f, 1},
        {ICON, 2, -11.25f, 8.5f, 81.25f, 81.25f, 1, 0},
        [LAST] = {0, 1, 1.035f, .3521f}
    }};
    const struct dial_view base = {.width=600, .height=990, .density=2.625f, .glass_width=300,
        .glass_height=495, .retained=true, .focus=2, .folder_unit=1.25f};
    struct surface_view view = {600, 990, 0, 2.625f, true};
    struct surface_backdrop replay = {600, 990, 180, 297, 0, 0, true, 3, 0};
    float minute[DIAL_MINUTE], *m = f.draw[LAST].words;
    dial_minute(5, 33, minute);
    for (int split = 0; split <= 495; ++split) {
        struct dial_view v = base;
        v.launcher = split & 1;
        v.controls = EDIT_BADGES | FOLDER_LENS | (split & 2 ? LIVE_SECONDS : 0)
            | (split & 4 ? DIGITAL_DIAL : 0);
        v.elapsed = split - 1;
        assert(dial_frame(&v, f.scene, 5, f.draw));
        struct dial_row pane = f.draw[1], clock = f.draw[2], retained = f.draw[4];
        m[CANVAS_HEIGHT] = 495;
        m[CANVAS_SPLIT] = split;
        assert(surface_batch(&f, 5, view, minute) == 5);
        assert(!memcmp(&retained, &f.draw[4], sizeof retained));
        assert(retained.words[23] == 2 && retained.words[24] == 100 && retained.words[27] == 181.25f);
        float alpha = split ? fmaxf(0, fminf(1, (split - 51) / 150.f)) : 1;
        assert(f.draw[0].words[31] == ((int)(alpha * 243) | ((int)(alpha * 255) << 8)));
        float r = 97.25f * .2f, *icon = f.draw[0].words;
        assert(icon[19] == r && icon[20] == 97.25f * .03f);
        assert(icon[29] == 24.125f - r * .45f && icon[30] == 24.125f + r * .45f);
        float path[] = {24.125f, 44.25f, 121.375f, 125.75f, .24f * 97.25f, .24f * 81.5f,
                        1.035f, 72.75f, 85.f};
        assert(!memcmp(m + 19, path, sizeof path));
        uint32_t shade;
        memcpy(&shade, m + 28, sizeof shade);
        assert(shade == (uint32_t)(.3521f * 255) << 24);
        float *q = f.draw[2].words + 9;
        float hands[] = {clock.cy, clock.widget.hour_y, clock.cy, clock.widget.minute_y,
                         clock.widget.tail_y, clock.widget.tip_y};
        assert(!memcmp(q + 13, hands, (split & 2 ? 6 : 4) * sizeof(float)));
        assert(q[21] == clock.widget.hand_width && q[22] == clock.widget.second_width);
        int top = pane.pane.crop[1], bottom = pane.pane.crop[3];
        int layers = (int)f.draw[1].op & (CANVAS_WALL | CANVAS_LOWER);
        if (!split || top >= split) {
            assert(!layers && f.draw[1].pane.crop[1] == top - split);
            assert(f.draw[1].pane.crop[3] == bottom - split);
        } else if (bottom <= split + 2) assert(layers == CANVAS_WALL);
        else {
            float y = pane.pane.target[1], h = pane.pane.target[3] - y;
            assert(layers == (CANVAS_WALL | CANVAS_LOWER));
            assert(f.draw[1].words[20] == y + h * (split - top) / (bottom - top));
        }
        assert(surface_folder(&f, 5, replay, minute));
        assert(m[27] == (!split ? 0 : split >= 493 ? CANVAS_WALL : CANVAS_WALL | CANVAS_LOWER));
        if (split && split < 493) assert(m[28] == 990.f * split / 495);
    }
    puts("Canvas effects, split textures, hands and retained rows passed.");
}
