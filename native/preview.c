// SPDX-License-Identifier: GPL-3.0-only
#include "ported.h"
#include "preview.h"
#include "look.h"
#include <math.h>

static void tile(float *out, float x, float y, float side, float radius) {
    out[0] = x;
    out[1] = y;
    out[2] = x + side;
    out[3] = y + side;
    out[4] = radius;
}

// The miniature has a fixed portrait aspect ratio. A negative mask
// suppresses the widget row, zero leaves its two slots empty.
int preview_tiles(float *out, int width, int height, int columns, int widgets) {
    if (width <= 0 || height <= 0 || columns < 4 || columns > 6)
        return 0;
    float step = width / (columns + 2.f / 3);
    float side = step * 2 / 3, pad = step * .5f;
    float top = side;
    int n = 0;
    if (widgets >= 0) {
        float span = step + side;
        for (int i = 0; i < 2; ++i)
            if (widgets & (1 << i))
                tile(out + n++ * PREVIEW_WORDS, i ? width - pad - span : pad, top, span, side * .44f);
        top += step * 13 / 6;
    }
    for (float y = top; y + side < height - step / 3 && n + columns <= PREVIEW_TILES; y += step * 7 / 6)
        for (int col = 0; col < columns; ++col)
            tile(out + n++ * PREVIEW_WORDS, pad + col * step, y, side, side * .21f);
    // The guide shows how Auto Arrange closes gaps. Keep the regular
    // preview geometry and avoid allocating or changing any Home cells.
    if (widgets == -2 && n >= 10) {
        for (int i = 3; i < n - 2; ++i) {
            int next = i + 1 + (i >= 6);
            __builtin_memcpy(out + i * PREVIEW_WORDS, out + next * PREVIEW_WORDS,
                             PREVIEW_WORDS * sizeof *out);
        }
        n -= 2;
    }
    return n;
}

void preview_frame(float *out, int width, int height, int effect, float progress) {
    for (int i = 0; i < 2; i++, out += PREVIEW_FRAME / 2) {
        float phase = progress - i;
        struct page_effect pose = page_effect(effect, phase);
        bool zoom = effect == 4 && phase != 0 && fabsf(phase) < 1;
        out[0] = -phase * width;
        out[1] = zoom ? width * .5f : 0;
        out[2] = zoom ? height * .5f : 0;
        out[3] = effect == 2 ? pose.angle : 0;
        out[4] = effect == 3 ? pose.angle : 0;
        out[5] = zoom ? pose.scale : 1;
        out[6] = effect == 5 ? pose.alpha : out[5];
    }
}

void preview_chip(float *out, int w, int b, int sw, int sh, float d) {
    float m = port_swatch_margin(d);
    out[0] = sw > 0 ? port_swatch_sky_top(b, w, sh, sw) : 0;
    out[1] = m;
    out[2] = port_swatch_right(w, m);
    out[3] = port_swatch_bottom(b, m);
    out[4] = port_swatch_inner_width(w, m);
    out[5] = port_swatch_inner_height(b, m);
    out[6] = port_swatch_radius(b);
}

bool preview_settings(int area, int key) {
    return area != LK_LEFT && area != LK_RIGHT &&
        ((key >= LK_ACCENT && key <= LK_METER) || (key >= LK_PANEL && key <= LK_SUB));
}

static inline void emit(struct preview_scene *plan, int *count, enum preview_verb verb,
                        int32_t color, int index, float x, float y, float a, float b, float c) {
    int i = (*count)++;
    int32_t *attrs = plan->attrs[i];
    float *p = plan->coords[i];
    attrs[0] = verb;
    attrs[1] = color;
    attrs[2] = index;
    p[0] = x; p[1] = y; p[2] = a; p[3] = b; p[4] = c;
}

static inline void text(struct preview_scene *plan, int *count, int index, float x,
                        float y, float size, int32_t color) {
    emit(plan, count, PV_TEXT, color, index, x, y, size, 0, 0);
}

static inline int32_t color(const int32_t *v, const int32_t *defaults, int key) {
    return v[key] ? v[key] : defaults[port_look_color_index(key)];
}

