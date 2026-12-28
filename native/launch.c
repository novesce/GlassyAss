// SPDX-License-Identifier: GPL-3.0-only
#include "gnu23.h"
#include "launch.h"
#include "ios_spring.h"
#include <limits.h>
#include <math.h>

static bool source(const struct command *c, int slot) {
    if (c->slot != slot || !(c->alpha > 0))
        return false;
    if (slot >= 0)
        return c->kind == ICON && !c->flags; // Ignore the drag copy.
    return (slot == OPEN_CLOCK && c->kind == CLOCK) || (slot == OPEN_MONTH && c->kind == MONTH);
}

static int pixel(float value, int limit) {
    return value <= 0 ? 0 : value >= limit ? limit : (int)floorf(value + .5f);
}

struct launch_plan launch_plan(const struct command *scene, int count, int slot,
                               int width, int height, int screen_x, int screen_y,
                               bool reduced, bool animate) {
    struct launch_plan p = {.mode = reduced || !animate ? LAUNCH_INSTANT : LAUNCH_DEFAULT};
    if (width <= 0 || height <= 0 || count < 0 || count >= MAX_COMMANDS ||
        screen_x > INT_MAX - width || screen_y > INT_MAX - height)
        return p;
    int l = 0, t = 0, r = width, b = height;
    if (scene) {
        // The recorded icon already includes the cell inset and top padding.
        // Looking it up here also follows the dock and retained pages.
        int i = 0;
        while (i < count && !source(scene + i, slot))
            ++i;
        if (i == count)
            return p;
        const struct command *c = scene + i;
        if (!isfinite(c->x) || !isfinite(c->y) || !isfinite(c->w) || !isfinite(c->h))
            return p;
        l = pixel(c->x, width);
        t = pixel(c->y, height);
        r = pixel(c->x + c->w, width);
        b = pixel(c->y + c->h, height);
        if (r <= l || b <= t)
            return p;
    } else if (count || slot != NONE)
        return p;
    // A regular Android source is the icon View itself, excluding any label.
    return (struct launch_plan){p.mode == LAUNCH_INSTANT ? LAUNCH_INSTANT : LAUNCH_ZOOM,
                                screen_x + l, screen_y + t, screen_x + r, screen_y + b, l, t};
}

// Expand from the touched tile, without reading pixels from the target app.
// Sample by elapsed time so a late display frame skips work instead of
// extending the animation. The icon grows independently of the window.
bool launch_curve(float out[Z_PARAMS], int width, int height, float density, struct rect tile) {
    if (!out || width <= 0 || height <= 0 || !(density > 0 && density <= 32) ||
        !(tile.w > 0 && tile.h > 0 && tile.w <= width && tile.h <= height) ||
        !(tile.x < width && tile.y < height && tile.x > -tile.w && tile.y > -tile.h))
        return false;
    float size = fminf(tile.w, tile.h);
    float side = fminf(width, height);
    // Let the artwork visibly grow with the opening window. Oversized
    // widgets retain their original width. Small icons get the same ratio
    // on every density, bounded by the short edge of a split-screen root.
    float final_size = gnu_max(size, gnu_min(2.45f * size, .68f * side));
    float radius = fminf(32 * density, side * .5f);
    float right = tile.x + tile.w, bottom = tile.y + tile.h;
    out[Z_LEFT] = tile.x;
    out[Z_TOP] = tile.y;
    out[Z_RIGHT] = right;
    out[Z_BOTTOM] = bottom;
    out[Z_WIDTH] = width;
    out[Z_HEIGHT] = height;
    out[Z_SIZE] = size;
    out[Z_FINAL] = final_size;
    out[Z_RADIUS] = radius;
    out[Z_MINI] = 0;
    return true;
}

void launch_sample(const float curve[Z_PARAMS], int i, float out[ZOOM_FIELDS]) {
    float right = curve[Z_RIGHT], bottom = curve[Z_BOTTOM], size = curve[Z_SIZE];
    float width = curve[Z_WIDTH], height = curve[Z_HEIGHT];
    float final_size = curve[Z_FINAL], radius = curve[Z_RADIUS];
    float t = i * (1.f / ZOOM_MS), u = 1 - t;
    // Ease the clock at the ends of Android's 180 ms window. The
    // critically damped surface reaches the target before task handoff.
    float fill = ios_spring_progress(t * (.5 + t * (2 - 1.5*t)));
    float left = 1 - fill;
    float fade = fminf(1, t * 3);
    out[0] = curve[Z_LEFT] * left;
    out[1] = curve[Z_TOP] * left;
    out[2] = right + (width - right) * fill;
    out[3] = bottom + (height - bottom) * fill;
    out[4] = size * .23f * left + radius * fill * u * u * (1 + 2 * t);
    out[5] = size + (final_size - size) * fill;
    out[6] = 88 * fill;
    out[7] = 255 * fade * fade * (3 - 2 * fade);
}

