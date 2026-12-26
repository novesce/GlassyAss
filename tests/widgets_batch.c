// SPDX-License-Identifier: GPL-3.0-only
#include "widgets.h"
#include "feed.h"
#include "folder.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

// Independent interpretation of the old 27-float drawGlyph records.
static void glyphs(void) {
    float src[MG_WORDS] = {}, plan[WIDGET_GLYPH_WORDS];
    for (int i = 0; i < MG_COUNT; ++i) {
        float *p = src + i * MG_STRIDE;
        p[0] = i & 1 ? 45 : 0;
        p[1] = i & 2 ? 1.45f : 0;
        p[2] = i % 4 + 1;
        for (int j = 0; j < p[2]; ++j) {
            float *op = p + 3 + 6*j;
            op[0] = (i + j) % 4 + 1;
            for (int k = 1; k <= 5; ++k) op[k] = (j * 5 - i - k) * .25f;
        }
    }
    int n = widget_glyph_plan(src, plan), at = MG_COUNT;
    for (int i = 0; i < MG_COUNT; ++i) {
        const float *p = src + i * MG_STRIDE;
        assert(plan[i] == at);
        if (p[0]) {
            assert(plan[at++] == 5);
            assert(plan[at++] == p[0]);
        }
        assert(plan[at++] == (p[1] ? 7 : 6));
        if (p[1]) assert(plan[at++] == p[1]);
        for (int j = 0; j < p[2]; ++j) {
            const float *op = p + 3 + 6*j;
            int words = op[0] == 1 ? 6 : op[0] == 2 ? 4 : op[0] == 3 ? 5 : 3;
            assert(!memcmp(plan + at, op, words * sizeof(float)));
            at += words;
            if (op[0] == 1) assert(plan[at++] == op[5]);
        }
        assert(plan[at++] == 0);
    }
    assert(at == n && n < MG_WORDS);
}

static void frames(void) {
    const unsigned bits[] = {WH_SIZE, WH_PUBLISH, WH_EDIT_MODE, WH_POSE, WH_POSITION,
                             WH_PIVOT, WH_ROTATION, WH_TILT, WH_SCALE, WH_ALPHA};
    const int word[] = {0,2,3,4,7,9,11,12,13,14};
    for (unsigned k = 0; k < 1024; ++k) {
        unsigned dirty = 0, expected = 0x8000;
        for (int j = 0; j < 10; ++j) if (k & (1u << j)) {
            dirty |= bits[j];
            expected |= 1u << word[j];
        }
        assert(widget_updates(dirty, 1) == expected);
        assert(widget_updates(dirty << 8, 2) == expected << 16);
        assert(widget_updates(dirty | dirty << 8, 3) == (expected | expected << 16));
        assert(!widget_updates(dirty, 0));
    }
    struct widget_host host = {};
    const struct widget_slot_sample slots[] = {{1, 24, 1, -0.f, 3}, {13, 27, 0, 6, -5}};
    float p[30];
    for (int i = 0; i < 30; ++i) p[i] = i + .25f;
    p[26] = -0.f;
    assert(widget_frames(&host, p, 30, slots, 3, 0) == 0xffff);
    for (int i = 0; i < 2; ++i) {
        const float *r = p + slots[i].at, *pose = p + slots[i].pose;
        float reference[] = {r[0],r[1],r[2],r[3],pose[0],pose[1],pose[2],slots[i].x,slots[i].y,
                             r[4],r[5],r[6],r[7],r[8],r[9]};
        assert(!memcmp(reference, &host.last[i].values, sizeof reference));
    }
    assert(!widget_frames(&host, p, 30, slots, 3, 3));
}

static void transitions(void) {
    for (int mode = 0; mode <= 2; ++mode)
    for (int cols = 0; cols <= 4; cols += 2)
    for (int clock = 0; clock <= 1; ++clock)
    for (int reduced = 0; reduced <= 1; ++reduced)
    for (int event = FEED_SHOW; event <= FEED_CLEAR_CLOCK; ++event) {
        struct feed f = {cols, clock, mode};
        unsigned e = feed_step(&f, event, reduced);
        struct feed_plan p = feed_plan(f, event, e, (struct feed_metrics){});
        unsigned ops = feed_commands(e, &p);
        if (!e) { assert(!ops); continue; }
        int expected[6], n = 0;
        if (e & FEED_HIDE) expected[n++] = 1;
        if (event == FEED_RESET) expected[n++] = 2;
        if (e & FEED_TOP) expected[n++] = event == FEED_RESET ? 3 : 4;
        if (e & FEED_SAVE) expected[n++] = 5;
        if (e & FEED_OPEN) expected[n++] = 6;
        if (e & FEED_FADE_OUT) expected[n++] = 7;
        else if (e & FEED_RENDER) expected[n++] = 8;
        for (int i = 0; i < n; ++i, ops >>= 4) assert((int)(ops & 15) == expected[i]);
        assert(!ops);
        assert(!!(p.flags & FR_FADE) == !!(e & FEED_FADE_IN));
        assert(!!(p.flags & FR_WRAP) == !!(e & FEED_WRAP));
        assert(!!(p.flags & FR_EMPTY) == !!(e & FEED_EMPTY));
    }
}

int main(void) {
    glyphs();
    frames();
    transitions();
    puts("Widget glyphs, hosted setter order, raw operands and feed actions passed.");
}
