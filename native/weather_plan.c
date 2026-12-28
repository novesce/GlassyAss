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
    // In Weather.java role order. All states share this immutable palette.
    // One transfer at creation covers both the city list and the forecast.
    static constexpr uint32_t ink=0xffffffffu;
    static constexpr uint32_t soft=0xcfeef5feu;
    static constexpr unsigned b=WEATHER_BOLD;
    static constexpr uint32_t type[][2]={
        {34|b,ink}, {16,0xffc3c3cbu}, {24|b,ink}, {19|b,ink}, {15,ink},
        {15|b,ink}, {42,ink}, {14|b,ink}, {24,ink}, {32|b,ink}, {19,soft},
        {13|b,soft}, {13,soft}, {34,ink}, {94,ink}, {21|b,ink}, {18|b,ink},
        {12|b,0xff70dcffu}, {18,soft}, {16,ink}, {14,soft}, {16|b,ink}, {17,ink}
    };
    static constexpr uint32_t paint[]={
        0x30000000u, 0xffacacb2u, 0xff1c1c1eu, 0x30ffffffu, 0x36041c38u,
        ink, 0xff63d4f3u, 0xff8fe197u, 0xffffd655u, 0xffff9e27u, 0xff000000u
    };
    static_assert(gnu_countof(type)==WEATHER_TEXT_COUNT);
    static_assert(sizeof type+sizeof paint==(WEATHER_SCREEN-WEATHER_STYLES)*sizeof *p);
    __builtin_memcpy(p,type,sizeof type);
    __builtin_memcpy(out+WEATHER_PAINTS,paint,sizeof paint);
    return true;
}

static inline float reveal(float t,float begin,float end) {
    float x=gnu_clamp((t-begin)/(end-begin),0.f,1.f);
    return x*x*(3-2*x);
}

void weather_motion(float arrival,int scroll,int height,float density,bool pin,
                    float out[static WM_FIELDS]) {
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
    if (!pin) out[WM_COMPACT]=0;
    // Round the dp offsets once before scaling. Retain signed overshoot.
    out[WM_PIN_Y]=-port_dp(9,density)*(1-out[WM_COMPACT]);
    out[WM_HERO_Y]=port_dp(18,density)*(1-arrival);
    out[WM_HOURS_Y]=port_dp(28,density)*(1-out[WM_HOURS]);
    out[WM_DAYS_Y]=port_dp(40,density)*(1-out[WM_DAYS]);
    out[WM_DETAILS_Y]=port_dp(52,density)*(1-out[WM_DETAILS]);
}

// Preserve default LayoutParams (different for horizontal, vertical and
// scroll parents). Only explicit sizes are converted to pixels.
static int *bind_view(int *p,int parent,int role,int value,int width,int height,int option) {
    p[W_PARENT]=parent;
    p[W_ROLE]=role;
    p[W_VALUE]=value;
    p[W_WIDTH]=width;
    p[W_HEIGHT]=height;
    p[W_OPTION]=option;
    return p+W_FIELDS;
}

