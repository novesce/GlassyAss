// SPDX-License-Identifier: GPL-3.0-only
// Offline only. The GPU independently scans every triangle band in screen
// space. Compare the C cache with that oracle and count geometry traffic.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
enum { GRID = 12, ROWS = 20, CARDS = 16, FRAMES = 1024 };
// Each probe uses one complete, unclipped card. The four quadrants share
// an RGBA fixture. Padded rows exercise Android bitmap stride handling.
enum { FACES = 2*GRID*GRID, DEVICES = 8, COLUMNS = 5, SCALES = 5,
       SOURCES = 5, SHAPES = 4, ICON_STRIDE = 199, ICON_ROWS = 192,
       ATLAS = SOURCES*SHAPES*ICON_STRIDE*ICON_ROWS,
       PROBES = DEVICES*COLUMNS*SCALES*SOURCES*SHAPES*2 };
struct overlap {
    int side, edge, inset, icons, width, height, image;
    float xy[2*(GRID+1)*(GRID+1)];
    int16_t faces[3*FACES];
    uint8_t dropped[FACES];
    int slide;
    uint32_t clipped;
};
struct profile {
    int side, pitch, height, step;
    float xy[2*(GRID+1)*(GRID+1)];
};
struct plan {
    int n;
    int card[CARDS], first[CARDS], bands[CARDS];
};
// One software case per viewport, speed and row budget. The CPU runs
// the launcher's actual policy. CUDA independently tests all placements.
struct scan {
    int pitch, height, capacity, top, previous, selected;
};
struct layer_case {
    unsigned w, h, span, pitch, page;
    uint64_t ram, free_ram, heap, available;
    int normal, trimmed, solid;
};
enum { LAYER_CASES = 65536 };
enum { VIEWPORTS = 4, SPEEDS = 5, BUDGETS = 2, SCANS = VIEWPORTS*SPEEDS*BUDGETS*FRAMES };
enum { TOUCH_SPAN = 4097, TOUCH_SLOPS = 65, TOUCH_CASES = TOUCH_SPAN * TOUCH_SLOPS * VIEWPORTS };
enum { TIMES = 129, CLOCK_CASES = TIMES * TIMES };
enum { LATERAL = 33, VERTICAL = 65, FOLLOW_CASES = 5 * LATERAL * VERTICAL * VERTICAL };
enum { CONTACTS = TOUCH_CASES + CLOCK_CASES + FOLLOW_CASES };
#ifdef SHELF_C
#include "shelf.h"

void first_moves(int *out) {
    const int heights[] = {480, 854, 1096, 1616};
    for (int v = 0; v < VIEWPORTS; ++v)
        for (int slop = 0; slop < TOUCH_SLOPS; ++slop)
            for (int y = 0; y < TOUCH_SPAN; ++y)
                *out++ = shelf_takeover(TOUCH_SPAN / 2, y, slop, heights[v]);
    // Include uptime beyond the 32-bit boundary and future timestamps.
    constexpr int64_t now = INT64_C(1) << 32;
    for (int tick = -64; tick <= 64; ++tick)
        for (int down = -64; down <= 64; ++down)
            *out++ = shelf_clock_overlap(now + tick, now + down, now);
    const int thresholds[] = {4, 7, 12, 17, 32};
    for (int i = 0; i < 5; ++i)
        for (int x = -16; x <= 16; ++x)
            for (int last = -32; last <= 32; ++last)
                for (int y = -32; y <= 32; ++y)
                    *out++ = shelf_follow(x, last, y, thresholds[i]);
}

#include "scene_cache.h"
#include "dialplan.h"
#include "power.h"
#include "cards.h"
#include <math.h>
#include "launcher_glass.h"
#include <assert.h>
#include <string.h>

// Vary the free-page count independently of the Java heap. Include screens
// where only the backdrop or only rows fit in the original budget.
void layer_cases(struct layer_case *out) {
    for (unsigned i = 0; i < LAYER_CASES; ++i) {
        struct layer_case *c = out + i;
        c->w = 240 + 80 * (i % 9);
        c->h = c->w * 16 / 9 + i % 7;
        c->span = c->w - 60;
        c->pitch = c->w / 2 + 16;
        c->page = 4096u << (2 * (i / 9 % 3));
        c->ram = (uint64_t)(256 + 32 * (i / 27 % 57)) << 20;
        c->free_ram = (uint64_t)(i * 31 % 257) << 20;
        c->heap = (uint64_t)(32 + i * 47 % 192) << 20;
        c->available = c->heap * (i * 13 % 101) / 100;
        c->normal = software_layers(c->ram, c->heap, c->available, c->page,
                                    c->w, c->h, c->span, c->pitch);
        c->trimmed = retained_canvas(c->ram, c->free_ram, c->heap, c->available,
                                     c->page, c->w, c->h);
        c->solid = solid_layers(c->ram, c->free_ram, c->heap, c->available,
                                c->page, c->w, c->h, c->span, c->pitch);
    }
}

