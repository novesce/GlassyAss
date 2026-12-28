// SPDX-License-Identifier: GPL-3.0-only
#include "gnu23.h"
#include "mini.h"
#include "ported.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void mini_style(float density,int out[MINI_STYLE]) {
    for (int i=0;i<MINI_OUTLINE;++i) out[i]=port_dp(i,density);
    out[MINI_OUTLINE]=gnu_max(1,port_dp(.5f,density));
    out[MINI_EDGE]=0x40ffffff;
    out[MINI_BUTTON_SIZE]=out[46];
    out[MINI_BUTTON_PAD]=out[12];
    out[MINI_BUTTON_RADIUS]=out[50];
    out[MINI_BUTTON_FILL]=0x55293141;
    out[MINI_BUTTON_RIPPLE]=0x44ffffff;
    out[MINI_BUTTON_SP]=17;
    out[MINI_INK]=0xffffffff;
    out[MINI_GAME_MARGIN]=out[20];
    out[MINI_GAME_TOP]=out[10];
    out[MINI_GAME_SECTION]=out[28];
    out[MINI_GAME_ROW]=out[9];
    out[MINI_GAME_ICON]=out[61];
    out[MINI_GAME_START]=out[12];
    out[MINI_GAME_END]=out[8];
    out[MINI_PLAY_WIDTH]=out[72];
    out[MINI_PLAY_HEIGHT]=out[34];
    out[MINI_PLAY_FILL]=0xff29292b;
    out[MINI_GAME_HINT]=0xffaeaeb2;
}

static const char key_actions[] = "<C%/789*456-123+~0.=";
static_assert(sizeof key_actions == MINI_KEYS + 1);

static bool operator_key(int i) {
    return i % 4 == 3;
}

void keypad_keys(int keys[MINI_KEYS][KEY_FIELDS], const char *labels[MINI_KEYS]) {
    static const char *const titles[MINI_KEYS] = {
        "⌫","AC","%","÷","7","8","9","×","4","5","6","−","1","2","3","+","±","0",".","="
    };
    int style[MINI_KEYS*KEY_FIELDS];
    for (int i=0; i<MINI_KEYS; ++i) {
        int at=port_calculator_style_start(i);
        labels[i]=titles[i];
        style[at]=key_actions[i];
        style[port_offset_1(at)]=i<2 ? '!' : key_actions[i]=='0' ? 'Z' : 0;
        style[port_offset_2(at)]=operator_key(i) ? 0xffff9200 : i<3 ? 0xff5a5a5a : 0xff2f2f2f;
        style[port_offset_3(at)]=operator_key(i) ? 0x65ffffff : 0x22ffffff;
    }
    memcpy(keys,style,sizeof style);
}

void keypad_sizes(int side, float sizes[MINI_KEYS]) {
    for (int i=0; i<MINI_KEYS; ++i)
        sizes[i] = side * (operator_key(i) ? .6f : i<2 ? .36f : .46f);
}

// Geometry is calculated once per viewport, including a split landscape layout.
// 20 keys, result pane, then the toolbar. All rectangles are x, y, width, height.
bool keypad_layout(int w, int h, float d, int boxes[MINI_BOXES][4]) {
    if (w < 40 || h < 50 || w > 32768 || h > 32768 || !(d > 0 && d <= 16)) return false;
    bool wide = w > h * 1.12f;
    // Side bars and a short split window can leave less than two normal
    // margins of height. Reserve at least four fifths for the five rows.
    int pad = (int)fminf(fminf(d * 16, w * .039f), h * .1f);
    int bar = (int)fminf(h * .18f, d * 54);
    int usable = wide ? w * 56 / 100 : w;
    int maxh = wide ? h - 2 * pad : h - bar - pad - (int)fminf(h * .17f, d * 128);
    int pitch = (int)fminf(fminf((usable - 2 * pad) / 4, maxh / 5), d * 124);
    if (pitch < 2) return false;
    int gap = (int)fmaxf(1, pitch * .115f);
    int x = w - usable + (usable - 4 * pitch) / 2, y = wide ? (h - 5*pitch)/2 : h - 5*pitch - pad;
    for (int i = 0; i < MINI_KEYS; i++) {
        int *b = boxes[i];
        b[0] = x + i%4*pitch + gap/2;
        b[1] = y + i/4*pitch + gap/2;
        b[2] = b[3] = pitch - gap;
    }
    int end = wide ? x : w;
    int bottom = (wide ? h : y) - pad/2;
    int top = (int)fmaxf(bar, bottom - d*148);
    int display[4] = {pad, top, end - 2*pad, bottom - top};
    // Sacrifice the margin first to fit both 46 dp toolbar buttons.
    int inset = (int)fmaxf(0, fminf(pad, (end - 92*d) * .5f));
    int tools[4] = {inset, 0, end - 2*inset, bar};
    memcpy(boxes[20], display, sizeof display);
    memcpy(boxes[21], tools, sizeof tools);
    return true;
}

