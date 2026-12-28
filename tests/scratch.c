// SPDX-License-Identifier: GPL-3.0-only
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "glass/mobile.h"
#include <assert.h>
#include <errno.h>
#include <pthread.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>

enum { MIB = 1024 * 1024, LIMIT = 3 * MIB, THREADS = 4 };
static size_t page_size;

static void empty(struct area a) {
    assert(!a.base && !a.len && !a.used && !a.mapped);
}

static struct area acquire(size_t bytes) {
    struct area a = scratch_new(bytes);
    assert(a.base && !((uintptr_t)a.base % 64));
    assert(a.len >= bytes && a.used == 0);
    return a;
}

static void release(struct area *a) {
    scratch_free(a);
    empty(*a);
}

static void disjoint(struct area a, struct area b) {
    uintptr_t x = (uintptr_t)a.base, y = (uintptr_t)b.base;
    assert(x < y ? y - x >= a.len : x - y >= b.len);
}

// Use the advertised capacity, which can exceed the request on a cache hit.
// Never assume a fresh mapping or read old contents after reacquisition.
static void fill(struct area *a, uint8_t tag) {
    uint8_t *p = take(a, a->len);
    assert(p == a->base && a->used == a->len);
    memset(p, tag, a->len);
    assert(!take(a, 1) && a->used == a->len);
}

static void check(struct area a, uint8_t tag) {
    assert(a.used == a.len);
    for (size_t i = 0; i < a.len; i++)
        assert(a.base[i] == tag);
}

// Query mapping lifetime without dereferencing a freed span or requiring
// mmap to choose any particular address. Only probe between synchronized
// phases with no intervening allocations that could reuse the address.
struct pages {
    uintptr_t first, last;
};

static struct pages pages_of(struct area a) {
    uintptr_t start = (uintptr_t)a.base, end = start + a.len - 1;
    return (struct pages){start - start % page_size, end - end % page_size};
}

static bool mapped(uintptr_t page) {
    unsigned char state;
    if (mincore((void *)page, 1, &state) == 0)
        return true; // Whether that page is resident is immaterial.
    assert(errno == ENOMEM);
    return false;
}

static bool retained(struct pages p) {
    bool first = mapped(p.first);
    assert(first == mapped(p.last));
    return first;
}

static void reuse_and_alignment(void) {
    scratch_trim();
    struct area zero = scratch_new(0);
    empty(zero);
    release(&zero);

    empty(scratch_dense(0));
    struct area full = scratch_dense(131072);
    fill(&full, 0x61);
    struct pages populated = pages_of(full);
    release(&full);
    assert(retained(populated));
    struct area reused = acquire(65536);
    assert((uintptr_t)reused.base == populated.first);
    release(&reused);
    scratch_trim();

    struct area a = acquire(8 * page_size + 37);
    fill(&a, 0xdb);
    struct pages parked = pages_of(a);
    release(&a);
    empty(scratch_new(0));
    release(&a); // An empty area must not evict the spare.
    assert(retained(parked));

    const size_t sizes[] = {1, 63, 64, 65, 127, 128, 129, 7};
    uint8_t *pieces[sizeof sizes / sizeof sizes[0]];
    a = acquire(1025);
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
        size_t before = a.used;
        assert(!take(&a, SIZE_MAX) && a.used == before);
        size_t aligned = (before + 63) & ~(size_t)63;
        if (aligned != before) {
            // Raw bytes fit, but the padding does not. Retry a smaller take.
            assert(!take(&a, a.len - before) && a.used == before);
        }
        pieces[i] = take(&a, sizes[i]);
        assert(pieces[i] == a.base + aligned && (uintptr_t)pieces[i] % 64 == 0);
        assert(a.used == aligned + sizes[i]);
        memset(pieces[i], (int)i + 1, sizes[i]);
    }
    size_t pos = (a.used + 63) & ~(size_t)63;
    assert(pos < a.len);
    uint8_t *tail = take(&a, a.len - pos);
    assert(tail == a.base + pos && a.used == a.len);
    memset(tail, 0x7f, a.len - pos);
    assert(!take(&a, 1) && a.used == a.len);
    for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++)
        for (size_t j = 0; j < sizes[i]; j++)
            assert(pieces[i][j] == i + 1);
    release(&a);
    scratch_trim();
}

