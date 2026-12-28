// SPDX-License-Identifier: GPL-3.0-only
#ifndef GLASSYASS_FOLDER_H
#define GLASSYASS_FOLDER_H

#include <stdbool.h>
#include <stdint.h>

struct folder_grid {
    int columns, rows, size, pages, width, height, pad, dots;
};

struct folder_grid folder_grid(int count, bool wide, int room, int available,
                               int cell_w, int cell_h, int pad, int min_row,
                               int min_height, int dot_margin, int pitch);
struct folder_screen {
    float density;
    int width, height, left, top, right, bottom, cell_w, cell_h;
    int smallest_dp, width_dp;
    bool landscape, hinge;
};
struct folder_layout {
    struct folder_grid grid;
    int pitch, panel_bottom;
    int widths[4], heights[4];
    int label_inset, label_top, dot_side, panel_radius;
};
struct folder_layout folder_layout(int count, struct folder_screen s);
// Immutable FolderPages layout. The swipe bounds and label shadow
// radius/offset are raw float bits in the otherwise integer plan.
enum {
    FL_COLUMNS, FL_ROWS, FL_SIZE, FL_PAGES, FL_WIDTH, FL_HEIGHT, FL_DOTS,
    FL_PAD, FL_PITCH, FL_PANEL_BOTTOM, FL_WIDTHS, FL_HEIGHTS = FL_WIDTHS + 4,
    FL_LABEL_INSET = FL_HEIGHTS + 4, FL_LABEL_TOP, FL_DOT_SIDE, FL_PANEL_RADIUS,
    FL_PANEL_COLOR, FL_LABEL_SHADOW, FL_DOT_COLOR, FL_STRIP_WIDTH, FL_INITIAL,
    FL_GAP_WORDS, FL_POSE_WORDS, FL_SWIPE_LEFT, FL_SWIPE_RIGHT, FL_TITLE_X,
    FL_TITLE_Y, FL_PANEL_STROKE, FL_PANEL_TOP, FL_EXIT_HEIGHT, FL_SHADOW_RADIUS,
    FL_SHADOW_DY, FL_TITLE_BLUR, FL_TITLE_DY, FL_FOOTER_HEIGHT, FL_FOOTER_MARGIN,
    FL_WORDS
};
void folder_open_plan(const struct folder_layout *layout, float density, bool dark,
                      int initial, int32_t out[FL_WORDS]);
int folder_first_dot(const struct folder_grid *grid, int page);
int folder_icon_side(const struct folder_grid *grid, int icon, int gutter, int label);

struct folder_position {
    int title, panel, exit;
};
struct folder_position folder_position(int root, int top, int height, int title, int panel, int exit);

struct folder_view {
    int page, first, limit, first_dot, selected;
};
struct folder_view folder_view(const struct folder_grid *grid, int pixel);
// Stable pixel interval, dot changes and (on a page change only) a bounded
// strip edit. Each insertion is {child index, first rank, member limit, populated}.
enum {
    FP_LOW, FP_HIGH, FP_PAGE, FP_FIRST, FP_LIMIT, FP_DOT_START, FP_SELECTED,
    FP_CLEAR, FP_LIGHT, FP_REBUILD, FP_DOT_WORDS,
    FP_FRONT = FP_DOT_WORDS, FP_BACK, FP_LEFT, FP_RIGHT, FP_SIDE,
    FP_CHILD, FP_PIXEL, FP_NUMBER, FP_RANK, FP_INSERT,
    FP_STRIDE = 4, FP_WORDS = FP_INSERT + 3 * FP_STRIDE
};
int folder_pages(const struct folder_grid *g, int pixel, int previous, int dot_start,
                 int selected, int members, int icon, float density, int32_t out[FP_WORDS]);

int folder_pack_pages(int32_t plan[FP_WORDS], int words);

struct folder_frame { float radius; int alpha; };
struct folder_frame folder_frame(float small, float large, float initial, bool open, float fraction);
int folder_scroll(float start, float end, float fraction);
struct folder_rect { int left, top, right, bottom; };
bool folder_close_tap(float x, float y, bool editing, struct folder_rect title, struct folder_rect panel);
bool folder_badge(float x, float y, float left, float top, int width);
float folder_badge_y(float top, int width);

