// SPDX-License-Identifier: GPL-3.0-only
#include "control_edit.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void editing(void) {
    int32_t data[CONTROL_SLOTS] = {0};
    for (int i = 0; i < CONTROL_SLOTS; ++i)
        assert(control_change(data, i, CONTROL_SET, i, i + 20) == i + 1);
    assert(control_change(data, 12, CONTROL_SET, 12, 99) == -1);
    assert(control_change(data, 12, CONTROL_SET, 5, 20) == -1);
    assert(data[5] == 25);
    assert(control_change(data, 12, CONTROL_SET, 5, 99) == 12 && data[5] == 99);
    assert(control_change(data, 12, CONTROL_SWAP, 5, 0) == 12);
    assert(data[0] == 99 && data[5] == 20);
    assert(control_change(data, 12, CONTROL_REMOVE, 0, 0) == 11);
    assert(data[0] == 21 && data[4] == 20 && data[10] == 31);
    assert(control_change(data, 11, CONTROL_SWAP, 0, 11) == -1);
    assert(control_change(data, 11, CONTROL_SET, -1, 0) == -1);
    for (int n = 11; n > 0; --n)
        assert(control_change(data, n, CONTROL_REMOVE, n - 1, 0) == n - 1);
    assert(control_change(data, 0, CONTROL_REMOVE, 0, 0) == -1);
    assert(control_change(data, 0, CONTROL_SET, 0, 0) == 1);
}

static void geometry(void) {
    struct control_edit_grid g = control_edit_grid(400, 900, 400, false, 60, 44, 16);
    assert(g.small == 72 && g.large == 160 && g.gap == 16);
    assert(g.left == 32 && g.top == 148 && g.tiles == 500 && g.add == 764 && g.height == 808);
    g = control_edit_grid(400, 650, 400, false, 60, 44, 16);
    assert(g.height <= 650 && g.small < 72);
    g = control_edit_grid(900, 1220, 900, true, 60, 44, 16);
    assert(g.small == 78 && g.large == 174);
    for (int width = 240; width <= 1600; width += 7) {
        g = control_edit_grid(width, width * 2, width, false, 60, 44, 16);
        assert(g.left >= 0 && g.top >= 60 && g.left + 4*g.small + 3*g.gap <= width);
        assert(g.tiles == g.top + 2*(g.large + g.gap));
        assert(g.add == g.tiles + 3*g.small + 2*g.gap + 16);
    }
}

int main(void) {
    editing();
    geometry();
    puts("control_edit tests passed");
}
