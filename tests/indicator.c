// SPDX-License-Identifier: GPL-3.0-only
#include "indicator.h"
#include <assert.h>
#include <math.h>

static struct indicator_input fixture(void) {
    return (struct indicator_input){.x = 453, .y = 1895, .w = 173, .h = 68, .density = 2.8125f,
                                    .pages = 7, .slop = 22, .touch_x = 540, .touch_y = 1929};
}

static struct indicator_frame sample(struct indicator *s, struct indicator_input in, int ms) {
    in.now_ns = ms * INT64_C(1000000);
    return indicator_update(s, in);
}

static void fades(void) {
    struct indicator s = {};
    struct indicator_input in = fixture();
    struct indicator_frame f = sample(&s, in, 0);
    assert(!f.count && !f.animating && f.search_alpha == 1 && !f.wait_ms);
    in.paging = true;
    assert(sample(&s, in, 1).animating);
    f = sample(&s, in, 101);
    assert(fabsf(f.dots_alpha - .5f) < .0001f && f.count == 5);
    in.paging = false;
    f = sample(&s, in, 201);
    assert(f.search_alpha == 0 && !f.animating && f.wait_ms == 1999);
    assert(sample(&s, in, 2199).wait_ms == 1);
    f = sample(&s, in, 2300);
    assert(f.animating && fabsf(f.search_alpha - .5f) < .0001f);
    in.paging = true;
    assert(sample(&s, in, 2300).dots_alpha == f.dots_alpha);
    in.paging = false;
    assert(sample(&s, in, 2650).wait_ms == 1999);
    in.editing = true;
    assert(!sample(&s, in, 3000).wait_ms);
    assert(sample(&s, in, 6000).dots_alpha == 1);
    in.editing = false;
    assert(sample(&s, in, 6001).animating);
    assert(sample(&s, in, 6201).search_alpha == 1);
}

static void geometry(void) {
    struct indicator s = {};
    struct indicator_input in = fixture();
    in.editing = in.reduced = true;
    struct indicator_frame f = sample(&s, in, 0);
    assert(f.dots_width == 153 && f.dots_left == 463 && f.count == 5);
    assert(f.dots[0].diameter == 17 && f.dots[4].diameter == 11 && f.dots[0].alpha == 1);
    in.page = 2.5f;
    f = sample(&s, in, 2);
    assert(f.count == 4 && f.dots[0].page == 1 && f.dots[0].cx == 488.5f);
    assert(f.dots[1].alpha == f.dots[2].alpha && f.dots[1].cy == 1929);
    in.page = 2.875f;
    f = sample(&s, in, 3);
    assert(f.count == 5 && f.dots[4].page == 5 && f.dots[4].diameter == 11);
    in.page = 6;
    f = sample(&s, in, 3);
    assert(f.dots[4].page == 6 && f.dots[4].diameter == 17 && f.dots[0].diameter == 11);
    in.pages = 1;
    in.page = 0;
    f = sample(&s, in, 4);
    assert(f.count == 1 && f.dots_width == 17 && f.dots[0].cx == 539);
}

static void touch(void) {
    struct indicator s = {};
    struct indicator_input in = fixture();
    in.event = INDICATOR_DOWN;
    assert(sample(&s, in, 1).consumed);
    in.event = INDICATOR_UP;
    assert(sample(&s, in, 2).search);
    in.event = INDICATOR_DOWN;
    sample(&s, in, 3);
    in.event = INDICATOR_MOVE;
    in.touch_y -= 100;
    assert(sample(&s, in, 4).consumed);
    in.touch_y += 100;
    in.event = INDICATOR_UP;
    assert(!sample(&s, in, 5).search);
    in.editing = in.reduced = true;
    in.event = INDICATOR_DOWN;
    in.touch_x = 458;
    assert(!sample(&s, in, 6).consumed);
    in.touch_x = 540;
    struct indicator_frame f = sample(&s, in, 10);
    assert(f.holding_dots && f.target == 1 && f.wait_ms == 300);
    in.event = INDICATOR_MOVE;
    in.touch_x = 670;
    in.page = 1;
    assert(sample(&s, in, 110).wait_ms == 200);
    in.event = INDICATOR_FRAME;
    f = sample(&s, in, 310);
    assert(f.target == 2 && f.wait_ms == 100);
    assert(sample(&s, in, 410).target == -1);
    in.page = 2;
    in.event = INDICATOR_MOVE;
    in.touch_x = 500;
    assert(sample(&s, in, 510).target == 1);
    in.event = INDICATOR_CANCEL;
    f = sample(&s, in, 511);
    assert(f.consumed && !f.search && !f.wait_ms && !f.holding_dots);
}

