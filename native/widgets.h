// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>
#include <stdint.h>

// Two contiguous drawLines batches (12 major, 48 minor), then 12 digit centers.
enum { DIAL_FLOATS = 60 * 4 + 12 * 2, MONTH_FLOATS = (7 + 31) * 2 + 1 };
void clock_dial(bool icon, float out[DIAL_FLOATS]);
// Seven weekday headings, then up to 31 day centers and the highlight radius.
bool month_layout(int offset, int days, float header, int width, int height, float out[MONTH_FLOATS]);
void edit_pose(int slot, bool widget, int64_t elapsed_ms, float out[3]);
