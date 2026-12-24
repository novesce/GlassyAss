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
int main(void) {
    geometry();
    gestures();
    puts("control layout tests passed");
}