unsigned shared(const uint32_t *original, const uint32_t *baked, unsigned w, unsigned h, unsigned top) {
    size_t stride = 4u*w;
    struct scene_plane bg = {(void *)original, w, h, stride, stride*h};
    struct scene_plane fg = {(void *)baked, w, h, stride, stride*h};
    return scene_shared_rows(bg, fg, top);
}

// Exercise both production GNU23 bakers, including their blurred edges.
unsigned render_planes(uint32_t *bg, uint32_t *fg, int w, int h, int launcher) {
    const int options[] = {launcher ? LAUNCHER_GLASS : 2, 72, 25, 50, 16, 28, 3, 2, 22,
                           0, 9, 4, 4, 45, 50, 0, 63, 0, 0};
    struct grid g = {.width=w, .height=h, .scale=1.5f,
                     .dock={.03f*w, .85f*h, .94f*w, .11f*h},
                     .search={.4f*w, .76f*h, .2f*w, .05f*h}};
    assert(paint_scene(&g, bg, fg, 4, options));
    return dial_glass_top(&g, h);
}

void scroll_cases(struct scan *out) {
    static const int pitch[] = {143, 256, 366, 560};
    static const int height[] = {480, 854, 1096, 1616};
    static const int speed[] = {1, 4, 12, 24, 48};
    int n = 0, changes = 0, anchored = 0, misses = 0, old_misses = 0;
    for (int v = 0; v < VIEWPORTS; v++) for (int k = 0; k < SPEEDS; k++) {
        int p = pitch[v], h = height[v];
        for (int extra = 0; extra < BUDGETS; extra++) {
            int cap = 1 + (h - 1) / p + extra;
            int old = 0, baseline = 0, top = 0;
            int margin = canvas_margin(p, cap, h);
            for (int i = 0; i < FRAMES; ++i) {
                // Alternating reversals, continuous travel and large jumps.
                if (i % 257 == 0) top = ((i + 7) * 7919) % (ROWS*p - h);
                else top += (i / 71 % 2 ? -1 : 1) * speed[k];
                if (top < 0) top = 0;
                if (top > ROWS*p - h) top = ROWS*p - h;
                int next = old;
                if (top < old*p || top+h > (old+cap)*p) ++old_misses;
                if (top < old*p-margin || top+h > (old+cap)*p+margin) {
                    ++misses;
                    next = canvas_first(ROWS, p, cap, top, top+h, old);
                }
                int snap = top/p < ROWS-cap ? top/p : ROWS-cap;
                int moves = abs(next - old), naive = abs(snap - baseline);
                changes += moves < cap ? moves : cap;
                anchored += naive < cap ? naive : cap;
                assert(next >= 0 && next+cap <= ROWS);
                out[n++] = (struct scan){p,h,cap,top,old,next};
                old = next;
                baseline = snap;
            }
        }
    }
    assert(n == SCANS && misses < old_misses);
    printf("Canvas band crossings: %d vs %d before margin reuse\n", misses, old_misses);
    printf("Canvas: %d/%d native calls avoided, %d row replacements vs %d top-anchored\n",
           n-misses, n, changes, anchored);
}

// Round the outer corners and give the boundary partial alpha. Also
// test a large cutout, single-texel leaks and an all-alpha-254 control.
static void icon_fixture(uint32_t *dst, int w, int h, int shape) {
    for (int y = 0; y < h; ++y) for (int x = 0; x < w; ++x) {
        float u = (x+.5f)/w-.5f, v = (y+.5f)/h-.5f;
        float a = fmaxf(0, fabsf(u)-.27f), b = fmaxf(0, fabsf(v)-.27f);
        unsigned alpha = a*a+b*b < .225f*.225f ? 255 : a*a+b*b < .23f*.23f ? 127 : 0;
        if (shape == 1 && (u+.07f)*(u+.07f)+v*v < .125f*.125f) alpha = 0;
        if (shape == 2 && ((x == w/2 && y == h/2) || (x == w/3 && y == 2*h/3))) alpha = 254;
        if (shape == 3) alpha = 254;
        dst[y*ICON_STRIDE+x] = (alpha << 24) | (alpha ? 0x123456u : 0);
    }
}

