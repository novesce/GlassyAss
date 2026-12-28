// SPDX-License-Identifier: GPL-3.0-only
#include "weather_plan.h"
#include "gnu23.h"
#include "ported.h"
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
    static_assert(BAND_SEGMENTS==4);
    float x=inset, w=(float)width-2*x;
    out[BAND_START]=x;
    out[BAND_END]=x+w;
    out[BAND_Y]=height*.5f;
    out[BAND_GRADIENT]=gnu_max(1,width);
    for (int i=0; i<FORECAST_DAYS; ++i, daily+=WEATHER_FIELDS) {
        float left=daily[3]*.001f, right=daily[4]*.001f;
        out[port_forecast_min_index(i)]=x+left*w;
        out[port_forecast_max_index(i)]=x+gnu_max(left*w+.5f,right*w);
    }
}

bool weather_sizes(float density, int out[WEATHER_SIZES]) {
    if (!out || !(density>0 && density<=64)) return false;
    // Apply Math.round to each positive float product, including the half-dp
    // divider. Never infer a width by adding already rounded neighbors.
    static const float dp[WEATHER_SIZES]={33,30,36,14,61,112,64,28,30,47,49,52,20,5,3,.5f};
    for (int i=0;i<WEATHER_SIZES;++i) out[i]=port_dp(dp[i],density);
    out[WEATHER_SYMBOL_SIZE]=gnu_min(112,out[WEATHER_SYMBOL_SIZE]);
    out[WEATHER_DIVIDER]=gnu_max(1,out[WEATHER_DIVIDER]);
    return true;
}

bool weather_layout(float density, int out[WEATHER_LAYOUT]) {
    if (!weather_sizes(density,out)) return false;
    for (int dp=0; dp<WEATHER_HOURS_AT-WEATHER_PX; ++dp)
        out[port_weather_dp_slot(dp)]=port_dp(dp,density);

    // These offsets stay valid when a unit toggle replaces temperature
    // labels in place. Keep the actual forecast and artwork out of the layout.
    static_assert(FORECAST_HOURS==24 && FORECAST_DAYS==10 && WEATHER_FIELDS==5);
    static_assert(WEATHER_PX==16 && WEATHER_DAYS_AT==237 && WEATHER_LAYOUT==297);
    for (int at=WEATHER_HOURS_AT,i=0; port_weather_more_hour_rows(at); at+=WEATHER_HOUR_FIELDS,++i) {
        out[port_weather_hour_label_slot(at)]=port_forecast_hour(i);
        out[port_weather_hour_icon_slot(at)]=port_forecast_condition(port_forecast_hour_row(i));
        out[port_weather_hour_chance_slot(at)]=port_forecast_rain(i);
        out[port_weather_hour_degrees_slot(at)]=port_forecast_temperature(i);
    }
    for (int at=WEATHER_DAYS_AT,i=0; port_weather_more_day_rows(at); at+=WEATHER_DAY_FIELDS,++i) {
        out[port_weather_day_label_slot(at)]=port_forecast_day(i);
        out[port_weather_day_icon_slot(at)]=port_forecast_condition(port_forecast_day_row(i));
        out[port_weather_day_low_slot(at)]=port_forecast_low(i);
        out[port_weather_day_high_slot(at)]=port_forecast_high(i);
        out[port_weather_band_left_slot(at)]=port_forecast_min_index(i);
        out[port_weather_band_right_slot(at)]=port_forecast_max_index(i);
    }
    return true;
}

bool weather_screen(float density,int out[WEATHER_SCREEN]) {
    if (!weather_layout(density,out)) return false;
    int *p=out+WEATHER_LAYOUT;
    for (int n=0;n<=WEATHER_CITIES;n++) {
        *p++=port_weather_city_value_capacity(n);
        *p++=port_weather_city_time_capacity(n);
        *p++=port_offset_1(n);
    }
    return true;
}

static inline float reveal(float t,float begin,float end) {
    float x=gnu_clamp((t-begin)/(end-begin),0.f,1.f);
    return x*x*(3-2*x);
}

void weather_motion(float arrival,int scroll,int height,float out[static WM_FIELDS]) {
    float y=gnu_clamp((float)scroll/gnu_max(1,height),0.f,1.f);
    float collapse=reveal(y,.04f,.88f);
    out[WM_HEADING]=reveal(arrival,0,.68f)*(1-collapse);
    out[WM_SCALE]=1-.13f*collapse-.08f*(1-arrival);
    out[WM_COMPACT]=reveal(y,.63f,.98f);
    out[WM_SKY]=1+.066f*(1-gnu_clamp(arrival,0.f,1.f))+.035f*collapse;
    out[WM_HOURS]=reveal(arrival,.12f,.92f);
    out[WM_DAYS]=reveal(arrival,.27f,.97f);
    out[WM_DETAILS]=reveal(arrival,.43f,1);
    out[WM_BANDS]=reveal(arrival,.58f,1);
}
