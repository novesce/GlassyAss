// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "home.h"
#include <stdbool.h>
#include <stdint.h>

enum widget_handle {
    WIDGET_MOVE, WIDGET_LEFT, WIDGET_TOP, WIDGET_RIGHT, WIDGET_BOTTOM,
    WIDGET_TOP_LEFT, WIDGET_TOP_RIGHT, WIDGET_BOTTOM_LEFT, WIDGET_BOTTOM_RIGHT
};
// Touch coordinates are relative to the center of the outlined rectangle.
int widget_grip(float x, float y, float width, float height, float reach);
struct widget_cells widget_drag(const struct grid *g, struct widget_cells start, int handle,
                                float dx, float dy);
// Bounded display copy and power-of-two sample for pre-28 BitmapFactory.
struct photo_size { int width, height, sample; };
struct photo_size widget_photo_size(int width, int height);

// Two contiguous drawLines batches (12 major, 48 minor), then 12 digit centers.
enum { DIAL_FLOATS = 60 * 4 + 12 * 2, MONTH_FLOATS = (7 + 31) * 2 + 1 };
void clock_dial(bool icon, float out[DIAL_FLOATS]);
// Seven weekday headings, then up to 31 day centers and the highlight radius.
bool month_layout(int offset, int days, float header, int width, int height, float out[MONTH_FLOATS]);
void edit_pose(int slot, bool widget, int64_t elapsed_ms, float out[3]);

// Offset table, then variable-length Canvas commands. At most four
// round rectangles and a rotate, paint and stop per menu symbol.
enum { WIDGET_GLYPH_WORDS = 8 * (1 + 4 * 7 + 5) };
int widget_glyph_plan(const float *a, float *out);

// The first eight words of the editor preview are the two cell requests.
// Word nine is Home.size's collision priority on input (0 left, -1 right).
struct widget_request {
    struct widget_cells cells[2];
    int priority;
};
struct widget_request widget_requests(unsigned mask, uint32_t left, uint32_t right,
                                      int left_id, int right_id);
unsigned widget_save(unsigned mask, const uint32_t initial[2], const struct widget_cells fitted[2],
                     uint32_t out[2]);

// Alternate preference keys and packed cell values, in slot order.
int widget_writes(unsigned changed, const uint32_t saved[2], int out[4]);

struct widget_editor {
    // First nine words go straight to the Surface profile. The rest stay
    // with the dialog, in the same array. Resolved cells fit in four bytes.
    struct widget_request preview;
    int pointer, selected, handle;
    float down_x, down_y;
    uint32_t before[2], start, target;
    int priority;
};
enum widget_input { WI_SWAP = -2, WI_RESIZE, WI_DOWN, WI_UP, WI_MOVE, WI_CANCEL, WI_POINTER_UP = 6 };
enum { WI_IDLE = -1, WI_LAYOUT = 2 };
enum widget_change { WIDGET_CAPTURE, WIDGET_SWAP, WIDGET_RESIZE, WIDGET_DRAG, WIDGET_CANCEL, WIDGET_TRACK };
bool widget_begin(struct widget_editor *, const struct widget_cells fitted[2], int slot,
                  uint32_t initial[2]);
bool widget_change(struct widget_editor *, const struct widget_cells fitted[2],
                   enum widget_change action, int preset, const struct grid *, float dx, float dy);

enum { WIDGET_PRESETS = 4 };
struct widget_toolbar {
    int side, width, hint, swap; // -1 left, 0 bottom, +1 right
    struct { int cols, rows, enabled; } sizes[WIDGET_PRESETS];
    int pad_x, pad_y, hint_height, button_height, margin;
    int button_width, button_weight, left, top, right, bottom;
};
struct widget_view {
    int x, y, pitch, row, icon;
    float density;
};
struct widget_toolbar widget_toolbar(struct widget_view, int cols, int rows, unsigned mask,
                                     int width, int height, int left, int right, int bottom);
void widget_controls(struct widget_toolbar *, int left, int top, int right, int bottom);
struct widget_frame { float left, top, right, bottom; };
struct widget_frame widget_bounds(struct widget_view, struct widget_cells);
int widget_select(struct widget_editor *, const struct widget_cells fitted[2],
                  struct widget_view, float x, float y);

// On down the argument is the pointer ID, on other touches its current
// index, on toolbar actions the preset. Returns WI_IDLE or slot | WI_LAYOUT.
int widget_input(struct widget_editor *, const struct widget_cells fitted[2],
                 const struct grid *, struct widget_view, int action, int argument,
                 int action_index, float x, float y);

// One batch of folded UTF-16 picker labels, with exclusive end offsets.
int widget_filter(const uint16_t *labels, int units, const int *ends, int count,
                  const uint16_t *query, int length, uint8_t *visible);
// Follow the exclusive ends with {hidden, changed} bit masks per 32 rows.
// An extended query cannot revive a row hidden by its prefix.
int widget_filter_changes(const uint16_t *labels, int units, int32_t *index, int count,
                          const uint16_t *query, int length, bool narrowing);
