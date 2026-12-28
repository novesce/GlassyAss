// SPDX-License-Identifier: GPL-3.0-only
#include "gallery.h"
#include <assert.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void search(void) {
    const int offsets[]={3,6,9,-1,12,12};
    int hits[3];
    assert(gallery_search(u"IMGDCMaBcDCM",12,offsets,3,u"dcm",3,512,false,hits)==3);
    assert(hits[0]==512 && hits[1]==513 && hits[2]==514);
    assert(gallery_search(u"IMGDCMaBcDCM",12,offsets,3,u"abc",3,512,false,hits)==1 && hits[0]==513);
    assert(gallery_search(u"IMGDCMaBcDCM",12,offsets,3,u"gdc",3,512,false,hits)==0);
    assert(gallery_search(u"İ",1,(int[]){1,1},1,u"i\u0307",2,0,false,hits)==GALLERY_NEEDS_ROOT);
    // A match cannot straddle a filename/folder or folder/next photo.
    int ends[]={1,2,3,4,6,8,8,10};
    assert(gallery_match(u"ababababab",10,ends,4,u"ab",2,0)==2);
    assert(ends[0]==2 && ends[1]==3);
    int unicode[]={0,2,5,7,7,7};
    const uint16_t text[]={0xd83d,0xde00,0x61,0x69,0x307,0,0x62};
    assert(gallery_match(text,7,unicode,3,u"i\u0307",2,0)==1 && unicode[0]==1);
    int emoji[]={2,7};
    assert(gallery_match(text,7,emoji,1,u"😀",2,0)==1);
    int nul[]={2,7};
    assert(gallery_match(text,7,nul,1,u"\0b",2,0)==1);
    int runs[]={1,4,5,-1,6,-1,7,9,10,-1};
    assert(gallery_match(u"xcatyzaabb",10,runs,5,u"cat",3,512)==3);
    assert(runs[0]==512 && runs[1]==513 && runs[2]==514);
    int bad_run[]={0,-1};
    assert(gallery_match(nullptr,0,bad_run,1,nullptr,0,0)==-1);
    assert(gallery_match(nullptr,0,bad_run,1,nullptr,0,INT_MAX)==-1);
    int bad[]={3,2};
    assert(gallery_match(text,7,bad,1,u"a",1,0)==-1);
    int short_row[]={1,6};
    assert(gallery_match(text,7,short_row,1,u"a",1,0)==-1);
    int empty[]={0,0,0,0};
    assert(gallery_match(nullptr,0,empty,2,nullptr,0,0)==2 && empty[1]==1);
    uint16_t repeated[4000], query[140];
    for (int i=0;i<4000;++i) repeated[i]='a';
    for (int i=0;i<140;++i) query[i]='a';
    query[139]=repeated[3999]='b';
    int long_rows[]={1000,2000,3000,4000};
    assert(gallery_match(repeated,4000,long_rows,2,query,140,0)==1 && long_rows[0]==1);
}

static void decode(void) {
    int out[2];
    assert(!gallery_decode(0,300,128,false,out));
    assert(!gallery_decode(400,300,400,false,out));
    assert(gallery_decode(400,301,200,false,out) && out[0]==200 && out[1]==151);
    assert(gallery_decode(1,40000,128,false,out) && out[0]==1 && out[1]==128);
    assert(gallery_decode(1025,100,128,true,out) && out[0]==8);
    assert(gallery_decode(1025,1032,128,true,out) && out[0]==16);
    assert(gallery_decode(INT_MAX,1,1,true,out) && out[0]==1<<30);
}