void overlap_cases(struct overlap *out, uint32_t *atlas) {
    static constexpr int sizes[SOURCES][2] = {{48,48},{96,96},{128,128},{192,192},{157,111}};
    static constexpr int widths[DEVICES] = {320,480,720,1080,1200,1440,1920,2560};
    static constexpr float densities[DEVICES] = {1,1.5f,2,2.625f,2,3.5f,2,2.5f};
    static constexpr int scales[SCALES] = {70,85,100,110,120};
    static_assert(CARD_INDICES == 3 * FACES);
    for (int i = 0; i < SOURCES*SHAPES; ++i)
        icon_fixture(atlas+i*ICON_STRIDE*ICON_ROWS, sizes[i/SHAPES][0], sizes[i/SHAPES][1], i%SHAPES);
    int n = 0;
    for (int device = 0; device < DEVICES; ++device)
    for (int cols = 0; cols < COLUMNS; ++cols)
    for (int scale = 0; scale < SCALES; ++scale) {
        int w = widths[device];
        float d = densities[device];
        int icon = (int)(w * (w/d < 600 ? .153f : .10f));
        struct library_grid g = library_custom(w, icon, d, cols, scales[scale]);
        struct card_mesh m = {.side = g.side};
        int options[] = {device%2 ? LAUNCHER_GLASS : 2, 100, 25, 50, 16, 28, 3, 2, 22,
                         0, 9, 4, 4, 45, 50, 0, 63, 0, 0};
        assert(library_mesh(g.side, .474f*icon, d, options, GRID, m.xy, m.uv, m.triangles) >= 0);
        cards_prepare(&m);
        int32_t origin[2] = {};
        struct card_draw draw = cards_visible(&m, origin, 1, 0, 0, 0, g.side, g.side);
        assert(draw.indices == CARD_INDICES && draw.count == 1);
        for (int icons = 3; icons <= 4; ++icons)
        for (int i = 0; i < SOURCES*SHAPES; ++i) {
            struct overlap *c = out+n++;
            c->side = g.side;
            c->edge = g.icon;
            c->inset = g.side/2 - (int)(12*d+.5f)/2 - g.icon;
            c->icons = icons;
            c->width = sizes[i/SHAPES][0];
            c->height = sizes[i/SHAPES][1];
            c->image = i*ICON_STRIDE*ICON_ROWS;
            memcpy(c->xy, m.xy, sizeof c->xy);
            memcpy(c->faces, m.triangles, sizeof c->faces);
            struct card_cover cover = {};
            for (int q = 0; q < icons; ++q) {
                int far = g.side-c->inset-g.icon;
                int x = q&1 ? far : c->inset, y = q&2 ? far : c->inset;
                int32_t box[] = {x,y,x+g.icon,y+g.icon};
                cards_cover(&cover, &m, box, atlas+c->image, c->width, c->height, ICON_STRIDE);
            }
            // Derive skips from the actual ordered index stream. No mask
            // or per-cell coverage calculation is passed to the GPU.
            int16_t visible[CARD_INDICES];
            int used = cards_exposed(visible, CARD_INDICES, &m, &cover, 1);
            assert(used >= 0 && used <= CARD_INDICES && used%3 == 0);
            int cursor = 0;
            for (int f = 0; f < FACES; ++f) {
                c->dropped[f] = cursor == used ||
                    memcmp(visible+cursor, c->faces+3*f, 3*sizeof *visible) != 0;
                if (!c->dropped[f]) cursor += 3;
            }
            assert(cursor == used && m.verify[0] == (used < CARD_INDICES));
            c->slide = (int)((unsigned)n * 7919u % (2u*g.side-1u)) + 1 - g.side;
            cards_clip(&m, c->slide, g.side);
            c->clipped = m.clipped[0];
            cards_clip(&m, 0, g.side);
            assert(!m.clipped[0]);
        }
    }
    assert(n == PROBES);
}

static struct card_mesh mesh;
static int32_t origins[4*ROWS];
static_assert((int)GRID == (int)CARD_GRID && (int)CARDS == (int)CARD_BATCH, "mesh ABI");
void prepare(struct profile *p, int style) {
    int settings[] = {style, 100, 25, 50, 16, 28, 3, 2, 22, 0, 9, 4, 4, 45, 50, 0, 63, 0, 0};
    mesh.side = p->side;
    assert(library_mesh(p->side, .18f*p->side, 2, settings, GRID, mesh.xy, mesh.uv, mesh.triangles) >= 0);
    memcpy(p->xy, mesh.xy, sizeof(mesh.xy));
    cards_prepare(&mesh);
    for (int i = 0; i < 2*ROWS; ++i) {
        origins[2*i] = (i & 1) * p->pitch;
        origins[2*i+1] = (i / 2) * p->pitch;
    }
}

