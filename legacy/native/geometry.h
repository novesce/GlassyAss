// SPDX-License-Identifier: GPL-3.0-only
#pragma once

// libfast has no compiler runtime. ARMv5 has no divide instruction either.
static unsigned legacy_div(unsigned a, unsigned b) {
#if defined(__arm__) && !defined(__ARM_FEATURE_IDIV) && !__STDC_HOSTED__
    unsigned q = 0, bit = 1;
    while (b <= (a >> 1)) {
        b <<= 1;
        bit <<= 1;
    }
    while (bit) {
        if (a >= b) {
            a -= b;
            q |= bit;
        }
        b >>= 1;
        bit >>= 1;
    }
    return q;
#else
    return a / b;
#endif
}

// Cache both cell geometries on style/size changes. dp values come from
// Math.round(n * density), not the coarser Q8 bitmap-cache density.
enum { LEGACY_METRICS = 17, LEGACY_GEOMETRY = 8 };
static bool legacy_geometry(jint *v) {
    const int palette = v[0], requested = v[1], scale = v[2], automatic = v[3];
    const int width = v[4], height = v[5], icon = v[6], names = v[7];
    const int d4 = v[8], d6 = v[9], d16 = v[10], d20 = v[11], d24 = v[12];
    const int d28 = v[13], d32 = v[14], d36 = v[15];
    // Preserve the original Java arithmetic for corrupt settings or
    // degenerate displays rather than overflowing a C signed integer.
    if (automatic < 3 || automatic > 8 || width < 0 || width > 1000000 ||
        height < 0 || height > 1000000 || scale < 0 || scale > 1000) return false;
    for (int i = 6; i < LEGACY_METRICS; ++i)
        if (v[i] < 0 || v[i] > 100000) return false;
    if (!d36 || !v[16]) return false;
    int columns = automatic;
    if (!port_legacy_auto_columns(requested)) {
        int cap = (int)legacy_div(width, v[16]);
        columns = requested < cap ? requested : cap;
        if (columns < 2) columns = 2;
    }
    int side = (int)legacy_div(icon * scale, 100);
    if (port_legacy_custom_size(requested, scale)) {
        int max = width > d16 ? (int)legacy_div(width - d16, port_legacy_min_columns(columns)) - d6 : 0;
        if (max < d24) max = d24;
        side = port_legacy_limit_side(side, max);
    }
    int rows = (int)legacy_div(height, side + d36);
    if (rows < 1) rows = 1;
    if (rows > 7) rows = 7;
    int cell = (int)legacy_div(height, rows);
    if (cell < side + d28) cell = side + d28;
    int pad = (port_legacy_cell_space(cell, side) - (names ? d20 : 0)) / 2;
    int libraryPad = (d32 - d20) / 2;
    v[0] = palette < 0 ? 0 : palette > 5 ? 5 : palette;
    v[1] = columns;
    v[2] = side;
    v[3] = port_legacy_grid_capacity(rows, columns);
    v[4] = cell;
    v[5] = pad > d4 ? pad : d4;
    v[6] = side + d32;
    v[7] = libraryPad > d4 ? libraryPad : d4;
    return true;
}

// First paint precedes GridView's first size callback. The display's pixel
// thresholds differ from the rounded dp dimensions used for the bitmap
// budget. Keep the two decisions separate, including at fractional density.
enum {
    LEGACY_SURFACE_WORDS = 23, LEGACY_SURFACE_OUTPUTS = 11,
    // Attach consumes these before the next grid measurement reuses m[12].
    LEGACY_CACHE_LIMIT = 12, LEGACY_BITMAP_EDGE = 22,
    LEGACY_KEYS = 1, LEGACY_MOTION = 2, LEGACY_VIEWPORT = 4
};
static bool legacy_surface(jint *v) {
    const int screen_height = v[17], narrow = v[18], short_screen = v[19];
    const int sdk = v[20], animate = v[21], edge = v[LEGACY_BITMAP_EDGE];
    const int icon = screen_height < short_screen || v[4] < narrow ? v[15] : v[6];
    const int names = v[7], inset = v[8], label = v[11];
    if (edge < 0 || edge > 80) return false;
    v[6] = icon;
    v[5] = 0;
    if (!legacy_geometry(v)) return false;
    v[3] = v[1];
    v[4] = v[6];
    int top = (v[4] - v[2] - (names ? label : 0)) / 2;
    v[5] = top > inset ? top : inset;
    v[8] = icon;
    v[9] = edge / 10;
    v[10] = (sdk >= 3 ? LEGACY_KEYS : 0) | (sdk >= 21 && animate ? LEGACY_MOTION : 0)
          | (sdk >= 35 ? LEGACY_VIEWPORT : 0);
    return true;
}

// Display lifetime plan. Words 8..16 are also legacy_geometry's dp inputs.
// The remaining pixels are shared by attach, glass, style and recycled cells.
enum {
    PX_FIRST = 8, PX_CELL_INSET = 18, PX_STEP_WIDTH = 26, PX_NARROW = 28, PX_SHORT, PX_RADIUS, PX_END, PX_WORDS
};

// Multiply a positive normal binary32 by a small integer, rounding the
// product to nearest-even *before* Math.round. Using Q8 or rounding the
// exact product directly moves some fractional-density edges by a pixel.
// The largest factor is 80, so even the full product fits in 31 bits.
// This also works on ARMv5 without a soft-float runtime.
static unsigned legacy_product(unsigned bits, unsigned factor) {
    unsigned p = ((bits & 0x7fffffu) | 0x800000u) * factor;
    unsigned shift = 8u - __builtin_clz(p);
    if (shift) {
        p += (1u << (shift - 1)) - 1u + ((p >> shift) & 1u);
        p >>= shift;
    }
    // Addition handles a significand carry into the next exponent.
    return ((bits & 0x7f800000u) + (shift << 23)) + (p - 0x800000u);
}

static int legacy_pixels(unsigned density, unsigned units) {
    unsigned product = legacy_product(density, units);
    unsigned shift = 150u - (product >> 23);
    unsigned significand = (product & 0x7fffffu) | 0x800000u;
    return (int)((significand + (1u << (shift - 1))) >> shift);
}