static void gui(void) {
    const uint32_t fill[]={0x9828282c,0xff006be6,0,0xd627272a,0x9828282c,
                           0xff434347,0,0xff1c1c1e,0x9828282c,0xff333336};
    const int radius[]={32,32,32,32,30,26,26,15,28,5};
    for (int k=8;k<=80;++k) {
        int p[GALLERY_GUI], screen[GALLERY_SCREEN];
        float d=k/16.f;
        gallery_gui(d,34,p);
        gallery_screen(d,34,screen);
        assert(!memcmp(p,screen,sizeof screen));
        for (int i=0;i<GS_COUNT;++i) {
            int *shape=p+GALLERY_SCREEN+i*GS_FIELDS;
            bool glass=i==GS_GLASS || i==GS_SEARCH || i==GS_HEADING;
            assert((uint32_t)shape[GS_FILL]==fill[i] && shape[GS_RADIUS]==(int)roundf(radius[i]*d));
            assert(shape[GS_STROKE]==glass && shape[GS_EDGE]==(glass?0x55ffffff:0));
        }
        assert(p[GS_PAD]==p[14] && p[GS_ACTION_PAD]==p[28] && p[GS_PAD_Y]==p[6]);
        assert(p[GS_BUTTON_SIZE]==p[48] && p[GS_BUTTON_SP]==16 && p[GS_ARROW_SP]==30);
        assert(p[GS_RIPPLE]==0x407f8490 && (uint32_t)p[GS_ACTIVE_INK]==0xff69b5ff);
        assert((uint32_t)p[GS_BAR_TOP]==0xcb000000 && (uint32_t)p[GS_BAR_MID]==0x91000000 && !p[GS_BAR_END]);
    }
}

static void viewer(void) {
    float s[PHOTO_STATE]={};
#define event(action,a,b,v) gallery_event(s,PHOTO_##action,a,b,v,400,600)
    event(RESET,0,0,0);
    event(DRAW,800,400,0);
    assert(s[PHOTO_LEFT]==0 && s[PHOTO_TOP]==200 && s[PHOTO_BOTTOM]==400);
    event(DOWN,200,300,0);
    assert(event(UP,152,300,48)==0);
    event(DOWN,200,300,0);
    assert(event(UP,120,380,48)==0);
    event(DOWN,200,300,0);
    assert(event(UP,120,379,48)==1);
    event(DOWN,200,300,0);
    assert(event(UP,300,300,48)==-1);
    event(DOWN,200,300,0);
    event(CANCEL,0,0,0);
    assert(event(UP,300,300,48)==0);
    event(TOGGLE,100,250,0);
    assert(s[PHOTO_FACTOR]==2 && s[PHOTO_X]==100 && s[PHOTO_Y]==50);
    event(DOWN,200,300,0);
    assert(event(UP,300,300,48)==0);
    event(DRAW,800,400,0);
    assert(s[PHOTO_LEFT]==-100 && s[PHOTO_TOP]==100 && s[PHOTO_Y]==0);
    event(PAN,500,200,2);
    assert(s[PHOTO_X]==100);
    event(PAN,500,200,1);
    event(DRAW,800,400,0);
    assert(s[PHOTO_X]==-200 && s[PHOTO_RIGHT]==400);
    event(SCALE,200,300,8);
    assert(s[PHOTO_FACTOR]==6 && s[PHOTO_X]==-600);
    event(SCALE,200,300,.01f);
    event(DRAW,400,800,0);
    assert(s[PHOTO_FACTOR]==1 && !s[PHOTO_X] && s[PHOTO_LEFT]==50);
    event(TOGGLE,70,50,0);
    event(TOGGLE,70,50,0);
    assert(s[PHOTO_FACTOR]==1 && !s[PHOTO_X] && !s[PHOTO_Y]);
#undef event
}

static void releases(void) {
    for (int axis=0;axis<=GM_VERTICAL;++axis)
    for (int drag=0;drag<=1;++drag)
    for (int widget=0;widget<=1;++widget)
    for (int index=0;index<3;++index) {
        float s[PHOTO_STATE]={[PHOTO_FACTOR]=1};
        int fallback=drag ? PHOTO_RETURN : PHOTO_STILL;
        const int moves[][2]={{-49,0},{49,0},{48,0},{0,108},{0,109},{0,-109},{120,120}};
        for (int i=0;i<7;++i) {
            gallery_event(s,PHOTO_DOWN,0,0,0,400,600);
            int expected=fallback;
            if (i==0 && axis!=GM_VERTICAL && index<2) expected=index+1;
            if (i==1 && axis!=GM_VERTICAL && index>0) expected=index-1;
            if (i==4 && axis!=GM_HORIZONTAL && !widget) expected=PHOTO_DISMISS;
            assert(gallery_release(s,moves[i][0],moves[i][1],48,400,600,index,3,axis,drag,widget)==expected);
            assert(!s[PHOTO_SWIPE]);
        }
    }
}

