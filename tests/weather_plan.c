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

static void views(void) {
    int plan[W_CAPACITY];
    assert(!weather_views(NAN,plan));
    for (int dpi=80;dpi<=960;dpi++) {
        float density=dpi/160.f;
        int n=weather_views(density,plan);
        assert(n==plan[W_END] && n==W_CAPACITY);
        int hours=0, days=0, dividers=0;
        bool watched[WEATHER_LABELS]={};
        int groups[W_PARENTS]={[W_PAGE]=1};
        for (int i=plan[W_FORECAST];i<plan[W_RESULT_ROW];i+=W_FIELDS) {
            const int *v=plan+i;
            int parent=v[W_PARENT], role=v[W_ROLE], key=v[W_VALUE], option=v[W_OPTION];
            assert((unsigned)parent<W_PARENTS && groups[parent]);
            if (role<=W_COLUMN && role>=W_CARD) {
                assert(key>0 && key<W_PARENTS);
                groups[key]++;
            } else if (role>=0) {
                assert(role<WEATHER_TEXT_COUNT && key>=-6 && key<WEATHER_LABELS);
                if (option&W_WATCH) {
                    assert(key>=0 && !watched[key]);
                    watched[key]=true;
                }
                int offset=option/W_PADDING;
                assert(!offset || (offset>=W_TEMPLATES && offset+4<=plan[W_FORECAST]));
            }
            if (role==W_DIVIDER) {
                dividers++;
                assert(v[W_HEIGHT]==plan[WEATHER_DIVIDER]);
            }
            if (role==W_CENTER) {
                const int *time=v+W_FIELDS, *icon=time+W_FIELDS, *chance=icon+W_FIELDS, *temp=chance+W_FIELDS;
                assert(parent==W_CELLS && v[W_WIDTH]==plan[HOUR_W] && v[W_HEIGHT]==plan[HOUR_H]);
                assert(time[W_ROLE]==W_HOUR && time[W_VALUE]==4+hours);
                assert(icon[W_ROLE]==W_ICON && icon[W_VALUE]==7+5*hours);
                assert(chance[W_ROLE]==W_CHANCE && chance[W_VALUE]==83+hours);
                assert(chance[W_WIDTH]==1 && chance[W_HEIGHT]==plan[HOUR_SPACER]);
                assert(temp[W_ROLE]==W_RESULT && temp[W_VALUE]==39+hours);
                hours++;
            }
            if (role==W_LINE && parent==W_DAYS) {
                const int *day=v+W_FIELDS, *icon=day+W_FIELDS, *lo=icon+W_FIELDS;
                const int *band=lo+W_FIELDS,*hi=band+W_FIELDS;
                assert(v[W_WIDTH]==W_FILL && v[W_HEIGHT]==plan[DAY_H]);
                assert(day[W_ROLE]==W_DAILY && day[W_VALUE]==28+days && day[W_OPTION]==W_START);
                assert(icon[W_ROLE]==W_ICON && icon[W_VALUE]==127+5*days);
                assert(lo[W_ROLE]==W_LOW && lo[W_VALUE]==63+days);
                assert(band[W_ROLE]==W_RANGE && band[W_WIDTH]==W_WEIGHT);
                assert(band[W_VALUE]==4+2*days && band[W_OPTION]==5+2*days);
                assert(hi[W_ROLE]==W_DAILY && hi[W_VALUE]==73+days);
                days++;
            }
        }
        assert(hours==24 && days==10 && dividers==12);
        for (int i=0;i<WEATHER_LABELS;i++)
            assert(watched[i]==(i==2 || i==3 || (i>=38 && i<83)));
        for (int t=W_RESULT_ROW;t<=W_SKY_ROW;++t) {
            const int *r=plan+plan[t];
            assert(plan[t+1]-plan[t]==W_FIELDS*(t==W_RESULT_ROW?4:t==W_SAVED_ROW?3:7));
            assert(r[W_ROLE]==W_COLUMN && r[W_WIDTH]==W_WEIGHT);
            assert(r[W_FIELDS+W_ROLE]==(t==W_RESULT_ROW?W_RESULT:W_CITY));
            assert(r[2*W_FIELDS+W_ROLE]==W_AREA);
            if (t==W_RESULT_ROW) assert(r[3*W_FIELDS+W_ROLE]==W_ADD);
            if (t==W_SKY_ROW) {
                assert(r[3*W_FIELDS+W_ROLE]==W_SAVED && r[4*W_FIELDS+W_WIDTH]==(int)roundf(98*density));
                assert(r[5*W_FIELDS+W_ROLE]==W_CITY_TEMP && r[6*W_FIELDS+W_ROLE]==W_HOUR);
            }
        }
    }
}

int main(void) {
    views();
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
