// SPDX-License-Identifier: GPL-3.0-only
#include "gnu23.h"
#include "power.h"
#include "icon_cache.h"
#include "ported.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/file.h>
#include <sys/mman.h>
#if defined(__linux__) && __has_include(<linux/fs.h>)
#include <sys/ioctl.h>
#include <linux/fs.h>
#endif
#include <sys/stat.h>
#include <sys/uio.h>
#include <unistd.h>

#define TEMP_FILE ICON_CACHE_FILE ".tmp"
#define MAGIC UINT64_C(0x474149434f4e0001)

// Native-endian, disposable format. Fixed-size packed RGBA planes follow the
// header and directory. No serialized pointers, file offsets or app names.
struct header {
    uint64_t magic, context;
    uint32_t edge, count;
    uint64_t check;
};
struct record {
    struct icon_key key;
    uint64_t check;
};
static_assert(sizeof(struct header) == 32 && sizeof(struct record) == 24, "cache layout");

struct icon_cache {
    int dir, source;
    unsigned edge, count, capacity, victim;
    uint64_t context;
    size_t bytes, mapped;
    const uint8_t *file;
    uint8_t *changes;
    unsigned staged, limit;
    unsigned mask;
    uint16_t *plane; // dense staging index + 1, zero for mapped originals
    uint16_t *table; // index + 1, zero ends a probe
    struct icon_provider provider;
    union source {
        const uint8_t *pixels;
        void *image;
    } *data;
    bool *used;
    struct record *entries;
};

// Non-cryptographic integrity check. Four independent streams keep large
// bitmap reads sequential. memcpy permits unaligned rows on either ABI.
[[gnu::const, gnu::always_inline]]
static inline uint64_t mix(uint64_t x) {
    x ^= x >> 30;
    x *= UINT64_C(0xbf58476d1ce4e5b9);
    x ^= x >> 27;
    x *= UINT64_C(0x94d049bb133111eb);
    return x ^ (x >> 31);
}

[[gnu::const, gnu::always_inline]]
static inline uint64_t lane(uint64_t state, uint64_t value) {
    uint64_t product = (state ^ value) * UINT64_C(0x9e3779b185ebca87);
    return (product << 29) | (product >> 35);
}

[[gnu::hot]]
uint64_t icon_cache_hash(const void *data, size_t size, uint64_t seed) {
    const uint8_t *p = data;
    uint64_t a = seed ^ size, b = ~seed, c = size, d = ~c;
    while (size >= 32) {
        uint64_t v[4];
        memcpy(v, p, 32);
        a = lane(a, v[0]);
        b = lane(b, v[1]);
        c = lane(c, v[2]);
        d = lane(d, v[3]);
        size -= 32;
        p += 32;
    }
    a = mix(mix(a) + b) ^ mix(mix(c) + d);
    while (size--)
        a = lane(a, *p++);
    return mix(a);
}

static unsigned probe(const struct icon_cache *c, uint64_t activity) {
    unsigned slot = mix(activity) & c->mask;
    while (c->table[slot] && c->entries[c->table[slot] - 1].key.activity != activity)
        slot = (slot + 1) & c->mask;
    return slot;
}

static uint64_t directory_check(const struct header *h, const void *entries) {
    uint64_t seed = icon_cache_hash(h, offsetof(struct header, check), MAGIC);
    return icon_cache_hash(entries, h->count * sizeof(struct record), seed);
}

