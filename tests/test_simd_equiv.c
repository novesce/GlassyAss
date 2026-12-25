// SPDX-License-Identifier: GPL-3.0-only
// SIMD Kernel Bit-Exact Equivalence Verification & Throughput Benchmark Suite.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "../src/core/atrace.h"
#include "../src/core/catalog_soa.h"
#include "../src/simd/simd_dispatch.h"
#include "../src/simd/simd_kernels.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint64_t g_rng = UINT64_C(0x9E3779B97F4A7C15);

static uint32_t rng_u32(void) {
    uint64_t x = g_rng;
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    g_rng = x;
    return (uint32_t)((x * UINT64_C(0x2545F4914F6CDD1D)) >> 32);
}

static float rng_f32(float lo, float hi) {
    return lo + ((float)(rng_u32() & 0xFFFFFFu) / (float)0x1000000u) * (hi - lo);
}

static void test_fuzzy_score_tier(const char *name, ga_simd_fuzzy_score_fn fn) {
    static struct ga_catalog_soa cat;
    ga_catalog_init(&cat);

    // Build 517 diverse labels (prime count to hit unaligned tails!)
    static const char *words[] = {
        "camera", "calendar", "calculator", "chrome", "clock", "contacts",
        "gallery", "gmail", "google", "maps", "messages", "music", "notes",
        "phone", "photos", "play", "settings", "spotify", "store", "weather",
        "whatsapp", "youtube", "zoom", "files", "glassy", "launcher", "pro"
    };
    constexpr uint32_t word_n = (uint32_t)(sizeof(words) / sizeof(words[0]));

    struct ga_app_wire_record recs[517];
    for (uint32_t i = 0u; i < 517u; ++i) {
        memset(&recs[i], 0, sizeof(recs[i]));
        recs[i].app_id = 1000u + i;
        recs[i].revision = 1u;
        snprintf(recs[i].component, sizeof(recs[i].component), "com.test.app%u/.Main", i);
        if (i < word_n) {
            snprintf(recs[i].label, sizeof(recs[i].label), "%s", words[i]);
        } else {
            snprintf(recs[i].label, sizeof(recs[i].label), "%s %s %u",
                     words[rng_u32() % word_n], words[rng_u32() % word_n], i % 97u);
        }
    }
    uint32_t got = ga_catalog_ingest_batch(&cat, recs, 517u, true);
    assert(got == 517u);

    uint32_t indices[517];
    for (uint32_t i = 0u; i < 517u; ++i) {
        indices[i] = i;
    }

    static const char *queries[] = {
        "", "c", "cam", "camera", "gcl", "maps", "set", "gl", "pro", "xyzzy", "sp", "yt", "cal"
    };
    const uint32_t test_counts[] = {0u, 1u, 2u, 3u, 4u, 5u, 7u, 15u, 16u, 17u, 63u, 65u, 517u};

    int32_t ref_scores[517];
    int32_t simd_scores[517];

    for (size_t q = 0u; q < sizeof(queries) / sizeof(queries[0]); ++q) {
        const char *qry = queries[q];
        uint32_t qlen = (uint32_t)strlen(qry);
        uint64_t qcm = ga_compute_char_mask(qry, qlen);
        uint64_t qbm = ga_compute_bigram_mask(qry, qlen);

        for (size_t c = 0u; c < sizeof(test_counts) / sizeof(test_counts[0]); ++c) {
            uint32_t cnt = test_counts[c];
            memset(ref_scores, 0xA5, sizeof(ref_scores));
            memset(simd_scores, 0x5A, sizeof(simd_scores));

            ga_simd_fuzzy_score_scalar(qry, qlen, qcm, qbm,
                                       cat.label_arena, cat.label_off, cat.label_len,
                                       cat.char_mask, cat.bigram_mask, indices, cnt, ref_scores);
            fn(qry, qlen, qcm, qbm,
               cat.label_arena, cat.label_off, cat.label_len,
               cat.char_mask, cat.bigram_mask, indices, cnt, simd_scores);

            for (uint32_t i = 0u; i < cnt; ++i) {
                if (ref_scores[i] != simd_scores[i]) {
                    fprintf(stderr, "FAIL fuzzy_score [%s] q='%s' cnt=%u i=%u ref=%d simd=%d\n",
                            name, qry, cnt, i, ref_scores[i], simd_scores[i]);
                    abort();
                }
            }
        }
    }

    // Benchmark 2000 iterations over 517 apps
    const char *bq = "gcl";
    uint64_t bcm = ga_compute_char_mask(bq, 3u);
    uint64_t bbm = ga_compute_bigram_mask(bq, 3u);
    int64_t t0 = ga_now_monotonic_ns();
    for (int it = 0; it < 2000; ++it) {
        fn(bq, 3u, bcm, bbm, cat.label_arena, cat.label_off, cat.label_len,
           cat.char_mask, cat.bigram_mask, indices, 517u, simd_scores);
    }
    int64_t t1 = ga_now_monotonic_ns();
    double us_per_batch = (double)(t1 - t0) / 2000.0 / 1000.0;
    printf("  [PASS] fuzzy_score  %-12s : exact match | %.2f us / 517 apps\n", name, us_per_batch);
}

