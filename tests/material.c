// SPDX-License-Identifier: GPL-3.0-only
#include "material.h"
#include "power.h"
#include "wallpaper.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static uint32_t blend(uint32_t a,uint32_t b,unsigned mix) {
    uint32_t value=0xff000000;
    for(unsigned shift=0;shift<24;shift+=8)
        value|=(((a>>shift&255)*(100-mix)+(b>>shift&255)*mix)/100)<<shift;
    return value;
}
static void ink_plans(void) {
    LookValues v = {};
    int32_t base[HOME_COLORS], ink[INK_COUNT];
    for (int mask = 0; mask < 256; ++mask) {
        struct home_theme t = {.night=mask&1, .light=mask&2, .lens=mask&4,
            .launcher=mask&8, .reduced=mask&16, .render_mode=1+(mask>>5&3),
            .palette=mask%5, .fill=mask%101, .accent=mask%35, .density=2.8125f};
        v[LK_SHADOW] = mask % 4;
        v[LK_INK] = mask&128 ? (int32_t)0xffbbaadd : 0;
        home_colors(base, t.night, t.light, t.fill);
        home_ink(ink, base, v, t);
        bool solid = t.render_mode==FAST || (t.render_mode==FULL &&
                     (!t.lens || (t.reduced && !t.launcher)));
        bool dark = solid || t.render_mode==AERO ? t.night : !t.light;
        assert(ink[INK_CAPTION] == (v[LK_INK] ? v[LK_INK] : base[HOME_INK]));
        assert((uint32_t)ink[INK_SEARCH] == (dark ? UINT32_MAX : 0xff16171bu));
        assert(ink[INK_DOT] == ink[INK_SEARCH]);
        assert((ink[INK_SHADOW] != 0) == (v[LK_SHADOW] != 0));
        assert((uint32_t)ink[INK_DOCK] >> 24 == ((uint32_t)base[HOME_DOCK] >> 24)*t.fill/45);
        assert((uint32_t)ink[INK_PILL] >> 24 == ((uint32_t)base[HOME_PILL] >> 24)*t.fill/45);
        assert((uint32_t)ink[INK_ACCENT] >> 24 == (uint32_t)t.accent);
    }
    v[LK_PEBBLE] = 0x7f112244;
    v[LK_DOT] = 0x7f776655;
    home_ink(ink, base, v, (struct home_theme){.density=1});
    assert(ink[INK_SEARCH]==v[LK_PEBBLE] && ink[INK_DOT]==v[LK_DOT]);
}
static void layers(void) {
    Material m;
    int32_t p[LK_STRIDE] = {};
    for (int mode=0;mode<=LK_CLAY;mode++)
        for (int bits=0;bits<16;bits++) {
            p[LK_MODE]=mode;
            p[LK_SHINE]=(bits&1)?73:0;
            p[LK_OPACITY]=(bits&2)?39:0;
            p[LK_STROKE]=(bits&4)?12:0;
            bool image=bits&8;
            assert(material_compile(p,2.75f,&m));
            unsigned ops=m.color[image?MAT_OPS_TEXTURED:MAT_OPS];
            if (mode==LK_BARE || mode==LK_ORIGINAL) { assert(!ops); continue; }
            #define POP(cmd) do { assert((ops&15)==(cmd)); ops>>=4; } while(0)
            if (mode!=LK_OUTLINE && (p[LK_OPACITY] || (image && mode==LK_GLASS))) {
                POP(COAT_FILL);
                if (m.color[MAT_PIXELS]) POP(COAT_LINES);
                if (image) POP(COAT_PATTERN);
                if (p[LK_SHINE]) POP(mode==LK_CLAY?COAT_BEVEL:COAT_GLOSS);
            }
            if (p[LK_STROKE]) POP(COAT_RIM);
            #undef POP
            assert(!ops);
        }
}
int main(void) {
    layers();
    ink_plans();
    int32_t colors[HOME_COLORS];
    for (unsigned fill=0;fill<=100;fill++) {
        home_colors(colors,false,true,fill);
        assert((uint32_t)colors[HOME_RIM]==0x33efefef);
        assert((uint32_t)colors[HOME_INK]==0xff16171b);
        assert(((uint32_t)colors[HOME_FOLDER]>>24)==24*fill/45);
        assert(((uint32_t)colors[HOME_CELL]>>24)==51*fill/45);
        home_colors(colors,true,false,fill);
        assert((uint32_t)colors[HOME_RIM]==0x40555555);
        assert(colors[HOME_INK]==-1);
        assert(((uint32_t)colors[HOME_FOLDER]>>24)==36*fill/45);
        assert(((uint32_t)colors[HOME_CELL]>>24)==64*fill/45);
    }
    LookValues a,b;
    Material m;
    char text[LK_CAPACITY];
    for(int p=0;p<LK_PRESETS;p++) {
        assert(look_edit(a,LK_PRESET,0,0,p));
        for(unsigned area=0;area<LK_AREAS;area++) {
            for(unsigned mode=0;mode<=LK_CLAY;mode++) {
                assert(look_edit(a,LK_FINISH,area,0,mode));
                size_t n=look_encode(a,text);
                assert(n==strlen(text) && look_decode(b,text,n) && !memcmp(a,b,sizeof a));
                assert(!look_decode(b,text,n-1));
                const int32_t *v=look_surface(a,area);
                assert(material_compile(v,2,&m));
                assert(m.color[MAT_MODE]==(int)mode);
            }
        }
    }
    for(unsigned n=0;n<65536;n++) {
        int32_t *v=a+LK_OFFSET;
        uint32_t x=0xff000000|(n*713821u&0xffffff), y=0xff000000|(n*29621u&0xffffff);
        v[LK_TINT]=x; v[LK_LIGHT]=y; v[LK_END]=y;
        v[LK_MODE]=LK_PEARL;
        assert(material_compile(v,1.25f,&m));
        assert((uint32_t)m.color[MAT_FILL+1]==blend(x,y,38));
        v[LK_MODE]=LK_CLAY;
        assert(material_compile(v,1.25f,&m));
        assert((uint32_t)m.color[MAT_FILL]==blend(x,y,28));
        assert((uint32_t)m.color[MAT_FILL+2]==blend(x,0,18));
    }
    a[0]=INT32_MIN;
    assert(!look_decode(b,text,look_encode(a,text)));
    assert(!look_edit(a,LK_LINK,LK_AREAS,0,0));
    assert(!look_edit(a,LK_SET,0,LK_STRIDE,0));
    uint32_t white=0xffffffff, black=0xff000000;
    assert(wallpaper_light(&white,1,1) && !wallpaper_light(&black,1,1));
    for(int pages=1;pages<=48;pages++) {
        float previous=0;
        for(int i=-2;i<=pages*16;i++) {
            float at=i/16.f;
            struct wallpaper_pan pan=wallpaper_position(pages,at,true,false);
            float offset=fminf(fmaxf(at,0),pages-1)/fmaxf(3,pages-1);
            assert(fabsf(pan.left+.24f*offset)<1e-6f);
            assert(pan.left<=previous && pan.left>=-pan.extra);
            assert(wallpaper_position(pages,at,false,false).extra==0);
            assert(wallpaper_position(pages,at,true,true).extra==0);
            previous=pan.left;
        }
    }
    puts("GA1 snapshots, material colors, brightness and wallpaper travel passed");
}
