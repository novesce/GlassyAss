// SPDX-License-Identifier: GPL-3.0-only
#include "lock_plan.h"
#include "toggle.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void layouts(void) {
    const int32_t card = 0x456789, ink = -123456, line = 0x123456;
    int32_t p[LOCK_LAYOUT_WORDS];
    for (int dpi = 80; dpi <= 960; ++dpi) {
        float d = dpi / 160.f;
        for (int dark = 0; dark <= 1; ++dark) {
            lock_layout(p, d, dark, card, ink, line);
            for (int dp = 0; dp <= 118; ++dp)
                assert(p[dp] == lroundf(dp * d));
            assert(p[LOCK_SEGMENTS] == lroundf(204 * d));
            assert(p[LOCK_PILL] == lroundf(290 * d));
            assert(p[LOCK_STROKE] == fmaxf(1, roundf(.5f * d)));
            assert((uint32_t)p[LOCK_GLASS] == (dark ? 0x14ffffff : 0x99ffffff));
            assert(p[LOCK_EDGE] == (dark ? 0x33ffffff : 0x4dffffff));
            assert((uint32_t)p[LOCK_CONFIRM_FILL] == (dark ? 0xf2282828 : 0xf2ffffff));
            assert(p[LOCK_CONFIRM_EDGE] == (dark ? 0x33ffffff : 0x70ffffff));
            assert((uint32_t)p[LOCK_PILL_TINT] == (dark ? 0x99212121 : 0x99ffffff));
            for (int s = 0; s <= 1; ++s) {
                assert((uint32_t)p[LOCK_BUTTON+s] == (s ? 0xff007aff : dark ? 0x1affffff : 0x12000000));
                assert(p[LOCK_LABEL_END+s] == (s ? 0 : lroundf(68 * d)));
                assert((uint32_t)p[LOCK_ROW_FILL+s] == (s ? (dark ? 0xff373737 : 0xffededed) : (uint32_t)card));
                assert(p[LOCK_DIM+s] == (s ? 0x66000000 : 0x54000000));
                assert(p[LOCK_PROMPT_GAP+s] == (s ? 32 : 16));
                assert(p[LOCK_PROMPT_RADIUS+s] == (s ? 36 : 24));
                assert(p[LOCK_TAB_INK+s] == (s ? (int32_t)0xff007aff : ink));
                assert(p[LOCK_TAB_FILL+s] == (s ? line : 0));
            }
            for (int flags = 0; flags < 32; ++flags) {
                const int32_t *row = p + LOCK_ROWS + flags * LOCK_ROW_WORDS;
                assert(row[0] == (flags & LOCK_HEADER ? 0 : 8));
                assert(row[1] == !!(flags & LOCK_RECOMMENDED));
                assert(row[2] == (flags & LOCK_HEADER_GAP ? p[24] : 0));
                assert(row[3] == (flags & (LOCK_FIRST | LOCK_LAST)));
                assert(row[4] == (flags & LOCK_LAST ? 8 : 0));
                assert(p[LOCK_CORNERS + 2*row[3]] == (flags & LOCK_FIRST ? p[24] : 0));
                assert(p[LOCK_CORNERS + 2*row[3]+1] == (flags & LOCK_LAST ? p[24] : 0));
            }
        }
    }
}

// Walk the old fixed-width and new compact streams in lockstep. Require
// exactly the original paint calls, primitive types, arguments and order.
static void glyphs(void) {
    enum { LINE, CIRCLE, RECT, ARC, DOT, FILL, WHITE_RECT, WHITE_FILL, ROTATE };
    const int primitive[] = {LOCK_LINE, LOCK_CIRCLE, LOCK_RECT, LOCK_ARC, LOCK_CIRCLE,
                             LOCK_RECT, LOCK_RECT, LOCK_RECT, LOCK_ROTATE};
    const int args[] = {4, 3, 5, 5, 3, 5, 5, 5, 1};
    float art[LOCK_MARK_WORDS], draw[LOCK_DRAW_WORDS];
    int old = lock_marks(art), n = lock_draw_plan(draw);
    assert(n < old && n == draw[LOCK_MARKS]);
    int at = LOCK_MARKS + 1;
    for (int id = 0; id < LOCK_MARKS; ++id) {
        assert(at == draw[id]);
        for (int i = art[id]; i < art[id+1]; i += LOCK_COMMAND) {
            int op = art[i];
            if (op == DOT && (i == art[id] || id == 7)) {
                assert(draw[at] == LOCK_TINT_FILL);
                ++at;
            }
            if (op == FILL || op == WHITE_RECT || op == WHITE_FILL) {
                assert(draw[at] == (op == WHITE_RECT ? LOCK_WHITE_STROKE :
                                    op == FILL ? LOCK_TINT_FILL : LOCK_WHITE_FILL));
                ++at;
            }
            assert(draw[at] == primitive[op]);
            ++at;
            assert(!memcmp(draw + at, art + i + 1, args[op] * sizeof(float)));
            at += args[op];
        }
    }
    assert(at == n);
}

