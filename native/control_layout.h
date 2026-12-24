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
