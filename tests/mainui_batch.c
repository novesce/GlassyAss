// SPDX-License-Identifier: GPL-3.0-only
#include "home.h"
#include "roles.h"
#include "launch_shell.h"
#include <assert.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void inventory(void) {
    struct role_info rows[12] = {};
    int fields[12 * ROLE_FIELDS];
    for (int i = 0; i < 12; ++i) {
        rows[i] = role_classify(i % 2 ? "com.android.deskclock" : "com.android.calendar", "", nullptr);
        rows[i].theme = i % 3;
        if (!(i % 4)) rows[i].period = 0;
        if (i >= 3) {
            struct role_columns c = role_columns(i - 3);
            assert(c.id == (i-3)*3 && c.label == c.id + 1 && c.icon == c.id + 2);
        }
    }
    for (int mask = 0; mask < 512; ++mask) {
        role_fields(rows, 12, 9, mask, fields);
        for (int i = 0; i < 12; ++i) {
            int *row = fields + 4*i;
            assert(row[0] == rows[i].placement.style);
            assert(!!(row[1] & 1) == role_preload(rows+i));
            assert(!!(row[1] & 2) == (i >= 3 && (mask & (1 << (i-3)))));
            assert(row[2] == (i % 3 ? row[0] : 0) && row[3] == i % 3);
            for (int lite = 0; lite < 2; ++lite) {
                int period = rows[i].period;
                if (period > 0 && lite && period < 60000) period = 60000;
                assert(((row[1] >> (lite ? 4 : 2)) & 3) ==
                       (!period ? 0 : period == 60000 ? 2 : 1));
            }
        }
    }
    int both[] = {2, 2, 4, 0, 2, 3, -2, 1, -1};
    role_folders(both, 9);
    assert(both[6] == 2 && both[7] == 1 && both[8] == 4);
    int games[] = {0, 2, 1, 0, -2};
    role_folders(games, 5);
    assert(games[4] == 1);
}

static void options(void) {
    float densities[] = {.5f, 1, 1.125f, 2.625f, 3.5f, 4};
    for (unsigned i = 0; i < sizeof densities / sizeof *densities; ++i) {
        int data[HOME_CONTROLS];
        home_controls(densities[i], data);
        for (int n = 0; n < 76; ++n)
            assert(data[n] == (int)floor((double)(n * densities[i]) + .5));
        for (int size = 0; size < 36; ++size) {
            int bold = data[76 + size];
            float spacing = size >= 19 ? -.015f : .008f;
            assert(bold == (size >= 19) && !memcmp(&spacing, data+112+bold, sizeof spacing));
        }
    }
    for (int percent = 65; percent <= 135; ++percent)
        for (int columns = -1; columns <= 8; ++columns)
            for (int palette = -1; palette <= 9; ++palette) {
                int raw[LA_COUNT], rows[HOME_OPTIONS];
                launch_appearance(percent, columns, raw);
                home_options(raw, palette, rows);
                for (int j = 0; j < 14; ++j) {
                    int i = j % 5;
                    int value = j < 5 ? i : j < 10 ? 80 + 10*i : i ? i+3 : 0;
                    int selected = j < 5 ? palette : j < 10 ? percent/10-8 : columns ? columns-3 : 0;
                    assert(rows[j] == (i == selected ? ~value : value));
                }
            }
}

int main(void) {
    inventory();
    options();
    for (int pos = -1; pos < 10; ++pos)
        for (int pins = -1; pins <= 14; ++pins)
            for (int preserve = 0; preserve < 2; ++preserve) {
                int data[HOME_SAVE_WORDS];
                home_save(10, pins, preserve, pos, 4, data);
                int size = pos < 0 ? 10 : 13;
                assert(data[0] == (pos < 0 ? -1 : pins > pos + 1 ? pins : pos + 1));
                assert(data[1] == (pins < size ? pins : size) && data[2] == !preserve);
            }
    puts("Home role, tile, menu, save and appearance plans passed");
}
