// SPDX-License-Identifier: GPL-3.0-only
#include "surface_plan.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static_assert(REPLAY_HEADER == 7 && REPLAY_STRIDE == 3 && REPLAY_FLOATS == 7 + 191 * 3);
static_assert(MONTH_CELLS == 38 && MONTH_STRIDE == 3);

static void replay(void) {
    struct dial_buffer frame = {.scene = {
        {GRID_RUN, 0, 0, 0, 900, 1400, -210.5f, 2},
        {ICON, 0, -75, 200, 75, 75, 1, 0},
        {ICON, 1, -74.875f, 200, 75, 75, 1, 0},
        {DOCK, 0, 10, 1110, 800, 146, 1, 0},
        {CLOCK, OPEN_CLOCK, 200, -100, 301, 80, 1, 0},
        {MONTH, OPEN_MONTH, 502, 50, 250, 351, 1, 0},
        {ICON, 3, 25, 400, 101, 101, .5f, 0},
        {ICON, 4, 30, 500, 75, 75, 1, 0},
        {ICON, -1, 30, 600, 75, 75, 1, 0},
        {ICON, 1, 900, 0, 75, 75, 1, 0},
        {ICON, 1, 0, 1400, 75, 75, 1, 0},
        {ICON, 1, 10, 10, 0, 75, 1, 0},
        {MONTH, OPEN_MONTH, 100, -120, 120, 350, 1, 0}
    }};
    enum { count = 13 };
    struct dial_view dial = {.width = 900, .height = 1400, .density = 2.625f, .retained = true};
    assert(dial_frame(&dial, frame.scene, count, frame.draw));
    assert(frame.draw[2].app.x == 136); // retained, rounded to page-local coordinates
    struct dial_buffer before;
    memcpy(&before, &frame, sizeof frame);
    struct surface_backdrop v = {900, 1400, 213, 331, -.0591f, .09375f, false, 4, 0};
    float out[REPLAY_FLOATS];
    for (unsigned modes = 0; modes < 16; ++modes) {
        v.hosted = modes & 3;
        v.glass = modes & 4;
        v.sky_extra = modes & 8 ? .09375f : 0;
        int end = surface_replay(&frame, count, v, out);
        float extra = v.sky_extra * 1400 * .5f;
        float bounds[] = {213.f / 900, 331.f / 1400, v.glass && !v.sky_extra,
            v.sky_extra ? v.sky_left * 900 : 0, v.sky_extra ? -extra : 0,
            v.sky_extra ? (1 + v.sky_left + v.sky_extra) * 900 : 900, 1400 + extra};
        assert(!memcmp(bounds, out, sizeof bounds));
        int n = REPLAY_HEADER;
        const int visible[] = {2, 4, 5, 6};
        for (int j = 0; j < 4; ++j) {
            int i = visible[j];
            if ((i == 4 && (v.hosted & 1)) || (i == 5 && (v.hosted & 2))) continue;
            const struct command *c = frame.scene + i;
            assert(out[n] == c->kind && out[n + 1] == i);
            assert(out[n + 2] == (c->kind == ICON ? c->x - frame.draw[i].app.x : fminf(c->w, c->h)));
            n += REPLAY_STRIDE;
        }
        assert(end == n);
    }
    assert(!memcmp(&before, &frame, sizeof frame));
    assert(surface_replay(&frame, 0, v, out) == REPLAY_HEADER);
    assert(!surface_replay(&frame, -1, v, out));
    assert(!surface_replay(&frame, MAX_COMMANDS, v, out));
    for (int i = 0; i < MAX_COMMANDS - 1; i++) {
        frame.scene[i] = (struct command){ICON, 1, 10, 20, 45, 45, 1, 0};
        frame.draw[i].app.x = i;
    }
    assert(surface_replay(&frame, MAX_COMMANDS - 1, v, out) == REPLAY_FLOATS);
    assert(out[REPLAY_FLOATS - 1] == 10 - (MAX_COMMANDS - 2));
    v.backdrop_width = 0;
    assert(!surface_replay(&frame, 1, v, out));
}

