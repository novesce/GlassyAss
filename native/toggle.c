// SPDX-License-Identifier: GPL-3.0-only
#include "toggle.h"
#include <math.h>

static double cube(double x) {
    return x * x * x;
}

static uint32_t srgb(double x) {
    double c = x <= .0031308 ? 12.92 * x : 1.055 * pow(x, 1 / 2.4) - .055;
    return (uint32_t)lround(255 * fmax(0, fmin(1, c)));
}

void toggle_track(bool dark, int32_t colors[TOGGLE_COLORS]) {
    // Oklab interpolation is linear in cube-root LMS. Start at #787880
    // and end at #34c759 in light mode or #30d158 in dark mode.
    for (int i = 0; i < TOGGLE_COLORS; ++i) {
        double t = (double)i / (TOGGLE_COLORS - 1);
        double l = cube(.57414573 * (1 - t) + (dark ? .71083047 : .68796278) * t);
        double m = cube(.57572778 * (1 - t) + (dark ? .76673815 : .74093986) * t);
        double s = cube(.59010168 * (1 - t) + (dark ? .62463312 : .60989426) * t);
        uint32_t a = (uint32_t)lround(41 + 214 * t);
        uint32_t r = srgb(4.07674166 * l - 3.30771159 * m + .23096993 * s);
        uint32_t g = srgb(-1.268438 * l + 2.6097574 * m - .3413194 * s);
        uint32_t b = srgb(-.00419609 * l - .70341861 * m + 1.7076147 * s);
        colors[i] = (int32_t)((a << 24) | (r << 16) | (g << 8) | b);
    }
}

struct toggle_frame toggle_sample(float start, double velocity, bool on, float fraction) {
    float target = on ? 1 : 0;
    if (fraction >= 1)
        return (struct toggle_frame){target, 0, target, on ? TOGGLE_COLORS - 1 : 0};

    // Unit mass, critical damping. Use absolute animation time so skipped
    // frames do not alter the trajectory or the speed carried into a reversal.
    double omega = sqrt(1500);
    double displacement = start - target;
    double coefficient = velocity + omega * displacement;
    double t = (TOGGLE_DURATION_MS / 1000.0) * fraction;
    double decay = exp(-omega * t);
    double shift = (displacement + coefficient * t) * decay;
    float position = (float)(target + shift);
    velocity = coefficient * decay - omega * shift;

    // Only the knob snaps early. The track and the next interrupted tap
    // still use the physical position, even within 0.4 dp of the endpoint.
    float progress = fmaxf(0, fminf(1, position));
    int index = (int)lroundf(progress * (TOGGLE_COLORS - 1));
    float knob = fabsf(progress - target) * 21 <= .4f && fabs(velocity) < 1 ? target : progress;
    return (struct toggle_frame){position, velocity, knob, index};
}
