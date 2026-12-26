// SPDX-License-Identifier: GPL-3.0-only
#include "mini_history.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    struct mini_history h={};
    struct calculator s={.display="0"};
    char frame[HISTORY_FRAME];
    assert(mini_clear_key(&s,'C')=='C');
    assert(!mini_entry(&h,0) && !mini_record(&h,&s));
    assert(mini_changes(nullptr,&s)==(MINI_CLEAR|MINI_ALL_CLEAR|MINI_EXPRESSION|MINI_VALUE));
    struct calculator prior=s;
    s.entering=1;
    assert(mini_changes(&prior,&s)==MINI_CLEAR);
    prior=s;
    prior.total=42;
    assert(!mini_changes(&prior,&s));
    assert(mini_clear_key(&s,'C')=='c' && mini_clear_key(&s,'!')=='C' && mini_clear_key(&s,'Z')=='Z');
    assert(mini_frame(&s,frame) && !strcmp(frame,"c\n0"));
    s.entering=0;
    strcpy(s.expression,"3 / 0 =");
    strcpy(s.display,"Error");
    assert(!mini_record(&h,&s));
    for (int i=0;i<133;++i) {
        s.total=i+1./3;
        snprintf(s.display,sizeof s.display,"%d.333333",i);
        snprintf(s.expression,sizeof s.expression,"%d + 0.333333 =",i);
        assert(mini_record(&h,&s));
        assert(h.count==(i<50?(unsigned)i+1:50));
        assert(mini_entry(&h,h.count-1)->total==s.total);
    }
    struct mini_history restored={};
    for (unsigned i=0;i<50;++i) {
        const struct calculator *entry=mini_entry(&h,i);
        assert(entry && entry->total==i+83+1./3);
        assert(mini_record(&restored,entry));
    }
    assert(mini_frame(mini_entry(&restored,0),frame));
    assert(!strcmp(frame,"C83 + 0.333333 =\n83.333333"));
    assert(!mini_entry(&h,50));
    uint16_t visible[HISTORY_FRAME];
    strcpy(s.expression,"-1.2E-7 * -3 / 2 =");
    strcpy(s.display,"-1.8E-7");
    assert(mini_display(&s,visible)==(int)strlen(s.expression));
    const uint16_t expected[]=u"−1.2E−7 × −3 ÷ 2 =\n−1.8E−7";
    assert(!memcmp(visible,expected,sizeof expected));
    assert(mini_frame(&s,frame) && !strcmp(frame,"C-1.2E-7 * -3 / 2 =\n-1.8E-7"));
    s.total=NAN;
    assert(!mini_record(&h,&s));
    memset(s.display,'1',sizeof s.display);
    assert(!mini_frame(&s,frame) && mini_display(&s,visible)<0 && mini_changes(nullptr,&s)<0);
    h.first=HISTORY_LIMIT;
    assert(!mini_entry(&h,0));
    puts("Calculator: history wrap, recall precision, clear and frame validation passed");
}
