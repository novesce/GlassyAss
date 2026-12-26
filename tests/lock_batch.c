// SPDX-License-Identifier: GPL-3.0-only
#include "lock_plan.h"
#include "lock_controls.h"
#include "control_edge.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void replay(void) {
    int8_t code[LOCK_DRAW_WORDS];
    float table[LOCK_PALETTE], draw[LOCK_DRAW_WORDS];
    int len = lock_glyphs(code, table), words = lock_draw_plan(draw);
    assert(len > 0 && len + sizeof table < words * sizeof(float));
    const int args[] = {4, 3, 6, 6, 1, 0, 0, 0};
    int at = LOCK_MARKS;
    for (int id = 0; id < LOCK_MARKS; ++id) {
        assert(at == (uint8_t)code[id]);
        for (int i = draw[id]; i < draw[id+1];) {
            int op = draw[i++];
            assert(code[at++] == op);
            for (int j = 0; j < args[op]; ++j) {
                int k = code[at++];
                assert(k >= 0 && k < LOCK_PALETTE);
                assert(!memcmp(table + k, draw + i + (j == 5 ? 4 : j), sizeof(float)));
            }
            i += args[op] == 6 ? 5 : args[op];
        }
        assert(code[at++] == LOCK_END);
    }
    assert(at == len);
    printf("Lock glyph payload %zu -> %zu bytes\n", words * sizeof(float), len + sizeof table);
}

static void panel(void) {
    double frames[2][LOCK_FRAME], rest[2][LOCK_FRAME+3];
    int32_t style[LOCK_REST_WORDS], p[LOCK_LAYOUT_WORDS], a[LOCK_SELECTION_WORDS];
    lock_rest(frames, style);
    lock_switches(rest);
    for (int s = 0; s < 2; ++s) {
        assert(!memcmp(frames[s], rest[s], sizeof frames[s]));
        for (int j = 0; j < 3; ++j) assert(rest[s][6+j] == style[3*s+j]);
    }
    for (int dpi = 80; dpi <= 960; ++dpi) {
        int8_t cols[LOCK_BIND_BYTES];
        float corners[4][8];
        lock_layout(p, dpi/160.f, dpi%2, 1, 2, 3);
        lock_bindings(p, cols, corners);
        for (int i = 0; i < 32; ++i) {
            for (int j = 0; j < 5; ++j) {
                int value = cols[j*32+i];
                assert((j == 2 ? p[value] : value) == p[LOCK_ROWS+5*i+j]);
            }
            for (int j = 0; j < 8; ++j)
                assert(corners[cols[96+i]][j] == ((i & (j < 4 ? 1 : 2)) ? p[24] : 0));
        }
    }
    for (int mask = 0; mask < 8; ++mask) {
        bool locked = mask&1, picker = mask&2, all = mask&4;
        for (int n = 0; n < 100; ++n) {
            lock_summary(p, n, locked, -123);
            assert(p[143] == !n && p[144] == (n < 2 ? n : 2));
            assert(p[145] == locked && p[146] == !locked && p[149] == !locked);
            assert(p[147] == (locked ? -123 : 0) && p[148] == (locked ? 0 : -123));
            lock_selection(a, n, locked, picker, all);
            float alpha = n ? 1 : .4f;
            assert(a[0] == (picker || !locked) && a[1] == (n < 2 ? n : 2));
            assert(a[2] == !!n && !memcmp(&alpha, a+3, sizeof alpha));
            assert(a[4] == !n && a[5] == (n == 1) && a[7] == !all && a[8] == (n == 1));
            if (n) assert(a[6] == (all || n > 3 ? (n == 1 ? -1 : -2) : n-1));
        }
    }
}

static void controls(void) {
    int32_t p[BACKGROUND_WORDS];
    for (int n = 0; n <= CONTROL_SLOTS; ++n) {
        int h = n * 200;
        assert(background_preview(p, n, h, 2) == 7+6*n);
        assert(p[5] == fminf(340, fmaxf(212, h/5)) && p[6] == p[5]*2);
        for (int i = 0; i < n; ++i) {
            int x = 13+i%4*22, y = 128+i/4*22;
            int expected[] = {x,y,x+8,y+8,x+4,y+4};
            assert(!memcmp(p+7+6*i, expected, sizeof expected));
        }
    }
    for (int i = 1; i < 4096; ++i) {
        int w = i*17%3023, h = i*71%2532, sw = 4131-i, sh = i;
        float scale = fmaxf((float)w/sw, (float)h/sh);
        float x = (w-sw*scale)*.5f, y = (h-sh*scale)*.5f;
        float crop[4], expected[] = {x,y,w-x,h-y};
        background_crop(crop,w,h,sw,sh);
        assert(!memcmp(crop,expected,sizeof crop));
    }
    for (int side = 1; side <= 4; ++side)
        for (int x = -25; x <= 25; ++x)
            for (int y = -25; y <= 25; ++y) {
                int d = cc_direction(side,x-.25f,y+.5f,16);
                assert(overlay_drag(side,x,y,.25f,-.5f,16) == (d > 0 ? -1 : d ? 0 : side));
            }
    const uint16_t text[] = {0x61,0,0xd83d,0xde00,0x61,0x61};
    int32_t matches[4], ends[] = {0,2,5,6};
    struct control_catalog c = {4,6,ends,text,matches};
    assert(control_filter(c,text,0,NULL,0) == 4);
    assert(control_filter(c,text,1,NULL,0) == 3 && matches[0]==1 && matches[1]==2 && matches[2]==3);
    assert(control_filter(c,text+2,2,NULL,0) == 1 && matches[0]==2);
    assert(control_filter(c,text+4,2,NULL,0) == 0);
}

int main(void) {
    replay();
    panel();
    controls();
    puts("Lock and control batches passed");
}