static bool load(struct icon_cache *c, int fd) {
    struct stat st;
    if (fstat(fd, &st) || !S_ISREG(st.st_mode) || st.st_size < (off_t)sizeof(struct header) ||
        st.st_size > ICON_CACHE_LIMIT)
        return false;
    c->mapped = (size_t)st.st_size;
    void *map = mmap(nullptr, c->mapped, PROT_READ, MAP_PRIVATE, fd, 0);
    if (map == MAP_FAILED)
        return false;
    c->file = map;
    struct header h;
    memcpy(&h, map, sizeof h);
    if (h.magic != MAGIC || h.context != c->context || h.edge != c->edge ||
        !h.count || h.count > c->capacity ||
        c->mapped != sizeof h + h.count * (sizeof(struct record) + c->bytes))
        return false;
    const uint8_t *entries = c->file + sizeof h;
    if (directory_check(&h, entries) != h.check)
        return false;
    memcpy(c->entries, entries, h.count * sizeof(struct record));
    const uint8_t *data = entries + h.count * sizeof(struct record);
    for (unsigned i = 0; i < h.count; i++) {
        unsigned slot = probe(c, c->entries[i].key.activity);
        if (c->table[slot])
            return false;
        c->table[slot] = i + 1;
        c->data[i].pixels = data + i * c->bytes;
    }
    c->count = h.count;
#ifdef MADV_WILLNEED
    // Hint only after validating the complete index. Start at the page
    // containing the first icon (including on 16 KiB Android devices).
    // No prefaulting or waits for completion on the scan worker.
    const size_t limit = current_budget().prefetch;
    long page = limit ? sysconf(_SC_PAGESIZE) : 0;
    if (page > 0) {
        size_t start = (size_t)(data - c->file);
        start -= start % (size_t)page;
        size_t length = c->mapped - start;
        (void)madvise((uint8_t *)map + start, gnu_min(length, limit), MADV_WILLNEED);
    }
#endif
    return true;
}

struct icon_cache *icon_cache_open(const char *directory, unsigned edge, uint64_t context) {
    return icon_cache_open_bounded(directory, edge, context, ICON_CACHE_LIMIT);
}

struct icon_cache *icon_cache_open_bounded(const char *directory, unsigned edge, uint64_t context,
                                          size_t staging_bytes) {
    if (!directory || !edge || edge > 512)
        return nullptr;
    int dir = open(directory, O_DIRECTORY | O_RDONLY | O_NOFOLLOW | O_CLOEXEC);
    if (dir < 0)
        return nullptr;
    // The 40 MiB file limit usually binds well before 4096 entries.
    // Allocate the parallel arrays together in descending alignment order.
    size_t bytes = (size_t)edge * edge * 4;
    unsigned capacity = gnu_min((unsigned)((ICON_CACHE_LIMIT - sizeof(struct header)) /
                                           (sizeof(struct record) + bytes)), ICON_CACHE_ENTRIES);
    unsigned slots = 1;
    while (slots < 2 * capacity) slots *= 2;
    size_t per = sizeof(struct record) + sizeof(union source) + sizeof(uint16_t) + sizeof(bool);
    struct icon_cache *c = calloc(1, sizeof *c + per * capacity + slots * sizeof(uint16_t));
    if (!c) {
        close(dir);
        return nullptr;
    }
    c->dir = dir;
    c->source = -1;
    c->edge = edge;
    c->context = context;
    c->bytes = bytes;
    c->capacity = capacity;
    c->mask = slots - 1;
    c->entries = (void *)(c + 1);
    c->data = (void *)(c->entries + capacity);
    c->plane = (void *)(c->data + capacity);
    c->table = c->plane + capacity;
    c->used = (void *)(c->table + slots);
    size_t planes = staging_bytes / c->bytes;
    c->limit = planes < c->capacity ? (unsigned)planes : c->capacity;
    int fd = openat(dir, ICON_CACHE_FILE, O_RDONLY | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK);
    if (fd >= 0) {
        if (load(c, fd)) {
            // Hold the verified inode, even if another scan replaces the cache.
            c->source = fd;
            return c;
        }
        if (c->file) {
            munmap((void *)c->file, c->mapped);
            c->file = nullptr;
            memset(c->table, 0, slots * sizeof *c->table);
        }
        close(fd);
    }
    return c;
}

unsigned icon_cache_edge(const struct icon_cache *c) {
    return c ? c->edge : 0;
}

