// SPDX-License-Identifier: GPL-3.0-only
#include "widgets.h"
#include <math.h>

static const double pi = 3.14159265358979323846;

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
