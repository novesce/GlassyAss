// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>
#include <stdint.h>

enum control_slot {
    CC_STATUS, CC_EDIT, CC_NETWORK, CC_MUSIC, CC_ROTATION, CC_SILENT, CC_TIMEOUT,
    CC_LIGHT, CC_AUDIO, CC_SHORTCUT
};
struct control_rect { int x, y, w, h; };
struct control_grid {
    int width, height, base, gap, small, big, extent, x, y;
    bool landscape;
};
struct control_grid control_grid(int width, int height, bool tablet, int count);
struct control_rect control_rect(const struct control_grid *, int slot);
int control_level(int initial, float dy, int height);
int control_timeout(int seconds);

// Packed after the top-level slot rectangles. Compact radios use visual order,
// the expanded connection list uses the original radio indices.
enum { CC_RADIOS = 6 };
struct control_radio {
    int id, x, y, side, pad, interactive;
    uint32_t color;
};
struct control_parts {
    struct control_rect time_value, time_label, track, keys, settings;
    int wide, gap, button_pad, app_pad, meter_w, meter_h;
    int list_width, row_gap, radio_side, row_pad, line_pad;
    int cover, card_pad, card_width, key_small, key_large;
    uint32_t detail_color[CC_RADIOS];
    struct control_radio radio[CC_RADIOS];
};
struct control_parts control_parts(const struct control_grid *g);

// Keep half-pixel centers for vector artwork, including odd-sized icons.
struct control_pose { float x, y, scale; };
static inline struct control_pose control_pose(int left, int top, int right, int bottom) {
    int w = right-left, h = bottom-top;
    return (struct control_pose){(left+right)*.5f, (top+bottom)*.5f, (w<h ? w:h)/24.f};
}

// Optional tail of the layout buffer. Meter levels are integral and the
// two exact FrameLayout sizes are known before either SeekBar is drawn.
struct control_gauge {
    int left, top, right, bottom;
    struct control_pose pose;
    int width, height, fill[101];
};
struct control_details {
    int status_pad, bars_w, bars_h, third, wifi, lock, wifi_w, icon_h, lock_w, pct_pad, cell;
    int artist_h, keys_h, volume_h, art_size;
    float label, timeout, status, connection, artist, track, clock, settings;
    struct { float left, top, right, bottom, radius; } bar[4];
    struct control_gauge normal, expanded;
};
struct control_details control_details(const struct control_grid *g, const struct control_parts *p);

enum { CC_BUTTONS=5 };
enum control_dirty {
    CC_LOCKED = 1 << 6, CC_MUTED = 1 << 7, CC_BATTERY = 1 << 8, CC_DELAY = 1 << 9,
    CC_PLAYING = 1 << 10, CC_PROGRESS = 1 << 11, CC_ELAPSED = 1 << 12,
    CC_REMAINING = 1 << 13, CC_HIDE_CLOCK = 1 << 14,
    CC_FLASH = 1 << 15, CC_APPEARANCE = 1 << 16, CC_SAVER = 1 << 17
};
struct control_sample {
    int active, battery, timeout, volume, playing, progress;
    int64_t elapsed, remaining;
};
// Negative active denotes a focus-only media update, before or after layout.
int control_refresh(struct control_sample *s, int active, int battery, int timeout_ms,
                    int volume, int maximum, bool playing, int64_t ms, int64_t total);

// Appended to the playback snapshot in the panel's direct buffer. A full
// refresh seeds newly bound views. The music page acknowledges pending fields
// only once it becomes visible. Visibility and level -1 mean leave unchanged.
struct control_panel {
    struct control_sample sample;
    int reception, initial, pending;
    int progress, clock, elapsed, remaining, play;
    int name, wifi, lock, mute;
    uint32_t bars[4], battery_ink;
    int battery_level, timeout, minutes;
    int radio_count;
    struct { int id, state; } radios[CC_RADIOS];
    uint32_t button_ink[CC_BUTTONS]; // zero keeps the current binding
};
void control_present(struct control_panel *panel, int changed);