static void navigation(void) {
    assert(gallery_page(GALLERY_LIBRARY,GALLERY_BACK,true,false)==GALLERY_FINISH);
    assert(gallery_page(GALLERY_ALBUM,GALLERY_BACK,false,false)==GALLERY_FINISH);
    assert(gallery_page(GALLERY_ALBUM,GALLERY_BACK,true,false)==GALLERY_COLLECTIONS);
    assert(gallery_page(GALLERY_COLLECTIONS,GALLERY_BACK,true,false)==GALLERY_LIBRARY);
    assert(gallery_page(GALLERY_RESULTS,GALLERY_BACK,true,false)==GALLERY_LIBRARY);
    assert(gallery_page(GALLERY_LIBRARY,GALLERY_SEARCH,true,true)==GALLERY_LIBRARY);
    assert(gallery_page(GALLERY_ALBUM,GALLERY_SEARCH,true,false)==GALLERY_RESULTS);
    assert(gallery_page(GALLERY_RESULTS,GALLERY_RESULTS,true,true)==GALLERY_RESULTS);
    int64_t ids[]={5,INT64_MAX,42,1LL<<40,42};
    int subset[]={1,3,4,0};
    assert(gallery_reopen(ids,5,nullptr,5,42)==2);
    assert(gallery_reopen(ids,5,subset,3,42)==2);
    assert(gallery_reopen(ids,5,subset,3,5)==-1);
    assert(gallery_reopen(ids,5,subset,4,5)==3);
    assert(gallery_reopen(ids,5,subset,3,INT64_MAX)==0);
    assert(gallery_reopen(ids,5,subset,3,1LL<<40)==1);
    assert(gallery_reopen(ids,5,nullptr,6,42)==-1);
    int bad[]={-1,INT_MAX};
    assert(gallery_reopen(ids,5,bad,2,5)==-1);

    int out[STRIP_FIELDS]={};
    assert(!gallery_strip(3,320,1,1,out));
    assert(!gallery_strip(3,320,1,-1,out));
    assert(!gallery_strip(3,320,1,3,out));
    assert(gallery_strip(INT_MAX,320,0,INT_MAX-1,out));
    assert(out[STRIP_START]==INT_MAX-5 && !out[STRIP_NEXT]);
    for (int width=319;width<=320;width++) for (int n=1;n<=100;n++) {
        int size=n==1?0:width<320?3:5;
        if (size>n) size=n;
        for (int i=0;i<n;i++) {
            assert(gallery_strip(n,width,-1,i,out));
            int start=i-size/2;
            if (start>n-size) start=n-size;
            if (start<0) start=0;
            assert(out[STRIP_COUNT]==size && out[STRIP_START]==start);
            struct gallery_view view;
            assert(gallery_view(n,width,-1,i,false,&view));
            assert(view.plan[STRIP_DIRTY]==(1<<size)-1);
            assert(view.plan[STRIP_SELECTED]==i-start);
            char title[32];
            snprintf(title,sizeof title,"%d of %d",i+1,n);
            assert(!strcmp(view.title,title));
            for (int k=0;k<size;++k) {
                assert(view.plan[STRIP_POSITIONS+k]==start+k);
                assert(view.alpha[k]==(start+k==i?1.f:.74f));
                assert(view.scale[k]==(start+k==i?1.f:.83f));
            }
            if (i>0) {
                int old[STRIP_FIELDS];
                assert(gallery_strip(n,width,-1,i-1,old));
                assert(gallery_view(n,width,i-1,i,false,&view));
                int expected=old[STRIP_START]==start ? 3<<(i-1-start) : (1<<size)-1;
                assert(view.plan[STRIP_DIRTY]==expected);
            }
            assert(out[STRIP_PREVIOUS]==(i>0) && out[STRIP_NEXT]==(i+1<n));
        }
    }
}

static void render(void) {
    float p[GM_FRAME]={0,0,400,600};
    gallery_neighbor(p,800,400,400,600);
    for (int mode=GM_OPEN;mode<=GM_DRAG;++mode) for (int i=0;i<=100;++i) {
        p[GM_DX]=i-50;
        p[GM_DY]=i;
        gallery_render(p,mode,i/100.f,400,600);
        assert(p[GM_ALPHA]==roundf(255*p[GM_DIM]));
        assert(p[GM_FADE]==(mode!=GM_SLIDE && mode!=GM_ZOOM));
        assert(p[GM_SIDE]==p[GM_NEIGHBOR] && p[GM_SIDE+2]==400+p[GM_NEIGHBOR]);
        assert(p[GM_SIDE+1]==200 && p[GM_SIDE+3]==400);
    }
    gallery_neighbor(p,400,600,400,600);
    assert(p[GM_SIDE]==p[GM_NEIGHBOR] && p[GM_SIDE+1]==0 && p[GM_SIDE+3]==600);
}

