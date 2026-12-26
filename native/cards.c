// SPDX-License-Identifier: GPL-3.0-only
#include "cards.h"
#include "ported.h"
#include <math.h>

// Both edges of a horizontal band bow at the rounded corners. Derive
// conservative bounds from the actual mesh once, including those vertices.
void cards_prepare(struct card_mesh *m) {
    m->valid = 0;
    m->verify[0] = 0;
    for (int i = 0; i < CARD_GRID; ++i) {
        const float *y = m->xy + i * 2 * CARD_ROW + 1;
        float lo = y[0], hi = y[0];
        for (int j = 1; j < 2 * CARD_ROW; ++j) {
            float value = y[2 * j];
            if (value < lo) lo = value;
            if (value > hi) hi = value;
        }
        // Integer top positions keeping this band, including the same
        // one-pixel guard as the floating point test. leave is relative
        // to the lower viewport edge. Both tables are nonincreasing.
        m->enter[i] = -1 - (int)floorf(hi);
        m->leave[i] = 1 - (int)ceilf(lo);
    }
}

// Each visibility constraint contains dy, so a tightening bound always
// fits in int, even when the card's origin is close to INT32_MIN/MAX.
static inline void lower(struct card_draw *b, int64_t value) {
    if (value > b->min_dy) b->min_dy = (int)value;
}
static inline void upper(struct card_draw *b, int64_t value) {
    if (value < b->max_dy) b->max_dy = (int)value;
}

