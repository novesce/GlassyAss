// SPDX-License-Identifier: GPL-3.0-only
#include "control_edge.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>

int main(void) {
    int r[EDGE_SIZE];
    cc_edge(r, 1080, 2200, CC_TOP, -1, -1, 20, 19);
    assert(r[EDGE_X] == 824 && r[EDGE_Y] == 11 && r[EDGE_W] == 152 && r[EDGE_H] == 8);
    assert(r[EDGE_HIT_H] == 608 && r[EDGE_HIT_W] == 360 && r[EDGE_RADIUS] == 21);
    assert(r[EDGE_HIT_X] == 720 && r[EDGE_HIT_Y] == 0);
    cc_limit_overlay(r, CC_TOP, 38);
    assert(r[EDGE_HIT_H] == 38 && r[EDGE_HIT_Y] == 0);
    cc_edge(r, 720, 1428, CC_TOP, -1, -1, 20, 13);
    assert(r[EDGE_HIT_X] == 480 && r[EDGE_HIT_H] == 416);
    cc_limit_overlay(r, CC_TOP, 1);
    assert(r[EDGE_HIT_H] == r[EDGE_Y] + r[EDGE_H]);
    cc_edge(r, 2200, 1080, CC_TOP, 100, 100, 20, 19);
    assert(r[EDGE_HIT_H] == 360 && r[EDGE_Y] == 0 && r[EDGE_H] == 79 && r[EDGE_W] == 529);
    cc_edge(r, 2200, 1080, CC_BOTTOM, -1, -1, 20, 19);
    assert(r[EDGE_HIT_X] == 1840 && r[EDGE_HIT_Y] == 967);
    assert(r[EDGE_Y] - r[EDGE_HIT_Y] == 94);
    cc_edge(r, 1080, 2200, CC_RIGHT, -1, -1, 20, 19);
    assert(r[EDGE_HIT_X] == 967 && r[EDGE_HIT_Y] == 440);
    assert(r[EDGE_X] - r[EDGE_HIT_X] == 94);
    cc_edge(r, 1080, 2200, CC_LEFT, 100, 100, 20, 19);
    assert(r[EDGE_X] == 0 && r[EDGE_Y] == 440 && r[EDGE_W] == 79 && r[EDGE_H] == 529);
    for (int side = 1; side <= 4; ++side) {
        for (int w = 1; w <= 4096; w += 31)
            for (int v = -1; v <= 101; ++v) {
                int h = 4097 - w;
                cc_edge(r, w, h, side, v, v, v, 19);
                assert(r[EDGE_X] >= 0 && r[EDGE_Y] >= 0);
                assert(r[EDGE_W] >= 1 && r[EDGE_W] <= r[EDGE_HIT_W] && r[EDGE_HIT_W] <= w);
                assert(r[EDGE_H] >= 1 && r[EDGE_H] <= r[EDGE_HIT_H] && r[EDGE_HIT_H] <= h);
                assert(r[EDGE_X] + r[EDGE_W] <= w && r[EDGE_Y] + r[EDGE_H] <= h);
                int original[EDGE_SIZE];
                for (int i = 0; i < EDGE_SIZE; i++) original[i] = r[i];
                cc_limit_overlay(r, side, 38);
                assert(r[EDGE_HIT_W] <= original[EDGE_HIT_W] && r[EDGE_HIT_H] <= original[EDGE_HIT_H]);
                if (side == CC_TOP || side == CC_BOTTOM) {
                    assert(r[EDGE_HIT_W] == original[EDGE_HIT_W]);
                    assert(r[EDGE_HIT_H] <= 38 || r[EDGE_HIT_H] == r[EDGE_H]);
                } else {
                    assert(r[EDGE_HIT_H] == original[EDGE_HIT_H]);
                    assert(r[EDGE_HIT_W] <= 38 || r[EDGE_HIT_W] == r[EDGE_W]);
                }
                // The window stays inside the safe frame and contains the complete handle.
                int x = r[EDGE_HIT_X], y = r[EDGE_HIT_Y];
                assert(0 <= x && x <= r[EDGE_X] && x + r[EDGE_HIT_W] <= w);
                assert(0 <= y && y <= r[EDGE_Y] && y + r[EDGE_HIT_H] <= h);
                assert(r[EDGE_X] + r[EDGE_W] <= x + r[EDGE_HIT_W]);
                assert(r[EDGE_Y] + r[EDGE_H] <= y + r[EDGE_HIT_H]);
            }
    }
    assert(cc_alpha(31) == 79 && cc_alpha(110) == 255 && cc_alpha(-1) == 0);
    assert(cc_direction(CC_TOP, 1, 11, 8) == 0 && cc_direction(CC_TOP, 0, 19, 20) == 0);
    assert(cc_direction(CC_TOP, 9, 41, 12) == 1 && cc_direction(CC_TOP, 11, -41, 12) == -1);
    assert(cc_direction(CC_LEFT, 40, 1, 12) == 1 && cc_direction(CC_LEFT, 1, 40, 12) == -1);
    assert(cc_direction(CC_RIGHT, -40, 1, 12) == 1 && cc_direction(CC_BOTTOM, 2, -49, 12) == 1);
    assert(cc_direction(CC_RIGHT, -20, 0, 20) == 0 && cc_direction(CC_RIGHT, -21, 0, 20) == 1);
    assert(cc_direction(CC_RIGHT, 40, 1, 12) == -1 && cc_direction(CC_BOTTOM, 2, 49, 12) == -1);
    assert(cc_direction(CC_TOP, NAN, 44, 10) == -1);
    puts("Control Center: all four handles, safe bounds, opacity and gesture arbitration passed");
}
