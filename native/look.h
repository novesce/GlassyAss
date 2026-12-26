// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdint.h>
#include <stddef.h>

// GA1 is a persisted ABI. Keep in sync with Look.java. Each surface occupies
// one contiguous record. Only its mode is significant while linked (-1).
enum {
    LK_SIZE, LK_LABELS, LK_FONT, LK_WEIGHT, LK_SHADOW, LK_ICON_MODE, LK_WASH,
    LK_TRANSITION, LK_REDUCED, LK_UP, LK_DOWN, LK_INK, LK_ICON, LK_SKY, LK_PEBBLE,
    LK_DOT, LK_LIBRARY, LK_FOLDER, LK_RESULT, LK_ACCENT, LK_SWITCH, LK_RADIO,
    LK_METER, LK_MONTH, LK_HAND, LK_CLOCK, LK_DAY, LK_WEEKEND, LK_PANEL, LK_CARD,
    LK_TEXT, LK_SUB, LK_SHADE, LK_FACE, LK_MARK, LK_TODAY, LK_WIDGET_INK,
    LK_DIAL, LK_SECONDS, LK_FRAME, LK_CAPTIONS, LK_OFFSET
};
enum {
    LK_MODE, LK_TINT, LK_END, LK_OPACITY, LK_ANGLE, LK_SHINE, LK_EDGE, LK_STROKE,
    LK_GRAIN, LK_CURVE, LK_PATTERN, LK_DEPTH, LK_PHOTO, LK_PIGMENT, LK_LIGHT, LK_STRIDE
};
enum {
    LK_ORIGINAL, LK_GLASS, LK_MATTE, LK_GRADIENT, LK_GLOSS, LK_METAL, LK_PEARL,
    LK_STRIPE, LK_DOTS, LK_GRID, LK_OUTLINE, LK_BARE, LK_CLAY
};
enum {
    LK_AREAS=9, LK_IMAGE=14, LK_PRESETS=7, LK_COUNT=LK_OFFSET+LK_AREAS*LK_STRIDE,
    LK_LIMIT=1500, LK_CAPACITY=3+12*LK_COUNT+1, LK_STEPS=40
};
enum look_edit {
    LK_PRESET, LK_SET, LK_LINK, LK_MATCH, LK_FINISH, LK_TEXTURE, LK_PICTURE,
    LK_RESET_COLORS, LK_LINK_ALL, LK_STYLE_SAMPLE, LK_TEXTURE_SAMPLE
};
typedef int32_t LookValues[LK_COUNT];
static_assert(LK_COUNT==176 && LK_INK==11 && LK_DIAL==37);
static inline const int32_t *look_surface(const int32_t *v, unsigned area) {
    const int32_t *p=v+LK_OFFSET+area*LK_STRIDE;
    return p[LK_MODE]<0 ? v+LK_OFFSET : p;
}
bool look_edit(int32_t v[static LK_COUNT], unsigned op, unsigned area, unsigned key, int32_t value);
bool look_decode(int32_t *restrict v, const char *restrict code, size_t length);
size_t look_encode(const int32_t *restrict v, char *restrict code);
int32_t look_contrast(const int32_t *v,int key,int32_t fallback);
