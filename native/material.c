// SPDX-License-Identifier: GPL-3.0-only
#include "material.h"
#include "gnu23.h"
#include "ported.h"
#include "power.h"
#include "textures.h"
#include <math.h>
#include <string.h>

// The weighted sums of two channels are at most 25500. Packed red and
// blue lanes therefore have 16 bits each and never carry into each other.
[[gnu::const, gnu::always_inline]]
static inline int32_t blend(uint32_t a,uint32_t b,unsigned mix) {
    constexpr unsigned rb=0xff00ff;
    uint32_t pair=(a&rb)*(100-mix)+(b&rb)*mix;
    unsigned green=((a>>8&255)*(100-mix)+(b>>8&255)*mix)/100;
    return (int32_t)(0xff000000u|((pair>>16)/100<<16)|(green<<8)|((pair&65535)/100));
}
// At most six commands fit in one word. Construct from the rim inward,
// so execution can shift off commands from the least significant end.
static int32_t coating_ops(const int32_t *p, bool textured) {
    const int mode = p[MAT_MODE], flags = p[MAT_FLAGS];
    unsigned ops = (flags & MAT_BORDER) ? COAT_RIM : 0;
    if (mode == LK_OUTLINE || (!p[MAT_ALPHA] && !(mode == LK_GLASS && textured)))
        return ops;
    if (flags & MAT_RAISED) ops = (ops << 4) | COAT_BEVEL;
    if (flags & MAT_HIGHLIGHT) ops = (ops << 4) | COAT_GLOSS;
    if (textured) ops = (ops << 4) | COAT_PATTERN;
    if (p[MAT_PIXELS]) ops = (ops << 4) | COAT_LINES;
    return (ops << 4) | COAT_FILL;
}

bool material_compile(const int32_t *restrict p,float density,Material *restrict plan) {
    if(!(density>0 && density<=128) || (unsigned)p[LK_MODE]>LK_CLAY ||
        (unsigned)p[LK_GRAIN]>128 || (unsigned)p[LK_OPACITY]>100 ||
        (unsigned)p[LK_SHINE]>100 || (unsigned)p[LK_DEPTH]>100) return false;
    memset(plan,0,sizeof *plan);
    int32_t *out=plan->color;
    float *f=plan->dim;
    int mode=out[MAT_MODE]=p[LK_MODE];
    if(mode==LK_ORIGINAL || mode==LK_BARE) return true;
    int32_t a=out[MAT_TINT]=p[LK_TINT],b=out[MAT_END]=p[LK_END];
    int32_t light=p[LK_LIGHT] ? p[LK_LIGHT] : -1;
    int32_t rgb=light&0xffffff;
    int alpha=out[MAT_ALPHA]=p[LK_OPACITY]*255/100;
    int shine=p[LK_SHINE]*alpha;
    out[MAT_ANGLE]=p[LK_ANGLE];
    out[MAT_PATTERN]=p[LK_PATTERN]; out[MAT_PHOTO]=p[LK_PHOTO];
    out[MAT_PIGMENT]=p[LK_PIGMENT];
    out[MAT_DEPTH]=p[LK_DEPTH]*(mode==LK_GLASS?255:alpha)/100;
    out[MAT_EDGE]=p[LK_EDGE];
    out[MAT_BORDER_ALPHA]=mode==LK_OUTLINE?alpha:255;
    f[MAT_SCALE]=p[LK_GRAIN]*density;
    f[MAT_CURVE]=mode==LK_GLASS?1:p[LK_CURVE]*.01f;
    if(p[LK_STROKE]>0) {
        f[MAT_STROKE]=p[LK_STROKE]*density*.1f;
        out[MAT_FLAGS]|=MAT_BORDER;
    }
    int32_t *fill=out+MAT_FILL;
    if(mode>=LK_GRADIENT && mode<=LK_PEARL) {
        // Exact Java radians multiplier. Strict FP throughout, including LTO.
        double angle=p[LK_ANGLE]*0x1.1df46a2529d39p-6;
        f[MAT_X]=(float)cos(angle); f[MAT_Y]=(float)sin(angle);
        fill[0]=a; fill[1]=b; out[MAT_FILL_COUNT]=2;
        if(mode==LK_PEARL) {
            fill[1]=blend(a,light,38); fill[2]=b; fill[3]=blend(b,light,50); fill[4]=a;
            out[MAT_FILL_COUNT]=5;
        } else if(mode==LK_METAL) {
            fill[2]=blend(a,light,48); fill[3]=a; fill[4]=b;
            out[MAT_FILL_COUNT]=5;
        }
    } else if(mode==LK_CLAY) {
        fill[0]=blend(a,light,28); fill[1]=a; fill[2]=blend(a,0,18);
        out[MAT_FILL_COUNT]=3;
        if(p[LK_SHINE]) {
            out[MAT_BEVEL]=0xd0000000u|rgb;
            out[MAT_FLAGS]|=MAT_RAISED;
            f[MAT_STEP]=density*2;
            for(int i=0;i<3;i++) out[MAT_BEVEL_ALPHA+i]=shine/(100*(i+1));
        }
    }
    if(p[LK_SHINE] && mode!=LK_CLAY) {
        out[MAT_FLAGS]|=MAT_HIGHLIGHT;
        out[MAT_GLOSS]=0xba000000u|rgb; out[MAT_GLOSS+1]=0x32000000|rgb;
        out[MAT_GLOSS+2]=rgb; out[MAT_GLOSS+3]=0x38000000;
        out[MAT_GLOSS_ALPHA]=shine/100;
        f[MAT_STOP]=mode==LK_GLOSS?.47f:.86f;
    }
    if(mode==LK_GRID || mode==LK_STRIPE || mode==LK_DOTS || mode==LK_METAL) {
        int px=(int)((double)f[MAT_SCALE]+.5);
        px=gnu_clamp(px,3,96);
        out[MAT_PIXELS]=px;
        // Dots have no gradient. Reuse its direction slots for the Canvas center.
        if(mode==LK_DOTS) { f[MAT_X]=port_texture_dot_x(px); f[MAT_Y]=port_texture_dot_y(px); }
        f[MAT_LINE]=mode==LK_GRID ? fmaxf(1,px*.06f) : mode==LK_DOTS ? px*.14f : px*.38f;
    }
    out[MAT_OPS] = coating_ops(out, false);
    out[MAT_OPS_TEXTURED] = coating_ops(out, true);
    return true;
}

