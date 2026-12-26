// SPDX-License-Identifier: GPL-3.0-only
#include "weather_plan.h"
#include "gnu23.h"
#include "mini.h"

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

void weather_bands(const int *daily, int width, int inset, float *out) {
    float x=inset, w=(float)width-2*x;
    out[0]=x;
    out[1]=x+w;
    for (int i=0; i<FORECAST_DAYS; ++i, daily+=WEATHER_FIELDS) {
        float left=daily[3]*.001f, right=daily[4]*.001f;
        out[2+i*2]=x+left*w;
        out[3+i*2]=x+gnu_max(left*w+.5f,right*w);
    }
}
