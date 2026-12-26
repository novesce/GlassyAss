// SPDX-License-Identifier: GPL-3.0-only
#include "clock_patch.h"
#include "month_patch.h"
#include <assert.h>
#include <stdio.h>

enum { W = 521, H = 512, STRIDE = 528 };
static uint32_t src[3][H][STRIDE], scratch[H][STRIDE];
static uint8_t packed[sizeof(struct hand_patch) + HAND_COUNT * HAND_BYTES];

static void month(void) {
    static uint8_t packed[MONTH_LIMIT];
    uint32_t *image = (void *)src[0], *plane = (void *)scratch;
    assert(!month_pack(image, STRIDE, nullptr, MONTH_LIMIT));
    for (unsigned y = 0; y < MONTH_SIDE; ++y) {
        src[0][y][0] = 0xff000000;
        src[0][y][2] = 0x01010101;
        // A real calendar has about 20k covered pixels before run headers.
        memset(&src[0][y][12], 0x33, 40 * sizeof(uint32_t));
        src[0][y][511] = y | 0xf0000000u;
        src[0][y][512] = scratch[y][512] = 0xfe11ffab;
    }
    size_t size = month_pack(image, STRIDE, nullptr, MONTH_LIMIT);
    assert(size > 65536 && !month_pack(image, STRIDE, packed, size - 1));
    assert(month_pack(image, STRIDE, packed, size) == size);
    assert(month_blit(plane, STRIDE, packed, size, false));
    assert(!memcmp(scratch, src[0], sizeof scratch));
    assert(month_blit(plane, STRIDE, packed, size, true));
    for (unsigned i = 0; i < MONTH_SIDE; ++i) {
        assert(!scratch[i][0] && !scratch[i][2] && !scratch[i][511]);
        assert(scratch[i][512] == 0xfe11ffab);
    }
    assert(!month_blit(plane, STRIDE, packed, size - 1, false));
    assert(!month_blit(plane, 1, packed, size, false));
    memset(packed, 255, sizeof(struct month_run));
    assert(!month_blit(plane, STRIDE, packed, size, false));
    memset(src[0], 255, sizeof src[0]);
    assert(!month_pack(image, STRIDE, nullptr, MONTH_LIMIT));
    memset(src[0], 0, sizeof src[0]);
    memset(scratch, 0, sizeof scratch);
}

int main(void) {
    month();
    const uint8_t *layers[] = {(void *)src[0], (void *)src[1], (void *)src[2]};
    const unsigned stride[] = {STRIDE * 4, STRIDE * 4, STRIDE * 4};
    assert(!hand_bytes(hand_union(layers, stride, W, H), W, H));
    src[0][270][246] = 1;
    src[1][34][274] = 0xff808080u;
    src[2][16][260] = 0x01010101u;
    src[2][284][260] = 0xefffffffu;
    src[1][250][271] = 0x12345678u;
    struct hand_patch p = hand_union(layers, stride, W, H);
    assert(p.left == 246 && p.top == 16 && p.width == 29 && p.height == 269);
    size_t size = hand_bytes(p, W, H), total = sizeof p + HAND_COUNT * size;
    assert(size == 31204);
    memcpy(packed, &p, sizeof p);
    for (unsigned i = 0; i < HAND_COUNT; ++i)
        for (unsigned y = 0; y < p.height; ++y)
            memcpy(packed + sizeof p + size * i + y * p.width * 4,
                   src[i][y + p.top] + p.left, p.width * 4);
    for (unsigned step = 0; step < 30; ++step) {
        unsigned i = (step * 7 + step / 5) % HAND_COUNT;
        assert(hand_restore((void *)scratch, stride[0], W, H, packed, total, i));
        assert(!memcmp(scratch, src[i], sizeof scratch));
    }
    assert(!hand_restore((void *)scratch, stride[0], W, H, packed, total - 1, 1));
    assert(!hand_restore((void *)scratch, stride[0], W, H, packed, total, 4));
    assert(hand_restore((void *)scratch, stride[0], W, H, packed, total, HAND_COUNT));
    for (int y = 0; y < H; ++y) for (int x = 0; x < W; ++x) assert(!scratch[y][x]);
    assert(!hand_restore((void *)scratch, 1, W, H, packed, total, 0));
    assert(!hand_bytes((struct hand_patch){1, 0, UINT32_MAX, 1}, W, H));
    src[0][0][0] = 1;
    src[1][H-1][W-1] = 1;
    assert(!hand_bytes(hand_union(layers, stride, W, H), W, H));
    puts("Sparse clock layers match full images with arbitrary strides and order");
}
