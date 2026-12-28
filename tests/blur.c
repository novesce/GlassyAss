// SPDX-License-Identifier: GPL-3.0-only
#include "home.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// Frozen scalar baseline. Keep the two integer divisions separate, including
// the truncation between the horizontal and vertical passes.
static void reference_line(const uint32_t *src, uint32_t *dst, int length, int stride) {
    for (int k = 0; k < 3; k++) {
        int shift = k * 8, sum = 0, change = 0;
        for (int j = -30; j <= 30; j++) {
            int v = (src[(j < 0 ? 0 : j >= length ? length - 1 : j) * stride] >> shift) & 255;
            sum += (31 - abs(j)) * v;
            change += j < 0 ? -v : v;
        }
        change -= (src[0] >> shift) & 255;
        for (int x = 0; x < length; x++) {
            uint32_t pixel = k ? dst[x * stride] : 0xff000000u;
            dst[x * stride] = pixel | (uint32_t)(sum / 961) << shift;
            int left = x < 31 ? 0 : x - 31, right = x + 31 < length ? x + 31 : length - 1;
            int a = (src[left * stride] >> shift) & 255, b = (src[x * stride] >> shift) & 255,
                c = (src[right * stride] >> shift) & 255;
            change += a - 2 * b + c;
            sum += change;
        }
    }
}
static bool reference_blur(uint32_t *pixels, int w, int h) {
    if (!pixels || w <= 0 || h <= 0 || w > 8192 || h > 8192 || (size_t)w * h > 4000000)
        return false;
    uint32_t *tmp = malloc((size_t)w * h * 4);
    if (!tmp)
        return false;
    for (int y = 0; y < h; y++)
        reference_line(pixels + y * w, tmp + y * w, w, 1);
    for (int x = 0; x < w; x++)
        reference_line(tmp + x, pixels + x, h, w);
    free(tmp);
    return true;
}

static uint32_t noise = 842301u;
static void fill(uint32_t *p, int w, int h, int pattern) {
    for (int i = 0; i < w * h; ++i) {
        noise = noise * 1664525u + 1013904223u;
        switch (pattern) {
        case 0: p[i] = noise; break;
        case 1: p[i] = (i % w < w / 2) ? 0x00ff00ffu : 0x8000ff00u; break;
        case 2: p[i] = i == 0 || i == w * h - 1 ? 0xffffffffu : 0; break;
        case 3: p[i] = (i % w + i / w) & 1 ? 0xffffffffu : 0; break;
        default: p[i] = 0x00ffffffu; break;
        }
    }
}

static void equal(const uint32_t *actual, const uint32_t *expected, int w, int h) {
    for (int i = 0; i < w * h; ++i)
        if (actual[i] != expected[i]) {
            fprintf(stderr, "%dx%d at (%d,%d): %08x != %08x\n", w, h, i % w, i / w,
                    actual[i], expected[i]);
            abort();
        }
}

static void check(int w, int h, int patterns) {
    size_t bytes = (size_t)w * h * sizeof(uint32_t);
    uint32_t *a = malloc(bytes), *b = malloc(bytes);
    assert(a && b);
    for (int i = 0; i < patterns; ++i) {
        fill(a, w, h, i);
        memcpy(b, a, bytes);
        if (!reference_blur(a, w, h) || !panel_blur(b, w, h))
            abort();
        equal(b, a, w, h);
    }
    free(a);
    free(b);
}

static double timed(bool (*fn)(uint32_t *, int, int), uint32_t *p, int w, int h) {
    struct timespec t0, t1;
    clock_gettime(CLOCK_MONOTONIC, &t0);
    if (!fn(p, w, h))
        abort();
    clock_gettime(CLOCK_MONOTONIC, &t1);
    return (t1.tv_sec - t0.tv_sec) * 1000.0 + (t1.tv_nsec - t0.tv_nsec) * 1e-6;
}

