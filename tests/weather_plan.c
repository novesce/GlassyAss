// SPDX-License-Identifier: GPL-3.0-only
#include "weather_plan.h"
#include "mini.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>

#define parse(text,hourly) weather_local(u##text,sizeof(u##text)/sizeof(uint16_t)-1,hourly)
#define date(text) parse(text,false)
#define hour(text) parse(text,true)

static void dates(void) {
    assert(date("1970-01-01")==4);
    assert(date("2024-02-29")==4);
    assert(date("2023-12-31")==7);
    assert(date("2024-01-01")==1);
    assert(date("0000-01-01")==6);
    assert(date("-0001-12-31")==5);
    assert(date("+10000-01-01")==6);
    assert(date("+00000-01-01")==6);
    assert(date("2000-02-29")==2);
    assert(date("1900-02-29")==-1);
    assert(date("2100-02-29")==-1);
    assert(date("2024-02-30")==-1);
    assert(date("2024-04-31")==-1);
    assert(date("2024-00-01")==-1);
    assert(date("2024-13-01")==-1);
    assert(date("2024-03-00")==-1);
    assert(date("2024-1-01")==-1);
    assert(date("2024-01-01T01:00")==-1);
    assert(date("2024-01-01\0")==-1);
    assert(date("+2024-01-01")==-1);
    assert(date("-0000-01-01")==-1);
    assert(date("10000-01-01")==-1);
    assert(date("+1000000000-01-01")==-1);
    assert(date("-1000000000-01-01")==-1);
    assert(date("202x-01-01")==-1);
    assert(weather_local(nullptr,10,false)==-1);
    assert(weather_local(u"",WEATHER_TIME_MAX+1,false)==-1);
}

static void hours(void) {
    assert(hour("2026-12-22T00:00")==0);
    assert(hour("2024-02-29t23:59:59.999999999")==23);
    assert(hour("2025-03-30T02:30")==2);
    assert(hour("2025-11-02T01:30:00.")==1);
    assert(hour("+0999999999-12-31T12:34:56.123456789")==12);
    assert(hour("2026-12-22")==-1);
    assert(hour("2026-12-22 03:45")==-1);
    assert(hour("2026-12-22T24:00")==-1);
    assert(hour("2026-12-22T23:60")==-1);
    assert(hour("2026-12-22T23:59:60")==-1);
    assert(hour("2026-12-22T23:59:00.0123456789")==-1);
    assert(hour("2026-12-22T23:59:00.x")==-1);
    assert(hour("2026-12-22T23:59Z")==-1);
    assert(hour("2026-12-22T02:30+03:00")==-1);
    assert(hour("2026-02-29T00:00")==-1);
    assert(hour("2026-12-22T23:59:")==-1);
    assert(hour("2026-12-22T23:59.123")==-1);
}

static void bands(void) {
    int rows[FORECAST_DAYS*WEATHER_FIELDS]={};
    float out[BAND_SEGMENTS+2*FORECAST_DAYS];
    for (int w=0; w<=2048; ++w) {
        int inset=w%15;
        for (int i=0; i<FORECAST_DAYS; ++i) {
            int a=(i*100+w)%1001;
            rows[i*WEATHER_FIELDS+3]=a;
            rows[i*WEATHER_FIELDS+4]=i%2==0?a:1000;
        }
        weather_bands(rows,w,w%101,inset,out);
        assert(out[BAND_Y]==(w%101)*.5f && out[BAND_GRADIENT]==(w?w:1));
        float x=inset, width=w-2*x;
        assert(out[0]==x && out[1]==x+width);
        for (int i=0; i<FORECAST_DAYS; ++i) {
            float left=rows[i*WEATHER_FIELDS+3]*.001f*width;
            float right=rows[i*WEATHER_FIELDS+4]*.001f*width;
            assert(out[BAND_SEGMENTS+2*i]==x+left);
            assert(out[BAND_SEGMENTS+2*i+1]==x+(left+.5f>right?left+.5f:right));
        }
    }
}

int main(void) {
    int sizes[WEATHER_SIZES];
    assert(!weather_sizes(0,sizes) && !weather_sizes(NAN,sizes));
    for (int dpi=80;dpi<=960;++dpi) {
        float d=dpi/160.f;
        assert(weather_sizes(d,sizes));
        assert(sizes[WEATHER_SYMBOL_SIZE]==(int)fminf(112,roundf(33*d)));
        assert(sizes[WEATHER_DIVIDER]==(int)fmaxf(1,roundf(.5f*d)));
        assert(sizes[HOUR_W]==(int)roundf(61*d) && sizes[DAY_LOW_W]==(int)roundf(47*d));
    }
    bands();
    dates();
    hours();
    puts("Weather: local dates, ISO weekdays, forecast hours and range geometry passed");
}
