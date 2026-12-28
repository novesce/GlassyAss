// SPDX-License-Identifier: GPL-3.0-only
#include "control_layout.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static void check(int width, int height, bool tablet, int count) {
    struct control_grid g=control_grid(width,height,tablet,count);
    for (int i=CC_STATUS;i<CC_SHORTCUT+count;i++) {
        struct control_rect r=control_rect(&g,i);
        assert(r.x>=0 && r.y>=0 && r.w>0 && r.h>0);
        assert(r.x+r.w<=g.extent && r.y+r.h<=height);
        for (int j=CC_STATUS;j<i;j++) {
            struct control_rect a=control_rect(&g,j);
            assert(a.x+a.w<=r.x || a.y+a.h<=r.y || r.x+r.w<=a.x || r.y+r.h<=a.y);
        }
    }
}
static void geometry(void) {
    struct control_grid g=control_grid(1000,2200,false,9);
    assert(g.base==1000 && g.gap==40 && g.small==180 && g.big==400);
    struct control_rect r=control_rect(&g,CC_NETWORK);
    assert(r.x==80 && r.y==350);
    r=control_rect(&g,CC_LIGHT);
    assert(r.x==520 && r.y==790 && r.h==400);
    r=control_rect(&g,CC_SHORTCUT+8);
    assert(r.x==80 && r.y==1670);
    assert(control_grid(1600,2400,true,12).base==800);
    for(int n=0;n<=12;n++){
        check(1080,2340,false,n);
        check(720,940,false,n);
        check(2200,1080,false,n);
        check(1280,800,true,n);
        check(800,1280,true,n);
        for(int i=300;i<=420;i++) check(i,2*i,false,n);
    }
}
static void gestures(void) {
    struct control_motion m=control_drag(0,-700,1000);
    assert(m.page==.7f && !m.pull);
    assert(control_snap(m.page,0,-700,0,1000,2).page==1);
    assert(control_snap(.55f,0,-550,0,1000,2).page==0);
    assert(control_snap(.55f,1,450,0,1000,2).page==1);
    assert(control_snap(.1f,0,-50,-1000,1000,2).page==0);
    assert(control_snap(.1f,0,-51,-800,1000,2).page==0);
    assert(control_snap(.1f,0,-51,-801,1000,2).page==1);
    assert(control_snap(1.5f,1,-500,-5000,1000,2).ms==400);
    assert(control_snap(1.5f,1,-500,-1000,1000,2).ms==600);
    m=control_drag(0,150,1000);
    assert(!m.page && fabsf(m.pull-50)<.001f);
    m=control_drag(2,-150,1000);
    assert(m.page==2 && fabsf(m.pull+50)<.001f);
    assert(control_level(34,0,400)==34 && control_level(34,-40,400)==44);
    assert(control_level(50,1,400)==49 && control_level(75,-200,400)==100);
    assert(control_level(20,100,400)==0);
    assert(control_timeout(19)==15 && control_timeout(20)==30);
    assert(control_timeout(39)==30 && control_timeout(40)==60);
    assert(control_timeout(650)==1800);
}
static void parts(void) {
    // Pixel-for-pixel inner layout, including the independent truncations
    // in the timeout label, compact radio cluster and expanded title.
    const int order[] = {0,2,1,3,5,4};
    const uint32_t colors[] = {0xd9ca4d02,0xd90020d3,0xd9237d12,0xd90020d3,0xd9237d12,0xd90020d3};
    for (int w=241; w<=1601; w+=3) for (int mode=0; mode<4; ++mode) {
        int h = mode&1 ? w/2 : 2*w;
        struct control_grid g=control_grid(w,h,mode&2,w%13);
        struct control_parts p=control_parts(&g);
        int b=g.base, m=b*32/1000, d=b*128/1000, gap=b/25, side=b*14/100;
        struct control_details details=control_details(&g,&p);
        assert(details.status_pad==b/80 && details.bars_w==b*44/1000 && details.bars_h==b*28/1000);
        assert(details.wifi==b/23 && details.lock==b/27 && details.cell==b/14 && details.pct_pad==b/90);
        assert(details.art_size==p.cover/2 && details.keys_h==b/5 && details.volume_h==b/10);
        assert(details.track==b*4.2f/100 && details.connection==b*3.75f/100 && details.clock==b*2.6f/100);
        for(int i=0;i<4;i++) {
            float pitch=details.bars_w/4.f;
            assert(details.bar[i].left==i*pitch && details.bar[i].top==details.bars_h*(3-i)*.23f);
            assert(details.bar[i].right==i*pitch+.77f*pitch);
        }
        for(int large=0;large<=1;large++) {
            const struct control_gauge *a=large ? &details.expanded : &details.normal;
            int width=large ? p.meter_w : g.small;
            int height=large ? p.meter_h : control_rect(&g,CC_AUDIO).h;
            assert(a->left==width/4 && a->right==width-width/4);
            assert(a->top==height-width/5-width/2 && a->bottom==height-width/5);
            for(int n=0;n<=100;n++) assert(a->fill[n]==(int)((1-n/100.f)*height));
        }
        assert(p.wide==(w>h) && p.gap==gap && p.button_pad==b/20 && p.app_pad==b*24/1000);
        assert(p.time_value.x==m && p.time_value.y==(g.small-d)/2);
        assert(p.time_value.w==d && p.time_value.h==d);
        assert(p.time_label.x==d+m+m/2 && p.time_label.w==g.big-d-2*m-m/2);
        assert(!p.time_label.y && p.time_label.h==g.small);
        assert(p.track.y==b*12/100 && p.track.w==g.big && p.track.h==b*6/100);
        assert(p.keys.y==g.big-gap-side && p.keys.w==g.big && p.keys.h==side);
        int size=b<h/2?b:h/2;
        assert(p.meter_w==size/3 && p.meter_h==size);
        assert(p.settings.x==(w-size/2)/2 && p.settings.y==(h+size)/2+gap);
        assert(p.settings.w==size/2 && p.settings.h==size/7);
        assert(p.cover==b*70/100 && p.card_pad==b*6/100 && p.card_width==p.cover+2*p.card_pad);
        assert(p.key_large==b*8/100 && p.key_small==b*6/100);
        assert(p.list_width==b*82/100 && p.row_gap==b/24 && p.radio_side==b*12/100);
        assert(p.row_pad==b/30 && p.line_pad==p.row_pad/2);
        for(int j=0;j<6;j++){
            struct control_radio r=p.radio[j];
            int a=j<3?side:(side-gap/8)/2;
            assert(r.id==order[j] && r.side==a && r.pad==(j<3?gap:gap/4));
            assert(r.interactive==(j<3) && p.detail_color[j]==colors[j]);
            assert(r.color==(r.id==5?0xd9237d12:colors[r.id]));
            assert(r.x==gap+(j<3?j%2:1)*(gap+side)+(j==4?side-a:0));
            assert(r.y==gap+(j<2?0:gap+side)+(j==5?side-a:0));
        }
    }
}

