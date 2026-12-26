// SPDX-License-Identifier: GPL-3.0-only
#include "gnu23.h"
#include "power.h"
#include "scene_cache.h"
#include "icon_cache.h"
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/file.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/uio.h>
#include <unistd.h>

#define TEMP SCENE_CACHE_FILE ".tmp"
#define MAGIC UINT64_C(0x47415343454e4502)

struct header {
    uint64_t magic, key_hash;
    uint32_t width, height, count, shared;
    int32_t key[SCENE_CACHE_KEYS];
    uint64_t bg, glass;
};
static_assert(sizeof(struct header) + 8u * SCENE_CACHE_PIXELS < 11u * 1024 * 1024, "scene cache bound");

static inline void close_fd(int *fd) {
    if (*fd >= 0) close(*fd);
}

static bool write_all(int fd, struct iovec *v, int count) {
    while (count) {
        ssize_t n = writev(fd, v, count);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0)
            return false;
        while (count && (size_t)n >= v->iov_len) {
            n -= (ssize_t)v->iov_len;
            v++;
            count--;
        }
        if (n) {
            v->iov_base = (uint8_t *)v->iov_base + n;
            v->iov_len -= n;
        }
    }
    return true;
}

// The former reserved word was zero in full-height caches. Keep those
// readable and bind the new glass offset to both the key and file length.
static uint64_t layout_hash(const struct header *h) {
    return icon_cache_hash(h->key, h->count * sizeof *h->key,
        MAGIC ^ ((uint64_t)h->width << 32) ^ h->height ^ ((uint64_t)h->shared << 16));
}

