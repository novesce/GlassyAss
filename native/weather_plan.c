// SPDX-License-Identifier: GPL-3.0-only
#include "weather_plan.h"
#include "gnu23.h"
#include "mini.h"
#include <math.h>

static bool digit(uint16_t c) { return c >= '0' && c <= '9'; }

static int pair(const uint16_t *s) {
    return digit(s[0]) && digit(s[1]) ? (s[0]-'0')*10 + s[1]-'0' : -1;
}

// Match ISO_LOCAL_DATE[_TIME], including signed extended years and optional
// seconds. No locale, time-zone conversion or DST normalization.
int weather_local(const uint16_t *s, int length, bool hourly) {
    if (!s || length < 10 || length > WEATHER_TIME_MAX) return -1;
    bool negative = *s == '-', positive = *s == '+';
    int start = negative || positive, i = start;
    int64_t year = 0;
    while (i < length && digit(s[i])) {
        if (i-start == 10) return -1;
        year = year*10 + s[i++]-'0';
    }
    if (i-start < 4 || (positive && i-start == 4) || (!start && i > 4) ||
        year > 999999999 || (negative && !year) || length-i < 6 ||
        s[i] != '-' || s[i+3] != '-') return -1;
    if (negative) year = -year;
    int month = pair(s+i+1), day = pair(s+i+4);
    static const int days[] = {31,28,31,30,31,30,31,31,30,31,30,31};
    bool leap = year%4 == 0 && (year%100 != 0 || year%400 == 0);
    if (month < 1 || month > 12 || day < 1 ||
        day > days[month-1] + (month == 2 && leap)) return -1;
    i += 6;
    if (!hourly) {
        if (i != length) return -1;
        // Gregorian weekdays repeat every 400 years. Use a positive cycle
        // so division also floors for proleptic dates before year one.
        static const int offset[] = {0,3,2,5,0,3,5,1,4,6,2,4};
        int y = (int)(year%400) + 400 - (month < 3);
        return (y+y/4-y/100+y/400+offset[month-1]+day+6)%7+1;
    }
    if (length-i < 6 || (s[i] != 'T' && s[i] != 't') || s[i+3] != ':') return -1;
    int hour = pair(s+i+1), minute = pair(s+i+4);
    if (hour < 0 || hour > 23 || minute < 0 || minute > 59) return -1;
    i += 6;
    if (i == length) return hour;
    if (length-i < 3 || s[i] != ':') return -1;
    int second = pair(s+i+1);
    if (second < 0 || second > 59) return -1;
    i += 3;
    if (i == length) return hour;
    if (s[i++] != '.' || length-i > 9) return -1;
    while (i < length) if (!digit(s[i++])) return -1;
    return hour;
}

void weather_bands(const int *daily, int width, int height, int inset, float *out) {
    float x=inset, w=(float)width-2*x;
    out[BAND_START]=x;
    out[BAND_END]=x+w;
    out[BAND_Y]=height*.5f;
    out[BAND_GRADIENT]=gnu_max(1,width);
    for (int i=0; i<FORECAST_DAYS; ++i, daily+=WEATHER_FIELDS) {
        float left=daily[3]*.001f, right=daily[4]*.001f;
        out[BAND_SEGMENTS+i*2]=x+left*w;
        out[BAND_SEGMENTS+i*2+1]=x+gnu_max(left*w+.5f,right*w);
    }
}

bool weather_sizes(float density, int out[WEATHER_SIZES]) {
    if (!out || !(density>0 && density<=64)) return false;
    // Apply Math.round to each positive float product, including the half-dp
    // divider. Never infer a width by adding already rounded neighbors.
    static const float dp[WEATHER_SIZES]={33,30,36,14,61,112,64,28,30,47,49,52,20,5,3,.5f};
    for (int i=0;i<WEATHER_SIZES;++i) out[i]=(int)roundf(dp[i]*density);
    out[WEATHER_SYMBOL_SIZE]=gnu_min(112,out[WEATHER_SYMBOL_SIZE]);
    out[WEATHER_DIVIDER]=gnu_max(1,out[WEATHER_DIVIDER]);
    return true;
}