int preview_look(struct preview_scene *p, struct preview_sample sample,
                 const int32_t *v, const int32_t *defaults, struct preview_theme theme) {
    float w = sample.width, b = sample.height, d = sample.density;
    int area = sample.area, key = sample.key, n = 0;
    float m = 9 * d, rad = fminf(24 * d, b * .24f);
    p->sky_top = sample.sky_width > 0 ? port_look_preview_sky_top(sample.height, sample.width, sample.sky_height, sample.sky_width) : 0;
    p->margin = m;
    p->right = port_look_preview_right(sample.width, m);
    p->bottom = port_look_preview_bottom(sample.height, m);
    p->inner_w = port_look_preview_inner_width(sample.width, m);
    p->inner_h = port_look_preview_inner_height(sample.height, m);
    p->radius = rad;
    p->wash = (color(v, defaults, LK_SKY) & 0xffffff) | ((uint32_t)(v[LK_WASH] * 255 / 100) << 24);
    p->shadow = color(v, defaults, LK_SHADE);
    p->blur = v[LK_SHADOW] > 0 ? v[LK_SHADOW] * d : 0;
    p->bold = v[LK_WEIGHT] == 2;
    p->filter = 0;

    if (area == LK_LEFT || area == LK_RIGHT) {
        float s = b * .33f, x = w * .27f, y = b * .5f;
        if (area == LK_LEFT && v[LK_DIAL] != 2) {
            int32_t mark = color(v, defaults, LK_MARK), hands = color(v, defaults, LK_CLOCK);
            emit(p, &n, PV_CIRCLE, color(v, defaults, LK_FACE), 0, x, y, s, 0, 0);
            // Preserve twelve incremental Canvas rotations about the same pivot.
            emit(p, &n, PV_MARKS, mark, 12, x, y, y - s * .84f, s * .035f, 30);
            if (!v[LK_DIAL]) text(p, &n, PV_TWELVE, x, y - s * .59f, s * .27f, mark);
            emit(p, &n, PV_LINE, hands, 0, x, y, x - s * .38f, y - s * .35f, s * .09f);
            emit(p, &n, PV_LINE, hands, 0, x, y, x + s * .53f, y - s * .45f, s * .09f);
            if (v[LK_SECONDS] && !sample.lite)
                emit(p, &n, PV_LINE, color(v, defaults, LK_HAND), 0, x, y, x + s * .16f, y + s * .86f, d);
        } else if (area == LK_LEFT) {
            text(p, &n, PV_TIME, w * .26f, y, s * .76f, v[LK_CLOCK] ? v[LK_CLOCK] : -1);
        } else {
            int32_t month = color(v, defaults, LK_MONTH);
            text(p, &n, PV_DAYS, x, b * .34f, s * .34f, month);
            emit(p, &n, PV_CIRCLE, month, 0, x, b * .63f, s * .33f, 0, 0);
            text(p, &n, PV_16, w * .17f, b * .63f, s * .4f, color(v, defaults, LK_DAY));
            text(p, &n, PV_17, x, b * .63f, s * .4f, color(v, defaults, LK_TODAY));
            text(p, &n, PV_18, w * .37f, b * .63f, s * .4f, color(v, defaults, LK_WEEKEND));
        }
        text(p, &n, area == LK_LEFT ? PV_CLOCK : PV_CALENDAR, w * .71f, y, 16 * d,
             v[LK_WIDGET_INK] ? v[LK_WIDGET_INK] : color(v, defaults, LK_INK));
    } else if (preview_settings(area, key)) {
        emit(p, &n, PV_BOX, theme.panel, 0, m, m, w - m, b - m, rad);
        // RectF.inset subtracts the margin again from the rounded outer edges.
        emit(p, &n, PV_BOX, theme.card, 0, m + m, m + m, w - m - m, b - m - m, rad * .6f);
        text(p, &n, PV_SETTINGS, w * .32f, b * .4f, 16 * d, theme.ink);
        text(p, &n, PV_APPEARANCE, w * .32f, b * .64f, 12 * d, v[LK_SUB] ? v[LK_SUB] : (int32_t)0xff8b8b8b);
        int toggle = key == LK_RADIO || key == LK_METER ? key : LK_SWITCH;
        emit(p, &n, PV_BOX, color(v, defaults, toggle), 0, w * .64f, b * .31f, w * .8f, b * .55f, b * .12f);
        emit(p, &n, PV_CIRCLE, -1, 0, w * .8f - b * .12f, b * .43f, b * .10f, 0, 0);
        text(p, &n, PV_EDIT, w * .72f, b * .68f, 13 * d, color(v, defaults, LK_ACCENT));
    } else if (area == LK_SEARCH || key == LK_DOT || key == LK_RESULT) {
        text(p, &n, PV_SEARCH, w * .5f, b * .4f, 18 * d, color(v, defaults, key == LK_RESULT ? key : LK_PEBBLE));
        for (int i = -1; i < 2; ++i)
            emit(p, &n, PV_CIRCLE, color(v, defaults, LK_DOT), 0, w * .5f + i * 14 * d,
                 b * .67f, (i ? 3 : 4) * d, 0, 0);
    } else {
        float cell = p->inner_w / 4, side = fminf(cell * .66f, b * .44f) * v[LK_SIZE] / 100;
        float y = b * (v[LK_LABELS] ? .405f : .5f);
        int label = area == LK_SHELF ? LK_LIBRARY : area == LK_FOLDERS ? LK_FOLDER : LK_INK;
        float size = fminf(12 * d, cell * .17f) * v[LK_FONT] / 100;
        for (int i = 0; i < 4; ++i) {
            float x = m + cell * (i + .5f);
            emit(p, &n, PV_ICON, 0x45ffffff, i, x - side / 2, y - side / 2,
                 x + side / 2, y + side / 2, side * .25f);
            if (v[LK_LABELS])
                emit(p, &n, PV_LABEL, color(v, defaults, label), i, x, b * .77f, size,
                     x - cell * .47f, x + cell * .47f);
        }
    }
    return n;
}