void keypad_bind(const int boxes[MINI_BOXES][4], int out[KEYPAD_BINDINGS]) {
    // MeasureSpec.makeMeasureSpec masks the high two bits, even for a
    // transient negative display height on a very short split screen.
    int *edges=out+KEYPAD_EDGES;
    memcpy(edges,boxes,MINI_BOXES*sizeof *boxes);
    for (int i=0;i<MINI_BOXES;i++) {
        int b=port_calculator_measure_offset(i), k=port_calculator_layout_offset(i);
        *out++=0x40000000 | (edges[port_offset_2(b)] & 0x3fffffff);
        *out++=0x40000000 | (edges[port_offset_3(b)] & 0x3fffffff);
        edges[port_offset_2(k)]+=edges[k];
        edges[port_offset_3(k)]+=edges[port_offset_1(k)];
    }
}

int gallery_columns(int width, float density, int zoom) {
    if (width <= 0 || !(density > 0)) return 3;
    int base = (int)fminf(10, fmaxf(3, width / (density * 112)));
    return zoom < 0 ? base * 2 : zoom > 0 ? base - 1 : base;
}

static unsigned album_hash(int id) {
    uint32_t k = (uint32_t)id;
    k = (k ^ (k >> 16)) * 0x7feb352du;
    return k ^ (k >> 15);
}

// Reserve space per distinct album. The first two spans hold first indices
// and counts in encounter order. Only the hash table needs power-of-two
// capacity. Cap both output spans at the photo count, even on the last
// growth where the three arrays may overlap during the move.
int *gallery_groups(const int *album, int n, int *count) {
    *count = 0;
    if (n <= 0 || n > 1<<24) return nullptr;
    const unsigned photos = (unsigned)n;
    unsigned cap = 4, groups = 0;
    while (cap < 32 && cap < photos) cap *= 2;
    unsigned span = gnu_min(cap, photos);
    int *first = calloc(2 * (span + cap), sizeof *first);
    if (!first) return nullptr;
    int *sizes = first + span, *slots = sizes + span;
    for (int i = 0; i < n; ++i) {
        unsigned hash = album_hash(album[i]), at = hash & (2 * cap - 1);
        while (slots[at] && album[first[slots[at]-1]] != album[i])
            at = (at + 1) & (2 * cap - 1);
        if (slots[at]) {
            sizes[slots[at]-1]++;
            continue;
        }
        if (groups == cap) {
            // n bounds the doubled capacity to 2^24 even on ARMv7.
            cap *= 2;
            span = gnu_min(cap, photos);
            int *larger = realloc(first, 2 * (span + cap) * sizeof *first);
            if (!larger) { free(first); return nullptr; }
            first = larger;
            sizes = first + span;
            memmove(sizes, first + groups, groups * sizeof *sizes);
            slots = sizes + span;
            memset(slots, 0, 2 * cap * sizeof *slots);
            for (unsigned j = 0; j < groups; ++j) {
                unsigned k = album_hash(album[first[j]]) & (2 * cap - 1);
                while (slots[k]) k = (k + 1) & (2 * cap - 1);
                slots[k] = j + 1;
            }
            at = hash & (2 * cap - 1);
            while (slots[at]) at = (at + 1) & (2 * cap - 1);
        }
        first[groups] = i;
        sizes[groups] = 1;
        slots[at] = ++groups;
    }
    memmove(first + groups, sizes, groups * sizeof *sizes);
    *count = (int)groups;
    return first;
}

int gallery_subset(const int *album, int n, int target, int *index, int capacity) {
    int count = 0;
    for (int i=0;i<n;++i) {
        if (album[i]!=target) continue;
        if (index && count<capacity) index[count]=i;
        ++count;
    }
    return count;
}

