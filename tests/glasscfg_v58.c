// SPDX-License-Identifier: GPL-3.0-only
#include "material.h"
#include "textures.h"
#include <assert.h>
#include <stdio.h>

static void repeats(void) {
    int32_t reference[4096], tile[4096];
    unsigned bytes = 0;
    for (int id = 1; id < LK_IMAGE; ++id) {
        int side = texture_period(id);
        texture_tile(id,reference);
        texture_region(id,side,tile);
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 64; ++x)
                assert(tile[y%side * side + x%side] == reference[y*64+x]);
        struct texture_size size = texture_size(id,side);
        assert(size.width == side && !texture_size(id,side-1).width);
        int height = size.height;
        assert(height > 0 && height <= side && 64 % height == 0);
        memset(tile,0x5a,sizeof tile);
        texture_rect(id,side,height,tile);
        for (int y = 0; y < 64; ++y)
            for (int x = 0; x < 64; ++x)
                assert(tile[y%height * side + x%side] == reference[y*64+x]);
        if (height*side < 4096) assert(tile[height*side] == 0x5a5a5a5a);
        bytes += side * height * sizeof *tile;
    }
    assert(bytes == 83200);
    printf("13 tiles: %zu -> %u ARGB bytes\n",13 * sizeof reference,bytes);
}

static void metal(void) {
    int32_t square[96*96], column[97];
    assert(!texture_size(TEXTURE_METAL_COLUMN,2).width);
    assert(!texture_size(TEXTURE_METAL_COLUMN,97).width);
    assert(!texture_size(0,97).width && !texture_size(LK_IMAGE,64).width);
    for (int px = 3; px <= 96; ++px) {
        struct texture_size compact = texture_size(TEXTURE_METAL_COLUMN,px);
        struct texture_size full = texture_size(0,px);
        assert(compact.width == 1 && compact.height == px);
        assert(full.width == px && full.height == px);
        memset(column,0x5a,sizeof column);
        texture_metal_rows(full.width,full.height,square);
        texture_metal_rows(compact.width,compact.height,column);
        assert(column[px] == 0x5a5a5a5a);
        for (int y = 0; y < px; ++y) {
            assert(column[y] == (y%2 ? 0 : y%6 ? 0x14000000 : 0x26ffffff));
            for (int x = 0; x < px; ++x) assert(column[y] == square[y*px+x]);
        }
    }
}

static void variants(void) {
    int32_t rows[MAT_SAMPLES * MAT_SAMPLE_WORDS];
    float dims[MAT_SAMPLES * MAT_FLOATS];
    LookValues v, copy;
    for (int mode = 0; mode <= LK_CLAY; ++mode)
    for (int area = 0; area < LK_AREAS; ++area) {
        assert(look_edit(v,LK_PRESET,0,0,area%LK_PRESETS));
        assert(look_edit(v,LK_FINISH,LK_ALL,0,mode));
        assert(look_edit(v,LK_PICTURE,LK_ALL,0,1234));
        material_samples(v,area,MAT_SAMPLES,2.625f,-1,rows,dims);
        for (int i = 0; i < MAT_SAMPLES; ++i) {
            memcpy(copy,v,sizeof copy);
            bool texture = i >= MAT_FINISHES;
            assert(look_edit(copy,texture ? LK_TEXTURE_SAMPLE : LK_FINISH,area,0,texture ? i-MAT_FINISHES : i));
            Material ref;
            assert(material_compile(look_surface(copy,area),2.625f,&ref));
            int32_t *p = rows + MAT_SAMPLE_WORDS*i;
            assert(!memcmp(p,ref.color,sizeof ref.color));
            assert(!memcmp(dims+MAT_FLOATS*i,ref.dim,sizeof ref.dim));
            material_canvas(p);
            if (p[MAT_PATTERN])
                assert(p[MAT_PHOTO] == (p[MAT_PATTERN]==LK_IMAGE ? 1234 : texture_period(p[MAT_PATTERN])));
            if (p[MAT_OPS] & (1 << COAT_LINES)) {
                int slot = p[MAT_MODE]==LK_METAL ? 0 : p[MAT_MODE]-LK_STRIPE+1;
                assert(p[MAT_FLAGS] >> MAT_LINE_SLOT == slot);
                assert(p[MAT_END] == (slot ? ref.color[MAT_END] : 0));
            }
        }
    }
}

static void filters(void) {
    const float gray[20]={.213f,.715f,.072f,0,0,.213f,.715f,.072f,0,0,.213f,.715f,.072f,0,0,0,0,0,1,0};
    for (int channel=0; channel<256; ++channel) {
        uint32_t tint=channel*0x003b9acbu;
        float out[20];
        material_filter(out,1,tint);
        assert(!memcmp(out,gray,sizeof out));
        material_filter(out,2,tint);
        float scale[4]={(tint>>16&255)/255.f,(tint>>8&255)/255.f,(tint&255)/255.f,1};
        for (int i=0; i<20; ++i) assert(out[i]==gray[i]*scale[i/5]);
    }
}

int main(void) {
    repeats();
    metal();
    variants();
    filters();
    puts("Glass material variants and icon matrices passed");
}
