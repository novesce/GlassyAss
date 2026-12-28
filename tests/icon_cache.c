// SPDX-License-Identifier: GPL-3.0-only
#include "icon_cache.h"
#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

// Run from the project root. Exercise only a disposable directory in build/.
static char directory[] = "build/icon-cache-test.XXXXXX";
static int dir;
static const struct icon_key a = {0, 8}, b = {42, 9}, newer = {42, 10};

static struct icon_cache *start(unsigned edge) {
    struct icon_cache *c = icon_cache_open(directory, edge, 123);
    assert(c && icon_cache_edge(c) == edge);
    return c;
}

static struct stat file_info(void) {
    struct stat s;
    assert(!fstatat(dir, ICON_CACHE_FILE, &s, AT_SYMLINK_NOFOLLOW));
    assert(S_ISREG(s.st_mode) && !(s.st_mode & 077) && s.st_size <= ICON_CACHE_LIMIT);
    return s;
}

static void reuse(void) {
    uint8_t src[3][17], out[3][15];
    for (unsigned i = 0; i < sizeof src; i++)
        ((uint8_t *)src)[i] = i;
    struct icon_cache *c = start(3);
    assert(!icon_cache_get(c, a, out, 15));
    assert(!icon_cache_put(c, a, nullptr, 17));
    assert(!icon_cache_put(c, a, src, 11));
    assert(!icon_cache_get(c, a, out, SIZE_MAX));
    assert(icon_cache_put(c, a, src, 17));
    assert(icon_cache_put(c, b, src, 17));
    assert(icon_cache_get(c, a, out, 15));
    assert(faccessat(dir, ICON_CACHE_FILE, F_OK, 0) < 0);
    assert(icon_cache_close(c));
    struct stat first = file_info();
    c = start(3);
    memset(out, 0x55, sizeof out);
    assert(icon_cache_get(c, a, out, 15));
    for (int i = 0; i < 3; i++) {
        assert(!memcmp(src[i], out[i], 12));
        assert(out[i][12] == 0x55 && out[i][14] == 0x55);
    }
    assert(icon_cache_put(c, a, src, 17)); // identical pixels
    assert(icon_cache_close(c));
    assert(file_info().st_ino == first.st_ino);

    struct icon_cache *reader = start(3);
    c = start(3);
    assert(!icon_cache_get(c, newer, out, 15));
    src[1][0] = 203;
    assert(icon_cache_put(c, newer, src, 17));
    assert(!icon_cache_get(c, b, out, 15));
    assert(icon_cache_get(c, newer, out, 15) && out[1][0] == 203);
    assert(icon_cache_close(c));
    assert(file_info().st_ino != first.st_ino && file_info().st_size == first.st_size);
    assert(icon_cache_get(reader, b, out, 15) && out[1][0] == 17);
    assert(icon_cache_close(reader));
    c = start(3);
    assert(icon_cache_get(c, a, out, 15) && out[1][0] == 17);
    assert(icon_cache_get(c, newer, out, 15) && out[1][0] == 203);
    assert(icon_cache_close(c));

    c = start(2);
    assert(!icon_cache_get(c, a, out, 15) && icon_cache_close(c));
    c = icon_cache_open(directory, 3, 124);
    assert(c && !icon_cache_get(c, a, out, 15) && icon_cache_close(c));
}

static void flip(off_t at) {
    int fd = openat(dir, ICON_CACHE_FILE, O_RDWR);
    uint8_t v;
    assert(fd >= 0 && pread(fd, &v, 1, at) == 1);
    v ^= 0x80;
    assert(pwrite(fd, &v, 1, at) == 1);
    close(fd);
}