void replay(const struct profile *p, const struct plan *gpu) {
    struct card_draw b = {0}, rects = {0};
    struct card_mesh legacy = {.side = p->side};
    int rect_calls = 0;
    int calls = 0, index_bytes = 0, saved = 0;
    int16_t faces[CARD_BATCH*CARD_INDICES];
    float xy[CARD_BATCH*CARD_FLOATS], uv[CARD_BATCH*CARD_FLOATS];
    for (int f = 0; f < FRAMES; ++f) {
        int dy = -(f*p->step % ((ROWS-4)*p->pitch));
        if (!b.count || dy < b.min_dy || dy > b.max_dy) {
            ++calls;
            b = cards_visible(&mesh, origins, 2*ROWS, 0, 0, dy, 2*p->pitch, p->height);
            assert(!b.next);
            cards_translate(xy, mesh.xy, &mesh, b);
            cards_translate(uv, mesh.uv, &mesh, b);
            if (b.face_start < b.indices) {
                cards_faces(faces, &mesh, b);
                index_bytes += b.indices * 2;
                saved += b.face_start * 2;
            }
        }
        const struct plan *g = &gpu[f];
        assert(b.count == g->n);
        if (!rects.count || dy < rects.min_dy || dy > rects.max_dy) {
            rects = cards_rects(&legacy, origins, 2*ROWS, 0, 0, dy, 2*p->pitch, p->height);
            ++rect_calls;
        }
        assert(rects.count == g->n && !rects.next);
        for (int i = 0; i < rects.count; ++i)
            assert(!memcmp(legacy.local+2*i, origins+2*g->card[i], 2*sizeof(int32_t)));
        int dst = 0, face = 0;
        for (int i = 0; i < g->n; ++i) {
            int src = 2*CARD_ROW*g->first[i];
            int size = 2*CARD_ROW*(g->bands[i]+1);
            for (int j = 0; j < size; ++j) {
                float offset = origins[2*g->card[i]+j%2];
                assert(xy[dst+j] == mesh.xy[src+j]+offset);
                assert(uv[dst+j] == mesh.uv[src+j]+offset);
            }
            for (int j = 0; j < g->bands[i]*6*GRID; ++j)
                assert(faces[face++] == mesh.triangles[g->first[i]*6*GRID+j] + (dst-src)/2);
            dst += size;
        }
        assert(b.floats == dst && b.indices == face);
    }
    printf("Legacy %d/%d calls avoided. ", FRAMES-rect_calls, FRAMES);
    printf("%dpx cards, step %2dpx: %d/%d dispatches avoided, %d/%d index bytes spared\n",
           p->side, p->step, FRAMES-calls, FRAMES, saved, index_bytes);
}
#else
#include <cuda_runtime.h>
extern "C" unsigned shared(const uint32_t *, const uint32_t *, unsigned, unsigned, unsigned);
extern "C" unsigned render_planes(uint32_t *, uint32_t *, int, int, int);
extern "C" void first_moves(int *);
extern "C" void scroll_cases(scan *);
extern "C" void layer_cases(layer_case *);
extern "C" void prepare(profile *, int);
extern "C" void replay(const profile *, const plan *);

static void check(cudaError_t error) {
    if (error != cudaSuccess) {
        fprintf(stderr, "%s\n", cudaGetErrorString(error));
        exit(1);
    }
}

extern "C" void overlap_cases(overlap *, uint32_t *);

struct point { double x, y; };
__device__ double edge(point a, point b, double x, double y) {
    return (b.x-a.x)*(y-a.y) - (b.y-a.y)*(x-a.x);
}

