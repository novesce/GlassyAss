// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdint.h>
#include <string.h>
#include "ported.h"

// Periodic shading, encoded as black/white alpha over the user's material.
// Keep the original 64-pixel coordinate system for both grain and noise.
// Noise and hashed chips need all 64. Waves, herringbone and honeycomb
// use a 32-pixel horizontal phase but repeat after just 16 rows.
enum { TEXTURE_SIDE = 64, TEXTURE_METAL_COLUMN = -1 };
static inline int texture_period(int pattern) {
    switch (pattern) {
    case 2: return 8;
    case 7: case 9: case 10: return 16;
    case 5: case 6: case 8: case 12: case 13: return 32;
    default: return TEXTURE_SIDE;
    }
}
struct texture_size { int width, height; };
static inline struct texture_size texture_size(int pattern, int side) {
    // A metal column repeats across X. Keep every row, including the seam
    // when the chosen grain isn't a multiple of the six-row brush cycle.
    if (pattern == TEXTURE_METAL_COLUMN || pattern == 0) {
        if (side < 3 || side > 96) return (struct texture_size){};
        return (struct texture_size){pattern == TEXTURE_METAL_COLUMN ? 1 : side, side};
    }
    if (pattern < 1 || pattern > 13 || side != texture_period(pattern)) return (struct texture_size){};
    return (struct texture_size){side, pattern == 6 || pattern == 8 || pattern == 13 ? 16 : side};
}
static inline int grain_distance(int x) {
    int d = (int)((unsigned)x & 15u) - 8;
    return d < 0 ? -d : d;
}
static inline int thread_value(int pattern, int x, int y, unsigned noise) {
    constexpr int8_t wave[32] = {0,2,3,4,6,7,7,8,8,8,7,7,6,4,3,2,
                                 0,-2,-3,-4,-6,-7,-7,-8,-8,-8,-7,-7,-6,-4,-3,-2};
    int u = grain_distance(x), v = grain_distance(y);
    switch (pattern) {
    case 1: return ((x^y)&4 ? (x&3) : (y&3))*56 - 85 + (int)(noise&15);
    case 2: return (((x+y)&7)<4 ? x : y)%4*62-96;
    case 3: return (int)(noise&255)-128;
    case 4: {
        unsigned n = ((unsigned)(x>>3)*29u+(unsigned)(y>>3)*97u)*0x9e3779b9u;
        int dx=(x&7)-2-(int)((n>>25)&3), dy=(y&7)-2-(int)((n>>23)&3);
        return dx*dx+dy*dy <= 1+(int)((n>>19)&3) ? (n>>31 ? -196 : 240) : 0;
    }
    case 5: return (x^y)&16 ? 132 : -96;
    case 6: return grain_distance(y+wave[x&31]/2)<2 ? 200 : 0;
    case 7: return u+v==8 ? 220 : u+v==9 ? -96 : 0;
    case 8: return ((x&16 ? y+x : y-x)&15)*13-98;
    case 9: return ((x^y)&8 ? (x&7) : (y&7))*22-150+((x^y)&1)*32;
    case 10: return u*u+v*v<=9 ? -228 : u*u+(v-1)*(v-1)<=10 ? 148 : 0;
    case 11: return wave[(y*3+wave[(x>>1)&31]/2+wave[(x+y)&31]/3)&31]*11+(int)(noise&31)-30;
    case 12: return grain_distance(x+y+wave[(x-y)&31]+wave[(y*3)&31]/3)<2 ? 155 : -18;
    case 13: {
        int dy=grain_distance(y+((x>>4)&1)*8);
        return dy==8 && u<5 ? 172 : u>=4 && 2*u+dy==16 ? 192 : 0;
    }
    default: return 0;
    }
}
static inline void texture_rect(int pattern, unsigned width, unsigned height, int32_t *restrict dst) {
    for (unsigned y=0;y<height;y++) {
        for (unsigned x=0;x<width;x++) {
            unsigned n=(y*TEXTURE_SIDE+x)*0x9e3779b9u;
            n=(n^(n>>16))*0x85ebca6bu;
            int t=thread_value(pattern,(int)x,(int)y,n>>24);
            dst[y*width+x]=(int32_t)(t<0 ? (unsigned)-t<<24 : t ? ((unsigned)t<<24)|0xffffffu : 0);
        }
    }
}

static inline void texture_region(int pattern, unsigned side, int32_t *restrict dst) {
    texture_rect(pattern, side, side, dst);
}

static inline void texture_tile(int pattern, int32_t *restrict dst) {
    texture_region(pattern, TEXTURE_SIDE, dst);
}

// Straight ARGB for Bitmap.createBitmap. The old metal strokes were
// integer-aligned, one pixel tall, with a transparent row between them.
static inline void texture_metal_rows(int width, int px, int32_t *restrict dst) {
    for (int y = 0; port_texture_row(y, px); y += 2) {
        int32_t color = port_texture_line_color(y);
        int32_t *row = dst + y * width;
        for (int x = 0; x < width; ++x) row[x] = color;
        if (port_texture_next(y) < px) memset(row + width, 0, width * sizeof *row);
    }
}

// BitmapFactory accepts a power-of-two subsample. Use integer division
// before testing the threshold, even for non-divisible image dimensions.
static inline int texture_sample_size(int width, int height) {
    int dim = width > height ? width : height;
    if (width <= 0 || height <= 0 || port_coats_oversized_texture(dim)) return 0;
    int sample = 1;
    while (dim / sample > 384) sample *= 2;
    return sample;
}