static void corruption(void) {
    uint8_t pixels[36] = {9};
    flip(file_info().st_size - 1);
    struct icon_cache *c = start(3);
    assert(icon_cache_match(c, newer, false) && !icon_cache_match(c, newer, true));
    assert(!icon_cache_get(c, newer, pixels, 12) && pixels[0] == 9);
    assert(icon_cache_get(c, a, pixels, 12)); // isolate a damaged bitmap
    assert(icon_cache_put(c, newer, pixels, 12) && icon_cache_close(c));
    c = start(3);
    assert(icon_cache_get(c, newer, pixels, 12) && icon_cache_close(c));

    flip(33); // directory
    c = start(3);
    assert(!icon_cache_get(c, a, pixels, 12));
    assert(icon_cache_put(c, a, pixels, 12) && icon_cache_close(c));
    flip(0); // format
    c = start(3);
    assert(!icon_cache_get(c, a, pixels, 12) && icon_cache_close(c));
    int fd = openat(dir, ICON_CACHE_FILE, O_WRONLY);
    assert(fd >= 0 && !ftruncate(fd, 7));
    c = start(3);
    assert(!icon_cache_get(c, a, pixels, 12) && icon_cache_close(c));
    assert(!ftruncate(fd, ICON_CACHE_LIMIT + 1));
    close(fd);
    c = start(3);
    assert(!icon_cache_get(c, a, pixels, 12));
    assert(icon_cache_put(c, a, pixels, 12) && icon_cache_close(c));
}

static void interrupted(void) {
    uint8_t pixels[36] = {5};
    struct stat before = file_info();
    assert(!mkdirat(dir, ICON_CACHE_FILE ".tmp", 0700));
    struct icon_cache *c = start(3);
    assert(icon_cache_put(c, b, pixels, 12));
    assert(!icon_cache_close(c)); // cannot create temporary file
    assert(file_info().st_ino == before.st_ino);
    assert(!unlinkat(dir, ICON_CACHE_FILE ".tmp", AT_REMOVEDIR));
    int fd = openat(dir, ICON_CACHE_FILE ".tmp", O_CREAT | O_EXCL | O_WRONLY, 0600);
    assert(fd >= 0 && write(fd, "partial", 7) == 7);
    close(fd);
    c = start(3);
    assert(icon_cache_get(c, a, pixels, 12));
    assert(icon_cache_put(c, b, pixels, 12) && icon_cache_close(c));
    assert(faccessat(dir, ICON_CACHE_FILE ".tmp", F_OK, 0) < 0);
    assert(!renameat(dir, ICON_CACHE_FILE, dir, "saved"));
    assert(!symlinkat("saved", dir, ICON_CACHE_FILE));
    c = start(3);
    assert(!icon_cache_get(c, a, pixels, 12));
    assert(icon_cache_put(c, b, pixels, 12) && icon_cache_close(c));
    assert(!unlinkat(dir, "saved", 0));
}

static void shortcuts(void) {
    struct icon_cache *c = start(1);
    uint32_t out = 0, app = 77;
    struct icon_key activity = icon_cache_key(UINT64_MAX, 4, false);
    struct icon_key shortcut = icon_cache_key(UINT64_MAX, 4, true);
    assert(activity.activity != shortcut.activity);
    assert(icon_cache_put(c, activity, &app, 4));
    for (uint32_t i = 0; i < 8; i++)
        assert(icon_cache_put(c, icon_cache_key(UINT64_MAX - i, 4, true), &i, 4));
    assert(icon_cache_close(c));
    struct stat first = file_info();
    c = start(1);
    assert(icon_cache_get(c, activity, &out, 4) && out == app);
    for (uint32_t i = 0; i < 8; i++)
        assert(icon_cache_get(c, icon_cache_key(UINT64_MAX - i, 4, true), &out, 4) && out == i);
    struct icon_key restyled = icon_cache_key(UINT64_MAX, 5, true);
    assert(!icon_cache_get(c, restyled, &out, 4));
    uint32_t changed = 123;
    assert(icon_cache_put(c, restyled, &changed, 4));
    assert(icon_cache_close(c) && file_info().st_size == first.st_size);
    c = start(1);
    assert(!icon_cache_get(c, shortcut, &out, 4));
    assert(icon_cache_get(c, restyled, &out, 4) && out == changed);
    assert(icon_cache_get(c, activity, &out, 4) && out == app);
    assert(icon_cache_close(c));
    c = icon_cache_open(directory, 1, 124);
    assert(c && !icon_cache_get(c, restyled, &out, 4) && icon_cache_close(c));
    c = start(2);
    assert(!icon_cache_get(c, restyled, &out, 4) && icon_cache_close(c));
}