// The order is fixed. Decode once per coating instead of dispatching each
// nibble on every replay. Only probe a tile when it can affect the result.
void material_canvas(int32_t p[static MAT_COUNT]) {
    // Android setAlpha replaces (rather than multiplies) the ARGB alpha.
    // Keep shader stop colors untouched, including transparent endpoints.
    p[MAT_TINT] = (p[MAT_TINT] & 0xffffff) | ((uint32_t)p[MAT_ALPHA] << 24);
    p[MAT_EDGE] = (p[MAT_EDGE] & 0xffffff) | ((uint32_t)p[MAT_BORDER_ALPHA] << 24);
    int count = p[MAT_FILL_COUNT];
    p[MAT_FLAGS] = port_coats_has_fill(count) ? port_coats_fill_end(count) | (port_coats_clay_ramp(p[MAT_MODE]) ? MAT_CLAY_STOPS : 0) : 0;
    int type = p[MAT_PATTERN];
    if (port_coats_missing_tile(type) || type > LK_IMAGE) p[MAT_OPS_TEXTURED] = 0;
    bool pattern = false;
    for (int slot = MAT_OPS; slot <= MAT_OPS_TEXTURED; ++slot) {
        unsigned mask = 0;
        for (unsigned ops = p[slot]; port_coats_more_layers(ops); ops >>= 4) {
            int op = port_coats_next_layer(ops);
            pattern |= port_coats_pattern_layer(op);
            mask |= 1u << op;
        }
        if (mask == (1u << COAT_FILL) || mask == (1u << COAT_RIM))
            mask |= MAT_STATIC_PAINT;
        else if (mask & ((1u << COAT_BEVEL) | (1u << COAT_RIM)))
            mask |= MAT_RESTORE_FILL;
        if ((mask & (1u << COAT_PATTERN)) && p[MAT_PIGMENT]) mask |= MAT_FILTER;
        p[slot] = mask;
    }
    if (!pattern) p[MAT_PATTERN] = 0;
    else if (type != LK_IMAGE) p[MAT_PHOTO] = texture_period(type);
    if (port_glasscfg_line_overlay(p[MAT_OPS])) {
        // Metal has its own color sequence. The second color is already
        // baked into its gradient, so the line cache key is color independent.
        if (p[MAT_MODE] == LK_METAL) p[MAT_END] = 0;
        else p[MAT_FLAGS] |= (p[MAT_MODE] - LK_STRIPE + 1) << MAT_LINE_SLOT;
    }
}