// Event numbers match MotionEvent.getActionMasked(). HOLD comes from the
// delayed callback. Android's pressed state can also change outside a drag.
enum meter_event {
    METER_DOWN, METER_UP, METER_MOVE, METER_CANCEL, METER_POINTER = 5, METER_HOLD = -1
};
enum meter_effect {
    METER_PRESS = 1, METER_RELEASE = 2, METER_WAIT = 4, METER_CLEAR = 8,
    METER_SET = 16, METER_APPLY = 32, METER_CLICK = 64, METER_LONG = 128
};
struct control_meter { int level, start, moving; float y; };
int control_meter_step(struct control_meter *, int event, float y, int progress,
                       int height, int slop, bool pressed, bool sound, bool expanded);

// Replay low nibble first. A typical drag changes just the progress,
// or progress followed by a brightness write.
enum control_meter_op {
    CM_PRESS=1, CM_WAIT, CM_CLEAR, CM_SET, CM_APPLY, CM_CLICK, CM_LONG, CM_RELEASE
};
uint32_t control_meter_actions(int effects);

struct control_motion { float page, pull; };
struct control_snap { int page, ms; };
struct control_motion control_drag(float start, float dy, int width);
struct control_snap control_snap(float page, int start, float dy, int velocity, int width, float density);

// Process-wide presentation values independent of screen geometry. The
// editor and live panel use the same three page indicators.
struct control_presets {
    int brightness[101], ink[2];
    struct { float alpha, scale; int selected, accessibility; } rail[3][3];
    int rail_start[3];
    int preview_words[3], preview_icons[3], preview_access[3], preview_label[3];
    int header_size[2], header_color[2];
};
void control_presets(struct control_presets *out);
enum { CC_PRESET_WORDS = sizeof(struct control_presets)/sizeof(int) };
void control_preset_words(int32_t out[CC_PRESET_WORDS]);

// One persistent pager per dialog. Android supplies velocity and the
// animator fraction (linear for paging, path for elastic return). The first seven 32-bit words are also read by the view.
enum control_event {
    CC_DOWN, CC_PROBE, CC_ABANDON, CC_MOVE, CC_UP, CC_CANCEL, CC_GO, CC_FRAME
};
enum control_effect {
    CC_CAPTURE = 1, CC_DISPLAY = 2, CC_SELECT = 4, CC_ANIMATE = 8, CC_SPRING = 16, CC_DISMISS = 32
};
struct control_pager {
    float shift[3];
    int visible, selected, ms, tracking;
    int width, height, slop;
    float density, x, y, down, start, page, pull, over;
    int from;
    bool dismiss;
    int moved, toggled;
};
void control_pager_init(struct control_pager *p, int width, int height, int slop, float density);
// value is the velocity at UP or the target for GO. FRAME takes its fraction in x.
int control_pager_step(struct control_pager *p, enum control_event event, float x, float y,
                       int value, bool reduced);

// Six bits per action, low two bits select a page. MOVE precedes
// visibility for that page. SHOW + Android INVISIBLE gives HIDE.
enum control_page_op {
    CP_CAPTURE=4, CP_SHOW=8, CP_HIDE=12, CP_TIMELINE=16, CP_CANCEL=20,
    CP_SELECT=24, CP_ANIMATE=28, CP_SPRING=32, CP_MOVE_PAGE=36, CP_DISMISS=40
};
uint64_t control_page_actions(const struct control_pager *p, int effects, bool initial);

struct zero_screen {
    int width, fallback_width, height, pitch, row, icon, inset;
    int smallest_dp, width_dp, columns;
    bool landscape;
    float density;
};
// Precompute both supported widget spans so editing requires no JNI calls.
struct zero_span {
    int width, inner, tile_width, tile_height, count;
    struct { int start, top; } offsets[8];
};
struct zero_layout {
    int icon, pad, button_w, button_h, top, columns, tail, alpha, edit_top;
    int height, inner_height, remove, margin;
    float text, clock, radius;
    struct zero_span two, four;
};
struct zero_layout zero_layout(struct zero_screen s);

