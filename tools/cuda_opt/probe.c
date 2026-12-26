// SPDX-License-Identifier: GPL-3.0-only
// Small Linux CPU probe. Never substitute these measurements for Android data.
#include "home.h"
#include "dialplan.h"
#include "search.h"
#include <assert.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

enum { items = 2048, units = 10, samples = 400 };
static int64_t now(void) {
    struct timespec ts;
    if (clock_gettime(CLOCK_MONOTONIC, &ts) != 0) abort();
    return (int64_t)ts.tv_sec * 1000000000 + ts.tv_nsec;
}

static int compare(const void *a, const void *b) {
    int64_t x = *(const int64_t *)a, y = *(const int64_t *)b;
    return (x > y) - (x < y);
}

static int64_t p99(int64_t *times) {
    qsort(times, samples, sizeof(*times), compare);
    return times[(99 * samples + 99) / 100 - 1];
}

static long pss_kib(void) {
    FILE *file = fopen("/proc/self/smaps_rollup", "r");
    if (!file) return 0;
    char line[256];
    long kib = 0;
    while (fgets(line, sizeof line, file) && sscanf(line, "Pss: %ld", &kib) != 1) {}
    fclose(file);
    return kib;
}

// Verify actual output bytes outside timed sections across all profiles.
static uint64_t digest = 0;
static void observe(const void *data, size_t size) {
    const unsigned char *p = data;
    for (size_t i = 0; i < size; i++) digest = digest * 31 + p[i];
}

int main(void) {
    int64_t frame[samples], search[samples];
    int64_t start = now();
    // Build the real packed, UTF-16 search_direct input in a fresh process.
    const int bytes = SEARCH_HEADER + 9 * items + 6 * units + 2 * items * units;
    int32_t *data = calloc(1, bytes);
    assert(data);
    data[0] = SEARCH_FORMAT;
    data[1] = bytes;
    data[2] = items;
    data[3] = items * units;
    data[4] = units;
    int32_t *order = data + SEARCH_HEADER / 4, *ends = order + items;
    uint16_t *query = (uint16_t *)(ends + items + units), *labels = query + units;
    for (int i = 0; i < items; i++) {
        ends[i] = (i + 1) * units;
        uint16_t *text = labels + i * units;
        for (int j = 0; j < units; j++) {
            text[j] = j < 6 ? "entry "[j] : '0' + (i / (int[]){1000, 100, 10, 1}[j - 6]) % 10;
        }
    }
    int64_t index_ns = now() - start;
    struct home state = {0};
    struct dial_buffer batch = {};
    assert(dial_padding(&batch) == 0);
    struct command *commands = batch.scene;
    struct dial_row *rows = batch.draw;
    unsigned char folders[items] = {};
    for (int i = 4; i < items; i += 13) folders[i] = 1;
    struct dial_view view = {.width = 1080, .height = 2340, .glass_width = 756, .glass_height = 1638,
        .density = 2.8125f, .baseline = 37, .folder_unit = 1.5f, .roundness = 50,
        .search_width = 110, .search_baseline = 7, .folders = folders, .item_count = items,
        .controls = LIVE_SECONDS | TITLE_LEFT | TITLE_RIGHT | HAS_ACCENT | PAN_SKY};
    struct grid grid = grid_make(1080, 2340, 2.8125f, 111, 42, 4, true, 100);
    home_resize(&state, grid, items, false);
    for (int i = 0; i < samples; i++) {
        int64_t tick = 1000000000LL + 8333333LL * i;
        if (i % 100 == 0) input(&state, PAGE, i % 200 ? 1 : -1, 0, tick);
        view.retained = i >= samples / 2;
        view.elapsed = i % 100 < 90 ? -1 : (i % 100 - 90) * 8;
        start = now();
        int n = render(&state, commands, tick);
        bool ok = dial_frame(&view, commands, n, rows);
        frame[i] = now() - start;
        assert(ok && n > 0 && n < MAX_COMMANDS);
        observe(commands, n * sizeof(*commands));
        observe(rows, n * sizeof(*rows));
        query[0] = '0' + i % 10;
        query[1] = '0' + (i / 10) % 10;
        query[2] = i % 2 ? 'x' : '2';
        start = now();
        int hits = search_direct(data, bytes, 3, false, 0);
        search[i] = now() - start;
        assert(hits >= 0 && hits <= items && (i % 2 ? !hits : hits > 0));
        observe(&hits, sizeof hits);
        observe(order, hits * sizeof(*order));
    }
    printf("%" PRId64 " %" PRId64 " %" PRId64 " %ld %" PRIu64 "\n",
           p99(frame), p99(search), index_ns, pss_kib(), digest);
    free(data);
}