// Crossfade the expanding tile into the launch surface before Android
// takes over at 120 ms. Smoothstep has zero slope at both endpoints.
int launch_icon_alpha(int ms, bool mini) {
    constexpr int start = ZOOM_MS / 5;
    constexpr int end = ZOOM_MS * 2 / 3;
    // Mini Apps disable the Android splash. Hold a quiet final frame in
    // Home until the real task covers it, without running another timer.
    int hold = mini ? 176 : 0;
    if (ms <= start) return 255;
    if (ms >= end) return hold;
    float t = (end-ms) * (1.f/(end-start));
    return hold + (int)((255-hold)*t*t*(3-2*t)+.5f);
}

struct launch_layers launch_layers(int ms, bool mini, int32_t fill, int dim, int alpha) {
    struct launch_layers layers = {.icon_alpha = launch_icon_alpha(ms, mini)};
    if (ms == ZOOM_MS) {
        layers.backdrop = fill;
    } else if (ms > 0) {
        layers.backdrop = (int32_t)((uint32_t)dim << 24);
        // Replace the alpha exactly as Paint.setAlpha does. Preserve RGB even
        // for the first transparent samples since the bitmap shares this Paint.
        layers.surface = ((uint32_t)fill & 0x00ffffffu) | (uint32_t)alpha << 24;
    }
    return layers;
}

bool launch_zoom(float *out, int width, int height, float density, struct rect tile) {
    float curve[Z_PARAMS];
    if (!out || !launch_curve(curve, width, height, density, tile)) return false;
    for (int i = 0; i <= ZOOM_MS; ++i)
        launch_sample(curve, i, out + i * ZOOM_FIELDS);
    return true;
}

int badge_at(const struct home *s, const struct command *scene, int count, float x, float y) {
    if (!s || !scene || count >= MAX_COMMANDS || !isfinite(x) || !isfinite(y))
        return NONE;
    for (int i = 0; i < count; i++) {
        const struct command *c = scene + i;
        if (!(c->slot >= OPEN_MONTH && c->slot < s->count) || !source(c, (int)c->slot))
            continue;
        float dx = x - c->x, dy = y - c->y;
        float radius = (c->kind == ICON ? c->w : s->g.icon) * .235f;
        if (dx * dx + dy * dy <= radius * radius) {
            int slot = (int)c->slot;
            if (slot < 0 || (s->folders && !s->folders[slot]))
                return slot;
        }
    }
    return NONE;
}

static float cosine_ease(float progress) {
    return .5f - .5f * cosf(progress * 3.14159265358979323846f);
}

struct spotlight locate_pose(int ms, bool reduced) {
    // Root overlay, two complete reversing pulses, then release the overlay.
    if (ms < 0 || ms >= 800)
        return (struct spotlight){1, 0};
    float dim = ms < 100 ? cosine_ease(ms * .01f) :
                ms >= 700 ? cosine_ease((800 - ms) * .01f) : 1;
    float scale = 1;
    if (!reduced && ms > 100 && ms < 700) {
        int phase = (ms - 100) % 300;
        scale += .5f * cosine_ease((phase <= 150 ? phase : 300 - phase) / 150.f);
    }
    return (struct spotlight){scale, .5f * dim};
}

void shortcut_rect(int a[10], float density) {
    int l = a[4], t = a[5], r = a[6], b = a[7];
    int w = gnu_clamp(a[8], 1, r - l), h = gnu_clamp(a[9], 1, b - t);
    int gap = (int)lroundf(2 * density), pad = (int)lroundf(10 * density);
    bool start = a[2] - w <= l;
    int x = start ? a[0] : a[2] - w;
    int above = a[1] - t - gap, below = b - a[3] - gap;
    bool up = above >= h || above > below;
    int y = up ? a[1] - gap - h : a[3] + gap;
    if (r - l > b - t && (a[0]-l >= w + pad || r-a[2] >= w + pad)) {
        start = a[0]-l < w + pad;
        x = start ? a[2] + pad : a[0] - pad - w;
        up = a[1] + h > b;
        y = up ? a[3] - h : a[1];
    }
    a[0] = gnu_clamp(x, l, r - w);
    a[1] = gnu_clamp(y, t, b - h);
    a[2] = w;
    a[3] = h;
    a[4] = gnu_clamp(start ? (int)lroundf(28 * density) : w - (int)lroundf(24 * density), 0, w);
    a[5] = up ? h : 0;
}
