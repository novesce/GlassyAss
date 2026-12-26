// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "control_edit.h"

enum { BACKGROUND_GRID = 7, BACKGROUND_SLOT = 6,
       BACKGROUND_WORDS = BACKGROUND_GRID + CONTROL_SLOTS * BACKGROUND_SLOT };
int background_preview(int32_t *out, int count, int height, float density);
void background_crop(float *out, int w, int ht, int sw, int sh);
int overlay_drag(int side, float x, float y, float down_x, float down_y, int slop);
