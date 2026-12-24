// SPDX-License-Identifier: GPL-3.0-only
// Offline only. The GPU independently scans every triangle band in screen
// space. Compare the C cache with that oracle and count geometry traffic.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
enum { GRID = 12, ROWS = 20, CARDS = 16, FRAMES = 1024 };
struct profile {
    int side, pitch, height, step;
    float xy[2*(GRID+1)*(GRID+1)];
};
struct plan {
    int n;
    int card[CARDS], first[CARDS], bands[CARDS];
};
#ifdef SHELF_C
#include "cards.h"
#include "launcher_glass.h"
#include <assert.h>
#include <string.h>

static struct card_mesh mesh;
static int32_t origins[4*ROWS];
_Static_assert((int)GRID == (int)CARD_GRID && (int)CARDS == (int)CARD_BATCH, "mesh ABI");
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
    struct card_draw b = {0};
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
    printf("%dpx cards, step %2dpx: %d/%d dispatches avoided, %d/%d index bytes spared\n",
           p->side, p->step, FRAMES-calls, FRAMES, saved, index_bytes);
}
#else
#include <cuda_runtime.h>
extern "C" void prepare(profile *, int);
extern "C" void replay(const profile *, const plan *);

static void check(cudaError_t error) {
    if (error != cudaSuccess) {
        fprintf(stderr, "%s\n", cudaGetErrorString(error));
        exit(1);
    }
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

int main() {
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
