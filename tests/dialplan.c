// SPDX-License-Identifier: GPL-3.0-only
#include "dialplan.h"
#include "look.h"
#include "widgets.h"
#include <assert.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

// Check the offsets used by the Java FloatBuffer consumers, not just the stride.
#define WORD(field, n) static_assert(offsetof(struct dial_row, field) == (n) * sizeof(float), #field)
WORD(op, 0);
WORD(page.alpha, 9);
WORD(pose, 2);
WORD(cx, 5);
WORD(caption_y, 8);
WORD(app.x, 9);
WORD(app.columns, 13);
WORD(app.rows, 16);
WORD(app.tile, 21);
WORD(app.opacity, 22);
WORD(widget.pivot_x, 13);
WORD(widget.corner, 19);
WORD(widget.radius, 21);
WORD(widget.minute_inset, 28);
WORD(widget.left, 30);
WORD(widget.top, 31);
WORD(pane.crop, 10);
WORD(pane.target, 14);
WORD(pane.small, 20);
WORD(pane.alpha, 21);
WORD(pane.text_y, 31);
WORD(drop.stroke, 14);
WORD(dot.alpha, 10);

static void time_and_date(void) {
    float a[DIAL_MINUTE];
    for (int h = 0; h < 12; ++h)
        for (int m = 0; m < 60; ++m) {
            dial_minute(h, m, a);
            float minute = m, hour = h + minute / 60;
            for (int i = 0; i < 60; ++i) {
                float s = i;
                const float *p = a + 5 * i;
                assert(p[0] == hour * 30 && p[1] == minute * 6);
                assert(p[2] == (hour + s / 3600) * 30);
                assert(p[3] == minute * 6 + s * .1f);
                assert(p[4] == 6 * s);
            }
        }
    float d[DIAL_DATE];
    dial_date(208, 222, 402, 0, 1, d);
    assert(d[0] == 38 && d[1] == 166 && d[2] == 36);
    for (int offset = 0; offset <= 6; ++offset)
        for (int today = 1; today <= 31; ++today) {
            dial_date(416, 444, 804, offset, today, d);
            assert(d[0] == 19 && d[1] == 83 && d[2] == 18);
            for (int i = 1; i <= 31; ++i) {
                int weekday = (offset + i - 1) % 7;
                assert(d[i + 2] == (i == today ? 2 : weekday == 5 || weekday == 6));
            }
        }
}

static void layout(void) {
    struct grid phone = {.height=854, .scale=1.5f, .dock.y=652, .search.y=592};
    assert(dial_glass_top(&phone, 854) == 584);
    assert(dial_glass_top(&phone, 427) == 292);
    phone.dock.y = 4; // vertical rail
    assert(dial_glass_top(&phone, 854) == 0);
    struct dial_layout l = dial_layout(1, 1, 2.5f, 201, 120, 24, true);
    assert(l.spacing == .018f && l.weight == .018f && l.baseline == 10);
    assert(l.caption_width == 160 && l.widget_width == 322 && l.folder_unit == 201.f / 120);
    assert(l.scale == 1 && l.small_width == 1 && l.control_height == 1 && l.shelf_width == 1);
    assert(l.backdrop_width == 1 && l.backdrop_height == 1);
    l = dial_layout(1080, 2412, 2.5f, 201, 90, 25, false);
    assert(l.spacing == .011f && l.weight == .012f && l.caption_width == 181);
    assert(l.folder_unit == 2 && l.small_width == 30 && l.small_height == 68);
    assert(l.control_width == 216 && l.control_height == 482);
    assert(l.scale == (float)sqrt(1250000. / 1080 / 2412));
    assert(l.width == roundf(1080 * l.scale) && l.height == roundf(2412 * l.scale));
    float k = (float)sqrt(480000. / l.width / l.height);
    assert(l.shelf_width == roundf(l.width * k) && l.shelf_height == roundf(l.height * k));
    const int screens[][2] = {{480, 854}, {720, 1560}, {1080, 2340}, {2560, 1600}, {3840, 2160}};
    for (unsigned i = 0; i < sizeof screens / sizeof *screens; i++) {
        int w = screens[i][0], h = screens[i][1];
        l = dial_layout(w, h, 2.75f, 251, 165, 30, false);
        assert(l.backdrop_width * l.backdrop_height <= 90000);
        assert(fabsf(l.backdrop_width * h - l.backdrop_height * w) <= fmaxf(w, h));
        assert(l.backdrop_width <= w && l.backdrop_height <= h);
        struct dial_layout turned = dial_layout(h, w, 2.75f, 251, 165, 30, false);
        assert(l.backdrop_width == turned.backdrop_height && l.backdrop_height == turned.backdrop_width);
    }
    l = dial_layout(128, 64, 4, 8, 0, 10, true);
    assert(l.caption_width == 1 && l.folder_unit == 2);
}

