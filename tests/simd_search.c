// SPDX-License-Identifier: GPL-3.0-only
// Compile on its own (tools/simd/search.sh). Keep dispatch overrides local
// to this translation unit so release builds have no test switches.
#include "../native/search.c"
#include <assert.h>
#include <stdio.h>
#include <sys/mman.h>
#include <time.h>
#include <unistd.h>

// Reuse the independent brute-force oracle and malformed direct-buffer tests
// with each supported kernel, including the scalar path.
#define main search_suite
#include "search.c"
#undef main

struct variant {
    const char *name;
    search_scan scan;
};

static int variants(struct variant *list) {
    int n = 0;
    list[n++] = (struct variant){"KMP", NULL};
    search_scan selected = batch_scan();
#if defined(__x86_64__) || defined(__i386__)
    if (selected == scan_sse42 || selected == scan_avx2)
        list[n++] = (struct variant){"SSE4.2", scan_sse42};
    if (selected == scan_avx2)
        list[n++] = (struct variant){"AVX2", scan_avx2};
#elif defined(GA_SEARCH_NEON)
    if (selected)
        list[n++] = (struct variant){"NEON", scan_neon};
#ifdef GA_SEARCH_SVE
    if (selected == scan_sve)
        list[n++] = (struct variant){"SVE", scan_sve};
#endif
#endif
    assert(selected == list[n - 1].scan);
    return n;
}

// End the last complete or partial vector exactly at an inaccessible page.
// Cover every lane, naturally aligned UTF-16 at odd vector offsets, high bits,
// embedded NUL, overlapping first/last vectors and nonzero scan starts.
static void boundaries_simd(search_scan scan) {
    long page = sysconf(_SC_PAGESIZE);
    assert(page >= 4096);
    uint8_t *map = mmap(NULL, 2 * page, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
    assert(map != MAP_FAILED && !mprotect(map + page, page, PROT_NONE));
    uint16_t q[67] = {0xd83d};
    const int lengths[] = {1, 2, 3, 8, 17, 67};
    for (size_t k = 0; k < sizeof lengths / sizeof *lengths; k++) {
        int len = lengths[k];
        for (int stop = 1; stop <= 265; ++stop) {
            int units = stop + len - 1;
            uint16_t *t = (uint16_t *)(map + page) - units;
            memset(t, 0, units * sizeof *t);
            for (int at = 0; at <= stop; ++at) {
                if (at < stop)
                    t[at] = q[0];
                int begin = at % 17;
                assert(scan(t, begin, stop, q, len) == scan_tail(t, begin, stop, q, len));
                if (at < stop)
                    t[at] = 0;
            }
        }
    }
    assert(!munmap(map, 2 * page));
}

// A candidate straddles an empty label, followed by a false positive whose
// suffix overlaps a real hit. Check exact/prefix/contains ties and stable order.
static void overlap(void) {
    uint16_t t[] = {'x','x','x','a', 'b','a','a','a','b','a', 'a','b','a', 'a','b','a','x'};
    int32_t ends[] = {4, 4, 10, 13, 17}, order[] = {3, 4, 2};
    uint16_t q[] = {'a','b','a'};
    struct search_batch b = {5, t, 17, ends, NULL, NULL};
    direct(b, q, 3, order, 3);
}

static int64_t cpu_ns(void) {
    struct timespec t;
    assert(!clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t));
    return (int64_t)t.tv_sec * 1000000000 + t.tv_nsec;
}

static int by_time(const void *a, const void *b) {
    int64_t x = *(const int64_t *)a, y = *(const int64_t *)b;
    return (x > y) - (x < y);
}