[[gnu::const]]
int weather_symbol(int code, bool day) {
    switch (code) {
    case 0: return day ? SUN : MOON;
    case 1 ... 2: return day ? PARTLY : PARTLY_NIGHT;
    case 3: return CLOUDS;
    case 45: case 48: return FOG;
    case 51: case 53: case 55 ... 57:
    case 61: case 63: case 65 ... 67:
    case 80 ... 82: return RAIN;
    case 71: case 73: case 75: case 77:
    case 85 ... 86: return SNOW;
    case 95: case 96: case 99: return STORM;
    default: return UNKNOWN;
    }
}
[[gnu::const]]
const char *weather_name(int code, bool day) {
    switch (code) {
    case 0: return day ? "Sunny" : "Clear";
    case 1: return day ? "Mostly Sunny" : "Mostly Clear";
    case 2: return "Partly Cloudy";
    case 3: return "Cloudy";
    case 45: case 48: return "Fog";
    case 51: case 53: case 55: return "Drizzle";
    case 56 ... 57: return "Freezing Drizzle";
    case 61: return "Light Rain";
    case 63: return "Rain";
    case 65: return "Heavy Rain";
    case 66 ... 67: return "Freezing Rain";
    case 71: case 73: case 75: case 77: return "Snow";
    case 80 ... 82: return "Showers";
    case 85 ... 86: return "Snow Showers";
    case 95: case 96: case 99: return "Thunderstorms";
    default: return "Unavailable";
    }
}

static int temperature(float t, bool fahrenheit) {
    return (int)roundf(fahrenheit ? t * 1.8f + 32 : t);
}

bool weather_plan(const float *in, int *out, bool fahrenheit) {
    float low = 200, high = -200;
    for (int i = 0; i < FORECAST_ROWS; i++) {
        const float *p = in + i*WEATHER_FIELDS;
        for (int j = 0; j < WEATHER_FIELDS; j++)
            if (!isfinite(p[j]) || fabsf(p[j]) > 200) return false;
        if (i <= FORECAST_HOURS) continue;
        if (p[0] > p[1]) return false;
        low = fminf(low, p[0]);
        high = fmaxf(high, p[1]);
    }
    float range = fmaxf(1, high - low);
    for (int i = 0; i < FORECAST_ROWS; ++i, in += WEATHER_FIELDS, out += WEATHER_FIELDS) {
        out[0] = temperature(in[0], fahrenheit);
        out[1] = temperature(in[1], fahrenheit);
        out[2] = weather_symbol((int)in[2], in[3] != 0);
        if (i <= FORECAST_HOURS) {
            out[3] = (int)fminf(100, fmaxf(0, in[4]));
            out[4] = 0;
        } else {
            out[3] = (int)roundf(1000 * (in[0] - low) / range);
            out[4] = (int)roundf(1000 * (in[1] - low) / range);
        }
    }
    return true;
}

// Match the platform's narrowing of Math.round(double) to int, including
// decimal values immediately below a half and non-finite JSON strings.
static int weather_wind(double speed) {
    if (isnan(speed) || speed <= -0x1p63) return 0;
    if (speed >= 0x1p63) return -1;
    double whole = floor(speed);
    return (int)(int64_t)(whole + (speed - whole >= .5));
}

// The renderer has only three different sky rasters. Share identical bitmaps
// even for different weather codes, without merging the foreground symbols.
int weather_background(int symbol) {
    if (symbol==MOON || symbol==PARTLY_NIGHT) return MOON;
    return symbol>=CLOUDS ? CLOUDS : SUN;
}

enum report_mode { FULL_REPORT, CITY_SUMMARY, UNIT_CHANGE };

