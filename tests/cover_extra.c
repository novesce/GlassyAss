// SPDX-License-Identifier: GPL-3.0-only
#include "cards.h"
#include <assert.h>
#include <stdio.h>

int main(void) {
    // An isolated cell at the edge of the inset. Move a single almost
    // opaque texel through every possible tap, including all four corners.
    enum { SIDE = 16, STRIDE = 19 };
    struct card_mesh mesh = {.side = SIDE};
    int32_t box[] = {0, 0, SIDE, SIDE};
    uint32_t pixels[SIDE * STRIDE] = {};
    for (int y = 0; y < SIDE; ++y)
        for (int x = 0; x < SIDE; ++x)
            pixels[y * STRIDE + x] = 0xff123456;
    float *a = mesh.xy, *b = a + 2 * CARD_ROW;
    for (int step = -1; step <= 16; ++step) {
        float inset = 2 + step * .125f;
        a[0] = a[1] = a[3] = b[0] = inset;
        b[1] = b[2] = b[3] = a[2] = SIDE - inset;
        for (int y = 0; y < SIDE; ++y) {
            for (int x = 0; x < SIDE; ++x) {
                struct card_cover mask = {};
                pixels[y * STRIDE + x] = 0xfeffffff;
                bool any = cards_cover(&mask, &mesh, box, pixels, SIDE, SIDE, STRIDE);
                pixels[y * STRIDE + x] = 0xff123456;
                // With unit scale each tap reaches three pixels per axis
                // (two destination pixels plus one filter radius). Keep ties.
                unsigned expected = 0;
                if (step >= 0) {
                    if (step > 12 && (!x || !y || x == SIDE - 1 || y == SIDE - 1))
                        expected = 3;
                    else if (y - x > 6) expected = 1;
                    else if (x - y > 6) expected = 2;
                }
                assert(mask.row[0] == expected && any == (expected != 0));
            }
        }
    }
    // Outside TR excludes only the upper face. Masks accumulate across icons.
    struct card_cover mask = {};
    a[3] = 1;
    assert(cards_cover(&mask, &mesh, box, pixels, SIDE, SIDE, STRIDE) && mask.row[0] == 2);
    a[3] = 3;
    b[0] = 1;
    assert(cards_cover(&mask, &mesh, box, pixels, SIDE, SIDE, STRIDE) && mask.row[0] == 3);
    puts("Card coverage passed fractional insets and all single-hole taps");
}
