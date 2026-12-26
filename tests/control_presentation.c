// SPDX-License-Identifier: GPL-3.0-only
#include "control_edit.h"
#include "control_layout.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

// Independent expectations from the Java refresh callbacks. Exercise every
// radio and status transition, including updates without a carrier change.
static void status(void) {
    for (int old = 0; old < 256; ++old) {
        struct control_panel p = {.initial = 1, .reception = old % 7 - 1};
        p.sample.active = old;
        control_present(&p, 0);
        assert(!p.initial && p.radio_count == 6 && p.name == ((old & 1) ? 8 : 0));
        for (int flags = 0; flags < 256; ++flags) {
            int dirty = flags ^ p.sample.active;
            p.sample.active = flags;
            control_present(&p, dirty);
            assert(p.name == ((dirty & 1) ? (flags & 1) ? 8 : 0 : -1));
            assert(p.wifi == ((dirty & 2) ? (flags & 2) ? 0 : 8 : -1));
            assert(p.lock == ((dirty & 64) ? (flags & 64) ? 0 : 8 : -1));
            assert(p.mute == ((dirty & 128) ? (flags & 128) ? 0 : 8 : -1));
            for (int i = 0; i < 4; ++i)
                assert(p.bars[i] == (!(flags & 1) && i < p.reception ? 0xffffffff : 0x55ffffff));
            int j = 0;
            for (int i = 0; i < 6; ++i) {
                if (!(dirty & (1 << i))) continue;
                assert(p.radios[j].id == i);
                assert(p.radios[j].state == ((flags & (1 << i)) ? 1 : i == 4 ? 2 : 0));
                ++j;
            }
            assert(p.radio_count == j);
            p.sample.active = old;
            control_present(&p, dirty);
        }
    }
}

static void playback(void) {
    struct control_panel p = {.initial = 1};
    int dirty = control_refresh(&p.sample, 4, INT_MIN, 30000, 2, 5, true, -1, 0);
    control_present(&p, dirty);
    assert(!p.battery_ink && p.battery_level == 0 && p.timeout == 30 && !p.minutes);
    assert(p.clock == 4 && p.play == 1 && p.elapsed && p.remaining && p.progress == 0);
    // Focus update and another tick while offscreen must retain pending fields.
    dirty = control_refresh(&p.sample, -1, 0, 0, 0, 0, true, 2000, 10000);
    control_present(&p, dirty);
    assert(p.clock == 0 && p.play == -1 && p.elapsed && p.remaining && p.progress == 2000);
    assert(p.timeout == -1 && p.battery_level == -1 && !p.radio_count);
    dirty = control_refresh(&p.sample, 4, 15, 60000, 2, 5, true, 2001, 10000);
    control_present(&p, dirty);
    assert(p.clock == 0 && p.elapsed && p.remaining && p.progress == 2001);
    assert(p.battery_ink == 0xffff514b && p.battery_level == 15 && p.minutes && p.timeout == 1);
    p.pending = 0;
    dirty = control_refresh(&p.sample, 4, 16, 60000, 2, 5, false, 2001, 10000);
    control_present(&p, dirty);
    assert(p.battery_ink == 0xffffffff && p.battery_level == 16 && p.timeout == -1);
    assert(!p.pending && p.play == 0 && p.progress == -1 && p.clock == -1 && !p.elapsed && !p.remaining);
}

static void bindings(void) {
    struct control_bindings b;
    assert(!control_bindings(&b, -1) && !control_bindings(&b, 13));
    for (int n = 0; n <= 12; ++n) {
        for (int mask = 0; mask < 4096; ++mask) {
            int dirty = mask & 1;
            assert(control_bindings(&b, n | (mask << 4) | (dirty << 16)));
            assert(b.count == n && b.dirty == dirty);
            int j = 0;
            for (int i = 0; i < 12; ++i) {
                assert(b.earlier[i] == (i > 0 && i < n ? i-1 : -1));
                assert(b.later[i] == (i+1 < n ? i+1 : -1));
                if (!(mask & (1 << i))) continue;
                assert(b.update[j].index == i);
                assert(b.update[j].kind == (i < n ? CONTROL_TILE : i == n ? CONTROL_ADD : CONTROL_EMPTY));
                ++j;
            }
            assert(b.updates == j);
        }
    }
}

static void previews(void) {
    struct control_preview p;
    int32_t words[4+8*PREVIEW_CAPACITY];
    for (int width = 80; width <= 1440; width += 17) {
        struct control_edit_grid g = control_edit_grid(width, 2*width, width, false, 60, 44, 16);
        for (int page = 0; page < 3; ++page) {
            control_preview(&p, &g, page, width, 2*width, 2.625f);
            assert(control_preview_words(words, &p, page) == 4+8*p.count);
            assert(!memcmp(words, &p, 4*sizeof *words));
            int speakers = 0;
            for (int j = 0; j < p.count; ++j) {
                struct control_preview_item *a = &p.items[j];
                int32_t *w = words+4+8*j;
                assert(w[0] == a->op && (uint32_t)w[1] == a->value);
                if (a->op == PREVIEW_ICON) {
                    assert(w[2] == (int)a->x && w[3] == (int)a->y);
                    assert(w[4] == (int)a->right && w[5] == (int)a->bottom);
                    assert((uint32_t)w[6] == (a->value == 12 ? 0xffffd60a :
                           a->value == 13 && page == 0 ? 0xff64d2ff : 0xffffffff));
                    if (a->value == 13) speakers++;
                } else if (a->op == PREVIEW_TITLE || a->op == PREVIEW_TEXT) {
                    assert(!memcmp(w, a, 7*sizeof *w));
                    assert((uint32_t)w[7] == (a->op == PREVIEW_TITLE ? 0xffffffff : 0xcfffffff));
                } else assert(!memcmp(w, a, sizeof *a));
            }
            if (p.count) assert(speakers == (page == 0 ? 1 : page == 1 ? 2 : 0));
        }
    }
}

static void presets(void) {
    struct control_presets p;
    control_presets(&p);
    for (int i = 0; i <= 100; ++i) assert(p.brightness[i] == i*255/100);
    assert((uint32_t)p.ink[0] == 0xffffd60a && (uint32_t)p.ink[1] == 0xff64d2ff);
    for (int n = 0; n < 3; ++n) {
        for (int i = 0; i < 3; ++i) {
            assert(p.rail[n][i].selected == (n == i));
            assert(p.rail[n][i].alpha == (i == n ? 1 : .5f));
            assert(p.rail[n][i].scale == (i == n ? 1.5f : 1));
            assert(p.rail[n][i].accessibility == (i == n ? 0 : 4));
        }
    }
}

int main(void) {
    presets();
    status();
    playback();
    bindings();
    previews();
    puts("control presentation tests passed");
}