static void copy_rows(uint8_t *out, size_t dst, const uint8_t *in, size_t src, unsigned edge) {
    size_t row = edge * 4u;
    if (dst == row && src == row) {
        memcpy(out, in, row * edge);
        return;
    }
    for (unsigned y = 0; y < edge; y++)
        memcpy(out + y * dst, in + y * src, row);
}

static bool valid(const struct icon_cache *c, const void *data, size_t stride) {
    return c && data && stride >= c->edge * 4u && stride <= SIZE_MAX / c->edge;
}

static unsigned lookup(struct icon_cache *c, struct icon_key key, bool verify) {
    unsigned pos = c->table[probe(c, key.activity)];
    if (!pos || c->entries[pos - 1].key.revision != key.revision)
        return 0;
    unsigned i = pos - 1;
    if (verify && !c->used[i]) {
        if (icon_cache_hash(c->data[i].pixels, c->bytes, key.revision) != c->entries[i].check)
            return 0;
        c->used[i] = true;
    }
    return pos;
}

bool icon_cache_match(struct icon_cache *c, struct icon_key key, bool verify) {
    return c && lookup(c, key, verify);
}

bool icon_cache_get(struct icon_cache *c, struct icon_key key, void *rgba, size_t stride) {
    if (!valid(c, rgba, stride))
        return false;
    unsigned pos = lookup(c, key, true);
    if (!pos)
        return false;
    unsigned i = pos - 1;
    if (c->provider.copy && c->plane[i])
        return c->provider.copy(c->provider.context, c->data[i].image, c->edge, rgba, stride);
    copy_rows(rgba, stride, c->data[i].pixels, c->edge * 4u, c->edge);
    return true;
}

// Reinsert the tail of a probe cluster after evicting an untouched activity.
static void remove_slot(struct icon_cache *c, uint64_t activity) {
    unsigned slot = probe(c, activity);
    c->table[slot] = 0;
    while (c->table[slot = (slot + 1) & c->mask]) {
        unsigned pos = c->table[slot];
        c->table[slot] = 0;
        c->table[probe(c, c->entries[pos - 1].key.activity)] = pos;
    }
}

static bool same_pixels(const struct icon_cache *c, unsigned i, const uint8_t *rgba, size_t stride) {
    size_t row = c->edge * 4u;
    for (unsigned y = 0; y < c->edge; ++y)
        if (memcmp(c->data[i].pixels + y * row, rgba + y * stride, row))
            return false;
    // A matching input must still repair a corrupt checksum.
    return c->used[i] || icon_cache_hash(c->data[i].pixels, c->bytes, c->entries[i].key.revision)
                            == c->entries[i].check;
}

static unsigned reserve(struct icon_cache *c, struct icon_key key, unsigned slot) {
    unsigned pos = c->table[slot];
    // Never evict an old entry for a write we cannot stage. A later scan
    // can populate the remaining misses without losing this scan's hits.
    if (c->staged == c->limit && (!pos || !c->plane[pos - 1]))
        return ICON_CACHE_ENTRIES;
    if (!pos && c->count == c->capacity) {
        while (c->victim < c->count && c->used[c->victim])
            c->victim++;
        if (c->victim == c->count)
            return ICON_CACHE_ENTRIES;
    }
    unsigned i;
    if (pos)
        i = pos - 1;
    else if (c->count < c->capacity)
        i = c->count++;
    else {
        i = c->victim++;
        remove_slot(c, c->entries[i].key.activity);
        slot = probe(c, key.activity);
    }
    if (!c->plane[i])
        c->plane[i] = ++c->staged;
    c->used[i] = true;
    c->table[slot] = i + 1;
    return i;
}