static void retention(void) {
    for (int reverse = 0; reverse < 2; reverse++) {
        struct area a[2] = {acquire(3 * page_size), acquire(11 * page_size)};
        disjoint(a[0], a[1]);
        struct pages p[2] = {pages_of(a[0]), pages_of(a[1])};
        fill(&a[0], 0x51);
        fill(&a[1], 0x52);
        release(&a[reverse]);
        release(&a[1 - reverse]);
        assert(retained(p[0]) != retained(p[1])); // Exactly one spare.
        scratch_trim();
        scratch_trim();
        assert(!retained(p[0]) && !retained(p[1]));
    }
    // Probe both sides of the retention cap. Releasing a larger, ineligible
    // mapping must not displace a cacheable one.
    struct area small = acquire(LIMIT - 1), big = acquire(LIMIT + 1);
    disjoint(small, big);
    struct pages keep = pages_of(small), drop = pages_of(big);
    fill(&small, 0xad);
    fill(&big, 0xba);
    release(&small);
    release(&big);
    assert(retained(keep) && !retained(drop));
    scratch_trim();
    assert(!retained(keep));
}

static void idle(void) {
    scratch_trim();
    scratch_idle();
    struct area live = acquire(9000);
    fill(&live, 0x4a);
    struct area spare = acquire(1024*1024);
    fill(&spare, 0x52);
    struct pages p = pages_of(spare);
    release(&spare);
    scratch_idle();
    // MADV_DONTNEED keeps the reservation, but only dirty parked
    // pages may disappear. A checked-out buffer must remain intact.
    if (retained(p)) {
        unsigned char resident;
        assert(!mincore((void *)p.last, page_size, &resident));
        assert(!(resident & 1));
    }
    // A small lens after idle exposes only the retained prefix. A
    // second idle has no new pages to evict. The next large job can grow
    // into the same mapping without ever touching an active allocation.
    if (retained(p)) {
        struct area lens = acquire(128*1024);
        assert(lens.len == 256*1024 && lens.mapped == MIB);
        assert(pages_of(lens).first == p.first);
        fill(&lens,0x8d);
        release(&lens);
        scratch_idle();
        struct area medium = acquire(512*1024);
        assert(medium.len == 512*1024 && medium.mapped == MIB);
        fill(&medium,0x63);
        release(&medium);
        scratch_idle();
        unsigned char present;
        assert(!mincore((void *)(p.first+512*1024-page_size), page_size, &present));
        assert(!(present & 1));
    }
    check(live, 0x4a);
    spare = acquire(1024*1024);
    fill(&spare, 0x75);
    check(spare, 0x75);
    release(&spare);
    release(&live);
    scratch_trim();
}

static void nested(void) {
    struct area outer = acquire(8193), middle = acquire(65537), inner = acquire(4097);
    disjoint(outer, middle);
    disjoint(outer, inner);
    disjoint(middle, inner);
    fill(&outer, 0xa1);
    fill(&middle, 0xb2);
    fill(&inner, 0xc3);
    release(&middle);
    struct area replacement = acquire(513);
    disjoint(outer, replacement);
    disjoint(inner, replacement);
    fill(&replacement, 0xd4);
    check(outer, 0xa1);
    check(inner, 0xc3);
    release(&outer);
    scratch_trim(); // Still two checked-out areas.
    check(inner, 0xc3);
    check(replacement, 0xd4);
    release(&replacement);
    release(&inner);
    scratch_trim();
}

static void resize_cycles(void) {
    const size_t sizes[] = {1, 63, 64, 65, page_size - 1, page_size, page_size + 1, 31,
                            2 * MIB + 17, 4097, LIMIT - 1, LIMIT, LIMIT + 1, 1, 4 * MIB + 99, 127};
    for (unsigned pass = 0; pass < 8; pass++) {
        for (size_t i = 0; i < sizeof sizes / sizeof sizes[0]; i++) {
            struct area a = acquire(sizes[i]);
            uint8_t tag = (uint8_t)(1 + i + pass * 17);
            fill(&a, tag);
            if ((pass + i) % 4 == 0)
                scratch_trim();
            check(a, tag);
            release(&a);
            if ((pass + i) % 5 == 0)
                scratch_trim();
        }
    }
    scratch_trim();
}

