// SPDX-License-Identifier: GPL-3.0-only
#include "launch_shell.h"
#include "routes.h"
#include <assert.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

// The expected rows use Home.java's action codes, independent of the C enum.
static void menu(struct launch_item item) {
    int words[LAUNCH_MENU_WORDS];
    int n = launch_menu(item, words);
    int pos = item.owner >= 0 && item.top_level ? item.owner : -1;
    if (item.folder && pos < 0) {
        assert(n == 0);
        return;
    }
    int i = 0;
    assert(n > 0 && words[i++] == pos);
    if (item.folder) {
        assert(words[i++] == 0 && words[i++] == 1);
    } else {
        if (item.owner >= 0 && item.in_folder) assert(words[i++] == 4);
        assert(words[i++] == 5 && words[i++] == 6);
        if (item.hidden) assert(words[i++] == 8);
        assert(words[i++] == 9);
        if (item.mini) {
            assert(words[i++] == 10);
        } else if (item.external) {
            assert(words[i++] == 11 && words[i++] == 12 && words[i++] == 13);
        }
        assert(words[i++] == 14);
    }
    if (pos >= 0) assert(words[i++] == (pos < item.dock ? 15 : 16));
    assert(words[i++] == 17 && words[i++] == 18 && words[i++] == 19);
    if (item.folder) assert(words[i++] == 3 && words[i++] == 2);
    else if (!item.hidden) assert(words[i++] == 7);
    assert(n == i);
}

static void choices(void) {
    int input[] = {INT_MIN, -1, 0, 3, 4, 5, 6, 7, 79, 80, 99, 100, 110, 120, INT_MAX};
    for (unsigned i = 0; i < sizeof input / sizeof *input; ++i) {
        int v = input[i], got[LA_COUNT];
        launch_appearance(v, v, got);
        int want[] = {v / 10 - 8, v == 0 ? 0 : (int)((unsigned)v - 3u),
                      80, 90, 100, 110, 120, 0, 4, 5, 6};
        static_assert(sizeof got == sizeof want);
        assert(!memcmp(got, want, sizeof want));
    }
}

static int dp(float value, float d) { return (int)floor((double)(value * d) + .5); }

static void sheet(int width, float d, bool floating, bool tall) {
    int got[LS_COUNT];
    float dim = launch_sheet(d, width, 41, 29, 37, 65, tall, floating, got);
    int gap = dp(12, d);
    int w = width - dp(24, d);
    if (w > dp(560, d)) w = dp(560, d);
    if (w < dp(180, d)) w = dp(180, d);
    int stroke = dp(.65f, d);
    if (stroke < 1) stroke = 1;
    int want[] = {floating ? width - 70 : w, tall ? -1 : -2, dp(30, d),
                  floating ? 0 : stroke, floating ? 0 : dp(18, d), gap, 37 + gap, 65 + gap};
    static_assert(sizeof got == sizeof want);
    assert(dim == (floating ? .42f : .26f) && !memcmp(got, want, sizeof want));
    for (int ime = 0; ime <= 600; ime += 17) {
        struct launch_padding p = launch_padding(got[5], 45, 63, 38, 79, ime);
        assert(p.top == 45 + gap && p.bottom == (ime > 79 + gap ? ime : 79 + gap));
        p = launch_padding(got[5], 22, 100, 73, 24, ime);
        assert(p.top == 73 + gap && p.bottom == (ime > 100 + gap ? ime : 100 + gap));
    }
}

static void display(int kind, float value, bool reduced, bool reset) {
    struct panel_host host = {.kind = kind, .progress = value,
        .animation = {.open = true, .duration = reduced ? 0 : 173}};
    if (reset) host = (struct panel_host){};
    struct panel_frame f = panel_transform(kind, 873, host.progress, reduced);
    struct route_display v = route_display(&host, kind, f);
    assert((uint32_t)v.tint == (kind == 2 ? 0x99000000u : 0x66000000u));
    float want[] = {host.kind, host.progress, f.panel_x, f.panel_y, f.home_x, f.scale};
    assert(v.closing == !host.animation.open && v.duration == host.animation.duration);
    assert(v.immediate == (host.animation.duration <= 0));
    assert(v.vertical == (kind == 2) && v.title == kind - 1);
    assert(!memcmp(want, v.frame, sizeof want));
    // Try both wallpaper states on the same retained frame.
    for (int sampled = 0; sampled < 2; ++sampled) {
        struct route_backdrop layer = v.layer[sampled];
        bool covered = sampled && host.progress == 1;
        assert(layer.sliding == (host.progress > 0 && host.progress < 1));
        assert(layer.covered == covered);
        assert(layer.reveal == (host.progress < 1));
        assert(layer.alpha == (sampled && !covered ? 1 : f.home_alpha));
    }
}

int main(void) {
    for (int owner = -1; owner < 8; ++owner)
        for (int dock = 0; dock <= 6; ++dock)
            for (int m = 0; m < 128; ++m)
                menu((struct launch_item){owner, dock, m&1, m&2, m&4, m&8, m&16, m&32, m&64});
    for (unsigned i = 0; i < LAUNCH_LABELS; ++i) {
        assert((launch_caption(i) != nullptr) == (i != LR_SHORTCUTS));
        assert(((launch_translations() >> i) & 1) ==
               (i == 0 || i == 7 || i == 8 || i == 9 || i == 14 || i == 17));
    }
    assert(!launch_caption(LAUNCH_LABELS));
    assert(!strcmp(launch_caption(4), "Move out of "));
    assert(!strcmp(launch_caption(20), "Remove app lock"));
    choices();
    for (int w = 0; w < 3200; w += 37)
        for (int d = 4; d <= 40; ++d)
            for (int m = 0; m < 4; ++m) sheet(w, d / 8.f, m&1, m&2);
    for (int kind = 1; kind <= 3; ++kind) {
        for (int i = 0; i <= 256; ++i)
            for (int reduced = 0; reduced < 2; ++reduced)
                display(kind, i / 256.f, reduced, false);
        display(kind, nextafterf(1, 0), false, false);
        display(kind, .7f, false, true);
    }
    puts("Launcher menus, sheets, appearance and retained panel frames passed");
}
