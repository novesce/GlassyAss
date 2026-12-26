// SPDX-License-Identifier: GPL-3.0-only
#include "power.h"
#include <assert.h>
#include <stdio.h>

// Reference the Java field values and actions, including choice changes
// that leave the effective renderer unchanged.
static void selections(void) {
    const int choices[] = {INT32_MIN, -1, 0, 1, 2, 3, 4, 5, INT32_MAX};
    const int heaps[] = {-1, 0, 1, 64, 65};
    for (int automatic = FULL; automatic <= FAST; ++automatic)
    for (int bits = 0; bits < 4; ++bits)
    for (unsigned h = 0; h < sizeof heaps / sizeof *heaps; ++h)
    for (unsigned i = 0; i < sizeof choices / sizeof *choices; ++i) {
        bool low = bits & 1, emulator = bits & 2;
        int selected = choices[i], heap = heaps[h];
        int choice = selected >= 0 && selected <= FAST ? selected : 0;
        int mode = choice ? choice : automatic;
        bool tiny = automatic == FAST || (heap > 0 && heap <= 64);
        bool legacy = !choice && automatic == FAST;
        bool probe = !legacy && (emulator || automatic != FULL);
        int profile = power_profile(automatic, heap, low, emulator, selected);
        assert((profile & 7) == automatic && !!(profile & 8) == tiny);
        assert(!!(profile & 64) == probe);
        int plan = power_selection(profile, selected, 0);
        bool limited = low || automatic >= AERO || mode != FULL;
        assert(plan == (choice | mode << 3 | limited << 6 | legacy << 7));

        for (int state = 0; state < 8; ++state) {
            int boot = state & 1 ? (state & 4 ? 0 : INT32_MAX) : -1;
            bool same = probe && boot >= 0 && (state & 2);
            assert(power_probe_needed(profile, plan, same) == (probe && !same));
            bool software = probe && !same && (state & 4);
            int result = power_driver(plan, same, software, boot);
            assert(!!(result & 256) == (legacy || same || software));
            assert(!!(result & 512) == (software && boot >= 0));

            bool hot = state & 1, hidden = state & 2;
            int api = state & 4 ? 29 : 28;
            struct power_policy p = power_policy(result, hot, hidden, api);
            assert(p.flags == (unsigned)(limited | hot << 1 | hidden << 2));
            assert(!!(p.permits & 1) == (!hot && !hidden));
            assert(!!(p.permits & 2) == (!limited && !hot && !hidden));
            assert(!!(p.permits & 4) == (!limited && api >= 29));
        }
        for (int saved = 0; saved <= FAST; ++saved) {
            int before = saved ? saved : automatic;
            int previous = render_plan(saved, automatic, low) | RENDER_DIRECT | RENDER_REFRESH;
            int next = power_selection(profile, selected, previous);
            if (selected == saved) {
                assert(!next);
                continue;
            }
            assert(power_probe_needed(profile, next, false) == probe);
            bool layout = !legacy && before != mode;
            bool refresh = mode == FAST || before == FAST || (tiny && (mode == FULL || before == FULL));
            assert(next == (plan | layout << 10 | (layout && refresh) << 11));
        }
    }
}

int main(void) {
    selections();
    puts("Power profile, probe, renderer transitions and resource flags passed");
}