// Reserve a trailing status word and one (child << 4 | visibility) per row
// after the masks. Return the exclusive end of this query's changed rows.
int widget_filter_plan(const uint16_t *labels, int units, int32_t *index, int words, int count,
                       const uint16_t *query, int length, bool narrowing, int offset);
bool widget_orientation(int exif, float matrix[9]);

enum widget_replace {
    WIDGET_WRITE_MASK = 1, WIDGET_CLEAR_CELLS = 2, WIDGET_DELETE_PHOTO = 4, WIDGET_RELEASE_ID = 8
};
unsigned widget_replace(int slot, int old_id, int new_id, int other_id, unsigned mask, unsigned next);

// IDs followed by photo generations. High bits of the result carry the
// new visibility mask, low four bits are the preference and cleanup actions.
enum widget_visibility { WV_REMOVE = -1, WV_KEEP, WV_SHOW };
unsigned widget_commit(int32_t slots[4], int index, int current, unsigned mask,
                       enum widget_visibility visibility);

// Host inventory is consumed once on start. Leave only orphan IDs for deletion.
enum { WIDGET_BUILTIN = -1, WIDGET_PHOTO = -2, WIDGET_TODAY = -10, WIDGET_ZONE = -11,
       WIDGET_BATTERY = -12, WIDGET_WEATHER = -13, WIDGET_DIGITAL = -14,
       WIDGET_WORLD = -15, WIDGET_CALENDAR = -16, WIDGET_APPS = -17, WIDGET_STYLE = -18,
       WIDGET_ASSIST = -19, WIDGET_FORECAST = -20, WIDGET_DIAL = -21, WIDGET_WEEK = -22,
       WIDGET_AGENDA = -23, WIDGET_LAST = WIDGET_AGENDA };
enum { BOARD_STRIDE = 8, BOARD_WORDS = 64 * BOARD_STRIDE };
enum { BW_TEXT, BW_DISK, BW_HAND, BW_ICON, BW_ACTION, BW_PILL };
int widget_board(int kind, int w, int h, float density, int zoom, int count,
                 const int32_t clock[4], int32_t out[BOARD_WORDS]);
// Cached WidgetTile plan. Android supplies the width at the original value
// size and three ascent/descent pairs. Keep ARGB words out of the float array.
enum {
    TILE_LINES = 3, TILE_VALUE = 1,
    TILE_X = 0, TILE_CENTER, TILE_SIZE = TILE_CENTER + TILE_LINES,
    TILE_BODY = TILE_SIZE + TILE_LINES, TILE_RADIUS, TILE_ELLIPSIS, TILE_BASE_SIZE,
    TILE_MEASURED, TILE_METRICS, TILE_BASELINE = TILE_METRICS + 2 * TILE_LINES,
    TILE_FLOATS = TILE_BASELINE + TILE_LINES
};
enum { TILE_START, TILE_END, TILE_INK, TILE_COUNT, TILE_BOLD, TILE_WORDS };
void widget_tile(int w,int h,float density,int zoom,int corner,float out[TILE_FLOATS]);
void widget_tile_paint(int kind, int mode, bool dark, int32_t ink, const float layout[TILE_FLOATS],
                       int32_t paint[TILE_WORDS]);
// True asks Android to measure the resized value's font metrics once more.
bool widget_tile_fit(float layout[TILE_FLOATS]);
unsigned widget_inventory(int *owned, int count, int left, int right, int pending);
enum widget_restore { WIDGET_KEEP, WIDGET_LOAD_PHOTO, WIDGET_LOAD_PROVIDER, WIDGET_RETRY, WIDGET_MISSING,
                      WIDGET_LOAD_TILE, WIDGET_REFRESH_TILE };
// One byte per slot, normal and safe-mode actions in the two nibbles.
// A shared inventory keeps a temporarily missing provider in safe mode.
int widget_restore_plan(int left, int right, unsigned attached, unsigned failed, unsigned present);
enum widget_restore widget_restore(int slot, int id, bool attached, bool failed, unsigned present);
enum widget_menu {
    WIDGET_EDIT = 1, WIDGET_SHOW = 2, WIDGET_CHANGE_PHOTO = 4, WIDGET_CONFIGURE = 8,
    WIDGET_RESTORE = 16, WIDGET_EMPTY = 32
};
unsigned widget_menu(int slot, unsigned mask, int id, bool attached, bool configure, int features);
// Header (title style, slot number, enable bit), then at most seven rows.
enum widget_row { WR_EDIT, WR_SHOW, WR_CUSTOMIZE, WR_CHANGE, WR_CHOOSE, WR_PICK,
                  WR_SETTINGS, WR_RESTORE, WR_REMOVE };
enum { WIDGET_MENU_WORDS = 10 };
int widget_menu_plan(int index, unsigned actions, int out[WIDGET_MENU_WORDS]);
bool widget_pickable(int category, int features);
// Compact category/feature pairs to eligible source indices, in source order.
int widget_providers(int32_t *pairs, int count);