// One block per original face. Invert the bilinear sampler: a texel can
// affect a point up to one texel pitch away on either axis. Expand that
// support by two destination pixels. Test the resulting rectangle against
// all three triangle edges plus the two coordinate axes (separating axes).
// This covers fractional translations too, without the CPU's diagonal rule.
__global__ void overlap_oracle(const overlap *cases, const uint32_t *atlas, int *samples) {
    int f = blockIdx.x, id = blockIdx.y;
    const overlap &c = cases[id];
    if (c.clipped & (1u << (f % (2 * GRID)))) {
        bool left = true, right = true;
        for (int k = 0; k < 3; k++) {
            double x = (double)c.xy[2*c.faces[3*f+k]] + c.slide;
            left &= x < -1;
            right &= x > c.side + 1;
        }
        if (!left && !right) {
            if (!threadIdx.x) samples[id*FACES+f] = -1;
            return;
        }
    }
    if (!c.dropped[f]) return;
    point v[3];
    double l = c.side, t = c.side, r = 0, b = 0;
    for (int j = 0; j < 3; ++j) {
        int k = 2*c.faces[3*f+j];
        v[j] = {c.xy[k], c.xy[k+1]};
        l = fmin(l,v[j].x); r = fmax(r,v[j].x);
        t = fmin(t,v[j].y); b = fmax(b,v[j].y);
    }
    int left = -1, top = -1;
    for (int q = 0; q < c.icons; ++q) {
        int x = q&1 ? c.side-c.edge-c.inset : c.inset;
        int y = q&2 ? c.side-c.edge-c.inset : c.inset;
        if (l >= x+2 && t >= y+2 && r <= x+c.edge-2 && b <= y+c.edge-2) {
            left = x; top = y;
        }
    }
    bool unsafe = left < 0 || edge(v[0],v[1],v[2].x,v[2].y) <= 0;
    double sx = double(c.edge)/c.width, sy = double(c.edge)/c.height;
    double rx = sx+2, ry = sy+2;
    for (int i = threadIdx.x; i < c.width*c.height && !unsafe; i += blockDim.x) {
        int u = i%c.width, w = i/c.width;
        if ((atlas[c.image+w*ICON_STRIDE+u] >> 24) == 255) continue;
        double x = left+(u+.5)*sx, y = top+(w+.5)*sy;
        if (x+rx <= l || x-rx >= r || y+ry <= t || y-ry >= b) continue;
        bool touches = true;
        for (int j = 0; j < 3; ++j) {
            point a = v[j], z = v[(j+1)%3];
            touches &= edge(a,z,x,y) + fabs(z.y-a.y)*rx + fabs(z.x-a.x)*ry > 0;
        }
        unsafe = touches;
    }
    int *result = samples+id*FACES+f;
    if (__syncthreads_or(unsafe)) {
        if (!threadIdx.x) *result = -1;
        return;
    }
    // Count covered pixel centers, assigning shared boundaries once.
    int width = int(ceil(r))-int(l), height = int(ceil(b))-int(t), hit = 0;
    for (int i = threadIdx.x; i < width*height; i += blockDim.x) {
        double x = int(l)+i%width+.5, y = int(t)+i/width+.5;
        bool inside = true;
        for (int j = 0; j < 3; ++j) {
            point a = v[j], z = v[(j+1)%3];
            double e = edge(a,z,x,y);
            inside &= e > 0 || (e == 0 && (a.y > z.y || (a.y == z.y && a.x < z.x)));
        }
        hit += inside;
    }
    if (hit) atomicAdd(result, hit);
}

static void test_overlap() {
    overlap *cases = new overlap[PROBES], *gpu;
    uint32_t *atlas = new uint32_t[ATLAS](), *textures;
    int *samples = new int[PROBES*FACES], *counts;
    overlap_cases(cases,atlas);
    check(cudaMalloc(&gpu,sizeof(overlap)*PROBES));
    check(cudaMalloc(&textures,sizeof(uint32_t)*ATLAS));
    check(cudaMalloc(&counts,sizeof(int)*PROBES*FACES));
    check(cudaMemcpy(gpu,cases,sizeof(overlap)*PROBES,cudaMemcpyHostToDevice));
    check(cudaMemcpy(textures,atlas,sizeof(uint32_t)*ATLAS,cudaMemcpyHostToDevice));
    check(cudaMemset(counts,0,sizeof(int)*PROBES*FACES));
    overlap_oracle<<<dim3(FACES,PROBES),128>>>(gpu,textures,counts);
    check(cudaGetLastError());
    check(cudaMemcpy(samples,counts,sizeof(int)*PROBES*FACES,cudaMemcpyDeviceToHost));
    const char *names[] = {"rounded","cutout","pinholes","alpha254"};
    for (int shape = 0; shape < SHAPES; ++shape) {
        int skipped = 0, offscreen = 0, total = 0;
        long long pixels = 0;
        for (int i = shape; i < PROBES; i += SHAPES) {
            const overlap &c = cases[i];
            for (int f = 0; f < FACES; ++f) {
                int n = samples[i*FACES+f];
                if (n < 0) {
                    fprintf(stderr,"Unsafe %s probe %d, card %d, icon %d, bitmap %dx%d, face %d\n",
                            names[shape],i,c.side,c.edge,c.width,c.height,f);
                    exit(1);
                }
                skipped += c.dropped[f];
                if (!c.dropped[f] && (c.clipped & (1u << (f % (2 * GRID))))) ++offscreen;
                pixels += n;
                ++total;
            }
        }
        if (!offscreen || (shape == 3 ? skipped != 0 : !pixels)) abort();
        printf("CUDA %s: %d/%d faces saved (%.2f%%), %lld pixel centers behind icons\n",
               names[shape],skipped,total,100.*skipped/total,pixels);
        printf("  Translated cards omit %d more offscreen faces, %.2f%% total skipped\n",
               offscreen,100.*(skipped+offscreen)/total);
    }
    printf("CUDA verified %d shelf cases across %d grid settings with 2px guard and bilinear support\n",
           PROBES, DEVICES*COLUMNS*SCALES);
    check(cudaFree(counts)); check(cudaFree(textures)); check(cudaFree(gpu));
    delete[] samples;
    delete[] atlas;
    delete[] cases;
}