static const struct dial_view view = {.width = 1000, .height = 2000, .density = 2.5f,
    .glass_width = 500, .glass_height = 1000, .roundness = 50, .baseline = 37,
    .folder_unit = 1.5f, .search_width = 110, .search_baseline = 7, .seed = -135, .elapsed = 1234};

static void pages(void) {
    struct dial_view v = view;
    struct command scene[] = {
        {PAGE_START, 0, 402, 500, .88f, -17, .75f, 3},
        {CLOCK, OPEN_CLOCK, -312.5f, 73, 200.5f, 240.25f, 1, 55},
        {PAGE_END, 0, 0, 0, 0, 0, 1, 0},
        {MONTH, OPEN_MONTH, 15, 70, 200, 180, 1, 15},
        {GRID_RUN, 0, 0, 0, 1000, 2000, -300.75f, 2},
        {ICON, 4, -302.25f, 80, 100, 100, 1, 0},
        {ICON, 5, 29.75f, 80, 100, 100, 1, 0},
        {ICON, 0, 57.5f, 1600, 100, 100, .58f, 0},
        {ICON, 6, 287, 800, 125, 125, 1, 1}
    };
    struct dial_row p[9];
    struct command original[9];
    memcpy(original, scene, sizeof scene);
    assert(dial_frame(&v, scene, 9, p));
    assert(!memcmp(original, scene, sizeof scene));
    assert(p[1].op && p[1].moving);
    float pose[3];
    edit_pose(OPEN_CLOCK ^ v.seed, true, v.elapsed, pose);
    assert(!memcmp(pose, p[1].pose, sizeof pose));
    assert(p[1].widget.width == 201 && p[1].widget.dp_width == 80);
    assert(p[1].widget.height == 240 && p[1].widget.dp_height == 96);
    assert(p[1].widget.corner == 200.5f * .19f && p[3].widget.corner == 180 * .19f);
    assert(p[3].widget.dp_width == 80 && p[3].widget.dp_height == 72);
    assert(p[1].widget.pivot_x == 714.5f && p[1].widget.pivot_y == 427);
    assert(p[1].widget.rotation == 0 && p[1].widget.rotation_y == -17);
    assert(p[1].widget.scale == .88f && p[1].widget.alpha == .75f);
    float r = 200.5f * .45f, cy = 73 + 240.25f / 2;
    assert(p[1].widget.radius == r && p[1].cy == cy);
    assert(p[1].widget.hour_y == cy - .5f * r && p[1].widget.minute_y == cy - .87f * r);
    assert(p[1].widget.tail_y == cy + .12f * r && p[1].widget.tip_y == cy - .95f * r);
    assert(p[1].widget.minute_inset == 8 && p[1].widget.second_inset == 13);
    assert(p[3].widget.pivot_x == -15 && p[3].widget.scale == 1 && p[3].widget.alpha == 1);
    assert(p[3].caption_x == 115 && p[3].caption_y == 287);
    assert(!p[5].op && p[6].app.x == 29.75f);
    assert(p[7].app.x == 61 && p[7].app.size == 93 && p[7].caption_y == 1733.5f);
    assert(p[7].moving && !p[8].moving && p[8].app.size == 140);
    edit_pose(v.seed, false, v.elapsed, pose);
    assert(!memcmp(pose, p[7].pose, sizeof pose));
    v.elapsed = -1;
    v.retained = true;
    scene[0].flags = 2;
    assert(dial_frame(&v, scene, 9, p));
    assert(!p[1].moving && !p[7].moving);
    assert(p[1].pose[0] == 0 && p[1].pose[1] == 0 && p[1].pose[2] == 0);
    assert(p[1].widget.rotation == -17 && p[1].widget.rotation_y == 0);
    assert(p[5].op && p[5].app.x == -1 && p[6].app.x == 331 && p[7].app.x == 61);
    assert(p[6].caption_x == 381 && p[6].caption_y == 217);
    float tile = (100 - 150 * .20f) / 3;
    assert(p[6].app.tile == tile);
    for (int i = 0; i < 3; ++i) {
        float shift = i * (tile + 150 * .025f);
        assert(p[6].app.columns[i] == 331 + 150 * .075f + shift);
        assert(p[6].app.rows[i] == 80 + 150 * .075f + shift);
    }
    // A truncated grid cannot be recorded. Keep its screen-space positions.
    assert(dial_frame(&v, scene, 6, p) && !p[5].op);
}

