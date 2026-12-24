// SPDX-License-Identifier: GPL-3.0-only
#include "widgets.h"
#include "launcher_math.h"
#include <math.h>

static const double pi = 3.14159265358979323846;

struct photo_size widget_photo_size(int width, int height) {
    // One decoded ARGB tile occupies at most 6.25 MiB, even if both slots
    // hold photos. Keep the aspect ratio so resizing can recrop the source.
    if (width <= 0 || height <= 0) return (struct photo_size){0};
    const int edge = 1280;
    int longest = ga_max(width, height), sample = 1;
    while ((int64_t)sample * edge < longest) sample *= 2;
    if (longest > edge) {
        width = ga_max(1, ((int64_t)width * edge + longest / 2) / longest);
        height = ga_max(1, ((int64_t)height * edge + longest / 2) / longest);
    }
    return (struct photo_size){width, height, sample};
}

int widget_grip(float x, float y, float width, float height, float reach) {
    // The center competes with the four dots. Even a tiny 1x1 tile keeps
    // a move target, and overlapping touch regions choose the nearest dot.
    float ax = fabsf(x), ay = fabsf(y);
    float left = ax - width * .5f, top = ay - height * .5f;
    float horizontal = left * left + y * y, vertical = top * top + x * x;
    float limit = fminf(x * x + y * y, reach * reach);
    if (fminf(horizontal, vertical) >= limit)
        return WIDGET_MOVE;
    if (horizontal < vertical)
        return x < 0 ? WIDGET_LEFT : WIDGET_RIGHT;
    return y < 0 ? WIDGET_TOP : WIDGET_BOTTOM;
}

static int steps(float distance, float pitch, int count) {
    if (pitch <= 0 || !isfinite(distance)) return 0;
    return (int)roundf(fmaxf(-count, fminf(count, distance / pitch)));
}

struct widget_cells widget_drag(const struct grid *g, struct widget_cells r, int handle,
                                float dx, float dy) {
    if (r.col < 0 || r.row < 0 || r.w < 1 || r.h < 1 ||
        r.col > g->cols - r.w || r.row > g->rows - r.h)
        return r;
    int x = steps(dx, g->cell_w, g->cols), y = steps(dy, g->cell_h, g->rows);
    // Reserve one app cell and one for an enabled neighbor, as grid_widgets
    // does. Limit only the dragged edge so the opposite edge stays anchored.
    int budget = g->capacity - 1 - (g->widgets == BOTH_WIDGETS);
    int right = r.col + r.w, bottom = r.row + r.h;
    switch (handle) {
    case WIDGET_LEFT:
        r.w = ga_max(1, ga_min(r.w - x, ga_min(right, budget / r.h)));
        r.col = right - r.w;
        break;
    case WIDGET_TOP:
        r.h = ga_max(1, ga_min(r.h - y, ga_min(bottom, budget / r.w)));
        r.row = bottom - r.h;
        break;
    case WIDGET_RIGHT:
        r.w = ga_max(1, ga_min(r.w + x, ga_min(g->cols - r.col, budget / r.h)));
        break;
    case WIDGET_BOTTOM:
        r.h = ga_max(1, ga_min(r.h + y, ga_min(g->rows - r.row, budget / r.w)));
        break;
    case WIDGET_MOVE:
        r.col = ga_max(0, ga_min(r.col + x, g->cols - r.w));
        r.row = ga_max(0, ga_min(r.row + y, g->rows - r.h));
        break;
    }
    return r;
}

void clock_dial(bool icon, float out[DIAL_FLOATS]) {
    int major = 0, minor = 12 * 4;
    for (int i = 0; i < 60; ++i) {
        double angle = i * pi / 30;
        double x = sin(angle), y = -cos(angle);
        bool hour = i % 5 == 0;
        double r = .95, length = .07;
        if (icon) {
            // Intersect each ray with the rounded-square icon and its arcs.
            const double offset = .24, edge = .443;
            double a = fabs(x), b = fabs(y);
            r = edge / fmax(a, b);
            if (r * fmin(a, b) > offset) {
                double dot = offset * (a + b);
                r = dot + sqrt(dot * dot - 2 * offset * offset + (edge - offset) * (edge - offset));
            }
            length = hour ? .06 : .038;
        }
        int k = hour ? major : minor;
        out[k] = x * r;
        out[k + 1] = y * r;
        out[k + 2] = x * (r - length);
        out[k + 3] = y * (r - length);
        if (hour) {
            int n = 240 + 2 * (i ? i / 5 - 1 : 11);
            out[n] = x * (icon ? .28 : .73);
            out[n + 1] = y * (icon ? .28 : .73);
            major += 4;
        } else {
            minor += 4;
        }
    }
}

bool month_layout(int offset, int days, float header, int width, int height, float out[MONTH_FLOATS]) {
    if (!out || offset < 0 || offset > 6 || days < 28 || days > 31 ||
        !(header >= 0 && header < 422) || width < 0 || width > 402 || height < 0 || height >= 422 - header)
        return false;
    float first = header + 35 + height;
    float column = (402 - width) / 6.f;
    float row = (457 - first) / ((offset + days + 6) / 7);
    for (int i = 0; i < 7 + days; i++) {
        int cell = i < 7 ? i : i + offset;
        out[2*i] = 55 + width * .5f + (cell % 7) * column;
        out[2*i + 1] = first - height * .5f + (cell / 7) * row;
    }
    out[MONTH_FLOATS - 1] = fminf(30, row * .49f);
    return true;
}

static int phase(int64_t t, int delay, int period) {
    return t > delay ? (int)((t - delay) % period) : 0;
}

// Low 32 bits reproduce Java's wrapping slot hash, including widget slots.
void edit_pose(int slot, bool widget, int64_t t, float out[3]) {
    if (t < 0) {
        out[0] = out[1] = out[2] = 0;
        return;
    }
    uint32_t key = ((uint32_t)slot + 11u) * 0x9e3779b9u;
    key ^= key >> 16;
    int base = 120 + (key & 255) % 10, turn = 3 * base / 2, period = 2 * base;
    int delay = ((key >> 8) & 255) % 50;
    int dx = widget ? ((key >> 16) & 255) % 50 : 0;
    int dy = (key >> 24) % 50;
    double rate = 2 * pi / period;
    float distance = widget ? 1.f : 1.2f;
    out[0] = distance * (float)sin(rate * phase(t, dx, period));
    out[1] = distance * (float)cos(rate * phase(t, dy, period));
    out[2] = (widget ? -.4f : -1.5f) * (float)cos(pi * phase(t, delay, 2 * turn) / turn);
}