static bool build_report(const double *source, bool fahrenheit, int64_t fetched, int64_t now,
                         struct weather_report *r, enum report_mode mode) {
    if (!source || !r) return false;
    bool fresh = (uint64_t)now - (uint64_t)fetched < 900000;
    bool day = source[3] == 1;
    float raw[FORECAST_ROWS * WEATHER_FIELDS] = {source[0],source[1],source[2],day,0};
    static const char *const weekdays[] = {"Mon","Tue","Wed","Thu","Fri","Sat","Sun"};
    const double *p = source + 6;
    float *row = raw + WEATHER_FIELDS;
    for (int i=0; i<FORECAST_HOURS; ++i, p+=5, row+=WEATHER_FIELDS) {
        if (!(p[4]>=0 && p[4]<24) || p[4]!=floor(p[4])) return false;
        if (mode==FULL_REPORT) {
            int hour = (int)p[4];
            if (i==0 && fresh) strcpy(r->hours[i],"Now");
            else snprintf(r->hours[i],sizeof r->hours[i],"%d%s",hour%12 ? hour%12 : 12,hour<12?"AM":"PM");
        }
        row[0]=p[0]; row[1]=0; row[2]=p[1]; row[3]=p[2]; row[4]=p[3];
    }
    for (int i=0; i<FORECAST_DAYS; ++i, p+=4, row+=WEATHER_FIELDS) {
        if (!(p[3]>=1 && p[3]<=7) || p[3]!=floor(p[3])) return false;
        r->days[i] = i==0 && fresh ? "Today" : weekdays[(int)p[3]-1];
        row[0]=p[0]; row[1]=p[1]; row[2]=p[2]; row[3]=1; row[4]=0;
    }
    int *out = r->rows;
    if (!weather_plan(raw,out,fahrenheit) || !(source[4]>=INT32_MIN && source[4]<=INT32_MAX))
        return false;
    r->condition = weather_name((int)raw[2],day);
    out[3] = fresh;
    out[4] = day ? out[2] : MOON;
    int *today = out + (1+FORECAST_HOURS)*WEATHER_FIELDS;
    snprintf(r->compact,sizeof r->compact,"H:%d° L:%d°",today[1],today[0]);
    if (mode==CITY_SUMMARY) return true;
    out[WEATHER_FIELDS] = out[0];
    out[WEATHER_FIELDS+2] = out[2];
    for (int i=1; i<=FORECAST_HOURS; ++i) {
        int *chance = out + i*WEATHER_FIELDS + 3;
        if (*chance < 20) *chance = 0;
    }
    snprintf(r->range,sizeof r->range,"H:%d°  L:%d°",today[1],today[0]);
    snprintf(r->details,sizeof r->details,"Feels like %d°   ·   Humidity %d%%   ·   Wind %d km/h",
             out[1],(int)source[4],weather_wind(source[5]));
    return true;
}

// weather_plan bounds the converted temperatures to [-328,392] and probability
// to [0,100]. Emit ASCII digits and the same UTF-8 suffix used in the labels.
static void reading(char text[8], int value, bool rain) {
    if (value<0) { *text++='-'; value=-value; }
    if (value>=100) *text++='0'+value/100;
    if (value>=10) *text++='0'+value/10%10;
    *text++='0'+value%10;
    if (rain) *text++='%';
    else { *text++=(char)0xc2; *text++=(char)0xb0; }
    *text=0;
}

// Home needs one reading. Skip allocating and formatting the other 34 rows.
const char *weather_current(float celsius, int code, bool day, bool fahrenheit, int64_t fetched,
                            int64_t now, char degrees[static 8]) {
    if (!(fabsf(celsius)<=200) || code < -200 || code > 200) return nullptr;
    reading(degrees, temperature(celsius,fahrenheit), false);
    return (uint64_t)now - (uint64_t)fetched < 900000 ? weather_name(code,day) : "Saved forecast";
}

bool weather_summary(const double *source, bool fahrenheit, struct weather_summary *out) {
    struct weather_report r;
    if (!out || !build_report(source,fahrenheit,0,0,&r,CITY_SUMMARY)) return false;
    out->sky=weather_background(r.rows[4]);
    out->condition=r.condition;
    strcpy(out->compact,r.compact);
    reading(out->degrees,r.rows[0],false);
    return true;
}

bool weather_report(const double *source, bool fahrenheit, int64_t fetched, int64_t now,
                    struct weather_report *r) {
    return weather_update(source,fahrenheit,fetched,now,-1,r);
}

// A freshness change also changes Today/Now and the stale banner. In that
// case the caller must rebuild the screen instead of rebinding temperatures.
bool weather_update(const double *source, bool fahrenheit, int64_t fetched, int64_t now,
                    int previous_fresh, struct weather_report *r) {
    bool patch=previous_fresh!=-1;
    if (!build_report(source,fahrenheit,fetched,now,r,patch?UNIT_CHANGE:FULL_REPORT) ||
        (patch && previous_fresh!=r->rows[3])) return false;
    bool day=source[3]==1;
    r->art[WEATHER_SKY]=weather_background(r->rows[4]);
    r->art[WEATHER_CARD]=day ? 0x48104d91 : 0x4d11182f;
    r->art[WEATHER_CONTROLS]=day ? 0xe33c87cc : 0xf123395d;
    int mask=0;
    reading(r->readings[0],r->rows[0],false);
    for (int i=0;port_weather_bind_hour_row(i);++i) {
        const int *row=r->rows+(1+i)*WEATHER_FIELDS;
        mask|=port_weather_bitmap_bit(row[2]);
        reading(r->readings[1+i],row[0],false);
        if (patch) continue;
        char *chance=r->readings[WEATHER_RAIN-WEATHER_TEMP+i];
        if (row[3]) reading(chance,row[3],true);
        else chance[0]=0;
    }
    for (int i=0;port_weather_bind_day_row(i);++i) {
        const int *row=r->rows+(1+FORECAST_HOURS+i)*WEATHER_FIELDS;
        mask|=port_weather_bitmap_bit(row[2]);
        reading(r->readings[WEATHER_LOW-WEATHER_TEMP+i],row[0],false);
        reading(r->readings[WEATHER_HIGH-WEATHER_TEMP+i],row[1],false);
    }
    r->art[WEATHER_ICONS]=mask;
    return true;
}

