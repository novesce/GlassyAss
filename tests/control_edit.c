// SPDX-License-Identifier: GPL-3.0-only
#include "control_edit.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>
#include <string.h>

static void editing(void) {
    int32_t data[CONTROL_SLOTS] = {};
    for (int i = 0; i < CONTROL_SLOTS; ++i)
        assert(control_change(data, i, CONTROL_SET, i, i + 20) == i + 1);
    assert(control_change(data, 12, CONTROL_SET, 12, 99) == -1);
    assert(control_change(data, 12, CONTROL_SET, 5, 20) == -1);
    assert(data[5] == 25);
    assert(control_change(data, 12, CONTROL_SET, 5, 99) == 12 && data[5] == 99);
    assert(control_change(data, 12, CONTROL_SWAP, 5, 0) == 12);
    assert(data[0] == 99 && data[5] == 20);
    assert(control_change(data, 12, CONTROL_REMOVE, 0, 0) == 11);
    assert(data[0] == 21 && data[4] == 20 && data[10] == 31);
    assert(control_change(data, 11, CONTROL_SWAP, 0, 11) == -1);
    assert(control_change(data, 11, CONTROL_SET, -1, 0) == -1);
    for (int n = 11; n > 0; --n)
        assert(control_change(data, n, CONTROL_REMOVE, n - 1, 0) == n - 1);
    assert(control_change(data, 0, CONTROL_REMOVE, 0, 0) == -1);
    assert(control_change(data, 0, CONTROL_SET, 0, 0) == 1);
}

static void redraw(void) {
    int32_t original[]={8,1,2}, data[CONTROL_SLOTS]={8,1,2};
    int plan=control_edit_step(data,3,CONTROL_SWAP,0,2,original,3);
    assert(plan==(CONTROL_DIRTY | (5<<4) | 3));
    assert(control_edit_step(data,3,CONTROL_SWAP,0,2,original,3)==((5<<4)|3));
    assert(control_edit_step(data,3,CONTROL_REMOVE,1,0,original,3)==
           (CONTROL_DIRTY | (14<<4) | 2));
    assert(control_edit_step(data,2,CONTROL_SET,2,7,original,3)==
           (CONTROL_DIRTY | (12<<4) | 3));
    assert(control_edit_step(data,3,CONTROL_SET,1,8,original,3)==-1);
    assert(control_edit_page(0,100,56,44)==-1);
    assert(control_edit_page(0,100,55.99f,44)==1);
    assert(control_edit_page(2,100,55,44)==2);
    assert(control_edit_page(1,100,145,44)==0);
}

static void geometry(void) {
    for (int dpi=80; dpi<=960; ++dpi) {
        float density=dpi/160.f;
        int width=dpi%2 ? 1280 : 720, height=2000-width;
        int tap = (int)floor(48*density+.5);
        struct control_edit_grid plan=control_editor_layout(width,height,dpi%3,density);
        struct control_board controls=control_board(&plan,height,tap);
        assert(plan.left>=0 && plan.left+2*plan.large+plan.gap<=width-tap);
        assert(controls.remove==tap && plan.height==plan.add+tap);
        if (width>=7*tap) assert(plan.small>=tap);
        assert(controls.slots[8].y+plan.small+tap<=plan.add);
        assert(controls.slots[4].y>=controls.slots[0].y+plan.small+tap);
    }
    struct control_edit_grid g = control_edit_grid(400, 900, 400, false, 60, 44, 16);
    assert(g.small == 72 && g.large == 160 && g.gap == 16);
    assert(g.left == 32 && g.top == 148 && g.tiles == 500 && g.add == 764 && g.height == 808);
    g = control_edit_grid(400, 650, 400, false, 60, 44, 16);
    assert(g.height <= 650 && g.small < 72);
    g = control_edit_grid(900, 1220, 900, true, 60, 44, 16);
    assert(g.small == 78 && g.large == 174);
    for (int width = 240; width <= 1600; width += 7) {
        g = control_edit_grid(width, width * 2, width, false, 60, 44, 16);
        assert(g.left >= 0 && g.top >= 60 && g.left + 4*g.small + 3*g.gap <= width);
        assert(g.tiles == g.top + 2*(g.large + g.gap));
        assert(g.add == g.tiles + 3*g.small + 2*g.gap + 16);
        struct control_board b = control_board(&g, width*2, 0);
        assert(b.height == (g.height > width*2 ? g.height : width*2));
        assert(b.padding == (int)(g.small*.22f) && b.remove == 0);
        for (int i=0; i<12; ++i) {
            assert(b.slots[i].x == g.left + i%4*(g.small+g.gap));
            assert(b.slots[i].y == g.tiles + i/4*(g.small+g.gap));
        }
    }
}

