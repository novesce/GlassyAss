// SPDX-License-Identifier: GPL-3.0-only
#include "folder.h"
#include "routes.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void zoom(void) {
    float frame[RZ_WORDS], all[ROUTE_ZOOM_FLOATS], raw[ZOOM_FLOATS];
    for (int k = 0; k < 20; ++k) {
        int w = 320 + k * 91, h = 1900 - k * 74, x = k * 16 - 22, y = h - 46;
        float density = .75f + k * .2f;
        assert(launch_zoom(raw, w, h, density, (struct rect){x, y, 73, 61}));
        assert(route_zoom(all, w, h, density, k & 1, 38, 21, x + 38, y + 21, 73, 61));
        assert(route_zoom_start(frame, w, h, density, k & 1, 38, 21, x + 38, y + 21, 73, 61));
        assert(!memcmp(frame, all, ROUTE_HEADER * sizeof(float)));
        assert(frame[RZ_ALPHA]==255);
        // Independent reference for the critical launch response.
        for (int i = 0; i <= 180; ++i) {
            float t = i * (1.f / 180), u = 1 - t;
            double r = 6.6 * (t * (.5 + t * (2 - 1.5*t)));
            float fill = (1 - (1+r)*exp(-r))/(1-7.6*exp(-6.6)), left = 1-fill;
            float fade = fminf(1, t * 3), side = fminf(w, h);
            float radius = fminf(32 * density, side * .5f), size = fmaxf(61, fminf(61 * 2.45f, side * .68f));
            float right = x + 73, bottom = y + 61;
            float expected[] = {x * left, y * left, right + (w - right) * fill,
                bottom + (h - bottom) * fill, 61 * .23f * left + radius * fill * u * u * (1 + 2*t),
                61 + (size - 61) * fill, 88 * fill, 255 * fade * fade * (3 - 2 * fade)};
            assert(!memcmp(raw + i * 8, expected, sizeof expected));
        }
        float *row = frame + ROUTE_HEADER;
        assert(row[6] == -1);
        int pos = ROUTE_HEADER;
        for (int j = 0; j <= 4000; ++j) {
            float t = j / 4000.f;
            int ms = (int)floor((double)(t * 180) + .5);
            int next = 5 + ms * 11;
            int got = route_zoom_tick(frame + RZ_CURVE, pos, t, row);
            assert(got == (pos == next ? -1 : next));
            pos = next;
            assert(!memcmp(row, raw + ms * 8, 5 * sizeof(float)));
            assert(!memcmp(row, all + next, 6 * sizeof(float)));
            assert(row[6] == (ms == 0 ? -1 : ms == 180 ? -2 : all[next + 6]));
            assert(!memcmp(row + 7, all + next + 7, 4 * sizeof(float)));
        }
    }
}

static void transitions(void) {
    for (int mask = 0; mask < 4096; ++mask) {
        struct folder_window w = {mask&1, mask&2, mask&4, mask&8, mask&16,
            mask&32, mask&64, mask&128, mask&256, mask&512};
        for (int e = 0; e <= FW_ANIMATION_END; ++e) {
            int32_t plan[FW_PLAN];
            int f = folder_window_step(mask >> 10, e, w);
            folder_transition(mask >> 10, e, w, plan);
            bool open = f & 8, animate = f & 32;
            int alpha = !animate && (f & 24) ? open : -1;
            int expected[] = {f & 3, f & 4 ? 4 : f & 1024 ? 1024 : e == 2 ? 2 : 0,
                f & 512 ? 0 : alpha, alpha, alpha < 0 ? -1 : 255 * alpha,
                !animate && (f & 256), animate && (f & 128), animate ? open : -1, !!(f & 64)};
            assert(!memcmp(plan, expected, sizeof expected));
        }
    }
}