int weather_cities(const int64_t *ids, int count, int64_t selected, int remove_at,
                   int *order, int *evict) {
    if (count<0 || count>WEATHER_CITIES || (count && !ids) || !order || !evict ||
        remove_at < -1 || remove_at >= count) return -1;
    *evict = remove_at;
    int n = 0;
    if (remove_at<0) order[n++] = -1;
    for (int i=0; i<count; ++i) {
        if (remove_at<0 ? ids[i]==selected : i==remove_at) continue;
        if (n<WEATHER_CITIES) order[n++] = i;
        else *evict = i;
    }
    return n;
}

int weather_city_edits(int64_t *ids,int count,int64_t selected,int remove_at) {
    int order[WEATHER_CITIES], evict;
    int n=weather_cities(ids,count,selected,remove_at,order,&evict);
    if (n<0) return -2;
    int next=remove_at<0;
    for (int i=0;i<count;++i) {
        bool keep=next<n && order[next]==i;
        ids[i]=!keep;
        next+=keep;
    }
    return evict;
}

// Android RGBA bitmap, little endian. sRGB stops sampled from Apple's sunny forecast.
static float clamp(float v) { return fminf(1, fmaxf(0, v)); }
static uint32_t rgb(int r, int g, int b) { return 0xff000000u | (unsigned)b<<16 | (unsigned)g<<8 | (unsigned)r; }
static uint32_t mix(uint32_t a, uint32_t b, float t) {
    int k = (int)(clamp(t) * 256), l = 256 - k;
    return rgb(((a & 255)*l + (b & 255)*k)>>8, (((a>>8)&255)*l + ((b>>8)&255)*k)>>8,
               (((a>>16)&255)*l + ((b>>16)&255)*k)>>8);
}
static uint32_t clear_sky(float t) {
    // Unobstructed sky down the right edge of a 490 x 1008 reference.
    const struct { int y, r, g, b; } stop[] = {
        {0,34,92,148}, {60,38,96,152}, {160,49,104,160}, {280,54,112,169},
        {440,57,119,181}, {500,63,125,186}, {650,79,139,199},
        {775,92,150,209}, {910,105,162,221}, {1008,110,167,226}
    };
    float row=t*1008;
    unsigned i=0;
    while (row>stop[i+1].y && i+2<sizeof stop/sizeof *stop) ++i;
    return mix(rgb(stop[i].r,stop[i].g,stop[i].b),
               rgb(stop[i+1].r,stop[i+1].g,stop[i+1].b),
               (row-stop[i].y)/(stop[i+1].y-stop[i].y));
}
void weather_sky(uint32_t *p, int w, int h, int stride, int symbol) {
    bool night = symbol == MOON || symbol == PARTLY_NIGHT;
    bool grey = symbol >= CLOUDS;
    uint32_t top = night ? rgb(11,17,47) : grey ? rgb(57,79,103) : rgb(34,92,148);
    uint32_t bottom = night ? rgb(55,85,137) : grey ? rgb(126,153,177) : rgb(110,167,226);
    // Both screen (220) and card (360) fit this fixed scratch space.
    // Preserve each float division and multiplication before reuse.
    float dx2[360], fade[360];
    for (int x=0; x<w && x<360; ++x) {
        float u=x/(float)w, dx=u-.205f;
        dx2[x]=dx*dx;
        fade[x]=clamp(1.62f-1.85f*u);
    }
    uint32_t seed = 8323;
    for (int y=0; y<h; ++y, p+=stride) {
        float v = y/(float)h;
        uint32_t base = night || grey ? mix(top,bottom,v) : clear_sky(v);
        float dy=(v-.105f)*h/w;
        for (int x=0; x<w; ++x) {
            float horizontal, falloff;
            if (x<360) {
                horizontal=dx2[x];
                falloff=fade[x];
            } else {
                float u=x/(float)w, dx=u-.205f;
                horizontal=dx*dx;
                falloff=clamp(1.62f-1.85f*u);
            }
            float r=horizontal+dy*dy;
            if (night) {
                seed = seed*1664525u + 1013904223u;
                p[x] = mix(base, 0xffffffffu, (seed>>23)==0 ? .65f : .11f/(1+8*r));
            } else {
                float glow=grey ? .32f/(1+6*r) : (.69f/(1+16*r)+.48f/(1+520*r))*falloff;
                p[x]=mix(base,rgb(255,247,237),glow);
            }
        }
    }
}

