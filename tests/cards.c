// SPDX-License-Identifier: GPL-3.0-only
#include "cards.h"
#include "launcher_glass.h"
#include <assert.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void setup(struct card_mesh *m, int mode, float radius) {
    int p[] = {mode, 100, 25, 50, 16, 28, 3, 2, 22, 0, 9, 4, 4, 45, 50, 0, 63, 0, 0};
    assert(library_mesh(m->side, radius, 2, p, CARD_GRID, m->xy, m->uv, m->triangles) >= 0);
    m->edge.radius = radius;
    cards_prepare(m);
}

static double area(const float *xy, const int16_t *faces, int indices, int vertices) {
    double sum = 0;
    for (int i = 0; i < indices; i += 3) {
        for (int j = 0; j < 3; ++j) assert(faces[i+j] >= 0 && faces[i+j] < vertices);
        const float *a = xy + 2*faces[i], *b = xy + 2*faces[i+1], *c = xy + 2*faces[i+2];
        double cross = (double)(b[0]-a[0])*(c[1]-a[1]) - (double)(b[1]-a[1])*(c[0]-a[0]);
        assert(cross >= -.001);
        sum += cross * .5;
    }
    return sum;
}

static void silhouette(int side, float radius, int mode) {
    struct card_mesh m = {.side = side};
    setup(&m, mode, radius);
    const struct card_edge *e = &m.edge;
    assert(e->count > 4 * CARD_GRID && e->count <= CARD_EDGE);
    assert(e->indices == 9 * e->count - 12 * CARD_GRID);
    // Sample both edges of the coverage ramp and its 50% contour against
    // the analytic round rect, including the last-to-first closing chord.
    double half = side * .5, r = fmin(radius, half), polygon = 0;
    for (int i = 0; i < e->count; ++i) {
        const float *p = e->xy + 4*i, *q = e->xy + 4*((i+1) % e->count);
        polygon += ((double)p[2]*q[3] - (double)p[3]*q[2]) * .5;
        for (int j = 0; j <= 8; ++j) for (int k = 0; k <= 2; ++k) {
            double t = j / 8., a = k / 2.;
            double x = (1-t)*((1-a)*p[0]+a*p[2]) + t*((1-a)*q[0]+a*q[2]);
            double y = (1-t)*((1-a)*p[1]+a*p[3]) + t*((1-a)*q[1]+a*q[3]);
            double d = hypot(fmax(0, fabs(x-half)-half+r), fmax(0, fabs(y-half)-half+r)) - r;
            assert(d <= a - .5 + .001 && d >= a - .5 - .126);
        }
    }
    // No overlaps, cracks or reversed triangles at the chord/strip join.
    double filled = area(m.xy, m.triangles, CARD_INDICES, CARD_ROW * CARD_ROW)
                  + area(e->xy, e->triangles, e->indices, 2 * e->count);
    assert(fabs(filled - polygon) < .01);
    for (int j = 0; j < CARD_ROW; ++j) for (int i = 0; i < CARD_ROW; ++i) {
        if (i && i < CARD_GRID && j && j < CARD_GRID) continue;
        int k = 2 * (j * CARD_ROW + i), matches = 0;
        for (int s = 0; s < 4 * e->count; s += 4)
            if (e->xy[s] == m.xy[k] && e->xy[s+1] == m.xy[k+1]) {
                assert(e->uv[s] == m.uv[k] && e->uv[s+1] == m.uv[k+1]);
                ++matches;
            }
        assert(matches == 1);
    }
}

