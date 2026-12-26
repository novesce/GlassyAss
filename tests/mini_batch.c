// SPDX-License-Identifier: GPL-3.0-only
#include "gallery.h"
#include "weather_plan.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void keypad(void) {
    for (int width=0;width<2500;width+=13) {
        int boxes[MINI_BOXES][4]={}, plan[KEYPAD_BINDINGS];
        keypad_layout(width,2500-width,2.625f,boxes);
        keypad_bind(boxes,plan);
        for (int i=0;i<MINI_BOXES;i++) {
            int *rect=plan+2*MINI_BOXES+4*i;
            for (int k=0;k<2;k++) {
                int span=boxes[i][k+2];
                assert(plan[i*2+k]==(0x40000000|(span&0x3fffffff)));
                assert(rect[k]==boxes[i][k] && rect[k+2]==rect[k]+span);
            }
        }
    }
}

static void navigation(void) {
    for (int mode=0;mode<=3;mode++) for (int request=0;request<=5;request++)
    for (int loaded=0;loaded<=1;loaded++) for (int empty=0;empty<=1;empty++)
    for (int n=0;n<=10;n++) {
        int out[BROWSE_FIELDS];
        int page=gallery_browse(mode,request,loaded,empty,5,n,out);
        int expected=!loaded ? (request==4?-1:-2) : request==4 ? (mode==0?-1:mode==2?1:0)
                     : request==5 ? (empty?0:3) : request;
        assert(page==expected);
        if (page<0) continue;
        int first=mode==page?5:0;
        assert(out[BROWSE_FIRST]==first && out[BROWSE_CLEAR]==(page!=3));
        assert(out[BROWSE_COLLECTIONS]==(page==1 || page==2));
        assert(out[BROWSE_LIBRARY]==(page==0 || page==3));
        assert(out[BROWSE_SINGLE]==(n==1));
        assert(out[BROWSE_SELECTION]==(first<n?first:n-1));
    }
    for (int sdk=26;sdk<=36;sdk++) {
        int plan[GALLERY_SCREEN];
        gallery_screen(2.625f,sdk,plan);
        assert(plan[GALLERY_SELECTABLE]==(sdk>=34) && plan[GALLERY_INSETS]==(sdk>=30));
        assert(plan[GALLERY_HIDDEN]==4 && plan[GALLERY_SHOWN]==0);
        assert(plan[GALLERY_IMMERSIVE]==4102 && plan[GALLERY_BARS]==0);
    }
}

static void gestures(void) {
    float state[PHOTO_STATE]={}, reference[PHOTO_STATE]={};
    for (int dx=-90;dx<=90;dx++) {
        int events[]={0,1,3,6,4,5,7,2};
        for (unsigned i=0;i<sizeof events/sizeof *events;i++) {
            int action=events[i], x=action==3?dx:0;
            int step=gallery_event(reference,action,x,20,48,321,459);
            int result=gallery_gesture(state,action,x,20,48,321,459,7);
            assert(result==(action>=4 && action<=6?-2:step?7+step:-1));
            assert(!memcmp(state,reference,sizeof state));
        }
    }
}

int main(void) {
    keypad();
    navigation();
    gestures();
    for (int plan=0;plan<256;plan++) {
        uint8_t flags[TASK_FLAGS];
        int action=mini_transition(plan,flags);
        assert(action==(!plan?0:plan&64?64:plan&128?128:plan&32?32:1));
        for (int j=0;j<4;j++) assert(flags[j]==((plan&(2<<j))!=0));
        assert(flags[TASK_REOPEN]==((plan&160)!=0));
    }
    int sizes[WEATHER_LAYOUT];
    assert(weather_layout(2.625f,sizes));
    for (int i=0;i<10;i++) {
        int *row=sizes+237+6*i;
        assert(row[0]==28+i && row[1]==127+5*i);
        assert(row[2]==63+i && row[3]==73+i);
        assert(row[4]==4+2*i && row[5]==5+2*i);
    }
    puts("Mini view bindings, navigation, gestures and task actions passed");
}
