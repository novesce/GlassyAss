// SPDX-License-Identifier: GPL-3.0-only
#include "control_edit.h"
#include "control_layout.h"
#include "gnu23.h"
#include "launcher_math.h"
#include "ported.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

// The fixed controls occupy two rows of large tiles. Three rows of
// shortcuts stay reserved, including the empty circles during editing.
struct control_edit_grid control_edit_grid(int width, int height, int short_side, bool tablet,
                                 int header, int footer, int margin) {
    int base = tablet ? short_side / 2 - 15 : short_side;
    if (base > width) base = width;
    if (base < 1) base = 1;
    int step = base >= 100 ? base / 100 : 1;
    for (int size = base;; size -= step) {
        int s = size * 18 / 100, g = size / 25, large = size * 2 / 5;
        int top = size / 10 + 4 * g + g / 2 + s / 2 - (tablet ? s : 0);
        if (top < header) top = header;
        int first = top + 2 * (large + g);
        int add = first + 2 * (s + g) + s + margin;
        if (add + footer <= height || size <= base / 2)
            return (struct control_edit_grid){(width - 2 * large - g) / 2, top, s, large,
                                         g, first, add, add + footer};
    }
}

struct control_edit_grid control_editor_layout(int width, int height, bool tablet, float density) {
    const int tap = ga_dp(48,density);
    // The board scrolls. Never shrink tiles just to fit an extra row;
    // reserve independent space for the page rail and each remove action.
    int usable = gnu_max(1,width-tap);
    int side = port_control_board_short_side(usable,height);
    struct control_edit_grid g = control_edit_grid(usable, height, side, tablet,
                                                    ga_dp(60,density),tap,ga_dp(16,density));
    if (g.small < tap) {
        int preferred = gnu_min(usable, (tap*100+17)/18);
        g = control_edit_grid(usable, preferred*3, preferred, false,
                              ga_dp(60,density),tap,ga_dp(16,density));
    }
    // The scrolling board begins below the fixed Android toolbar.
    int offset = ga_dp(12,density) - g.top;
    g.top += offset;
    g.tiles += offset;
    g.add += offset + 3*tap;
    g.height = g.add + tap;
    return g;
}

struct control_board control_board(const struct control_edit_grid *g, int available, int tap) {
    struct control_board b = {.padding = (int)(g->small * .22f),
                              .remove = tap,
                              .height = available > g->height ? available : g->height};
    int step = g->small + g->gap;
    for (int i = 0; i < CONTROL_SLOTS; ++i) {
        b.slots[i].x = g->left + i % CONTROL_COLUMNS * step;
        b.slots[i].y = g->tiles + i / CONTROL_COLUMNS * (step + tap);
    }
    return b;
}

// Entries are indices into the editor's immutable catalog. A drop exchanges
// two occupied slots; only removal compacts the remaining controls.
int control_change(int32_t order[CONTROL_SLOTS], int count, enum control_change change,
                   int position, int value) {
    if (count < 0 || count > CONTROL_SLOTS || position < 0 || position > count)
        return -1;
    if (change == CONTROL_SET) {
        if (value < 0 || position == CONTROL_SLOTS) return -1;
        for (int i = 0; i < count; ++i)
            if (order[i] == value && i != position) return -1;
        order[position] = value;
        return count + (position == count);
    }
    if (position == count) return -1;
    if (change == CONTROL_REMOVE) {
        memmove(order + position, order + position + 1,
                (size_t)(count - position - 1) * sizeof *order);
        order[--count] = 0;
        return count;
    }
    if (change != CONTROL_SWAP || value < 0 || value >= count) return -1;
    int32_t tmp = order[position];
    order[position] = order[value];
    order[value] = tmp;
    return count;
}