// Compare the native retained batches to a full scan and reconstruction
// on large jumps, horizontal reveals, overscroll and reversed columns.
static void scrolling(int columns, int rtl) {
    enum { N = 193, SIDE = 223 };
    int32_t origins[2 * N];
    struct card_mesh m = {.side = SIDE};
    float vertices[CARD_BATCH * CARD_FLOATS], coords[CARD_BATCH * CARD_FLOATS];
    for (int i = 0; i < N; ++i) {
        int col = i % columns;
        origins[2 * i] = 38 + (rtl ? columns - col - 1 : col) * 243;
        origins[2 * i + 1] = 117 + (i / columns) * 308;
    }
    setup(&m, columns + 1, SIDE * (rtl ? .5f : .18f));
    int16_t indices[CARD_INDICES * CARD_BATCH];
    unsigned random = 12345;
    for (int frame = 0; frame < 500; frame++) {
        random = random * 1664525u + 1013904223u;
        int dx = (int)(random % 600) - 300;
        int dy = 800 - (int)(random % (N * 308 / columns + 2500));
        int width = columns * 243, height = 2400;
        int start = 0, shown = 0;
        int want[N], expected = 0;
        for (int i = 0; i < N; ++i) {
            int x = origins[2*i] + dx, y = origins[2*i+1] + dy;
            if (x + SIDE > 0 && y + SIDE > 0 && x < width && y < height)
                want[expected++] = i;
        }
        do {
            struct card_draw b = cards_visible(&m, origins, N, start, dx, dy, width, height);
            assert(b.min_dy <= dy && b.max_dy >= dy);
            assert(b.count <= CARD_BATCH && (!b.next || b.next > start));
            int k = b.first_dirty, n = b.end_dirty - k;
            assert(k >= 0 && n >= 0 && k + n <= b.count);
            cards_translate(vertices, m.xy, &m, b);
            cards_translate(coords, m.uv, &m, b);
            if (b.face_start < b.indices) cards_faces(indices, &m, b);
            int f = 0, t = 0;
            for (int i = 0; i < b.count; ++i) {
                assert(shown < expected);
                int index = want[shown++], y = origins[2*index+1] + dy;
                struct card_part p = m.part[i];
                assert(p.bands && p.first + p.bands <= CARD_GRID);
                int source = p.first * 2 * CARD_ROW, size = (p.bands + 1) * 2 * CARD_ROW;
                for (int j = 0; j < size; ++j) {
                    float offset = origins[2 * index + j % 2];
                    assert(vertices[f+j] == m.xy[source+j] + offset);
                    assert(coords[f+j] == m.uv[source+j] + offset);
                }
                // Check every triangle against the uncropped renderer,
                // independently of the precomputed band bounds.
                for (int j = 0; j < CARD_INDICES; j += 3) {
                    int band = j / (6 * CARD_GRID);
                    if (band < p.first || band >= p.first + p.bands) {
                        for (int l = 0; l < 3; ++l) {
                            float py = y + m.xy[2 * m.triangles[j+l] + 1];
                            assert(band < p.first ? py < 0 : py > height);
                        }
                    } else {
                        for (int l = 0; l < 3; ++l)
                            assert(indices[t++] == (f - source) / 2 + m.triangles[j+l]);
                    }
                }
                f += size;
            }
            assert(f == b.floats && t == b.indices);
            struct card_draw again = cards_visible(&m, origins, N, start, dx, dy, width, height);
            assert(!again.end_dirty && again.face_start == again.indices);
            start = b.next;
        } while (start);
        assert(shown == expected);
    }
}

// Replay scrolling one pixel at a time. Compare a retained batch to a
// fresh dispatch even on the exact boundary of a band, card or gap.
static void vertical(int side, float radius, int height) {
    struct card_mesh m = {.side = side};
    setup(&m, 2, radius);
    enum { N = 12 };
    int32_t origins[2*N];
    for (int i = 0; i < N; ++i) {
        origins[i*2] = (i % 2) * (side + 7);
        origins[i*2+1] = (i / 2) * (side + 37);
    }
    struct card_draw keep = {}, flat = {};
    struct card_mesh rectangles = {.side = side};
    struct card_mesh last = {};
    int calls = 0, reused = 0;
    int start = -N/2 * (side + 37);
    for (int step = 0; step <= 2 * (height - start); ++step) {
        int dy = step <= height - start ? start + step : 2 * height - start - step;
        struct card_draw b = cards_visible(&m, origins, N, 0, 0, dy, 2 * side + 7, height);
        assert(!b.next && b.min_dy <= dy && b.max_dy >= dy);
        if (!flat.count || dy < flat.min_dy || dy > flat.max_dy)
            flat = cards_rects(&rectangles, origins, N, 0, 0, dy, 2 * side + 7, height);
        assert(flat.count == b.count && !flat.next && !flat.indices);
        assert(!memcmp(rectangles.local, m.local, b.count * 2 * sizeof(*m.local)));
        if (keep.count && dy >= keep.min_dy && dy <= keep.max_dy) {
            assert(!b.end_dirty && b.face_start == b.indices);
            assert(b.count == keep.count && b.floats == keep.floats && b.indices == keep.indices);
            assert(!memcmp(m.part, last.part, b.count * sizeof(*m.part)));
            assert(!memcmp(m.local, last.local, b.count * 2 * sizeof(*m.local)));
            ++reused;
        } else {
            keep = b;
            last = m;
            ++calls;
        }
    }
    if (side >= 100 && height >= side) assert(reused > 3 * calls);
}

