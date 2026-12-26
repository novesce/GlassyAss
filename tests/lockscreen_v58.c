// SPDX-License-Identifier: GPL-3.0-only
#include "lock_plan.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

// The Java picker scanned this priority list against an already unique,
// visible package list and then appended the remaining unlocked packages.
static const char *const ids[] = {
    "com.facebook.katana", "com.facebook.orca", "com.instagram.android",
    "org.telegram.messenger", "com.whatsapp", "com.zing.zalo",
    "com.zhiliaoapp.musically", "com.ss.android.ugc.trill", "com.google.android.apps.photos",
    "com.google.android.apps.messaging", "com.snapchat.android", "com.viber.voip",
    "jp.naver.line.android", "com.twitter.android", "com.discord", "com.google.android.gm",
    "com.discord.beta", "COM.WHATSAPP", "ordinary", "com.google.android.apps.messaging.extra"
};
enum { N = sizeof ids / sizeof *ids };

static void check(int count, unsigned mask, bool picker, bool locked, bool category) {
    int8_t state[N];
    int32_t order[N], expected[N];
    bool required[N], excluded[N], added[N] = {};
    const char *apps[N];
    int total = 0, shown = 0, split = 0;
    for (int i = 0; i < count; ++i) {
        apps[i] = ids[(i * 7 + mask % N) % N];
        required[i] = (mask >> i) & 1;
        excluded[i] = !picker && category && i % 3 != 0;
        total += required[i];
        state[i] = (required[i] ? LOCK_REQUIRED : 0) | (excluded[i] ? LOCK_EXCLUDED : 0);
        if (picker && !required[i]) state[i] |= lock_priority(apps[i]);
    }
    if (picker) {
        for (int p = 0; p < 16 && shown < 4; ++p)
            for (int i = 0; i < count; ++i)
                if (!required[i] && !strcmp(ids[p], apps[i])) {
                    expected[shown++] = i;
                    added[i] = true;
                }
        split = shown;
    }
    for (int i = 0; i < count; ++i)
        if (picker ? !required[i] && !added[i] : required[i] == locked && !excluded[i])
            expected[shown++] = i;

    struct lock_group group = lock_group_rows(state, order, count, picker, locked);
    assert(group.protected_count == total && group.shown == shown);
    assert(group.selected == (split > 3 ? 3 : split));
    for (int i = 0; i < shown; ++i) {
        assert(order[i] == expected[i]);
        bool first = !i || i == split, last = i + 1 == shown || i + 1 == split;
        int key = first + 2 * last + 4 * (picker && first) + 8 * (i < split) + 16 * !!i;
        assert(state[i] == key + 32 * (i < split && i < 3));
    }

    int32_t targets[N];
    int n = 0;
    for (int i = 0; i < shown; ++i) {
        if ((mask >> i) & 1) state[i] ^= LOCK_CHECKED;
        n += !!(state[i] & LOCK_CHECKED);
    }
    assert(lock_targets(targets, shown, order, state, shown, true) == (shown > 0));
    assert(!memcmp(targets, expected, shown * sizeof *targets));
    assert(lock_targets(targets, n, order, state, shown, false) == (n > 0));
    for (int i = 0, j = 0; i < shown; ++i)
        if (state[i] & LOCK_CHECKED) assert(targets[j++] == expected[i]);
    assert(!lock_targets(targets, n + 1, order, state, shown, false));
    assert(!lock_targets(targets, n - 1, order, state, shown, false));
}

int main(void) {
    for (int i = 0; i < N; ++i)
        assert(lock_priority(ids[i]) == (i < 16 ? (i + 1) * LOCK_PRIORITY_STEP : 0));
    for (int n = 0; n <= N; ++n)
        for (unsigned mask = 0; mask < 1024; ++mask) {
            unsigned bits = mask * 0x9e3779b9u;
            check(n, bits, true, true, false);
            check(n, ~0u, true, false, false);
            for (int mode = 0; mode < 4; ++mode)
                check(n, bits, false, mode & 1, mode & 2);
        }
    puts("Lock-screen grouping, header geometry, checked rows and confirmation targets passed");
}