// Android masked action values. Capture belongs to the badge until UP
// or CANCEL, even if the window or editing state changes mid-gesture.
enum folder_touch { FC_DOWN, FC_UP, FC_MOVE, FC_CANCEL };
enum folder_touch_result {
    FC_CAPTURE = 1, FC_CONSUME = 2, FC_REMOVE = 4, FC_ARM = 8, FC_STOP = 16
};
struct folder_cell {
    int width, height, slop;
    bool captured, editing, closing, dragging, renaming;
    float left, top;
    int icon;
};
int folder_touch(struct folder_cell cell, int action, float x, float y);
enum folder_request { FC_LAUNCH, FC_HOLD, FC_TIMEOUT };
enum folder_response { FC_IGNORE, FC_OPEN, FC_DRAG, FC_MENU, FC_LONG_CLICK };
struct folder_input {
    bool closing, dragging, renaming, current, attached, focused, paging, editing, editable;
};
enum folder_response folder_input(enum folder_request request, struct folder_input input);

struct folder_snap {
    int pixel, duration;
};
// A negative duration requests the cancel animation, including edge recovery.
struct folder_snap folder_snap(const struct folder_grid *grid, int page, int shown, int duration);

struct swipe;
struct folder_snap folder_release(const struct swipe *s, int width, int pages,
        int current, int shown, bool cancel, bool tracked, float x, int speed,
        float density, bool tablet);

enum { FOLDER_MINIS = 9 };
struct folder_tile {
    int column_left, row_top, left, top, width, height;
};
struct folder_panel {
    int width, height, grid_top;
    int home_x, home_y, panel_x, panel_y;
    float left, top, source_width, source_height, translation_x, translation_y, unit;
};
struct folder_transform {
    float x, y, sx, sy;
};
struct folder_animation {
    struct folder_transform panel, tiles[FOLDER_MINIS];
    float radius;
};
struct folder_animation folder_animation(struct folder_panel panel,
                                         const struct folder_tile tiles[FOLDER_MINIS]);
float folder_radius(float small, float large, float initial, bool open, float fraction);

// The edit buffer begins with three changing pose floats per populated
// tile. Only a layout change rewrites its pivot and badge geometry tail.
enum { FB_PIVOT_X, FB_PIVOT_Y, FB_MIN_Y, FB_RADIUS, FB_HALF, FB_STROKE, FB_STRIDE };
void folder_edit_layout(int count, const int32_t *sizes, float *out);
void folder_edit_grid(const struct folder_grid *grid, int count, int icon, float *out);
int folder_badge_alpha(int64_t elapsed);

// The panel and miniature tiles share a single expanded transform. A
// transition can start at the collapsed pose or keep interrupted properties.
// Panel and tile transforms occupy the first 41 floats.
enum { FA_PANEL, FA_RADIUS = FA_PANEL + 4, FA_TILE,
       FA_TRANSFORMS = FA_TILE + FOLDER_MINIS * 4,
       FA_ALPHA = FA_TRANSFORMS, FA_DELAY, FA_DURATION, FA_POP_START, FA_POP_STEP,
       FA_POP_DURATION, FA_EXPANDED, FA_WORDS = FA_EXPANDED + 4 };
void folder_motion(const struct folder_animation *animation, bool open, float out[FA_WORDS]);

// Only Home miniatures need all six measured coordinates. The remaining
// cells can only fade, so the input tail contains just their widths.
enum {
    FA_CELLS = 16, FA_WIDTHS = 6 * FOLDER_MINIS,
    FA_MEASUREMENTS = FA_WIDTHS + FA_CELLS - FOLDER_MINIS,
    FA_PANEL_TARGET = FA_WORDS, FA_COMMANDS, FA_STEP = 3,
    FA_CAPACITY = FA_COMMANDS + FA_CELLS * FA_STEP, FA_FADE = -1
};
int folder_motion_plan(struct folder_panel panel, const int32_t *measurements, int count,
                       bool open, float out[FA_CAPACITY]);

