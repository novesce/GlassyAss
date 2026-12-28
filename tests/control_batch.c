// SPDX-License-Identifier: GPL-3.0-only
#include "control_layout.h"
#include "control_edit.h"
#include "control_edge.h"
#include "control_settings.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void artwork(void) {
    struct control_art packed;
    int bytes = control_art(&packed);
    float raw[CV_CAPACITY];
    int n = control_vectors(raw);
    assert(bytes > 0 && bytes + 4*CV_TABLE < 4*n);
    const int path[] = {0,2,2,6,4,0,3,5};
    const int draw[] = {0,0,1,4,3,5,4,6,6,1,1,0,0,1,0,0,0,0};
    int i = CV_PATHS, j = 0;
    int paths = (int)raw[i++];
    assert(packed.code[j++] == paths);
    for (int id=-paths; id<CV_SYMBOLS; ++id) {
        if (id >= 0) assert(raw[id] == i && packed.table[CV_VALUES+id] == j);
        for (;;) {
            int op = (int)raw[i++];
            assert(j < bytes && packed.code[j++] == op);
            if (!op) break;
            int args = id < 0 ? path[op] : draw[op];
            if (id >= 0 && op == CV_PATH) {
                assert(packed.code[j++] == raw[i++]);
                continue;
            }
            for (int k=0; k<args; ++k) {
                int index = packed.code[j++];
                assert(index >= 0 && !memcmp(&packed.table[index],&raw[i++],4));
            }
            if (id < 0 ? op == CP_BOX : op == CV_BOX) {
                assert(packed.code[j] == packed.code[j-1]);
                ++j;
            }
            if (id >= 0 && (op == CV_ARC || op == CV_WEDGE))
                assert(packed.code[j++] == (op == CV_WEDGE));
        }
    }
    assert(i == n && j == bytes);
    for (int level=-1; level<=101; ++level) {
        int speaker = level<0 ? 46 : !level ? 41 : level<=33 ? 42 : level<45 ? 43 : level<=66 ? 44 : 45;
        assert(packed.table[CV_SOUND+1+level] == packed.table[CV_VALUES+speaker]);
        if (level<0 || level>100) continue;
        assert(packed.table[CV_LIGHT+level] == 4.6f-.04f*level);
        assert(packed.table[CV_BATTERY+level] == 3+15*level/100.f);
    }
    printf("Control glyph payload %d -> %d bytes\n",4*n,bytes+4*CV_TABLE);
}

static void previews(void) {
    const int limits[] = {195+3*12,130+3*6,202+3*6};
    for (int width=1; width<2000; width+=13) {
        struct control_edit_grid g = control_edit_grid(width,width*2,width,false,60,44,16);
        for (int page=0; page<3; ++page) {
            struct control_preview p;
            control_preview(&p,&g,page,width,width*2,2.625f);
            int32_t src[PREVIEW_WORDS], dst[PREVIEW_WORDS];
            int n = control_preview_words(src,&p,page);
            int end = control_preview_pack(dst,&p,page);
            assert(end <= limits[page] && !memcmp(src,dst,12));
            int j=4, icon=dst[3], count=0;
            for (int i=4; i<n; i+=8) {
                int op = src[i];
                assert(dst[j++] == op);
                if (op == PREVIEW_ICON) {
                    assert(dst[icon++] == src[i+1] && dst[icon++] == src[i+6]);
                    assert(!memcmp(dst+icon,src+i+2,16));
                    icon+=4;
                    float pose[]={(src[i+2]+src[i+4])*.5f,(src[i+3]+src[i+5])*.5f,
                                  (src[i+4]-src[i+2])/24.f};
                    assert(!memcmp(dst+icon,pose,sizeof pose));
                    icon+=3;
                    ++count;
                } else if (op == PREVIEW_TITLE || op == PREVIEW_TEXT) {
                    assert(dst[j++] == src[i+1] && dst[j++] == src[i+7] && dst[j++] == src[i+6]);
                    assert(dst[j++] == src[i+2] && dst[j++] == src[i+3]);
                } else {
                    int len = op == PREVIEW_BOX ? 6 : 7;
                    assert(!memcmp(dst+j,src+i+1,4*len));
                    j+=len;
                }
            }
            assert(count <= (page ? 6 : 12) && j == dst[3] && icon == end);
        }
    }
}

