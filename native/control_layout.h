// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>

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

struct control_motion { float page, pull; };
struct control_snap { int page, ms; };
struct control_motion control_drag(float start, float dy, int width);
struct control_snap control_snap(float page, int start, float dy, int velocity, int width, float density);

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
};
void control_pager_init(struct control_pager *p, int width, int height, int slop, float density);
// value is the velocity at UP or the target for GO. FRAME takes its fraction in x.
int control_pager_step(struct control_pager *p, enum control_event event, float x, float y,
                       int value, bool reduced);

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
