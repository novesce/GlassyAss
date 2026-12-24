// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "home.h"

enum { PREVIEW_WORDS = 5, PREVIEW_TILES = 6 * 10 + 2, PREVIEW_FRAME = 14 };
int preview_tiles(float *out, int width, int height, int columns, int widgets);
void preview_frame(float *out, int width, int height, int effect, float progress);