static void dials(void) {
    float marks[DIAL_FLOATS], out[DIAL_PLAN_FLOATS];
    for (int icon = 0; icon <= 1; ++icon) {
        clock_dial(icon, marks);
        int end = surface_dial(icon, out);
        assert(end == 243 + (icon ? 4 : 12) * 3);
        assert(!memcmp(out, marks, 240 * sizeof(float)));
        assert(out[240] == (icon ? .013f : .018f));
        assert(out[241] == (icon ? .008f : .018f));
        for (int i = 1; i <= 1024; ++i) {
            float scale = i * .375f;
            assert(out[242] * scale / 64.f == (icon ? .139f : .22f) * scale / 64.f);
        }
        int step = icon ? 3 : 1, at = 243;
        for (int i = step; i <= 12; i += step, at += 3) {
            assert(out[at] == i);
            assert(!memcmp(out + at + 1, marks + 240 + (i - 1) * 2, 2 * sizeof(float)));
        }
        assert(at == end);
    }
}

static void dial_render(void) {
    float centers[DIAL_CENTERS], raw[DIAL_PLAN_FLOATS], plan[DIAL_RENDER_FLOATS];
    for (int i = 0; i < 12; ++i) {
        centers[2*i] = i < 9 ? 17.5f + i : 34.f;
        centers[2*i+1] = -23.5f + i * .5f;
    }
    for (int icon = 0; icon <= 1; ++icon) {
        int end = surface_dial(icon, raw);
        int used = surface_dial_render(icon, centers, plan);
        assert(used == end + (icon ? 240 : 0));
        assert(!memcmp(raw, plan, (DIAL_MARKS + 2) * sizeof(float)));
        // Compare screen coordinates to the old per-digit transform for
        // fractional folder, adaptive icon and full widget sizes.
        for (int at = DIAL_DIGITS; at < end; at += DIGIT_STRIDE) {
            assert(plan[at] == raw[at] + 6);
            int k = 2 * ((int)raw[at] - 1);
            for (int axis = 0; axis < 2; ++axis)
                for (int s = 1; s <= 2048; ++s) {
                    float scale = s * .375f, origin = axis ? 1081.75f : -27.5f;
                    float before = origin + raw[at + 1 + axis] * scale
                        - centers[k + axis] * (raw[DIAL_MARKS + 2] * scale / 64.f);
                    float after = origin + plan[at + 1 + axis] * (scale * plan[DIAL_MARKS + 2]);
                    assert(fabsf(before - after) < .0005f);
                }
        }
        if (!icon) continue;
        assert(end == DIAL_ICON_END && used == DIAL_RENDER_FLOATS);
        for (int tick = 0; tick < 60; ++tick) {
            const float *line = plan + end + tick * 4;
            double angle = tick * 6 * M_PI / 180;
            assert(fabs(line[0] + .066 * sin(angle)) < 1e-7);
            assert(fabs(line[1] - .066 * cos(angle)) < 1e-7);
            assert(fabs(line[2] - .388 * sin(angle)) < 1e-7);
            assert(fabs(line[3] + .388 * cos(angle)) < 1e-7);
        }
    }
}

static void calendar(void) {
    const int32_t ink = 0xff101112, weekend = 0x7fe1a320, highlight = 0xffffffff;
    struct surface_month m;
    float date[DIAL_DATE], centers[MONTH_FLOATS];
    for (int offset = 0; offset < 7; ++offset)
        for (int days = 28; days <= 31; ++days) {
            assert(month_layout(offset, days, 84.5f, 27, 29, centers));
            for (int today = 1; today <= days; ++today) {
                dial_date(200, 150, 350, offset, today, date);
                int n = surface_month(offset, days, 84.5f, 27, 29, date, ink, weekend, highlight, &m);
                assert(n == 7 + days);
                for (int i = 0; i < n; ++i) {
                    int column = i < 7 ? i : (i + offset) % 7;
                    bool current = i == today + 6;
                    assert(m.colors[i] == (current ? highlight : column >= 5 ? weekend : ink));
                    assert(!memcmp(m.cells + 3*i, centers + 2*i, 2 * sizeof(float)));
                    assert(m.cells[3*i + 2] == (current ? centers[MONTH_FLOATS - 1] : 0));
                }
            }
        }
    assert(!surface_month(1, 32, 80, 27, 29, date, ink, weekend, highlight, &m));
    assert(!surface_month(1, 30, 400, 27, 29, date, ink, weekend, highlight, &m));
}