static void refresh(void) {
    struct control_sample s={};
    int dirty=control_refresh(&s,3,14,39999,7,15,true,-1,0);
    assert(dirty==(3|CC_BATTERY|CC_DELAY|CC_PLAYING|CC_ELAPSED|CC_REMAINING|CC_HIDE_CLOCK));
    assert(s.volume==46 && s.timeout==30 && s.elapsed==-1 && s.remaining==-1);
    assert(!control_refresh(&s,3,14,30000,7,15,true,-1,0));
    dirty=control_refresh(&s,-1,0,0,0,0,true,1201,5000);
    assert(dirty==(CC_PROGRESS|CC_ELAPSED|CC_REMAINING|CC_HIDE_CLOCK));
    assert(s.active==3 && s.volume==46 && s.battery==14 && s.timeout==30);
    assert(s.progress==2402 && s.elapsed==1 && s.remaining==3);
    assert(control_refresh(&s,1,15,40000,0,0,true,1300,5000)==
           (2|CC_BATTERY|CC_DELAY|CC_PROGRESS));
    assert(s.timeout==60 && !s.volume);
    assert(control_refresh(&s,-1,0,0,0,0,false,1300,0)==
           (CC_PLAYING|CC_PROGRESS|CC_REMAINING));
    assert(s.remaining==-2 && s.elapsed==1 && !s.progress);
}

