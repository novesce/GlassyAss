// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdatomic.h>
#include "../../generated/tuned_params.h"

// Scan possible UTF-16 start positions [begin, stop) across a packed batch.
// A candidate has matching first and last code units. The caller checks label
// boundaries and the interior. stop = units - length + 1 so both vector loads
// stay in the allocation, even on the last label. Return stop on a miss.
typedef int32_t (*search_scan)(const uint16_t *text, int32_t begin, int32_t stop,
                               const uint16_t *query, int32_t length);

static inline void search_prefetch(const uint16_t *p, int32_t remaining) {
#if GA_PREFETCH_DISTANCE > 0
    if (GA_PREFETCH_DISTANCE < (size_t)remaining * sizeof *p)
        __builtin_prefetch((const uint8_t *)p + GA_PREFETCH_DISTANCE, 0, 1);
#else
    (void)p;
    (void)remaining;
#endif
}

static inline int32_t scan_tail(const uint16_t *text, int32_t i, int32_t stop,
                                const uint16_t *q, int32_t len) {
    for (; i < stop; ++i)
        if (text[i] == q[0] && text[i + (len - 1)] == q[len - 1])
            break;
    return i;
}

#if defined(__x86_64__) || defined(__i386__)
#include <cpuid.h>
#include <immintrin.h>

__attribute__((target("sse4.2"), noinline))
static int32_t scan_sse42(const uint16_t *text, int32_t i, int32_t stop,
                          const uint16_t *q, int32_t len) {
    __m128i first = _mm_set1_epi16(q[0]), last = _mm_set1_epi16(q[len - 1]);
    for (; stop - i >= 8; i += 8) {
        const uint16_t *p = text + i;
        search_prefetch(p, stop - i);
        __m128i hit = _mm_cmpeq_epi16(_mm_loadu_si128((const __m128i_u *)p), first);
        if (len > 1) {
            __m128i end = _mm_loadu_si128((const __m128i_u *)(p + (len - 1)));
            hit = _mm_and_si128(hit, _mm_cmpeq_epi16(end, last));
        }
        if (!_mm_testz_si128(hit, hit))
            return i + __builtin_ctz((unsigned)_mm_movemask_epi8(hit)) / 2;
    }
    return scan_tail(text, i, stop, q, len);
}

__attribute__((target("avx2"), noinline))
static int32_t scan_avx2(const uint16_t *text, int32_t i, int32_t stop,
                         const uint16_t *q, int32_t len) {
    __m256i first = _mm256_set1_epi16(q[0]), last = _mm256_set1_epi16(q[len - 1]);
    for (; stop - i >= 16; i += 16) {
        const uint16_t *p = text + i;
        search_prefetch(p, stop - i);
        __m256i hit = _mm256_cmpeq_epi16(_mm256_loadu_si256((const __m256i_u *)p), first);
        if (len > 1) {
            __m256i end = _mm256_loadu_si256((const __m256i_u *)(p + (len - 1)));
            hit = _mm256_and_si256(hit, _mm256_cmpeq_epi16(end, last));
        }
        unsigned bits = (unsigned)_mm256_movemask_epi8(hit);
        if (bits)
            return i + __builtin_ctz(bits) / 2;
    }
    return scan_tail(text, i, stop, q, len);
}

// Android links without the GCC CPU model constructor. Query the CPU and
// check that the OS actually saves XMM and YMM before entering AVX code.
__attribute__((target("xsave"), noinline))
static int ymm_enabled(void) {
    return (_xgetbv(0) & 6) == 6;
}

static search_scan detect_scan(void) {
    unsigned a, b, c, d;
    const unsigned sse = bit_SSE4_1 | bit_SSE4_2 | bit_POPCNT;
    const unsigned avx = bit_AVX | bit_XSAVE | bit_OSXSAVE;
    if (!__get_cpuid(1, &a, &b, &c, &d) || (c & sse) != sse)
        return NULL;
    if ((c & avx) == avx && ymm_enabled() &&
        __get_cpuid_count(7, 0, &a, &b, &c, &d) && (b & bit_AVX2))
        return scan_avx2;
    return scan_sse42;
}

#elif (defined(__AARCH64EL__) || (defined(__ARMEL__) && defined(__ARM_FP))) && \
      (defined(__linux__) || defined(__ANDROID__))
#include <sys/auxv.h>
#include <asm/hwcap.h>
#include <arm_neon.h>
#define GA_SEARCH_NEON 1

#if defined(__arm__)
__attribute__((target("fpu=neon"), noinline))
#else
__attribute__((target("+simd"), noinline))
#endif
static int32_t scan_neon(const uint16_t *text, int32_t i, int32_t stop,
                         const uint16_t *q, int32_t len) {
    uint16x8_t first = vdupq_n_u16(q[0]), last = vdupq_n_u16(q[len - 1]);
    for (; stop - i >= 8; i += 8) {
        const uint16_t *p = text + i;
        search_prefetch(p, stop - i);
        uint16x8_t hit = vceqq_u16(vld1q_u16(p), first);
        if (len > 1)
            hit = vandq_u16(hit, vceqq_u16(vld1q_u16(p + (len - 1)), last));
        // Narrow each all-ones lane to one byte in little-endian text order.
        uint64_t bits = vget_lane_u64(vreinterpret_u64_u8(vmovn_u16(hit)), 0);
        if (bits)
            return i + __builtin_ctzll(bits) / 8;
    }
    return scan_tail(text, i, stop, q, len);
}

#if defined(__aarch64__) && defined(HWCAP_SVE) && __has_include(<arm_sve.h>)
#include <arm_sve.h>
#define GA_SEARCH_SVE 1

// Predicated loads also cover partial vectors. SVE2 CPUs use this same
// kernel, with the current thread's vector length on every invocation.
__attribute__((target("+sve"), noinline))
static int32_t scan_sve(const uint16_t *text, int32_t i, int32_t stop,
                        const uint16_t *q, int32_t len) {
    int32_t step = (int32_t)svcnth();
    while (i < stop) {
        const uint16_t *p = text + i;
        search_prefetch(p, stop - i);
        svbool_t active = svwhilelt_b16_s32(i, stop);
        svbool_t hit = svcmpeq_n_u16(active, svld1_u16(active, p), q[0]);
        if (len > 1)
            hit = svcmpeq_n_u16(hit, svld1_u16(active, p + (len - 1)), q[len - 1]);
        if (svptest_any(active, hit))
            return i + (int32_t)svcntp_b16(active, svbrkb_z(active, hit));
        if (stop - i <= step)
            break;
        i += step;
    }
    return stop;
}
#endif

static search_scan detect_scan(void) {
    unsigned long caps = getauxval(AT_HWCAP);
#if defined(__aarch64__)
#ifdef GA_SEARCH_SVE
    if (caps & HWCAP_SVE)
        return scan_sve;
#endif
    return (caps & HWCAP_ASIMD) ? scan_neon : NULL;
#else
    return (caps & HWCAP_NEON) ? scan_neon : NULL;
#endif
}
#else
static search_scan detect_scan(void) { return NULL; }
#endif

// A benign race can do the probe twice. No associated data is published.
// scan_tail denotes an unprobed CPU. NULL selects the original scalar KMP.
static _Atomic(search_scan) cached_scan = scan_tail;

static search_scan batch_scan(void) {
    search_scan scan = atomic_load_explicit(&cached_scan, memory_order_relaxed);
    if (scan == scan_tail) {
        scan = detect_scan();
        atomic_store_explicit(&cached_scan, scan, memory_order_relaxed);
    }
    return scan;
}
