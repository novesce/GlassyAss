// SPDX-License-Identifier: GPL-3.0-only
#include "look.h"
#include "prefsmodel.h"
#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <string.h>

static void mixing(void) {
    static constexpr unsigned group[LK_COUNT]={
        [LK_SIZE ... LK_ICON_MODE]=LK_MIX_ICONS,
        [LK_WASH]=LK_MIX_COLORS,
        [LK_TRANSITION ... LK_DOWN]=LK_MIX_MOTION,
        [LK_INK ... LK_WIDGET_INK]=LK_MIX_COLORS,
        [LK_DIAL ... LK_CAPTIONS]=LK_MIX_WIDGETS,
        [LK_OFFSET ... LK_COUNT-1]=LK_MIX_MATERIALS
    };
    LookValues source,before,v;
    assert(look_edit(source,LK_PRESET,LK_ALL,0,3));
    assert(look_edit(source,LK_PICTURE,LK_RIGHT,0,42));
    memcpy(before,source,sizeof before);
    for(unsigned mask=0;mask<=LK_MIX_ALL;mask++) {
        // Give every receiver field a distinct sentinel, including linked records.
        for(int i=0;i<LK_COUNT;i++) v[i]=1000+i;
        look_mix(v,source,mask|0x80000000u);
        for(int i=0;i<LK_COUNT;i++)
            assert(v[i]==((mask&group[i]) ? before[i] : 1000+i));
    }
    assert(!memcmp(v,before,sizeof v));
    look_mix(source,source,LK_MIX_ALL);
    assert(!memcmp(source,before,sizeof source));
}

static void copy_surface(void) {
    LookValues before,expected,v;
    assert(look_edit(before,LK_PRESET,LK_ALL,0,4));
    assert(look_edit(before,LK_FINISH,LK_DOCK,0,LK_METAL));
    assert(look_edit(before,LK_PICTURE,LK_DOCK,0,77));
    assert(look_edit(before,LK_SET,LK_DOCK,LK_LIGHT,0xffabcdef));
    for(int from=-1;from<=LK_AREAS;from++)
        for(int to=-1;to<=LK_AREAS;to++) {
            memcpy(v,before,sizeof v);
            memcpy(expected,before,sizeof expected);
            bool valid=from>=0 && from<LK_AREAS && to>=0 && to<LK_AREAS;
            assert(look_copy_surface(v,from,to)==valid);
            if(valid && from!=to) {
                int effective=from==LK_DOCK ? LK_DOCK : LK_ALL;
                memcpy(expected+LK_OFFSET+to*LK_STRIDE,before+LK_OFFSET+effective*LK_STRIDE,
                       LK_STRIDE*sizeof(*v));
            }
            assert(!memcmp(v,expected,sizeof v));
        }
}

static void surfaces(void) {
    LookValues before, v;
    assert(look_edit(before,LK_PRESET,0,0,0));
    struct look_editor e={.focus=-1};
    for(int area=0;area<LK_AREAS;area++)
        for(int mode=0;mode<=LK_CLAY;mode++)
            for(int texture=0;texture<=LK_IMAGE;texture++) {
                memcpy(v,before,sizeof v);
                struct look_action a={.area=area,.page=LK_MATERIALS,.op=LK_FINISH,.value=mode};
                assert(look_apply(&e,v,a,NULL));
                a.op=LK_TEXTURE; a.value=texture;
                assert(look_apply(&e,v,a,NULL));
                look_plan(&e,v,before,a);
                assert(e.target==area && e.overrides==!!area && !(e.flags&LK_LINKED));
                assert((e.flags&LK_DIRTY) && !(e.flags&LK_REFLOW));
                bool edges=mode!=LK_ORIGINAL && mode!=LK_BARE;
                bool palette=edges && mode!=LK_OUTLINE;
                assert(!!(e.flags&LK_EDGES)==edges);
                assert(!!(e.flags&LK_PALETTE)==palette);
                assert(!!(e.flags&LK_SECOND)==(palette && mode!=LK_GLASS && mode!=LK_MATTE && mode!=LK_CLAY));
                assert(!!(e.flags&LK_RADIUS)==(edges && mode!=LK_GLASS));
                assert(!!(e.flags&LK_HAS_TEXTURE)==(palette && texture));
                assert(!!(e.flags&LK_TILE_SIZE)==(palette && (texture || (mode>=LK_METAL && mode<=LK_GRID))));
                a.op=LK_LINK;
                assert(look_apply(&e,v,a,NULL));
                look_plan(&e,v,before,a);
                assert(!e.overrides && !!(e.flags&LK_LINKED)==!!area);
                if(area) assert(!(e.flags&LK_DIRTY));
            }
    assert(look_edit(v,LK_PRESET,0,0,4));
    struct look_action reset={.area=LK_RIGHT,.op=LK_DEFAULT_FIELD,.key=LK_TINT};
    assert(look_apply(&e,v,reset,NULL));
    assert(look_surface(v,LK_RIGHT)[LK_TINT]==before[LK_OFFSET+LK_TINT]);
    assert(look_surface(v,LK_LEFT)[LK_TINT]!=before[LK_OFFSET+LK_TINT]);
    assert(look_surface(v,LK_RIGHT)[LK_MODE]==LK_PEARL);
}