static void commands(void) {
    struct folder_grid g = {4, 4, 16, 3, 811, 637, 5, 3};
    for (int flags = 0; flags < 32; ++flags) {
        for (int target = -1; target < 48; ++target) {
            int32_t raw[FG_WORDS], packed[FG_WORDS];
            int n = folder_gap(&g, 1, 31, 12, target, flags & 1, flags & 2, flags >> 2, raw);
            memcpy(packed, raw, n * sizeof(int));
            int words = folder_pack_gap(packed, n);
            assert(words == 3 * (n / 5));
            for (int i = 0, j = 0; i < n; i += 5, j += 3) {
                int op = packed[j];
                assert((op & 63) == raw[i] && ((op >> 6) & 1) == raw[i + 3]);
                assert((op >> 7) - 2 == raw[i + 4]);
                assert(packed[j+1] == raw[i+1] && packed[j+2] == raw[i+2]);
            }
        }
        int32_t input[FA_MEASUREMENTS];
        for (int i = 0; i < FA_MEASUREMENTS; ++i) input[i] = (i + flags) % 37;
        float motion[FA_CAPACITY], copy[FA_CAPACITY];
        struct folder_panel panel = {.width = 811, .height = 637, .unit = .91f};
        int n = folder_motion_plan(panel, input, 16, flags & 1, motion);
        memcpy(copy, motion, n * sizeof(float));
        int words = folder_pack_motion(copy, n);
        assert(words == FA_COMMANDS + (n - FA_COMMANDS) / 3);
        assert(!memcmp(motion, copy, FA_COMMANDS * sizeof(float)));
        for (int i = FA_COMMANDS, j = i; i < n; i += 3, ++j) {
            int cmd = copy[j];
            assert((cmd & 15) == motion[i]);
            assert(((cmd >> 4) & 63) == (motion[i+1] < 0 ? 0 : motion[i+1]));
            assert((cmd >> 10) == (motion[i+2] < 0 ? 0 : motion[i+2]));
        }
    }
}

static void dispatch(void) {
    int moves[] = {0, 1, 0, 3, 4, -5, -6, -9, -10};
    for (int i = 0; i <= 8; ++i) assert(route_move_action(i) == moves[i]);
    for (int m = 0; m < 1024; ++m) {
        int a = m & 127, delay = (m & 128) ? 500 : 0;
        bool drop = m & 256, reduced = m & 512;
        unsigned ops = folder_drag_ops((struct folder_effect){a, delay, 0, 0}, drop, reduced);
        bool expected[] = {a & 1, a & 2, (a & 4) && !reduced, a & 8, a & 16,
                           a && delay, a & 64, !drop || (a & 32)};
        for (int i = 0; i < 8; ++i) if (expected[i]) {
            assert((int)(ops & 15) == i + 1);
            ops >>= 4;
        }
        assert(!ops);
    }
    for (int mode = 0; mode < 8; ++mode) {
        int32_t raw[SM_WORDS] = {}, packed[SM_WORDS];
        shortcut_menu_plan((struct folder_screen){.density = 2}, mode&1, mode&2, mode&4, raw);
        memcpy(packed, raw, sizeof raw);
        assert(shortcut_pack_rows(packed) == 24 + 2 * raw[23]);
        for (int i = 0; i < raw[23]; ++i) {
            int cmd = packed[24 + i * 2];
            assert((cmd & 255) == raw[24 + i * 3] && (cmd >> 8) == raw[25 + i * 3]);
            assert(packed[25 + i * 2] == raw[26 + i * 3]);
        }
    }
    struct folder_grid g = {4, 4, 16, 5, 811, 637, 5, 3};
    for (int prev = -1; prev < 5; ++prev) for (int page = 0; page < 5; ++page) {
        int32_t raw[FP_WORDS], packed[FP_WORDS];
        int n = folder_pages(&g, page * 811, prev, -1, -1, 45, 67, 2, raw);
        memcpy(packed, raw, n * sizeof(int));
        int words = folder_pack_pages(packed, n);
        assert(words == (n == 10 ? 10 : 19 + (n - 19) / 2));
        for (int i = 19, j = i; i < n; i += 4, j += 2) {
            assert((packed[j] & 3) == raw[i] && packed[j+1] == raw[i+1]);
            assert((packed[j] >> 2) == raw[i+3]);
        }
    }
}

int main(void) {
    dispatch();
    zoom();
    transitions();
    commands();
    puts("Folder dispatch, compact motion, drag and launch records passed");
}
