// SPDX-License-Identifier: GPL-3.0-only
// Run with bash tools/bench-glass.sh. Measure whole paint calls, including
// workers and scratch allocation. Input generation and verification are untimed.
#include "home.h"
#include "launcher_glass.h"
#include <stdio.h>
#include <stdlib.h>
#include <sys/resource.h>
#include <time.h>

enum { RUNS = 11 };
static int order(const void *a, const void *b) {
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

static double median(double *values) {
    qsort(values, RUNS, sizeof *values, order);
    return values[RUNS / 2];
}

enum scene { BENCH_RIM, BENCH_LENS, BENCH_WIDGETS, BENCH_DOCK, BENCH_NIGHT };
static void measure(int w, int h, enum scene scene) {
    const char *names[] = {"rim", "lens", "glass", "dock", "night"};
    static constexpr int normal[19] = {2, 72, 65, 50, 16, 28, 3, 2, 22, 0, 9, 4, 4, 45, 50, 0, 63, 0, 0};
    static constexpr int custom[19] = {2, 72, 58, 50, 25, 46, 13, 40, 46, 12, 43, 36, 30, 45, 50, 0, 63, 0, 0};
    const int *style = scene == BENCH_DOCK ? normal : custom;
    struct grid grid = grid_make(w, h, 1.95f, 77, 29, 4, true, 100);
    size_t n = (size_t)w * h;
    uint32_t *bg = malloc(n * sizeof *bg), *dst = malloc(n * sizeof *dst);
    if (!bg || !dst) abort();
    paint_art(bg, w, h, 4);
    double cpu[RUNS], faults[RUNS];
    uint32_t hash = 0;
    for (int i = -1; i < RUNS; ++i) {
        struct rusage before, after;
        struct timespec start, end;
        getrusage(RUSAGE_SELF, &before);
        clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &start);
        bool ok = true;
        switch (scene) {
        case BENCH_RIM: ok = paint_icon_rim(dst, w, 2.8125f, style); break;
        case BENCH_LENS: ok = paint_lens(bg, dst, w, h, 8, 27, .2f, 2, style); break;
        case BENCH_WIDGETS: case BENCH_DOCK: ok = paint_glass(&grid, bg, dst, style, scene == BENCH_WIDGETS); break;
        case BENCH_NIGHT: paint_art(dst, w, h, 4); break;
        }
        clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &end);
        getrusage(RUSAGE_SELF, &after);
        if (!ok) abort();
        uint32_t sum = 2166136261u;
        for (size_t j = 0; j < n; ++j)
            sum = (sum ^ dst[j]) * 16777619u;
        if (i < 0) {
            hash = sum;
            continue;
        }
        if (sum != hash) abort();
        cpu[i] = (end.tv_sec - start.tv_sec) * 1000. + (end.tv_nsec - start.tv_nsec) * 1e-6;
        faults[i] = after.ru_minflt - before.ru_minflt;
    }
    printf("paint_%-5s %4dx%-4d  %8.3f ms CPU  %5.0f minor faults  %08x\n",
           names[scene], w, h, median(cpu), median(faults), hash);
    free(dst);
    free(bg);
}

int main(void) {
    printf("Medians of %d calls after one warmup\n", RUNS);
    measure(165, 165, BENCH_RIM);
    measure(243, 217, BENCH_LENS);
    measure(512, 384, BENCH_LENS);
    measure(747, 1619, BENCH_WIDGETS);
    measure(720, 1280, BENCH_DOCK);
    measure(240, 427, BENCH_NIGHT);
    measure(241, 427, BENCH_NIGHT);
    measure(720, 1280, BENCH_NIGHT);
    return 0;
}