// Independent whole-page accounting. Multiply each candidate's cost
// out against all memory limits. Prefer wallpaper, then the most rows.
__global__ void layer_oracle(const layer_case *cases, unsigned *errors) {
    int i = blockIdx.x * blockDim.x + threadIdx.x;
    if (i >= LAYER_CASES) return;
    const layer_case c = cases[i];
    uint64_t bg = (4*c.w*c.h + c.page-1)/c.page*c.page;
    uint64_t row = (4*c.span*c.pitch + c.page-1)/c.page*c.page;
    bool keep = bg <= (2u<<20) && 384*bg <= c.ram && 64*bg <= c.free_ram
        && 48*bg <= c.heap && 16*bg <= c.available;
    int best = 0, solid = 0;
    unsigned visible = (c.h + c.pitch - 1)/c.pitch;
    for (int backdrop = 0; backdrop <= 1; ++backdrop)
        for (unsigned rows = 0; rows <= visible+1; ++rows) {
            if (rows && rows < visible) continue;
            uint64_t bytes = backdrop*bg + rows*row;
            if (!backdrop && bytes <= (2u<<20) && 384*bytes <= c.ram && 64*bytes <= c.free_ram
                    && 48*bytes <= c.heap && 16*bytes <= c.available)
                solid = rows;
            if (bytes <= (4u<<20) && 192*bytes <= c.ram && 24*bytes <= c.heap
                    && 8*bytes <= c.available)
                best = (backdrop << 16) + rows;
        }
    if (c.normal != best || c.trimmed != (keep ? 65536 : 0) || c.solid != solid)
        atomicAdd(errors, 1u);
}

// Model the first intercepted sample by projecting the finger onto the
// tap interval. The list should move by the signed distance outside it,
// limited to one viewport even for a discontinuous input source.
__global__ void contact_oracle(const int *out, unsigned *errors) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx >= CONTACTS) return;
    if (idx >= TOUCH_CASES + CLOCK_CASES) {
        int i = idx - TOUCH_CASES - CLOCK_CASES;
        const int thresholds[] = {4, 7, 12, 17, 32};
        int y = i % VERTICAL - VERTICAL / 2;
        int prev = i / VERTICAL % VERTICAL - VERTICAL / 2;
        int x = i / (VERTICAL * VERTICAL) % LATERAL - LATERAL / 2;
        int limit = thresholds[i / (LATERAL * VERTICAL * VERTICAL)];
        int sign = y < 0 ? -1 : 1;
        int stride = sign * y;
        bool vertical = stride >= 3 * abs(x) && stride <= limit;
        bool steady = sign * prev >= limit / 4 && sign * prev <= stride;
        int move = vertical && steady ? min(limit / 4, max(0, stride - limit / 2)) : 0;
        if (out[idx] != sign * move) atomicAdd(errors, 1u);
        return;
    }
    if (idx >= TOUCH_CASES) {
        int pair = idx - TOUCH_CASES;
        int tick = pair / TIMES - TIMES / 2, down = pair % TIMES - TIMES / 2;
        bool overlap = min(tick, down) >= -12 && max(tick, down) <= 0;
        if (out[idx] != overlap) atomicAdd(errors, 1u);
        return;
    }
    const int heights[] = {480, 854, 1096, 1616};
    int h = heights[idx / (TOUCH_SPAN * TOUCH_SLOPS)];
    int radius = (idx / TOUCH_SPAN) % TOUCH_SLOPS;
    int center = TOUCH_SPAN / 2, y = idx % TOUCH_SPAN;
    int nearest = min(center + radius, max(center - radius, y));
    if (out[idx] != max(-h, min(h, nearest - y))) atomicAdd(errors, 1u);
}

