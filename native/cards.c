// SPDX-License-Identifier: GPL-3.0-only
#include "cards.h"
#include "gnu23.h"
#include "ported.h"
#include <math.h>
#include <stddef.h>
#include <string.h>

// Walk the original boundary clockwise. Keep every join with the 12x12
// mesh exact, even where a single chord straddles the circular/flat join.
struct knot {
    int index;
    float cx, cy, nx, ny;
};

static struct knot boundary(const struct card_mesh *m, int i, float r) {
    int j = i % CARD_GRID;
    int k = (int[]){j, CARD_GRID + j * CARD_ROW, CARD_ROW * CARD_ROW - 1 - j,
                    (CARD_GRID - j) * CARD_ROW}[i / CARD_GRID];
    float x = m->xy[2*k], y = m->xy[2*k+1];
    // Cosine samples can miss a tangent by a few ulps (e.g. r = side/4).
    // Snap before splitting so we don't emit a second, coincident join.
    if (fabsf(x - r) < .001f) x = r;
    if (fabsf(y - r) < .001f) y = r;
    if (fabsf(x - (m->side-r)) < .001f) x = m->side-r;
    if (fabsf(y - (m->side-r)) < .001f) y = m->side-r;
    float cx = gnu_clamp(x, r, m->side - r), cy = gnu_clamp(y, r, m->side - r);
    return (struct knot){2*k, cx, cy, (x-cx)/r, (y-cy)/r};
}

static void perimeter(struct card_mesh *m) {
    // Direct-buffer layout shared with LibraryGlass.Edge.
    static_assert(offsetof(struct card_mesh, valid) == 16);
    static_assert(offsetof(struct card_mesh, local) == 20);
    static_assert(offsetof(struct card_mesh, edge) == 148);
    static_assert(offsetof(struct card_edge, count) == 4);
    static_assert(offsetof(struct card_edge, xy) == 16);
    struct card_edge *e = &m->edge;
    e->count = e->indices = 0;
    e->capacity = CARD_EDGE;
    float r = fminf(e->radius, m->side * .5f);
    if (r <= .5f || m->side < 32) return;

    // Limit chord error to 1/8 px at normal sizes. Even at the angular
    // floor, 48 original points + 8 tangencies + 2pi/.035 fit CARD_EDGE.
    float step = fmaxf(.035f, 1.f / sqrtf(r + .5f));
    struct knot ring[4 * CARD_GRID];
    int anchors[4 * CARD_GRID];
    for (int i = 0; i < 4 * CARD_GRID; ++i) ring[i] = boundary(m, i, r);
    for (int i = 0; i < 4 * CARD_GRID; ++i) {
        struct knot a = ring[i], b = ring[(i+1) % (4 * CARD_GRID)];
        float angle = atan2f(a.nx*b.ny - a.ny*b.nx, a.nx*b.nx + a.ny*b.ny);
        float straight = hypotf(b.cx - a.cx, b.cy - a.cy);
        int arcs = (int)ceilf(fmaxf(0, angle) / step);
        int segments = arcs + (straight > 0);
        if (segments <= 0 || segments > CARD_EDGE - e->count) {
            e->count = e->indices = 0;
            return;
        }
        anchors[i] = 4 * e->count;
        bool line_first = straight > 0 && (a.nx == 0 || a.ny == 0);
        int start = 2 * e->count;
        for (int j = 0; j < segments; ++j) {
            float nx = a.nx, ny = a.ny, cx = a.cx, cy = a.cy, t = 0;
            if (j) {
                float theta = angle * (j - line_first) / arcs;
                float c = cosf(theta), s = sinf(theta);
                nx = a.nx*c - a.ny*s;
                ny = a.ny*c + a.nx*s;
                if (line_first) { cx = b.cx; cy = b.cy; }
                t = (theta*r + (line_first ? straight : 0)) / (angle*r + straight);
            }
            int k = 4 * e->count++;
            float x = cx + (r - .5f)*nx, y = cy + (r - .5f)*ny;
            e->xy[k] = x; e->xy[k+1] = y;
            e->xy[k+2] = x + nx; e->xy[k+3] = y + ny;
            // Share the original optical samples with the mesh. Interpolate
            // displacement along each arc, including the added fan vertices.
            for (int axis = 0; axis < 2; ++axis) {
                int u = a.index + axis, v = b.index + axis;
                float ray = m->uv[u];
                if (j) ray += t * (m->uv[v] - ray) + (axis ? cy + r*ny : cx + r*nx)
                              - (m->xy[u] + t * (m->xy[v] - m->xy[u]));
                e->uv[k+axis] = ray;
                e->uv[k+axis+2] = ray + (axis ? ny : nx);
            }
            int p = k / 2, q = i == 4 * CARD_GRID - 1 && j == segments - 1 ? 0 : p + 2;
            // White -> transparent vertex modulation supplies coverage even
            // on Canvas backends that rasterize triangles without AA. Fill
            // the circular segment between the inset chord and this strip.
            int16_t faces[] = {p, p+1, q+1, q+1, q, p, start, p, q};
            int count = j ? 9 : 6;
            memcpy(e->triangles + e->indices, faces, count * sizeof *faces);
            e->indices += count;
        }
    }
    for (int i = 0; i < 4 * CARD_GRID; ++i) {
        int index = ring[i].index, k = anchors[i];
        m->xy[index] = e->xy[k];
        m->xy[index+1] = e->xy[k+1];
    }
}

