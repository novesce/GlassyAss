// SPDX-License-Identifier: GPL-3.0-only
#include "widgets.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

int main(void) {
    float dial[DIAL_FLOATS], month[MONTH_FLOATS], pose[3];
    for (int icon = 0; icon < 2; ++icon) {
        clock_dial(icon, dial);
        for (int i = 0; i < 240; i += 4) {
            float r = hypotf(dial[i], dial[i + 1]);
            float length = r - hypotf(dial[i + 2], dial[i + 3]);
            assert(fabsf(length - (icon ? (i < 48 ? .06f : .038f) : .07f)) < 1e-5f);
            assert(r >= .442f && r <= .951f);
        }
        assert(fabsf(dial[244] - (icon ? .28f : .73f)) < .001f);
        assert(fabsf(dial[244] + dial[263]) < .001f);
    }
    for (int offset = 0; offset < 7; ++offset) {
        for (int days = 28; days <= 31; ++days) {
            assert(month_layout(offset, days, 82, 25, 23, month));
            float radius = month[MONTH_FLOATS - 1];
            assert(radius > 0 && radius <= 30);
            for (int i = 0; i < days; ++i) {
                int at = 14 + i * 2;
                assert(month[at] == month[2 * ((offset + i) % 7)]);
                assert(month[at + 1] > month[1] && month[at + 1] < 457);
                if (i >= 7)
                    assert(month[at + 1] - month[at - 13] >= 2 * radius);
            }
        }
    }
    assert(!month_layout(7, 31, 82, 25, 23, month));
    assert(!month_layout(3, 32, 82, 25, 23, month));
    for (int i = -3; i < 150; ++i) {
        edit_pose(i, i < 0, -1, pose);
        assert(pose[0] == 0 && pose[1] == 0 && pose[2] == 0);
        edit_pose(i, i < 0, 0, pose);
        assert(pose[0] == 0 && pose[1] == (i < 0 ? 1.f : 1.2f) && pose[2] == (i < 0 ? -.4f : -1.5f));
        edit_pose(i, i < 0, INT64_MAX, pose);
        assert(fabsf(pose[0]) <= 1.2f && fabsf(pose[1]) <= 1.2f && fabsf(pose[2]) <= 1.5f);
    }
    puts("Clock faces, calendar alignment and edit animation passed.");
}