static void layouts(void) {
    int32_t out[CC_LAYOUT_WORDS];
    for (int n=0; n<=12; ++n) for (int w=64; w<=2000; w+=37) {
        struct control_grid g = control_grid(w,970,w%2,n);
        struct control_parts p = control_parts(&g);
        struct control_details d = control_details(&g,&p);
        int end = control_panel_layout(out,w,970,w%2,n);
        assert(!memcmp(out,&p,sizeof p) && !memcmp(out+84,&d,sizeof d));
        for (int i=0; i<4; ++i) {
            assert(d.bar[i].bottom==d.bars_h && d.bar[i].radius==2);
        }
        for (int expanded=0; expanded<=1; ++expanded) {
            int at=expanded ? 237 : 127;
            int width=expanded ? p.meter_w : g.small;
            int height=expanded ? p.meter_h : control_rect(&g,CC_LIGHT).h;
            assert(out[at+7]==width && out[at+8]==height);
            int side=out[at+2]-out[at], other=out[at+3]-out[at+1];
            float pose[]={(out[at]+out[at+2])*.5f,(out[at+1]+out[at+3])*.5f,
                          (side<other ? side : other)/24.f};
            assert(!memcmp(out+at+4,pose,sizeof pose));
            for (int level=0; level<=100; ++level)
                assert(out[at+9+level]==(int)((1-level/100.f)*height));
        }
        int j = CC_EXTENT;
        assert(out[j++] == g.extent);
        for (int i=0; i<CC_SHORTCUT+n; ++i,j+=4) {
            struct control_rect r = control_rect(&g,i);
            assert(!memcmp(out+j,&r,sizeof r));
        }
        assert(j == end);
    }
}

static void settings(void) {
    for (int k=1; k<=64; ++k) {
        float d = k/13.f;
        struct cc_diagrams plan = cc_diagrams(d);
        float expected[] = {9*d,9*d,2*d,2*d,2*d,2*d,7*d,7*d,
            3*d,15*d,7*d,39*d,2*d,2*d,21*d,3*d,37*d,7*d,2*d,2*d,
            21*d,65*d,37*d,69*d,2*d,2*d,33*d,15*d,37*d,39*d,2*d,2*d};
        assert(!memcmp(&plan,expected,sizeof expected));
        for (int dark=0; dark<2; ++dark) {
            int diagram[CC_DIAGRAM_WORDS];
            cc_diagram_words(diagram,d,dark);
            int w=(int)(40*d+.5f), h=(int)(72*d+.5f);
            assert(diagram[4]==w && diagram[5]==h);
            assert((uint32_t)diagram[2]==(dark ? 0xff0a84ff : 0xff007aff));
            int sides[]={3,1,2,4};
            float frames[]={0,0,w,h,9*d,9*d,2*d,2*d,w-2*d,h-2*d,7*d,7*d};
            assert(!memcmp(diagram+6,sides,sizeof sides));
            assert(!memcmp(diagram+10,frames,sizeof frames));
            assert(!memcmp(diagram+22,plan.grip,sizeof plan.grip));
            int32_t style[CONTROL_STYLE_WORDS];
            control_style_words(style,d,1081,dark,0);
            for (int i=0; i<10; ++i) {
                int side=i==0 ? w : i==1 ? style[15] : i==2 ? 43 : style[14];
                float t[]={side/30.f,i==0 ? -1.f : 1.f,i==1 ? -1.f : 1.f,15.f};
                assert(!memcmp(style+60+4*i,t,sizeof t));
            }
        }
        for (int mask=0; mask<16; ++mask) {
            int32_t rows[4][7] = {};
            bool dark = k%2;
            struct control_style s = control_style(d,800,dark,123);
            assert(s.back == 123 && s.next == (int)0xff8b8b8b);
            assert(s.accent == (int)(dark ? 0xff0a84ff : 0xff007aff));
            struct control_slide a = {60,26,1,0,.75f,k/64.f};
            struct control_switch frame = control_switch_frame(60,26,d,dark,true,.75f,false,a.fraction);
            for (int i=0; i<4; ++i) {
                rows[i][0] = mask>>i & 1;
                memcpy(rows[i]+1,&a,sizeof a);
            }
            control_switch_rows(*rows,4,d,dark);
            for (int i=0; i<4; ++i) {
                assert(!rows[i][0]);
                assert(!memcmp(rows[i]+1,mask & (1<<i) ? (void *)&frame : (void *)&a,sizeof a));
            }
        }
    }
}

int main(void) {
    artwork();
    previews();
    layouts();
    settings();
    puts("control batch tests passed");
}
