// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { MINI_KEYS = 20, MINI_BOXES = 22, FORECAST_HOURS = 24, FORECAST_DAYS = 10,
       FORECAST_ROWS = 1 + FORECAST_HOURS + FORECAST_DAYS, WEATHER_FIELDS = 5 };
enum weather_symbol { SUN, MOON, PARTLY, PARTLY_NIGHT, CLOUDS, FOG, RAIN, SNOW, STORM, UNKNOWN };
bool keypad_layout(int width, int height, float density, int boxes[MINI_BOXES][4]);
int gallery_columns(int width, float density, int zoom);
// Caller frees the packed array of first indices followed by group sizes.
int *gallery_groups(const int *album, int n, int *count);
int gallery_subset(const int *album, int n, int target, int *index);
int weather_symbol(int code, bool day);
const char *weather_name(int code, bool day);
// Input (Celsius, high Celsius, WMO, daylight, precipitation probability).
// Output (display temperature, high, symbol, range start or chance, range end).
bool weather_plan(const float *input, int *output, bool fahrenheit);
void weather_sky(uint32_t *pixels, int width, int height, int stride, int symbol);
void weather_icon(uint32_t *pixels, int size, int stride, int symbol);
bool setting_icon(uint32_t *pixels, int size, int stride, const char *name);
