// SPDX-License-Identifier: GPL-3.0-only
#pragma once
// Freestanding GNU23 and host verification share the integer helpers.
#include <stdint.h>
#ifdef __CUDACC__
#define GA_PORT_INLINE static __host__ __device__ inline
#else
#define GA_PORT_INLINE static inline
#endif
GA_PORT_INLINE int32_t gp_min(int32_t a, int32_t b) { return a < b ? a : b; }
GA_PORT_INLINE int32_t gp_max(int32_t a, int32_t b) { return a > b ? a : b; }
GA_PORT_INLINE int32_t gp_abs(int32_t a) { return a < 0 ? (int32_t)(0u - (uint32_t)a) : a; }
