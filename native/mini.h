// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { MINI_KEYS = 20, MINI_BOXES = 22, FORECAST_HOURS = 24, FORECAST_DAYS = 10,
       FORECAST_ROWS = 1 + FORECAST_HOURS + FORECAST_DAYS, WEATHER_FIELDS = 5 };
enum weather_symbol { SUN, MOON, PARTLY, PARTLY_NIGHT, CLOUDS, FOG, RAIN, SNOW, STORM, UNKNOWN };
// Shared button, glass outline and Games library. Whole dp values 0..72
// are rounded independently, including the radii used by other mini apps.
enum { MINI_OUTLINE=73, MINI_EDGE, MINI_BUTTON_SIZE, MINI_BUTTON_PAD, MINI_BUTTON_RADIUS,
       MINI_BUTTON_FILL, MINI_BUTTON_RIPPLE, MINI_BUTTON_SP, MINI_INK,
       MINI_GAME_MARGIN, MINI_GAME_TOP, MINI_GAME_SECTION, MINI_GAME_ROW, MINI_GAME_ICON,
       MINI_GAME_START, MINI_GAME_END, MINI_PLAY_WIDTH, MINI_PLAY_HEIGHT, MINI_PLAY_FILL,
       MINI_GAME_HINT, MINI_STYLE };
void mini_style(float density,int out[MINI_STYLE]);

bool keypad_layout(int width, int height, float density, int boxes[MINI_BOXES][4]);
// Key actions, styles and labels are bound once. Sizes depend on the measured side.
enum { KEY_ACTION, KEY_HOLD, KEY_FILL, KEY_EDGE, KEY_FIELDS };
void keypad_keys(int keys[MINI_KEYS][KEY_FIELDS], const char *labels[MINI_KEYS]);
// Two EXACTLY measure specs per child, then four absolute layout edges.
enum { KEYPAD_EDGES=2*MINI_BOXES, KEYPAD_BINDINGS=6*MINI_BOXES };
void keypad_bind(const int boxes[MINI_BOXES][4], int out[KEYPAD_BINDINGS]);
void keypad_sizes(int side, float sizes[MINI_KEYS]);
int gallery_columns(int width, float density, int zoom);
// Caller frees the packed array of first indices followed by group sizes.
int *gallery_groups(const int *album, int n, int *count);
// Count all matches, writing at most capacity indices. A private input copy
// may be compacted in place, or index may be null for counting only.
int gallery_subset(const int *album, int n, int target, int *index, int capacity);
int weather_symbol(int code, bool day);
const char *weather_name(int code, bool day);
// Input (Celsius, high Celsius, WMO, daylight, precipitation probability).
// Output (display temperature, high, symbol, range start or chance, range end).
bool weather_plan(const float *input, int *output, bool fahrenheit);
void weather_sky(uint32_t *pixels, int width, int height, int stride, int symbol);
void weather_icon(uint32_t *pixels, int size, int stride, int symbol);
bool setting_icon(uint32_t *pixels, int size, int stride, const char *name);

// Forecast source: six current fields (temperature, feels like, code, day,
// humidity, wind), then 24 (temperature, code, day, rain, hour) and ten
// (low, high, code, ISO weekday). Android parses local dates without UTC shifts.
enum { WEATHER_INPUTS = 6 + FORECAST_HOURS * 5 + FORECAST_DAYS * 4,
       WEATHER_CITIES = 8, WEATHER_TEMP = 4 + FORECAST_HOURS + FORECAST_DAYS,
       WEATHER_LOW = WEATHER_TEMP + 1 + FORECAST_HOURS, WEATHER_HIGH = WEATHER_LOW + FORECAST_DAYS,
       WEATHER_RAIN = WEATHER_HIGH + FORECAST_DAYS, WEATHER_LABELS = WEATHER_RAIN + FORECAST_HOURS };
enum { WEATHER_ICONS, WEATHER_SKY, WEATHER_CARD, WEATHER_CONTROLS, WEATHER_ART };
int weather_background(int symbol);
struct weather_report {
    // Same geometry as weather_plan. Current slots 3/4 carry freshness and sky.
    // Hour zero uses current readings but retains its own rain probability.
    int rows[FORECAST_ROWS * WEATHER_FIELDS];
    int art[WEATHER_ART];
    // Current and hourly degrees, daily lows/highs, then visible rain chances.
    char readings[WEATHER_LABELS-WEATHER_TEMP][8];
    const char *condition;
    char compact[32], range[32], details[112];
    char hours[FORECAST_HOURS][8];
    const char *days[FORECAST_DAYS];
};
// Saved-city cards validate all provider fields, but need only four outputs.
struct weather_summary {
    int sky;
    const char *condition;
    char compact[32], degrees[8];
};
const char *weather_current(float celsius, int code, bool day, bool fahrenheit, int64_t fetched,
                            int64_t now, char degrees[static 8]);
bool weather_summary(const double *source, bool fahrenheit, struct weather_summary *out);
bool weather_report(const double *source, bool fahrenheit, int64_t fetched, int64_t now,
                    struct weather_report *report);
// -1 produces a full report. With the previous freshness (0/1), skip
// formatting unchanged hours and rain and reject a banner transition.
bool weather_update(const double *source, bool fahrenheit, int64_t fetched, int64_t now,
                    int previous_fresh, struct weather_report *report);
// Return old indices to retain in order. Slot zero is the new city on selection.
// On deletion, remove exactly one row. Evict identifies the cache key to drop.
int weather_cities(const int64_t *ids, int count, int64_t selected, int remove_at,
                   int *order, int *evict);

// Replace each id by its deletion flag and return the evicted cache index.
int weather_city_edits(int64_t *ids,int count,int64_t selected,int remove_at);

// owner: 0 free, 1 this task, 2 another task. parked: 0 none, 1 dismissed,
// 2 showing. Controls entry: -1 ordinary task, 0 disabled, 1 setup, 2 panel.
enum mini_action {
    MINI_WAIT=0, MINI_READY=1, MINI_PARK=2, MINI_RELEASE=4, MINI_ATTACH=8,
    MINI_RESTORE=16, MINI_OPEN=32, MINI_CLOSE=64, MINI_SETUP=128
};
int mini_task(bool ready, int owner, bool same_home, int revision, int prior_revision,
              bool opened, int parked, int controls);

// Attachment side effects run before the one action returned for onResume.
enum { TASK_PARK, TASK_RELEASE, TASK_ATTACH, TASK_RESTORE, TASK_REOPEN,
       TASK_WAIT, TASK_CLOSE, TASK_OPEN, TASK_SETUP, TASK_FLAGS };
int mini_transition(int plan, uint8_t flags[TASK_FLAGS]);
