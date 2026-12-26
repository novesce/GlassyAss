// SPDX-License-Identifier: GPL-3.0-only
#include "gallery.h"
#include "mini.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static unsigned seed=58;
static unsigned next(void) { return (seed=seed*1664525u+1013904223u)>>8; }

// Independent full-block ROOT reference, including expansion, context-sensitive
// sigma, unchanged non-ASCII, and a repeated folder after an empty filename.
static void photos(void) {
    static const uint16_t *const names[]={u"",u"IMG",u"İ",u"ΟΣ",u"😀",u"cat",u"Xİ"};
    static const uint16_t *const lower[]={u"",u"img",u"i\u0307",u"ος",u"😀",u"cat",u"xi\u0307"};
    const int len[]={0,3,1,2,2,3,2}, folded[]={0,3,2,2,2,3,3};
    uint16_t raw[3072], all[3072], patch[3072];
    int ends[1024], full[1024], pairs[2048], spans[2048], expected[512], actual[1024];
    for (int test=0;test<200;++test) {
        int rows=test?1+next()%512:512, units=0, total=0, fields=0, used=0, k=0;
        for (int i=0;i<2*rows;++i) {
            if (i>=3 && (i&1) && next()%2) { ends[i]=full[i]=-1; continue; }
            int id=next()%7;
            if (id==2 || id==3 || id==4 || id==6) {
                spans[2*fields]=i;
                spans[2*fields+1]=units;
                fields++;
            }
            memcpy(raw+units,names[id],len[id]*2);
            memcpy(all+total,lower[id],folded[id]*2);
            ends[i]=units+=len[id];
            full[i]=total+=folded[id];
        }
        assert(gallery_root_fields(raw,units,ends,rows,pairs)==fields);
        assert(!memcmp(pairs,spans,2*fields*sizeof(int)));
        for (int i=0;i<fields;++i) {
            int at=pairs[2*i], start=pairs[2*i+1];
            if (raw[start]==0xd83d) continue;
            int from=at?full[at-1]:0;
            if (from<0) from=full[at-2];
            memcpy(patch+used,all+from,2*(full[at]-from));
            pairs[k++]=at;
            pairs[k++]=used+=full[at]-from;
        }
        struct gallery_roots roots={patch,used,k/2,pairs};
        for (int q=0;q<7;++q) {
            int n=gallery_search(all,total,full,rows,lower[q],folded[q],512,true,expected);
            memcpy(actual,ends,2*rows*sizeof(int));
            assert(gallery_search_roots(raw,units,actual,rows,lower[q],folded[q],512,false,actual,&roots)==n);
            assert(!memcmp(actual,expected,n*sizeof(int)));
        }
    }
    assert(gallery_root_fields(u"",0,(int[]){0,-1},1,pairs)==-1);
    struct gallery_roots bad={u"x",1,1,(int[]){1,2}};
    assert(gallery_search_roots(u"x",1,(int[]){1,1},1,u"x",1,0,false,actual,&bad)==-1);
}

static void cities(void) {
    for (int n=0;n<=8;++n) for (int remove=-1;remove<n;++remove) for (int t=0;t<500;++t) {
        int64_t ids[8], before[8], selected=next()%9;
        int order[8], evict;
        for (int i=0;i<n;++i) ids[i]=before[i]=next()%9;
        int count=weather_cities(before,n,selected,remove,order,&evict);
        assert(weather_city_edits(ids,n,selected,remove)==evict);
        int at=remove<0;
        for (int i=0;i<n;i++) if (!ids[i]) { assert(at<count && order[at]==i); ++at; }
        assert(at==count);
    }
    int64_t invalid[]={5};
    assert(weather_city_edits(invalid,1,0,1)==-2 && invalid[0]==5);
}

int main(void) {
    photos();
    cities();
    puts("Sparse Gallery ROOT and saved-city edit comparisons passed");
}