static void icons(void) {
    float out[ICON_CROP_WORDS];
    assert(!surface_icon((struct icon_fit){}, 48, out));
    assert(!surface_icon((struct icon_fit){1, 1, 49, 13, true}, 48, out));
    for (int edge = 1; edge <= 4096; ++edge) {
        for (int fill = 0; fill <= 1; ++fill) {
            int x = edge / 7, y = edge / 3;
            int w = edge - x, h = edge - y;
            assert(surface_icon((struct icon_fit){x, y, edge, edge, fill}, edge, out));
            float scale = (fill ? edge : .73f * edge) / w;
            float l = (edge - scale * w) * .5f, t = (edge - scale * h) * .5f;
            float expected[] = {x, y, edge, edge, l, t, edge - l, edge - t};
            assert(!memcmp(out, expected, sizeof out));
            assert(surface_icon((struct icon_fit){y, x, edge, edge, fill}, edge, out));
            assert(out[4] == t && out[5] == l && out[6] == edge - t && out[7] == edge - l);
        }
    }
}

// Read the shared dial exactly as the Canvas binding does. Both the
// numeral runs and the second endpoints must remain bit-identical.
static void faces(void) {
    static_assert(FACE_ICON == 279 && FACE_SECONDS == 534 && FACE_HANDS == 774 && FACE_CAP == 782);
    float centers[DIAL_CENTERS], combined[FACE_WORDS], original[DIAL_RENDER_FLOATS];
    for (int i = 0; i < DIAL_CENTERS; ++i) centers[i] = (i - 11) * 2.5f;
    surface_faces(centers, combined);
    int end = surface_dial_render(false, centers, original);
    assert(end == FACE_ICON && !memcmp(original, combined, end * sizeof(float)));
    end = surface_dial_render(true, centers, original);
    assert(FACE_ICON + end == FACE_HANDS && !memcmp(original, combined + FACE_ICON, end * sizeof(float)));
    float strokes[] = {.011f, -.066f, .044f, -.244f, .011f, -.066f, .044f, -.344f,
                       .0275f, .011f, .0165f};
    assert(sizeof strokes == (FACE_WORDS - FACE_HANDS) * sizeof(float));
    assert(!memcmp(strokes, combined + FACE_HANDS, sizeof strokes));
}

static void live_icons(void) {
    static_assert(DIAL_ICON - DIAL_ORIGINS == 117 && DIAL_SWEEP == 61);
    float data[DIAL_ICON] = {}, full[DIAL_ICON];
    for (int h = 0; h < 12; ++h) for (int m = 0; m < 60; ++m) {
        int time = dial_icon_minute(h, m, full);
        float metrics[] = {m + .5f, -h - .5f, m * .5f, -h * 5.f};
        memcpy(data + 117, metrics, sizeof metrics);
        float expected[] = {128 + -metrics[0], 58 + -metrics[1], 130 + -metrics[2], 151 + -metrics[3]};
        // A wallpaper with no visible calendar never emits a month. When
        // visible, even the longest month must leave the metrics untouched.
        if (m & 1) {
            float date[DIAL_DATE];
            dial_date(120, 183, 410, 3, 31, date);
            assert(surface_calendar(3, 31, 87, 20, 31, date, data) == 38);
        }
        assert(dial_live(h, m, data + 117, data) == time);
        assert(!memcmp(data, full, 61 * sizeof(float)));
        assert(!memcmp(data + 61, expected, sizeof expected));
        assert(dial_live(h, (m+1)%60, nullptr, data) == h*60+(m+1)%60);
        assert(!memcmp(data + 61, expected, sizeof expected));
    }
}

int main(void) {
    faces();
    live_icons();
    icons();
    replay();
    dials();
    dial_render();
    calendar();
    puts("Surface folder replay, dial and calendar plans passed");
}
