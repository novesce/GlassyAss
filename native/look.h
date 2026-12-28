// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdint.h>
#include <stddef.h>

// The icon editor, saved looks and Settings all use the same label scale.
enum { LK_FONT_MIN = 80, LK_FONT_MAX = 115 };
static inline float look_label_size(float base, int percent) {
    return base * (percent / 100.f);
}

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
enum {
    LK_MIX_COLORS=1, LK_MIX_MATERIALS=2, LK_MIX_ICONS=4, LK_MIX_WIDGETS=8, LK_MIX_MOTION=16,
    LK_MIX_ALL=LK_MIX_COLORS|LK_MIX_MATERIALS|LK_MIX_ICONS|LK_MIX_WIDGETS|LK_MIX_MOTION
};
void look_mix(int32_t v[static LK_COUNT], const int32_t source[static LK_COUNT], unsigned mask);
bool look_recipe(int32_t v[static LK_COUNT],unsigned area,unsigned index);
bool look_copy_surface(int32_t v[static LK_COUNT], unsigned from, unsigned to);
bool look_edit(int32_t v[static LK_COUNT], unsigned op, unsigned area, unsigned key, int32_t value);
bool look_decode(int32_t *restrict v, const char *restrict code, size_t length);
size_t look_encode(const int32_t *restrict v, char *restrict code);
int32_t look_contrast(const int32_t *v,int key,int32_t fallback);

// Customize uses the same operations as Look, plus whole-draft transactions.
// The page order and the surface indices match Customize.tabs and Look.surfaces.
enum { LK_LOOKS, LK_MATERIALS, LK_COLORS, LK_WIDGETS, LK_ICONS, LK_MOTION, LK_MORE };
enum { LK_ALL, LK_DOCK, LK_SEARCH, LK_FOLDERS, LK_SHELF, LK_CONTROL, LK_MENU, LK_LEFT, LK_RIGHT };
enum {
    LK_GLOBAL = LK_TEXTURE_SAMPLE+1, LK_DEFAULT_FIELD, LK_REPLACE, LK_PLAN, LK_UNDO, LK_REDO
};
enum {
    LK_DIRTY=1, LK_REFLOW=2, LK_LINKED=4, LK_PALETTE=8, LK_SECOND=16,
    LK_EDGES=32, LK_RADIUS=64, LK_TILE_SIZE=128, LK_HAS_TEXTURE=256,
    LK_CLOCK_FACE=512, LK_SECOND_HAND=1024, LK_WIDGET_NAMES=2048,
    LK_LABEL_HINT=4096, LK_ICON_TINT=8192, LK_ICON_NAMES=16384, LK_SHADOW_COLOR=32768,
    LK_CONTROLS=65536, LK_TINTED=131072, LK_RAISED=262144, LK_IMAGE_PATTERN=524288,
    LK_CAN_UNDO=1048576, LK_CAN_REDO=2097152
};
enum { LK_RECENT=6 };
struct look_editor {
    int32_t cursor, focus, target, flags, overrides, count, recent[LK_RECENT];
};
struct look_action {
    int page, area, slot, op, key, value;
    bool remember;
};
// At most one slot is touched per transaction. A negative index is a no-op.
struct look_step { int cursor, index; };
struct look_step look_history(int cursor, int direction);
void look_plan(struct look_editor *e, const int32_t *draft, const int32_t *before, struct look_action a);
bool look_apply(struct look_editor *e, int32_t *draft, struct look_action a, const int32_t *replacement);
struct prefs_theme;
void look_theme(struct prefs_theme *theme, const int32_t *v);

// Undo records store only the span owned by the edit. The two header
// words locate the oldest record and the boundary between undo and redo.
enum { LK_LOG_MAX = 2 + LK_STEPS * (LK_COUNT + 2) };
struct look_span { int first, count; };
struct look_span look_span(const int32_t *v, struct look_action a, bool continuing);
bool look_log_mark(int32_t *log, int words, int cursor, struct look_span span, const int32_t *old);
bool look_log_swap(int32_t *log, int words, bool redo, int32_t *live);
void look_log_grow(int32_t *out, const int32_t *log, int words);