// In-place compaction after planning. Each tile's two transform offsets
// and slot fit in one exactly representable float. Zero offsets mean fade.
int folder_pack_motion(float *motion, int words);

enum folder_event { FOLDER_START, FOLDER_MOVE, FOLDER_EXIT, FOLDER_ALARM, FOLDER_DROP, FOLDER_END };
enum folder_action {
    FOLDER_RESET_TIMER = 1, FOLDER_SCROLL = 2, FOLDER_HINT = 4, FOLDER_PREVIEW = 8,
    FOLDER_COLLAPSE = 16, FOLDER_ACCEPT = 32, FOLDER_COMMIT = 64
};
struct folder_effect {
    int actions, delay, pixel, rank;
};
struct folder_hit {
    float x, y; // Relative to the grid, including its horizontal padding.
    int dot;
    bool inside, strip;
};
struct folder_bounds {
    int box_left, box_top, panel_left, panel_top, panel_height, title_top, grid_top;
    int dots_top, dots_bottom, dot_left, pitch, first_dot;
    int exit_left, exit_top, exit_right, exit_bottom;
};
struct folder_drag {
    struct folder_grid grid;
    int count, page, origin, gap, hover, direction;
    float x, y; // Last pointer relative to the panel, retained for dwell alarms.
    enum { FD_IDLE, FD_TRACK, FD_EDGE, FD_SETTLE, FD_OUTSIDE, FD_CLOSED } phase;
};

void folder_start(struct folder_drag *d, int count, int page, int origin);
struct folder_hit folder_sample(struct folder_drag *d, enum folder_event event,
                                float x, float y, const struct folder_bounds *bounds);
struct folder_effect folder_step(struct folder_drag *d, enum folder_event event,
                                 struct folder_hit hit);

// Four words per cell on the current and adjacent pages.
enum { FOLDER_STRIDE = 4, FOLDER_WORDS = 3 * 16 * FOLDER_STRIDE };
int folder_moves(const struct folder_grid *grid, int current, int origin, int gap,
                 int target, bool animate, bool reduced, int32_t out[FOLDER_WORDS]);
// Resolve logical offsets against each measured cell, including weight rounding.
int folder_preview(const struct folder_grid *grid, int current, int origin, int gap,
                   int target, bool animate, bool reduced, const int32_t sizes[FOLDER_WORDS / 2],
                   int32_t out[FOLDER_WORDS]);

// Only cells requiring a View update are returned. Bits in laid_out refer
// to strip children (including the adjacent pages), not absolute page numbers.
enum { FG_INDEX, FG_X, FG_Y, FG_ALPHA, FG_DELAY, FG_STRIDE, FG_WORDS = 3 * 16 * FG_STRIDE };
int folder_gap(const struct folder_grid *grid, int current, int origin, int gap, int target,
               bool animate, bool reduced, unsigned laid_out, int32_t out[FG_WORDS]);

// Dialog lifecycle. Only the low two bits persist across events. The rest
// describe a single UI dispatch, including interrupted drag-out animations.
enum folder_window_event {
    FW_SHOW, FW_BACK, FW_LEAVE, FW_CANCEL, FW_RELEASE, FW_ANIMATION_END
};
enum folder_window_effect {
    FW_CLOSING = 1, FW_COLLAPSED = 2, FW_RENAME = 4, FW_OPEN = 8, FW_CLOSE = 16,
    FW_ANIMATE = 32, FW_RESET = 64, FW_SNAP = 128, FW_DISMISS = 256, FW_HIDE = 512,
    FW_RESET_STRIP = 1024
};
struct folder_window {
    bool current, attached, finishing, editing, dragging;
    bool measured, source, reduced, transparent, settling;
};
int folder_window_step(int state, enum folder_window_event event, struct folder_window window);

// Ordered one-shot UI operations, low nibble first. The UI keeps the
// sequence in a local because dispatch can synchronously reuse scratch.
enum folder_op {
    FO_RESET_TIMER = 1, FO_SCROLL, FO_HINT, FO_PREVIEW, FO_COLLAPSE, FO_ALARM, FO_COMMIT, FO_ACCEPT
};
int folder_drag_ops(struct folder_effect effect, bool drop, bool reduced);
enum { FG_PACKED = 3 };
int folder_pack_gap(int32_t *gap, int words);
enum { FW_STATE, FW_LABEL, FW_PANEL_ALPHA, FW_NAME_ALPHA, FW_BACKDROP_ALPHA,
       FW_DISMISS_NOW, FW_SNAP_NOW, FW_DIRECTION, FW_START_SMALL, FW_PLAN };
