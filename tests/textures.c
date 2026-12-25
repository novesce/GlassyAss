// SPDX-License-Identifier: GPL-3.0-only
#include "textures.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    static int32_t all[14][4096], check[4096];
    for (int i=1;i<=13;i++) {
        texture_tile(i,all[i]);
        texture_tile(i,check);
        assert(!memcmp(check,all[i],sizeof check));
        unsigned changed=0;
        for (int p=0;p<4096;p++) {
            uint32_t pixel=(uint32_t)check[p];
            assert((pixel>>24)<=240);
            assert(!(pixel&0xffffff) || (pixel&0xffffff)==0xffffff);
            changed+=pixel!=0;
        }
        assert(changed>=128);
        for (int j=0;j<i;j++) assert(memcmp(check,all[j],sizeof check));
    }
    puts("All 13 repeatable shading tiles are deterministic, distinct and bounded");
}
