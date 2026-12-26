// SPDX-License-Identifier: GPL-3.0-only
// Use fixed-size blocks so a larger scan doesn't require the entire test
// corpus in RAM. File reads, validation and the warmup stay outside timing.
#include "eval.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static long long cpu(void) {
    struct timespec t;
    if (clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t)) abort();
    return t.tv_sec * 1000000000LL + t.tv_nsec;
}

static __attribute__((noipa)) void batch(const int *restrict data, int *restrict out, int rows) {
    for (int r = 0; r < rows; ++r) evaluate(data + r * WIDTH, out + r * RESULTS);
}

int main(void) {
    static_assert(sizeof(int) == 4);
    constexpr int chunk = 256;
    int *samples = malloc(chunk * (size_t)WIDTH * sizeof(int));
    int *out = malloc(chunk * (size_t)RESULTS * sizeof(int));
    if (!samples || !out) return 1;
    long long times[5] = {};
    for (int start = 0; start < ROWS; start += chunk) {
        int n = ROWS - start < chunk ? ROWS - start : chunk;
        size_t words = n * (size_t)WIDTH;
        if (fread(samples, sizeof(int), words, stdin) != words) return 1;
        for (int round = -1; round < 5; ++round) {
            long long begin = cpu();
            batch(samples, out, n);
            if (round >= 0) times[round] += cpu() - begin;
            for (int r = 0; r < n; ++r) {
                const int *want = samples + r * WIDTH + INPUTS, *got = out + r * RESULTS;
                if (!memcmp(want, got, RESULTS * sizeof(int))) continue;
                for (int i = 0; i < RESULTS; ++i)
                    if (want[i] != got[i]) {
                        fprintf(stderr, "gp_%d row %d Java=%08x GNU23=%08x\n", i, start+r,
                                (unsigned)want[i], (unsigned)got[i]);
                        return 1;
                    }
            }
        }
    }
    if (fgetc(stdin) != EOF || ferror(stdin)) return 1;
    for (int i = 0; i < 5; ++i) printf("%lld\n", times[i]);
    free(samples);
    free(out);
}
