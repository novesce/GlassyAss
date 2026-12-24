// SPDX-License-Identifier: GPL-3.0-only
#ifndef GLASSYASS_CONTROL_SETTINGS_H
#define GLASSYASS_CONTROL_SETTINGS_H

#include <stdbool.h>
#include <stdint.h>

struct control_switch {
    uint32_t track;
    float progress, left, top, right, bottom;
};

// Fraction is the eased ValueAnimator time. Start is the previous physical
// sample, so a second tap can reverse an unfinished slide without a jump.
struct control_switch control_switch_frame(int width, int height, float density,
                                           bool dark, bool rtl, float start, bool on, float fraction);

#endif
