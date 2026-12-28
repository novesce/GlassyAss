// SPDX-License-Identifier: GPL-3.0-only
#include "mini.h"
#include <assert.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void shared_style(void) {
    for (int i=8;i<=80;++i) {
        float d=i/16.f;
        int p[MINI_STYLE];
        mini_style(d,p);
        for (int j=0;j<MINI_OUTLINE;++j) assert(p[j]==(int)roundf(d*j));
        assert(p[MINI_OUTLINE]==(int)fmaxf(1,roundf(d*.5f)) && p[MINI_EDGE]==0x40ffffff);
        assert(p[MINI_BUTTON_PAD]==p[12] && p[MINI_BUTTON_SIZE]==p[46] && p[MINI_BUTTON_RADIUS]==p[50]);
        assert(p[MINI_BUTTON_FILL]==0x55293141 && p[MINI_BUTTON_RIPPLE]==0x44ffffff);
        assert(p[MINI_INK]==-1 && p[MINI_BUTTON_SP]==17);
        assert(p[MINI_GAME_ICON]==p[61] && p[MINI_GAME_ROW]==p[9] && p[MINI_GAME_MARGIN]==p[20]);
        assert(p[MINI_PLAY_WIDTH]==p[72] && p[MINI_PLAY_HEIGHT]==p[34]);
        assert((uint32_t)p[MINI_GAME_HINT]==0xffaeaeb2 && (uint32_t)p[MINI_PLAY_FILL]==0xff29292b);
    }
}