// Both edges of a horizontal band bow at the rounded corners. Derive
// conservative bounds from the actual mesh once, including those vertices.
void cards_prepare(struct card_mesh *m) {
    perimeter(m);
    m->valid = 0;
    m->reduced = false;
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

        // Both sides of the column can bend inward. Include every row so
        // these bounds remain valid across changes in the vertical slice.
        lo = hi = m->xy[2*i];
        for (int j = 0; j < CARD_ROW; ++j) {
            const float *x = m->xy + 2*(j*CARD_ROW + i);
            lo = fminf(lo, fminf(x[0], x[2]));
            hi = fmaxf(hi, fmaxf(x[0], x[2]));
        }
        m->enter_x[i] = -1 - (int)floorf(hi);
        m->leave_x[i] = 1 - (int)ceilf(lo);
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
    // Neither viewport holes nor icon holes can seed the next index prefix.
    if (m->reduced) batch.face_start = 0;
    m->reduced = false;
    m->verify[0] = 0;
    memset(m->clipped, 0, sizeof m->clipped);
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
    const double sx = (double)width / (box[2] - box[0]), sy = (double)height / (box[3] - box[1]);
    // Both faces need TL and BR. The other corner can fall outside the
    // inset independently on a rounded mesh. Reuse vertex tests across cells.
    unsigned inside[CARD_ROW] = {};
    for (int y = 0; y < CARD_ROW; ++y) {
        const float *v = m->xy + 2 * y * CARD_ROW;
        for (int x = 0; x < CARD_ROW; ++x, v += 2)
            if (v[0] >= box[0] + 2 && v[0] <= box[2] - 2 &&
                v[1] >= box[1] + 2 && v[1] <= box[3] - 2)
                inside[y] |= 1u << x;
    }
    bool any = false;
    for (int y = 0; y < CARD_GRID; ++y) {
        unsigned cells = inside[y] & (inside[y + 1] >> 1);
        while (cells) {
            int x = __builtin_ctz(cells);
            cells &= cells - 1;
            unsigned hidden = ((inside[y] >> (x + 1)) & 1u) | (((inside[y + 1] >> x) & 1u) << 1);
            if (!hidden) continue;
            const float *a = m->xy + 2 * (y * CARD_ROW + x), *b = a + 2 * CARD_ROW;
            const float *tr = hidden & 1 ? a + 2 : a, *bl = hidden & 2 ? b : b + 2;
            double l = gnu_min(gnu_min(a[0], bl[0]), gnu_min(tr[0], b[2])) - box[0] - 2;
            double r = gnu_max(gnu_max(a[0], bl[0]), gnu_max(tr[0], b[2])) - box[0] + 2;
            double t = gnu_min(gnu_min(a[1], tr[1]), gnu_min(bl[1], b[3])) - box[1] - 2;
            double d = gnu_max(gnu_max(a[1], tr[1]), gnu_max(bl[1], b[3])) - box[1] + 2;
            // Texel centres are at i + .5. The full bitmap clamps its edge
            // taps. Keep a small outward allowance at floating-point ties.
            const double eps = .0001;
            int x0 = gnu_max(0, (int)(l * sx - .5 - eps));
            int x1 = gnu_min(width - 1, (int)(r * sx + .5 + eps));
            int y0 = gnu_max(0, (int)(t * sy - .5 - eps));
            int y1 = gnu_min(height - 1, (int)(d * sy + .5 + eps));
            double dx = ((double)b[2] - a[0]) * sx, dy = ((double)b[3] - a[1]) * sy;
            double ax = (a[0] - box[0]) * sx, ay = (a[1] - box[1]) * sy;
            // Project the two-pixel inset plus one texel of bilinear
            // support onto the shared diagonal's normal.
            double guard = dx * (2 * sy + 1 + eps) + dy * (2 * sx + 1 + eps);
            bool diagonal = dx > 0 && dy > 0 &&
                (!(hidden & 1) || dx * (tr[1] - a[1]) * sy < dy * (tr[0] - a[0]) * sx) &&
                (!(hidden & 2) || dx * (bl[1] - a[1]) * sy > dy * (bl[0] - a[0]) * sx);
            for (int j = y0; hidden && j <= y1; ++j) {
                const uint32_t *row = pixels + j * stride;
                uint32_t mask = UINT32_MAX;
                for (int i = x0; i <= x1; ++i) mask &= row[i];
                if (mask >> 24 == 255) continue;
                if (!diagonal) { hidden = 0; break; }
                // Cross product decreases with x. Only the leftmost and
                // rightmost nonopaque taps can set the two extrema.
                double cross = dx * (j + .5 - ay);
                if (hidden & 1) {
                    int i = x1;
                    while (i > x0 && row[i] >> 24 == 255) --i;
                    if (cross - dy * (i + .5 - ax) <= guard) hidden &= ~1u;
                }
                if (hidden & 2) {
                    int i = x0;
                    while (i < x1 && row[i] >> 24 == 255) ++i;
                    if (cross - dy * (i + .5 - ax) >= -guard) hidden &= ~2u;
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

// A retained batch keeps its original vertex positions. Compare exact
// triangle masks, so a subpixel change within a column never repins faces.
bool cards_clip(struct card_mesh *m, int dx, int width) {
    if (!m || width <= 0 || m->valid < 1 || m->valid > CARD_BATCH) return false;
    static_assert(2 * CARD_GRID < 32);
    constexpr uint32_t all = (1u << (2 * CARD_GRID)) - 1;
    bool changed = false;
    for (int i = 0; i < m->valid; ++i) {
        int64_t x = (int64_t)m->local[2*i] + dx;
        uint32_t mask = 0;
        if (x < 0 || x + m->side > width) {
            int first = 0, end = CARD_GRID;
            while (first < end && x < m->enter_x[first]) ++first;
            while (end > first && x - width > m->leave_x[end-1]) --end;
            uint32_t kept = (1u << (2*end)) - (1u << (2*first));
            mask = all ^ kept;
        }
        if (m->clipped[i] != mask) {
            m->clipped[i] = mask;
            changed = true;
        }
    }
    return changed;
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
    int n = 0, checks = 0, full = 0;
    for (int i = 0; i < m->valid; ++i) {
        int slot = m->slot[i];
        struct card_part p = m->part[i];
        if (slot < 0 || slot >= count || p.first + p.bands > CARD_GRID ||
            p.line + p.bands >= CARD_BATCH * CARD_ROW) return -1;
        constexpr unsigned all = (1u << (CARD_GRID * 2)) - 1;
        unsigned visible = all & ~m->clipped[i];
        unsigned hidden = 0;
        full += p.bands * 6 * CARD_GRID;
        for (int j = 0; j < p.bands; ++j) {
            unsigned cover = covers[slot].row[p.first + j];
            hidden |= cover;
            unsigned bits = visible & ~cover;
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
        if (hidden & visible) {
            if (slot >= UINT8_MAX) return -1;
            m->verify[checks++] = slot + 1;
        }
    }
    if (checks < CARD_BATCH) m->verify[checks] = 0;
    m->reduced = n < full;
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
        m->reduced = false;
    }
    return port_shelf_draw_indices(compact, used, indices);
}