static bool circle(float x, float y, float r) { return x*x + y*y < r*r; }
static uint32_t sample(int symbol, float x, float y) {
    if (symbol == UNKNOWN) return 0;
    bool partly = symbol == PARTLY || symbol == PARTLY_NIGHT;
    float a = x - (partly ? .7f : .5f), b = y - (partly ? .34f : .5f);
    uint32_t ink = 0;
    if (symbol == SUN || symbol == PARTLY) {
        float t = partly ? 1.38f : 1;
        a *= t; b *= t;
        float c = fabsf(a), d = fabsf(b);
        if (circle(a,b,.247f) || (circle(a,b,.456f) && !circle(a,b,.31f)
                && (c<.031f || d<.031f || fabsf(c-d)<.042f))) ink = rgb(255,216,19);
    } else if (symbol == MOON || symbol == PARTLY_NIGHT) {
        float r = partly ? .235f : .365f;
        if (circle(a,b,r) && !circle(a-.13f,b+.13f,r)) ink = 0xffffffffu;
    }
    if (!partly && symbol < CLOUDS) return ink;
    a = x - (partly ? .42f : .5f);
    b = y - (symbol >= FOG ? .46f : .64f);
    if (circle(a+.22f,b,.158f) || circle(a-.21f,b-.023f,.181f)
            || circle(a+.012f,b+.124f,.218f) || (fabsf(a)<.22f && b>-.1f && b<.156f))
        return 0xffffffffu;
    if (symbol==FOG && fabsf(a)<.34f && (fabsf(b-.26f)<.027f || fabsf(b-.37f)<.027f))
        return 0xffffffffu;
    if (symbol==RAIN && b>.21f && b<.46f && fabsf(a)<.32f
        && fabsf(remainderf(a+(b-.32f)*.42f,.18f))<.035f) return rgb(98,220,255);
    if (symbol==SNOW && fabsf(a)<.28f && circle(remainderf(a,.20f),b-.33f,.054f)) return 0xffffffffu;
    if (symbol==STORM && b>.15f && b<.51f && fabsf(a+(b-.32f)*.65f-(b>.30f?.1f:0))<.07f)
        return rgb(255,216,19);
    return ink;
}

void weather_icon(uint32_t *p, int size, int stride, int symbol) {
    for (int y=0; y<size; ++y,p+=stride)
        for (int x=0; x<size; ++x) {
            unsigned r=0,g=0,b=0,a=0;
            for (int i=0;i<4;i++) {
                uint32_t col=sample(symbol, (x+.25f+.5f*(i&1))/size, (y+.25f+.5f*(i>>1))/size);
                r+=col&255; g+=(col>>8)&255; b+=(col>>16)&255; a+=col>>24;
            }
            p[x] = (a/4)<<24 | (b/4)<<16 | (g/4)<<8 | (r/4);
        }
}

// Draw the public built-in icons with the same geometry in Settings and Home.
// Coordinates span -1..1. The Android owner clips to the requested corner mask.
enum badge { HOUSE, GEAR, STACK, SCREEN, GRID, PAGES, HIDDEN, HUB, LIBRARY, PEN,
             APPEAR, REFRESH, MOTION, SWITCHES, LOCK, GAMES, CALC, SKY, PHOTO };
