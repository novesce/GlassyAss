// SPDX-License-Identifier: GPL-3.0-only
#include "home.h"
#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

// Home.rank classifies Android activities independently of the active screen.
// Table entries are row-major slots left after reserving both 2x2 widgets.
int workspace_slot(int kind, int columns, int dock) {
    enum { unused = 48 };
    static const int tablet[] = {2, 3, 4, 1, 8, 5, 6, 10, 14, 13, 12, 15, 0, 16, 17, 18, 7, 11, 9, unused};
    static const int fold[] = {0, 1, 2, 5, 7, 4, 3, 9, 10, 11, 12, 13, 14, 16, 17, 18, 6, unused, 15, 8};
    if (kind < 0 || kind >= 20)
        return unused;
    if (columns == 5)
        return dock + tablet[kind];
    if (columns >= 6)
        return dock + fold[kind];
    return kind < 16 ? dock + kind : unused;
}

enum { RESERVATIONS = 36 };
// At most one winner per reserved cell. A lower score wins within that cell.
// Each lower-priority app remains eligible for a vacant slot or later page.
// Input order is the locale-sorted Android activity inventory.
void workspace_order(const int *codes, int count, int *out) {
    int slots[RESERVATIONS];
    for (int i = 0; i < RESERVATIONS; i++)
        slots[i] = -1;
    for (int i = 0; i < count; i++) {
        int cell = codes[i] / 100;
        if (cell < 0 || cell >= RESERVATIONS)
            continue;
        if (slots[cell] < 0 || codes[i] < codes[slots[cell]])
            slots[cell] = i;
    }
    int spare = 0, n = 0;
    for (int i = 0; i < RESERVATIONS && n < count; i++) {
        int choice = slots[i];
        if (choice < 0) {
            while (spare < count) {
                int hint = codes[spare] / 100;
                if (hint < 0 || hint >= RESERVATIONS || slots[hint] != spare)
                    break;
                spare++;
            }
            if (spare == count)
                continue;
            choice = spare++;
        }
        out[n++] = choice;
    }
    while (spare < count) {
        int hint = codes[spare] / 100;
        if (hint < 0 || hint >= RESERVATIONS || slots[hint] != spare)
            out[n++] = spare;
        spare++;
    }
}

// Priority within the Google folder follows the original four-column profile.
int google_rank(const char *name) {
    static const char *const apps[] = {"com.google.android.googlequicksearchbox",
                                       "com.google.android.gm",
                                       "com.google.android.youtube",
                                       "com.google.android.apps.docs",
                                       "com.google.android.talk",
                                       "com.google.android.apps.photos",
                                       "com.google.android.videos",
                                       "com.google.android.apps.maps"};
    for (size_t i = 0; i < sizeof apps / sizeof *apps; i++)
        if (!strcmp(name, apps[i]))
            return (int)i;
    return -1;
}

double calculate(double x, double y, int op) {
    switch (op) {
    case '+':
        return x + y;
    case '-':
        return x - y;
    case '*':
        return x * y;
    case '/':
        return y == 0 ? NAN : x / y;
    default:
        return y;
    }
}