int weather_views(float density,int out[W_CAPACITY]) {
    if (!weather_screen(density,out)) return 0;
    static_assert(W_INPUT+1==WEATHER_TEXT_COUNT);
    const int *px=out+WEATHER_PX;
    int *p=out+W_TEMPLATES;
    // Option flags occupy the low four bits. A padding reference points
    // directly to four independently rounded pixels in the same batch.
    static const int pads[][4]={
        {20,0,0,0}, {0,3,0,22}, {0,0,0,15}, {0,10,0,10}, {0,14,0,0}, {0,0,0,10}
    };
    int pad[gnu_countof(pads)];
    for (size_t i=0;i<gnu_countof(pads);++i) {
        pad[i]=(int)(p-out)*W_PADDING;
        for (int k=0;k<4;++k) *p++=px[pads[i][k]];
    }
    // Card padding, bottom margin in pixels and Mini.glass radius in dp.
    int card=p-out;
    *p++=px[14]; *p++=px[12]; *p++=px[14]; *p++=px[6];
    *p++=px[12]; *p++=19;
    out[W_FORECAST]=p-out;
    p=bind_view(p,W_PAGE,W_COLUMN,W_HERO,W_DEFAULT,0,0);
    p=bind_view(p,W_HERO,W_LOCATION,~0,W_DEFAULT,0,W_TWO_LINES|W_ELLIPSIZE);
    p=bind_view(p,W_HERO,W_DEGREES,WEATHER_TEMP,W_DEFAULT,0,W_WATCH|pad[0]);
    p=bind_view(p,W_HERO,W_SKY_LABEL,0,W_DEFAULT,0,0);
    p=bind_view(p,W_HERO,W_DAILY,2,W_DEFAULT,0,W_WATCH|pad[1]);
    p=bind_view(p,W_PAGE,W_SAVED,~1,W_DEFAULT,0,pad[2]);

    p=bind_view(p,W_PAGE,W_CARD,W_HOURS,W_FILL,W_WRAP,card);
    p=bind_view(p,W_HOURS,W_SECTION,~2,W_DEFAULT,0,W_START|pad[5]);
    p=bind_view(p,W_HOURS,W_DIVIDER,0,W_FILL,out[WEATHER_DIVIDER],0);
    p=bind_view(p,W_HOURS,W_SCROLL,W_STRIP,W_DEFAULT,0,0);
    p=bind_view(p,W_STRIP,W_LINE,W_CELLS,W_DEFAULT,0,0);
    for (int at=WEATHER_HOURS_AT;at<WEATHER_DAYS_AT;at+=WEATHER_HOUR_FIELDS) {
        const int *r=out+at;
        p=bind_view(p,W_CELLS,W_CENTER,W_ROW,out[HOUR_W],out[HOUR_H],0);
        p=bind_view(p,W_ROW,W_HOUR,r[0],W_DEFAULT,0,0);
        p=bind_view(p,W_ROW,W_ICON,r[1],out[HOUR_ICON_W],out[HOUR_ICON_H],0);
        // Width and height are used only for the absent-rain spacer.
        p=bind_view(p,W_ROW,W_CHANCE,r[2],1,out[HOUR_SPACER],0);
        p=bind_view(p,W_ROW,W_RESULT,r[3],W_DEFAULT,0,W_WATCH);
    }
    p=bind_view(p,W_PAGE,W_CARD,W_DAYS,W_FILL,W_WRAP,card);
    p=bind_view(p,W_DAYS,W_SECTION,~3,W_DEFAULT,0,W_START|pad[5]);
    for (int at=WEATHER_DAYS_AT;at<WEATHER_LAYOUT;at+=WEATHER_DAY_FIELDS) {
        const int *r=out+at;
        p=bind_view(p,W_DAYS,W_DIVIDER,0,W_FILL,out[WEATHER_DIVIDER],0);
        p=bind_view(p,W_DAYS,W_LINE,W_ROW,W_FILL,out[DAY_H],0);
        p=bind_view(p,W_ROW,W_DAILY,r[0],out[DAY_NAME_W],W_WRAP,W_START);
        p=bind_view(p,W_ROW,W_ICON,r[1],out[DAY_ICON_W],out[DAY_ICON_H],0);
        p=bind_view(p,W_ROW,W_LOW,r[2],out[DAY_LOW_W],W_WRAP,W_WATCH);
        p=bind_view(p,W_ROW,W_RANGE,r[4],W_WEIGHT,W_WRAP,r[5]);
        p=bind_view(p,W_ROW,W_DAILY,r[3],out[DAY_HIGH_W],W_WRAP,W_WATCH);
    }
    p=bind_view(p,W_PAGE,W_CARD,W_INFO,W_FILL,W_WRAP,card);
    p=bind_view(p,W_INFO,W_SECTION,~4,W_DEFAULT,0,W_START|pad[5]);
    p=bind_view(p,W_INFO,W_DIVIDER,0,W_FILL,out[WEATHER_DIVIDER],0);
    p=bind_view(p,W_INFO,W_DETAIL,3,W_DEFAULT,0,W_WATCH|pad[3]);
    p=bind_view(p,W_PAGE,W_STAMP,~5,W_DEFAULT,0,0);

    for (int i=W_RESULT_ROW;i<=W_SKY_ROW;++i) {
        out[i]=p-out;
        p=bind_view(p,W_PAGE,W_COLUMN,W_ROW,W_WEIGHT,W_WRAP,0);
        p=bind_view(p,W_ROW,i==W_RESULT_ROW?W_RESULT:W_CITY,~0,W_DEFAULT,0,W_START|W_TWO_LINES);
        p=bind_view(p,W_ROW,W_AREA,~1,W_DEFAULT,0,W_START);
        if (i==W_SKY_ROW) {
            p=bind_view(p,W_ROW,W_SAVED,0,W_DEFAULT,0,W_START|pad[4]);
            p=bind_view(p,W_PAGE,W_COLUMN,W_ROW,px[98],W_WRAP,0);
            p=bind_view(p,W_ROW,W_CITY_TEMP,1,W_DEFAULT,0,0);
            p=bind_view(p,W_ROW,W_HOUR,2,W_DEFAULT,0,0);
        } else if (i==W_RESULT_ROW) p=bind_view(p,W_PAGE,W_ADD,~2,px[42],W_WRAP,0);
    }
    out[W_END]=p-out;
    return p-out;
}
