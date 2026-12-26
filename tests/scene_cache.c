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
    int32_t saved[SCENE_CACHE_KEYS], size[3];
    assert(scene_hint(path, saved, count, size));
    assert(size[0] == 7 && size[1] == 5 && size[2] == 5 && !memcmp(saved, key, count * sizeof *key));
    assert(!scene_hint(path, saved, count == 1 ? 2 : 1, size));
    for (size_t i = 0; i < 35; i++)
        assert(x[i] == i * 17 && y[i] == UINT32_MAX - i);
}

static void invalid(void) {
    miss(nullptr, 1, a, b);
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
    assert(!scene_cache(path, nullptr, 1, a, b, true));
    round_trip(false, 1);
}

static void damage(int dir) {
    int fd = openat(dir, SCENE_CACHE_FILE, O_RDWR);
    struct stat st;
    assert(fd >= 0 && !fstat(fd, &st) && !(st.st_mode & 077));
    off_t size = st.st_size;
    off_t offsets[] = {0, 9, 16, 24, 28, 32, size - sizeof y - 1, size - 1};
    for (size_t i = 0; i < sizeof offsets / sizeof offsets[0]; i++) {
        uint8_t byte;
        assert(pread(fd, &byte, 1, offsets[i]) == 1);
        byte ^= 0x80;
        assert(pwrite(fd, &byte, 1, offsets[i]) == 1);
        int32_t saved[SCENE_CACHE_KEYS], dims[3];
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

static void shared_planes(int dir) {
    enum { W = 480, H = 854, PITCH = W * 4 };
    size_t bytes = PITCH * H;
    uint8_t *data = calloc(2, bytes);
    assert(data);
    struct scene_plane bg = {data, W, H, PITCH, bytes}, fg = {data + bytes, W, H, PITCH, bytes};
    for (int row = 0; row < H; row++) {
        uint8_t *last = data + bytes + (row + 1)*PITCH - 1;
        *last = 1;
        int skip = scene_shared_rows(bg, fg, H);
        assert(!skip || (skip+2 <= row && skip >= H/2));
        assert(row < H/2 + 18 || (skip && row - skip < 18));
        *last = 0;
    }
    fg.capacity--;
    assert(!scene_shared_rows(bg, fg, H));
    fg.capacity++;
    memset(data + bytes + 604*PITCH, 55, bytes - 604*PITCH);
    unsigned rows = scene_shared_rows(bg, fg, H);
    assert(rows == 590);
    assert(scene_shared_rows(bg, fg, 584) == 574);
    assert(!scene_shared_rows(bg, fg, 0));
    assert(!scene_shared_rows(bg, fg, 120));
    struct scene_plane tail = {data+bytes+rows*PITCH, W, H-rows, PITCH, bytes-rows*PITCH};
    assert(scene_cache(path, key, 3, bg, tail, true));
    int32_t saved[3], size[3];
    assert(scene_hint(path, saved, 3, size));
    assert(size[0] == W && size[1] == H && size[2] == (int)tail.height);
    struct stat st;
    assert(!fstatat(dir, SCENE_CACHE_FILE, &st, 0) && st.st_size < (off_t)(bytes*3/2));
    memset(data, 99, bytes*2);
    assert(!scene_cache(path, key, 3, bg, fg, false));
    assert(data[0] == 99 && data[bytes] == 99);
    assert(scene_cache(path, key, 3, bg, tail, false));
    for (size_t i = 0; i < bytes; ++i) {
        assert(data[i] == 0);
        assert(data[bytes+i] == (i < rows*PITCH ? 99 : i < 604*PITCH ? 0 : 55));
    }
    assert(!scene_shared_rows(bg, tail, H));
    tail.capacity--;
    assert(!scene_cache(path, key, 3, bg, tail, false));
    free(data);
}

static void identity(void) {
    struct scene_identity id = {5, 0x40280000, -817, true, UINT64_C(0x180000002)};
    int32_t expected[SCENE_PROBE_WORDS] = {}, hint[SCENE_PROBE_WORDS];
    static_assert(SCENE_KEY_WORDS == 56 && SCENE_ID == 49);
    for (int i = 0; i < SCENE_ID; ++i) expected[i] = -10 * i;
    assert(!scene_probe(path, hint, id, true));
    assert(scene_probe(path, expected, id, false));
    int32_t java[] = {2, 5, 0x40280000, 1, INT32_MIN + 2, 1, -817, 0, 0, 0};
    assert(!memcmp(expected + SCENE_ID, java, sizeof java));
    assert(scene_cache(path, expected, SCENE_KEY_WORDS, a, b, true));
    assert(scene_probe(path, hint, id, true));
    assert(!memcmp(hint, expected, SCENE_KEY_WORDS * sizeof *hint));
    assert(hint[56] == 7 && hint[57] == 5 && hint[58] == 5);
    assert(scene_probe(path, expected, id, false) && !memcmp(hint, expected, sizeof hint));
    for (int i = 0; i < SCENE_ID; i++) {
        expected[i]++;
        assert(scene_probe(path, expected, id, false));
        assert(!expected[56] && !expected[57] && !expected[58]);
        expected[i]--;
    }
    for (int i = SCENE_ID; i < SCENE_KEY_WORDS; ++i) {
        hint[i] ^= 1;
        assert(!scene_identity_matches(hint, id));
        hint[i] ^= 1;
    }
    ++id.apk;
    assert(!scene_probe(path, hint, id, true));
    id.apk = 0;
    assert(!scene_probe(path, hint, id, false));
    id.apk = 1;
    id.palette = -1;
    assert(!scene_probe(path, hint, id, false));
}

int main(void) {
    assert(mkdtemp(path));
    int dir = open(path, O_RDONLY | O_DIRECTORY);
    assert(dir >= 0);
    identity();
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
    shared_planes(dir);
    assert(!unlinkat(dir, SCENE_CACHE_FILE, 0));
    close(dir);
    assert(!rmdir(path));
    return 0;
}
