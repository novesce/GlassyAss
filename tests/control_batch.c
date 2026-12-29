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
    int paths = (int)raw[i++], runs = 0, defaults = 0;
    assert(packed.code[j++] == paths);
    for (int id=-paths; id<CV_SYMBOLS; ++id) {
        if (id >= 0) assert(raw[id] == i && packed.table[CV_VALUES+id] == j);
        bool mark = id >= 31 && id <= 40, explicit = false;
        float pivot = mark ? 15 : 12;
        for (;;) {
            int op = (int)raw[i++];
            if (id >= 0) {
                // Start with the original paint state. The replay must
                // initialize it before any primitive, even after a transform.
                if (op == CV_STROKE && raw[i+1] == CV_END) {
                    assert(id == 30 || id == 46);
                    ++i;
                    continue;
                }
                if (op == CV_FILL || op == CV_STROKE) explicit = true;
                if (!explicit && ((op >= CV_LINE && op <= CV_PATH) || op == CV_RAY || op == CV_CHARGE)) {
                    assert(packed.code[j++] == CV_STROKE);
                    assert(packed.table[packed.code[j++]] == (mark ? 1.9f : 2.f));
                    explicit = true;
                    ++defaults;
                }
                if (op == CV_RAY || (id == 28 && op == CV_LINE)) {
                    // Expand the packed run back to individual line/rotate
                    // pairs. The final rotation matters for the gear hub.
                    assert(j + 6 <= bytes && packed.code[j++] == CV_RAY);
                    int count = packed.code[j++];
                    float x = packed.table[packed.code[j++]];
                    float top = packed.table[packed.code[j++]];
                    float turn = packed.table[packed.code[j++]];
                    int bottom = packed.code[j++];
                    assert(x == 12 && count == (id == 16 ? 8 : 10));
                    --i;
                    for (int k = 0; k < count; ++k) {
                        if (id == 16) {
                            assert(raw[i++] == CV_RAY && top == 4.6f && bottom == -1);
                        } else {
                            assert(raw[i++] == CV_LINE && raw[i++] == x && raw[i++] == top);
                            assert(raw[i++] == x && bottom >= 0 && raw[i++] == packed.table[bottom]);
                        }
                        assert(raw[i++] == CV_ROTATE && raw[i++] == turn);
                    }
                    ++runs;
                    continue;
                }
            }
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
            if (id >= 0 && op == CV_MIRROR) {
                assert(packed.table[packed.code[j++]] == -1);
                assert(packed.table[packed.code[j++]] == 1);
            }
            if (id >= 0 && (op == CV_ROTATE || op == CV_MIRROR)) {
                assert(packed.table[packed.code[j++]] == pivot);
                assert(packed.table[packed.code[j++]] == pivot);
            }
            if (id >= 0 && op == CV_CHARGE) {
                const float sides[] = {3,8,16,1,1};
                for (int k = 0; k < 5; ++k) assert(packed.table[packed.code[j++]] == sides[k]);
            }
        }
    }
    assert(i == n && j == bytes && runs == 2 && defaults > 0 && defaults < CV_SYMBOLS);
    for (int level=-1; level<=101; ++level) {
        int speaker = level<0 ? 46 : !level ? 41 : level<=33 ? 42 : level<45 ? 43 : level<=66 ? 44 : 45;
        assert(packed.table[CV_SOUND+1+level] == packed.table[CV_VALUES+speaker]);
        if (level<0 || level>100) continue;
        assert(packed.table[CV_LIGHT+level] == 4.6f-.04f*level);
        assert(packed.table[CV_BATTERY+level] == 3+15*level/100.f);
    }
    // Compare to the old symbol-by-name binding at Drawable level 70.
    const int preview[] = {3,5,4,6,8,7,15,11,13,12,9,10,16,45};
    for (int k = 0; k < 14; ++k)
        assert(packed.table[CV_PREVIEW+k] == packed.table[CV_VALUES+preview[k]]);
    printf("Control glyph payload %d -> %d bytes, %d default strokes required\n",4*n,bytes+4*CV_TABLE,defaults);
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
        int end = control_panel_layout(out,w,970,w%2,n,0);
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
    // A 360 dp phone, 320 dpi. Every compact transport, radio and edit
    // target fits beside the indicator strip with no overlapping taps.
    int32_t phone[CC_LAYOUT_WORDS];
    assert(control_panel_layout(phone,720,1184,false,9,96) > 0);
    const int32_t *rect = phone+CC_EXTENT+1;
    assert(rect[CC_EDIT*4+2] >= 96 && rect[CC_EDIT*4+3] >= 96);
    assert(rect[CC_EDIT*4+1] >= rect[3]);
    assert(rect[CC_EDIT*4+1]+rect[CC_EDIT*4+3] <= rect[CC_NETWORK*4+1]);
    assert(rect[CC_MUSIC*4]+rect[CC_MUSIC*4+2] <= 720-96);
    assert(phone[14] >= 3*96 && phone[15] >= 96);
    for (int i=0;i<3;++i) {
        const int32_t *radio = phone+42+7*i;
        assert(radio[3] >= 96 && radio[1] >= 0 && radio[2] >= 0);
        assert(radio[1]+radio[3] <= rect[CC_NETWORK*4+2]);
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

// String.hashCode of the original Java labels in replay order. Check all
// UTF-16 units as well as the choice order, four spaces and regional flags.
static void translations(void) {
    static const struct { const uint16_t *tag; uint32_t hash; } original[] = {
        {u"en-US", 0xcf05860eu}, {u"vi-VN", 0x4ca74be7u}, {u"id-ID", 0x4b92b81du},
        {u"ms-MY", 0x0877feb1u}, {u"th-TH", 0x7c3364ccu}, {u"ja-JP", 0xd13463c4u},
        {u"de-DE", 0x90f5b9edu}, {u"fr-FR", 0x4b7ee0aeu}, {u"hi-IN", 0x8e9c62a2u},
        {u"pt-PT", 0xf54e9d9du}, {u"fa-IR", 0xcc154188u}, {u"ar-SA", 0x81a67422u},
        {u"ko-KR", 0xc20105acu}, {u"ru-RU", 0xce88b15eu}, {u"tr-TR", 0xadb978d9u},
        {u"fil-PH", 0xff0984f4u}, {u"my-MM", 0xa84dff84u}, {u"km-KH", 0xc113adb4u},
        {u"sw-KE", 0xb3546f0bu}, {u"ur-PK", 0xc4e67d7cu}, {u"bn-BD", 0xddebf4b5u},
        {u"es-ES", 0xaa487c41u}
    };
    uint16_t choices[CONTROL_LANGUAGE_CHARS], text[CONTROL_MENU_CHARS], english[CONTROL_MENU_CHARS];
    int32_t rows[CONTROL_MENU_ROWS];
    int n = control_languages(choices), at = 0;
    int en = control_menu(english, rows, nullptr, 0);
    for (size_t i=0; i<gnu_countof(original); ++i) {
        const uint16_t *tag = original[i].tag;
        int len = tag[2]=='-' ? 2 : 3;
        if (i) assert(choices[at++]=='\n');
        for (int j=0; j<len+3; j++) assert(choices[at++]==tag[j]);
        assert(choices[at++]=='\n');
        for (int j=0; j<2; ++j) {
            uint32_t cp = 0x1f1e6 + tag[len+1+j]-'A';
            assert(choices[at++] == 0xd800 + ((cp-0x10000)>>10));
            assert(choices[at++] == 0xdc00 + (cp&1023));
        }
        for (int j=0; j<4; ++j) assert(choices[at++]==' ');
        int end = control_menu(text, rows, tag, len);
        assert(end>0 && end<=CONTROL_MENU_CHARS);
        uint32_t hash=0;
        for (int j=0; j<end; ++j) hash = 31*hash + text[j];
        assert(hash==original[i].hash);
        int expected[]={-1,3,4,5,-1,6,7,8,9};
        assert(!memcmp(rows,expected,sizeof expected));
        if (i==2) {
            uint16_t old[CONTROL_MENU_CHARS];
            assert(control_menu(old,rows,u"in",2)==end && !memcmp(old,text,end*sizeof *text));
        }
    }
    assert(n==at);
    for (int len=0; len<=5; ++len) {
        assert(control_menu(text,rows,u"zzzzz",len)==en);
        assert(!memcmp(text,english,en*sizeof *text));
    }
}

static void actions(void) {
    static const char expected[] =
        "airplane\nAirplane Mode\nwifi\nWi-Fi\ndata\nCellular Data\nbluetooth\nBluetooth\n"
        "hotspot\nPersonal Hotspot\nsync\nSync\nrotation\nPortrait Orientation Lock\nsilent\nSilent Mode\n"
        "flash\nFlash\nalarm\nAlarm\ncalculator\nCalculator\ncamera\nCamera\nrecord\nScreen Record\n"
        "appearance\nAppearance\nbattery\nBattery\nvoice\nVoice Memo\nsettings\nSettings\n"
        "previous\nPrevious\nplay\nPlay\nnext\nNext\npause\nPause";
    uint16_t text[CC_ACTION_CHARS], table[CC_DIRECTORY];
    int32_t probes[CC_PROBES];
    int n=control_actions(text,probes);
    assert(n==sizeof expected-1);
    for (int i=0; i<n; ++i) assert(text[i]==expected[i]);
    int ids[]={0,1,2,3,4,5,6,7,8,13,14};
    for (int i=0; i<CC_PROBES; ++i)
        assert(probes[i]==((1 << (8+(i<8 ? i : i+7))) | ids[i]));
    int end=control_directory(table), count=0;
    assert(end>0 && end<=CC_DIRECTORY);
    for (int i=0; i<CC_BUCKETS; ++i) {
        int at=table[i];
        if (!at) continue;
        int len=table[at];
        assert(at+2+len<end);
        int action=table[at+2+len];
        if (!action) continue;
        assert(action>=8 && action<17);
        int pos=0;
        for (int j=0; j<2*action; j++) while (text[pos++]!='\n') {}
        assert(text[pos+len]=='\n' && !memcmp(text+pos,table+at+2,len*sizeof *text));
        count++;
    }
    assert(count==9);
}

static void media(void) {
    // Compare the result of replay to both old unconditional Java callbacks.
    // States distinguish null from two different metadata strings.
    for (int old=0; old<18; ++old) for (int now=0; now<18; ++now)
    for (int flags=0; flags<8; ++flags) {
        bool initial=flags&1, pending=flags&2, visible=flags&4;
        int before=old%3, after=now%3, a=old/3%3, b=now/3%3;
        bool playing=now>=9, changed=playing!=(old>=9);
        struct control_panel p={.sample.playing=playing, .pending=pending,
            .play=initial||changed ? (int)playing : -1};
        int plan=control_media_plan(&p,initial,changed ? CC_PLAYING : 0,after,b,
                                    before!=after,a!=b,visible);
        int source[]={-1,10,11,after,b,12,13};
        int name=plan&15, byline=plan>>4&15;
        assert(name<=3 && byline<=6);
        int track=name ? source[name] : initial ? -1 : before ? before : 10+(old>=9);
        int artist=byline ? source[byline] : initial ? -1 : a ? a : before ? 13 : 12;
        assert(track==(after ? after : 10+playing));
        assert(artist==(b ? b : after ? 13 : 12));
        assert(((plan>>8)&255)==(initial||changed ? playing ? 20 : 18 : 0));
        assert(!!(plan&CC_SHOW_TIME)==(visible && pending));
        if (!initial && old==now) assert(!(plan & 65535));
    }
}

int main(void) {
    translations();
    actions();
    media();
    artwork();
    previews();
    layouts();
    settings();
    puts("control batch tests passed");
}
