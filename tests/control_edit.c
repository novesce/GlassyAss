// SPDX-License-Identifier: GPL-3.0-only
#include "control_edit.h"
#include <assert.h>
#include <stdio.h>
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
        struct control_board b = control_board(&g, width*2);
        assert(b.height == (g.height > width*2 ? g.height : width*2));
        assert(b.padding == (int)(g.small*.22f) && b.remove == (int)(g.small*.35f));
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

int main(void) {
    editing();
    redraw();
    geometry();
    catalog();
    puts("control_edit tests passed");
}
