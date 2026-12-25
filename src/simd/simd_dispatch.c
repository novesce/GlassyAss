// SPDX-License-Identifier: GPL-3.0-only
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "simd_dispatch.h"

#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#if defined(__aarch64__) && (defined(__linux__) || defined(__ANDROID__))
#include <sys/auxv.h>
#ifndef AT_HWCAP
#define AT_HWCAP 16
#endif
#ifndef AT_HWCAP2
#define AT_HWCAP2 26
#endif
#ifndef HWCAP_ASIMD
#define HWCAP_ASIMD (1UL << 1)
#endif
#ifndef HWCAP_ASIMDDP
#define HWCAP_ASIMDDP (1UL << 20)
#endif
#ifndef HWCAP_SVE
#define HWCAP_SVE (1UL << 22)
#endif
#ifndef HWCAP2_SVE2
#define HWCAP2_SVE2 (1UL << 1)
#endif
#endif

static const struct ga_simd_ops g_scalar_ops = {
    .tier_name    = "Scalar",
    .caps         = GA_CPU_NONE,
    .fuzzy_score  = ga_simd_fuzzy_score_scalar,
    .downscale_2x = ga_simd_downscale_2x_scalar,
    .atlas_mask   = ga_simd_atlas_mask_scalar,
    .cull_soa     = ga_simd_cull_soa_scalar,
};

static struct ga_simd_ops g_active_ops = {
    .tier_name    = "Scalar",
    .caps         = GA_CPU_NONE,
    .fuzzy_score  = ga_simd_fuzzy_score_scalar,
    .downscale_2x = ga_simd_downscale_2x_scalar,
    .atlas_mask   = ga_simd_atlas_mask_scalar,
    .cull_soa     = ga_simd_cull_soa_scalar,
};

static _Atomic uint32_t g_simd_init_state = 0u; // 0=uninit, 1=initing, 2=ready

#if defined(__aarch64__) && (defined(__linux__) || defined(__ANDROID__))
static bool ga_token_present(const char *line, const char *tok) {
    size_t tlen = strlen(tok);
    const char *p = line;
    while ((p = strstr(p, tok)) != nullptr) {
        bool left_ok = (p == line || p[-1] == ' ' || p[-1] == '\t' || p[-1] == ':');
        char after = p[tlen];
        bool right_ok = (after == '\0' || after == ' ' || after == '\t' || after == '\n' || after == '\r');
        if (left_ok && right_ok) {
            return true;
        }
        p += tlen;
    }
    return false;
}

static uint32_t ga_detect_arm64_cpuinfo(void) {
    FILE *fp = fopen("/proc/cpuinfo", "r");
    if (fp == nullptr) {
        return GA_CPU_NEON; // Architectural baseline on AArch64
    }
    uint32_t caps = GA_CPU_NEON;
    char line[512];
    while (fgets(line, sizeof(line), fp) != nullptr) {
        if (strncmp(line, "Features", 8) == 0) {
            if (ga_token_present(line, "asimd"))   caps |= GA_CPU_NEON;
            if (ga_token_present(line, "asimddp")) caps |= GA_CPU_DOTPROD;
            if (ga_token_present(line, "sve"))     caps |= GA_CPU_SVE;
            if (ga_token_present(line, "sve2"))    caps |= GA_CPU_SVE2;
            break;
        }
    }
    fclose(fp);
    return caps;
}
#endif

uint32_t ga_simd_detect_caps(void) {
    uint32_t caps = GA_CPU_NONE;

#if defined(__aarch64__)
    caps |= GA_CPU_NEON; // ASIMD is mandatory in ARMv8-A AArch64
#if defined(__linux__) || defined(__ANDROID__)
    unsigned long hwcap = getauxval(AT_HWCAP);
    unsigned long hwcap2 = getauxval(AT_HWCAP2);
    if (hwcap == 0UL && hwcap2 == 0UL) {
        caps |= ga_detect_arm64_cpuinfo();
    } else {
        if ((hwcap & HWCAP_ASIMD) != 0UL)    caps |= GA_CPU_NEON;
        if ((hwcap & HWCAP_ASIMDDP) != 0UL)  caps |= GA_CPU_DOTPROD;
        if ((hwcap & HWCAP_SVE) != 0UL)      caps |= GA_CPU_SVE;
        if ((hwcap2 & HWCAP2_SVE2) != 0UL)   caps |= GA_CPU_SVE2;
    }
#endif
#elif defined(__x86_64__)
    // Pure inline CPUID probe (zero libgcc __cpu_indicator_init dependency under -nostdlib)
    unsigned int eax = 0u, ebx = 0u, ecx = 0u, edx = 0u;
    __asm__ __volatile__("cpuid" : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx) : "a"(1u), "c"(0u));
    if ((edx & (1u << 26)) != 0u) {
        caps |= GA_CPU_SSE2;
    }
    bool has_osxsave = (ecx & (1u << 27)) != 0u;
    bool has_avx = (ecx & (1u << 28)) != 0u;
    if (has_osxsave && has_avx) {
        unsigned int xcr0_lo = 0u, xcr0_hi = 0u;
        __asm__ __volatile__("xgetbv" : "=a"(xcr0_lo), "=d"(xcr0_hi) : "c"(0u));
        if ((xcr0_lo & 0x6u) == 0x6u) {
            __asm__ __volatile__("cpuid" : "=a"(eax), "=b"(ebx), "=c"(ecx), "=d"(edx) : "a"(7u), "c"(0u));
            if ((ebx & (1u << 5)) != 0u) {
                caps |= GA_CPU_AVX2;
            }
        }
    }