// Time complete, allocation-free search_direct calls on one reusable packed
// catalog. Rotate the variant order for each query and compare all output IDs.
static void bench(const struct variant *list, int count, bool suggest) {
    enum { N = 1024, LIMIT = 24, RUNS = 1080 };
    static const char *const words[] = {
        "camera", "pro", "notes", "mail", "reader", "gallery", "calculator", "calendar",
        "game", "weather", "podcast", "music", "studio", "app", "browser", "bank"
    };
    static const char *const queries[] = {
        "c", "ca", "cam", "camera", "mail", "note", "a", "z", "pro", "stu", "reader", "ccx"
    };
    int32_t ends[N], expected[N], units = 0;
    uint16_t labels[N * LIMIT];
    uint32_t seed = 91;
    for (int i = 0; i < N; ++i) {
        for (int part = 0; part < 2; ++part) {
            if (part)
                labels[units++] = ' ';
            seed = seed * 1664525u + 1013904223u;
            const char *s = words[seed >> 28];
            while (*s)
                labels[units++] = (uint16_t)*s++;
        }
        ends[i] = units;
    }
    int bytes = SEARCH_HEADER + (suggest ? 36 : 9) * N + 6 * LIMIT + 2 * units;
    uint8_t *data = calloc(1, bytes);
    assert(data);
    int32_t header[] = {SEARCH_FORMAT, bytes, N, units, LIMIT, suggest};
    memcpy(data, header, sizeof header);
    int32_t *order = (int32_t *)(data + SEARCH_HEADER);
    memcpy(order + N, ends, sizeof ends);
    uint8_t *p = data + SEARCH_HEADER + 8 * N;
    if (suggest) {
        for (int i = 0; i < N; ++i) {
            ((int64_t *)p)[i] = NOW - (i % 17) * DAY;
            ((int32_t *)(p + 24 * N))[i] = i % 51;
        }
        p += 28 * N;
    }
    uint16_t *query = (uint16_t *)(p + 4 * LIMIT);
    memcpy(query + LIMIT, labels, (size_t)units * sizeof *labels);
    enum { QUERIES = sizeof queries / sizeof *queries, WARMUP = 3 * QUERIES };
    int64_t times[3][RUNS];
    for (int r = 0; r < RUNS + WARMUP; ++r) {
        const char *s = queries[r % QUERIES];
        int len = (int)strlen(s), hits = -1;
        for (int j = 0; j < len; ++j)
            query[j] = (uint16_t)s[j];
        for (int j = 0; j < count; ++j) {
            // Let each kernel run first for each query equally often.
            int k = (r + r / QUERIES + j) % count;
            cached_scan = list[k].scan;
            int64_t start = cpu_ns();
            int found = search_direct(data, bytes, len, suggest, NOW);
            int64_t elapsed = cpu_ns() - start;
            assert(found >= 0 && found <= N);
            if (!j) {
                hits = found;
                memcpy(expected, order, hits * sizeof *order);
            } else {
                assert(found == hits && !memcmp(expected, order, hits * sizeof *order));
            }
            if (r >= WARMUP)
                times[k][r - WARMUP] = elapsed;
        }
    }
    for (int k = 0; k < count; ++k) {
        qsort(times[k], RUNS, sizeof(int64_t), by_time);
        printf("%-7s %-6s prefetch=%dB  p50=%6.2f us  p99=%6.2f us\n",
               suggest ? "ranked" : "library", list[k].name, (int)GA_PREFETCH_DISTANCE,
               times[k][RUNS / 2] / 1000., times[k][RUNS * 99 / 100] / 1000.);
    }
    free(data);
}

int main(int argc, char **argv) {
    struct variant list[3];
    int count = variants(list);
    for (int i = 0; i < count; ++i) {
        cached_scan = list[i].scan;
        if (list[i].scan)
            boundaries_simd(list[i].scan);
        overlap();
        assert(search_suite() == 0);
        printf("%s search passed%s\n", list[i].name, i == count - 1 ? " (runtime choice)" : "");
    }
    if (argc == 2 && !strcmp(argv[1], "--bench")) {
        bench(list, count, false);
        bench(list, count, true);
    }
    return 0;
}