int control_edit_step(int32_t order[CONTROL_SLOTS], int count, enum control_change action,
                      int index, int value, const int32_t *original, int saved) {
    if (saved < 0 || saved > CONTROL_SLOTS || (saved && !original)) return -1;
    int n = control_change(order, count, action, index, value);
    if (n < 0) return -1;
    unsigned mask = 1u << index;
    if (action == CONTROL_SWAP) mask |= 1u << value;
    if (action == CONTROL_REMOVE) mask = (2u << count) - (1u << index);
    if (n > count) mask |= 1u << n;
    bool dirty = saved != n || (n && memcmp(order, original, sizeof *order * n));
    return n | (int)((mask & ((1u << CONTROL_SLOTS)-1)) << 4) | (dirty ? CONTROL_DIRTY : 0);
}

bool control_bindings(struct control_bindings *out, int result) {
    if (port_edit_failed(result)) return false;
    int count = port_edit_count(result), mask = port_edit_mask(result);
    if (count > CONTROL_SLOTS) return false;
    *out = (struct control_bindings){.count = count, .dirty = port_edit_changed(result)};
    for (int i = 0; port_edit_in_limit(i); ++i) {
        bool tile = port_edit_selected(i, count);
        out->earlier[i] = tile && port_edit_has_previous(i) ? port_edit_previous(i) : -1;
        out->later[i] = port_edit_has_next(i, count) ? port_edit_next(i) : -1;
        if (port_edit_available(mask, i)) continue;
        int j = out->updates++;
        out->update[j].index = i;
        out->update[j].kind = tile ? CONTROL_TILE : port_edit_separator(i, count) ? CONTROL_ADD : CONTROL_EMPTY;
    }
    return true;
}

int control_edit_page(int page, float down, float up, int threshold) {
    if (page < 0 || page > 2 || !(fabsf(up-down) > threshold)) return -1;
    return gnu_clamp(page + (down > up ? 1 : -1), 0, 2);
}

bool control_catalog_layout(struct control_catalog_layout *out, int count, int64_t bytes) {
    if (count < 0 || bytes < 8LL*count || bytes > INT32_MAX || bytes%2) return false;
    int text = port_controls_catalog_text_offset(count);
    *out = (struct control_catalog_layout){port_controls_catalog_ends_offset(count), text, ((int)bytes-text)/2};
    return true;
}

static bool valid(struct control_catalog c) {
    if (c.count < 0 || c.length < 0 || (c.count && (!c.ends || !c.matches)) ||
        (c.length && !c.text)) return false;
    int start = 0;
    for (int i = 0; i < c.count; ++i) {
        int end = c.ends[i];
        if (end < start || end > c.length) return false;
        start = end;
    }
    return start == c.length;
}

static bool contains(const uint16_t *label, int size, const uint16_t *query, int length) {
    for (int i = 0; i <= size - length; ++i) {
        if (label[i] == query[0] && label[i+length-1] == query[length-1] &&
            (length <= 2 || !memcmp(label+i+1, query+1, (size_t)(length-2)*sizeof *query)))
            return true;
    }
    return false;
}

int control_filter(struct control_catalog c, const uint16_t *query, int length,
                   const int32_t *order, int used) {
    if (!valid(c) || length < 0 || (length && !query) ||
        used < 0 || used > CONTROL_SLOTS || (used && !order)) return -1;
    int count = 0;
    for (int i = 0; i < c.count; ++i) {
        int j = 0;
        while (j < used && order[j] != i) ++j;
        if (j < used) continue; // replacement excludes the outgoing tile too
        int start = i ? c.ends[i-1] : 0, size = c.ends[i] - start;
        if (!length || (size >= length && contains(c.text+start, size, query, length)))
            c.matches[count++] = i;
    }
    return count;
}

static bool same_package(struct control_catalog c, int other, int start, int size) {
    int pos = other ? c.ends[other-1] : 0;
    return size == c.ends[other]-pos &&
           (!size || !memcmp(c.text+start, c.text+pos, (size_t)size * sizeof *c.text));
}