static inline struct card_draw visible(struct card_mesh *m, const int32_t *origins, int count, int start,
                                       int dx, int dy, int width, int height, bool rectangles) {
    struct card_draw batch = {};
    if (!m || !origins || start < 0 || start >= count || count > INT32_MAX / 2 ||
        m->side <= 0 || width <= 0 || height <= 0)
        return batch;

    // Skip whole rows above the viewport, even after a large scroll jump.
    int begin = start, hi = count;
    while (start < hi) {
        int mid = start + (hi - start) / 2;
        if ((int64_t)origins[2 * mid + 1] + dy + m->side <= 0)
            start = mid + 1;
        else
            hi = mid;
    }
    // The previous row must stay above the viewport. The first unseen
    // row below it bounds the other direction. Reuse only complete batches.
    batch.min_dy = INT32_MIN;
    batch.max_dy = INT32_MAX;
    if (start > begin)
        upper(&batch, -(int64_t)m->side - origins[2 * start - 1]);
    int lines = 0, indices = 0;
    for (int i = start; i < count; ++i) {
        int32_t x = origins[2 * i], y = origins[2 * i + 1];
        if ((int64_t)y + dy >= height) {
            lower(&batch, (int64_t)height - y);
            break;
        }
        if ((int64_t)x + dx >= width || (int64_t)x + dx + m->side <= 0)
            continue;
        // Android 8/9 submits rounded rectangles. The visible band only
        // changes when a whole card crosses the viewport, not at mesh seams.
        if (rectangles) {
            lower(&batch, 1LL - m->side - y);
            upper(&batch, (int64_t)height - y - 1);
            m->local[2 * batch.count] = x;
            m->local[2 * batch.count + 1] = y;
            if (++batch.count == CARD_BATCH) {
                if (i + 1 < count) batch.next = i + 1;
                break;
            }
            continue;
        }
        // Keep a pixel of guard space for fractional motion. Never clip or
        // retriangulate a visible face: its UV interpolation must stay exact.
        int64_t top = (int64_t)y + dy;
        int first = 0, end = CARD_GRID;
        if (top < 0)
            while (first < CARD_GRID && top < m->enter[first]) ++first;
        if (top + m->side > height)
            while (end > first && top - height > m->leave[end - 1]) --end;
        // The first and last included bands must remain visible, and
        // their neighbours must stay outside. Whole cards have stricter
        // outer edges than individual bands (no extra guard there).
        int64_t bottom = (int64_t)height - y;
        if (first >= end) continue;
        lower(&batch, 1LL - m->side - y);
        upper(&batch, bottom - 1);
        lower(&batch, (int64_t)m->enter[first] - y);
        upper(&batch, bottom + m->leave[end - 1]);
        if (first) upper(&batch, (int64_t)m->enter[first - 1] - y - 1);
        if (end < CARD_GRID) lower(&batch, bottom + m->leave[end] + 1);

        int slot = batch.count++;
        m->slot[slot] = i;
        struct card_part old = m->part[slot];
        int changed = slot >= m->valid || old.bands != end - first || old.line != lines;
        // Index data before the first size change remains byte-identical.
        if (!changed && batch.face_start == indices)
            batch.face_start += (end - first) * (6 * CARD_GRID);
        indices += (end - first) * (6 * CARD_GRID);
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
    // A nonempty verification list means the previous index prefix may
    // contain holes. Never inherit it into a new batch (including a spill).
    if (m->verify[0]) {
        batch.face_start = 0;
        m->verify[0] = 0;
    }
    m->valid = rectangles ? 0 : batch.count;
    batch.floats = lines * 2 * CARD_ROW;
    batch.indices = indices;
    return batch;
}

struct card_draw cards_visible(struct card_mesh *m, const int32_t *origins, int count, int start,
                               int dx, int dy, int width, int height) {
    return visible(m, origins, count, start, dx, dy, width, height, false);
}
struct card_draw cards_rects(struct card_mesh *m, const int32_t *origins, int count, int start,
                             int dx, int dy, int width, int height) {
    return visible(m, origins, count, start, dx, dy, width, height, true);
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
    static_assert(CARD_BATCH * CARD_FLOATS <= UINT16_MAX, "packed float count");
    static_assert(CARD_BATCH * CARD_INDICES <= UINT16_MAX, "packed index count");
    static_assert(CARD_BATCH * CARD_FLOATS / 2 <= INT16_MAX, "mesh indices fit Canvas");
    for (int i = 0; i < b.count; ++i) {
        int n = m->part[i].bands * (6 * CARD_GRID);
        int offset = m->part[i].line * CARD_ROW;
        int first = (m->part[i].line - i) * (6 * CARD_GRID);
        if (first >= b.face_start)
            for (int j = 0; j < n; ++j)
                dst[first + j] = m->triangles[j] + offset;
    }
}

// Inspect the actual RGBA plane once at layout. Include a two-pixel margin
// in destination space plus both bilinear taps in the source. Rounded
// corners, transparent icon packs and holes must still reveal the glass.
bool cards_cover(struct card_cover *out, const struct card_mesh *m, const int32_t box[4],
                 const uint32_t *pixels, int width, int height, int stride) {
    if (!out || !m || !pixels || !box || width < 1 || height < 1 || width > 8192 ||
        height > 8192 || stride < width || stride > 16384 || box[0] < 0 || box[1] < 0 || box[0] > 8192 || box[1] > 8192 ||
        box[2] > m->side || box[3] > m->side || m->side > 8192 ||
        box[2] <= box[0] + 4 || box[3] <= box[1] + 4) return false;
    const float sx = (float)width / (box[2] - box[0]), sy = (float)height / (box[3] - box[1]);
    bool any = false;
    for (int y = 0; y < CARD_GRID; ++y) {
        for (int x = 0; x < CARD_GRID; ++x) {
            const float *a = m->xy + 2 * (y * CARD_ROW + x), *b = a + 2 * CARD_ROW;
            float l = fminf(a[0], b[0]) - box[0] - 2, r = fmaxf(a[2], b[2]) - box[0] + 2;
            float t = fminf(a[1], a[3]) - box[1] - 2, d = fmaxf(b[1], b[3]) - box[1] + 2;
            if (!(l >= 0 && r <= box[2] - box[0] && t >= 0 && d <= box[3] - box[1])) continue;
            int x0 = (int)(l * sx) - 1, x1 = (int)(r * sx) + 1;
            int y0 = (int)(t * sy) - 1, y1 = (int)(d * sy) + 1;
            if (x0 < 0 || y0 < 0 || x1 >= width || y1 >= height) continue;
            // The two triangles share the TL -> BR diagonal. Test the
            // complete box first. For partly transparent icons only discard
            // a half if every nonopaque texel is outside its expanded edge.
            unsigned hidden = 3;
            float dx = (b[2] - a[0]) * sx, dy = (b[3] - a[1]) * sy;
            float ax = (a[0] - box[0]) * sx, ay = (a[1] - box[1]) * sy;
            float guard = fabsf(dx) * (2.f * sy + 2) + fabsf(dy) * (2.f * sx + 2);
            bool diagonal = dx > 0 && dy > 0 &&
                dx * (a[3] - a[1]) * sy < dy * (a[2] - a[0]) * sx &&
                dx * (b[1] - a[1]) * sy > dy * (b[0] - a[0]) * sx;
            for (int j = y0; hidden && j <= y1; ++j) {
                const uint32_t *row = pixels + j * stride;
                uint32_t mask = UINT32_MAX;
                for (int i = x0; i <= x1; ++i) mask &= row[i];
                if (mask >> 24 == 255) continue;
                if (!diagonal) { hidden = 0; break; }
                for (int i = x0; hidden && i <= x1; ++i) {
                    if (row[i] >> 24 == 255) continue;
                    float cross = dx * (j + .5f - ay) - dy * (i + .5f - ax);
                    if (cross <= guard) hidden &= ~1u;
                    if (cross >= -guard) hidden &= ~2u;
                }
            }
            if (hidden) {
                out->row[y] |= hidden << (x * 2);
                any = true;
            }
        }
    }
    return any;
}

// Preserve index ordering, vertex offsets and UVs. Only the index buffer
// changes. The template can rebuild the complete prefix on demand.
int cards_exposed(int16_t *restrict dst, int capacity, struct card_mesh *m,
                  const struct card_cover *covers, int count) {
    if (!dst || !m || !covers || m->valid < 1 || m->valid > CARD_BATCH) return -1;
    static_assert(CARD_BATCH == 16, "LibraryGlass verification buffer");
    static_assert(2 * CARD_GRID < 32);
    // Only bindings actually hiding triangles can invalidate this batch.
    // A partial edge row often has no covered triangles at all.
    int n = 0, checks = 0;
    for (int i = 0; i < m->valid; ++i) {
        int start = n;
        int slot = m->slot[i];
        struct card_part p = m->part[i];
        if (slot < 0 || slot >= count || p.first + p.bands > CARD_GRID ||
            p.line + p.bands >= CARD_BATCH * CARD_ROW) return -1;
        for (int j = 0; j < p.bands; ++j) {
            constexpr unsigned all = (1u << (CARD_GRID * 2)) - 1;
            unsigned bits = (~covers[slot].row[p.first + j]) & all;
            int offset = (p.line + j) * CARD_ROW;
            // Whole uncovered bands are the common case near both rims.
            // A contiguous run lets GCC vectorize the index rebase.
            if (bits == all) {
                if (capacity - n < CARD_GRID * 6) return -1;
                for (int k = 0; k < CARD_GRID * 6; ++k)
                    dst[n + k] = m->triangles[k] + offset;
                n += CARD_GRID * 6;
                continue;
            }
            while (bits) {
                // Copy contiguous runs in submission order. There are two
                // bits per cell, so either diagonal half can survive alone.
                unsigned first = __builtin_ctz(bits);
                unsigned run = __builtin_ctz(~(bits >> first));
                int words = (int)run * 3;
                if (capacity - n < words) return -1;
                for (int k = 0; k < words; ++k)
                    dst[n + k] = m->triangles[3 * first + k] + offset;
                n += words;
                bits &= ~(((1u << run) - 1) << first);
            }
        }
        if (n - start < p.bands * 6 * CARD_GRID) {
            if (slot >= UINT8_MAX) return -1;
            m->verify[checks++] = slot + 1;
        }
    }
    if (checks < CARD_BATCH) m->verify[checks] = 0;
    return n;
}

int cards_select(int16_t *dst, int capacity, struct card_mesh *m,
                 const struct card_cover *covers, int count) {
    if (!dst || !m || m->valid < 1 || m->valid > CARD_BATCH) return -1;
    int lines = 0;
    for (int i = 0; i < m->valid; ++i) {
        struct card_part p = m->part[i];
        if (p.line != lines || !p.bands || p.first + p.bands > CARD_GRID) return -1;
        lines += p.bands + 1;
    }
    int indices = (lines - m->valid) * (6 * CARD_GRID);
    if (!port_shelf_has_indices(indices) || capacity < indices) return -1;
    int used = covers ? cards_exposed(dst, capacity, m, covers, count) : -1;
    bool compact = port_shelf_compact_faces(covers != nullptr, used, indices);
    if (port_shelf_exposure_failed(used)) {
        // Includes failed validation after a partial write. The original
        // band topology is still in part[], even on a retained frame.
        cards_faces(dst, m, (struct card_draw){.count = m->valid});
        m->verify[0] = 0;
    }
    return port_shelf_draw_indices(compact, used, indices);
}