static void controls(void) {
    int box[MINI_BOXES][4];
    int styles[MINI_KEYS][KEY_FIELDS];
    const char *labels[MINI_KEYS];
    keypad_keys(styles,labels);
    for (int i=0;i<MINI_KEYS;++i) {
        assert(styles[i][KEY_ACTION]=="<C%/789*456-123+~0.="[i]);
        assert(styles[i][KEY_HOLD]==(i<2?'!':i==17?'Z':0));
        assert(labels[i] && *labels[i]);
    }
    assert(!strcmp(labels[0],"⌫") && !strcmp(labels[11],"−"));
    assert(!keypad_layout(0, 1000, 1, box));
    assert(!keypad_layout(512, 512, NAN, box));
    const int sizes[][2]={{320,420},{320,600},{390,814},{768,1024},{800,360},{1080,2400},{2400,1080},
                         {40,50},{96,112},{192,88},{4096,120},{120,4096},{224,200},{225,200}};
    for (unsigned k=0;k<sizeof sizes/sizeof sizes[0];k++) {
        int w=sizes[k][0],h=sizes[k][1];
        for (int scale=2;scale<=8;scale++) {
            assert(keypad_layout(w,h,scale*.5f,box));
            float sizes[MINI_KEYS];
            keypad_sizes(box[0][2],sizes);
            for (int i=0;i<MINI_KEYS;++i)
                assert(sizes[i]==box[i][2]*(i%4==3?.6f:i<2?.36f:.46f));
            int end = box[20][2] + 2*box[20][0];
            assert(box[21][2] >= (end < 46*scale ? end : 46*scale));
            for (int i=0;i<MINI_BOXES;i++) {
                const int *a=box[i];
                assert(a[0]>=0 && a[1]>=0 && a[2]>0 && a[3]>0);
                assert(a[0]+a[2]<=w && a[1]+a[3]<=h);
                if (i<MINI_KEYS) assert(a[2]==a[3]);
                for (int j=0;j<i;j++) {
                    const int *b=box[j];
                    assert(a[0]+a[2]<=b[0] || b[0]+b[2]<=a[0] ||
                        a[1]+a[3]<=b[1] || b[1]+b[3]<=a[1]);
                }
            }
        }
    }
}
static void library(void) {
    assert(gallery_columns(720,1.8375f,0)==3);
    assert(gallery_columns(720,1.8375f,1)==2);
    assert(gallery_columns(720,1.8375f,-1)==6);
    assert(gallery_columns(1600,2,0)==7);
    const int ids[]={0,INT_MIN,INT_MAX,0,-1,-1,INT_MIN,0,53};
    int first[9], n;
    assert(!gallery_groups(ids, 0, &n) && !n);
    int *result = gallery_groups(ids, 9, &n);
    assert(result && n == 5);
    assert(!memcmp(result, (int[]){0,1,2,4,8,3,2,1,2,1}, 10 * sizeof(int)));
    free(result);
    // Preserve first order across repeated IDs and table growth.
    enum { PHOTOS = 100003 };
    int *photos = malloc(PHOTOS * sizeof *photos);
    assert(photos);
    int distinct[] = {1, 31, 32, 33, 64, 257, PHOTOS};
    for (size_t j = 0; j < sizeof distinct / sizeof *distinct; ++j) {
        int d = distinct[j];
        for (int i = 0; i < PHOTOS; ++i) photos[i] = INT_MIN + i % d;
        result = gallery_groups(photos, PHOTOS, &n);
        assert(result && n == d);
        for (int i = 0; i < d; ++i) {
            assert(result[i] == i);
            assert(result[d+i] == PHOTOS/d + (i < PHOTOS%d));
        }
        free(result);
    }
    // The last growth moves the size array just one element to the right.
    result = gallery_groups(photos, 33, &n);
    assert(result && n == 33);
    for (int i = 0; i < n; ++i) assert(result[i] == i && result[n+i] == 1);
    free(result);
    free(photos);
    assert(gallery_subset(ids,9,INT_MIN,first,9)==2 && first[0]==1 && first[1]==6);
    assert(gallery_subset(ids,9,42,first,9)==0);
    assert(gallery_subset(ids,9,0,nullptr,0)==3);
    memcpy(first,ids,sizeof ids);
    assert(gallery_subset(first,9,0,first,2)==3 && first[0]==0 && first[1]==3 && first[2]==INT_MAX);
}
static void forecast(void) {
    assert(weather_symbol(0,true)==SUN && weather_symbol(0,false)==MOON);
    assert(weather_symbol(2,false)==PARTLY_NIGHT && weather_symbol(2,true)==PARTLY);
    assert(weather_symbol(48,true)==FOG && weather_symbol(81,false)==RAIN);
    assert(weather_symbol(86,false)==SNOW && weather_symbol(99,true)==STORM);
    assert(weather_symbol(-1,true)==UNKNOWN && !strcmp(weather_name(1,false),"Mostly Clear"));
    float in[FORECAST_ROWS*WEATHER_FIELDS]={0};
    int out[FORECAST_ROWS*WEATHER_FIELDS];
    int daily=(1+FORECAST_HOURS)*WEATHER_FIELDS;
    in[1]=-10; in[2]=1; in[4]=120;
    for (int i=0;i<FORECAST_DAYS;i++) {
        in[daily+i*5]=i-4;
        in[daily+i*5+1]=i+7;
    }
    assert(weather_plan(in,out,true));
    assert(out[0]==32 && out[1]==14 && out[2]==PARTLY_NIGHT && out[3]==100);
    assert(weather_plan(in,out,false));
    for (int i=0;i<FORECAST_DAYS;i++) {
        int *row=out+daily+i*5;
        assert(row[0]==i-4 && row[1]==i+7);
        assert(row[3]==i*50 && row[4]==i*50+550);
    }
    in[daily]=12;
    assert(!weather_plan(in,out,false));
    in[daily]=NAN;
    assert(!weather_plan(in,out,false));
}
static void report(void) {
    double raw[WEATHER_INPUTS]={-2.5,-8.25,61,0,79,12.5};
    for (int i=0;i<FORECAST_HOURS;i++) {
        double *row=raw+6+5*i;
        row[0]=i; row[1]=1; row[2]=1; row[3]=i==0?120:i+18; row[4]=i;
    }
    for (int i=0;i<FORECAST_DAYS;i++) {
        double *row=raw+6+5*FORECAST_HOURS+4*i;
        row[0]=-5+i; row[1]=6+i; row[2]=0; row[3]=i%7+1;
    }
    struct weather_report r;
    assert(weather_report(raw,false,100,900099,&r));
    assert(r.rows[3]==1 && r.rows[4]==MOON && !strcmp(r.condition,"Light Rain"));
    assert(!strcmp(r.hours[0],"Now") && !strcmp(r.hours[12],"12PM") && !strcmp(r.hours[23],"11PM"));
    assert(!strcmp(r.days[0],"Today") && !strcmp(r.days[6],"Sun"));
    assert(!strcmp(r.compact,"H:6° L:-5°") && !strcmp(r.range,"H:6°  L:-5°"));
    assert(!strcmp(r.details,"Feels like -8°   ·   Humidity 79%   ·   Wind 13 km/h"));
    assert(r.rows[5]==-3 && r.rows[7]==RAIN && r.rows[8]==100);
    assert(r.rows[10]==1 && r.rows[12]==PARTLY && !r.rows[13] && r.rows[18]==20);
    assert(r.art[WEATHER_SKY]==MOON && r.art[WEATHER_CONTROLS]==(int)0xf123395d);
    assert(r.art[WEATHER_ICONS]==((1<<RAIN)|(1<<PARTLY)|(1<<SUN)));
    assert(!strcmp(r.readings[0],"-3°") && !strcmp(r.readings[1],"-3°"));
    assert(!strcmp(r.readings[WEATHER_LOW-WEATHER_TEMP],"-5°"));
    assert(!strcmp(r.readings[WEATHER_HIGH-WEATHER_TEMP+9],"15°"));
    assert(!strcmp(r.readings[WEATHER_RAIN-WEATHER_TEMP],"100%"));
    assert(!*r.readings[WEATHER_RAIN-WEATHER_TEMP+1]);
    assert(!strcmp(r.readings[WEATHER_RAIN-WEATHER_TEMP+2],"20%"));
    struct weather_summary card;
    assert(weather_summary(raw,false,&card));
    assert(!strcmp(card.condition,r.condition) && !strcmp(card.compact,r.compact));
    assert(!strcmp(card.degrees,r.readings[0]) && card.sky==MOON);
    assert(r.rows[128]==0 && r.rows[129]==550 && r.rows[174]==1000);
    raw[3]=1;
    raw[5]=-2.5;
    assert(weather_report(raw,true,100,900100,&r));
    assert(r.art[WEATHER_SKY]==CLOUDS && r.art[WEATHER_CONTROLS]==(int)0xe33c87cc);
    assert(!r.rows[3] && r.rows[4]==RAIN && r.rows[0]==28 && r.rows[5]==28);
    assert(!strcmp(r.hours[0],"12AM") && !strcmp(r.days[0],"Mon"));
    assert(!strcmp(r.details,"Feels like 17°   ·   Humidity 79%   ·   Wind -2 km/h"));
    assert(weather_report(raw,false,100,99,&r) && !r.rows[3]);
    for (int v=-400;v<=400;v++) {
        raw[0]=v*.5;
        for (int unit=0;unit<2;unit++) {
            assert(weather_report(raw,unit,0,0,&r));
            assert(weather_summary(raw,unit,&card));
            char expected[32];
            snprintf(expected,sizeof expected,"%d°",r.rows[0]);
            assert(!strcmp(expected,r.readings[0]) && !strcmp(expected,card.degrees));
        }
    }
    raw[WEATHER_INPUTS-1]=0;
    assert(!weather_summary(raw,false,&card));
    assert(!weather_report(raw,false,0,0,&r));
    raw[WEATHER_INPUTS-1]=3;
    raw[10]=24;
    assert(!weather_report(raw,false,0,0,&r));
    raw[10]=0;
    raw[0]=NAN;
    assert(!weather_report(raw,false,0,0,&r));
}