static bool save(int dir, struct header h, void *bg, void *glass, size_t bytes) {
    size_t tail = bytes - (size_t)h.shared * h.width * 4;
    h.bg = icon_cache_hash(bg, bytes, h.key_hash);
    h.glass = icon_cache_hash(glass, tail, ~h.key_hash);
    // Never truncate a mapped inode. A crashed writer leaves one disposable
    // staging file; do not wait for a concurrent cache writer.
    if (flock(dir, LOCK_EX | LOCK_NB))
        return false;
    unlinkat(dir, TEMP, 0);
    int fd = openat(dir, TEMP, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (fd < 0)
        return false;
    struct iovec parts[] = {{&h, sizeof h}, {bg, bytes}, {glass, tail}};
    bool ok = write_all(fd, parts, 3);
    if (close(fd))
        ok = false;
    if (ok)
        ok = renameat(dir, TEMP, dir, SCENE_CACHE_FILE) == 0;
    if (!ok)
        unlinkat(dir, TEMP, 0);
    return ok;
}

// Peek only at the fixed-size layout key before Android measures the window.
// The later load reopens and checks the complete file, even after a rename.
bool scene_hint(const char *directory, int32_t *key, size_t count, int32_t size[3]) {
    size_t budget = current_budget().prefetch;
    if (!directory || !key || !size || !count || count > SCENE_CACHE_KEYS)
        return false;
    [[gnu::cleanup(close_fd)]] int dir = open(directory, O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
    if (dir < 0) return false;
    [[gnu::cleanup(close_fd)]] int fd = openat(dir, SCENE_CACHE_FILE, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0) return false;
    struct stat st;
    struct header h;
    bool ok = !fstat(fd, &st) && S_ISREG(st.st_mode) &&
              pread(fd, &h, sizeof h, 0) == sizeof h && h.magic == MAGIC && h.count == count &&
              h.width && h.height && h.width <= 8192 && h.height <= 8192 &&
              (uint64_t)h.width * h.height <= SCENE_CACHE_PIXELS &&
              h.shared < h.height && (!h.shared || h.height - h.shared >= 2) &&
              st.st_size == (off_t)(sizeof h + 4u * h.width * (2 * h.height - h.shared)) &&
              h.key_hash == layout_hash(&h);
    if (ok) {
        size[0] = h.width;
        size[1] = h.height;
        size[2] = h.height - h.shared;
        memcpy(key, h.key, count * sizeof *key);
        size_t bytes = (size_t)st.st_size;
        if (budget) (void)posix_fadvise(fd, 0, gnu_min(bytes, budget), POSIX_FADV_WILLNEED);
    }
    return ok;
}

unsigned scene_shared_rows(struct scene_plane bg, struct scene_plane glass, unsigned crop_top) {
    if (!bg.pixels || !glass.pixels || !bg.width || !bg.height ||
        (uint64_t)bg.width * bg.height > SCENE_CACHE_PIXELS ||
        bg.width != glass.width || bg.height != glass.height ||
        bg.stride != bg.width * 4u || bg.stride != glass.stride)
        return 0;
    size_t bytes = bg.stride * bg.height;
    if (bg.capacity < bytes || glass.capacity < bytes) return 0;

    // Compare contiguous strips with libc's architecture-specific memcmp.
    // Stop before the first source crop even if its padding is unchanged.
    // Bound the copy to at most half a plane and keep a filtering gutter.
    constexpr unsigned strip = 16;
    constexpr unsigned gutter = 2;
    const uint8_t *src = bg.pixels, *dst = glass.pixels;
    unsigned limit = gnu_min(crop_top, bg.height);
    unsigned y = 0;
    while (limit - y >= strip &&
           !memcmp(src + y * bg.stride, dst + y * bg.stride, strip * bg.stride))
        y += strip;
    if (y <= gutter || y - gutter < (bg.height + 1) / 2 ||
        (y - gutter) * bg.stride < 64 * 1024)
        return 0;
    return y - gutter;
}

static bool load(int dir, struct header expected, void *bg, void *glass, size_t bytes) {
    [[gnu::cleanup(close_fd)]] int fd = openat(dir, SCENE_CACHE_FILE, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0)
        return false;
    size_t tail = bytes - (size_t)expected.shared * expected.width * 4;
    size_t size = sizeof expected + bytes + tail;
    struct stat st;
    void *map = MAP_FAILED;
    if (!fstat(fd, &st) && S_ISREG(st.st_mode) && st.st_size == (off_t)size)
        map = mmap(nullptr, size, PROT_READ, MAP_PRIVATE, fd, 0);
    if (map == MAP_FAILED)
        return false;
    struct header h;
    memcpy(&h, map, sizeof h);
    bool ok = !memcmp(&h, &expected, offsetof(struct header, bg));
    if (ok) {
        size_t hint = current_budget().prefetch;
        if (hint) (void)madvise(map, gnu_min(size, hint), MADV_WILLNEED);
        const uint8_t *first = (const uint8_t *)map + sizeof h, *second = first + bytes;
        ok = icon_cache_hash(first, bytes, h.key_hash) == h.bg &&
             icon_cache_hash(second, tail, ~h.key_hash) == h.glass;
        // No fallible operations between the first and second destination writes.
        if (ok) {
            memcpy(bg, first, bytes);
            memcpy(glass, second, tail);
        }
    }
    munmap(map, size);
    return ok;
}

bool scene_cache(const char *directory, const int32_t *key, size_t count,
                 struct scene_plane bg, struct scene_plane glass, bool store) {
    uint64_t pixels = (uint64_t)bg.width * bg.height;
    if (!directory || !key || !count || count > SCENE_CACHE_KEYS || !bg.pixels || !glass.pixels ||
        !pixels || pixels > SCENE_CACHE_PIXELS || bg.width != glass.width || !glass.height ||
        glass.height > bg.height || (glass.height < bg.height && glass.height < 2) ||
        bg.stride != bg.width * 4u || glass.stride != bg.stride)
        return false;
    size_t bytes = (size_t)pixels * 4;
    uintptr_t x = (uintptr_t)bg.pixels, y = (uintptr_t)glass.pixels;
    size_t tail = glass.stride * glass.height;
    if (bg.capacity < bytes || glass.capacity < tail || (x < y ? y - x < bytes : x - y < tail))
        return false;
    [[gnu::cleanup(close_fd)]] int dir = open(directory, O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
    if (dir < 0)
        return false;
    struct header h = {.magic = MAGIC, .width = bg.width, .height = bg.height, .count = (uint32_t)count};
    memcpy(h.key, key, count * sizeof *key);
    h.shared = bg.height - glass.height;
    h.key_hash = layout_hash(&h);
    return store ? save(dir, h, bg.pixels, glass.pixels, bytes)
                 : load(dir, h, bg.pixels, glass.pixels, bytes);
}

static void stamp(int32_t *key, struct scene_identity id) {
    int32_t suffix[] = {2, id.palette, id.density, id.local, (int32_t)id.apk,
                        (int32_t)(id.apk >> 32), id.fingerprint};
    static_assert(sizeof suffix == (SCENE_KEY_WORDS - SCENE_ID) * sizeof *key);
    memcpy(key + SCENE_ID, suffix, sizeof suffix);
}

bool scene_identity_matches(const int32_t *key, struct scene_identity id) {
    if (!id.apk) return false;
    int32_t expected[SCENE_KEY_WORDS];
    stamp(expected, id);
    return !memcmp(expected + SCENE_ID, key + SCENE_ID, (SCENE_KEY_WORDS - SCENE_ID) * sizeof *key);
}

// Reject foreign hints before allocating either bitmap. After measurement
// retain the expected key for a subsequent write even on a cache miss.
bool scene_probe(const char *directory, int32_t probe[SCENE_PROBE_WORDS], struct scene_identity id,
                 bool speculative) {
    if (!id.apk || id.palette < 0) return false;
    int32_t saved[SCENE_KEY_WORDS], dims[3];
    bool hit = scene_hint(directory, saved, SCENE_KEY_WORDS, dims);
    if (speculative) {
        if (!hit || !scene_identity_matches(saved, id)) return false;
        memcpy(probe, saved, sizeof saved);
    } else {
        stamp(probe, id);
        hit = hit && !memcmp(saved, probe, sizeof saved);
    }
    if (hit) memcpy(probe + SCENE_KEY_WORDS, dims, sizeof dims);
    else memset(probe + SCENE_KEY_WORDS, 0, sizeof dims);
    return true;
}