static void globals(void) {
    LookValues base,v;
    assert(look_edit(base,LK_PRESET,0,0,0));
    struct look_editor e={.focus=-1};
    struct look_action a={.op=LK_REPLACE};
    assert(!look_apply(&e,v,a,NULL));
    assert(look_apply(&e,v,a,base));
    look_plan(&e,v,base,a);
    assert(!(e.flags&LK_DIRTY) && e.target==LK_DOCK);
    a.op=LK_GLOBAL;
    for(int bits=0;bits<64;bits++) {
        v[LK_LABELS]=bits&1;
        v[LK_CAPTIONS]=(bits>>1)&1;
        v[LK_DIAL]=bits&4 ? 2 : 1;
        v[LK_SECONDS]=(bits>>3)&1;
        v[LK_SHADOW]=bits&16 ? 3 : 0;
        v[LK_ICON_MODE]=bits&32 ? 2 : 1;
        a.page=LK_WIDGETS; a.slot=bits&1;
        look_plan(&e,v,base,a);
        assert(e.target==LK_LEFT+a.slot);
        assert(!!(e.flags&LK_REFLOW)==!(bits&1));
        assert(!!(e.flags&LK_ICON_NAMES)==!!(bits&1));
        assert(!!(e.flags&LK_SHADOW_COLOR)==((bits&17)==17));
        assert(!!(e.flags&LK_WIDGET_NAMES)==!!(bits&2));
        assert(!!(e.flags&LK_LABEL_HINT)==((bits&3)==2));
        assert(!!(e.flags&LK_CLOCK_FACE)==!(bits&4));
        assert(!!(e.flags&LK_SECOND_HAND)==((bits&12)==8));
        assert(!!(e.flags&LK_ICON_TINT)==!!(bits&32));
    }
    a.key=LK_SIZE; a.value=79;
    assert(!look_apply(&e,v,a,NULL) && v[LK_SIZE]==100);
    a.value=120;
    assert(look_apply(&e,v,a,NULL));
    a.page=LK_COLORS;
    a.remember=true;
    for(int i=LK_INK;i<LK_DIAL;i++) {
        a.key=i; a.value=(int32_t)(0xff000000u+i);
        assert(look_apply(&e,v,a,NULL));
        look_plan(&e,v,base,a);
        int target=i==LK_FOLDER ? LK_FOLDERS : i==LK_LIBRARY ? LK_SHELF :
            i==LK_DOT || i==LK_PEBBLE || i==LK_RESULT ? LK_SEARCH : LK_DOCK;
        assert(e.focus==i && e.target==target && (e.flags&LK_REFLOW));
        assert(e.count==(i-LK_INK>=5 ? 6 : i-LK_INK+1));
        assert(e.recent[0]==a.value-e.count+1);
    }
    a.op=LK_MATCH; a.key=0; a.value=e.recent[0];
    assert(look_apply(&e,v,a,NULL) && e.recent[0]==a.value && e.focus==LK_ACCENT);
    a.op=LK_RESET_COLORS; a.remember=false;
    assert(look_apply(&e,v,a,NULL) && e.count==6 && !v[LK_DOT] && v[LK_HAND]);
    a.op=LK_STYLE_SAMPLE; a.value=5;
    assert(look_apply(&e,v,a,NULL) && v[LK_SIZE]==120 && v[LK_OFFSET]==LK_GRID);
}

static void history(void) {
    int cursor=0;
    assert(look_history(cursor,-1).index==-1 && look_history(cursor,1).index==-1);
    assert(look_history(-1,0).index==-1 && look_history(41,0).index==-1);
    for(int i=0;i<83;i++) {
        struct look_step s=look_history(cursor,0);
        assert(s.index==i%40);
        cursor=s.cursor;
        assert((cursor&255)==(i<40?i+1:40));
    }
    for(int i=82;i>=43;i--) {
        struct look_step s=look_history(cursor,-1);
        assert(s.index==i%40);
        cursor=s.cursor;
    }
    assert(look_history(cursor,-1).index==-1);
    for(int i=43;i<=72;i++) {
        struct look_step s=look_history(cursor,1);
        assert(s.index==i%40);
        cursor=s.cursor;
    }
    struct look_step cut=look_history(cursor,0);
    assert(cut.index==33 && (cut.cursor&0xffff)==31 && look_history(cut.cursor,1).index==-1);
}

static void palette(void) {
    LookValues v={};
    struct prefs_theme t={.ink=1,.background=0xfff2f1f6,.fill=0xffffffff,.fade=0xffffff,
        .muted=2,.track_on=3,.detail=4,.manual_mode=1}, original=t;
    look_theme(&t,v);
    assert(!memcmp(&original,&t,sizeof t));
    v[LK_CARD]=0xff070809;
    v[LK_SUB]=0xff706050;
    v[LK_SWITCH]=0xff0baded;
    look_theme(&t,v);
    assert(t.ink==0xffffffff && t.background==0xff141418 && t.fill==0xff070809);
    assert(t.fade==0x141418 && t.muted==0xff706050 && t.detail==t.muted && t.track_on==0xff0baded);
    assert(t.manual_mode==1);
    v[LK_CARD]=0; v[LK_PANEL]=0xffe5f0ee; v[LK_TEXT]=0xff012345;
    look_theme(&t,v);
    assert(t.ink==0xff012345 && t.background==0xffe5f0ee && t.fill==0xffffffff && t.fade==0xe5f0ee);
}

int main(void) {
    mixing();
    copy_surface();
    surfaces();
    globals();
    history();
    palette();
    puts("Look mixing, surface copies, draft planning, controls, history, palette, linked edits and previews passed");
}