static void staging(void) {
    uint8_t pixels[3][16] = {{11}, {12}, {13}}, out[3][16] = {{0}};
    const size_t plane = 3 * 3 * 4;
    struct icon_cache *c = icon_cache_open_bounded(directory, 3, 123, 2 * plane - 1);
    assert(c && icon_cache_put(c, a, pixels, 16));
    assert(!icon_cache_put(c, b, pixels, 16));
    pixels[0][0] = 22;
    assert(icon_cache_put(c, a, pixels, 16)); // update within the same slot
    assert(icon_cache_get(c, a, out, 16) && out[0][0] == 22);
    assert(icon_cache_close(c));

    // Keep the disk capacity independent of the per-scan staging limit.
    c = icon_cache_open_bounded(directory, 3, 123, plane);
    pixels[2][15] = 99; // Row padding must not count as a change.
    assert(icon_cache_put(c, a, pixels, 16));
    assert(icon_cache_put(c, b, pixels, 16));
    pixels[1][0] = 42;
    assert(!icon_cache_put(c, a, pixels, 16));
    assert(icon_cache_get(c, a, out, 16) && out[1][0] == 12);
    assert(icon_cache_close(c));
    struct stat before = file_info();

    c = icon_cache_open_bounded(directory, 3, 123, plane);
    assert(icon_cache_put(c, newer, pixels, 16));
    assert(icon_cache_get(c, newer, out, 16) && out[1][0] == 42);
    icon_cache_discard(c);
    assert(file_info().st_ino == before.st_ino);
    c = icon_cache_open_bounded(directory, 3, 123, 0);
    assert(icon_cache_get(c, a, out, 16) && out[1][0] == 12);
    assert(icon_cache_get(c, b, out, 16) && out[1][0] == 12);
    assert(!icon_cache_get(c, newer, out, 16));
    assert(!icon_cache_put(c, newer, pixels, 16));
    assert(icon_cache_close(c) && file_info().st_ino == before.st_ino);
}

struct images {
    unsigned reads, releases;
    bool fail;
};

static bool copy_image(void *context, void *image, unsigned edge, void *rgba, size_t stride) {
    struct images *images = context;
    images->reads++;
    if (images->fail) return false;
    for (unsigned y = 0; y < edge; y++)
        memset((uint8_t *)rgba + y * stride, *(uint8_t *)image, edge * 4);
    return true;
}

static void release_image(void *context, void *image) {
    struct images *images = context;
    assert(image);
    images->releases++;
}

static void deferred(void) {
    struct images images = {};
    struct icon_provider provider = {&images, copy_image, release_image};
    uint8_t first = 15, changed = 22, out[3][16] = {};
    struct icon_cache *c = icon_cache_open_bounded(directory, 3, 123, 36);
    assert(icon_cache_defer(c, newer, &first, provider));
    assert(!icon_cache_defer(c, a, &first, provider));
    assert(icon_cache_defer(c, newer, &changed, provider));
    assert(images.reads == 0 && images.releases == 1);
    assert(!icon_cache_match(c, b, false) && icon_cache_match(c, newer, true));
    assert(icon_cache_get(c, newer, out, 16) && out[2][11] == changed && !out[2][12]);
    assert(icon_cache_close(c) && images.reads == 2 && images.releases == 2);
    struct stat before = file_info();

    // Neither a cancelled scan nor a failed copy replaces the complete file.
    c = start(3);
    assert(icon_cache_defer(c, newer, &first, provider));
    icon_cache_discard(c);
    assert(images.releases == 3 && images.reads == 2);
    c = start(3);
    images.fail = true;
    assert(icon_cache_defer(c, newer, &first, provider));
    assert(!icon_cache_close(c) && images.releases == 4);
    assert(file_info().st_ino == before.st_ino);
    c = start(3);
    assert(icon_cache_get(c, a, out, 16) && out[1][0] == 12);
    assert(icon_cache_get(c, newer, out, 16) && out[1][0] == changed);
    assert(icon_cache_close(c));

    // More than two strips, with odd edges and a partial final strip.
    images = (struct images){};
    uint8_t values[17], pixels[127 * 127 * 4];
    c = start(127);
    for (unsigned i = 0; i < sizeof values; ++i) {
        values[i] = (uint8_t)(i + 1);
        assert(icon_cache_defer(c, (struct icon_key){i, i}, values + i, provider));
    }
    assert(images.reads == 0 && icon_cache_close(c));
    assert(images.reads == sizeof values && images.releases == sizeof values);

    // The copy-on-put and deferred paths produce the same complete file.
    int expected = openat(dir, ICON_CACHE_FILE, O_RDONLY);
    assert(expected >= 0 && !unlinkat(dir, ICON_CACHE_FILE, 0));
    c = start(127);
    for (unsigned i = 0; i < sizeof values; ++i) {
        memset(pixels, values[i], sizeof pixels);
        assert(icon_cache_put(c, (struct icon_key){i, i}, pixels, 127 * 4));
    }
    assert(icon_cache_close(c));
    int actual = openat(dir, ICON_CACHE_FILE, O_RDONLY);
    assert(actual >= 0);
    uint8_t chunk[4096];
    for (;;) {
        ssize_t n = read(expected, chunk, sizeof chunk);
        assert(n >= 0 && read(actual, pixels, sizeof chunk) == n);
        if (!n) break;
        assert(!memcmp(chunk, pixels, (size_t)n));
    }
    close(expected);
    close(actual);
    c = start(127);
    for (unsigned i = 0; i < sizeof values; ++i) {
        assert(icon_cache_get(c, (struct icon_key){i, i}, pixels, 127 * 4));
        for (unsigned j = 0; j < sizeof pixels; ++j)
            assert(pixels[j] == values[i]);
    }
    assert(icon_cache_close(c));
}

