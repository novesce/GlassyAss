// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "mini.h"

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

// The full layout appends whole-dp pixels (0..124) and a binding table to
// the row sizes. Hours index time, icon, rain and temperature. Days index
// weekday, icon, low, high and both endpoints in the shared band geometry.
enum { WEATHER_PX=WEATHER_SIZES, WEATHER_HOUR_FIELDS=4, WEATHER_DAY_FIELDS=6,
       WEATHER_HOURS_AT=WEATHER_PX+125,
       WEATHER_DAYS_AT=WEATHER_HOURS_AT+FORECAST_HOURS*WEATHER_HOUR_FIELDS,
       WEATHER_LAYOUT=WEATHER_DAYS_AT+FORECAST_DAYS*WEATHER_DAY_FIELDS };
bool weather_layout(float density, int out[WEATHER_LAYOUT]);

// Text slots are pairs (sp with a weight flag, ARGB), followed by the
// fixed paints. Keep units in sp so Android applies its font scaling curve.
enum { WEATHER_CITY_FIELDS=3,
       WEATHER_STYLES=WEATHER_LAYOUT+(WEATHER_CITIES+1)*WEATHER_CITY_FIELDS,
       WEATHER_TEXT_COUNT=23, WEATHER_BOLD=256,
       WEATHER_PAINTS=WEATHER_STYLES+2*WEATHER_TEXT_COUNT,
       WEATHER_SCREEN=WEATHER_PAINTS+11 };
bool weather_screen(float density,int out[WEATHER_SCREEN]);

// A single clock opens the forecast, reveals all ten temperature bands
// and drives the scroll-linked collapse. No per-card timers.
enum { WM_HEADING, WM_SCALE, WM_COMPACT, WM_SKY, WM_HOURS, WM_DAYS, WM_DETAILS,
       WM_BANDS, WM_PIN_Y, WM_HERO_Y, WM_HOURS_Y, WM_DAYS_Y, WM_DETAILS_Y, WM_FIELDS };
void weather_motion(float arrival, int scroll, int height, float density, bool pin,
                    float out[static WM_FIELDS]);
