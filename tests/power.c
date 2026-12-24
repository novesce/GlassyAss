// SPDX-License-Identifier: GPL-3.0-only
#include "power.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    for (unsigned mask = 0; mask < 8; ++mask) {
        struct work_budget b = work_budget(mask);
        assert(b.parallel == (mask == 0));
        assert(b.prefetch == (mask ? 0u : 4194304u));
        assert(b.spare == ((mask & OFFSCREEN) ? 0u : (mask & LOW_MEMORY) ? 524288u : 3145728u));
    }
    puts("Heat, visibility and low-memory policies passed");
}
