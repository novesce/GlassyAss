// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdint.h>

// Open-Meteo sends local ISO dates and date-times without a zone. Return
// ISO weekday (1..7) for a date or hour (0..23) for a date-time, -1 on error.
enum { WEATHER_TIME_MAX = 36 };
int weather_local(const uint16_t *text, int length, bool hourly);

// Ten daily rows of Mini.weatherReport. Output is the track's x endpoints
// followed by a start/end pair for each colored segment, in Canvas pixels.
void weather_bands(const int *daily, int width, int inset, float *out);
