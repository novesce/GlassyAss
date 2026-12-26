// SPDX-License-Identifier: GPL-3.0-only
#include "control_layout.h"
#include "control_settings.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int lookup(const uint16_t *table, const char *name) {
    uint32_t hash=0;
    int n=strlen(name);
    for (int j=0; j<n; ++j) hash=hash*31+name[j];
    for (int slot=hash&127; table[slot]; slot=(slot+1)&127) {
        int i=table[slot];
        if (table[i]!=n) continue;
        int j=0;
        while (j<n && table[i+2+j]==name[j]) ++j;
        if (j==n) return table[i+1];
    }
    return 0;
}

static void glyphs(void) {
    uint16_t table[CC_DIRECTORY];
    int end=control_directory(table);
    assert(end>128 && end<=CC_DIRECTORY);
    // In private pack order. The vector switch deliberately collapses
    // data and network, and music and the music page.
    const char *local[]={"plus","favorites","airplane","page_network","data","wifi",
        "bluetooth","sync","hotspot","rotation","silent","previous","next","play",
        "pause","page_music","music","flash","alarm","calculator","camera","record",
        "battery","voice","appearance","settings"};
    int symbol[]={1,2,3,4,4,5,6,7,8,9,10,11,12,13,14,15,15,17,18,19,20,21,23,24,25,28};
    for (int i=0; i<26; ++i) {
        int slot=i==9 ? 1 : i==10 ? 2 : i==17 ? 3 : i==24 ? 4 : i==22 ? 5 : 0;
        assert(lookup(table,local[i])==(symbol[i] | ((i+1)<<6) | (slot<<11)));
    }
    const char *plain[]={"network","rotate","dnd","focus","brightness","sound","volume",
        "torch","flashlight","clock","timer","calc","screen_record","screenrecord",
        "screenshot","saver","microphone","recorder","dark","dark_mode","night",
        "night_shift","nightlight","note","notes","location","app:flash","Flash","","wif"};
    int expected[]={4,9,10,10,16,41,41,17,17,18,18,19,21,21,22,23,24,24,25,25,26,26,26,27,27,29,0,0,0,0};
    for (size_t i=0; i<sizeof plain/sizeof *plain; ++i) assert(lookup(table,plain[i])==expected[i]);
}

static void buttons(void) {
    const uint32_t active[]={0xffec6b69,0xff685cdc,0xff1878fe,0xff1878fe,0xff1878fe};
    for (int old=0; old<32; ++old) for (int next=0; next<32; ++next) {
        struct control_panel panel={.initial=1};
        for (int pass=0; pass<3; ++pass) {
            int state=pass ? next : old;
            int flags=((state&3)<<6) | ((state>>2)<<15);
            int changed=control_refresh(&panel.sample,pass==2 ? -1 : flags,63,60000,6,10,
                                        pass==2,pass*1000,5000);
            control_present(&panel,changed);
            for (int i=0;i<5;++i) {
                bool selected=pass && ((pass==1 ? old : next)&(1<<i));
                bool on=state&(1<<i);
                assert(panel.button_ink[i]==(on==selected ? 0 : on ? active[i] : 0xffffffff));
            }
        }
    }
}

int main(void) {
    glyphs();
    buttons();
    for (int dpi=80; dpi<=960; ++dpi) {
        int32_t words[CONTROL_STYLE_WORDS];
        float d=dpi/160.f;
        control_style_words(words,d,1080,dpi&1,123);
        for (int i=0;i<10;++i)
            assert(words[41+i]==(i<2 ? words[25+i] : i==2 ? words[20] : -1));
        int tick[]={20,2,3,10,8,15,18,5,7};
        for (int i=0; i<9; ++i) assert(words[51+i]==(int)floor((double)(tick[i]*d)+.5));
    }
    puts("Control bindings, refresh deltas and drawable geometry passed");
}