bool icon_cache_defer(struct icon_cache *c, struct icon_key key, void *image,
                      struct icon_provider provider) {
    if (!c || !image || !provider.copy || !provider.release || c->changes)
        return false;
    if (c->provider.copy && (c->provider.context != provider.context ||
        c->provider.copy != provider.copy || c->provider.release != provider.release))
        return false;
    unsigned slot = probe(c, key.activity);
    unsigned pos = c->table[slot];
    bool replace = pos && c->plane[pos - 1];
    unsigned i = reserve(c, key, slot);
    if (i == ICON_CACHE_ENTRIES)
        return false;
    if (replace)
        provider.release(provider.context, c->data[i].image);
    c->provider = provider;
    c->data[i].image = image;
    c->entries[i] = (struct record){key, 0};
    return true;
}

bool icon_cache_put(struct icon_cache *c, struct icon_key key, const void *rgba, size_t stride) {
    if (!valid(c, rgba, stride) || c->provider.copy)
        return false;
    unsigned slot = probe(c, key.activity);
    unsigned pos = c->table[slot];
    if (pos && c->entries[pos - 1].key.revision == key.revision &&
        same_pixels(c, pos - 1, rgba, stride)) {
        c->used[pos - 1] = true;
        return true;
    }
    if (!c->changes) {
        if (!c->limit)
            return false;
        void *p = mmap(nullptr, c->limit * c->bytes, PROT_READ | PROT_WRITE,
                       MAP_PRIVATE | MAP_ANONYMOUS, -1, 0);
        if (p == MAP_FAILED)
            return false;
        c->changes = p;
    }
    unsigned i = reserve(c, key, slot);
    if (i == ICON_CACHE_ENTRIES)
        return false;
    uint8_t *dest = c->changes + (c->plane[i] - 1) * c->bytes;
    copy_rows(dest, c->edge * 4u, rgba, stride, c->edge);
    uint64_t check = icon_cache_hash(dest, c->bytes, key.revision);
    c->entries[i] = (struct record){key, check};
    c->data[i].pixels = dest;
    return true;
}

static bool write_batch(int fd, struct iovec *v, int count) {
    while (count) {
        ssize_t n = writev(fd, v, count);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return false;
        while (count && (size_t)n >= v->iov_len) {
            n -= (ssize_t)v->iov_len;
            count--;
            v++;
        }
        if (n) {
            v->iov_base = (uint8_t *)v->iov_base + n;
            v->iov_len -= n;
        }
    }
    return true;
}

// Leave space for the index. A bounded strip holds new pixels only until
// writev has consumed them. No Android bitmap stays locked during I/O.
static bool write_planes(struct icon_cache *c, int fd) {
    struct iovec batch[128];
    unsigned limit = gnu_min(c->staged, gnu_max(1u, (unsigned)((256u << 10) / c->bytes)));
    uint8_t *strip = nullptr;
    if (c->provider.copy) {
        strip = malloc(limit * c->bytes);
        if (!strip)
            return false;
    }
    bool ok = true;
    unsigned n = 0, filled = 0;
    bool cloned = false;
#ifdef FICLONE
    // Only a same-size index preserves all pixel offsets. A reflink lets
    // Linux share unchanged extents with the last verified inode. Filesystems
    // without cloning use the ordinary contiguous writev path below.
    if (c->source >= 0 && c->staged * 4 <= c->count &&
        c->mapped == sizeof(struct header) + c->count * (sizeof(struct record) + c->bytes))
        cloned = ioctl(fd, FICLONE, c->source) == 0;
#endif
    for (unsigned i = 0; i < c->count; i++) {
        void *pixels;
        size_t bytes = c->bytes;
        if (!c->plane[i]) {
            unsigned end = i + 1;
            while (end < c->count && !c->plane[end]) ++end;
            bytes *= end - i;
            pixels = (void *)c->data[i].pixels;
            i = end - 1;
            if (cloned) {
                if (n && !write_batch(fd, batch, n)) { ok = false; break; }
                n = filled = 0;
                if (lseek(fd, bytes, SEEK_CUR) < 0) { ok = false; break; }
                continue;
            }
        } else if (strip) {
            pixels = strip + filled++ * c->bytes;
            if (!c->provider.copy(c->provider.context, c->data[i].image, c->edge, pixels, c->edge * 4u)) {
                ok = false;
                break;
            }
            struct record *entry = c->entries + i;
            entry->check = icon_cache_hash(pixels, c->bytes, entry->key.revision);
        } else {
            pixels = (void *)c->data[i].pixels;
        }
        batch[n++] = (struct iovec){pixels, bytes};
        if (n == gnu_countof(batch) || filled == limit || i + 1 == c->count) {
            if (!write_batch(fd, batch, n)) {
                ok = false;
                break;
            }
            n = filled = 0;
        }
    }
    free(strip);
    return ok;
}