static void sections(void) {
    int8_t plan[130];
    for (int n = 0; n < 130; ++n)
        for (int split = 0; split <= n && split <= 4; ++split)
            for (int pick = 0; pick <= 1; ++pick) {
                plan[n] = -1;
                lock_rows(plan, n, split, pick);
                assert(plan[n] == -1);
                for (int i = 0; i < n; ++i) {
                    bool first = i == 0 || i == split;
                    bool last = i == n - 1 || i == split - 1;
                    assert((plan[i] & 3) == first + 2 * last);
                    assert(!!(plan[i] & 4) == (first && pick));
                    assert(!!(plan[i] & 8) == (i < split));
                    assert(!!(plan[i] & 16) == (i > 0));
                }
            }
}

static void overlays(void) {
    int32_t v[LOCK_OVERLAY_WORDS] = {1080, 1920, 760, 900, 400};
    lock_overlay(v, 2.8125f, false, 600, 360);
    assert(v[5] == 900 && v[6] == 1875 && v[7] == 563 && v[8] == 788);
    assert(v[9] == 1 && v[10] == 2);
    assert(v[11] == 300 && v[12] == 546 && v[13] == 600 && !v[14]);
    lock_overlay(v, 2.8125f, true, 600, 360);
    assert(v[11] == 457 && !v[13]);
    v[4] = 1391; // Exact fit below. One more pixel flips the pivot.
    lock_overlay(v, 2.8125f, false, 600, 360);
    assert(v[12] == 1537 && !v[14]);
    ++v[4];
    lock_overlay(v, 2.8125f, false, 600, 360);
    assert(v[12] == 1009 && v[14] == 360);
    v[0] = v[1] = 0;
    lock_overlay(v, 3, false, 1, 1);
    assert(v[5] == 1 && v[6] == 1 && v[7] == 1 && v[8] == 1);
    assert(v[9] == 2 && v[10] == 3 && v[11] == 24 && v[12] == 24);
}

static void lock_art(void) {
    float art[LOCK_MARK_WORDS];
    int end = lock_marks(art);
    assert(end == 317 && art[10] == end && art[0] == 11);
    const char *ops[] = {"10", "00", "444", "100", "20300", "2030", "2222",
                         "56745", "00000", "110808080808080808"};
    for (int i = 0; i < LOCK_MARKS; ++i) {
        int at = (int)art[i];
        for (const char *p = ops[i]; *p; ++p, at += LOCK_COMMAND)
            assert(art[at] == *p - '0');
        assert(at == art[i+1]);
    }
    int lock = (int)art[7];
    assert(art[lock+1] == -12 && art[lock+7] == -3.5f && art[lock+25] == -.7f);
    assert(art[end-5] == 45);
    for (int i = 0; i <= 65536; ++i) {
        float progress = i / 65536.f;
        double bounds[4];
        lock_thumb(progress, bounds);
        for (int rtl = 0; rtl < 2; ++rtl) {
            float left = -28 + 21 * (rtl ? 1 - progress : progress);
            assert(bounds[2*rtl] == left && bounds[2*rtl+1] == left + 35);
        }
    }
}

int main(void) {
    sections();
    overlays();
    lock_art();
    fades();
    geometry();
    touch();
    return 0;
}
