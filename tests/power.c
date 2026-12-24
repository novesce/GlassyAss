// SPDX-License-Identifier: GPL-3.0-only
#include "power.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    for (unsigned mask = 0; mask < 8; ++mask) {
        struct work_budget b = work_budget(mask);
        assert(b.parallel == (mask == 0));
        assert(slide_layers(b, 720, 1560, 650, 400) == (mask ? 0 : CACHE_HOME + 4));
        assert(slide_layers(b, 1080, 2340, 960, 550) == (mask ? 0 : 2));
        assert(slide_layers(b, 1, 1, 1, 0) == 0);
        assert(slide_layers(b, INT32_MAX, INT32_MAX, INT32_MAX, INT32_MAX) == 0);
        assert(slide_layers(b, 1, INT32_MAX, 1, 1) == (mask ? 0 : CACHE_HOME - 1));
        assert(b.prefetch == (mask ? 0u : 4194304u));
        assert(b.spare == ((mask & OFFSCREEN) ? 0u : (mask & LOW_MEMORY) ? 524288u : 3145728u));
    }
    puts("Heat, visibility and low-memory policies passed");
}