static void test_downscale_2x_tier(const char *name, ga_simd_downscale_2x_fn fn) {
    const uint32_t sizes[][2] = {
        {1, 1}, {2, 2}, {3, 3}, {4, 4}, {6, 5}, {7, 9}, {10, 10},
        {14, 13}, {16, 16}, {18, 17}, {31, 33}, {64, 64}, {127, 129}, {256, 256}
    };

    for (size_t s = 0u; s < sizeof(sizes) / sizeof(sizes[0]); ++s) {
        uint32_t sw = sizes[s][0];
        uint32_t sh = sizes[s][1];
        uint32_t dw = sw >> 1;
        uint32_t dh = sh >> 1;
        uint32_t s_stride = sw * 4u + 12u; // Unaligned extra stride padding
        uint32_t d_stride = (dw > 0u ? dw * 4u : 4u) + 8u;

        uint8_t *src = (uint8_t *)malloc((size_t)sh * s_stride + 64u);
        uint8_t *ref = (uint8_t *)calloc((size_t)(dh > 0u ? dh : 1u) * d_stride + 64u, 1u);
        uint8_t *dst = (uint8_t *)calloc((size_t)(dh > 0u ? dh : 1u) * d_stride + 64u, 1u);
        assert(src != nullptr && ref != nullptr && dst != nullptr);

        for (size_t i = 0u; i < (size_t)sh * s_stride; ++i) {
            src[i] = (uint8_t)(rng_u32() & 0xFFu);
        }

        ga_simd_downscale_2x_scalar(src, sw, sh, s_stride, ref, d_stride);
        fn(src, sw, sh, s_stride, dst, d_stride);

        for (uint32_t y = 0u; y < dh; ++y) {
            for (uint32_t x = 0u; x < dw * 4u; ++x) {
                uint8_t a = ref[(size_t)y * d_stride + x];
                uint8_t b = dst[(size_t)y * d_stride + x];
                if (a != b) {
                    fprintf(stderr, "FAIL downscale_2x [%s] %ux%u at (%u,%u): ref=%u simd=%u\n",
                            name, sw, sh, x, y, a, b);
                    abort();
                }
            }
        }
        free(src);
        free(ref);
        free(dst);
    }

    // Benchmark 256x256 -> 128x128 (2000 frames)
    uint32_t bw = 256u, bh = 256u;
    uint8_t *src = (uint8_t *)malloc((size_t)bw * bh * 4u);
    uint8_t *dst = (uint8_t *)malloc((size_t)(bw / 2u) * (bh / 2u) * 4u);
    for (size_t i = 0u; i < (size_t)bw * bh * 4u; ++i) src[i] = (uint8_t)(i * 37u);
    int64_t t0 = ga_now_monotonic_ns();
    for (int it = 0; it < 2000; ++it) {
        fn(src, bw, bh, bw * 4u, dst, (bw / 2u) * 4u);
    }
    int64_t t1 = ga_now_monotonic_ns();
    double mpix_s = (2000.0 * (double)(bw * bh) / 1e6) / ((double)(t1 - t0) / 1e9);
    printf("  [PASS] downscale_2x %-12s : exact match | %.1f Mpix/s\n", name, mpix_s);
    free(src);
    free(dst);
}