void folder_transition(int state, enum folder_window_event event, struct folder_window window,
                       int32_t out[FW_PLAN]);

enum folder_edit_kind {
    FE_IGNORE, FE_DISMISS, FE_MENU, FE_REORDER, FE_REPLACE, FE_SPLIT, FE_EXTRACT
};
struct folder_edit { int kind, position; };
// A negative target extracts the app to Home. The returned position is
// either its insertion slot or the scroll pixel of the new folder page.
struct folder_edit folder_member_edit(int slot, int slots, int pins, int members,
    int from, int target, bool stale, int page_size, int width);
int folder_saved_pins(int action, int dock, int saved, int from, int to);

// Edit controls and shortcut card. Both menus use the same vector
// command format, in their original local coordinate systems.
enum { EB_LEFT, EB_TOP, EB_RIGHT, EB_WIDTH, EB_HEIGHT, EB_PAD_X, EB_PAD_Y,
       EB_FILL, EB_RADIUS, EB_STROKE, EB_INK, EB_MENU_FILL, EB_MENU_WIDTH, EB_MENU_PAD,
       EB_MENU_RADIUS, EB_GAP, EB_MARGIN, EB_ICON, EB_ELEVATION, EB_WORDS };
void edit_bar_plan(struct folder_screen s, int fallback_w, int fallback_h,
                   bool dark, bool launcher, int32_t out[EB_WORDS]);

enum menu_glyph { MG_INFO, MG_RENAME, MG_EDIT, MG_REMOVE, MG_MORE,
                  MG_WIDGET, MG_GRID, MG_WALLPAPER, MG_COUNT };
enum menu_primitive { MG_RECT = 1, MG_CIRCLE, MG_LINE, MG_POINT };
enum { MG_ROTATION, MG_STROKE, MG_COUNT_OPS, MG_FIRST,
       MG_STEP = 6, MG_STRIDE = MG_FIRST + 4 * MG_STEP, MG_WORDS = MG_COUNT * MG_STRIDE };
void menu_glyphs(float out[MG_WORDS]);

// First ten words go straight to shortcut_rect after Android measures
// the ScrollView. Reuse its four unused tail words for the reveal clip.
enum { SM_LEFT = 4, SM_TOP, SM_RIGHT, SM_BOTTOM, SM_WIDTH, SM_HEIGHT, SM_LIMIT,
       SM_PADDING, SM_RADIUS, SM_COLOR, SM_ELEVATION, SM_START, SM_END, SM_ROW,
       SM_MARGIN_X, SM_MARGIN_Y, SM_LTR_LEFT, SM_ICON_INSET, SM_MASK_DP,
       SM_COUNT, SM_ROWS, SM_ROW_WORDS = 3, SM_WORDS = SM_ROWS + 5 * SM_ROW_WORDS };
enum shortcut_action { SM_APP_INFO, SM_RENAME_APP, SM_EDIT_HOME, SM_REMOVE_APP,
                       SM_MORE, SM_RENAME_FOLDER, SM_REMOVE_FOLDER };
void shortcut_menu_plan(struct folder_screen s, bool dark, bool modern, bool folder,
                        int32_t out[SM_WORDS]);
int shortcut_pack_rows(int32_t plan[SM_WORDS]);
enum shortcut_transition { SM_DETACH = -1, SM_SHOW = 0, SM_ANIMATE = 280 };
int shortcut_transition(float shown, bool open, bool reduced);
struct shortcut_frame { float alpha; struct folder_rect clip; };
struct shortcut_frame shortcut_frame(int width, int height, int x, int y,
                                     float start, float target, float fraction);

