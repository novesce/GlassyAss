// SPDX-License-Identifier: GPL-3.0-only
// Compare this executable across revisions with the same CPU mask.
// Include refraction, blur and memory reuse. Exclude checksums and setup.
#include "launcher_glass.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
enum { N = 19, W = 432, H = 432 };
static uint32_t src[W * H], dst[W * H];
static uint64_t stamp(void) {
    struct timespec ts;
    clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
    return (uint64_t)ts.tv_sec * 1000000000 + ts.tv_nsec;
}
static void measure(int w, int h, int kind) {
    struct grid g = {.width = w, .height = h, .dock = {0, 0, w, h}};
    uint64_t time[N];
    uint32_t signature = 0;
    for (int i = -2; i < N; ++i) {
        uint64_t start = stamp();
        bool ok = kind ? launcher_glass(&g, src, dst, w * .22f, .2f, 16)
                       : launcher_rim(dst, w, h, w * .35f, 2.75f, 0x3c101623, true);
        uint64_t elapsed = stamp() - start;
        if (!ok) abort();
        unsigned hash = 2166136261u;
        for (int j = 0; j < w*h; ++j) hash = (hash ^ dst[j]) * 16777619u;
        if (i == -2) signature = hash;
        if (signature != hash) abort();
        if (i < 0) continue;
        int j = i;
        while (j && time[j-1] > elapsed) { time[j] = time[j-1]; --j; }
        time[j] = elapsed;
    }
#ifdef DUMP_PIXELS
    if (fwrite(dst, sizeof *dst, w*h, stdout) != (size_t)(w*h)) abort();
    fprintf(stderr, "%s %dx%d %08x median %.3f ms\n", kind ? "glass" : "rim", w, h, signature, time[N/2]*1e-6);
#else
    printf("%s %dx%d %08x median %.3f ms\n", kind ? "glass" : "rim", w, h, signature, time[N/2]*1e-6);
#endif
}
int main(void) {
    for (unsigned i = 0; i < W * H; ++i) src[i] = i * 0xab341c03u;
    measure(194,194,0);
    measure(432,432,0);
    measure(194,432,1);
    measure(432,432,1);
}