int material_dimensions(const int32_t plan[static MAT_COUNT]) {
    if (!port_coating_has_gradient(plan[MAT_FILL_COUNT])) return MAT_FLOATS;
    return MAT_FLOATS + (port_coating_clay_stops(plan[MAT_MODE]) && plan[MAT_BEVEL]
        ? MAT_GEOMETRY : MAT_BEVEL_WIDTH);
}

void material_geometry(float out[static MAT_GEOMETRY], int mode, float w, float h,
                       float x, float y, float step) {
    if (!port_coating_clay(mode)) {
        float span = port_coating_span(w, x, h, y);
        float xx = port_coating_center_x(w), yy = port_coating_center_y(h);
        out[MAT_X0] = port_coating_start_x(xx, x, span);
        out[MAT_Y0] = port_coating_start_y(yy, y, span);
        out[MAT_X1] = port_coating_end_x(xx, x, span);
        out[MAT_Y1] = port_coating_end_y(yy, y, span);
        return;
    }
    out[MAT_X0] = out[MAT_Y0] = 0;
    out[MAT_X1] = port_coating_quarter(w);
    out[MAT_Y1] = h;
    if (step == 0) return;
    step = gp_fmin(step, port_coating_spacing(w, h));
    out[MAT_BEVEL_WIDTH] = step;
    for (int i = 0; port_coating_layer(i); ++i) {
        float pad = port_coating_pad(i, step);
        float *rect = out + MAT_INSETS + 3 * i;
        rect[0] = pad;
        rect[1] = port_coating_right(w, pad);
        rect[2] = port_coating_bottom(h, pad);
    }
}

void material_samples(const int32_t *src, unsigned area, int count, float density, int32_t sky,
                      int32_t *colors, float *dims) {
    if (area >= LK_AREAS || (count != MAT_GALLERY && count != MAT_FINISHES && count != MAT_SAMPLES))
        return;
    Material m = {};
    // Finish and texture edits own only the resolved surface. Keep the
    // source header in place and reuse one All record for every variant.
    LookValues draft;
    const int32_t *surface = count == MAT_GALLERY ? nullptr : look_surface(src,area);
    for (int i = 0; i < count; ++i) {
        const int32_t *v = src;
        if (count == MAT_GALLERY) {
            // Preserve saved-slot holes and resolve linked docks against All.
            v += port_coating_gallery_offset(i, MAT_PREFIX);
            if (!v[LK_SIZE]) continue;
            area = i < LK_PRESETS ? LK_ALL : LK_DOCK;
        } else if (i <= MAT_FINISHES) {
            memcpy(draft + LK_OFFSET, surface, LK_STRIDE * sizeof *surface);
            if (i < MAT_FINISHES) look_edit(draft, LK_FINISH, LK_ALL, 0, i);
            else look_edit(draft, LK_TEXTURE_SAMPLE, LK_ALL, 0, 0);
        }
        // The first texture establishes the shared grain, strength, gradients
        // and layer sequences. Subsequent chips only change the tile number.
        if (count == MAT_SAMPLES && i > MAT_FINISHES) {
            if (m.color[MAT_MODE] != LK_ORIGINAL && m.color[MAT_MODE] != LK_BARE)
                m.color[MAT_PATTERN] = i - MAT_FINISHES;
        } else if (!material_compile(surface ? draft + LK_OFFSET : look_surface(v, area), density, &m)) {
            m = (Material){};
        }
        memcpy(colors + port_coating_plan_offset(i), m.color, sizeof m.color);
        memcpy(dims + port_coating_dim_offset(i), m.dim, sizeof m.dim);
        colors[port_coating_wash_index(i)] = ((v[LK_SKY] ?: sky) & 0xffffff) | ((uint32_t)v[LK_WASH] * 255 / 100 << 24);
    }
}

