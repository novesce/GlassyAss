// SPDX-License-Identifier: GPL-3.0-only
#include "material.h"
#include "pane.h"
#include "textures.h"
#include <assert.h>
#include <stdio.h>

// Replay both masks in Canvas order against the original packed display list.
static void layers(void) {
    for (int mode = LK_ORIGINAL; mode <= LK_CLAY; ++mode)
    for (int tile = -1; tile <= LK_IMAGE + 1; ++tile)
    for (int bits = 0; bits < 8; ++bits) {
        int32_t style[LK_STRIDE] = {
            [LK_MODE]=mode, [LK_PATTERN]=tile, [LK_OPACITY]=bits&1 ? 87 : 0,
            [LK_SHINE]=bits&2 ? 77 : 0, [LK_STROKE]=bits&4 ? 5 : 0
        };
        Material m;
        assert(material_compile(style, 2.625f, &m));
        int32_t *p = m.color;
        int plain = p[MAT_OPS], textured = p[MAT_OPS_TEXTURED];
        int dims = material_dimensions(p);
        material_canvas(p);
        assert(material_dimensions(p) == dims);
        int stops = p[MAT_FILL_COUNT];
        assert((p[MAT_FLAGS] & 255) == (stops ? MAT_FILL + stops : 0));
        assert(!!(p[MAT_FLAGS] & MAT_CLAY_STOPS) == (mode == LK_CLAY));
        for (int loaded = 0; loaded <= 1; ++loaded) {
            bool available = loaded && tile > 0 && tile <= LK_IMAGE;
            int ops = available ? textured : plain;
            int mask = p[loaded && p[MAT_PATTERN] ? MAT_OPS_TEXTURED : MAT_OPS];
            for (int op = 1; op <= 6; ++op) {
                if (!(mask & (1 << op))) continue;
                assert((ops & 15) == op);
                ops >>= 4;
            }
            assert(!ops);
            if (mask & (1 << COAT_BEVEL))
                for (int i = 0; i < 3; ++i)
                    assert(p[MAT_BEVEL_ALPHA+i] == 77*(87*255/100)/(100*(i+1)));
        }
    }
}

int main(void) {
    layers();
    for (int dim = -1; dim <= 32769; ++dim) {
        int sample = 1;
        while (dim / sample > 384) sample *= 2;
        if (dim <= 0 || dim > 32768) sample = 0;
        assert(texture_sample_size(dim, 1) == sample);
        assert(texture_sample_size(1, dim) == sample);
    }
    for (int i = 0; i < 4096; ++i) {
        float density = i / 256.f;
        struct aero_palette p = pane_aero(density);
        int width = (int)((double)(.7f * density) + .5);
        assert(p.stroke[0] == (width > 1 ? width : 1));
        assert((uint32_t)p.stroke[1] == 0x93d7faffu && (uint32_t)p.stroke[2] == 0xd9ffffffu);
        int a = i & 255, r = 193 + ((i >> 8) & 3), g = 193 + (i >> 10);
        uint32_t color = (uint32_t)a << 24 | r << 16 | g << 8;
        struct pane_style s = pane_style(color, 0, 0, .2f, false, false, false, false, 0, false, 0, 0, 0);
        assert(s.light == (a >= 160 && r > 195 && g > 195));
    }
    puts("Canvas layers, texture sample limits and Aero strokes passed");
}
