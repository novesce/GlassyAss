// SPDX-License-Identifier: GPL-3.0-only
// Compare this file against two revisions of native/icon_cache.c with
// gcc -std=gnu23 -O3 -Inative native/icon_cache.c tools/bench-icon-refresh.c -lm
// Run in a writable directory on the same filesystem for both revisions.
#include "icon_cache.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/resource.h>
#include <time.h>
#include <unistd.h>

enum { EDGE = 160, COUNT = 336, RUNS = 12, CHANGED = 141 };
static unsigned char rgba[EDGE * EDGE * 4];

int main(void) {
    char directory[] = "icon-bench.XXXXXX";
    if (!mkdtemp(directory)) return EXIT_FAILURE;
    struct icon_cache *cache = icon_cache_open(directory, EDGE, 7);
    assert(cache);
    for (int i = 0; i < COUNT; ++i) {
        memset(rgba, i, sizeof rgba);
        assert(icon_cache_put(cache, (struct icon_key){i, 1}, rgba, EDGE*4));
    }
    assert(icon_cache_close(cache));
    struct rusage before, after;
    getrusage(RUSAGE_SELF, &before);
    clock_t start = clock();
    for (int i = 0; i < RUNS; ++i) {
        cache = icon_cache_open(directory, EDGE, 7);
        assert(cache);
        assert(icon_cache_put(cache, (struct icon_key){CHANGED, 2+i}, rgba, EDGE*4));
        assert(icon_cache_close(cache));
    }
    clock_t elapsed = clock() - start;
    getrusage(RUSAGE_SELF, &after);
    printf("%d sparse updates CPU %.2f ms, minor faults %ld\n",
           RUNS, 1000.0*elapsed/CLOCKS_PER_SEC, after.ru_minflt-before.ru_minflt);

    // Validate all bytes outside the timed section.
    cache = icon_cache_open(directory, EDGE, 7);
    assert(cache);
    for (int i = 0; i < COUNT; ++i) {
        struct icon_key key = {i, i == CHANGED ? RUNS+1 : 1};
        assert(icon_cache_get(cache, key, rgba, EDGE*4));
        unsigned char expected = i == CHANGED ? COUNT-1 : i;
        for (size_t k = 0; k < sizeof rgba; ++k) assert(rgba[k] == expected);
    }
    assert(icon_cache_close(cache));
    char name[sizeof directory + sizeof ICON_CACHE_FILE + 1];
    snprintf(name, sizeof name, "%s/%s", directory, ICON_CACHE_FILE);
    return unlink(name) || rmdir(directory);
}