static void catalog(void) {
    // Empty label, exact duplicates, a surrogate pair, embedded NUL, and
    // adjacent labels whose concatenation would give a false positive.
    uint16_t text[] = {'a','b','c','a','b',0xd83c,0xdf10,0,'a','b','c'};
    int32_t ends[] = {0,3,5,8,11}, matches[5], order[] = {1,4};
    struct control_catalog c = {5,11,ends,text,matches};
    assert(control_filter(c,nullptr,0,order,2)==3);
    assert(matches[0]==0 && matches[1]==2 && matches[2]==3);
    assert(control_filter(c,text,2,order,1)==2 && matches[0]==2 && matches[1]==4);
    assert(control_filter(c,text+2,2,nullptr,0)==0);
    assert(control_filter(c,text+5,3,nullptr,0)==1 && matches[0]==3);
    assert(control_filter(c,text+7,1,nullptr,0)==1 && matches[0]==3);
    assert(control_filter(c,text,3,nullptr,0)==2 && matches[0]==1 && matches[1]==4);
    assert(control_filter(c,text,11,nullptr,0)==0);
    assert(control_filter(c,text,3,order,13)==-1);
    assert(control_filter(c,nullptr,1,nullptr,0)==-1);
    ends[3]=4;
    assert(control_filter(c,text,1,nullptr,0)==-1);
    ends[3]=8;
    ends[4]=12;
    assert(control_packages(c,text,2)==-1);
    assert(control_filter((struct control_catalog){},nullptr,0,nullptr,0)==0);
    int32_t empty[] = {0, 0};
    c = (struct control_catalog){2,0,empty,nullptr,matches};
    assert(control_filter(c,nullptr,0,nullptr,0)==2);
    assert(control_packages(c,text,2)==1 && matches[0]==0);

    // Aa and BB have equal String hashes. Both must survive de-duplication.
    uint16_t packages[] = {'A','a','B','B','A','a','b','b','B','B'};
    int32_t pkg_ends[] = {2,4,6,8,10};
    c = (struct control_catalog){5,10,pkg_ends,packages,matches};
    assert(control_packages(c,packages+6,2)==2 && matches[0]==0 && matches[1]==1);
    assert(control_packages(c,packages,2)==2 && matches[0]==1 && matches[1]==3);
    assert(control_packages(c,packages,1)==3 && matches[0]==0 && matches[1]==1 && matches[2]==3);
}

static void navigation(void) {
    assert(control_navigate(0,CONTROL_PROBE,100,80.01f,1,false)==CONTROL_KEEP);
    assert(control_navigate(0,CONTROL_PROBE,100,80,1,false)==CONTROL_SCROLL_DOWN);
    assert(control_navigate(0,CONTROL_PROBE,100,120,1,false)==CONTROL_SCROLL_UP);
    assert(control_navigate(2,CONTROL_PROBE,100,120,1,false)==CONTROL_CAPTURE);
    assert(control_navigate(1,CONTROL_RELEASE,100,56,1,false)==CONTROL_KEEP);
    assert(control_navigate(1,CONTROL_RELEASE,100,55.99f,1,false)==(CONTROL_FORWARD|2));
    assert(control_navigate(1,CONTROL_RELEASE,100,145,1,false)==CONTROL_BACK);
    assert(control_navigate(0,CONTROL_RELEASE,100,145,1,false)==0);
    assert(control_navigate(2,CONTROL_RELEASE,100,55,1,false)==2);
    // Both thresholds round up from half pixels.
    assert(control_navigate(1,CONTROL_PROBE,0,42.99f,2.125f,false)==CONTROL_KEEP);
    assert(control_navigate(1,CONTROL_PROBE,0,43,2.125f,false)==CONTROL_CAPTURE);
    assert(control_navigate(1,CONTROL_RELEASE,0,94,2.125f,false)==CONTROL_KEEP);
    assert(control_navigate(1,CONTROL_RELEASE,0,94.01f,2.125f,true)==0);
    for (int i=0; i<3; ++i) for (int j=0; j<3; ++j) {
        assert(control_navigate(i,j,0,0,1,true)==j);
        assert(control_navigate(i,j,0,0,1,false)==
               (j | (j>i ? CONTROL_FORWARD : j<i ? CONTROL_BACK : 0)));
    }
}