static void resting(void) {
    double frames[2][LOCK_FRAME];
    int32_t style[LOCK_REST_WORDS];
    lock_rest(frames, style);
    for (int on = 0; on <= 1; ++on) {
        struct toggle_frame f = toggle_sample(0, 0, on, 1);
        double original[6] = {f.position, f.velocity};
        lock_thumb(f.knob, original + 2);
        assert(!memcmp(original, frames[on], sizeof original));
        assert(style[3*on] == f.index);
        assert((uint32_t)style[3*on+1] == (on ? 0xff007aff : 0x808b8b8b));
        assert(style[3*on+2] == (on ? 10 : 9));
    }
}

static void mark_boxes(void) {
    const int widths[] = {20, 22, 24, 32, 52, 72};
    const int heights[] = {20, 22, 24, 40, 52, 72};
    int32_t plan[LOCK_LAYOUT_SIZE + 1] = {[LOCK_LAYOUT_SIZE] = -1};
    float corners[4][8];
    for (int dpi = 80; dpi <= 960; ++dpi) {
        float density = dpi / 160.f;
        lock_panel(plan, corners, density, dpi & 1, 11, 22, 33);
        lock_summary(plan, 3, true, 33);
        assert(plan[LOCK_LAYOUT_SIZE] == -1);
        float radius = roundf(54 * density) * .5f;
        assert(!memcmp(plan + LOCK_PILL_RADIUS, &radius, sizeof radius));
        for (int i = 0; i < LOCK_SCALE_COUNT; ++i) {
            const int32_t *box = plan + LOCK_MARK_BOX + i * LOCK_BOX_WORDS;
            int w = lroundf(widths[i] * density), h = lroundf(heights[i] * density);
            assert(box[LOCK_BOX_WIDTH] == w && box[LOCK_BOX_HEIGHT] == h);
            float cx = w * .5f, cy = h * .5f;
            assert(!memcmp(box + LOCK_BOX_CX, &cx, sizeof cx));
            assert(!memcmp(box + LOCK_BOX_CY, &cy, sizeof cy));
            float unit = w / density / 24;
            float scale = density * (i >= 4 ? unit : fminf(1, unit));
            assert(!memcmp(plan + LOCK_SCALE + i, &scale, sizeof scale));
        }
    }
}

// A view can reuse one immutable tint paint if the stream never changes
// its tint style. White fill and stroke have separate shared paints.
static void mark_paints(void) {
    int8_t code[LOCK_DRAW_WORDS];
    float palette[LOCK_PALETTE];
    int n = lock_glyphs(code, palette);
    const int args[] = {4, 3, 6, 6, 1};
    for (int id = 0; id < LOCK_MARKS; ++id) {
        int i = (uint8_t)code[id];
        int tint = code[i] == LOCK_TINT_FILL ? LOCK_TINT_FILL : -1;
        int original = -1, cached = tint;
        while (i < n && code[i] != LOCK_END) {
            int op = code[i++];
            if (op == LOCK_TINT_FILL || op == LOCK_WHITE_STROKE || op == LOCK_WHITE_FILL) {
                original = op;
                cached = op == LOCK_TINT_FILL ? tint : op;
            } else {
                assert(op >= LOCK_LINE && op <= LOCK_ROTATE);
                assert(original == cached);
                i += args[op];
            }
        }
        assert(i < n && code[i] == LOCK_END);
    }
}

int main(void) {
    mark_boxes();
    mark_paints();
    layouts();
    glyphs();
    resting();
    puts("Lock panel layouts, glyph replay and resting indicators passed");
}
