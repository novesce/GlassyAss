// SPDX-License-Identifier: GPL-3.0-only
#include "control_settings.h"
#include "lock_controls.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void settings(void) {
    for (int bits=0; bits<16; ++bits) {
        bool enable=bits&1, enabled=bits&2, wanted=bits&4, granted=bits&8;
        for (int event=0; event<=2; ++event) {
            uint8_t state[4];
            control_setup_state(state,event,enable,enabled,wanted,granted);
            bool pending = event==0 ? wanted && granted : event==1 ? wanted : !granted || !wanted;
            uint8_t expected[] = {enable || enabled, pending, pending && granted, event==2 && !granted};
            assert(!memcmp(state,expected,sizeof state));
        }
    }
    for (int dpi=80; dpi<=960; ++dpi) {
        float d=dpi/160.f;
        int32_t out[CONTROL_STYLE_WORDS];
        bool dark=dpi%2;
        int ink=-dpi;
        control_style_words(out,d,1081,dark,ink);
        const int units[]={16,16,12,42,0,5,6, 64,16,16,40,18,5,6, 30,25,60,26,1};
        for (int i=0; i<19; ++i) assert(out[i]==(int)floor((double)(units[i]*d)+.5));
        assert(out[19]==43);
        struct control_style s=control_style(d,1081,dark,ink);
        int colors[]={s.accent,s.ripple,s.stroke,s.hint,s.note,ink,(int)0xff8b8b8b};
        assert(!memcmp(out+20,colors,sizeof colors));
        const uint32_t tiles[]={0xff52d7fb,0xff12aeed,0xff76b5ff,0xff375bef,
            0xffffbd62,0xffef9028,0xffef7364,0xffeb4d3d,0xff5e99f5,0xff3377f6,
            0xff007aff,0xff007aff,0xff41dd43,0xff24a126};
        assert(!memcmp(out+27,tiles,sizeof tiles));
    }
}

static void catalog(void) {
    struct control_catalog_layout l;
    for (int n=0; n<4096; ++n) {
        int length=n*13;
        assert(control_catalog_layout(&l,n,n*8+length*2));
        assert(l.ends==4*n && l.text==8*n && l.length==length);
        assert(!control_catalog_layout(&l,n,n*8-2));
        assert(!control_catalog_layout(&l,n,n*8+1));
    }
    assert(!control_catalog_layout(&l,-1,0));
    assert(!control_catalog_layout(&l,INT32_MAX,8LL*INT32_MAX));
    assert(control_catalog_layout(&l,INT32_MAX/8,INT32_MAX-1) && l.length==3);
}

static void background(void) {
    int32_t grid[BACKGROUND_WORDS];
    for (int n=0; n<=CONTROL_SLOTS; ++n) {
        assert(background_preview(grid,n,1920,2.625f)==7+6*n);
        int32_t commands[PREVIEW_WORDS];
        int width=grid[5], height=grid[6];
        int end=control_preview_background(commands,grid);
        float scale=width/100.f;
        assert(end==commands[3]+9*12 && end<=195+3*12);
        assert(!memcmp(grid,&scale,sizeof scale) && grid[1]==0x40ffffff && grid[2]==9);
        assert((uint32_t)grid[3]==0xff16161a && grid[4]==18);
        assert(grid[5]==width && grid[6]==height);
        int at=7, center=11;
        for (int i=0; i<n; ++i) {
            int x=13+22*(i%4), y=128+22*(i/4);
            assert(grid[at++]==x && grid[at++]==y);
            assert(grid[at++]==x+8 && grid[at++]==y+8);
            assert(grid[center++]==x+4 && grid[center++]==y+4);
            at+=2;
            center+=4;
        }
    }
}

int main(void) {
    settings();
    catalog();
    background();
    puts("Control settings, catalog and preview plans passed");
}
