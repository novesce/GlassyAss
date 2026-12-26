// SPDX-License-Identifier: GPL-3.0-only
#include "control_settings.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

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

static void setup(void) {
    for (int flags = 0; flags < 16; ++flags) {
        bool enable = flags & 1, enabled = flags & 2, wanted = flags & 4, granted = flags & 8;
        int base = enable || enabled ? SETUP_ENABLED : 0;
        int on = SETUP_WANTED | SETUP_GRANTED;
        assert(control_setup(SETUP_OPEN, enable, enabled, wanted, granted) ==
               (base | (wanted && granted ? on : 0)));
        assert(control_setup(SETUP_CHECK, enable, enabled, wanted, granted) ==
               (base | (wanted ? (granted ? on : SETUP_WANTED) : 0)));
        assert(control_setup(SETUP_TOGGLE, enable, enabled, wanted, granted) ==
               (base | (!granted ? SETUP_WANTED | SETUP_PROMPT : wanted ? 0 : on)));
    }
    // Setup from Home, denied, restored after unlock, granted, then revoked.
    int state = control_setup(SETUP_TOGGLE, true, false, false, false);
    assert(state == (SETUP_ENABLED | SETUP_WANTED | SETUP_PROMPT));
    state = control_setup(SETUP_CHECK, true, false, state & SETUP_WANTED, false);
    assert(state == (SETUP_ENABLED | SETUP_WANTED));
    state = control_setup(SETUP_CHECK, true, false, state & SETUP_WANTED, true);
    assert(state == (SETUP_ENABLED | SETUP_WANTED | SETUP_GRANTED));
    state = control_setup(SETUP_CHECK, true, false, state & SETUP_WANTED, false);
    assert(!(state & (SETUP_PROMPT | SETUP_GRANTED)));
}

static void batches(void) {
    // Mixed dimensions, directions, paused reversals and both color schemes.
    // The fifth slot lies outside the dirty prefix and must remain untouched.
    static const struct control_slide requests[] = {
        {165,72,0,1,0,.7f}, {60,26,1,0,.617f,.3f}, {1,2,0,1,1,1},
        {70,30,1,1,.33f,.5f}, {60,26,0,1,0,1}
    };
    for (int dark=0; dark<2; dark++) {
        for (int count=0; count<=4; count++) {
            unsigned char rows[sizeof requests];
            memcpy(rows,requests,sizeof rows);
            control_slides(rows,count,2.75f,dark);
            for (int i=0; i<count; ++i) {
                struct control_slide s = requests[i];
                struct control_switch expected = control_switch_frame(s.width,s.height,
                    2.75f,dark,s.rtl,s.start,s.on,s.fraction);
                assert(!memcmp(rows+i*sizeof expected,&expected,sizeof expected));
            }
            assert(!memcmp(rows+count*sizeof *requests,requests+count,
                           sizeof rows-count*sizeof *requests));
        }
    }
}

int main(void) {
    batches();
    for (int i=1; i<=64; ++i) {
        float d = i/8.f;
        struct control_options m = control_options(d,1081);
        assert(m.check==43 && m.plain.indent==0 && m.line>=1);
        assert(m.icon.indent==roundf(18*d) && m.icon.divider==roundf(64*d));
        assert(m.track_w==roundf(60*d) && m.track_h==roundf(26*d));
        assert(m.plain.height==roundf(42*d) && m.icon.height==roundf(40*d));
    }
    setup();
    colors();
    slides();
    puts("control settings tests passed");
    return 0;
}