static void motion(void) {
    float s[PHOTO_STATE]={};
    gallery_event(s,PHOTO_RESET,0,0,0,720,1280);
    gallery_event(s,PHOTO_DOWN,200,120,0,720,1280);
    assert(gallery_gesture(s,PHOTO_UP,210,380,48,720,1280,0)==PHOTO_DISMISS);
    assert(gallery_gesture(s,PHOTO_UP,210,380,48,720,1280,0)==PHOTO_STILL);
    gallery_event(s,PHOTO_DOWN,200,120,0,720,1280);
    assert(gallery_gesture(s,PHOTO_UP,210,250,48,720,1280,0)==PHOTO_STILL);
    gallery_event(s,PHOTO_DOWN,200,120,0,720,1280);
    gallery_event(s,PHOTO_CANCEL,0,0,0,720,1280);
    assert(gallery_gesture(s,PHOTO_UP,210,400,48,720,1280,0)==PHOTO_STILL);
    for (int i=0;i<3;++i) {
        float w=i==0 ? 300 : 720, h=i==1 ? 270 : 1280;
        float p[GM_LENGTH]={(720-w)/2,(1280-h)/2,(720+w)/2,(1280+h)/2, 80,220,230,370};
        for (int j=0;j<=100;++j) {
            float t=j*.01f;
            gallery_motion(p,GM_OPEN,t,720,1280);
            assert(p[GM_DIM]>=0 && p[GM_DIM]<=1 && p[GM_CHROME]>=0 && p[GM_CHROME]<=1);
            const float *r=p+GM_DRAW, *c=p+GM_CLIP;
            assert(fabsf((r[2]-r[0])/(r[3]-r[1])-w/h)<1e-4f);
            for (int k=0;k<4;++k) {
                if (!j) assert(c[k]==p[GM_TILE+k]);
                if (j==100) assert(c[k]==p[k]);
                assert(k<2 ? r[k]<=c[k]+.001f : r[k]>=c[k]-.001f);
            }
        }
        p[GM_BEGIN]=1;
        gallery_motion(p,GM_CLOSE,1,720,1280);
        assert(!p[GM_DIM] && !p[GM_CHROME] && p[GM_CLIP]==80);
        p[GM_BEGIN]=3;
        p[GM_DX]=-140;
        assert(gallery_motion(p,GM_DRAG,0,720,1280)==GM_HORIZONTAL);
        float next=p[GM_NEIGHBOR];
        p[GM_STEP]=1;
        gallery_motion(p,GM_SLIDE,0,720,1280);
        assert(p[GM_X]==next && p[GM_NEIGHBOR]==-140);
        gallery_motion(p,GM_SLIDE,1,720,1280);
        assert(p[GM_X]==0);
        p[GM_STEP]=0;
        p[GM_DX]=100;
        p[GM_BEGIN]=2;
        gallery_motion(p,GM_DRAG,0,720,1280);
        assert(p[GM_X]==16);
        p[GM_BEGIN]=3;
        gallery_motion(p,GM_DRAG,0,720,1280);
        float prev=p[GM_NEIGHBOR];
        p[GM_STEP]=-1;
        gallery_motion(p,GM_SLIDE,0,720,1280);
        assert(p[GM_X]==prev && p[GM_NEIGHBOR]==100);
        p[GM_STEP]=0;
        p[GM_DX]=10;
        p[GM_DY]=130;
        assert(gallery_motion(p,GM_DRAG,0,720,1280)==GM_VERTICAL);
        assert(p[GM_DIM]<1 && p[GM_CHROME]<1);
        p[GM_DY]=260;
        assert(gallery_motion(p,GM_DRAG,0,720,1280)==GM_VERTICAL);
        gallery_motion(p,GM_RETURN,1,720,1280);
        assert(p[GM_Y]==0 && p[GM_DIM]==1 && p[GM_CHROME]==1);
    }
}