// Keep the first visible activity of each package. Compare the complete key
// on a hash collision. The output stays in launcher order, not hash order.
int control_packages(struct control_catalog c, const uint16_t *self, int length) {
    if (!valid(c) || length <= 0 || !self || (size_t)c.count > SIZE_MAX/2/sizeof(int32_t))
        return -1;
    if (!c.count) return 0;
    size_t capacity = (size_t)c.count * 2;
    int32_t *seen = calloc(capacity, sizeof *seen);
    int count = 0;
    for (int i = 0; i < c.count; ++i) {
        int start = i ? c.ends[i-1] : 0, size = c.ends[i] - start;
        size_t bytes = (size_t)size * sizeof *self;
        if (size == length && !memcmp(c.text+start, self, bytes)) continue;
        // Under memory pressure the already selected indices are sufficient.
        if (!seen) {
            int j = 0;
            while (j < count && !same_package(c, c.matches[j], start, size)) ++j;
            if (j == count) c.matches[count++] = i;
            continue;
        }
        uint32_t hash = 0;
        for (int j = start; j < c.ends[i]; ++j) hash = 31u*hash + c.text[j];
        size_t k = hash % capacity;
        while (seen[k]) {
            if (same_package(c, seen[k]-1, start, size)) break;
            if (++k == capacity) k = 0;
        }
        if (seen[k]) continue;
        seen[k] = i+1;
        c.matches[count++] = i;
    }
    free(seen);
    return count;
}


enum preview_symbol {
    AIRPLANE, WIFI, DATA, BLUETOOTH, HOTSPOT, SYNC, MUSIC, PREVIOUS, PLAY, NEXT,
    ROTATION, SILENT, BRIGHTNESS, VOLUME
};
enum preview_label {
    UNKNOWN, SECONDS, TIMEOUT, SONG, ARTIST, ELAPSED, REMAINING, NETWORK_LABELS
};
static constexpr uint32_t glass = 0x33efefef;

static void box(struct control_preview *p, float x, float y, float w, float h, float r, uint32_t color) {
    p->items[p->count++] = (struct control_preview_item){PREVIEW_BOX, color, x, y, x+w, y+h, r, 0};
}
static void symbol(struct control_preview *p, enum preview_symbol id, float cx, float cy, float size) {
    // Round origin and diameter separately. Rounding the far corner instead
    // shifts the centers of odd-sized artwork by half a pixel.
    int x = ga_round(cx-size/2), y = ga_round(cy-size/2), d = ga_round(size);
    p->items[p->count++] = (struct control_preview_item){PREVIEW_ICON, id, x, y, x+d, y+d, 0, 0};
}
static void caption(struct control_preview *p, int id, float x, float y, float size, bool bold) {
    p->items[p->count++] = (struct control_preview_item){
        bold ? PREVIEW_TITLE : PREVIEW_TEXT, id, x, y, 0, 0, size, 0};
}
static void bubble(struct control_preview *p, int id, float x, float y, float d, uint32_t color) {
    box(p, x-d/2, y-d/2, d, d, d/2, color);
    symbol(p, id, x, y, d*.52f);
}
static void meter(struct control_preview *p, float x, float y, float w, float h, float fraction, int id) {
    p->items[p->count++] = (struct control_preview_item){
        PREVIEW_METER, 0x55000000, x, y, x+w, y+h, w/2, y+h*(1-fraction)};
    symbol(p, id, x+w/2, y+h-w*.52f, w*.45f);
}
static void transport(struct control_preview *p, float x, float y, float w) {
    symbol(p, PREVIOUS, x+w*.22f, y, w*.13f);
    symbol(p, PLAY, x+w*.5f, y, w*.15f);
    symbol(p, NEXT, x+w*.78f, y, w*.13f);
}