static const struct badge_style {
    const char *key;
    enum badge shape;
    unsigned color; // sRGB
} badges[] = {
    {"ic_set_default",HOUSE,0xff9500}, {"ic_settings_icon",GEAR,0x86868b},
    {"launcher_settings_icon",GEAR,0x86868b}, {"ic_change_app_icon_settings",STACK,0x007aff},
    {"ic_homescreen_style",SCREEN,0x5856d6}, {"ic_green_grid",GRID,0x34c759},
    {"ic_page_transition",PAGES,0x007aff}, {"ic_hidden_apps_settings",HIDDEN,0x5856d6},
    {"ic_app_hub",HUB,0x007aff}, {"ic_app_library_settings",LIBRARY,0x34c759},
    {"ic_change_app_name_settings",PEN,0xff9500}, {"ic_appearance",APPEAR,0x1c1c1e},
    {"ic_theme_pack",APPEAR,0x5856d6}, {"ic_force_reload_settings",REFRESH,0x007aff},
    {"ic_app_animation_settings",MOTION,0xff2d55}, {"ic_control_center",SWITCHES,0x48484a},
    {"ic_app_lock",LOCK,0x007aff}, {"ic_game_hub",GAMES,0xff375f},
    {"calculator_icon",CALC,0x1c1c1e}, {"weather_icon",SKY,0x007aff},
    {"photos_icon",PHOTO,0xffffff}
};
static bool rect(float x,float y,float w,float h,float radius) {
    float u=fmaxf(0,fabsf(x)-w+radius), v=fmaxf(0,fabsf(y)-h+radius);
    return circle(u,v,radius);
}
static uint32_t pigment(unsigned hex) { return rgb(hex>>16,(hex>>8)&255,hex&255); }
static uint32_t mark(enum badge shape,float x,float y,uint32_t bg) {
    const uint32_t white=0xffffffffu;
    float a=fabsf(x),b=fabsf(y),r=x*x+y*y;
    bool fill=false;
    switch (shape) {
    case HOUSE:
        fill=(fabsf(y+.55f-a)<.11f && a<.7f) ||
             (a<.49f && y>a-.49f && y<.56f && (a>.14f || y<.1f));
        break;
    case GEAR:
        fill=(r<.29f || (r<.49f && (a<.10f || b<.10f || fabsf(a-b)<.14f))) &&
             (r>.105f || r<.043f);
        break;
    case STACK:
        fill=(fabsf(y+.29f)+.5f*a<.37f) || (fabsf(y+.5f*a-.32f)<.075f && a<.7f)
             || (fabsf(y+.5f*a-.60f)<.075f && a<.7f);
        break;
    case SCREEN:
        fill=(rect(x,y,.44f,.69f,.17f) && !rect(x,y,.35f,.6f,.1f)) ||
            (a<.27f && b<.39f && a>.04f && b>.16f) || (a<.21f && fabsf(y-.47f)<.05f);
        break;
    case GRID: case HUB: case LIBRARY:
        if (shape==GRID) fill=rect(a>.22f?a-.445f:a,b>.22f?b-.445f:b,.17f,.17f,.05f);
        else if (shape==LIBRARY && x>0 && y>0) fill=rect(fabsf(x-.34f)-.15f,fabsf(y-.34f)-.15f,.12f,.12f,.035f);
        else fill=rect(a-.34f,b-.34f,.286f,.286f,.084f);
        break;
    case PAGES:
        fill=rect(x,y,.29f,.51f,.08f) || (a>.4f && a<.6f && b<.39f);
        break;
    case HIDDEN:
        fill=fabsf(y-x)<.081f ? a<.6f : fabsf(y-x)>.18f && a<.74f &&
             (fabsf(b+.71f*x*x-.4f)<.066f || r<.05f);
        break;
    case PEN: fill=fabsf(x+y)<.21f && x-y<1.13f && y-x+fabsf(x+y)<1.3f; break;
    case APPEAR: fill=r<.40f && (x<0 || r>.27f); break;
    case REFRESH:
        fill=(r<.34f && r>.17f && (y>0 || x<.18f || y<-.28f))
             || (x>.09f && x<.61f && y<-.12f && y> x*-1.06f);
        break;
    case MOTION:
        fill=circle(x-.27f,y,.43f) || (x<-.26f && x>-.7f+b*.48f &&
            (b<.059f || fabsf(b-.24f)<.053f));
        break;
    case SWITCHES:
        fill=rect(x,b-.307f,.604f,.254f,.25f)
            && (y>0 ? (!rect(x,b-.307f,.512f,.163f,.16f) || circle(x+.33f,b-.307f,.135f))
                     : !circle(x-.33f,b-.307f,.175f));
        break;
    case LOCK:
        fill=rect(x,y-.21f,.45f,.355f,.09f) ||
             (rect(x,y+.23f,.32f,.405f,.31f) && !rect(x,y+.23f,.19f,.275f,.18f));
        break;
    case GAMES:
        fill=rect(x,y,.69f,.392f,.31f) && !(fabsf(x+.33f)<.19f && b<.056f)
            && !(fabsf(x+.33f)<.056f && b<.19f) && !circle(x-.23f,y-.095f,.085f)
            && !circle(x-.43f,y+.095f,.085f);
        break;
    case CALC:
        if (circle(a-.38f,b-.38f,.333f)) {
            float u=fabsf(a-.38f),v=fabsf(b-.38f);
            if (x>0 && y>0) {
                if (u<.18f && fabsf(v-.079f)<.029f) return white;
                return pigment(0xff9200);
            }
            if (x<0 && y>0) return u<.155f && fabsf(u-v)<.055f ? white : pigment(0x5a5a5a);
            fill=(u<.173f && v<.035f) || (x<0 && v<.173f && u<.035f);
            if (!fill) return pigment(0x5a5a5a);
        }
        break;
    case SKY:
        if (circle(x-.28f,y+.28f,.382f)) bg=pigment(0xffd60a);
        fill=circle(x+.38f,y-.16f,.26f) || circle(x+.09f,y+.025f,.375f)
            || circle(x-.27f,y-.13f,.293f) || (x>-.38f && x<.28f && y>0 && y<.42f);
        break;
    case PHOTO: {
        static const unsigned colors[]={0xff9500,0xffcc00,0x34c759,0x00c7be,0x007aff,0x5856d6,0xaf52de,0xff2d55};
        for (int i=0;i<8;i++) {
            if (rect(x,y+.44f,.185f,.36f,.18f)) bg=mix(bg,pigment(colors[i]),.78f);
            float nx=(x-y)*.70710678f;
            y=(x+y)*.70710678f;
            x=nx;
        }
        break;
    }
    }
    return fill?white:bg;
}
bool setting_icon(uint32_t *p,int size,int stride,const char *name) {
    if (!name || !p || size<1 || size>2048 || stride<size) return false;
    const struct badge_style *style = nullptr;
    for (unsigned i=0;i<sizeof badges/sizeof *badges;i++)
        if (!strcmp(name,badges[i].key)) { style=&badges[i]; break; }
    if (!style) return false;
    float step=2.f/size;
    uint32_t color=pigment(style->color);
    for (int y=0;y<size;y++,p+=stride) {
        float v=y*step-1;
        uint32_t bg=mix(color,0xffffffffu,(1-v)*(style->shape==SKY?.18f:.065f));
        for (int x=0;x<size;x++) {
            unsigned r=0,g=0,b=0;
            for (int k=0;k<4;k++) {
                uint32_t pixel=mark(style->shape,x*step-1+step*(.25f+.5f*(k&1)),v+step*(.25f+.5f*(k>>1)),bg);
                r+=pixel&255; g+=(pixel>>8)&255; b+=(pixel>>16)&255;
            }
            p[x]=rgb(r/4,g/4,b/4);
        }
    }
    return true;
}