// Android redraws cells separately. Store immutable bindings with the grid,
// and copy only the two alphas and changing translations/rotations per tick.
enum { FD_FILL, FD_LINE, FD_POSES, FD_BADGE = FD_POSES + 3 * FA_CELLS,
       FD_PIVOTS = FD_BADGE + 4, FD_WORDS = FD_PIVOTS + 2 * FA_CELLS,
       FL_GRID = FL_WORDS, FL_CAPACITY = FL_GRID + 4 * (2 + 4 * 3) + 1 };
int folder_bind_grid(const struct folder_grid *g, int32_t layout[FL_CAPACITY]);
int folder_draw_plan(const struct folder_grid *grid, int count, int icon, int64_t elapsed,
                     float draw[FD_WORDS]);

// Each transition has at most one label effect and one panel effect.
enum { FW_NONE, FW_FINISH_NAME, FW_RESTORE_LABEL, FW_EXIT_LABEL };
enum { FW_IDLE, FW_HIDE_PANEL, FW_SET_ALPHA, FW_EXPAND, FW_SHRINK };
enum { FW_UI_STATE, FW_UI_CLOSING, FW_UI_LABEL, FW_UI_ACTION, FW_UI_ALPHA,
       FW_UI_TITLE, FW_UI_BACKGROUND, FW_UI_DISMISS, FW_UI_SNAP, FW_UI_RESET, FW_UI_WORDS };
void folder_window_plan(int state, enum folder_window_event event, struct folder_window w,
                        int32_t out[FW_UI_WORDS]);
enum { FG_KEEP = -2, FG_PLACE = -1 };
int folder_gap_plan(const struct folder_grid *grid, int current, int origin, int gap, int target,
                    bool animate, bool reduced, unsigned laid_out, int32_t out[FG_WORDS]);

// Ordered animator arguments, followed by two terminated slot lists.
// Only the first nine slots can carry reset and target transforms.
enum { FA_UI_PANEL = 7, FA_UI_TARGET = 11, FA_UI_TILES = 15,
       FA_UI_WORDS = FA_UI_TILES + FA_CELLS + 8 * FOLDER_MINIS + 2 };
int folder_playback(const float *motion, int words, bool reset, float out[FA_UI_WORDS]);
enum { FC_PASS, FC_START_TIMER, FC_STOP_TIMER, FC_TAKE, FC_EAT, FC_DELETE };
int folder_touch_plan(struct folder_cell c, int action, float x, float y);

// A flat page binds only populated slots. All three resident pages use the
// same fixed coordinates, including odd remainders from LinearLayout.
enum { FF_SLOT = 6, FF_WORDS = FL_GRID + FF_SLOT * FA_CELLS,
       FF_TRANSFORMS = FA_UI_TILES + 4 * FOLDER_MINIS };
int folder_flat_grid(const struct folder_layout *layout, int32_t out[FF_WORDS]);
int folder_flat_motion(const struct folder_grid *grid, struct folder_panel panel,
                       const int32_t *offsets, int count, int side, bool open,
                       float out[FF_TRANSFORMS]);

// Per-dialog state. The dwell target (drag.page) can lead the visible
// page during a scroll. The rendered gap can also differ from drag.gap
// while collapsing, or when restoring an interrupted drag.
struct folder_strip {
    struct folder_drag drag;
    int page, first_dot, selected, preview;
    int scroll_start, scroll_end;
};
struct folder_strip folder_strip_init(struct folder_grid grid);
int folder_mount(struct folder_strip *s, int pixel, bool reset, int members,
                 int icon, float density, int32_t out[FP_WORDS]);

enum folder_seek { FS_PAGE, FS_RELEASE, FS_EDGE, FS_HINT, FS_INTERRUPT };
struct folder_snap folder_seek(struct folder_strip *s, enum folder_seek event,
    int target, int duration, int shown, bool reduced);
enum folder_gap_event { FG_BEGIN, FG_REFRESH, FG_MOVE, FG_RESTORE, FG_CLEAR };
// Low nibble is the child within a 4x4 page, next two bits are the
// resident page. Above them are the origin bit and animation delay.
int folder_gap_updates(struct folder_strip *s, enum folder_gap_event event, int rank,
                       int members, bool reduced, unsigned laid_out, int32_t out[FG_WORDS]);

#endif
