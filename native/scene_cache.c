// SPDX-License-Identifier: GPL-3.0-only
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
    uint32_t width, height, count, reserved;
    int32_t key[SCENE_CACHE_KEYS];
    uint64_t bg, glass;
};
_Static_assert(sizeof(struct header) + 8u * SCENE_CACHE_PIXELS < 11u * 1024 * 1024, "scene cache bound");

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

static bool save(int dir, struct header h, void *bg, void *glass, size_t bytes) {
    h.bg = icon_cache_hash(bg, bytes, h.key_hash);
    h.glass = icon_cache_hash(glass, bytes, ~h.key_hash);
    // Never truncate a mapped inode. A crashed writer leaves one disposable
    // staging file; do not wait for a concurrent cache writer.
    if (flock(dir, LOCK_EX | LOCK_NB))
        return false;
    unlinkat(dir, TEMP, 0);
    int fd = openat(dir, TEMP, O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC, 0600);
    if (fd < 0)
        return false;
    struct iovec parts[] = {{&h, sizeof h}, {bg, bytes}, {glass, bytes}};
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
bool scene_hint(const char *directory, int32_t *key, size_t count, int32_t size[2]) {
    size_t budget = current_budget().prefetch;
    if (!budget || !directory || !key || !size || !count || count > SCENE_CACHE_KEYS)
        return false;
    int dir = open(directory, O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
    if (dir < 0) return false;
    int fd = openat(dir, SCENE_CACHE_FILE, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    close(dir);
    if (fd < 0) return false;
    struct stat st;
    struct header h;
    bool ok = !fstat(fd, &st) && S_ISREG(st.st_mode) &&
              pread(fd, &h, sizeof h, 0) == sizeof h && h.magic == MAGIC && h.count == count &&
              h.width && h.height && h.width <= 8192 && h.height <= 8192 &&
              (uint64_t)h.width * h.height <= SCENE_CACHE_PIXELS &&
              st.st_size == (off_t)(sizeof h + 8u * h.width * h.height) &&
              h.key_hash == icon_cache_hash(h.key, count * sizeof *key,
                                            MAGIC ^ ((uint64_t)h.width << 32) ^ h.height);
    if (ok) {
        size[0] = h.width;
        size[1] = h.height;
        memcpy(key, h.key, count * sizeof *key);
        size_t bytes = (size_t)st.st_size;
        (void)posix_fadvise(fd, 0, bytes < budget ? bytes : budget, POSIX_FADV_WILLNEED);
    }
    close(fd);
    return ok;
}

static bool load(int dir, struct header expected, void *bg, void *glass, size_t bytes) {
    int fd = openat(dir, SCENE_CACHE_FILE, O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
    if (fd < 0)
        return false;
    size_t size = sizeof expected + 2 * bytes;
    struct stat st;
    void *map = MAP_FAILED;
    if (!fstat(fd, &st) && S_ISREG(st.st_mode) && st.st_size == (off_t)size)
        map = mmap(NULL, size, PROT_READ, MAP_PRIVATE, fd, 0);
    close(fd);
    if (map == MAP_FAILED)
        return false;
    struct header h;
    memcpy(&h, map, sizeof h);
    bool ok = !memcmp(&h, &expected, offsetof(struct header, bg));
    if (ok) {
        size_t hint = current_budget().prefetch;
        if (hint) (void)madvise(map, size < hint ? size : hint, MADV_WILLNEED);
        const uint8_t *first = (const uint8_t *)map + sizeof h, *second = first + bytes;
        ok = icon_cache_hash(first, bytes, h.key_hash) == h.bg &&
             icon_cache_hash(second, bytes, ~h.key_hash) == h.glass;
        // No fallible operations between the first and second destination writes.
        if (ok) {
            memcpy(bg, first, bytes);
            memcpy(glass, second, bytes);
        }
    }
    munmap(map, size);
    return ok;
}

bool scene_cache(const char *directory, const int32_t *key, size_t count,
                 struct scene_plane bg, struct scene_plane glass, bool store) {
    uint64_t pixels = (uint64_t)bg.width * bg.height;
    if (!directory || !key || !count || count > SCENE_CACHE_KEYS || !bg.pixels || !glass.pixels ||
        !pixels || pixels > SCENE_CACHE_PIXELS || bg.width != glass.width || bg.height != glass.height ||
        bg.stride != bg.width * 4u || glass.stride != bg.stride)
        return false;
    size_t bytes = (size_t)pixels * 4;
    uintptr_t x = (uintptr_t)bg.pixels, y = (uintptr_t)glass.pixels;
    if (bg.capacity < bytes || glass.capacity < bytes || (x < y ? y - x : x - y) < bytes)
        return false;
    int dir = open(directory, O_RDONLY | O_DIRECTORY | O_CLOEXEC | O_NOFOLLOW);
    if (dir < 0)
        return false;
    struct header h = {.magic = MAGIC, .width = bg.width, .height = bg.height, .count = (uint32_t)count};
    memcpy(h.key, key, count * sizeof *key);
    h.key_hash = icon_cache_hash(key, count * sizeof *key, MAGIC ^ ((uint64_t)bg.width << 32) ^ bg.height);
    bool ok = store ? save(dir, h, bg.pixels, glass.pixels, bytes)
                    : load(dir, h, bg.pixels, glass.pixels, bytes);
    close(dir);
    return ok;
}