// One thread per vertical offset. Use the original float clipping rule
// without any CPU threshold tables, cached bounds or incremental updates.
__global__ void oracle(profile p, plan *out) {
    int f = blockIdx.x * blockDim.x + threadIdx.x;
    if (f >= FRAMES) return;
    int scroll = f*p.step % ((ROWS-4)*p.pitch);
    plan &g = out[f];
    g.n = 0;
    for (int row = 0; row < ROWS; ++row) {
        int top = row*p.pitch - scroll;
        if (top+p.side <= 0 || top >= p.height) continue;
        int first = GRID, last = -1;
        for (int i = 0; i < GRID; ++i) {
            bool above = true, below = true;
            for (int j = 0; j < 2*(GRID+1); ++j) {
                float y = p.xy[2*(i*(GRID+1)+j)+1];
                above &= y < -top-1;
                below &= y > p.height-top+1;
            }
            if (!above && !below) {
                first = min(first, i);
                last = i;
            }
        }
        for (int col = 0; col < 2; ++col) {
            if (g.n >= CARDS) { g.n = -1; return; }
            g.card[g.n] = row*2+col;
            g.first[g.n] = first;
            g.bands[g.n++] = last-first+1;
        }
    }
}

// Independent pixel-space score. Maximize the number of visible pixels
// served by cached rows, then minimize the distance from the previous band.
__global__ void canvas_oracle(const scan *cases, unsigned *errors) {
    int id = blockIdx.x*blockDim.x + threadIdx.x;
    if (id >= SCANS) return;
    scan c = cases[id];
    int best = -1, distance = ROWS, actual = -1;
    for (int start = 0; start+c.capacity <= ROWS; ++start) {
        int visible = 0;
        for (int row = start; row < start+c.capacity; ++row) {
            int y = row*c.pitch-c.top;
            visible += max(0, min(y+c.pitch, c.height)-max(0, y));
        }
        if (start == c.selected) actual = visible;
        if (visible > best) { best = visible; distance = ROWS; }
        if (visible == best) distance = min(distance, abs(start-c.previous));
    }
    if (actual != best || abs(c.selected-c.previous) != distance)
        atomicAdd(errors, 1u);
}

// Read the actual compact allocation, never an offset into a full-size
// glass replica. Every pixel and both sides of the filter join must match.
__global__ void reconstruct(const uint32_t *bg, const uint32_t *tail,
                            const uint32_t *expected, int split, int count, unsigned *errors) {
    int i = blockIdx.x * blockDim.x + threadIdx.x;
    if (i >= count) return;
    if ((i < split ? bg[i] : tail[i-split]) != expected[i])
        atomicAdd(errors, 1u);
}

static void test_planes() {
    constexpr int limit = 1300000;
    uint32_t *bg = new uint32_t[limit], *fg = new uint32_t[limit], *a, *b, *c;
    unsigned *errors, result;
    check(cudaMalloc(&errors, sizeof(result)));
    check(cudaMemset(errors, 0, sizeof(result)));
    check(cudaMalloc(&a, 4*limit));
    check(cudaMalloc(&c, 4*limit));
    int pixels = 0, saved = 0, baked = 0, compact[2] = {};
    for (int i = 0; i < limit; i++) bg[i] = i*0x9e3779b1u;
    check(cudaMemcpy(a, bg, 4*limit, cudaMemcpyHostToDevice));
    const int sizes[][2] = {{241,319}, {480,854}, {720,1280}, {800,1600}, {1200,720}};
    for (auto &size : sizes) {
        int w = size[0], h = size[1], n = w*h;
        const int starts[] = {0, h/2, 3*h/4-1, 3*h/4, 3*h/4+1, h-1, h};
        constexpr int synthetic = sizeof(starts) / sizeof(*starts);
        for (int j = 0; j < synthetic + 2; j++) {
            int top = h;
            if (j < synthetic) {
                for (int i = 0; i < n; ++i)
                    fg[i] = i < starts[j]*w ? bg[i] : bg[i] ^ 0xff008080u;
            } else {
                top = render_planes(bg, fg, w, h, j - synthetic);
                check(cudaMemcpy(a, bg, 4*n, cudaMemcpyHostToDevice));
                baked += n;
            }
            int rows = shared(bg, fg, w, h, top);
            if (rows > top) abort();
            if (rows && j < synthetic && rows+2 > starts[j]) abort();
            int k = rows*w;
            if (j >= synthetic) compact[j - synthetic] += k;
            pixels += n;
            saved += k;
            check(cudaMalloc(&b, 4*(n-k)));
            check(cudaMemcpy(b, fg+k, 4*(n-k), cudaMemcpyHostToDevice));
            check(cudaMemcpy(c, fg, 4*n, cudaMemcpyHostToDevice));
            reconstruct<<<(n+255)/256,256>>>(a,b,c,k,n,errors);
            check(cudaGetLastError());
            check(cudaFree(b));
        }
    }
    check(cudaMemcpy(&result,errors,sizeof(result),cudaMemcpyDeviceToHost));
    if (result || !compact[0] || !compact[1]) abort();
    printf("GNU23 bakes: %d pixels, saved %d Pear and %d Launcher pixels\n", baked, compact[0], compact[1]);
    printf("CUDA: %d reconstructed pixels, %d shared, zero differences\n",pixels,saved);
    check(cudaFree(a)); check(cudaFree(c)); check(cudaFree(errors));
    delete[] bg;
    delete[] fg;
}

