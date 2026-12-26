// SPDX-License-Identifier: GPL-3.0-only
#include "clock_patch.h"
#include <assert.h>
#include <stdio.h>

enum { W = 521, H = 512, STRIDE = 528 };
static uint32_t src[3][H][STRIDE], scratch[H][STRIDE];
static uint8_t packed[sizeof(struct hand_patch) + HAND_COUNT * HAND_BYTES];

int main(void) {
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
    assert(!hand_restore((void *)scratch, stride[0], W, H, packed, total, 3));
    assert(!hand_restore((void *)scratch, 1, W, H, packed, total, 0));
    assert(!hand_bytes((struct hand_patch){1, 0, UINT32_MAX, 1}, W, H));
    src[0][0][0] = 1;
    src[1][H-1][W-1] = 1;
    assert(!hand_bytes(hand_union(layers, stride, W, H), W, H));
    puts("Sparse clock layers match full images with arbitrary strides and order");
}
