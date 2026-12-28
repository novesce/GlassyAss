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

// Independent view traces in Java binding order. Include text IDs,
// palettes, rounded dp indexes, explicit gaps and primary/secondary style.
static void screens(void) {
    static_assert(LS_BLOCKS == 9 && LS_WORDS == 49 && LD_WORDS <= 15);
    const int setup[] = {1,0, 7,16, 9,7,16,0,16, 9,9,14,2,8, 9,5,12,1,12,
                         10,16, 11,11,1, 10,8, 11,12,0, 0};
    const int settings[] = {1,1, 7,16, 9,8,16,0,16, 9,10,14,2,8, 9,5,12,1,12,
                            10,16, 11,11,1, 10,8, 11,12,0, 0};
    const int search[] = {6, 9,15,16,0,92, 9,16,12,1,4, 12,24, 0};
    const int pick[] = {8, 9,4,20,0,32, 9,5,14,1,8, 10,32, 12,32, 13,16, 10,8, 11,13,0, 0};
    const int select[] = {1,0, 2, 10,24, 5, 12,24, 13,24, 10,8, 11,14,0, 0};
    const int home[] = {1,0, 2, 10,24, 3, 10,16};
    const int category[] = {4, 10,12};
    const int empty[] = {9,6,16,0,32};
    const int choose[] = {7,24, 9,2,16,0,16, 9,5,12,1,4, 10,16, 11,3,1};
    const int list[] = {12,24, 0};
    for (int page = 0; page < 6; ++page) for (int bits = 0; bits < 128; ++bits) {
        struct lock_screen s = {page, bits & 1 ? 8 : 0, bits & 2 ? 18 : 4,
                                bits & 4, bits & 8, bits & 16, bits & 32, bits & 64};
        int32_t p[LS_WORDS + 1] = {[LS_WORDS] = -1};
        int n = lock_screen_plan(p, s);
        assert(n > LS_BLOCKS && n <= LS_WORDS && p[LS_WORDS] == -1);
        assert(p[0] == (page == 2 || !page) && p[1] == (page == 1 || page == 3));
        assert(p[2] == (page == 3) && p[3] == (page == 2 || page == 5));
        int last = s.shown - (page == 4);
        assert(p[4] == (s.preserve && s.shown ? (last < s.first ? last : s.first) : -1));
        assert(p[5] == (s.rtl ? -1 : 1) && p[6] == (s.preserve ? -1 : s.reduced ? 0 : 300));
        float alpha = s.shown ? 1 : .4f;
        assert(p[7] == !!s.shown && !memcmp(p + 8, &alpha, sizeof alpha));
        int at = LS_BLOCKS;
        #define TRACE(a) do { assert(!memcmp(p + at, a, sizeof a)); at += gnu_countof(a); } while (0)
        switch (page) {
        case 0: TRACE(setup); break;
        case 1: TRACE(pick); break;
        case 2:
            TRACE(home);
            if (s.category) TRACE(category);
            if (!s.shown) {
                if (s.locked && !s.category) TRACE(choose);
                else TRACE(empty);
            }
            TRACE(list);
            break;
        case 3: TRACE(select); break;
        case 4: TRACE(search); break;
        case 5: TRACE(settings); break;
        }
        #undef TRACE
        assert(at == n);
    }
}