#endif

    return caps;
}

void ga_simd_init(void) {
    uint32_t state = atomic_load_explicit(&g_simd_init_state, memory_order_acquire);
    if (state == 2u) {
        return;
    }
    uint32_t expected = 0u;
    if (!atomic_compare_exchange_strong_explicit(&g_simd_init_state, &expected, 1u,
                                                 memory_order_acq_rel, memory_order_acquire)) {
        while (atomic_load_explicit(&g_simd_init_state, memory_order_acquire) != 2u) {
            // Brief spin while another thread initializes dispatch pointers
        }
        return;
    }

    uint32_t caps = ga_simd_detect_caps();
    struct ga_simd_ops ops = g_scalar_ops;
    ops.caps = caps;

#if defined(__aarch64__)
#if defined(GA_HAVE_ARM_SVE)
    if ((caps & GA_CPU_SVE2) != 0u) {
        ops.tier_name    = "SVE2";
        ops.fuzzy_score  = ga_simd_fuzzy_score_sve2;
        ops.downscale_2x = ga_simd_downscale_2x_sve2;
        ops.atlas_mask   = ga_simd_atlas_mask_sve;
        ops.cull_soa     = ga_simd_cull_soa_sve;
    } else if ((caps & GA_CPU_SVE) != 0u) {
        ops.tier_name    = "SVE";
        ops.fuzzy_score  = ga_simd_fuzzy_score_sve;
        ops.downscale_2x = ga_simd_downscale_2x_sve;
        ops.atlas_mask   = ga_simd_atlas_mask_sve;
        ops.cull_soa     = ga_simd_cull_soa_sve;
    } else
#endif
    if ((caps & GA_CPU_DOTPROD) != 0u) {
        ops.tier_name    = "NEON+DotProd";
        ops.fuzzy_score  = ga_simd_fuzzy_score_dotprod;
        ops.downscale_2x = ga_simd_downscale_2x_dotprod;
        ops.atlas_mask   = ga_simd_atlas_mask_neon;
        ops.cull_soa     = ga_simd_cull_soa_neon;
    } else if ((caps & GA_CPU_NEON) != 0u) {
        ops.tier_name    = "NEON";
        ops.fuzzy_score  = ga_simd_fuzzy_score_neon;
        ops.downscale_2x = ga_simd_downscale_2x_neon;
        ops.atlas_mask   = ga_simd_atlas_mask_neon;
        ops.cull_soa     = ga_simd_cull_soa_neon;
    }
#elif defined(__x86_64__)
    if ((caps & GA_CPU_AVX2) != 0u) {
        ops.tier_name    = "AVX2";
        ops.fuzzy_score  = ga_simd_fuzzy_score_avx2;
        ops.downscale_2x = ga_simd_downscale_2x_avx2;
        ops.atlas_mask   = ga_simd_atlas_mask_avx2;
        ops.cull_soa     = ga_simd_cull_soa_avx2;
    } else if ((caps & GA_CPU_SSE2) != 0u) {
        ops.tier_name    = "SSE2";
        ops.fuzzy_score  = ga_simd_fuzzy_score_sse2;
        ops.downscale_2x = ga_simd_downscale_2x_sse2;
        ops.atlas_mask   = ga_simd_atlas_mask_sse2;
        ops.cull_soa     = ga_simd_cull_soa_sse2;
    }
#endif

    g_active_ops = ops;
    atomic_store_explicit(&g_simd_init_state, 2u, memory_order_release);
}

const struct ga_simd_ops *ga_simd_get_ops(void) {
    if (atomic_load_explicit(&g_simd_init_state, memory_order_acquire) != 2u) {
        ga_simd_init();
    }
    return &g_active_ops;
}

const struct ga_simd_ops *ga_simd_get_scalar_ops(void) {
    return &g_scalar_ops;
}
