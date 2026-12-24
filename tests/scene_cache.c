// SPDX-License-Identifier: GPL-3.0-only
#include "scene_cache.h"
#include <assert.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static char path[] = "build/test-scene.XXXXXX";
static int32_t key[SCENE_CACHE_KEYS] = {INT32_MIN, INT32_MAX, -1};
static uint32_t x[35], y[35];
static struct scene_plane a = {x, 7, 5, 28, sizeof x}, b = {y, 7, 5, 28, sizeof y};

static void miss(const int32_t *words, size_t count, struct scene_plane bg, struct scene_plane glass) {
    memset(x, 0x1f, sizeof x);
    memset(y, 0xf1, sizeof y);
    assert(!scene_cache(path, words, count, bg, glass, false));
    for (size_t i = 0; i < 35; i++)
        assert(x[i] == 0x1f1f1f1fu && y[i] == 0xf1f1f1f1u);
}

static void round_trip(bool store, size_t count) {
    for (size_t i = 0; i < 35; i++) {
        x[i] = store ? i * 17 : 0;
        y[i] = store ? UINT32_MAX - i : 0;
    }
    assert(scene_cache(path, key, count, a, b, store));
    int32_t saved[SCENE_CACHE_KEYS], size[2];
    assert(scene_hint(path, saved, count, size));
    assert(size[0] == 7 && size[1] == 5 && !memcmp(saved, key, count * sizeof *key));
    assert(!scene_hint(path, saved, count == 1 ? 2 : 1, size));
    for (size_t i = 0; i < 35; i++)
        assert(x[i] == i * 17 && y[i] == UINT32_MAX - i);
}

static void invalid(void) {
    miss(NULL, 1, a, b);
    miss(key, 0, a, b);
    miss(key, SCENE_CACHE_KEYS + 1, a, b);
    miss(key, 1, a, a);
    struct scene_plane bad = b;
    bad.pixels = x + 1;
    miss(key, 1, a, bad);
    bad = b;
    bad.capacity--;
    miss(key, 1, a, bad);
    miss(key, 1, bad, a);
    bad = b;
    bad.stride++;
    miss(key, 1, a, bad);
    bad.stride -= 2;
    miss(key, 1, bad, a);
    bad = (struct scene_plane){y, 5, 7, 20, sizeof y};
    miss(key, 1, a, bad);
    miss(key, 1, (struct scene_plane){x, 5, 7, 20, sizeof x}, bad);
    bad.width = bad.height = UINT32_MAX;
    assert(!scene_cache(path, key, 1, bad, b, true));
    assert(!scene_cache(path, NULL, 1, a, b, true));
    round_trip(false, 1);
}

static void damage(int dir) {
    int fd = openat(dir, SCENE_CACHE_FILE, O_RDWR);
    struct stat st;
    assert(fd >= 0 && !fstat(fd, &st) && !(st.st_mode & 077));
    off_t size = st.st_size;
    off_t offsets[] = {0, 9, 16, 32, size - sizeof y - 1, size - 1};
    for (size_t i = 0; i < sizeof offsets / sizeof offsets[0]; i++) {
        uint8_t byte;
        assert(pread(fd, &byte, 1, offsets[i]) == 1);
        byte ^= 0x80;
        assert(pwrite(fd, &byte, 1, offsets[i]) == 1);
        int32_t saved[SCENE_CACHE_KEYS], dims[2];
        if (offsets[i] <= 32) assert(!scene_hint(path, saved, SCENE_CACHE_KEYS, dims));
        miss(key, SCENE_CACHE_KEYS, a, b);
        byte ^= 0x80;
        assert(pwrite(fd, &byte, 1, offsets[i]) == 1);
        round_trip(false, SCENE_CACHE_KEYS);
    }
    assert(!ftruncate(fd, size + 1));
    miss(key, SCENE_CACHE_KEYS, a, b);
    assert(!ftruncate(fd, size - 1));
    miss(key, SCENE_CACHE_KEYS, a, b);
    assert(!ftruncate(fd, 3));
    miss(key, SCENE_CACHE_KEYS, a, b);
    close(fd);
}

static void limit(int dir) {
    size_t bytes = SCENE_CACHE_PIXELS * 4u;
    uint8_t *pixels = malloc(2 * bytes);
    assert(pixels);
    memset(pixels, 0x15, bytes);
    memset(pixels + bytes, 0x83, bytes);
    struct scene_plane bg = {pixels, 1300, 1000, 5200, bytes};
    struct scene_plane glass = {pixels + bytes, 1300, 1000, 5200, bytes};
    assert(scene_cache(path, key, 3, bg, glass, true));
    struct stat st;
    assert(!fstatat(dir, SCENE_CACHE_FILE, &st, 0) && st.st_size < 11 * 1024 * 1024);
    memset(pixels, 0, 2 * bytes);
    assert(scene_cache(path, key, 3, bg, glass, false));
    for (size_t i = 0; i < bytes; i++)
        assert(pixels[i] == 0x15 && pixels[bytes + i] == 0x83);
    bg.height = glass.height = 1001;
    assert(!scene_cache(path, key, 3, bg, glass, true));
    free(pixels);
}

int main(void) {
    assert(mkdtemp(path));
    int dir = open(path, O_RDONLY | O_DIRECTORY);
    assert(dir >= 0);
    miss(key, 1, a, b);
    round_trip(true, 1);
    invalid();
    assert(!mkdirat(dir, SCENE_CACHE_FILE ".tmp", 0700));
    assert(!scene_cache(path, key, 2, a, b, true));
    round_trip(false, 1); // failed replacement retained both old planes
    assert(!unlinkat(dir, SCENE_CACHE_FILE ".tmp", AT_REMOVEDIR));
    round_trip(true, SCENE_CACHE_KEYS);
    miss(key, 1, a, b);
    key[63]++;
    miss(key, SCENE_CACHE_KEYS, a, b);
    key[63]--;
    damage(dir);
    limit(dir);
    assert(!unlinkat(dir, SCENE_CACHE_FILE, 0));
    close(dir);
    assert(!rmdir(path));
    return 0;
}
