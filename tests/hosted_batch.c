// SPDX-License-Identifier: GPL-3.0-only
#include "widgets.h"
#include "feed.h"
#include "control_layout.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void setters(void) {
    struct widget_host host = {};
    assert(!widget_replay(&host, 0, 3, 3));
    host.state[1] = WH_RETRY;
    assert(widget_replay(&host, 0, 3, 3));
    assert(host.replay[0] == 254 && host.replay[1] == 254);
    for (unsigned k = 0; k < 1024; ++k)
    for (unsigned shown = 0; shown <= 3; ++shown) {
        unsigned mask = (k & 255) | (k >> 8) << 16;
        unsigned changes = mask | (mask << 8);
        unsigned dirty = widget_updates(changes, shown);
        int at = widget_replay(&host, changes, shown, shown ^ 3);
        const uint8_t *cmd = (const uint8_t *)&host + at;
        assert(cmd == host.replay);
        for (int i = 0; i < 2; ++i, dirty >>= 16) {
            if (!(dirty & 65535)) {
                assert(*cmd++ == 255);
                continue;
            }
            for (int op = 0; op < 15; ++op) {
                if (!(dirty & (1u << op))) continue;
                assert(*cmd++ == op);
                if (op == 2) {
                    assert(*cmd++ == i * 8);
                    assert(*cmd++ == i * 8 + 4);
                } else if (op != 3) {
                    assert(*cmd++ == (i ? 104 : 28) + 4 * op);
                }
            }
            assert(*cmd++ == 254);
        }
        assert(cmd <= host.replay + sizeof host.replay);
    }
}

static void menus(void) {
    for (int i = 0; i < 2; ++i)
    for (unsigned a = 0; a < 64; ++a) {
        int rows[WIDGET_MENU_WORDS], end = widget_menu_plan(i, a, rows);
        assert(rows[0] == (a & 32 ? 2 : a & 1 ? 0 : 1));
        assert(rows[1] == i + 1 && rows[2] == 1 << i);
        int at = 3;
        if (a & 1) assert(rows[at++] == 0);
        else if (a & 2) assert(rows[at++] == 1);
        assert(rows[at++] == 2);
        assert(rows[at++] == (a & 4 ? 3 : 4));
        assert(rows[at++] == 5);
        if (a & 8) assert(rows[at++] == 6);
        if (a & 16) assert(rows[at++] == 7);
        if (a & 1) assert(rows[at++] == 8);
        assert(at == end);
    }
    const uint32_t saved[] = {0xffffffff, 0x12345678};
    for (int mask = 0; mask < 4; ++mask) {
        int words[4], n = widget_writes(mask, saved, words), at = 0;
        for (int i = 0; i < 2; ++i) if (mask & (1 << i)) {
            assert(words[at++] == i);
            assert((unsigned)words[at++] == saved[i]);
        }
        assert(at == n);
    }
}

static void feed(void) {
    struct zero_layout layout = {.two = {.inner=17, .tile_width=6, .tile_height=7},
                                 .four = {.inner=51, .tile_width=8, .tile_height=9}};
    for (int flags = 0; flags < 1024; flags += 128)
    for (int wide = 0; wide < 2; ++wide)
    for (int n = 0; n <= (wide ? 8 : 4); ++n)
    for (int target = -2; target < 3; ++target) {
        struct feed_render_plan p = {};
        assert(!feed_dispatch(&p, 0, flags));
        assert(feed_dispatch(&p, 0x851, flags));
        assert(p.commands[0] == 1 && p.commands[1] == 5 && !p.commands[3]);
        assert(p.commands[2] == (flags & 128 ? 9 : 8));
        feed_render_plan(&p, &layout, wide ? 148 : 64, (struct feed_tiles){n, target}, flags);
        assert(p.inner == (wide ? 51 : 17) && p.clock_inner == 17);
        assert(p.pitch == (wide ? 8 : 6) && p.tile_height == (wide ? 9 : 7));
        assert(p.positions == (wide ? 168 : 84) && p.end == p.positions + 8 * n);
        assert(p.clock_action == (target == -1 ? 0 : target == -2 ? 1 : 2));
        assert(p.wrap == !!(flags & 256) && p.empty == !!(flags & 512));
        assert(p.search == !n && p.apps_event == 8 && p.clock_event == 9);
    }
}

static void backdrop(void) {
    struct zero_layout z = {.columns=2, .pad=19, .top=82, .inner_height=272, .radius=41.25f,
        .two={.width=310,.inner=272}, .four={.width=620,.inner=582}};
    for (int width=620; width<720; ++width) {
        auto left = feed_lens(&z,width,7,25,false,true);
        auto right = feed_lens(&z,width,7,25,true,false);
        assert(left.left==7+(width-620)/2+19 && right.left==left.left+310);
        assert(left.top==126 && left.width==272 && left.height==272 && left.radius==41.25f);
        assert(left.fill==0x40868587 && right.fill==0x33efefef);
        z.columns=4;
        auto wide=feed_lens(&z,width,7,25,true,true);
        assert(wide.left==left.left && wide.width==582 && wide.top==left.top);
        z.columns=2;
    }
    z.columns=0;
    assert(!feed_lens(&z,720,0,0,true,true).width);
}

int main(void) {
    backdrop();
    setters();
    menus();
    feed();
    puts("Hosted setter streams, slot rows, preferences and feed layout passed.");
}