// Preserve interleaving: each caption is clipped and painted immediately
// after its icon. The two independent paints let the same label run span
// all four icons, and the calendar dates share one text measurement.
void preview_paint(struct preview_scene *p, int count, int icon_mode, int32_t tint) {
    bool initialized[2] = {}, have_width = false;
    int32_t ink[2] = {};
    float width = 0, size = 0;
    bool captions = false;
    p->filter = 0;
    for (int i = 0; i < count; ++i) {
        int32_t *cmd = p->attrs[i];
        int verb = cmd[0];
        if (verb == PV_ICON) {
            // Collapse equivalent matrices. The tint alpha is ignored by
            // material_filter, and monochrome does not use the tint at all.
            if (icon_mode)
                p->filter = icon_mode == 2 ? (int32_t)(0xff000000u | (uint32_t)tint) : 1;
            // The Android bitmap may have been recycled since publication.
            // Both the bitmap and fallback select their own color at draw.
            initialized[0] = false;
            continue;
        }
        bool text = verb == PV_TEXT || verb == PV_LABEL;
        captions |= verb == PV_LABEL;
        if (!initialized[text] || ink[text] != cmd[1]) {
            cmd[0] |= PV_SET_INK;
            ink[text] = cmd[1];
        }
        if (text && (!initialized[text] || size != p->coords[i][2])) {
            size = p->coords[i][2];
            cmd[0] |= PV_SET_SIZE;
        }
        if (verb == PV_LINE && (!have_width || width != p->coords[i][4])) {
            width = p->coords[i][4];
            have_width = true;
            cmd[0] |= PV_SET_WIDTH;
        }
        initialized[text] = true;
    }
    // All other text in the preview is bold and unshadowed.
    if (!captions) {
        p->bold = true;
        p->blur = 0;
    }
}

// Fold change detection and dispatch into one pass. Visit backwards so
// the low nibble is always the first setter, even for a sparse frame.
uint64_t preview_actions(const float *before, const float *after) {
    uint32_t pages[2] = {};
    for (int index = PREVIEW_FRAME - 1; index >= 0; --index) {
        if (before[index] == after[index]) continue;
        int child = port_miniature_page(index);
        pages[child] = (pages[child] << 4) | (port_miniature_property(index) + 1);
    }
    return pages[0] | ((uint64_t)pages[1] << 32);
}

unsigned preview_changes(const float *before, const float *after) {
    if (!before) return (1u << PREVIEW_FRAME) - 1;
    unsigned mask = 0;
    for (int i = 0; i < PREVIEW_FRAME; ++i)
        if (before[i] != after[i]) mask |= 1u << i;
    return mask;
}

// Preserve View setter order (especially pivot before rotation). A zero
// nibble terminates the list, even when page zero needs no updates.
uint64_t preview_updates(unsigned changes) {
    static_assert(PREVIEW_FRAME == 14);
    uint64_t list = 0;
    for (int i = 1; i >= 0; --i) {
        int k = port_preview_transform_base(i);
        unsigned page = changes >> k;
        if (!port_preview_has_changes(page)) continue;
        if (port_preview_alpha_changed(page)) list = (list << 4) | (port_offset_6(k) + 1);
        if (port_preview_scale_changed(page)) list = (list << 4) | (port_offset_5(k) + 1);
        if (port_preview_rotation_y_changed(page)) list = (list << 4) | (port_offset_4(k) + 1);
        if (port_preview_rotation_changed(page)) list = (list << 4) | (port_offset_3(k) + 1);
        if (port_preview_pivot_y_changed(page)) list = (list << 4) | (port_offset_2(k) + 1);
        if (port_preview_pivot_x_changed(page)) list = (list << 4) | (port_offset_1(k) + 1);
        if (port_preview_translate_changed(page)) list = (list << 4) | (k + 1);
    }
    return list;
}

unsigned preview_ramps(const float before[3], const float hsv[3], bool slider) {
    // A swatch or pasted color is authoritative RGB, not an HSV round trip.
    // Only a slider sample has already been converted from this exact tuple.
    bool hue = before[0] != hsv[0];
    bool full = slider && hsv[2] == 1.f;
    unsigned sat = PV_KEEP, value = PV_KEEP;
    if (hue) sat = full && hsv[1] == 1.f ? PV_SAMPLE : PV_CONVERT;
    if (hue || before[1] != hsv[1]) {
        if (full) value = PV_SAMPLE;
        else if (hsv[1] == 1.f) value = PV_SATURATION;
        else value = PV_CONVERT;
    }
    return sat | (value << 2);
}

void preview_chips(float *out, const int32_t *sizes, int count, int sw, int sh, float d) {
    // Weighted columns usually have one or two widths. Copy exact matches,
    // including non-adjacent ones, without quantizing the sky crop.
    for (int i = 0; i < count; ++i) {
        int w = sizes[2*i], h = sizes[2*i+1];
        float *dst = out + i * PV_CHIP;
        int j = i - 1;
        while (j >= 0 && (w != sizes[2*j] || h != sizes[2*j+1])) --j;
        if (j >= 0) __builtin_memcpy(dst, out + j * PV_CHIP, PV_CHIP * sizeof *out);
        else preview_chip(dst, w, h, sw, sh, d);
    }
}