static void test_atlas_mask_tier(const char *name, ga_simd_atlas_mask_fn fn) {
    const uint32_t sizes[][2] = {
        {1, 1}, {3, 3}, {5, 7}, {8, 8}, {15, 17}, {32, 32}, {63, 65}, {128, 128}
    };
    const float radii[] = {0.0f, 0.25f, 3.5f, 16.0f, 32.0f, 999.0f};

    for (size_t s = 0u; s < sizeof(sizes) / sizeof(sizes[0]); ++s) {
        uint32_t w = sizes[s][0];
        uint32_t h = sizes[s][1];
        uint32_t s_stride = w * 4u + 4u;
        uint32_t d_stride = w * 4u + 8u;

        uint8_t *src = (uint8_t *)malloc((size_t)h * s_stride + 32u);
        uint8_t *ref = (uint8_t *)calloc((size_t)h * d_stride + 32u, 1u);
        uint8_t *dst = (uint8_t *)calloc((size_t)h * d_stride + 32u, 1u);
        assert(src != nullptr && ref != nullptr && dst != nullptr);

        for (size_t i = 0u; i < (size_t)h * s_stride; ++i) {
            src[i] = (uint8_t)(rng_u32() & 0xFFu);
        }

        for (size_t ri = 0u; ri < sizeof(radii) / sizeof(radii[0]); ++ri) {
            ga_simd_atlas_mask_scalar(src, ref, w, h, s_stride, d_stride, radii[ri]);
            fn(src, dst, w, h, s_stride, d_stride, radii[ri]);

            for (uint32_t y = 0u; y < h; ++y) {
                for (uint32_t x = 0u; x < w * 4u; ++x) {
                    int diff = abs((int)ref[(size_t)y * d_stride + x] - (int)dst[(size_t)y * d_stride + x]);
                    if (diff > 1) {
                        fprintf(stderr, "FAIL atlas_mask [%s] %ux%u r=%.2f at (%u,%u): ref=%u simd=%u\n",
                                name, w, h, radii[ri], x, y,
                                ref[(size_t)y * d_stride + x], dst[(size_t)y * d_stride + x]);
                        abort();
                    }
                }
            }
        }
        free(src);
        free(ref);
        free(dst);
    }

    // Benchmark 128x128 icon masking (2000 icons)
    uint32_t bw = 128u, bh = 128u;
    uint8_t *src = (uint8_t *)malloc((size_t)bw * bh * 4u);
    uint8_t *dst = (uint8_t *)malloc((size_t)bw * bh * 4u);
    for (size_t i = 0u; i < (size_t)bw * bh * 4u; ++i) src[i] = (uint8_t)(i * 19u + 7u);
    int64_t t0 = ga_now_monotonic_ns();
    for (int it = 0; it < 2000; ++it) {
        fn(src, dst, bw, bh, bw * 4u, bw * 4u, 28.0f);
    }
    int64_t t1 = ga_now_monotonic_ns();
    double mpix_s = (2000.0 * (double)(bw * bh) / 1e6) / ((double)(t1 - t0) / 1e9);
    printf("  [PASS] atlas_mask   %-12s : <=1 LSB     | %.1f Mpix/s\n", name, mpix_s);
    free(src);
    free(dst);
}

static void test_cull_soa_tier(const char *name, ga_simd_cull_soa_fn fn) {
    alignas(64) float x[2048];
    alignas(64) float y[2048];
    alignas(64) float w[2048];
    alignas(64) float h[2048];

    for (uint32_t i = 0u; i < 2048u; ++i) {
        x[i] = rng_f32(-600.0f, 1800.0f);
        y[i] = rng_f32(-800.0f, 3200.0f);
        w[i] = (i % 19u == 0u) ? 0.0f : rng_f32(10.0f, 220.0f);
        h[i] = (i % 23u == 0u) ? -5.0f : rng_f32(10.0f, 220.0f);
    }

    const uint32_t counts[] = {0u, 1u, 3u, 4u, 5u, 7u, 8u, 9u, 15u, 17u, 63u, 64u, 65u, 127u, 129u, 513u, 2048u};
    uint64_t ref_bits[32];
    uint64_t simd_bits[32];

    for (size_t c = 0u; c < sizeof(counts) / sizeof(counts[0]); ++c) {
        uint32_t n = counts[c];
        memset(ref_bits, 0xFF, sizeof(ref_bits));
        memset(simd_bits, 0xAA, sizeof(simd_bits));

        uint32_t rc = ga_simd_cull_soa_scalar(x, y, w, h, n, 0.0f, 0.0f, 1080.0f, 2400.0f, ref_bits);
        uint32_t sc = fn(x, y, w, h, n, 0.0f, 0.0f, 1080.0f, 2400.0f, simd_bits);

        if (rc != sc) {
            fprintf(stderr, "FAIL cull_soa [%s] n=%u count ref=%u simd=%u\n", name, n, rc, sc);
            abort();
        }
        uint32_t words = (n + 63u) >> 6;
        for (uint32_t wi = 0u; wi < words; ++wi) {
            if (ref_bits[wi] != simd_bits[wi]) {
                fprintf(stderr, "FAIL cull_soa [%s] n=%u word=%u ref=0x%llx simd=0x%llx\n",
                        name, n, wi, (unsigned long long)ref_bits[wi], (unsigned long long)simd_bits[wi]);
                abort();
            }
        }
    }

    // Benchmark 20000 culls of 2048 items
    int64_t t0 = ga_now_monotonic_ns();
    volatile uint32_t sink = 0u;
    for (int it = 0; it < 20000; ++it) {
        sink += fn(x, y, w, h, 2048u, 0.0f, 0.0f, 1080.0f, 2400.0f, simd_bits);
    }
    int64_t t1 = ga_now_monotonic_ns();
    (void)sink;
    double mitems_s = (20000.0 * 2048.0 / 1e6) / ((double)(t1 - t0) / 1e9);
    printf("  [PASS] cull_soa     %-12s : exact match | %.1f Mitems/s\n", name, mitems_s);
}

