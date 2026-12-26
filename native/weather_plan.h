// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdint.h>

// Open-Meteo sends local ISO dates and date-times without a zone. Return
// ISO weekday (1..7) for a date or hour (0..23) for a date-time, -1 on error.
enum { WEATHER_TIME_MAX = 36 };
int weather_local(const uint16_t *text, int length, bool hourly);

// Shared track, centerline and shader span followed by one start/end pair
// per daily segment in Canvas pixels.
enum { BAND_START, BAND_END, BAND_Y, BAND_GRADIENT, BAND_SEGMENTS };
void weather_bands(const int *daily, int width, int height, int inset, float *out);

// One set of sizes per display density, shared by all hour and day views.
enum { WEATHER_SYMBOL_SIZE, HOUR_ICON_W, HOUR_ICON_H, HOUR_SPACER, HOUR_W, HOUR_H,
       DAY_NAME_W, DAY_ICON_W, DAY_ICON_H, DAY_LOW_W, DAY_HIGH_W, DAY_H,
       BAND_HEIGHT, BAND_STROKE, BAND_INSET, WEATHER_DIVIDER, WEATHER_SIZES };
bool weather_sizes(float density, int out[WEATHER_SIZES]);
