// SPDX-License-Identifier: GPL-3.0-only
#include "gnu23.h"
#include "custom.h"
#include "look.h"
#include "ported.h"
#include <math.h>

// Only six ASCII digits, with one optional leading '#'. Zero is an invalid
// sentinel distinct from every opaque color (including black and white).
uint32_t custom_parse(const uint16_t *text, size_t n) {
    if (!text || (n != 6 && n != 7) || (n == 7 && text[0] != '#')) return 0;
    uint32_t rgb = 0;
    for (size_t i = n - 6; i < n; ++i) {
        unsigned c = text[i], hex = c - '0';
        if (hex > 9) {
            unsigned letter = (c | 32u) - 'a';
            if (letter > 5) return 0;
            hex = letter + 10;
        }
        rgb = (rgb << 4) | hex;
    }
    return rgb | 0xff000000u;
}

void custom_code(char *dst, uint32_t color) {
    dst[0] = '#';
    for (int i = 6; i; --i, color >>= 4)
        dst[i] = "0123456789ABCDEF"[color & 15];
}

// Android supplies the unrounded colorToHSV result. Only replace the channel
// that moved. Reconstructing from the three bar positions loses hue at gray,
// saturation at black, and precision on every subsequent drag.
struct custom_picker custom_picker(const float *hsv, int channel, int progress) {
    // Hue affects both ramps. Saturation affects only the value ramp.
    // Moving brightness needs neither gradient to be rebuilt.
    static constexpr int changes[] = {
        CUSTOM_HUE | CUSTOM_SAT_RAMP | CUSTOM_VALUE_RAMP,
        CUSTOM_SATURATION | CUSTOM_VALUE_RAMP, CUSTOM_BRIGHTNESS
    };
    struct custom_picker p = {.changed = (unsigned)channel < 3 ? changes[channel] :
        changes[0] | changes[1] | changes[2]};
    for (int i = 0; i < 3; ++i) {
        int scale = i == 0 ? 1 : 100, max = i == 0 ? 360 : 100;
        float value = channel == i ? gnu_clamp(progress, 0, max) / (float)scale : hsv[i];
        p.hsv[i] = value;
        p.progress[i] = (int)roundf(value * scale);
    }
    p.brightness[0] = p.saturation[0] = p.hsv[0];
    p.saturation[1] = p.saturation[2] = p.brightness[2] = 1;
    p.brightness[1] = p.hsv[1];
    return p;
}

struct custom_layout custom_layout(int width, int height, int insets, float d, float font_scale) {
    bool pinned = height - insets >= (int)roundf(490 * d);
    return (struct custom_layout){
        // The original comparison promoted fontScale to double.
        .columns = width < (int)roundf(340 * d) || font_scale > 1.2 ? 2 : 3,
        .pinned = pinned,
        .height = pinned ? gnu_min((int)roundf(132 * d), height / 6) : (int)roundf(106 * d),
    };
}

bool custom_grid(struct custom_cell *cells, int size, int columns, int selected, int sample_base) {
    static_assert((int)CUSTOM_CELLS == LK_IMAGE && LK_IMAGE > (int)LK_CLAY && LK_IMAGE >= LK_PRESETS);
    if (!cells || size < 1 || size > CUSTOM_CELLS || columns < 1 || columns > CUSTOM_CELLS)
        return false;
    bool tiles = sample_base >= 0;
    for (int start = 0; port_customize_has_row(start, size); start += columns) {
        int used = port_customize_used(columns, size, start);
        for (int i = 0; port_customize_valid(i, used); ++i) {
            int index = port_customize_index(start, i);
            bool active = tiles ? port_customize_selected(index, selected) : port_customize_selected(index, selected);
            cells[index] = (struct custom_cell){
                .new_row = i == 0, .selected = active,
                .background = tiles ? port_customize_tile_color(index, selected) : port_customize_color(active),
                .sample = tiles ? port_customize_index(sample_base, index) : -1,
            };
        }
        if (port_customize_has_gap(used, columns)) cells[start + used - 1].spacer = port_customize_gap(columns, used);
    }
    return true;
}

struct custom_panel custom_panel(const int32_t *draft, unsigned area, int flags, int overrides) {
    if (!draft || area >= LK_AREAS) return (struct custom_panel){};
    const int32_t *s = look_surface(draft, area);
    int mode = s[LK_MODE], actions = 0;
    if (!(flags & LK_EDGES)) actions |= CUSTOM_PROMPT_COLORS | CUSTOM_PROMPT_TEXTURE;
    if (!(flags & LK_PALETTE)) actions |= CUSTOM_PROMPT_TEXTURE;
    if (area != LK_ALL) {
        if (!(flags & LK_LINKED)) actions |= CUSTOM_LINK_ONE;
    } else if (overrides > 0) actions |= CUSTOM_LINK_ALL;