static void preview_controls(struct control_preview *p, const struct control_edit_grid *g) {
    float x=g->left, y=g->top, s=g->small, b=g->large, gap=g->gap, step=s+gap;
    box(p,x,y,b,b,b*.23f,glass);
    bubble(p,AIRPLANE,x+b*.28f,y+b*.28f,b*.37f,0xd9ca4d02);
    bubble(p,DATA,x+b*.72f,y+b*.28f,b*.37f,0xd9237d12);
    bubble(p,WIFI,x+b*.28f,y+b*.72f,b*.37f,0xd90020d3);
    bubble(p,BLUETOOTH,x+b*.72f,y+b*.72f,b*.37f,glass);
    float music=x+b+gap;
    box(p,music,y,b,b,b*.23f,glass);
    box(p,music+b*.11f,y+b*.1f,b*.32f,b*.32f,b*.07f,glass);
    symbol(p,MUSIC,music+b*.27f,y+b*.26f,b*.18f);
    caption(p,UNKNOWN,music+b*.11f,y+b*.59f,b*.095f,true);
    transport(p,music,y+b*.79f,b);
    y+=b+gap;
    bubble(p,ROTATION,x+s/2,y+s/2,s,glass);
    bubble(p,SILENT,x+step+s/2,y+s/2,s,glass);
    meter(p,x+2*step,y,s,b,.2f,BRIGHTNESS);
    meter(p,x+3*step,y,s,b,.4f,VOLUME);
    y+=b-s;
    box(p,x,y,b,s,s/2,glass);
    caption(p,SECONDS,x+s*.39f,y+s*.45f,s*.23f,true);
    caption(p,TIMEOUT,x+s*.39f,y+s*.72f,s*.18f,false);
}

static void preview_music(struct control_preview *p) {
    box(p,0,0,300,506,30,glass);
    box(p,16,16,268,268,26,0xff4a3879);
    box(p,37,52,184,184,92,0xffed907e);
    box(p,90,103,169,156,78,0xff2c6593);
    symbol(p,MUSIC,156,154,85);
    caption(p,SONG,18,322,16,true);
    caption(p,ARTIST,18,343,13,false);
    box(p,18,359,264,6,3,glass);
    box(p,18,359,81,6,3,0xffffffff);
    caption(p,ELAPSED,18,383,11,false);
    caption(p,REMAINING,253,383,11,false);
    transport(p,12,422,276);
    symbol(p,VOLUME,25,475,16);
    box(p,45,472,218,6,3,glass);
    box(p,45,472,63,6,3,0xffffffff);
    symbol(p,VOLUME,278,475,20);
}

void control_preview(struct control_preview *p, const struct control_edit_grid *g,
                     int page, int width, int height, float density) {
    static_assert(PREVIEW_CAPACITY >= 30); // 27 controls, 18 music or 6 x 5 network
    *p = (struct control_preview){.scale=1};
    if (!page) {
        if (g) preview_controls(p,g);
        return;
    }
    if (page != 1 && page != 2) return;
    float ratio = page == 1 ? 1.69f : 1.41f;
    float top = ga_dp(64,density), available = height-top-ga_dp(12,density);
    float w = fminf(width-ga_dp(80,density),available/ratio);
    if (w <= 0) return;
    p->x = (width-w)/2;
    p->y = top+(available-w*ratio)/2;
    p->scale = w/300;
    if (page == 1) {
        preview_music(p);
        return;
    }
    static constexpr uint32_t colors[] = {
        0x44ffffff,0xff102dd0,0xff287925,0xff102dd0,0xff287925,0xff102dd0};
    for (int i=0; i<6; ++i) {
        float y=i*72;
        box(p,0,y,300,62,31,glass);
        bubble(p,i,31,y+31,38,colors[i]);
        caption(p,NETWORK_LABELS+2*i,55,y+26,13,true);
        caption(p,NETWORK_LABELS+2*i+1,55,y+44,13,false);
    }
}

