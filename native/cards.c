// SPDX-License-Identifier: GPL-3.0-only
#include "cards.h"

struct card_draw cards_visible(struct card_mesh *m, const int32_t *origins, int count, int start,
                               int dx, int dy, int width, int height) {
    struct card_draw batch = {0};
    if (!m || !origins || start < 0 || start >= count || count > INT32_MAX / 2 ||
        m->side <= 0 || width <= 0 || height <= 0)
        return batch;

    // Skip whole rows above the viewport, even after a large scroll jump.
    int hi = count;
    while (start < hi) {
        int mid = start + (hi - start) / 2;
        if ((int64_t)origins[2 * mid + 1] + dy + m->side <= 0)
            start = mid + 1;
        else
            hi = mid;
    }
    for (int i = start; i < count; ++i) {
        int32_t x = origins[2 * i], y = origins[2 * i + 1];
        if ((int64_t)y + dy >= height)
            break;
        if ((int64_t)x + dx >= width || (int64_t)x + dx + m->side <= 0)
            continue;
        int slot = batch.count++;
        if (slot >= m->valid || x != m->local[2 * slot] || y != m->local[2 * slot + 1]) {
            m->local[2 * slot] = x;
            m->local[2 * slot + 1] = y;
            if (!batch.end_dirty)
                batch.first_dirty = slot;
            batch.end_dirty = slot + 1;
        }
        if (batch.count == CARD_BATCH) {
            if (i + 1 < count)
                batch.next = i + 1;
            break;
        }
    }
    if (batch.count > m->valid)
        m->valid = batch.count;
    return batch;
}

void cards_translate(float *restrict dst, const float *restrict tile, const int32_t *origins, int count) {
    for (int i = 0; i < count; ++i) {
        float x = origins[2 * i], y = origins[2 * i + 1];
        for (int j = 0; j < CARD_FLOATS; j += 2) {
            dst[j] = tile[j] + x;
            dst[j + 1] = tile[j + 1] + y;
        }
        dst += CARD_FLOATS;
    }
}

// The optics code supplies the first card. Rebase the rest once per shelf.
void cards_faces(int16_t *faces) {
    _Static_assert(CARD_BATCH * CARD_FLOATS / 2 <= INT16_MAX, "mesh indices fit Canvas");
    for (int i = 1; i < CARD_BATCH; i++)
        for (int j = 0; j < CARD_INDICES; j++)
            faces[i * CARD_INDICES + j] = faces[j] + i * (CARD_FLOATS / 2);
}