int main() {
    test_overlap();
    test_planes();
    scan *cases = new scan[SCANS], *gpu;
    scroll_cases(cases);
    unsigned *errors, count;
    check(cudaMalloc(&gpu, SCANS*sizeof(scan)));
    check(cudaMalloc(&errors, sizeof(count)));
    check(cudaMemset(errors, 0, sizeof(count)));
    layer_case *layers = new layer_case[LAYER_CASES], *plans;
    layer_cases(layers);
    check(cudaMalloc(&plans, sizeof(layer_case)*LAYER_CASES));
    check(cudaMemcpy(plans, layers, sizeof(layer_case)*LAYER_CASES, cudaMemcpyHostToDevice));
    delete[] layers;
    layer_oracle<<<(LAYER_CASES+127)/128,128>>>(plans, errors);
    check(cudaGetLastError());
    check(cudaMemcpy(&count, errors, sizeof(count), cudaMemcpyDeviceToHost));
    check(cudaFree(plans));
    if (count) { fprintf(stderr, "%u software layer budget mismatches\n", count); return 1; }
    printf("CUDA verified %d software layer budgets for regular, trim and solid rendering\n", LAYER_CASES);
    check(cudaMemcpy(gpu, cases, SCANS*sizeof(scan), cudaMemcpyHostToDevice));
    canvas_oracle<<<(SCANS+127)/128,128>>>(gpu, errors);
    check(cudaGetLastError());
    check(cudaMemcpy(&count, errors, sizeof(count), cudaMemcpyDeviceToHost));
    check(cudaFree(gpu));
    delete[] cases;
    if (count) { fprintf(stderr, "%u suboptimal software cache windows\n",count); return 1; }
    puts("CUDA verified every software cache window");
    int *deltas = new int[CONTACTS], *device;
    first_moves(deltas);
    check(cudaMalloc(&device, sizeof(int)*CONTACTS));
    check(cudaMemcpy(device, deltas, sizeof(int)*CONTACTS, cudaMemcpyHostToDevice));
    delete[] deltas;
    contact_oracle<<<(CONTACTS+127)/128,128>>>(device, errors);
    check(cudaGetLastError());
    check(cudaMemcpy(&count, errors, sizeof(count), cudaMemcpyDeviceToHost));
    check(cudaFree(device));
    check(cudaFree(errors));
    if (count) { fprintf(stderr, "%u contact mismatches\n",count); return 1; }
    printf("CUDA verified %d drag takeovers across %d viewports, %d clock/touch pairs and %d previews\n",
           TOUCH_CASES, VIEWPORTS, CLOCK_CASES, FOLLOW_CASES);
    plan *dev, *host = new plan[FRAMES];
    check(cudaMalloc(&dev, sizeof(plan)*FRAMES));
    int styles[] = {2, 7}, steps[] = {1, 4, 12, 24, 48};
    for (int style : styles) {
        profile p = style == 2 ? profile{292,366,1096,0,{}} : profile{449,560,1616,0,{}};
        for (int step : steps) {
            p.step = step;
            prepare(&p, style);
            oracle<<<FRAMES/128,128>>>(p, dev);
            check(cudaGetLastError());
            check(cudaMemcpy(host, dev, sizeof(plan)*FRAMES, cudaMemcpyDeviceToHost));
            replay(&p, host);
        }
    }
    check(cudaFree(dev));
    delete[] host;
    puts("CUDA reference matched every retained triangle, position and UV");
}
#endif