int control_preview_words(int32_t *out, const struct control_preview *p, int page) {
    static_assert(sizeof *p == (4 + 8*PREVIEW_CAPACITY)*sizeof *out &&
                  sizeof(struct control_preview_item) == 8*sizeof *out);
    int words = 4 + 8*p->count;
    memcpy(out, p, words*sizeof *out);
    for (int j = 0, i = 4; j < p->count; ++j, i += 8) {
        const struct control_preview_item *a = &p->items[j];
        if (a->op == PREVIEW_ICON) {
            int id = a->value;
            out[i+2] = port_preview_left(a->x);
            out[i+3] = port_preview_top(a->y);
            out[i+4] = port_preview_right(a->right);
            out[i+5] = port_preview_bottom(a->bottom);
            out[i+6] = port_preview_is_control(id) ? 0xffffd60a : port_preview_is_first_page(id, page) ? 0xff64d2ff : 0xffffffff;
        } else if (a->op == PREVIEW_TITLE || a->op == PREVIEW_TEXT) {
            out[i+7] = port_preview_title(a->op) ? 0xffffffff : 0xcfffffff;
        }
    }
    return words;
}

int control_preview_background(int32_t out[PREVIEW_WORDS], int32_t grid[7]) {
    struct control_edit_grid g={.left=grid[0],.top=grid[1],.small=grid[2],.large=grid[3],.gap=grid[4]};
    struct control_preview p;
    control_preview(&p,&g,0,0,0,0);
    float scale=grid[5]/100.f;
    memcpy(grid,&scale,sizeof scale);
    grid[1]=0x40ffffff;
    grid[2]=g.small/2;
    grid[3]=0xff16161a;
    grid[4]=18;
    return control_preview_pack(out,&p,0);
}

int control_navigate(int page, int request, float down, float y, float density, bool reduced) {
    if (page < 0 || page > 2) return CONTROL_KEEP;
    if (request == CONTROL_PROBE) {
        // Inclusive interception at 20dp, exclusive page change at 44dp.
        if (fabsf(y-down) < ga_dp(20,density)) return CONTROL_KEEP;
        if (page) return CONTROL_CAPTURE;
        return down > y ? CONTROL_SCROLL_DOWN : CONTROL_SCROLL_UP;
    }
    int target = request == CONTROL_RELEASE
        ? control_edit_page(page,down,y,ga_dp(44,density)) : request;
    if (target < 0 || target > 2) return CONTROL_KEEP;
    if (target == page || reduced) return target;
    return target | (target > page ? CONTROL_FORWARD : CONTROL_BACK);
}

int control_preview_pack(int32_t out[PREVIEW_WORDS], const struct control_preview *p, int page) {
    int32_t src[PREVIEW_WORDS];
    int end = control_preview_words(src,p,page);
    memcpy(out,src,3*sizeof *src);
    int at = 4;
    for (int i=4; i<end; i+=8) {
        int op = src[i];
        out[at++] = op;
        if (op == PREVIEW_ICON) continue;
        out[at++] = src[port_offset_1(i)];
        if (op == PREVIEW_TEXT || port_control_preview_title(op)) {
            out[at++] = src[port_offset_7(i)];
            out[at++] = src[port_offset_6(i)];
            out[at++] = src[port_offset_2(i)];
            out[at++] = src[port_offset_3(i)];
        } else {
            out[at++] = src[port_offset_2(i)];
            out[at++] = src[port_offset_3(i)];
            out[at++] = src[port_offset_4(i)];
            out[at++] = src[port_offset_5(i)];
            out[at++] = src[port_offset_6(i)];
            if (port_control_preview_meter(op)) out[at++] = src[port_offset_7(i)];
        }
    }
    out[3] = at;
    for (int i=4; i<end; i+=8) {
        if (src[i] != PREVIEW_ICON) continue;
        out[at++] = src[port_offset_1(i)];
        out[at++] = src[port_offset_6(i)];
        out[at++] = src[port_offset_2(i)];
        out[at++] = src[port_offset_3(i)];
        out[at++] = src[port_offset_4(i)];
        out[at++] = src[port_offset_5(i)];
        struct control_pose pose=control_pose(src[i+2],src[i+3],src[i+4],src[i+5]);
        memcpy(out+at,&pose,sizeof pose);
        at+=3;
    }
    return at;
}
