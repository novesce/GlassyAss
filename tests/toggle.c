// SPDX-License-Identifier: GPL-3.0-only
#include "toggle.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static void tracks(void) {
    int32_t colors[TOGGLE_COLORS];
    for (int dark = 0; dark <= 1; ++dark) {
        toggle_track(dark, colors);
        assert((uint32_t)colors[0] == 0x29787880u);
        assert((uint32_t)colors[128] == (dark ? 0x9466a572u : 0x9465a072u));
        assert((uint32_t)colors[255] == (dark ? 0xff30d158u : 0xff34c759u));
        // Weighted sums of the original 256 ARGB entries, including alpha.
        uint64_t sum = 0;
        for (int i = 0; i < TOGGLE_COLORS; ++i) {
            uint32_t color = (uint32_t)colors[i];
            assert((int)(color >> 24) == 41 + (214 * i + 127) / 255);
            sum += (uint64_t)color * (i + 1);
        }
        assert(sum == (dark ? 0x5c5c5f12db00ULL : 0x5c5c8dd875ffULL));
    }
}

static void trajectory(void) {
    assert(TOGGLE_DURATION_MS == 172);
    struct toggle_frame f = toggle_sample(0, 0, true, .5f);
    assert(f.position == .84510708f && f.knob == f.position && f.index == 216);
    assert(fabs(f.velocity - 4.61377653495777) < 1e-12);
    f = toggle_sample(1, 0, false, .5f);
    assert(f.position == .15489291f && f.knob == f.position && f.index == 39);
    assert(fabs(f.velocity + 4.61377653495777) < 1e-12);

    for (int on = 0; on <= 1; ++on) {
        struct toggle_frame last = toggle_sample(!on, 0, on, 0);
        assert(last.position == !on && !last.velocity);
        for (int ms = 1; ms <= TOGGLE_DURATION_MS; ++ms) {
            f = toggle_sample(!on, 0, on, (float)ms / TOGGLE_DURATION_MS);
            assert(on ? f.position >= last.position : f.position <= last.position);
            assert(on ? f.index >= last.index : f.index <= last.index);
            assert(on ? f.knob >= last.knob : f.knob <= last.knob);
            last = f;
        }
        assert(f.position == on && f.velocity == 0 && f.knob == on && f.index == 255 * on);
    }
}

static void interruptions(void) {
    struct toggle_frame a = toggle_sample(0, 0, true, .25f);
    struct toggle_frame b = toggle_sample(a.position, a.velocity, false, 0);
    assert(b.position == a.position && fabs(b.velocity - a.velocity) < 1e-12);
    // The knob still moves toward "on" briefly after reversing the target.
    b = toggle_sample(a.position, a.velocity, false, .03125f);
    assert(b.position > a.position && b.velocity > 0 && b.index == 138);
    b = toggle_sample(a.position, a.velocity, false, .25f);
    assert(b.position == .3491796f && fabs(b.velocity + 7.584350098797964) < 1e-12);
    struct toggle_frame c = toggle_sample(b.position, b.velocity, true, .125f);
    assert(c.position == .41038623f && fabs(c.velocity - 8.575792962905231) < 1e-12);
    // Immediate binds, detach and reduced motion all force the exact endpoint.
    c = toggle_sample(b.position, b.velocity, true, 1);
    assert(c.position == 1 && c.knob == 1 && c.velocity == 0 && c.index == 255);
}

static void display_limits(void) {
    struct toggle_frame f = toggle_sample(0, 0, true, .875f);
    assert(f.knob == f.position && f.knob < 1);
    f = toggle_sample(0, 0, true, .9f);
    assert(f.knob == 1 && f.position < 1 && f.index == 251);
    struct toggle_frame reversed = toggle_sample(f.position, f.velocity, false, 0);
    assert(reversed.knob == f.position && reversed.index == f.index);
    f = toggle_sample(1, 0, false, .9f);
    assert(f.knob == 0 && f.position > 0 && f.index == 4);
    assert(toggle_sample(.01f, -1, false, 0).knob == .01f);
    assert(toggle_sample(.01f, -.99, false, 0).knob == 0);
    assert(toggle_sample(.5f, 0, false, 0).index == 128);
    f = toggle_sample(-.1f, 0, false, 0);
    assert(f.position < 0 && f.index == 0 && f.knob == 0);
    f = toggle_sample(1.1f, 0, true, 0);
    assert(f.position > 1 && f.index == 255 && f.knob == 1);
}

int main(void) {
    tracks();
    trajectory();
    interruptions();
    display_limits();
    puts("toggle tests passed");
    return 0;
}