static void previews(void) {
    struct control_preview p;
    struct control_edit_grid g = {.left=8, .top=35, .small=18, .large=40, .gap=4};
    control_preview(&p,&g,0,0,0,1);
    assert(p.count==27 && p.scale==1);
    const struct control_preview_item *a=p.items;
    assert(a[0].op==PREVIEW_BOX && a[0].right==48 && a[0].bottom==75);
    assert(a[1].value==0xd9ca4d02 && a[2].op==PREVIEW_ICON && a[2].value==0);
    assert(a[2].x==15 && a[2].y==42 && a[2].right==23 && a[2].bottom==50);
    assert(a[4].value==2 && a[6].value==1 && a[8].value==3);
    assert(a[12].op==PREVIEW_TITLE && a[12].value==0 && a[12].size==40*.095f);
    assert(a[20].op==PREVIEW_METER && a[20].clip==111 && a[21].value==12);
    assert(a[22].op==PREVIEW_METER && a[22].clip==103 && a[23].value==13);
    assert(a[26].op==PREVIEW_TEXT && a[26].y==101+18*.72f);
    control_preview(&p,nullptr,1,380,583,1);
    assert(p.count==18 && p.x==40 && p.y==64+(507-300*1.69f)/2 && p.scale==1);
    assert(a[4].op==PREVIEW_ICON && a[4].x==114 && a[4].right==199);
    assert(a[4].y==112 && a[4].bottom==197 && a[4].value==6);
    assert(a[11].value==7 && a[12].value==8 && a[13].value==9);
    assert(a[14].right-a[14].x==16 && a[17].right-a[17].x==20);
    control_preview(&p,nullptr,2,1081,1601,2.625f);
    float available=1601-168-32, w=fminf(1081-210,available/1.41f);
    assert(p.count==30 && p.x==(1081-w)/2 && p.y==168+(available-w*1.41f)/2 && p.scale==w/300);
    for (int i=0; i<6; ++i) {
        int j=i*5;
        assert(a[j].y==i*72 && a[j].bottom==i*72+62 && a[j].size==31);
        assert(a[j+2].op==PREVIEW_ICON && a[j+2].value==(unsigned)i);
        assert(a[j+3].op==PREVIEW_TITLE && a[j+3].value==7u+2*i);
        assert(a[j+4].op==PREVIEW_TEXT && a[j+4].value==8u+2*i);
    }
    control_preview(&p,nullptr,1,80,900,1);
    assert(p.count==0);
    control_preview(&p,nullptr,2,500,76,1);
    assert(p.count==0);
    for (int i=1; i<=2000; ++i) {
        g=control_edit_grid(i,2*i,i,i%2,60,44,16);
        control_preview(&p,&g,0,i,2*i,1);
        float s=g.small, b=g.large, x=g.left, d=b*.37f*.52f;
        float left=x+b*.28f-d/2;
        assert(a[2].x==floor((double)left+.5) && a[2].right==a[2].x+floor((double)d+.5));
        assert(a[20].x==x+2*(s+g.gap) && a[20].clip==g.top+(b+g.gap)+b*(1-.2f));
    }
}

int main(void) {
    navigation();
    previews();
    editing();
    redraw();
    geometry();
    catalog();
    puts("control_edit tests passed");
}
