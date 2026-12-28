// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "home.h"

// One plan is captured before the originating panel is detached. Android
// wants the zoom origin relative to its View and the intent bounds on screen.
enum launch_mode { LAUNCH_DEFAULT, LAUNCH_ZOOM, LAUNCH_INSTANT };
struct launch_plan {
    enum launch_mode mode;
    int left, top, right, bottom, x, y;
};
struct launch_plan launch_plan(const struct command *scene, int count, int slot,
                               int width, int height, int screen_x, int screen_y,
                               bool reduced, bool animate);
int badge_at(const struct home *s, const struct command *scene, int count, float x, float y);

// One row per millisecond, including both endpoints. Left, top, right,
// bottom, corner radius, centered icon size, workspace dim and surface
// alpha. LaunchZoom hands off at 2/3 time while the surface settles.
enum { ZOOM_MS = 180, ZOOM_FIELDS = 8, ZOOM_FLOATS = (ZOOM_MS + 1) * ZOOM_FIELDS };
// Invariant bounds and scales for one launch, shared by both sampling paths.
enum { Z_LEFT, Z_TOP, Z_RIGHT, Z_BOTTOM, Z_WIDTH, Z_HEIGHT, Z_SIZE, Z_FINAL, Z_RADIUS, Z_MINI, Z_PARAMS };
bool launch_curve(float curve[Z_PARAMS], int width, int height, float density, struct rect tile);
void launch_sample(const float curve[Z_PARAMS], int ms, float out[ZOOM_FIELDS]);
int launch_icon_alpha(int ms, bool mini);
bool launch_zoom(float *out, int width, int height, float density, struct rect tile);

// Layer colors for the existing route_zoom_tick rectangle batch. The
// backdrop is either a black wash or the opaque final window. Surface is
// the rounded window color including its alpha, zero at either endpoint.
struct launch_layers {
    int32_t backdrop;
    uint32_t surface;
    int icon_alpha;
};
struct launch_layers launch_layers(int ms, bool mini, int32_t fill, int dim, int alpha);

struct spotlight { float scale, dim; };
struct spotlight locate_pose(int elapsed, bool reduced);

// Input: icon bounds, available bounds, menu width/height, pixel density.
// Output: left, top, width, height, X and Y of the local reveal origin.
void shortcut_rect(int rect[10], float density);
