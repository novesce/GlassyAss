// SPDX-License-Identifier: GPL-3.0-only
#include "control_edge.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>

int main(void) {
    int r[EDGE_SIZE];
    cc_edge(r, 1080, 2200, CC_TOP, -1, -1, 20, 19);
    assert(r[EDGE_X] == 720 && r[EDGE_Y] == 0 && r[EDGE_W] == 360 && r[EDGE_H] == 19);
    assert(r[EDGE_HIT_H] == 113 && r[EDGE_HIT_W] == 360 && r[EDGE_RADIUS] == 21);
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
            }
    }
    assert(cc_alpha(31) == 79 && cc_alpha(110) == 255 && cc_alpha(-1) == 0);
    assert(cc_direction(CC_TOP, 1, 11, 8) == 0 && cc_direction(CC_TOP, 0, 19, 20) == 0);
    assert(cc_direction(CC_TOP, 9, 41, 12) == 1 && cc_direction(CC_TOP, 11, -41, 12) == -1);
    assert(cc_direction(CC_LEFT, 40, 1, 12) == 1 && cc_direction(CC_LEFT, 1, 40, 12) == -1);
    assert(cc_direction(CC_RIGHT, -40, 1, 12) == 1 && cc_direction(CC_BOTTOM, 2, -49, 12) == 1);
    assert(cc_direction(CC_TOP, NAN, 44, 10) == -1);
    puts("Control Center: all four handles, safe bounds, opacity and gesture arbitration passed");
}
