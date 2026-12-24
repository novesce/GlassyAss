// SPDX-License-Identifier: GPL-3.0-only
#include "control_settings.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static void colors(void) {
    struct control_switch f = control_switch_frame(60, 26, 1, false, false, 0, true, 0);
    assert(f.track == 0x1a000000 && f.left == 2 && f.right == 37 && f.top == 2 && f.bottom == 24);
    f = control_switch_frame(60, 26, 1, false, false, 0, true, .5f);
    assert(f.track == 0x8c1a632c && f.left == 12.5f && f.right == 47.5f);
    f = control_switch_frame(60, 26, 1, false, false, 0, true, 1);
    assert(f.track == 0xff34c759 && f.left == 23 && f.right == 58);
    f = control_switch_frame(60, 26, 1, true, false, 1, false, 0);
    assert(f.track == 0xff30d158);
    f = control_switch_frame(60, 26, 1, true, false, 1, false, .5f);
    assert(f.track == 0x9997e8ab);
    f = control_switch_frame(60, 26, 1, true, false, 1, false, 1);
    assert(f.track == 0x33ffffff);
}

static void slides(void) {
    for (int i = 0; i <= 300; ++i) {
        float t = i / 300.f;
        struct control_switch a = control_switch_frame(165, 72, 2.75f, true, false, 0, true, t);
        struct control_switch b = control_switch_frame(165, 72, 2.75f, true, true, 0, true, t);
        assert(a.top == 6 && a.bottom == 66 && a.track == b.track);
        assert(fabsf(a.right - a.left - 96) < .00002f);
        assert(fabsf(a.left + b.right - 165) < .00002f);
        b = control_switch_frame(165, 72, 2.75f, true, false, a.progress, false, 0);
        assert(a.left == b.left && a.track == b.track);
        b = control_switch_frame(165, 72, 2.75f, true, false, a.progress, false, 1);
        assert(b.left == 6 && b.track == 0x33ffffff);
    }
    struct control_switch tiny = control_switch_frame(2, 1, 3, false, true, 0, true, 1);
    assert(tiny.left >= 0 && tiny.right <= 2 && tiny.bottom >= tiny.top);
}

int main(void) {
    colors();
    slides();
    puts("control settings tests passed");
    return 0;
}