// Shared vector artwork. Offsets and all path verbs are small exact integers
// in the same float stream as Canvas coordinates. See ControlGlyphs.Vectors.
enum control_vector_op {
    CV_END, CV_FILL, CV_STROKE, CV_LINE, CV_CIRCLE, CV_BOX, CV_OVAL, CV_ARC, CV_WEDGE,
    CV_PATH, CV_ROTATE, CV_BUTT, CV_ROUND, CV_TRANSLATE, CV_RAY, CV_CHARGE,
    CV_MIRROR, CV_ACCENT
};
enum control_path_op { CP_END, CP_MOVE, CP_LINE, CP_CUBIC, CP_QUAD, CP_CLOSE, CP_HOLE, CP_BOX };
enum {
    CV_MARKS=31, CV_VOLUME=41, CV_SYMBOLS=47, CV_LEVELS=101,
    CV_PATHS=CV_SYMBOLS+3*CV_LEVELS, CV_CAPACITY=1800
};
int control_vectors(float out[CV_CAPACITY]);

// Project the session position before deriving the dirty timeline fields.
// A zero update timestamp freezes stopped, paused and buffering tracks.
int64_t control_position(int64_t position, int64_t updated, int64_t now,
                         float speed, int64_t duration);

// Shared Canvas bytecode. Nonnegative signed bytes index exact binary32
// operands, so Java can replay them without masking, scaling or rounding.
// Each program sets its own initial paint. Packed rotations and mirrors
// include both pivot coordinates. CV_RAY repeats (line, rotate) with operands count,
// pivot, start, angle, end (-1 selects the current brightness extent).
// CV_CHARGE supplies left, top, bottom and radii around the live right edge.
enum {
    CV_VALUES = 128, CV_LIGHT = CV_VALUES + CV_SYMBOLS,
    CV_BATTERY = CV_LIGHT + CV_LEVELS, CV_SOUND = CV_BATTERY + CV_LEVELS,
    CV_PREVIEW = CV_SOUND + CV_LEVELS + 2, CV_PREVIEW_LEVEL = 70,
    CV_TABLE = CV_PREVIEW + 14
};
struct control_art {
    float table[CV_TABLE];
    int8_t code[CV_CAPACITY];
};
int control_art(struct control_art *art);

// Fixed part offsets, then the extent and the live slot rectangles.
enum { CC_EXTENT=347, CC_LAYOUT_WORDS=CC_EXTENT+1+4*(CC_SHORTCUT+12) };
int control_panel_layout(int32_t out[CC_LAYOUT_WORDS], int w, int h, bool tablet, int count, int target);

// The glyph directory is shared by every panel, preview and picker. Each
// occupied bucket points at a length, binding word, exact name and
// optional editor action. Aliases and fixed controls are never shortcuts.
enum { CC_BUCKETS=128, CC_DIRECTORY=768 };
int control_directory(uint16_t out[CC_DIRECTORY]);

// Shared panel and editor definitions. An action has a stable id and spoken
// label. Probes are in platform read order, then in live button slot order.
enum { CC_FIXED = 2, CC_DEFAULTS = 9, CC_KEYS = 4,
       CC_ACTIONS = CC_RADIOS + CC_FIXED + CC_DEFAULTS + CC_KEYS,
       CC_PROBES = CC_RADIOS + CC_BUTTONS, CC_ACTION_CHARS = 768 };
int control_actions(uint16_t out[CC_ACTION_CHARS], int32_t probes[CC_PROBES]);

// Music labels are Java strings. The plan selects their sources and emits
// only changed bindings. The two playback buttons share one key index.
enum control_media_source {
    CC_NO_TEXT, CC_IDLE, CC_PLAYING_TEXT, CC_TITLE, CC_ARTIST, CC_LAUNCHER, CC_BLANK
};
enum { CC_ARTIST_SHIFT=4, CC_KEY_SHIFT=8, CC_SHOW_TIME=1<<16 };
int control_media_plan(const struct control_panel *p, bool initial, int changes,
                       bool title, bool artist, bool title_changed, bool artist_changed,
                       bool visible);