static void simple_icons(void) {
    const unsigned char folders[] = {0, 1};
    struct dial_view v = view;
    const struct command scene[] = {
        {ICON, 0, 70, 80, 100, 100, .5f, 0},
        {ICON, 1, 200, 80, 100, 100, 1, 0},
        {ICON, 2, 330, 80, 100, 100, 1, 1},
    };
    struct dial_row full[3] = {}, fast[3] = {};
    assert(dial_frame(&v, scene, 3, full));
    v.folders = folders;
    v.item_count = 2;
    assert(dial_frame(&v, scene, 3, fast));
    assert(fast[0].app.tile == 0 && full[0].app.tile > 0);
    full[0].app.radius = full[0].app.tile = 0;
    memset(full[0].app.columns, 0, sizeof full[0].app.columns);
    memset(full[0].app.rows, 0, sizeof full[0].app.rows);
    assert(!memcmp(full, fast, sizeof fast));
}
static void icons(void) {
    const unsigned char folders[] = {0, 1, 0, 1};
    struct dial_view v = view;
    v.folders = folders;
    v.item_count = 4;
    v.elapsed = -1;
    v.controls = (2 << DOCK_SHIFT) | EDIT_BADGES | SHOW_LABELS | FOLDER_LENS;
    struct command scene[] = {
        {ICON, 0, 40, 80, 100, 100, 1, 0},
        {ICON, 1, 200, 80, 100, 100, 1, 0},
        {ICON, 2, 330, 80, 100, 100, 1, 0},
        {ICON, 3, 900, 80, 100, 100, 1, 0},
        {ICON, 3, 450, 80, 100, 100, 1, 1}
    };
    struct dial_row p[5];
    assert(dial_frame(&v, scene, 5, p));
    assert(p[0].op == (ICON | DRAW_BADGE));
    assert(p[1].op == (ICON | DRAW_FOLDER_GLASS));
    assert(p[2].op == (ICON | DRAW_TITLE | DRAW_BADGE));
    assert(p[3].op == (ICON | DRAW_TITLE | DRAW_FOLDER_GLASS));
    assert(p[4].op == (ICON | DRAW_DRAG));
    scene[3].x += .25f;
    for (int i = 0; i <= 100; ++i) {
        float a = scene[1].alpha = i / 100.f;
        assert(dial_frame(&v, scene, 5, p));
        assert(p[3].op == (ICON | DRAW_TITLE));
        if (i == 100) {
            assert(p[1].op == (ICON | DRAW_FOLDER_GLASS));
            continue;
        }
        assert(p[1].op == (ICON | DRAW_DIMMED));
        int opacity = p[1].app.opacity;
        assert((opacity & 255) == (int)(a * 255));
        assert(((opacity >> 8) & 255) == roundf(a * 255));
        assert((opacity >> 16) == roundf(a * 48));
    }
    // A page-local folder is fully inside its RenderNode even while
    // the touch rectangle straddles the edge of the screen.
    scene[0] = (struct command){GRID_RUN, 0, 0, 0, 1000, 2000, -120, 1};
    scene[1].x = -20;
    v.retained = true;
    assert(dial_frame(&v, scene, 2, p));
    assert(p[1].op == (ICON | DRAW_FOLDER_GLASS) && p[1].app.x == 100);
    v.glass_width = 0;
    assert(dial_frame(&v, scene, 2, p) && p[1].op == ICON);
}