static void horizontal(int rtl) {
    enum { SIDE = 96, WIDTH = 222, GAP = 8 };
    int32_t positions[] = {rtl ? SIDE+GAP : 0, 0, rtl ? 0 : SIDE+GAP, 0};
    struct card_mesh m = {.side = SIDE};
    setup(&m, 2, 17);
    struct card_draw first = cards_visible(&m, positions, 2, 0, 0, 0, WIDTH, SIDE);
    struct card_mesh saved = m;
    assert(first.count == 2);
    for (int x = -WIDTH; x <= WIDTH; x++) {
        struct card_draw b = cards_visible(&m, positions, 2, 0, x, 0, WIDTH, SIDE);
        bool both = x >= 1-SIDE && x <= WIDTH-1-(SIDE+GAP);
        assert((b.count == 2) == both);
        if (!both) continue;
        assert(first.floats == b.floats && first.indices == b.indices);
        assert(!memcmp(m.part, saved.part, 2*sizeof(*m.part)));
        assert(!memcmp(m.local, saved.local, 4*sizeof(*m.local)));
    }
}

// Sweep both edges of a retained rounded card. Use actual vertices rather
// than the precomputed integer thresholds to filter the original triangles.
static void slide(void) {
    enum { SIDE = 223 };
    struct card_mesh m = {.side = SIDE};
    int32_t origin[] = {0, 0};
    int16_t full[CARD_INDICES], out[CARD_INDICES];
    setup(&m, 2, SIDE * .5f);
    struct card_draw b = cards_visible(&m, origin, 1, 0, 0, -23, SIDE, SIDE - 40);
    assert(b.count == 1 && !b.next);
    cards_faces(full, &m, b);
    unsigned previous = (1u << (2 * CARD_GRID)) - 1;
    for (int narrow = 0; narrow <= 1; ++narrow) {
        int width = narrow ? SIDE / 3 : SIDE;
        for (int dx = 1 - SIDE; dx < width; ++dx) {
            unsigned keep = 0;
            for (int col = 0; col < CARD_GRID; ++col) {
                bool left = true, right = true;
                for (int row = 0; row < CARD_ROW; ++row)
                    for (int edge = 0; edge < 2; ++edge) {
                        double x = (double)dx + m.xy[2 * (row * CARD_ROW + col + edge)];
                        left &= x < -1;
                        right &= x > width + 1;
                    }
                if (!left && !right) keep |= 3u << (2 * col);
            }
            assert(cards_clip(&m, dx, width) == (keep != previous));
            assert(!cards_clip(&m, dx, width));
            previous = keep;
            struct card_cover cover = {};
            for (int masked = 0; masked <= 1; ++masked) {
                if (masked) cover.row[6] = 0x10101;
                int n = cards_select(out, CARD_INDICES, &m, &cover, 1);
                int used = 0;
                bool verify = false;
                for (int j = 0; j < b.indices; j += 3) {
                    unsigned bit = 1u << ((j / 3) % (2 * CARD_GRID));
                    if (!(keep & bit)) continue;
                    int band = m.part[0].first + j / (6 * CARD_GRID);
                    if (cover.row[band] & bit) {
                        verify = true;
                        continue;
                    }
                    assert(!memcmp(out + used, full + j, 3 * sizeof *out));
                    used += 3;
                }
                assert(n == used && m.verify[0] == verify);
            }
        }
    }
    assert(cards_select(out, CARD_INDICES, &m, nullptr, 0) == b.indices);
    assert(!memcmp(full, out, b.indices * sizeof *out) && !m.verify[0]);
    cards_clip(&m, -SIDE / 2, SIDE);
    struct card_cover empty = {};
    int n = cards_select(out, CARD_INDICES, &m, &empty, 1);
    assert(n > 0 && n < b.indices && !m.verify[0]);
    b = cards_visible(&m, origin, 1, 0, 0, -23, SIDE, SIDE - 40);
    assert(!b.face_start && !b.end_dirty);
}