static void cities(void) {
    int64_t ids[]={1,INT64_MAX,INT64_MIN,2,3,4,5,6};
    int order[8], drop;
    assert(weather_cities(nullptr,0,1,-1,order,&drop)==1 && order[0]==-1 && drop==-1);
    assert(weather_cities(ids,8,7,-1,order,&drop)==8 && drop==7);
    for (int i=0;i<8;i++) assert(order[i]==i-1);
    assert(weather_cities(ids,8,INT64_MIN,-1,order,&drop)==8 && drop==-1);
    assert(order[2]==1 && order[3]==3 && order[7]==7);
    ids[6]=ids[2];
    assert(weather_cities(ids,8,INT64_MIN,-1,order,&drop)==7 && drop==-1 && order[6]==7);
    assert(weather_cities(ids,8,INT64_MIN,2,order,&drop)==7 && drop==2 && order[5]==6);
    assert(weather_cities(ids,1,1,0,order,&drop)==0 && drop==0);
    assert(weather_cities(ids,8,1,8,order,&drop)==-1);
    assert(weather_cities(ids,9,1,-1,order,&drop)==-1);
}

static void paint(void) {
    enum { N=40, STRIDE=N+1 };
    uint32_t bitmap[STRIDE*N];
    for (int s=SUN;s<=UNKNOWN;++s) {
        memset(bitmap,0,sizeof bitmap);
        weather_sky(bitmap,N,N,STRIDE,s);
        uint32_t other[N*STRIDE]={};
        weather_sky(other,N,N,STRIDE,weather_background(s));
        assert(!memcmp(bitmap,other,sizeof bitmap));
        for (int i=0;i<N*STRIDE;i++)
            assert((bitmap[i]>>24)==(i%STRIDE==N ? 0 : 255));
        weather_icon(bitmap,N,STRIDE,s);
        unsigned painted=0;
        for (int i=0;i<N*STRIDE;i++) {
            uint32_t pixel=bitmap[i];
            if (i%STRIDE==N) assert(!pixel);
            unsigned a=pixel>>24;
            assert((pixel&255)<=a && ((pixel>>8)&255)<=a && ((pixel>>16)&255)<=a);
            painted+=a;
        }
        assert((painted==0)==(s==UNKNOWN));
    }
    static uint32_t sky[1008*16];
    weather_sky(sky,16,1008,16,SUN);
    assert(sky[60*16+15]==0xff986026u);
    assert(sky[440*16+15]==0xffb57739u);
    assert(sky[910*16+15]==0xffdda269u);
    static const char *const apps[]={
        "ic_app_hub","ic_app_lock","photos_icon","calculator_icon","weather_icon",
        "ic_game_hub","ic_control_center","launcher_settings_icon","ic_theme_pack"
    };
    assert(!setting_icon(bitmap,N,N-1,apps[0]));
    assert(!setting_icon(bitmap,N,STRIDE,"unknown"));
    for (unsigned i=0;i<sizeof apps/sizeof *apps;i++) {
        memset(bitmap,0,sizeof bitmap);
        assert(setting_icon(bitmap,N,STRIDE,apps[i]));
        for (int y=0;y<N;y++) {
            assert(bitmap[y*STRIDE+N]==0);
            for (int x=0;x<N;x++) assert((bitmap[y*STRIDE+x]>>24)==255);
        }
    }
}
static void tasks(void) {
    int attach=MINI_READY|MINI_ATTACH;
    assert(mini_task(false,2,false,1,0,false,0,-1)==MINI_WAIT);
    assert(mini_task(true,1,true,3,2,true,0,-1)==MINI_READY);
    assert(mini_task(true,2,true,3,3,true,2,-1)==(attach|MINI_PARK|MINI_RESTORE));
    assert(mini_task(true,0,true,3,3,true,1,-1)==(attach|MINI_OPEN));
    assert(mini_task(true,2,true,4,3,true,2,-1)==(attach|MINI_PARK|MINI_RELEASE|MINI_OPEN));
    assert(mini_task(true,0,false,3,3,true,2,-1)==(attach|MINI_RELEASE|MINI_OPEN));
    assert(mini_task(true,0,true,3,3,false,0,1)==(attach|MINI_SETUP));
    assert(mini_task(true,1,true,3,3,true,0,0)==(MINI_READY|MINI_CLOSE));
    assert(mini_task(true,1,true,3,3,false,0,2)==(MINI_READY|MINI_OPEN));
}
int main(void) {
    shared_style();
    tasks();
    controls();
    library();
    forecast();
    report();
    cities();
    paint();
    puts("Mini Apps: task handoff, keypad, albums, weather reports, saved cities and bitmaps passed");
}