// Long mapped runs alternate with staged replacements and a short tail.
// Verify every byte after publishing with both shared extents and changed rows.
static void sparse_refresh(void) {
    enum { edge = 96, count = 33 };
    uint8_t tile[edge * edge * 4];
    struct icon_cache *c = start(edge);
    for (unsigned i = 0; i < count; ++i) {
        memset(tile, i, sizeof tile);
        assert(icon_cache_put(c, (struct icon_key){i, 1}, tile, edge * 4));
    }
    assert(icon_cache_close(c));
    c = start(edge);
    for (unsigned i = 15; i <= 30; i += 15) {
        memset(tile, i + 100, sizeof tile);
        assert(icon_cache_put(c, (struct icon_key){i, 2}, tile, edge * 4));
    }
    assert(icon_cache_close(c));
    c = start(edge);
    for (unsigned i = 0; i < count; ++i) {
        bool changed = i == 15 || i == 30;
        assert(icon_cache_get(c, (struct icon_key){i, 1 + changed}, tile, edge * 4));
        for (size_t k = 0; k < sizeof tile; ++k)
            assert(tile[k] == i + 100 * changed);
    }
    assert(icon_cache_close(c));
}

static void bounded(void) {
    struct icon_cache *c = start(1);
    for (unsigned i = 0; i < ICON_CACHE_ENTRIES; i++)
        assert(icon_cache_put(c, (struct icon_key){i, 1}, &i, 4));
    unsigned out = 0;
    assert(!icon_cache_put(c, (struct icon_key){ICON_CACHE_ENTRIES, 1}, &out, 4));
    assert(icon_cache_close(c));
    c = start(1);
    for (unsigned i = 0; i < ICON_CACHE_ENTRIES; i += 2)
        assert(icon_cache_get(c, (struct icon_key){i, 1}, &out, 4) && out == i);
    for (unsigned i = 1; i < ICON_CACHE_ENTRIES; i += 2)
        assert(icon_cache_put(c, (struct icon_key){i + ICON_CACHE_ENTRIES, 2}, &i, 4));
    assert(icon_cache_close(c));
    c = start(1);
    for (unsigned i = 0; i < ICON_CACHE_ENTRIES; i++) {
        struct icon_key k = i % 2 ? (struct icon_key){i + ICON_CACHE_ENTRIES, 2}
                                  : (struct icon_key){i, 1};
        assert(icon_cache_get(c, k, &out, 4) && out == i);
    }
    assert(icon_cache_close(c));
    file_info();
}

int main(void) {
    assert(mkdtemp(directory));
    dir = open(directory, O_RDONLY | O_DIRECTORY);
    assert(dir >= 0);
    assert(!icon_cache_open(directory, 0, 0) && !icon_cache_open(directory, 513, 0));
    assert(icon_cache_close(nullptr));
    reuse();
    corruption();
    interrupted();
    shortcuts();
    staging();
    deferred();
    sparse_refresh();
    bounded();
    assert(!unlinkat(dir, ICON_CACHE_FILE, 0));
    close(dir);
    assert(!rmdir(directory));
    return 0;
}
