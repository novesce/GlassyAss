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

// Each template is a sequence of view bindings in Android child order. Slots
// name containers, not individual views. The current hour/day reuses W_ROW.
enum weather_parent { W_PAGE, W_HERO, W_HOURS, W_DAYS, W_INFO, W_STRIP, W_CELLS, W_ROW, W_PARENTS };
enum weather_role {
    W_TITLE, W_NOTICE, W_CITY, W_RESULT, W_AREA, W_SAVED, W_CITY_TEMP, W_HOUR, W_ADD,
    W_LOADING, W_STATUS, W_SECTION, W_CREDIT, W_LOCATION, W_DEGREES, W_SKY_LABEL,
    W_DAILY, W_CHANCE, W_LOW, W_DETAIL, W_STAMP, W_PIN, W_INPUT,
    W_COLUMN=-1, W_CENTER=-2, W_LINE=-3, W_SCROLL=-4, W_CARD=-5,
    W_DIVIDER=-6, W_ICON=-7, W_RANGE=-8
};
enum { W_PARENT, W_ROLE, W_VALUE, W_WIDTH, W_HEIGHT, W_OPTION, W_FIELDS };
enum { W_START=1, W_WATCH=2, W_TWO_LINES=4, W_ELLIPSIZE=8, W_PADDING=16 };
enum { W_DEFAULT=-3, W_WRAP=-2, W_FILL=-1, W_WEIGHT=0 };
// Absolute offsets into one activity-wide array. Negative text references
// select page-local captions via ~value, positive ones use forecast indices.
enum { W_FORECAST=WEATHER_SCREEN, W_RESULT_ROW, W_SAVED_ROW, W_SKY_ROW, W_END,
       W_TEMPLATES, W_INSETS=6*4+6,
       W_CAPACITY=W_TEMPLATES+W_INSETS+W_FIELDS*(18+5*FORECAST_HOURS+7*FORECAST_DAYS+4+3+7) };
int weather_views(float density,int out[W_CAPACITY]);