static void interaction(void) {
    int8_t state[128] = {}, expected[128];
    int previous = 0;
    for (int i = 0; i < 10000; ++i) {
        int count = ((unsigned)i * 7919 % 181) % 129;
        lock_search_rows(state, previous, count);
        lock_rows(expected, count, 0, false);
        assert(!memcmp(state, expected, count));
        previous = count;
    }
    for (int page = 1; page <= 4; ++page) for (int bits = 0; bits < 8; ++bits) {
        bool locked = bits & 1, all = bits & 2, category = bits & 4;
        for (int row = -1; row < 64; ++row) {
            int32_t out[LD_WORDS], original[LOCK_SELECTION_WORDS];
            bool draft = row >= 0 && (page == 1 || page == 3);
            int n = draft ? (row & 32 ? 2 : 4) : 3;
            lock_decision(out, page, 3, row, locked, all, category);
            lock_selection(original, n, locked, page == 1, all);
            assert(!memcmp(out, original, sizeof original));
            assert(out[10] == (draft ? row ^ 32 : row) && out[11] == n);
            assert(out[12] == (page == 4 ? 2 : page == 1 ? 3 : all || page == 3 ? 4 : 1));
            assert(out[13] == (all && !category));
        }
    }
}

// Trace the shared renderer against the original two draw paths. Compare
// binary32 operands, including the separate strokes and the RTL thumb.
static void indicator_art(void) {
    static_assert(LI_BYTES == 48 && LI_VALUES == 40 && LI_SHADOW == 9 && LI_KNOB == 10);
    int8_t marks[LOCK_DRAW_WORDS], code[LI_BYTES + 1] = {[LI_BYTES] = -1};
    float values[LI_VALUES + 1] = {[LI_VALUES] = -99}, previous[LOCK_PALETTE];
    int bytes = lock_glyphs(marks, values);
    memcpy(previous, values, sizeof previous);
    assert(!lock_indicator_art(marks, 0, values, code));
    int n = lock_indicator_art(marks, bytes, values, code);
    assert(n > 0 && n <= LI_BYTES && code[LI_BYTES] == -1 && values[LI_VALUES] == -99);
    assert(!memcmp(values, previous, sizeof previous));
    for (int i = LI_PROGRAMS; i < n; ++i) assert(code[i] >= 0 && code[i] < LI_VALUES);
    int at = LI_PROGRAMS;
    for (int on = 0; on < 2; ++on) {
        assert(code[on] == at && code[at++] == LOCK_CIRCLE);
        assert(values[code[at++]] == 0 && values[code[at++]] == 0);
        assert(values[code[at++]] == (on ? 10 : 9));
        if (on) {
            const float tick[2][4] = {{-4,0,-1,3}, {-1,3,5,-3}};
            assert(code[at++] == LOCK_WHITE_FILL);
            for (int stroke = 0; stroke < 2; ++stroke) {
                assert(code[at++] == LOCK_LINE);
                for (int k = 0; k < 4; ++k)
                    assert(!memcmp(values + code[at++], &tick[stroke][k], sizeof(float)));
            }
        }
        assert(code[at++] == LOCK_END);
    }
    assert(code[LI_SWITCH] == at && code[at++] == LOCK_RECT);
    const float track[] = {-30,-13,30,13,13,13};
    for (int i = 0; i < 6; ++i) assert(values[code[at++]] == track[i]);
    for (int k = 0; k <= 1024; ++k) for (int rtl = 0; rtl <= 1; ++rtl) {
        float progress = k / 1024.f;
        double bounds[4];
        lock_thumb(progress, bounds);
        float left = -28 + 21 * (rtl ? 1 - progress : progress);
        int cursor = at;
        for (int knob = 0; knob <= 1; ++knob) {
            assert(code[cursor++] == (knob ? 10 : 9));
            float top = values[code[cursor++]];
            float bottom = values[code[cursor++]];
            float r = values[code[cursor++]];
            float got[] = {bounds[2*rtl], top, bounds[2*rtl+1], bottom, r, r};
            float want[] = {left, knob ? -11 : -10, left + 35, knob ? 11 : 12, 11, 11};
            assert(!memcmp(got, want, sizeof want));
        }
        assert(code[cursor++] == LOCK_END && cursor == n);
    }
}

int main(void) {
    indicator_art();
    screens();
    interaction();
    mark_boxes();
    mark_paints();
    layouts();
    glyphs();
    resting();
    puts("Lock panel layouts, glyph replay and resting indicators passed");
}
