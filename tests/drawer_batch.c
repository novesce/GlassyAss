// SPDX-License-Identifier: GPL-3.0-only
#include "control_layout.h"
#include "control_edge.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

// Independently replay the original Java callback order, including skips.
static void meter(void) {
    const int flags[] = {1,4,8,16,32,64,128,2};
    for (int effects=0; effects<256; ++effects) {
        uint32_t ops=control_meter_actions(effects);
        for (int i=0; i<8; ++i) if (effects & flags[i]) {
            assert((int)(ops & 15)==i+1);
            ops >>= 4;
        }
        assert(!ops);
    }
}

static void expect(uint64_t *ops, int op) {
    assert((int)(*ops & 63)==op);
    *ops >>= 6;
}

static void pages(void) {
    for (int initial=0; initial<=1; ++initial)
    for (int bits=0; bits<512; ++bits)
    for (int effects=0; effects<64; ++effects) {
        struct control_pager p={.visible=bits&7, .moved=(bits>>3)&7, .toggled=bits>>6};
        uint64_t ops=control_page_actions(&p,effects,initial);
        if (effects & 32) {
            assert(ops==40);
            continue;
        }
        if (effects & 5) expect(&ops,20);
        if (effects & 4) expect(&ops,24);
        if (effects & 2) {
            int moved=initial ? p.visible : p.moved, toggled=initial ? 7 : p.toggled;
            for (int i=0; i<3; ++i) {
                int bit=1<<i;
                if (moved & bit) expect(&ops,36+i);
                if (toggled & bit) expect(&ops,((p.visible & bit) ? 8 : 12)+i);
            }
            if (toggled & p.visible & 2) expect(&ops,16);
        }
        if (effects & 8) expect(&ops,(effects & 16) ? 32 : 28);
        if (effects & 1) expect(&ops,4);
        assert(!ops);
    }
}

static void presets(void) {
    int32_t words[CC_PRESET_WORDS];
    control_preset_words(words);
    for (int page=0; page<3; ++page) {
        int at=words[139+page];
        assert(at==103+12*page);
        for (int i=0; i<3; ++i) {
            assert(words[at++]==(i==page));
            float alpha=i==page ? 1 : .5f, scale=i==page ? 1.5f : 1;
            assert(!memcmp(words+at++,&alpha,4));
            assert(!memcmp(words+at++,&scale,4));
            assert(words[at++]==(i==page ? 0 : 4));
        }
        assert(words[142+page]==(page==0 ? 195 : page==1 ? 130 : 202));
        assert(words[145+page]==(page==0 ? 12 : 6));
        assert(words[148+page]==(page==0 ? 2 : 1));
        assert(words[151+page]==page);
    }
    assert(words[154]==32 && words[155]==22);
    assert(words[156]==0x40ffffff && (uint32_t)words[157]==0xff007aff);
}

static void edge(void) {
    for (int side=1; side<=4; ++side) for (int n=0; n<=255; ++n) {
        int raw[EDGE_SIZE], box[EDGE_SIZE], rgb[6], color=n*65536+(255-n)*256+(n^53);
        cc_edge(raw,720,1234,side,n,-1,40,11);
        int depth=(n%2)*36;
        if (depth) cc_limit_overlay(raw,side,depth);
        int a=cc_edge_frame(box,-12,41,720,1234,side,n,-1,40,11,n,depth);
        int x=raw[0]-12, y=raw[1]+41, l=raw[7]-12, t=raw[8]+41;
        int expected[]={x,y,x+raw[2],y+raw[3],raw[6],l,t,l+raw[4],t+raw[5]};
        assert(!memcmp(box,expected,sizeof box));
        assert((a&255)==cc_alpha(n) && (a>>8)==cc_alpha(n)/2);
        cc_color_channels(rgb,color);
        assert(rgb[0]==n && rgb[2]==255-n && rgb[4]==(n^53));
        assert((uint32_t)rgb[1]==0xffff0000 && (uint32_t)rgb[3]==0xff00ff00 && (uint32_t)rgb[5]==0xff0000ff);
    }
}

int main(void) {
    edge();
    meter();
    pages();
    presets();
    puts("drawer batches passed");
}
