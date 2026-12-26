// SPDX-License-Identifier: GPL-3.0-only
#include "surface_plan.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int32_t ink(const float *p) {
    int32_t i;
    memcpy(&i, p, sizeof i);
    return i;
}

int main(void) {
    enum { N = 11, LAST = MAX_COMMANDS - 1 };
    struct dial_buffer f = {.scene = {
        {GRID_RUN, 1, 0, 0, 1080, 2200, -127.75f, 2},
        {ICON, 0, -29.25f, 51.5f, 92.5f, 92.5f, 1, 0},
        {ICON, 1, 351, 219, 100, 100, .625f, 0},
        {ICON, 2, 1400, 99, 101, 101, 1, 0},
        {PAGE_START, 0, 201.75f, 301, .9f, -12, .5f, 3},
        {CLOCK, OPEN_CLOCK, 30.25f, 150, 250.5f, 199.75f, 1, 0},
        {MONTH, OPEN_MONTH, 303.25f, 140, 175, 212.75f, 1, 0},
        {.kind = PAGE_END},
        {DOCK, -1, -2.5f, 1800.5f, 999, 150, 1, 0},
        {SEARCH, -4, 370, 2010, 200, 65, .5f, 0},
        {DROP, 2, 41, 59, 66, 66, 1, 1},
        [LAST] = {231, -1, 0, 0, -.0591f, .09375f, 1, 48}
    }};
    struct command before[MAX_COMMANDS];
    memcpy(before, f.scene, sizeof before);
    struct dial_view v = {.density = 2.625f, .width = 1080, .height = 2200, .elapsed = -1,
        .retained = true, .glass_width = 540, .glass_height = 1100, .folder_unit = 1.4f};
    struct surface_view view = {1080, 2200, 0, 2.625f, false};
    float minute[DIAL_MINUTE];
    dial_minute(11, 57, minute);
    float *m = f.draw[LAST].words;
    for (int n = 0; n < 960; ++n) {
        int mode = n % 5;
        v.controls = (mode << MODE_SHIFT) | FOLDER_LENS | (n & 1 ? LIVE_SECONDS : 0)
            | (n & 2 ? HAS_LEFT : 0) | (n & 4 ? HAS_RIGHT : 0)
            | (n & 8 ? DIGITAL_DIAL : n & 16 ? BITMAP_DIAL : n & 32 ? BARE_DIAL : 0);
        assert(dial_frame(&v, f.scene, N, f.draw));
        struct dial_row clock = f.draw[5];
        float *tick = minute + 5 * (n % 60);
        int result = n & 64 ? -N : N;
        struct dial_buffer integrated;
        memcpy(&integrated, &f, sizeof f);
        assert(surface_batch(&f, result, view, tick) == N);
        assert(surface_present(&integrated, result, view, n % 60, 11 * 60 + 57) == result);
        assert(!memcmp(&integrated, &f, sizeof f));
        assert(m[1] == (result < 0 ? 0 : 48) && m[2] == (result < 0 ? 231 : 0));
        assert(m[3] && m[4] == -1 && !m[5]);
        float sky[] = {-.0591f * 1080, -(.09375f * 2200 * .5f),
                       (1 - .0591f + .09375f) * 1080, 2200 + .09375f * 2200 * .5f};
        assert(!memcmp(m + 6, sky, sizeof sky));
        float angles[] = {tick[0], tick[1], tick[4], 0, tick[2], tick[3], tick[4]};
        assert(!memcmp(m + 10, angles, sizeof angles));
        int row = m[0];
        const int visible[] = {0, 4, 5, 6, 7, 8, 9, 10};
        for (unsigned k = 0; k < sizeof visible / sizeof *visible; ++k) {
            assert(row == visible[k] * 32);
            row = f.draw[row / 32].words[1];
        }
        assert(row == -1 && f.draw[0].words[11] == 32 && f.draw[0].words[12] == 96);
        assert(f.draw[1].words[24] == 99 && f.draw[1].words[25] == 52 && f.draw[1].words[26] == 93);
        assert(f.draw[2].app.opacity == (159 | 159 << 8 | 30 << 16));
        assert(f.draw[4].words[13] == 12 && f.draw[4].words[14] == -8 * v.density);
        assert(f.draw[4].words[15] == -201.75f && f.draw[4].words[16] == -301);
        assert(ink(f.draw[10].words + 15) == (int32_t)0xff8af5dc);
        float *dock = f.draw[8].words;
        if (mode == 3) assert(dock[3] == 1 && dock[4] == -2 && dock[5] == 1801 && dock[6] == 997);
        else assert(dock[4] == 996.5f && dock[5] == 1950.5f);
        if (n & 2) assert(!memcmp(f.draw[5].words + 2, clock.words + 2, 30 * sizeof(float)));
        struct surface_backdrop b = {1080, 2200, 200, 400, m[17], m[18], true, 3, 0};
        assert(surface_folder(&f, N, b, tick) == REPLAY_HEADER + 4 * REPLAY_STRIDE);
        assert(m[19] == 32 && f.draw[1].words[29] == -29.25f - 99);
        assert(f.draw[2].words[1] == 160 && f.draw[5].words[1] == 192 && f.draw[6].words[1] == -1);
        float *q = f.draw[5].words + 9;
        assert(q[4] == 280.75f && q[5] == 349.75f && q[6] == clock.widget.corner);
        if (n & 8) assert(q[10] == -1 && q[20] == 199.75f * .28f);
        else if (n & 16) {
            assert(q[10] == ((n & 3) == 1 ? 4 : 3));
            for (int i = 1; i < q[10]; ++i) {
                float d = i == 1 ? 0 : i == 2 ? 8 : 13;
                float x = 30.25f + (250.5f - 199.75f) * .5f;
                float rect[] = {x + d, 150 + d, x + 199.75f - d, 150 + 199.75f - d};
                assert(!memcmp(rect, q + 11 + 4 * (i - 1), sizeof rect));
            }
        } else assert(q[10] == (n & 32 ? 2 : 1) && q[12] == clock.widget.radius);
        assert(!memcmp(before, f.scene, sizeof before));
    }
    assert(!surface_batch(&f, 0, view, minute) && m[0] == -1 && m[1] == -1 && m[4] == -1);
    assert(surface_batch(&f, INT32_MIN, view, minute) == -1);
    assert(surface_present(&f, 0, view, 0, 0) == 0 && m[0] == -1 && m[1] == -1);
    assert(surface_present(&f, 1, view, -1, 0) == INT32_MIN);
    assert(surface_present(&f, -1, view, 60, 0) == INT32_MIN);
    assert(surface_present(&f, 0, view, 0, 720) == INT32_MIN);
    assert(surface_present(&f, MAX_COMMANDS, view, 0, 0) == INT32_MIN);
    int32_t profile[SURFACE_PROFILE] = {[14]=27, [15]=122, [18]=201};
    for (int i = 0; i <= 14; ++i) {
        profile[32] = i; profile[36] = 14 - i;
        float layout[SURFACE_LAYOUT];
        surface_layout(1080, 2200, 2.625f, true, profile, layout);
        assert(layout[4] == 122 && layout[6] == roundf(25 * (float)sqrt(1250000. / 1080 / 2200)));
        assert(layout[17] == 324 + ((i ? i : 1) - 2) * 201);
        assert(layout[18] == 324 + ((i < 14 ? 14 - i : 1) - 2) * 201);
        assert(layout[19] == 4 * layout[9] && layout[20] == 4 * layout[10]);
    }
    puts("Surface Canvas batches, retained pages and replay passed.");
}
