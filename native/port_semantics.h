// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "port_int.h"
#include <math.h>
#include <string.h>
// Java casts saturate and map NaN to zero. Compare before converting to
// avoid undefined out-of-range casts on both target compilers.
GA_PORT_INLINE int32_t gp_cast(float a) {
    if (isnan(a)) return 0;
    if (a >= 0x1p31f) return INT32_MAX;
    if (a <= -0x1p31f) return INT32_MIN;
    return (int32_t)a;
}
GA_PORT_INLINE int32_t gp_round(float a) {
    if (!(fabsf(a) < 0x1p23f)) return gp_cast(a);
    return (int32_t)floor((double)a + .5);
}
// Math.min/max propagate NaNs and distinguish the sign of zero. C
// fminf/fmaxf may discard a single NaN, so handle those cases explicitly.
GA_PORT_INLINE float gp_fmin(float a, float b) {
    if (isnan(a) || (a == 0 && b == 0 && signbit(a))) return a;
    return a < b ? a : b;
}
GA_PORT_INLINE float gp_fmax(float a, float b) {
    if (isnan(a) || (a == 0 && b == 0 && !signbit(a))) return a;
    return a > b ? a : b;
}
GA_PORT_INLINE int32_t gp_bits(float a) {
    if (isnan(a)) return 0x7fc00000;
    int32_t i;
    memcpy(&i, &a, sizeof i);
    return i;
}
GA_PORT_INLINE float gp_float(int32_t i) { float f; memcpy(&f, &i, sizeof f); return f; }