static void meters(void) {
    struct control_meter m;
    const int release=METER_CLEAR|METER_RELEASE;
    for(int sound=0;sound<=1;sound++) {
        for(int expanded=0;expanded<=1;expanded++) {
            int down=METER_PRESS|(expanded?0:METER_WAIT);
            assert(control_meter_step(&m,METER_DOWN,100,50,200,8,false,sound,expanded)==down);
            assert(!control_meter_step(&m,METER_MOVE,108,50,200,8,true,sound,expanded));
            assert(control_meter_step(&m,METER_UP,108,50,200,8,true,sound,expanded)==(release|METER_CLICK));
            assert(control_meter_step(&m,METER_DOWN,100,50,200,8,false,sound,expanded)==down);
            int move=METER_SET|(sound?0:METER_APPLY);
            assert(control_meter_step(&m,METER_MOVE,91,50,200,8,true,sound,expanded)==(METER_CLEAR|move));
            assert(m.level==54 && m.moving);
            assert(!control_meter_step(&m,METER_HOLD,0,54,200,8,true,sound,expanded));
            assert(!control_meter_step(&m,METER_MOVE,91,54,200,8,true,sound,expanded));
            // Slop is only applied before capture. Distances remain relative to DOWN.
            assert(control_meter_step(&m,METER_MOVE,101,54,200,8,true,sound,expanded)==move);
            assert(m.level==49);
            assert(control_meter_step(&m,METER_MOVE,300,49,200,8,true,sound,expanded)==move);
            assert(!m.level);
            assert(control_meter_step(&m,METER_UP,300,0,200,8,true,sound,expanded)==
                   (release|(sound?METER_APPLY:0)));
        }
    }
    // A drag that rounds to the initial level still suppresses the tap.
    control_meter_step(&m,METER_DOWN,100,100,200,8,false,true,false);
    assert(control_meter_step(&m,METER_MOVE,85,100,200,8,true,true,false)==METER_CLEAR);
    assert(control_meter_step(&m,METER_POINTER,0,100,200,8,true,true,false)==release);
    assert(!control_meter_step(&m,METER_MOVE,130,100,200,8,false,true,false));
    assert(control_meter_step(&m,METER_CANCEL,0,100,200,8,false,true,false)==release);
    control_meter_step(&m,METER_DOWN,100,100,200,8,false,true,false);
    assert(control_meter_step(&m,METER_HOLD,0,100,200,8,true,true,false)==METER_LONG);
    assert(control_meter_step(&m,METER_UP,100,100,200,8,false,true,false)==release);
}
static void frame(const struct control_pager *p, float page, float pull, int visible) {
    assert(fabsf(p->page - page) < 1e-6f && fabsf(p->pull - pull) < .001f);
    assert(p->visible == visible);
    for (int i = 0; i < 3; ++i)
        assert(fabsf(p->shift[i] - ((i - page) * p->height + pull)) < .001f);
}