// ColorMatrix.setSaturation(0), optionally post-concatenated with the
// user's channel scales. The alpha row is unchanged.
void material_filter(float out[static 20], int mode, uint32_t tint) {
    for (int i = 0; i < 3; ++i) {
        float k = mode == 2 ? ((tint >> (16 - i * 8)) & 255) / 255.f : 1;
        out[5*i] = .213f*k;
        out[5*i+1] = .715f*k;
        out[5*i+2] = .072f*k;
        out[5*i+3] = out[5*i+4] = 0;
    }
    out[15] = out[16] = out[17] = out[19] = 0;
    out[18] = 1;
}

// The lens already contains the image. Apply a thin wash over it, keeping
// the opaque fallback separate so loading a pane never obscures the optics.
void home_colors(int32_t out[static HOME_COLORS], bool night, bool light_photo, unsigned fill, bool system_lens) {
    fill=gnu_min(fill,100u);
    uint32_t tint=night?0x00555555:0x00efefef;
    out[HOME_RIM]=(int32_t)(tint | (night?0x40000000u:0x33000000u));
    out[HOME_CELL]=(int32_t)(tint | ((night?64u:51u)*fill/45 << 24));
    out[HOME_FOLDER]=(int32_t)(tint | ((night?36u:24u)*fill/45 << 24));
    out[HOME_DOCK]=night?0x2c8a8789:0x33efefef;
    out[HOME_PILL]=night?0x3d858588:0x33efefef;
    // Android composites system wallpaper outside our window. When no
    // sample can be refracted, use a neutral tint that matches the ink.
    out[HOME_FLAT]=(int32_t)(system_lens ? (light_photo ? 0x80ffffffu : 0x66191b25u)
                                          : (night ? 0xec22232bu : 0xecfcfcffu));
    out[HOME_FROST]=(int32_t)(night?0x783b4050u:0x59f5f8ffu);
    // Home labels stay white. Wallpaper brightness controls their shadow.
    out[HOME_INK]=-1;
}


static int32_t pane_tint(uint32_t color, unsigned strength) {
    unsigned alpha = gnu_min(245u, (color >> 24) * strength / 45);
    return (int32_t)((color & 0xffffff) | (alpha << 24));
}

void home_ink(int32_t out[static INK_COUNT], const int32_t base[static HOME_COLORS],
              const int32_t v[static LK_COUNT], struct home_theme t) {
    bool solid = t.render_mode == FAST || t.render_mode == AERO ||
                 (t.render_mode == FULL && (!t.lens || (t.reduced && !t.launcher)));
    bool dark = look_contrast(v, -1-LK_SEARCH, solid ? t.night : !t.light);
    int32_t ink = dark ? -1 : (int32_t)0xff16171b;
    out[INK_CAPTION] = v[LK_INK] ?: base[HOME_INK];
    out[INK_SEARCH] = v[LK_PEBBLE] ?: ink;
    out[INK_DOT] = v[LK_DOT] ?: ink;
    int shadow = v[LK_SHADOW];
    // A centered 10px black halo on bright backgrounds, unless the user
    // chose their own ink, shadow color or shadow strength.
    bool halo = t.light && shadow == 1 && !v[LK_INK] && !v[LK_SHADE];
    uint32_t alpha = halo ? 0xff000000u : shadow == 1 ? 0xa0000000u : 0xee000000u;
    out[INK_SHADOW] = shadow ? (int32_t)((v[LK_SHADE] & 0xffffff) | alpha) : 0;
    float radius = halo ? 10.f : t.density * (shadow == 1 ? 1.1f : shadow == 2 ? 2.4f : 4.f);
    float offset = halo ? 0 : t.density * .45f;
    memcpy(out+INK_RADIUS, &radius, sizeof radius);
    memcpy(out+INK_OFFSET, &offset, sizeof offset);
    unsigned strength = gnu_clamp(t.fill, 0, 100);
    out[INK_DOCK] = pane_tint(base[HOME_DOCK], strength);
    out[INK_PILL] = pane_tint(base[HOME_PILL], strength);
    static constexpr unsigned colors[] = {0x84acff, 0xff9652, 0x68deac, 0xe599ff};
    unsigned color = colors[(unsigned)t.palette < gnu_countof(colors) ? t.palette : 0];
    out[INK_ACCENT] = t.accent ? (int32_t)(((unsigned)t.accent << 24) | color) : 0;
}