static void styles(void) {
    struct dial_view v = view;
    struct command scene[] = {
        {CLOCK, OPEN_CLOCK, 10, 20, 300, 220, 1, 0},
        {MONTH, OPEN_MONTH, 330, 20, 300, 220, 1, 0},
        {DOCK, -1, 10, 1650, 980, 200, 1, 0},
        {SEARCH, -4, 400, 1924, 200, 70, .5f, 0}
    };
    struct dial_row p[4];
    LookValues look = {};
    v.elapsed = -1;
    for (int dial = 0; dial <= 2; ++dial)
        for (unsigned bits = 0; bits < 512; ++bits) {
            look[LK_DIAL] = dial;
            look[LK_HAND] = bits & 1;
            look[LK_CLOCK] = bits & 2;
            look[LK_FACE] = bits & 4;
            look[LK_MARK] = bits & 8;
            look[LK_SECONDS] = bits & 16;
            look[LK_CAPTIONS] = bits & 32;
            v.controls = dial_style(look, bits & 64, bits & 128, bits & 256) | (3 << MODE_SHIFT);
            assert(dial_frame(&v, scene, 4, p));
            unsigned title = (bits & 160) == 160 ? DRAW_TITLE : 0;
            unsigned face = dial == 2 ? DRAW_DIGITAL : dial == 1 ? DRAW_BARE :
                            (bits & 79) == 64 ? DRAW_FACE : 0;
            unsigned seconds = dial != 2 && (bits & 272) == 16 ? DRAW_SECONDS : 0;
            assert(p[0].op == (CLOCK | title | face | seconds));
            assert(p[1].op == (MONTH | title));
            assert(p[2].op == (DOCK | DRAW_AERO));
            assert(p[3].op == (SEARCH | DRAW_SEARCH | DRAW_AERO));
        }
    look[LK_OFFSET] = LK_MATTE;
    look[LK_OFFSET + LK_DOCK * LK_STRIDE] = -1;
    look[LK_OFFSET + LK_SEARCH * LK_STRIDE] = LK_GLASS;
    look[LK_OFFSET + LK_FOLDERS * LK_STRIDE] = -1;
    v.controls = dial_style(look, false, false, false);
    assert(!(v.controls & FOLDER_LENS));
    assert(dial_frame(&v, scene, 4, p));
    assert(p[2].op == (DOCK | DRAW_COATING_ONLY));
    assert(p[3].op == (SEARCH | DRAW_SEARCH | DRAW_LENS));
    scene[2].h = 70;
    scene[3].h = 100;
    assert(dial_frame(&v, scene, 4, p));
    assert(p[2].op == (DOCK | DRAW_LENS));
    assert(p[3].op == (SEARCH | DRAW_SEARCH | DRAW_COATING_ONLY));
}

static void overlays(void) {
    struct dial_view v = view;
    struct command scene[] = {
        {SEARCH, -4, 400, 1924, 200, 70, .5f, 0},
        {DOCK, -1, 10, 1650, 980, 200, 1, 0},
        {DOT, 1, 123, 1900, 5, 5, .5f, 0},
        {DROP, 9, 110, 220, 140, 140, 1, 1},
        {ICON, 4, -150, 100, 100, 100, 1, 0},
        {ICON, 5, 1050, 100, 100, 100, 1, 0}
    };
    struct dial_row p[6];
    assert(dial_frame(&v, scene, 6, p));
    assert(p[0].pane.small && p[0].pane.border == 3 && p[0].pane.inner == 33.5f);
    assert(p[0].pane.target[0] == 394 && p[0].pane.target[3] == 2000);
    assert(p[0].pane.crop[0] == 197 && p[0].pane.crop[3] == 1000);
    assert(p[0].pane.alpha == 128 && p[0].pane.lens == 8.75f);
    assert(p[0].pane.text_x == 480 && p[0].pane.text_y == 1966);
    assert(!p[1].pane.small && p[1].pane.radius == 70 && p[1].pane.crop[0] == -1);
    assert(p[2].dot.alpha == 127 && p[2].dot.radius == 2.5f && p[2].cx == 125.5f);
    assert(p[3].drop.left == 100 && p[3].drop.bottom == 370 && p[3].drop.stroke == 7.5f);
    assert(p[4].op && p[5].op);
    struct dial_row lite[6] = {};
    v.glass_width = v.glass_height = 0;
    assert(dial_frame(&v, scene, 6, lite));
    assert(lite[0].pane.text_x == p[0].pane.text_x && lite[0].pane.lens == p[0].pane.lens);
    assert(lite[1].pane.radius == p[1].pane.radius && lite[1].pane.border == p[1].pane.border);
    assert(lite[0].pane.target[0] == 0 && lite[1].pane.crop[0] == 0);
    v = view;
    v.launcher = true;
    v.roundness = 100;
    scene[4].x -= .01f;
    scene[5].x += .01f;
    assert(dial_frame(&v, scene, 6, p));
    assert(p[0].pane.crop[0] == 200 && p[1].pane.crop[0] == 5 && p[1].pane.radius == 100);
    assert(!p[4].op && !p[5].op);
    assert(!dial_frame(nullptr, scene, 1, p) && !dial_frame(&v, nullptr, 1, p));
    assert(!dial_frame(&v, scene, -1, p) && !dial_frame(&v, scene, MAX_COMMANDS, p));
    assert(dial_frame(&v, scene, 0, p));
    v.density = 0;
    assert(!dial_frame(&v, scene, 1, p));
}