static void pager(void) {
    struct control_pager p;
    const int grab = CC_CAPTURE | CC_DISPLAY, instant = CC_SELECT | CC_DISPLAY;
    const int animate = CC_SELECT | CC_ANIMATE, spring = animate | CC_SPRING;
    control_pager_init(&p, 1000, 2000, 10, 2);
    frame(&p, 0, 0, 1);
    assert(!p.tracking && !p.selected);
    assert(!control_pager_step(&p, CC_MOVE, 0, 300, 0, false));
    assert(!control_pager_step(&p, CC_DOWN, 400, 1500, 0, false));
    assert(p.tracking && !p.dismiss);
    assert(!control_pager_step(&p, CC_PROBE, 400, 1490, 0, false)); // exact slop
    assert(p.tracking);
    assert(!control_pager_step(&p, CC_PROBE, 411, 1478, 0, false)); // 2:1 is still diagonal
    assert(!p.tracking);
    assert(!control_pager_step(&p, CC_PROBE, 410, 1200, 0, false));
    control_pager_step(&p, CC_DOWN, 400, 1500, 0, false);
    assert(control_pager_step(&p, CC_PROBE, 410, 1240, 0, false) == grab);
    frame(&p, .25f, 0, 3);
    assert(p.moved==3 && p.toggled==2);
    control_pager_step(&p,CC_MOVE,410,1240,0,false);
    assert(!p.moved && !p.toggled);
    assert(control_pager_step(&p, CC_MOVE, 410, 740, 0, false) == CC_DISPLAY);
    frame(&p, .75f, 0, 3);
    assert(control_pager_step(&p, CC_UP, 410, 740, 0, false) == animate);
    assert(p.selected == 1 && p.ms == 125 && !p.tracking);
    assert(control_pager_step(&p, CC_FRAME, .5f, 0, 0, false) == CC_DISPLAY);
    frame(&p, .963f, 0, 3); // 750 + 250px critical step at half time

    // Interrupt an in-flight animation. Use the current fraction for the
    // next drag, but keep the previous target for cancel and accessibility.
    control_pager_step(&p, CC_DOWN, 300, 500, 0, false);
    assert(control_pager_step(&p, CC_PROBE, 300, 260, 0, false) == grab);
    frame(&p, 1.193f, 0, 6);
    assert(control_pager_step(&p, CC_CANCEL, 0, 0, 0, false) == animate);
    assert(p.ms == 119 && p.selected == 1 && !p.tracking);
    control_pager_step(&p, CC_FRAME, 1, 0, 0, false);
    frame(&p, 1, 0, 2);
    assert(control_pager_step(&p, CC_GO, 0, 0, 1, false) == instant);
    assert(control_pager_step(&p, CC_GO, 0, 0, 2, true) == instant);
    frame(&p, 2, 0, 4);
    assert(!control_pager_step(&p, CC_GO, 0, 0, 3, false));
    assert(control_pager_step(&p, CC_GO, 0, 0, 0, false) == animate);
    assert(p.ms == 300);
    for (int k = 0; k <= 100; ++k) {
        float t = k / 100.f;
        control_pager_step(&p, CC_FRAME, t, 0, 0, false);
        double z = 6.6*t;
        double rest = (1+z)*exp(-z), end = 7.6*exp(-6.6);
        int pixel = (int)lround(2000*(rest-end)/(1-end));
        int mask = (pixel < 1000) | ((pixel > 0 && pixel < 2000) << 1) | ((pixel > 1000) << 2);
        frame(&p, pixel / 1000.f, 0, mask);
    }
    // Overscroll uses spring duration and preserves signed translation.
    control_pager_step(&p, CC_DOWN, 0, 500, 0, false);
    assert(control_pager_step(&p, CC_PROBE, 0, 1560, 0, false) == grab);
    frame(&p, 0, 350, 1);
    assert(control_pager_step(&p, CC_CANCEL, 0, 0, 0, false) == spring);
    assert(p.ms == 365);
    control_pager_step(&p, CC_FRAME, .75f, 0, 0, false);
    frame(&p, 0, 87.5f, 1);
    control_pager_step(&p, CC_FRAME, 1, 0, 0, false);
    frame(&p, 0, 0, 1);
    control_pager_step(&p, CC_DOWN, 0, 100, 0, false);
    control_pager_step(&p, CC_PROBE, 0, 2510, 0, false);
    assert(control_pager_step(&p, CC_UP, 0, 2510, 0, false) == spring);
    assert(p.ms == 730);
}

