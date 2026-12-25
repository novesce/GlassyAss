// SPDX-License-Identifier: GPL-3.0-only
// Runtime CPU Capability Detection & SIMD Dispatch Table.
#pragma once

#include "simd_kernels.h"

enum ga_cpu_cap : uint32_t {
    GA_CPU_NONE    = 0u,
    GA_CPU_NEON    = 1u << 0,
    GA_CPU_DOTPROD = 1u << 1,
    GA_CPU_SVE     = 1u << 2,
    GA_CPU_SVE2    = 1u << 3,
    GA_CPU_SSE2    = 1u << 4,
    GA_CPU_AVX2    = 1u << 5,
};

struct ga_simd_ops {
    const char             *tier_name;
    uint32_t                caps;
    ga_simd_fuzzy_score_fn  fuzzy_score;
    ga_simd_downscale_2x_fn downscale_2x;
    ga_simd_atlas_mask_fn   atlas_mask;
    ga_simd_cull_soa_fn     cull_soa;
};

void ga_simd_init(void);
GA_NODISCARD uint32_t ga_simd_detect_caps(void);
GA_NODISCARD const struct ga_simd_ops *ga_simd_get_ops(void);
GA_NODISCARD const struct ga_simd_ops *ga_simd_get_scalar_ops(void);