// Results may acquire a task before onResume. Keep attachment separate from
// opening a panel, and never reuse a dialog across a catalog revision.
int mini_task(bool ready, int owner, bool same_home, int revision, int prior_revision,
              bool opened, int parked, int controls) {
    if (!ready) return MINI_WAIT;
    int actions=MINI_READY;
    if (owner!=1) {
        actions|=MINI_ATTACH;
        if (owner==2) actions|=MINI_PARK;
        if (!same_home || revision!=prior_revision) {
            actions|=MINI_RELEASE;
            opened=false;
        } else if (parked==2) {
            actions|=MINI_RESTORE;
        } else if (parked==1) {
            opened=false;
        }
    }
    if (controls==0) return actions|MINI_CLOSE;
    if (!opened) actions|=controls==1 ? MINI_SETUP : MINI_OPEN;
    return actions;
}

int mini_transition(int plan, uint8_t flags[TASK_FLAGS]) {
    flags[TASK_PARK]=port_mini_park_owner(plan);
    flags[TASK_RELEASE]=port_mini_release_task(plan);
    flags[TASK_ATTACH]=port_mini_attach_task(plan);
    flags[TASK_RESTORE]=port_mini_restore_dialog(plan);
    flags[TASK_REOPEN]=port_mini_reopen_task(plan);
    int action=port_mini_wait_home(plan) ? MINI_WAIT : port_mini_close_task(plan) ? MINI_CLOSE :
        !port_mini_resume_panel(plan) ? MINI_READY : port_mini_setup_controls(plan) ? MINI_SETUP : MINI_OPEN;
    flags[TASK_WAIT]=port_mini_resume_wait(action);
    flags[TASK_CLOSE]=port_mini_resume_close(action);
    flags[TASK_OPEN]=port_mini_resume_open(action);
    flags[TASK_SETUP]=port_mini_resume_setup(action);
    return action;
}