static void dismissal(void) {
    struct control_pager p;
    control_pager_init(&p, 2000, 1000, 8, 2);
    control_pager_step(&p, CC_DOWN, 0, 936, 0, false);
    assert(!p.dismiss && !control_pager_step(&p, CC_PROBE, 0, 700, 0, false));
    assert(p.tracking); // ordinary landscape scroll stays with the child
    assert(!control_pager_step(&p, CC_ABANDON, 0, 0, 0, false));
    assert(!p.tracking && !control_pager_step(&p, CC_UP, 0, 0, -4000, false));
    control_pager_step(&p, CC_DOWN, 0, 950, 0, false);
    assert(!control_pager_step(&p, CC_PROBE, 0, 970, 0, false));
    assert(!p.dismiss && !control_pager_step(&p, CC_PROBE, 0, 700, 0, false));
    for (int i = 0; i < 3; ++i) {
        control_pager_init(&p, 2000, 1000, 8, 2);
        control_pager_step(&p, CC_DOWN, 0, 950, 0, false);
        assert(control_pager_step(&p, CC_PROBE, 0, 882, 0, false) == (CC_CAPTURE | CC_DISPLAY));
        frame(&p, 0, -20, 1);
        control_pager_step(&p, CC_MOVE, 0, 960, 0, false);
        frame(&p, 0, 0, 1);
        control_pager_step(&p, CC_MOVE, 0, 822, 0, false);
        frame(&p, 0, -40, 1);
        int action = control_pager_step(&p, CC_UP, 0, i == 1 ? 821 : 822, i == 2 ? -801 : -800, false);
        assert(!p.tracking);
        if (i) assert(action == CC_DISMISS);
        else assert(action == (CC_SELECT | CC_ANIMATE | CC_SPRING) && p.ms == 150);
    }
}

static void widgets(void) {
    struct zero_screen s = {.width = 1080, .height = 2200, .pitch = 250, .row = 290, .icon = 160,
                            .inset = 81, .smallest_dp = 360, .width_dp = 360, .density = 3, .columns = 2};
    struct zero_layout z = zero_layout(s);
    assert(z.icon == 160 && z.pad == 45 && z.button_w == 198 && z.button_h == 82);
    assert(z.top == 61 && z.edit_top == 106 && z.columns == 2);
    assert(z.tail == 63 && z.alpha == 89 && z.text == 48);
    assert(z.height == 580 && z.inner_height == 490 && z.remove == 64 && z.margin == 13);
    assert(z.clock == 160 * .68f && z.radius == 160 * .474f);
    assert(z.two.width == 500 && z.two.inner == 410 && z.two.tile_width == 205);
    assert(z.four.width == 1000 && z.four.inner == 910 && z.four.tile_width == 227);
    assert(z.four.tile_height == 245 && !z.four.offsets[0].top && z.four.offsets[4].top == 245);

    s = (struct zero_screen){.fallback_width = 801, .density = 1.125f, .columns = -1, .landscape = true};
    z = zero_layout(s);
    assert(z.columns == 4 && z.icon == 65 && z.height == 400 && z.pad == 67);
    assert(z.button_h == 40 && z.button_w == 96 && z.top == 63 && z.alpha == 204);
    assert(z.four.tile_width == 166 && z.four.offsets[7].top == 133);
    assert(z.four.offsets[3].top == 33 && z.four.tile_height == 100);
    assert(z.four.count == 8 && z.two.count == 4);
    for (int i = 0; i < 8; ++i) {
        assert(z.four.offsets[i].start == i % 4 * 166);
        assert(z.four.offsets[i].top == (i < 4 ? 33 : 133));
    }
    assert(z.two.offsets[3].start == 133 && z.two.offsets[3].top == 133);
    s.width_dp = 600;
    s.landscape = false;
    s.columns = 0;
    z = zero_layout(s);
    assert(!z.columns && z.button_w == 88 && z.button_h == 32);
    s.smallest_dp = 500;
    s.width_dp = 599;
    s.columns = 4;
    s.height = 400;
    s.row = 32;
    s.icon = 64;
    s.inset = 200;
    z = zero_layout(s);
    assert(z.button_w == 44 && z.button_h == 16 && z.top == 23 && z.columns == 4);
    assert(z.icon == 32 && z.pad == 84 && z.text == 16 * .63f);
    s.width = 2;
    z = zero_layout(s);
    assert(z.icon == 1 && z.four.width == 4 && !z.button_h && !z.button_w);
}