static void panels(void) {
    struct gallery_panel p;
    for (int bits=0;bits<16;++bits) {
        bool opted=bits&1, full=bits&2, partial=bits&4, retry=bits&8, grant=full||partial;
        gallery_panel(GA_ACCESS,0,0,opted,full,partial,retry,&p);
        assert(p.values[GA_VISIBLE]==(opted && grant));
        assert(p.values[GA_FORGET]==(opted && !grant));
        assert(!strcmp(p.labels[0],"On this device"));
        int action=!opted ? (grant?GA_OPT_VIEW:GA_OPT_REQUEST) :
            grant ? GA_CONTINUE : retry ? GA_REQUEST : GA_SETTINGS;
        assert(p.values[GA_ACTION]==action);
        for (int j=1;j<4;j++) assert((p.labels[j]!=nullptr)==(action!=GA_CONTINUE));
    }
    for (int count=-1;count<4;count++) for (int groups=-1;groups<=1;groups++)
    for (int partial=0;partial<=1;partial++) {
        gallery_panel(GA_LIBRARY,count,groups,false,false,partial,false,&p);
        bool failed=count<0 || groups<0 || (count>0 && groups==0);
        assert((p.labels[0]==nullptr)==failed);
        assert(p.values[GA_FORGET]==(!failed && count==0));
        assert(p.values[GA_ACTION]==(failed?GA_REFRESH:count?0:partial?GA_REQUEST:GA_REFRESH));
        gallery_panel(GA_PHOTOS,count,groups,false,false,partial,false,&p);
        assert(!p.values[GA_FORGET] && p.values[GA_ACTION]==(count>0?0:GA_SEARCH));
        if (count<0) assert(!p.labels[0]);
        else {
            char text[48];
            snprintf(text,sizeof text,"%d%s%s",count,count==1?" photo":" photos",partial?" · Selected only":"");
            assert(!strcmp(text,p.labels[0]));
        }
    }
    for (int zoom=-4;zoom<=4;zoom++) for (int grid=0;grid<=1;grid++) {
        gallery_panel(GA_OPTIONS,zoom,grid,false,false,false,false,&p);
        for (int j=0;j<2;j++) {
            assert((p.labels[j]!=nullptr)==(bool)grid);
            if (grid) assert((p.values[j]>0)==(fabs(zoom+(j?-1.:1.))<=1));
        }
        assert(p.values[2]==GA_REFRESH && p.values[3]==GA_ACCESS_MENU);
    }
    gallery_panel(GA_MANAGE,0,0,false,false,false,false,&p);
    assert(p.values[0]==GA_REQUEST && p.values[1]==GA_SETTINGS && !p.labels[2] && !p.labels[3]);
}

static void tracking(void) {
    for (int i=0;i<3;i++) for (int axis=0;axis<=2;axis++)
    for (int dx=-300;dx<=300;dx+=30) for (int dy=-350;dy<=350;dy+=35) {
        float actual[GM_FRAME]={0,100,600,500}, expected[GM_FRAME];
        memcpy(expected,actual,sizeof expected);
        expected[8]=dx; expected[9]=dy;
        expected[10]=(i>0?1:0)|(i+1<3?2:0);
        expected[11]=axis;
        int movement=gallery_render(expected,GM_DRAG,0,600,800);
        int target=gallery_drag(actual,dx,dy,600,800,i,3,axis);
        assert(target==(movement==GM_HORIZONTAL?i+(expected[12]<0?1:-1):GM_NO_SIDE));
        assert(!memcmp(expected,actual,sizeof expected));
        actual[14]=.66f;
        for (int mode=0;mode<GM_DRAG;mode++) {
            int duration=gallery_begin(actual,mode,-1);
            assert(duration==(mode==0?335:mode==1?280:mode==4?250:235));
            assert(actual[8]==actual[12] && actual[9]==actual[13]);
            assert(actual[10]==(mode==0?0:.66f) && actual[11]==-1);
        }
    }
}

int main(void) {
    panels();
    tracking();
    render();
    gui();
    releases();
    motion();
    navigation();
    search();
    decode();
    viewer();
    puts("Gallery: UTF-16 batches, decode sizing, gestures, navigation and viewport passed");
}