static bool save(struct icon_cache *c) {
    // A killed writer can leave at most one temporary file. Readers retain
    // the previous inode through rename, never a file truncated in place.
    if (flock(c->dir, LOCK_EX | LOCK_NB))
        return false;
    unlinkat(c->dir, TEMP_FILE, 0);
    int fd = openat(c->dir, TEMP_FILE, O_CREAT | O_EXCL | O_CLOEXEC | O_WRONLY | O_NOFOLLOW, 0600);
    if (fd < 0)
        return false;
    struct header h = {MAGIC, c->context, c->edge, c->count, 0};
    size_t directory = c->count * sizeof(struct record);
    bool ok = lseek(fd, sizeof h + directory, SEEK_SET) >= 0 && write_planes(c, fd);
    if (ok) {
        h.check = directory_check(&h, c->entries);
        struct iovec index[] = {{&h, sizeof h}, {c->entries, directory}};
        ok = lseek(fd, 0, SEEK_SET) == 0 && write_batch(fd, index, 2);
    }
    if (ok)
        ok = fdatasync(fd) == 0;
    if (close(fd))
        ok = false;
    if (ok)
        ok = renameat(c->dir, TEMP_FILE, c->dir, ICON_CACHE_FILE) == 0;
    if (!ok)
        unlinkat(c->dir, TEMP_FILE, 0);
    return ok;
}

void icon_cache_discard(struct icon_cache *c) {
    if (!c)
        return;
    if (c->file)
        munmap((void *)c->file, c->mapped);
    if (c->provider.copy)
        for (unsigned i = 0; i < c->count; ++i)
            if (c->plane[i])
                c->provider.release(c->provider.context, c->data[i].image);
    if (c->changes)
        munmap(c->changes, c->limit * c->bytes);
    if (c->source >= 0) close(c->source);
    close(c->dir);
    free(c);
}

bool icon_cache_close(struct icon_cache *c) {
    bool ok = !c || !c->staged || save(c);
    icon_cache_discard(c);
    return ok;
}

int icon_cache_select(int32_t *out, int count, int offset, int eligible, int plan) {
    for (int i = 0; port_icon_more_entries(i, count); ++i)
        out[i] = port_icon_eligible(eligible, i) ? port_icon_pending_tile(offset, i) : -1;
    int n = 0;
    for (int bits = port_icon_reuse_bits(plan) & eligible; port_icon_more_reuse(bits); bits &= port_icon_next_reuse(bits)) {
        int i = __builtin_ctz((unsigned)bits);
        out[ICON_BATCH + 1 + 2 * n] = i;
        out[ICON_BATCH + 2 + 2 * n++] = port_icon_clear_reused(i);
    }
    out[ICON_BATCH] = n;
    return eligible & plan;
}

int icon_cache_hits(int32_t *out, int requested, int hits, int capacity) {
    int used = 0;
    for (int bits = hits; port_icon_more_hits(bits); bits &= port_icon_next_hit(bits))
        out[++used] = __builtin_ctz((unsigned)bits);
    out[0] = used;
    // A short read exhausts the batch. A full one consumes all intervening
    // misses up to and including the highest successful row.
    if (port_icon_no_hits(hits) || port_icon_short_read(used, capacity)) return 0;
    return requested & ~((1 << (out[used] + 1)) - 1);
}
