// SPDX-License-Identifier: GPL-3.0-only
#include "cards.h"

// Both edges of a horizontal band bow at the rounded corners. Derive
// conservative bounds from the actual mesh once, including those vertices.
void cards_prepare(struct card_mesh *m) {
    m->valid = 0;
    for (int i = 0; i < CARD_GRID; ++i) {
        const float *y = m->xy + i * 2 * CARD_ROW + 1;
        float lo = y[0], hi = y[0];
        for (int j = 1; j < 2 * CARD_ROW; ++j) {
            float value = y[2 * j];
            if (value < lo) lo = value;
            if (value > hi) hi = value;
        }
        m->low[i] = lo;
        m->high[i] = hi;
    }
}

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
    int lines = 0;
    for (int i = start; i < count; ++i) {
        int32_t x = origins[2 * i], y = origins[2 * i + 1];
        if ((int64_t)y + dy >= height)
            break;
        if ((int64_t)x + dx >= width || (int64_t)x + dx + m->side <= 0)
            continue;
        // Keep a pixel of guard space for fractional motion. Never clip or
        // retriangulate a visible face: its UV interpolation must stay exact.
        int64_t top = (int64_t)y + dy;
        int first = 0, end = CARD_GRID;
        if (top < 0)
            while (first < CARD_GRID && m->high[first] < -top - 1) ++first;
        if (top + m->side > height)
            while (end > first && m->low[end - 1] > height - top + 1) --end;
        if (end == first) continue;

        int slot = batch.count++;
        struct card_part old = m->part[slot];
        int changed = slot >= m->valid || old.bands != end - first || old.line != lines;
        if (changed) batch.faces_dirty = 1;
        if (changed || old.first != first || x != m->local[2 * slot] || y != m->local[2 * slot + 1]) {
            m->part[slot] = (struct card_part){first, end - first, lines};
            m->local[2 * slot] = x;
            m->local[2 * slot + 1] = y;
            if (!batch.end_dirty)
                batch.first_dirty = slot;
            batch.end_dirty = slot + 1;
        }
        lines += end - first + 1;
        if (batch.count == CARD_BATCH) {
            if (i + 1 < count)
                batch.next = i + 1;
            break;
        }
    }
    m->valid = batch.count;
    batch.floats = lines * 2 * CARD_ROW;
    batch.indices = (lines - batch.count) * (6 * CARD_GRID);
    return batch;
}

void cards_translate(float *restrict dst, const float *restrict tile, const struct card_mesh *m,
                     struct card_draw b) {
    for (int i = b.first_dirty; i < b.end_dirty; ++i) {
        struct card_part p = m->part[i];
        float x = m->local[2 * i], y = m->local[2 * i + 1];
        const float *src = tile + p.first * (2 * CARD_ROW);
        float *out = dst + p.line * (2 * CARD_ROW);
        for (int j = 0; j < (p.bands + 1) * (2 * CARD_ROW); j += 2) {
            out[j] = src[j] + x;
            out[j + 1] = src[j + 1] + y;
        }
    }
}

// All bands have identical topology. A run of N bands always uses the
// first N bands of the template, rebased to the packed vertex range.
void cards_faces(int16_t *restrict dst, const struct card_mesh *m, struct card_draw b) {
    _Static_assert(CARD_BATCH * CARD_FLOATS <= UINT16_MAX, "packed float count");
    _Static_assert(CARD_BATCH * CARD_INDICES <= UINT16_MAX, "packed index count");
    _Static_assert(CARD_BATCH * CARD_FLOATS / 2 <= INT16_MAX, "mesh indices fit Canvas");
    for (int i = 0; i < b.count; ++i) {
        int n = m->part[i].bands * (6 * CARD_GRID);
        int offset = m->part[i].line * CARD_ROW;
        for (int j = 0; j < n; ++j)
            dst[j] = m->triangles[j] + offset;
        dst += n;
    }
}
