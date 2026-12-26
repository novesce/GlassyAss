// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "prefsmodel.h"

enum pane_flags {
    PANE_CELL = 1, PANE_FOLDER = 2, PANE_SOURCE = 4, PANE_NAV = 8, PANE_RIM = 16
};
// Immutable from submission until the result is posted. Keep the original
// optical settings as a prefix so the worker consumes the same packet.
struct pane_sample {
    int optics[PREFS_OPTICS];
    int width, height, pad;
    float scale, density, backing;
    int post_blur, alpha;
    uint32_t tint;
};
enum { PANE_WORDS = 28 };
static_assert(sizeof(struct pane_sample) == PANE_WORDS * sizeof(int32_t));
bool pane_prepare(struct pane_sample *p, int width, int height, float density,
                  unsigned flags, uint32_t fill, int minimum);
