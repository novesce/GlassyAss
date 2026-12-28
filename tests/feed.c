// SPDX-License-Identifier: GPL-3.0-only
#include "feed.h"
#include "control_layout.h"
#include <math.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>

static void transitions(int cols, int clock, bool reduced) {
    struct feed f = {cols, clock, FEED_VIEW};
    unsigned show = feed_step(&f, FEED_SHOW, reduced);
    assert(show & FEED_RENDER);
    struct feed_metrics m = {48, 80, 45.01f, 160, 0};
    struct feed_plan p = feed_plan(f, FEED_SHOW, show, m);
    assert(p.bar == 48 && !p.duration && p.clock_max == 46);
    assert(p.fill == 0x33efefef && p.shade == 0xa00c0c0c);
    assert((p.flags & FEED_DISMISSIBLE) && !(p.flags & FEED_CONTROLS));
    assert(!!(p.flags & FEED_APPS) == !!cols && !!(p.flags & FEED_WIDE) == (cols == 4));
    assert(!!(p.flags & FEED_TIME) == clock && !!(p.flags & FEED_OFFER_CLOCK) == !clock);
    assert(!!(show & FEED_EMPTY) == (!cols && !clock));
    assert(!!(show & FEED_WRAP) == (cols == 4 && clock));
    assert(!feed_step(&f, FEED_BACK, reduced));
    assert(!feed_step(&f, FEED_PICK, reduced));
    unsigned edit = feed_step(&f, FEED_BEGIN, reduced);
    assert((edit & FEED_TOP) && !(edit & FEED_EMPTY) && f.mode == FEED_EDIT);
    assert(!!(edit & FEED_FADE_IN) == !reduced);
    m.night = 1;
    m.clock = 1;
    p = feed_plan(f, FEED_BEGIN, edit, m);
    assert(p.duration == (reduced ? 0 : 100) && p.bar == 80 && !p.clock_max);
    assert((p.flags & FEED_CONTROLS) && p.fill == 0x40868587);
    assert(!feed_step(&f, FEED_BEGIN, reduced));
    assert(feed_step(&f, FEED_PICK, reduced) == FEED_OPEN);
    assert(!feed_step(&f, FEED_PICK, reduced));
    assert(f.mode == FEED_PICKER);
    p = feed_plan(f, FEED_PICK, FEED_OPEN, m);
    assert(!(p.flags & FEED_DISMISSIBLE) && (p.flags & FEED_CONTROLS));
    unsigned cancel = feed_step(&f, FEED_BACK, reduced);
    assert((cancel & FEED_HIDE) && !(cancel & FEED_SAVE));
    assert(f.mode == FEED_EDIT && f.columns == cols && f.clock == clock);
    for (int event = FEED_TWO; event <= FEED_CLOCK; ++event) {
        assert(feed_step(&f, FEED_PICK, reduced) == FEED_OPEN);
        unsigned chosen = feed_step(&f, event, reduced);
        assert((chosen & FEED_HIDE) && (chosen & FEED_RENDER) && (chosen & FEED_SAVE));
        assert(f.mode == FEED_EDIT && f.columns == (event == FEED_TWO ? 2 : 4));
        assert(f.clock == (clock || event == FEED_CLOCK));
        assert(!!(chosen & FEED_WRAP) == (f.columns == 4 && f.clock));
    }
    assert(feed_step(&f, FEED_CLEAR_APPS, reduced) & FEED_SAVE);
    assert(!f.columns && f.clock);
    assert(!(feed_step(&f, FEED_CLEAR_CLOCK, reduced) & FEED_EMPTY));
    unsigned done = feed_step(&f, FEED_BACK, reduced);
    assert(f.mode == FEED_VIEW && (done & FEED_EMPTY) && !(done & FEED_SAVE));
    assert(!!(done & FEED_FADE_OUT) == !reduced);
    assert(feed_plan(f, FEED_BACK, done, m).duration == (reduced ? 0 : 100));
    feed_step(&f, FEED_BEGIN, reduced);
    feed_step(&f, FEED_PICK, reduced);
    assert(feed_step(&f, FEED_RESET, reduced) == (FEED_HIDE | FEED_TOP));
    assert(f.mode == FEED_VIEW && !feed_step(&f, FEED_CLOCK, reduced));
    p = feed_plan(f, FEED_RESET, FEED_HIDE | FEED_TOP, m);
    assert((p.flags & FEED_IMMEDIATE) && (p.flags & FEED_DISMISSIBLE) && !(p.flags & FEED_CONTROLS));
}

static void bindings(void) {
    struct zero_layout layout={.icon=111,.pad=5,.button_w=120,.button_h=45,.tail=16,
        .height=171,.inner_height=161,.remove=44,.margin=3,.text=17.75f,.clock=75.2f,.radius=48.7f};
    int out[FS_FIELDS];
    assert(!feed_style(&layout,NAN,out));
    for (int dpi=80;dpi<=960;dpi++) {
        float d=dpi/160.f;
        assert(feed_style(&layout,d,out));
        int prefix[]={111,5,120,45,16,171,161,44,3};
        assert(!memcmp(out,prefix,sizeof prefix));
        float text[]={layout.text,layout.clock,layout.radius};
        assert(!memcmp(out+9,text,sizeof text));
        int dp[]={60,20,22,14,12,36,4,29,72,48,44};
        for (int i=0;i<11;i++) assert(out[12+i]==(int)roundf(dp[i]*d));
        assert(out[23]==250 && out[24]==0x42ffffff && (uint32_t)out[25]==0xda252529);
        assert(out[29]==6 && out[30]==5 && out[31]==7);
    }
    for (int columns=0;columns<=4;columns+=2) for (int clock=0;clock<=1;++clock)
    for (int edit=0;edit<=1;++edit) {
        struct feed f={columns,clock,FEED_VIEW};
        enum feed_event event=edit?FEED_BEGIN:FEED_SHOW;
        unsigned effects=feed_step(&f,event,false);
        struct feed_plan plan=feed_plan(f,event,effects,(struct feed_metrics){});
        feed_commands(effects,&plan);
        uint8_t children[FEED_CHILDREN];
        feed_children(plan.flags,plan.flags,children);
        int at=0;
        if (columns) assert(children[at++]==1);
        if (clock && columns==4) assert(children[at++]==3);
        if (clock) assert(children[at++]==2);
        if (!columns && !clock && !edit) assert(children[at++]==4);
        assert(children[at]==0);
    }
}

int main(void) {
    bindings();
    for (int i = 0; i <= 4; i += 2)
        for (int clock = 0; clock < 2; ++clock)
            for (int reduced = 0; reduced < 2; ++reduced)
                transitions(i, clock, reduced);
    struct feed bad = {.columns = -1};
    feed_step(&bad, FEED_SHOW, false);
    assert(bad.columns == 4);
    assert(feed_tiles(0, 8, nullptr, 0).clock_target == FEED_ALARMS);
    uint8_t apps[] = {FEED_OTHER, FEED_BLOCKED, FEED_OTHER, FEED_AVAILABLE, FEED_AVAILABLE};
    assert(feed_tiles(8, 4, apps, 1).clock_target == FEED_ALARMS);
    assert(feed_tiles(1, 4, apps, 3).clock_target == FEED_SEARCH);
    for (int cap = 4; cap <= 8; cap += 4)
        for (int n = 0; n <= 16; ++n) {
            struct feed_tiles t = feed_tiles(n, cap, apps, 5);
            assert(t.count == (n > cap ? cap : n) && t.clock_target == 3);
        }
    puts("Feed edit, picker, dismissal, row wrapping, suggestion limits and clock routing passed.");
}