    struct range { uint8_t op, key, min; uint16_t max; };
    static constexpr struct range ranges[CUSTOM_SLIDERS] = {
        [CUSTOM_OPACITY] = {LK_SET, LK_OPACITY, 0, 100},
        [CUSTOM_SHINE] = {LK_SET, LK_SHINE, 0, 100},
        [CUSTOM_ANGLE] = {LK_SET, LK_ANGLE, 0, 360},
        [CUSTOM_CURVE] = {LK_SET, LK_CURVE, 0, 100},
        [CUSTOM_STROKE] = {LK_SET, LK_STROKE, 0, 50},
        [CUSTOM_DEPTH] = {LK_SET, LK_DEPTH, 0, 100},
        [CUSTOM_GRAIN] = {LK_SET, LK_GRAIN, 3, 128},
        [CUSTOM_WASH] = {LK_GLOBAL, LK_WASH, 0, 100},
        [CUSTOM_FRAME] = {LK_GLOBAL, LK_FRAME, 0, 16},
        [CUSTOM_SIZE] = {LK_GLOBAL, LK_SIZE, 80, 120},
        [CUSTOM_FONT] = {LK_GLOBAL, LK_FONT, 80, 115},
    };
    struct custom_panel p = {.mode = mode, .pattern = s[LK_PATTERN],
                             .photo = s[LK_PHOTO], .actions = actions};
    for (int i = 0; i < CUSTOM_SLIDERS; ++i) {
        auto r = ranges[i];
        int min = i == CUSTOM_STROKE && mode == LK_OUTLINE ? 1 : r.min;
        const int32_t *values = r.op == LK_GLOBAL ? draft : s;
        p.sliders[i] = (struct custom_slider){r.op, r.key, min, r.max - min, values[r.key]};
    }
    return p;
}

static void add_ink(struct custom_swatch *out, int *count, const int32_t *v,
                    const int32_t *defaults, int key) {
    int32_t value = v[key] ? v[key] : defaults[key - LK_INK];
    out[(*count)++] = (struct custom_swatch){value, key, LK_GLOBAL, LK_GLOBAL, !v[key]};
}

static void add_surface(struct custom_swatch *out, int *count, const int32_t *s, int field) {
    bool automatic = (field == LK_LIGHT || field == LK_PIGMENT) && !s[field];
    out[(*count)++] = (struct custom_swatch){automatic ? -1 : s[field], field, LK_SET,
                                           LK_DEFAULT_FIELD, automatic};
}

int custom_swatches(struct custom_swatch *out, const int32_t *v, const int32_t *defaults,
                    int page, unsigned area, int flags, int slot, bool active) {
    if (area >= LK_AREAS) return 0;
    int n = 0;
    switch (page) {
    case LK_COLORS: {
        static constexpr uint8_t fields[] = {
            LK_SKY, LK_INK, LK_SHADE, LK_PEBBLE, LK_DOT, LK_FOLDER, LK_LIBRARY, LK_RESULT,
            LK_RADIO, LK_METER, LK_ACCENT, LK_SWITCH, LK_PANEL, LK_CARD, LK_TEXT, LK_SUB
        };
        static_assert(1 + gnu_countof(fields) == CUSTOM_SWATCHES);
        int32_t accent = v[LK_ACCENT] ? v[LK_ACCENT] : defaults[LK_ACCENT - LK_INK];
        out[n++] = (struct custom_swatch){accent, 0, LK_MATCH, LK_MATCH, false};
        for (unsigned i = 0; i < gnu_countof(fields); ++i)
            add_ink(out, &n, v, defaults, fields[i]);
        break;
    }
    case LK_MATERIALS: {
        const int32_t *s = look_surface(v, area);
        if (!(flags & LK_EDGES)) break;
        if (flags & LK_PALETTE) {
            add_surface(out, &n, s, LK_TINT);
            if (flags & LK_SECOND) add_surface(out, &n, s, LK_END);
            if (flags & LK_HAS_TEXTURE) add_surface(out, &n, s, LK_PIGMENT);
            add_surface(out, &n, s, LK_LIGHT);
        }
        add_surface(out, &n, s, LK_EDGE);
        break;
    }
    case LK_WIDGETS:
        if (!active && !slot) {
            if (flags & LK_CLOCK_FACE) {
                add_ink(out, &n, v, defaults, LK_FACE);
                add_ink(out, &n, v, defaults, LK_MARK);
            }
            add_ink(out, &n, v, defaults, LK_CLOCK);
            if (flags & LK_SECOND_HAND) add_ink(out, &n, v, defaults, LK_HAND);
        } else if (!active) {
            add_ink(out, &n, v, defaults, LK_MONTH);
            add_ink(out, &n, v, defaults, LK_TODAY);
            add_ink(out, &n, v, defaults, LK_DAY);
            add_ink(out, &n, v, defaults, LK_WEEKEND);
        }
        if (flags & LK_WIDGET_NAMES) add_ink(out, &n, v, defaults, LK_WIDGET_INK);
        break;
    case LK_ICONS:
        if (flags & LK_ICON_TINT) add_ink(out, &n, v, defaults, LK_ICON);
        if (flags & LK_ICON_NAMES) {
            add_ink(out, &n, v, defaults, LK_INK);
            if (flags & LK_SHADOW_COLOR) add_ink(out, &n, v, defaults, LK_SHADE);
        }
        break;
    }
    return n;
}