static int compare(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

static void bench(int w, int h) {
    enum { N = 21 };
    double old[N], fast[N];
    size_t bytes = (size_t)w * h * sizeof(uint32_t);
    uint32_t *a = malloc(bytes), *b = malloc(bytes);
    assert(a && b);
    for (int i = -2; i < N; ++i) {
        fill(a, w, h, 0);
        memcpy(b, a, bytes);
        int j = i < 0 ? 0 : i;
        if (i % 2) {
            old[j] = timed(reference_blur, a, w, h);
            fast[j] = timed(panel_blur, b, w, h);
        } else {
            fast[j] = timed(panel_blur, b, w, h);
            old[j] = timed(reference_blur, a, w, h);
        }
        equal(b, a, w, h);
    }
    qsort(old, N, sizeof *old, compare);
    qsort(fast, N, sizeof *fast, compare);
    printf("%4dx%-4d median of %d: %.4f -> %.4f ms (%.2fx)\n", w, h, N,
           old[N / 2], fast[N / 2], old[N / 2] / fast[N / 2]);
    free(a);
    free(b);
}

// All four byte values, using the same binary32 addition order as the
// reference shader. Within each integer pair sum bucket, the extrema
// bound every combination by monotonicity (over four billion quadruples).
static void exact_average(void) {
    float low[511], high[511] = {};
    for (int i = 0; i <= 510; ++i) low[i] = 3;
    for (int i = 0; i <= 255; ++i)
        for (int j = 0; j <= 255; ++j) {
            float sum = i * (1.f / 255.f) + j * (1.f / 255.f);
            if (sum < low[i+j]) low[i+j] = sum;
            if (sum > high[i+j]) high[i+j] = sum;
        }
    for (int i = 0; i <= 510; ++i)
        for (int j = 0; j <= 510; ++j) {
            int avg = (i+j+2) >> 2;
            assert(avg == (int)((low[i]+low[j])*.25f*255.f+.5f));
            assert(avg == (int)((high[i]+high[j])*.25f*255.f+.5f));
        }
}

int main(int argc, char **argv) {
    exact_average();
    if (argc == 2 && !strcmp(argv[1], "--bench")) {
        bench(96, 48);
        bench(144, 320);
        bench(216, 480);
        bench(288, 640);
        bench(481, 853);
        bench(1080, 2400);
        return 0;
    }
    uint32_t pixel = 0;
    // One-pixel strokes must dissolve, but large fields still carry the
    // local icon colors through the folder lens. No alpha holes at edges.
    assert(!folder_blur(nullptr, 1, 1, 1));
    assert(!folder_blur(&pixel, 0, 1, 1));
    assert(!folder_blur(&pixel, 1, 1, 0));
    assert(!folder_blur(&pixel, 301, 300, .6f));
    pixel = 0xff5731ff;
    assert(folder_blur(&pixel, 1, 1, .5f) && pixel == 0xff5731ff);
    enum { W = 97, H = 61 };
    uint32_t field[W * H];
    for (int i = 0; i < W * H; ++i) {
        int x = i % W;
        field[i] = (x < W / 2 ? 0xff0000ff : 0xffff0000) | ((i / W % 2) ? 0xff00 : 0);
    }
    assert(folder_blur(field, W, H, .5f));
    for (int i = 0; i < W * H; ++i) {
        int x = i % W, y = i / W;
        assert(field[i] >> 24 == 255);
        if (y >= 18 && y < H - 18)
            assert(abs((int)((field[i] >> 8) & 255) - 128) < 3);
        if (x == W / 2) assert((field[i] & 255) > 80 && (field[i] & 255) < 160);
        if (x == 0) assert((field[i] & 255) == 255);
        if (x == W - 1) assert((field[i] & 255) == 0);
    }
    puts("Folder backdrop preserves color and suppresses fine strokes.");
    assert(!panel_blur(nullptr, 1, 1) && !panel_blur(&pixel, 0, 1) && !panel_blur(&pixel, 1, -1));
    assert(!panel_blur(&pixel, 8193, 1) && !panel_blur(&pixel, 1, 8193));
    assert(!panel_blur(&pixel, 2001, 2000));
    const int sizes[] = {1, 2, 3, 7, 29, 30, 31, 32, 33, 60, 61, 62, 63, 64, 65, 127, 128, 129};
    for (size_t i = 0; i < sizeof sizes / sizeof *sizes; ++i)
        for (size_t j = 0; j < sizeof sizes / sizeof *sizes; ++j)
            check(sizes[i], sizes[j], 5);
    check(8192, 1, 3);
    check(1, 8192, 3);
    check(8192, 13, 2);
    check(13, 8192, 2);
    check(199, 481, 2);
    check(200, 480, 2);
    check(217, 481, 5);
    check(2000, 2000, 1);
    puts("panel blur matches scalar reference");
    return 0;
}