static void playback(void) {
    assert(control_position(-1,100,200,1,300)==-1);
    assert(control_position(97,0,5000,1,0)==97);
    assert(control_position(100,10,20,.75f,0)==107);
    assert(control_position(100,10,20,-.75f,0)==93);
    assert(control_position(100,10,20,-20,0)==0);
    assert(control_position(100,10,20,2,107)==107);
    assert(control_position(100,20,10,2,0)==100);
    assert(control_position(0,1,16777218,1,0)==16777216); // long -> float before multiply
    assert(control_position(1,1,10,NAN,0)==1);
    assert(control_position(1,1,10,INFINITY,0)==0);
    assert(control_position(0,1,10,INFINITY,0)==INT64_MAX);
    assert(control_position(10,1,10,-INFINITY,0)==0);
    assert(control_position(INT64_MAX-5,1000,1006,1,0)==0);
}

static void vectors(void) {
    float v[CV_CAPACITY];
    int n=control_vectors(v);
    assert(n>CV_PATHS && n<=CV_CAPACITY);
    int i=CV_PATHS;
    const int verbs[]={0,2,2,6,4,0,3,5};
    const int args[]={0,0,1,4,3,5,4,6,6,1,1,0,0,1,0,0,0,0};
    int paths=(int)v[i++], holes=0;
    assert(paths==12);
    for (int p=0; p<paths; p++) {
        assert(i<n && (v[i]==CP_MOVE || v[i]==CP_BOX));
        while (i<n && v[i]!=CP_END) {
            int op=(int)v[i++];
            assert(op>=CP_MOVE && op<=CP_BOX);
            holes+=op==CP_HOLE;
            i+=verbs[op];
        }
        assert(i<n);
        i++;
    }
    assert(holes==2);
    int arcs[CV_SYMBOLS]={}, rays=0, teeth=0, charge=0;
    unsigned used=0;
    for (int id=0; id<CV_SYMBOLS; id++) {
        assert(v[id]==i);
        while (i<n && v[i]!=CV_END) {
            int op=(int)v[i++];
            assert(op>=CV_FILL && op<=CV_ACCENT && i+args[op]<n);
            if (op==CV_PATH) {
                assert(v[i]>=0 && v[i]<paths);
                used |= 1u<<(int)v[i];
            }
            if (op==CV_ARC) arcs[id]++;
            if (op==CV_RAY) { assert(id==16); rays++; }
            if (op==CV_CHARGE) { assert(id==23); charge++; }
            if (op==CV_ROTATE && id==28) { assert(v[i]==36); teeth++; }
            i+=args[op];
        }
        assert(i<n);
        i++;
    }
    assert(i==n && used==(1u<<paths)-1);
    assert(rays==8 && teeth==10 && charge==1 && arcs[4]==4 && arcs[5]==3);
    for (int level=0; level<=100; level++) {
        int j=CV_SYMBOLS+3*level;
        assert(v[j]==4.6f-.04f*level && v[j+1]==3+15*level/100.f);
        int index=CV_VOLUME;
        while (index<CV_SYMBOLS && v[index]!=v[j+2]) index++;
        assert(index<CV_SYMBOLS);
        int start=(int)v[index];
        assert(v[start]==CV_TRANSLATE && v[start+1]==(level==0 ? 4 : level<45 ? 2 : 0));
        assert(arcs[index]==(level>0)+(level>33)+(level>66));
    }
}

int main(void) {
    playback();
    vectors();
    geometry();
    parts();
    refresh();
    meters();
    gestures();
    pager();
    dismissal();
    widgets();
    puts("control layout tests passed");
}
