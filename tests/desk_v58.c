// SPDX-License-Identifier: GPL-3.0-only
#include "home.h"
#include "roles.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

struct activity { const char *package, *name; };
static unsigned comparisons;
static bool hash_alias(void *context, int row, unsigned *hash) {
    struct activity *apps = context;
    for (const char *p = apps[row].name; *p; ++p) *hash = 31u * *hash + *p;
    return true;
}
static enum role_match compare(void *context, int row, int previous) {
    comparisons++;
    struct activity *apps = context;
    if (strcmp(apps[row].package, apps[previous].package)) return DIFFERENT_PACKAGE;
    return strcmp(apps[row].name, apps[previous].name) ? ACTIVITY_ALIAS : SAME_COMPONENT;
}

static void inventory(void) {
    // Aa and BB collide in the package hash. Empty rows represent skipped activities.
    struct activity apps[] = {
        {"Aa", "Main"}, {"BB", "Main"}, {}, {"Aa", "Alias"}, {"BB", "Main"},
        {"Aa", "Main"}, {"Aa", "Alias"}, {"aa", "Main"}, {"BB", "Alias"},
        {"Aa", "com.example.application.very.long.activity.A"},
        {"Aa", "com.example.application.very.long.activity.B"}
    };
    enum { N = sizeof apps / sizeof *apps };
    int scratch[ROLE_FIELDS * N] = {};
    for (int i = 0; i < N; ++i) {
        if (!apps[i].package) continue;
        int owner = i;
        bool duplicate = false;
        for (int j = 0; j < i; ++j) {
            if (!apps[j].package || strcmp(apps[j].package, apps[i].package)) continue;
            if (owner == i) owner = j;
            if (!strcmp(apps[j].name, apps[i].name)) duplicate = true;
        }
        unsigned tag = role_inventory(scratch, N, i, apps[i].package, compare, hash_alias, apps);
        assert(tag == ((unsigned)(owner + 1) << 8 | (duplicate ? 64 : 0)));
    }
}

static void folders(void) {
    const char *packages[] = {"com.google.android.gm", "com.google.android.youtube",
        "com.google.android.apps.photos", "com.android.gallery", "com.android.camera",
        "com.android.email", "games", "another", "com.android.dialer"};
    enum { N = sizeof packages / sizeof *packages };
    struct role_placement plain[N], packed[N];
    uint8_t games[N];
    int original[N + 4], stream[N + 4];
    for (int i = 0; i < N; ++i) plain[i] = role_classify(packages[i], "Main", nullptr).placement;
    for (int mask = 0; mask < 1 << N; ++mask) {
        for (int i = 0; i < N; ++i) {
            games[i] = (mask >> i) & 1;
            packed[i] = plain[i];
            if (games[i]) packed[i].priority |= 128;
        }
        for (int n = 0; n <= N; ++n)
            for (int dock = 4; dock <= 6; ++dock) {
                int length = roles_layout(plain, games, n, dock, dock, original);
                assert(role_stream(packed, n, dock, dock, stream) == length);
                assert(stream[0] == original[0] && stream[1] == original[1]);
                int at = 2;
                for (int j = 2 + original[0] + original[1]; j < length; ++j) {
                    int index = original[j];
                    assert(stream[at++] == index);
                    if (index >= 0) continue;
                    int start = index == -1 ? 2 : 2 + original[0];
                    for (int k = 0; k < original[~index]; ++k)
                        assert(stream[at++] == original[start + k]);
                }
                assert(at == length);
            }
    }
}

int main(void) {
    inventory();
    enum { MANY = 128 };
    struct activity aliases[MANY];
    int scratch[ROLE_FIELDS * MANY] = {};
    char names[MANY][24];
    comparisons = 0;
    for (int i = 0; i < MANY; ++i) {
        snprintf(names[i], sizeof names[i], "Alias%d", i);
        aliases[i] = (struct activity){"one.package", names[i]};
        assert(role_inventory(scratch, MANY, i, aliases[i].package, compare, hash_alias, aliases)
                == 1u << ROLE_PACKAGE_SHIFT);
    }
    assert(comparisons == MANY - 1);
    folders();
    const struct { const char *key; int off, on; } rules[] = {
        {"movingWallpaper", 1, 1}, {"widgets", 10, 14}, {"blur", 8, 8}, {"recents", 16, 0},
        {"suggest", 32, 0}, {"icons", 64, 64}, {"labels", 136, 136}, {"reduced", 256, 256},
        {"flexible", 0, 0}, {"arrange", 0, 0}, {"unknown", 0, 0}
    };
    for (unsigned i = 0; i < sizeof rules / sizeof *rules; ++i) {
        assert(home_switch(rules[i].key, false) == rules[i].off);
        assert(home_switch(rules[i].key, true) == rules[i].on);
    }
    puts("Home inventory, folder stream and setting effects passed");
}
