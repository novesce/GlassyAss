// SPDX-License-Identifier: GPL-3.0-only
// Host experiment only. Include after math.h and before the shader.
#include <stdint.h>
#include <float.h>
#include <string.h>
#include <math.h>
#include "gnu23.h"
// The portable x86 ABI cannot assume FMA3. A product of two binary32
// values fits exactly in binary64. Rounding its sum twice can differ only
// at an exact binary32 midpoint. Delegate those, subnormals and non-finite
// results to libm. The renderer runs in round-to-nearest mode.
[[gnu::always_inline]]
static inline float lens_fma(float a, float b, float c) {
#if defined(__SSE2__) && !defined(__FMA__) && !defined(GLASS_BENCH_REFERENCE) && FLT_EVAL_METHOD == 0
    const double sum = (double)a * b + c;
    uint64_t bits;
    memcpy(&bits, &sum, sizeof bits);
    const unsigned exponent = (bits >> 52) & 2047;
    if (gnu_likely(exponent - 897u <= 253u && (bits & 0x1fffffffu) != 0x10000000u))
        return (float)sum;
#endif
    return fmaf(a, b, c);
}

#define fmaf lens_fma