static pthread_barrier_t barrier;
static struct area live[THREADS][2];

static void rendezvous(void) {
    int rc = pthread_barrier_wait(&barrier);
    assert(rc == 0 || rc == PTHREAD_BARRIER_SERIAL_THREAD);
}

static void count_rows(void *ctx, int begin, int end) {
    unsigned *rows = ctx;
    for (int i = begin; i < end; i++)
        rows[i]++;
}

// Multiple owners can trim, restart and exit while another owner is baking.
// The same coverage is required if the cpuset only allows serial rendering.
static void tiles(unsigned id) {
    unsigned rows[63] = {};
    for (unsigned cycle = 0; cycle < 3; cycle++) {
        start_tiles();
        raster_compute(count_rows, rows, 63, 4096);
        scratch_trim();
        raster_compute(count_rows, rows, 63, 4096);
        for (int i = 0; i < 63; i++)
            assert(rows[i] == (cycle + 1) * 2);
        unsigned odd[7] = {};
        raster_compute(count_rows, odd, 7, 65536);
        for (int i = 0; i < 7; i++)
            assert(odd[i] == 1);
        if (cycle != 2 || id % 2 == 0)
            stop_tiles(); // Other threads exercise the key destructor.
    }
}

static void *worker(void *arg) {
    unsigned id = *(unsigned *)arg;
    rendezvous(); // Race the first initialization of the thread-local cache.
    struct area warm = acquire(8 * page_size + id);
    fill(&warm, (uint8_t)(id + 1));
    struct pages p = pages_of(warm);
    release(&warm);
    rendezvous();
    if (id == 0)
        scratch_trim();
    rendezvous();
    assert(retained(p) == (id != 0));
    rendezvous();

    for (unsigned round = 0; round < 48; round++) {
        struct area *a = live[id];
        a[0] = acquire(257 + ((round + id) % 13) * 4096);
        a[1] = acquire(97 + ((round * 5 + id) % 19) * 8192);
        rendezvous();
        // All descriptors remain read-only until all eight spans are checked.
        if (id == 0)
            for (unsigned i = 0; i < 2 * THREADS; i++)
                for (unsigned j = 0; j < i; j++)
                    disjoint(live[i / 2][i % 2], live[j / 2][j % 2]);
        rendezvous();
        uint8_t tag = (uint8_t)(1 + round + id * 50);
        fill(&a[0], tag);
        fill(&a[1], (uint8_t)~tag);
        rendezvous();
        unsigned first = (round + id) % 2;
        check(a[first], first ? (uint8_t)~tag : tag);
        release(&a[first]);
        if ((round + id) % 3 == 0)
            scratch_trim();
        rendezvous();
        check(a[1 - first], first ? tag : (uint8_t)~tag);
        release(&a[1 - first]);
    }
    tiles(id);
    struct area last = acquire(4096);
    release(&last);
    // Exercise normal exit both with and without a parked allocation.
    if (id % 2)
        scratch_trim();
    return nullptr;
}

static void threaded(void) {
    pthread_t threads[THREADS];
    unsigned ids[THREADS];
    assert(!pthread_barrier_init(&barrier, nullptr, THREADS));
    for (unsigned i = 0; i < THREADS; i++) {
        ids[i] = i;
        assert(!pthread_create(&threads[i], nullptr, worker, &ids[i]));
    }
    for (unsigned i = 0; i < THREADS; i++)
        assert(!pthread_join(threads[i], nullptr));
    assert(!pthread_barrier_destroy(&barrier));
}

int main(void) {
    long page = sysconf(_SC_PAGESIZE);
    assert(page > 0);
    page_size = (size_t)page;
    threaded();
    reuse_and_alignment();
    retention();
    idle();
    nested();
    resize_cycles();
    return 0;
}