int main(void) {
    ga_simd_init();
    const struct ga_simd_ops *ops = ga_simd_get_ops();
    printf("=== SIMD Equivalence & Benchmark Suite (Active Tier: %s, caps=0x%x) ===\n",
           ops->tier_name, ops->caps);

    // Always test Scalar baseline and Active Dispatched Tier
    test_fuzzy_score_tier("Scalar", ga_simd_fuzzy_score_scalar);
    test_downscale_2x_tier("Scalar", ga_simd_downscale_2x_scalar);
    test_atlas_mask_tier("Scalar", ga_simd_atlas_mask_scalar);
    test_cull_soa_tier("Scalar", ga_simd_cull_soa_scalar);

#if defined(__x86_64__)
    if ((ops->caps & GA_CPU_SSE2) != 0u) {
        test_fuzzy_score_tier("SSE2", ga_simd_fuzzy_score_sse2);
        test_downscale_2x_tier("SSE2", ga_simd_downscale_2x_sse2);
        test_atlas_mask_tier("SSE2", ga_simd_atlas_mask_sse2);
        test_cull_soa_tier("SSE2", ga_simd_cull_soa_sse2);
    }
    if ((ops->caps & GA_CPU_AVX2) != 0u) {
        test_fuzzy_score_tier("AVX2", ga_simd_fuzzy_score_avx2);
        test_downscale_2x_tier("AVX2", ga_simd_downscale_2x_avx2);
        test_atlas_mask_tier("AVX2", ga_simd_atlas_mask_avx2);
        test_cull_soa_tier("AVX2", ga_simd_cull_soa_avx2);
    }
#elif defined(__aarch64__)
    if ((ops->caps & GA_CPU_NEON) != 0u) {
        test_fuzzy_score_tier("NEON", ga_simd_fuzzy_score_neon);
        test_downscale_2x_tier("NEON", ga_simd_downscale_2x_neon);
        test_atlas_mask_tier("NEON", ga_simd_atlas_mask_neon);
        test_cull_soa_tier("NEON", ga_simd_cull_soa_neon);
    }
    if ((ops->caps & GA_CPU_DOTPROD) != 0u) {
        test_fuzzy_score_tier("DotProd", ga_simd_fuzzy_score_dotprod);
        test_downscale_2x_tier("DotProd", ga_simd_downscale_2x_dotprod);
    }
#if defined(GA_HAVE_ARM_SVE)
    if ((ops->caps & GA_CPU_SVE) != 0u) {
        test_fuzzy_score_tier("SVE", ga_simd_fuzzy_score_sve);
        test_downscale_2x_tier("SVE", ga_simd_downscale_2x_sve);
        test_atlas_mask_tier("SVE", ga_simd_atlas_mask_sve);
        test_cull_soa_tier("SVE", ga_simd_cull_soa_sve);
    }
    if ((ops->caps & GA_CPU_SVE2) != 0u) {
        test_fuzzy_score_tier("SVE2", ga_simd_fuzzy_score_sve2);
        test_downscale_2x_tier("SVE2", ga_simd_downscale_2x_sve2);
    }
#endif
#endif

    // Verify active dispatched table directly
    test_fuzzy_score_tier("Dispatched", ops->fuzzy_score);
    test_downscale_2x_tier("Dispatched", ops->downscale_2x);
    test_atlas_mask_tier("Dispatched", ops->atlas_mask);
    test_cull_soa_tier("Dispatched", ops->cull_soa);

    printf("ALL SIMD EQUIVALENCE TESTS PASSED.\n");
    return 0;
}