static void coverage(void) {
    struct card_mesh m = {.side = 256};
    int32_t positions[] = {0, -400, 0, 0, 270, 0}, tile[] = {16, 16, 120, 120};
    struct card_cover cover[3] = {};
    uint32_t data[128 * 140];
    int16_t full[CARD_INDICES * 2], clipped[CARD_INDICES * 2];
    setup(&m, 2, 40);
    memset(data, 0xff, sizeof data);
    assert(!cards_cover(&cover[1], &m, tile, data, 128, 128, 127));
    assert(!cards_cover(&cover[1], &m, (int32_t[]){INT_MAX, 0, 10, 10}, data, 128, 128, 140));
    assert(cards_cover(&cover[1], &m, tile, data, 128, 128, 140));
    struct card_draw batch = cards_visible(&m, positions, 3, 0, 0, 0, 530, 256);
    assert(batch.count == 2 && m.slot[0] == 1 && m.slot[1] == 2);
    cards_faces(full, &m, batch);
    assert(cards_exposed(clipped, batch.indices, &m, cover, 2) == -1);
    int n = cards_exposed(clipped, batch.indices, &m, cover, 3);
    assert(m.verify[0] == 2 && m.verify[1] == 0);
    assert(n > CARD_INDICES && n < batch.indices && !(n % 6));
    assert(!memcmp(clipped + n - CARD_INDICES, full + CARD_INDICES, sizeof full / 2));
    assert(cards_exposed(clipped, n - 1, &m, cover, 3) == -1);
    memset(cover, 0, sizeof cover);
    for (unsigned i = 0; i < sizeof data / sizeof *data; ++i) data[i] = 0xfeffffff;
    assert(!cards_cover(&cover[1], &m, tile, data, 128, 128, 140));
    assert(cards_exposed(clipped, batch.indices, &m, cover, 3) == batch.indices);
    assert(m.verify[0] == 0);
    assert(!memcmp(full, clipped, sizeof full));

    // A hole well below the shared diagonal exposes only the second
    // triangle. A hole touching the edge must restore both halves.
    memset(data, 0xff, sizeof data);
    data[90 * 140 + 66] = 0xfeffffff;
    memset(cover, 0, sizeof cover);
    assert(cards_cover(&cover[1], &m, tile, data, 128, 128, 140));
    assert(((cover[1].row[4] >> 8) & 3u) == 1);
    memset(cover, 0, sizeof cover);
    data[76 * 140 + 76] = 0;
    assert(cards_cover(&cover[1], &m, tile, data, 128, 128, 140));
    assert(((cover[1].row[4] >> 8) & 3u) == 0);
    memset(cover, 0, sizeof cover);
    cover[1].row[4] = 1 << 8;
    n = cards_exposed(clipped, batch.indices, &m, cover, 3);
    int half = (4 * CARD_GRID + 4) * 6;
    assert(n == batch.indices - 3);
    assert(!memcmp(full, clipped, half * sizeof *full));
    assert(!memcmp(full + half + 3, clipped + half, (n - half) * sizeof *full));

    // The first band is hidden by the viewport. Only the second icon can
    // affect this frame. Reusing the old list would miss the new binding.
    memset(cover, 0, sizeof cover);
    cover[1].row[0] = 3;
    cover[2].row[CARD_GRID - 1] = 3;
    batch = cards_visible(&m, positions, 3, 0, 0, -80, 530, 256);
    assert(m.part[0].first > 0);
    cards_faces(full, &m, (struct card_draw){.count = batch.count});
    n = cards_exposed(clipped, batch.indices, &m, cover, 3);
    assert(n == batch.indices - 6 && m.verify[0] == 3 && m.verify[1] == 0);
    int cut = batch.indices - 6 * CARD_GRID;
    assert(!memcmp(full, clipped, cut * sizeof *full));
    assert(!memcmp(full + cut + 6, clipped + cut, (n - cut) * sizeof *full));
    assert(cards_exposed(clipped, n - 1, &m, cover, 3) == -1);
}

int main(void) {
    silhouette(432, 165 * .474f, LAUNCHER_GLASS);
    silhouette(223, 40.5f, 2);
    silhouette(449, 97.5f, 5);
    silhouette(96, 48, LAUNCHER_GLASS);
    silhouette(119, 29.75f, LAUNCHER_GLASS);
    slide();
    coverage();
    horizontal(0);
    horizontal(1);
    vertical(2, 1, 1);
    vertical(63, 31.5f, 29);
    vertical(292, 52.14f, 1096);
    vertical(449, 97.5f, 1421);
    for (int i = 1; i <= 6; i++)
        for (int rtl = 0; rtl < 2; ++rtl)
            scrolling(i, rtl);
    struct card_mesh m = {.side = 100};
    setup(&m, 7, 43);
    int32_t pair[] = {0, 0, 110, 0};
    struct card_draw whole = cards_visible(&m, pair, 2, 0, 0, 0, 210, 100);
    assert(whole.indices == 2 * CARD_INDICES && whole.floats == 2 * CARD_FLOATS);
    struct card_draw edge = cards_visible(&m, pair, 2, 0, 0, -98, 210, 100);
    assert(edge.indices < whole.indices / 2 && edge.floats < whole.floats / 2 && !edge.face_start);
    assert(!cards_visible(&m, pair, 2, 0, 0, 0, 210, 100).face_start);
    int32_t pos[] = {0, INT_MIN, 1, INT_MAX};
    assert(cards_visible(&m, pos, 2, 0, 0, INT_MIN, 300, 300).count == 1);
    assert(!cards_visible(&m, pos, 2, 0, 0, 0, 300, 300).count);
    assert(cards_visible(&m, pos, 2, 0, 0, INT_MAX, 300, 300).count == 1);
    puts("Library glass batches match full geometry across 6,000 frames");
}
