// SPDX-License-Identifier: GPL-3.0-only
#include "surface_plan.h"
#include "look.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void calendar(void) {
    float date[DIAL_DATE], data[DIAL_ICON], centers[MONTH_FLOATS];
    for (int offset = 0; offset < 7; ++offset)
        for (int days = 28; days <= 31; ++days)
            for (int today = 1; today <= days; ++today) {
                dial_date(200, 201, 300, offset, today, date);
                assert(month_layout(offset, days, 86.5f, 25, 31, centers));
                int n = surface_calendar(offset, days, 86.5f, 25, 31, date, data);
                assert(n == days + 7 && data[CALENDAR_RADIUS] == centers[MONTH_FLOATS - 1]);
                bool bold = true;
                for (int i = 0; i < n; ++i) {
                    assert(!memcmp(data + 3*i, centers + 2*i, 2*sizeof(float)));
                    int key = data[3*i + 2];
                    if (key < 0) { bold = false; key = -key; }
                    if (key == LK_TODAY) bold = true;
                    bool current = i == today + 6;
                    int column = i < 7 ? i : (i + offset) % 7;
                    assert(key == (current ? LK_TODAY : column >= 5 ? LK_WEEKEND : LK_DAY));
                    assert(bold == (i < 7 || current));
                }
                dial_icon_minute(10, 11, data);
                for (int s = 0; s < 60; ++s)
                    assert(data[1+s] == 66 + .1f*s && data[61+s] == s*6);
            }
}

static void pages(void) {
    struct dial_buffer f = {.scene = {{GRID_RUN, 0, 0, 0, 400, 800, -30, 1},
                                     {ICON, 0, 10, 10, 32, 32, 1, 0}}};
    struct dial_view v = {.width=400, .height=800, .density=2, .retained=true, .elapsed=-1};
    struct surface_view screen = {400, 800, 0, 2, false};
    struct surface_backdrop b = {400, 800, 100, 200, 0, 0, false, 1, 0};
    int id[2] = {-1,-1}, stamp[2] = {};
    float *meta = f.draw[MAX_COMMANDS-1].words;
    unsigned char *tags = (unsigned char *)(meta + CANVAS_PAGES);
    memset(tags, 0xff, 4);
    const int order[] = {0,1,2,3,2046,2047,2048,2049,2046,2047,0,1};
    for (unsigned i = 0; i < sizeof order / sizeof *order; ++i) {
        int page = order[i], k = page % 2;
        f.scene[0].slot = page;
        for (int t = 0; t < 124; ++t) {
            int s = t / 2 % 60;
            float angles[DIAL_ANGLES];
            dial_tick(361, s, angles);
            assert(dial_frame(&v, f.scene, 2, f.draw));
            assert(surface_batch(&f, 2, screen, angles) == 2);
            float *p = f.draw[0].words;
            int expected = page >= 2048 || id[k] != page || (stamp[k] >= 0 && stamp[k] != s)
                ? -1 : stamp[k] >= 0;
            assert(p[PAGE_NODE] == k && p[PAGE_HIT] == expected);
            if (expected == -1) {
                id[k] = page;
                stamp[k] = k ? s : -1;
                uint16_t tag = p[k ? PAGE_CLOCK_TAG : PAGE_STATIC_TAG];
                memcpy(tags + 2*k, &tag, 2);
            }
            assert(surface_folder(&f, 2, b, angles));
        }
    }
}

int main(void) {
    pages();
    calendar();
    puts("Retained page stamps, replay and calendar commands passed.");
}
