// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "indicator.h"

// LockPanel.layoutPlan. Common integer dp values are indexed directly.
// Each pair is ordered false, true. Row records use lock_rows' five-bit key.
enum {
    LOCK_DP_COUNT = 119,
    LOCK_SEGMENTS = LOCK_DP_COUNT, LOCK_PILL, LOCK_STROKE,
    LOCK_GLASS, LOCK_EDGE, LOCK_CONFIRM_FILL, LOCK_CONFIRM_EDGE, LOCK_PILL_TINT,
    LOCK_BUTTON, LOCK_LABEL_END = LOCK_BUTTON + 2, LOCK_ROW_FILL = LOCK_LABEL_END + 2,
    LOCK_DIM = LOCK_ROW_FILL + 2, LOCK_PROMPT_GAP = LOCK_DIM + 2,
    LOCK_PROMPT_RADIUS = LOCK_PROMPT_GAP + 2, LOCK_TAB_INK = LOCK_PROMPT_RADIUS + 2,
    LOCK_TAB_FILL = LOCK_TAB_INK + 2, LOCK_CORNERS = LOCK_TAB_FILL + 2,
    LOCK_ROWS = LOCK_CORNERS + 4 * 2,
    LOCK_ROW_WORDS = 5, LOCK_ROW_STYLES = 32,
    LOCK_LAYOUT_WORDS = LOCK_ROWS + LOCK_ROW_STYLES * LOCK_ROW_WORDS
};
void lock_layout(int32_t out[LOCK_LAYOUT_WORDS], float density, bool dark,
                 int32_t card, int32_t ink, int32_t line);

// Compact Canvas stream. The first eleven offsets delimit the ten marks.
enum { LOCK_DRAW_WORDS = LOCK_MARK_WORDS + LOCK_MARK_WORDS / LOCK_COMMAND };
enum lock_draw {
    LOCK_LINE, LOCK_CIRCLE, LOCK_RECT, LOCK_ARC, LOCK_ROTATE,
    LOCK_TINT_FILL, LOCK_WHITE_STROKE, LOCK_WHITE_FILL
};
int lock_draw_plan(float out[LOCK_DRAW_WORDS]);

// Resting switch frames use the same six words as drawSample. Each style
// triple holds the track index, selection color and selection radius.
enum { LOCK_FRAME = 6, LOCK_REST_WORDS = 2 * 3 };
void lock_rest(double frames[2][LOCK_FRAME], int32_t style[LOCK_REST_WORDS]);

// Keep the small row fields in byte columns. The gap is a dp index.
enum { LOCK_BIND_BYTES = LOCK_ROW_STYLES * LOCK_ROW_WORDS, LOCK_PALETTE = 32, LOCK_END = 8 };
enum { LOCK_SHARED_BYTES = LOCK_BIND_BYTES + LOCK_ROW_STYLES };
void lock_shared(int8_t *columns);
void lock_bindings(const int32_t *layout, int8_t *columns, float corners[4][8]);
int lock_glyphs(int8_t *code, float palette[LOCK_PALETTE]);
void lock_switches(double out[2][LOCK_FRAME + 3]);

// Per-dialog display decisions. The Java caller supplies the actual names.
enum { LOCK_SUMMARY = LOCK_CORNERS, LOCK_STATUS, LOCK_FILTER_ON, LOCK_FILTER_OFF,
       LOCK_FILTER_ON_FILL, LOCK_FILTER_OFF_FILL, LOCK_EMPTY, LOCK_CHANGE, LOCK_SCALE = LOCK_CHANGE + 2,
       LOCK_SCALE_COUNT = 6, LOCK_TOTAL = LOCK_SCALE + LOCK_SCALE_COUNT, LOCK_PRESELECTED,
       LOCK_MARK_BOX, LOCK_BOX_WORDS = 4, LOCK_PILL_RADIUS = LOCK_MARK_BOX + LOCK_SCALE_COUNT * LOCK_BOX_WORDS,
       LOCK_LAYOUT_SIZE };
// Fixed mark boxes follow the scale order. Centers use float bits for odd pixel sizes.
enum { LOCK_BOX_WIDTH, LOCK_BOX_HEIGHT, LOCK_BOX_CX, LOCK_BOX_CY };
void lock_panel(int32_t layout[LOCK_LAYOUT_SIZE], float corners[4][8], float density,
                bool dark, int32_t card, int32_t ink, int32_t line);
void lock_summary(int32_t *layout, int n, bool locked, int32_t line);
enum { LOCK_VERB, LOCK_COUNT, LOCK_ENABLED, LOCK_ALPHA, LOCK_SKIP, LOCK_QUOTED,
       LOCK_SUBJECT, LOCK_KEEP, LOCK_FEEDBACK_ONE, LOCK_FORMAT, LOCK_SELECTION_WORDS };
enum { LOCK_APP, LOCK_APPS, LOCK_ONE, LOCK_TWO, LOCK_THREE };
enum { LOCK_COUNT_PLURAL=-2, LOCK_COUNT_SINGLE=-1, LOCK_SINGLE_NAME=0 };
void lock_selection(int32_t *out, int n, bool locked, bool picker, bool all);

// The input column is indexed by app. On return it is indexed by visible
// row, holding lock_rows' five-bit style and one draft check bit.
enum { LOCK_REQUIRED = 1, LOCK_EXCLUDED = 2, LOCK_CHECKED = 32, LOCK_PRIORITY_STEP = 4 };
struct lock_group { int shown, protected_count, selected; };
int8_t lock_priority(const char *package);
struct lock_group lock_group_rows(int8_t *state, int32_t *order, int count, bool picker, bool locked);

// Freeze the exact adapter order before opening a bulk confirmation.
bool lock_targets(int32_t *out, int n, const int32_t *order, const int8_t *state, int shown, bool all);
