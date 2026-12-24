// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "home.h"
#include <stdbool.h>
#include <stdint.h>

enum widget_handle { WIDGET_MOVE, WIDGET_LEFT, WIDGET_TOP, WIDGET_RIGHT, WIDGET_BOTTOM };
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
