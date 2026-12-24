// SPDX-License-Identifier: GPL-3.0-only
#ifndef GLASSYASS_TOGGLE_H
#define GLASSYASS_TOGGLE_H

#include <stdbool.h>
#include <stdint.h>

enum { TOGGLE_COLORS = 256, TOGGLE_DURATION_MS = 172 };

// Packed Android ARGB colors, shared by all switches of one theme.
void toggle_track(bool dark, int32_t colors[TOGGLE_COLORS]);

struct toggle_frame {
    float position;
    double velocity;
    float knob;
    int index;
};

// Sample from the position and velocity at the beginning of this animation.
struct toggle_frame toggle_sample(float start, double velocity, bool on, float fraction);

#endif