// Activity request codes are persisted across recreation. 273 belongs to Home.
enum { WIDGET_BIND = 271, WIDGET_SETUP = 272, WIDGET_RECONFIGURE = 274, WIDGET_PICK_PHOTO = 285 };
enum widget_result {
    WIDGET_UNHANDLED, WIDGET_CONSUME, WIDGET_ABANDON, WIDGET_VERIFY,
    WIDGET_FIRST_PHOTO, WIDGET_SECOND_PHOTO
};
enum widget_result widget_result(int code, bool ok, int pending, int slot, int allocated);
enum widget_binding { WIDGET_REJECT, WIDGET_PROMPT, WIDGET_ATTACH };
enum widget_binding widget_binding(int code, bool matches, int allocated, int returned,
                                   bool configure, int features, int sdk);

struct widget_style { int frame, inset, padding; float curve; };
struct widget_style widget_style(int mode, int curve, int inset, float density);
struct widget_size { int width, height; };
struct widget_size widget_content(int width, int height, int inset);
// The Surface frame owns the row offsets. The host remembers only the
// previous values, never a pointer into the reusable frame buffer.
enum widget_dirty {
    WH_SIZE = 1, WH_POSITION = 2, WH_PIVOT = 4, WH_ROTATION = 8, WH_TILT = 16,
    WH_SCALE = 32, WH_ALPHA = 64, WH_POSE = 128, WH_ALL = 255,
    // Keep geometry in the first two bytes. The next two hold View actions
    // with the same eight-bit stride, independent of geometry changes.
    WH_PUBLISH = 1 << 16, WH_EDIT_MODE = 1 << 17
};
enum widget_view_state { WH_PROVIDER = 1, WH_FRESH = 2, WH_RETRY = 4 };
struct widget_slot_sample { int at, pose, inset; float x, y; };
// The setter bit is also the first operand word within this record.
// Size words 2 and 3 are used for publication and edit has no float input.
struct widget_operands {
    float size[4], pose[3], x, y, pivot_x, pivot_y, rotation, tilt, scale, alpha;
};
struct widget_host {
    // Output prefix read by WidgetSlots on publish or edit transitions.
    struct widget_size content[2];
    int accessibility, focus;
    // Inputs for this frame. The owner retains fresh/retry until shown.
    uint8_t state[2];
    bool preview, editing;
    struct {
        struct widget_operands values;
        int inset;
        struct widget_size published;
        bool editing;
    } last[2];
    // Per slot: up to ten setter/offset pairs, one extra height address
    // for publication, then a hidden (-1) or visible (-2) terminator.
    uint8_t replay[2 * 22];
};
unsigned widget_frames(struct widget_host *host, const float *plan, int length,
                       const struct widget_slot_sample slots[2], unsigned shown, unsigned previous);
// Bits in Android setter order, 16 per slot. The operands are already
// cached in host.last, so no second copy of the frame crosses JNI.
unsigned widget_updates(unsigned changes, unsigned shown);
int widget_replay(struct widget_host *, unsigned changes, unsigned shown, unsigned previous);
bool widget_editable(int slot, int rows, unsigned mask);
enum { WIDGET_OUTLINE = 10 };
void widget_outline(struct widget_view v, struct widget_cells cells, float out[WIDGET_OUTLINE]);

// Completion of a private decode, before Android transfers bitmap ownership.
enum widget_photo_action {
    PHOTO_DISCARD, PHOTO_DISPLAY, PHOTO_PLACEHOLDER, PHOTO_COMMIT, PHOTO_LOAD_ERROR
};
enum widget_photo_action widget_photo_finish(bool restore, bool live, bool current, bool decoded);

// The two slots share one setup batch. Each input prefix is replaced by
// presentation flags, frame metrics and three choice records. The choice
// records carry the selected index followed by the exact preference values.
enum { WS_ID, WS_ACTIVE, WS_SHAPE, WS_INSET, WS_ZOOM, WS_LOCKED, WS_FIT, WS_INPUTS };
enum { WS_FLAGS, WS_CURVE, WS_DP, WS_PX, WS_TEXT, WS_CORNERS = WS_TEXT + 5,
       WS_PADDING = WS_CORNERS + 6, WS_WORDS = WS_PADDING + 7 };
enum widget_option {
    WO_FRAME = 1, WO_CLIP = 2, WO_LOCKED = 4, WO_FIT = 8,
    WO_ZONE = 16, WO_WEATHER = 32, WO_TEXT = 64, WO_PHOTO = 128, WO_ATTACHED = 256
};
void widget_setup(const int32_t *look, float density, unsigned dirty, int32_t plans[2 * WS_WORDS]);
struct widget_size widget_bind_content(int width, int height, int mode, int inset, int override);

// Draw an outline and eight paired circles with one editor input call.
// Empty cells produce a negative stroke and need no Canvas operations.
enum { WIDGET_GRIPS = 8 + 8 * 2 };
void widget_grips(struct widget_view, struct widget_cells, float out[WIDGET_GRIPS]);
