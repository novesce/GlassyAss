// SPDX-License-Identifier: GPL-3.0-only
#include "catalog.h"
#include "find.h"
#include "icon_cache.h"
#include "icon_cache_art.h"
#include "sections.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void masks(void) {
    int rows[ICON_SELECTION];
    for (int eligible = 0; eligible < 4096; ++eligible) {
        int candidates = eligible & 0xdf7, reuse = candidates & 0xbad;
        int pending = icon_cache_select(rows, 12, 120, eligible, candidates | (reuse << 12));
        assert(pending == candidates);
        int n = 0;
        for (int i = 0; i < 12; ++i) {
            assert(rows[i] == ((eligible >> i & 1) ? 120 + i : -1));
            if (!(reuse >> i & 1)) continue;
            assert(rows[13 + 2*n] == i && rows[14 + 2*n] == ~(1 << i));
            ++n;
        }
        assert(rows[12] == n);
        for (int cap = 1; cap <= 12; ++cap) {
            int hits = 0, used = 0, left = 4095;
            for (int i = 0; i < 12 && used < cap; ++i) {
                left &= ~(1 << i);
                if (eligible >> i & 1) {
                    hits |= 1 << i;
                    ++used;
                }
            }
            assert(icon_cache_hits(rows, 4095, hits, cap) == left);
            assert(rows[0] == used);
            for (int i = 12; i-- > 0;)
                if (hits >> i & 1) assert(rows[used--] == i);
        }
    }
}

static void geometry(void) {
    int dims[] = {-1, 0, 1, 2, 3, 7, 64, 127, 128, 129, 65535, INT32_MAX};
    for (int edge = 1; edge <= 512; ++edge) {
        float e = edge + .125f, r = e * .299f, k = e * .092f, d = edge * .25f;
        float old[] = {r,k,e-r,e-k,e-r,e-k,e-k,e-r,e-k,e-r,-d,-d,edge+d,edge+d};
        float shape[ICON_SHAPE];
        assert(icon_shape(shape, e, edge) == (edge > 144 ? 640 : 480));
        assert(!memcmp(shape, old, sizeof old));
        for (int i = 0; i < 12; ++i)
            for (int j = 0; j < 12; ++j) {
                int w = dims[i], h = dims[j], box[4];
                icon_bounds(box, edge, w, h);
                if (w <= 0 || h <= 0) w = h = edge;
                float scale = edge / (float)(w > h ? w : h);
                w = (int)floor((double)(w * scale) + .5);
                h = (int)floor((double)(h * scale) + .5);
                if (!w) w = 1;
                if (!h) h = 1;
                int x = (edge - w) / 2, y = (edge - h) / 2;
                assert(box[0] == x && box[1] == y && box[2] == x+w && box[3] == y+h);
            }
    }
}

static void results(void) {
    struct find_display shown = {}, reference = {};
    int rows[FIND_WORDS], ids[8];
    for (int turn = 0; turn < 180; ++turn) {
        bool expanded = turn % 2;
        int total = turn % 9, first = total > 3 ? 3 : total;
        int count = expanded ? total : first;
        for (int i = 0; i < total; ++i) ids[i] = (turn + i) % 11;
        int changes = find_changes(&reference, ids, count);
        find_rows(rows, &shown, ids, first, total, expanded);
        assert(rows[0] == (total > first) && rows[1] == count && rows[2] == !expanded);
        assert(rows[3] == (changes & 1));
        for (int i = 0; i < count; ++i)
            assert(rows[4+i] == ((changes >> (i+1) & 1) | (i == 0 ? 2 : 0) | (i < count-1 ? 4 : 0)));
    }
}

static void sheets(void) {
    struct catalog_text names[] = {{u"T",1},{u"O",1},{u"M",1},{u"A",1}};
    for (int n = 0; n <= 64; ++n) {
        for (int mode = 0; mode < 3; ++mode) {
            int data[900] = {}, old[900];
            int words = 11*n + 39 + (n > 26 ? n : 26);
            for (int i = 0; i < n; ++i) {
                int *a = data + i*8;
                a[SEC_FLAGS] = i % 5 == 3 ? SECTION_CONCEALED : 0;
                a[SEC_SCAN] = n-i-1;
                a[SEC_SCOPE] = i/2;
                a[SEC_BUCKET] = i/3;
                a[SEC_SELECTED] = -(i%4);
                a[SEC_LOW] = i;
            }
            for (int i = 0; i < 4; ++i) data[8*n + 5*i] = (int[]){-2,-1,-3,0}[i];
            int at = catalog_sections(data, words, n, names, 4, names, mode, true, 5);
            assert(at > 0);
            memcpy(old, data, sizeof data);
            int size = catalog_compact(data, at);
            assert(size > 0 && size < at && data[0] == old[at]);
            assert(data[2]-data[1] == old[at+2]-old[at+1] && data[4] == old[at+4]);
            assert(!memcmp(data+data[1], old+old[at+1], 4*(data[2]-data[1])));
            assert(!memcmp(data+data[3], old+old[at+3], 4*data[4]));
            for (int i = 0; i < data[0]; ++i) {
                int *row = data+5+3*i, *ref = old+at+5+3*i;
                assert(row[0] == ref[0] && row[2] == ref[2]);
                if (ref[1]) assert(!memcmp(data+row[1], old+ref[1], 4*ref[2]));
                else assert(!row[1]);
            }
        }
    }
}

static void framing(void) {
    float r[4];
    icon_frame(r, 800, 400, false, 0, 0, 0);
    assert(r[0]==-.5f && r[1]==0 && r[2]==1.5f && r[3]==1);
    icon_frame(r, 400, 800, true, 0, 2, 2);
    assert(r[0]==.25f && r[1]==0 && r[2]==.75f && r[3]==1);
    icon_frame(r, 400, 800, false, 100, -100, 100);
    assert(r[0]==-1 && r[1]==0 && r[2]==1 && r[3]==4);
}
int main(void) {
    framing();
    masks();
    geometry();
    results();
    sheets();
    puts("icon batches passed");
}