// Android reads the opcode as a float. The hot loop previously chose
// these operations inside Canvas. Exercise every independent layer switch
// and reuse the same rows across frames to catch a stale command.
static void canvas(void) {
    struct dial_view v = view;
    struct command scene[] = {
        {PAGE_START, 0, 40, 20, .75f, -14, .5f, 3},
        {ICON, 1, 101, 160, 100, 100, 1, 0},
        {CLOCK, OPEN_CLOCK, 15, 11, 150.5f, 100, 1, 0},
        {MONTH, OPEN_MONTH, 22, 31, 120, 151, 1, 0},
        {.kind=PAGE_END}, {DOCK, -1, 10, 1650, 980, 200, 1, 0},
        {SEARCH, -4, 400, 1924, 200, 70, .5f, 0},
        {DROP, 1, 50, 20, 80, 80, 1, 1},
        {ICON, 0, 28, 90, 96, 96, 1, 1}
    };
    struct dial_row out[9];
    memset(out, 0xff, sizeof out);
    for (int m = 0; m < 5; ++m)
        for (unsigned bits = 0; bits < 512; ++bits)
            for (unsigned lens = 0; lens < 3; ++lens) {
                v.controls = bits | (m << MODE_SHIFT);
                v.glass_width = lens ? 500 : 0;
                v.launcher = lens == 2;
                v.focus = 2;
                assert(dial_frame(&v, scene, 9, out));
                assert(out[0].op == (PAGE_START | DRAW_FLIP) && out[0].page.alpha == 128);
                assert(out[4].op == PAGE_END && out[7].op == (DROP | DRAW_GROUP));
                assert(out[8].op == (ICON | DRAW_DRAG));
                assert(out[1].op == (ICON | DRAW_MOVE | DRAW_FOCUS | (bits & 16 ? DRAW_BADGE : 0)));
                assert(out[2].widget.left == 40.25f && out[2].widget.top == 11);
                assert(out[3].widget.left == 22 && out[3].widget.top == 46.5f);
                for (int i=0; i<2; ++i) {
                    const unsigned widget = out[2+i].op;
                    assert(!!(widget & DRAW_TITLE) == !!(bits & (4u << i)));
                    assert(!!(widget & DRAW_HOSTED) == !!(bits & (1u << i)));
                    assert(!!(widget & DRAW_BADGE) == (!(bits & (1u << i)) && !!(bits & 16)));
                    assert(!!(widget & DRAW_SECONDS) == (!i && !(bits & 1) && !!(bits & 256)));
                    unsigned pane = i ? SEARCH | DRAW_SEARCH : DOCK;
                    if (m == 4) pane |= DRAW_FAST;
                    else if (m == 3) pane |= DRAW_AERO;
                    else if (m == 2) pane |= DRAW_FROST;
                    else if (!lens) pane |= DRAW_FLAT;
                    else {
                        pane |= DRAW_LENS;
                        if (bits & 128) pane |= DRAW_CLIP;
                        if (lens == 2) pane |= DRAW_LAUNCHER;
                        else if (i && (bits & 32)) pane |= DRAW_FLAT;
                        else if (bits & 64) pane |= DRAW_ACCENT;
                    }
                    assert(out[5+i].op == pane);
                }
            }
    scene[0].alpha = 1;
    scene[0].flags = 4;
    scene[6].alpha = 0;
    assert(dial_frame(&v, scene, 9, out));
    assert(out[0].op == (PAGE_START | DRAW_SCALE) && out[0].page.alpha == -1);
    assert(!((int)out[6].op & DRAW_SEARCH));
    scene[0].flags = 2;
    assert(dial_frame(&v, scene, 9, out));
    assert(out[0].op == (PAGE_START | DRAW_ROTATE));
}

int main(void) {
    alignas(64) unsigned char addresses[128];
    for (int i = 0; i < 64; ++i) {
        int pad = dial_padding(addresses + i);
        assert(pad >= 0 && pad < 64 && !dial_padding(addresses + i + pad));
    }
    canvas();
    time_and_date();
    layout();
    pages();
    simple_icons();
    icons();
    styles();
    overlays();
    puts("Dial angles, date, captions, retained pages, poses, widgets and pane geometry passed.");
}
