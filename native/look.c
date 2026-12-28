// SPDX-License-Identifier: GPL-3.0-only
#include "ported.h"
#include "look.h"
#include "prefsmodel.h"
#include <string.h>
#include <limits.h>

void look_mix(int32_t v[static LK_COUNT],const int32_t source[static LK_COUNT],unsigned mask) {
    if(v==source) return;
    if(mask&LK_MIX_COLORS) {
        v[LK_WASH]=source[LK_WASH];
        memcpy(v+LK_INK,source+LK_INK,(LK_DIAL-LK_INK)*sizeof(*v));
    }
    if(mask&LK_MIX_MATERIALS)
        memcpy(v+LK_OFFSET,source+LK_OFFSET,(LK_COUNT-LK_OFFSET)*sizeof(*v));
    if(mask&LK_MIX_ICONS)
        memcpy(v,source,LK_WASH*sizeof(*v));
    if(mask&LK_MIX_WIDGETS)
        memcpy(v+LK_DIAL,source+LK_DIAL,(LK_OFFSET-LK_DIAL)*sizeof(*v));
    if(mask&LK_MIX_MOTION)
        memcpy(v+LK_TRANSITION,source+LK_TRANSITION,(LK_INK-LK_TRANSITION)*sizeof(*v));
}

bool look_copy_surface(int32_t v[static LK_COUNT],unsigned from,unsigned to) {
    if(from>=LK_AREAS || to>=LK_AREAS) return false;
    // A linked source resolves to All, which can itself be the destination.
    if(from!=to)
        memmove(v+LK_OFFSET+to*LK_STRIDE,look_surface(v,from),LK_STRIDE*sizeof(*v));
    return true;
}

// Keep each material recipe atomic. Preserve all unmentioned user controls,
// including a linked surface's effective values before the first override.
bool look_recipe(int32_t v[static LK_COUNT],unsigned area,unsigned index) {
    struct recipe {
        uint32_t tint,end;
        uint8_t mode,pattern,depth,grain,opacity;
    };
    static constexpr struct recipe recipes[] = {
        {0xff53c9df,0xff285fab,LK_GLASS,0,20,28,24},
        {0xffcb8174,0xff633a44,LK_CLAY,3,20,28,92},
        {0xff333840,0xff090e19,LK_METAL,9,45,28,92},
        {0xffe5deff,0xffd6fafb,LK_PEARL,6,20,28,92},
        {0xffce8846,0xff78462e,LK_GRADIENT,11,20,64,92},
        {0xff405d91,0xff16274e,LK_MATTE,1,20,28,92}
    };
    if (index>=gnu_countof(recipes) || area>=LK_AREAS) return false;
    auto r=recipes[index];
    look_edit(v,LK_FINISH,area,0,r.mode);
    int32_t *p=v+LK_OFFSET+area*LK_STRIDE;
    p[LK_PATTERN]=r.pattern;
    p[LK_TINT]=r.tint;
    p[LK_END]=r.end;
    p[LK_DEPTH]=r.depth;
    p[LK_GRAIN]=r.grain;
    p[LK_OPACITY]=r.opacity;
    p[LK_PIGMENT]=0;
    return true;
}

static void link_area(int32_t *p) {
    memset(p,0,LK_STRIDE*sizeof(*p));
    p[LK_MODE]=-1;
}
static void match(int32_t *v,int32_t color) {
    v[LK_ACCENT]=v[LK_SWITCH]=v[LK_RADIO]=v[LK_METER]=v[LK_MONTH]=v[LK_HAND]=v[LK_DOT]=color;
}
static void finish(int32_t *p,int mode) {
    p[LK_MODE]=mode;
    p[LK_OPACITY]=mode==LK_GLASS ? 38 : 100;
    p[LK_SHINE]=mode==LK_GLOSS ? 62 : mode==LK_PEARL ? 35 : mode==LK_CLAY ? 58 : 0;
    p[LK_STROKE]=mode==LK_OUTLINE ? 15 : 0;
}
static constexpr int32_t base[LK_STRIDE]={LK_ORIGINAL,(int32_t)0xff257eaa,(int32_t)0xff6436ad,
        38,135,0,-1,0,14,100,0,35,0,0,0};
static void preset(int32_t *v,unsigned index) {
    struct style { uint32_t accent,sky,end,mode; };
    static constexpr struct style styles[]={
        {0,0,0,0},{0xff42edd2,0xff09667a,0xff142d59,LK_GLASS},
        {0xffffb274,0xff982d58,0xff5b348a,LK_GRADIENT},
        {0xffd3d9ec,0xff17191d,0xff485061,LK_MATTE},
        {0xffef9cff,0xff783989,0xff313275,LK_PEARL},
        {0xff6ed1ff,0xff14315e,0xff5099dc,LK_GRID},
        {0xffffab7c,0xff593132,0,LK_CLAY}
    };
    static_assert(sizeof styles/sizeof *styles==LK_PRESETS);
    memset(v,0,sizeof(LookValues));
    v[LK_SIZE]=v[LK_FONT]=100;
    v[LK_LABELS]=v[LK_SHADOW]=v[LK_TRANSITION]=v[LK_SECONDS]=v[LK_CAPTIONS]=1;
    v[LK_FRAME]=6;
    int32_t *p=v+LK_OFFSET;
    memcpy(p,base,sizeof base);
    for(unsigned i=1;i<LK_AREAS;i++) p[i*LK_STRIDE]=-1;
    if(!index) return;
    const uint32_t accent=styles[index].accent;
    match(v,accent);
    v[LK_SKY]=styles[index].sky;
    finish(p,styles[index].mode);
    if(index==6) {
        v[LK_MONTH]=0xff70291a; v[LK_WEEKEND]=0xffffe2c9; v[LK_WASH]=49;
        p[LK_TINT]=0xffb86854; p[LK_PATTERN]=3; p[LK_DEPTH]=14;
    } else {
        v[LK_WASH]=index==3 ? 68 : 27;
        v[LK_ICON]=accent; v[LK_ICON_MODE]=index==3;
        p[LK_TINT]=styles[index].sky; p[LK_END]=styles[index].end;
        p[LK_EDGE]=accent; p[LK_STROKE]=8;
    }
}
bool look_edit(int32_t v[static LK_COUNT],unsigned op,unsigned area,unsigned key,int32_t value) {
    if(area>=LK_AREAS || key>=LK_STRIDE) return false;
    int32_t *p=v+LK_OFFSET+area*LK_STRIDE;
    switch(op) {
    case LK_STYLE_SAMPLE: {
        if((unsigned)value>=LK_PRESETS) return false;
        // Preserve layout, actions and widget options without copying the materials.
        int32_t keep[LK_OFFSET];
        memcpy(keep,v,sizeof keep);
        preset(v,value);
        memcpy(v,keep,LK_ICON_MODE*sizeof(*v));
        memcpy(v+LK_TRANSITION,keep+LK_TRANSITION,(LK_INK-LK_TRANSITION)*sizeof(*v));
        memcpy(v+LK_DIAL,keep+LK_DIAL,(LK_OFFSET-LK_DIAL)*sizeof(*v));
        return true;
    }
    case LK_PRESET:
        if((unsigned)value>=LK_PRESETS) return false;
        preset(v,value);
        return true;
    case LK_MATCH: match(v,value); return true;
    case LK_LINK: if(area) link_area(p); return true;
    case LK_LINK_ALL:
        for(unsigned i=1;i<LK_AREAS;i++) link_area(v+LK_OFFSET+i*LK_STRIDE);
        return true;
    case LK_RESET_COLORS:
        v[LK_SKY]=v[LK_INK]=v[LK_SHADE]=v[LK_WASH]=0;
        memset(v+LK_PEBBLE,0,(LK_METER-LK_PEBBLE+1)*sizeof(*v));
        memset(v+LK_PANEL,0,(LK_SUB-LK_PANEL+1)*sizeof(*v));
        return true;
    case LK_SET: case LK_FINISH: case LK_TEXTURE_SAMPLE: case LK_TEXTURE: case LK_PICTURE:
        break;
    default: return false;
    }
    if(p[LK_MODE]<0 && area) memcpy(p,v+LK_OFFSET,LK_STRIDE*sizeof(*v));
    if(op==LK_SET) p[key]=value;
    else if(op==LK_FINISH) finish(p,value);
    else if(op==LK_PICTURE) {
        p[LK_PATTERN]=LK_IMAGE; p[LK_PHOTO]=value; p[LK_GRAIN]=72; p[LK_DEPTH]=90;
    } else {
        if(op==LK_TEXTURE_SAMPLE) { p[LK_DEPTH]=85; p[LK_GRAIN]=30; }
        else if(!p[LK_PATTERN] || p[LK_PATTERN]==LK_IMAGE) { p[LK_DEPTH]=50; p[LK_GRAIN]=32; }
        p[LK_PATTERN]=value;
    }
    return true;
}

[[gnu::const, gnu::always_inline]]
static inline int brightness(uint32_t c) {
    return (54*(c>>16&255)+183*(c>>8&255)+19*(c&255))>>8;
}
// Negative keys encode surface contrast. Positive keys select the settings palette.
int32_t look_contrast(const int32_t *v,int key,int32_t fallback) {
    if(key<0 && key>=-LK_AREAS) {
        const int32_t *p=look_surface(v,-key-1);
        int mode=p[LK_MODE];
        if(mode==LK_ORIGINAL || mode==LK_BARE || mode==LK_OUTLINE || p[LK_OPACITY]<64) return fallback;
        int light=brightness(p[LK_TINT]);
        if(mode>=LK_GRADIENT && mode<=LK_GRID) light=(light+brightness(p[LK_END]))/2;
        return light<142;
    }
    if(key==LK_TEXT) {
        if(v[LK_TEXT]) return v[LK_TEXT];
        int32_t color=v[LK_CARD]?v[LK_CARD]:v[LK_PANEL];
        return !color ? fallback : brightness(color)<142 ? -1 : (int32_t)0xff101219;
    }
    if(key!=LK_CARD && key!=LK_PANEL) return fallback;
    if(v[key]) return v[key];
    int32_t other=v[key==LK_CARD?LK_PANEL:LK_CARD];
    bool dark=brightness(other)<142;
    if(!other || dark==(brightness(fallback)<142)) return fallback;
    return dark ? (key==LK_CARD?0xff292931:0xff141418) : (key==LK_CARD?0xffffffff:0xfff2f1f6);
}

static bool accept(int32_t *v,unsigned i,int32_t n) {
    static constexpr uint8_t lo[]={80,0,LK_FONT_MIN,0,0,0,0,1,0,0,0};
    static constexpr uint8_t hi[]={120,1,LK_FONT_MAX,2,3,2,100,5,1,6,6};
    static constexpr int32_t limit[]={LK_CLAY,-1,-1,100,360,100,-1,50,128,100,LK_IMAGE,100,INT32_MAX,-1,-1};
    static_assert(sizeof lo==LK_INK && sizeof hi==LK_INK && sizeof limit/sizeof *limit==LK_STRIDE);
    bool opaque=(uint32_t)n>>24==255;
    if(i<LK_INK) {
        if(n<lo[i] || n>hi[i]) return false;
    } else if(i<LK_DIAL) {
        if(n && !opaque) return false;
    } else if(i<LK_OFFSET) {
        if((uint32_t)n>(i==LK_FRAME?16u:i==LK_DIAL?2u:1u)) return false;
    } else {
        unsigned k=(i-LK_OFFSET)%LK_STRIDE;
        if(k==LK_MODE && n==-1 && i>LK_OFFSET) { link_area(v+i); return true; }
        if(k && v[i-k]==-1) return true;
        if(limit[k]<0) {
            if(!opaque && !(n==0 && (k==LK_PIGMENT || k==LK_LIGHT))) return false;
        } else if(n<0 || n>limit[k] || (k==LK_GRAIN && n<3)) return false;
    }
    v[i]=n;
    return true;
}

// Single pass. Values are signed decimal Java ints, including MIN_VALUE.
// Only publish the completed array on success. No temporary strings or libc locale.
bool look_decode(int32_t *restrict v,const char *restrict code,size_t length) {
    if(length<3+2*LK_COUNT || length>LK_LIMIT || memcmp(code,"GA1",3)) return false;
    const char *p=code+3,*end=code+length;
    for(unsigned i=0;i<LK_COUNT;i++) {
        if(p==end || *p++!=',' || p==end) return false;
        bool neg=*p=='-';
        if(neg || *p=='+') p++;
        if(p==end || (unsigned)(*p-'0')>9) return false;
        uint32_t a=0;
        do {
            unsigned d=*p++-'0';
            if(a>214748364u || (a==214748364u && d>7u+neg)) return false;
            a=a*10+d;
        } while(p!=end && (unsigned)(*p-'0')<=9);
        if(!accept(v,i,(int32_t)(neg?0u-a:a))) return false;
    }
    return p==end;
}
size_t look_encode(const int32_t *restrict v,char *restrict code) {
    memcpy(code,"GA1",3);
    char *p=code+3;
    for(unsigned i=0;i<LK_COUNT;i++) {
        int32_t n=v[i];
        *p++=',';
        if(n<0) *p++='-';
        uint32_t a=n<0 ? 0u-(uint32_t)n : (uint32_t)n;
        char *start=p;
        do { *p++=(char)('0'+a%10); a/=10; } while(a);
        for(char *last=p-1;start<last;start++,last--) {
            char c=*start; *start=*last; *last=c;
        }
    }
    *p=0;
    return (size_t)(p-code);
}

// Overlay only explicit preferences. The paired backgrounds and foreground
// all resolve against the *original* overrides, never against each other.
void look_theme(struct prefs_theme *t, const int32_t *v) {
    t->ink=look_contrast(v,LK_TEXT,t->ink);
    t->background=look_contrast(v,LK_PANEL,t->background);
    t->fill=look_contrast(v,LK_CARD,t->fill);
    if(v[LK_PANEL] || v[LK_CARD]) t->fade=t->background & 0xffffff;
    if(v[LK_SUB]) t->detail=t->muted=v[LK_SUB];
    if(v[LK_SWITCH]) t->track_on=v[LK_SWITCH];
}

struct look_step look_history(int cursor, int direction) {
    unsigned next=(unsigned)cursor>>16, redo=cursor>>8&255, undo=cursor&255;
    if(next>=LK_STEPS || undo+redo>LK_STEPS || (direction<0 && !port_look_can_undo(cursor)) ||
       (direction>0 && !port_look_can_redo(cursor)))
        return (struct look_step){cursor,-1};
    if(direction<0) {
        next=next ? next-1 : LK_STEPS-1;
        undo--; redo++;
    } else if(direction>0) {
        redo--; undo++;
    } else {
        if(undo<LK_STEPS) undo++;
        redo=0;
    }
    int index=next;
    if(direction>=0) next=(next+1)%LK_STEPS;
    return (struct look_step){next<<16|redo<<8|undo,index};
}

static int preview_target(struct look_action a,int focus) {
    if(a.page==LK_MATERIALS) return a.area;
    if(port_custom_widget_page(a.page)) return port_custom_widget_target(a.slot);
    if(a.page==LK_COLORS) switch(focus) {
        case LK_PEBBLE: case LK_DOT: case LK_RESULT: return LK_SEARCH;
        case LK_FOLDER: return LK_FOLDERS;
        case LK_LIBRARY: return LK_SHELF;
    }
    return LK_DOCK;
}

void look_plan(struct look_editor *e, const int32_t *v, const int32_t *before, struct look_action a) {
    if((unsigned)a.area>=LK_AREAS || (unsigned)a.slot>1) return;
    int flags=memcmp(v,before,sizeof(LookValues)) ? LK_DIRTY : 0;
    if(v[LK_SIZE]!=before[LK_SIZE] || v[LK_LABELS]!=before[LK_LABELS]) flags|=LK_REFLOW;
    e->overrides=0;
    for(int i=1;i<LK_AREAS;i++)
        e->overrides+=v[port_look_record_start(i)]>=0;
    if(port_look_can_link(a.area) && v[port_look_record_start(a.area)]<0) flags|=LK_LINKED;
    const int32_t *p=look_surface(v,a.area);
    int mode=p[LK_MODE];
    if(mode!=LK_ORIGINAL && !port_custom_is_bare(mode)) {
        flags|=LK_EDGES;
        if(!port_custom_is_glass(mode)) flags|=LK_RADIUS;
        if(mode!=LK_OUTLINE) {
            flags|=LK_PALETTE;
            if(mode!=LK_GLASS && mode!=LK_MATTE && mode!=LK_CLAY) flags|=LK_SECOND;
            if(p[LK_PATTERN]) flags|=LK_HAS_TEXTURE;
            if(p[LK_PATTERN] || (mode>=LK_METAL && mode<=LK_GRID)) flags|=LK_TILE_SIZE;
        }
    }
    if(v[LK_DIAL]!=2) {
        flags|=LK_CLOCK_FACE;
        if(v[LK_SECONDS]) flags|=LK_SECOND_HAND;
    }
    if(v[LK_CAPTIONS]) {
        flags|=LK_WIDGET_NAMES;
        if(!v[LK_LABELS]) flags|=LK_LABEL_HINT;
    }
    if(v[LK_ICON_MODE]==2) flags|=LK_ICON_TINT;
    if(v[LK_LABELS]) {
        flags|=LK_ICON_NAMES;
        if(v[LK_SHADOW]) flags|=LK_SHADOW_COLOR;
    }
    if(port_custom_has_controls(a.page)) flags|=LK_CONTROLS;
    if(port_custom_is_glass(mode)) flags|=LK_TINTED;
    if(port_custom_is_clay(mode)) flags|=LK_RAISED;
    if(port_custom_image_pattern(p[LK_PATTERN])) flags|=LK_IMAGE_PATTERN;
    if(port_look_can_undo(e->cursor)) flags|=LK_CAN_UNDO;
    if(port_look_can_redo(e->cursor)) flags|=LK_CAN_REDO;
    e->flags=flags;
    e->target=preview_target(a,e->focus);
}

// Like the old insertion-ordered set, choosing an existing swatch does not
// promote it. Recent colors are local to the session and survive undo/reset.
static void remember(struct look_editor *e,int32_t color) {
    for(int i=0;i<e->count;i++) if(e->recent[i]==color) return;
    if(e->count==LK_RECENT) {
        --e->count;
        memmove(e->recent,e->recent+1,e->count*sizeof(*e->recent));
    }
    e->recent[e->count++]=color;
}

bool look_apply(struct look_editor *e,int32_t *v,struct look_action a,const int32_t *replacement) {
    if((unsigned)a.area>=LK_AREAS || (unsigned)e->count>LK_RECENT) return false;
    switch(a.op) {
    case LK_REPLACE:
        if(!replacement) return false;
        memcpy(v,replacement,sizeof(LookValues));
        break;
    case LK_GLOBAL:
        if((unsigned)a.key>=LK_OFFSET || !accept(v,a.key,a.value)) return false;
        if(a.key>=LK_INK && a.key<LK_DIAL) e->focus=a.key;
        break;
    case LK_DEFAULT_FIELD:
        if((unsigned)a.key>=LK_STRIDE) return false;
        look_edit(v,LK_SET,a.area,a.key,base[a.key]);
        break;
    default:
        if(!look_edit(v,a.op,a.area,a.key,a.value)) return false;
        if(a.op==LK_MATCH) e->focus=LK_ACCENT;
    }
    if(a.remember) remember(e,a.value);
    return true;
}

struct look_span look_span(const int32_t *v, struct look_action a, bool continuing) {
    if ((unsigned)a.area >= LK_AREAS || !port_style_marks_history(continuing, a.op)) return (struct look_span){};
    switch (a.op) {
    case LK_GLOBAL: return (struct look_span){a.key, 1};
    case LK_MATCH: return (struct look_span){LK_DOT, LK_HAND - LK_DOT + 1};
    case LK_RESET_COLORS: return (struct look_span){LK_WASH, LK_SHADE - LK_WASH + 1};
    case LK_LINK_ALL: return (struct look_span){LK_OFFSET + LK_STRIDE, (LK_AREAS - 1) * LK_STRIDE};
    case LK_SET: case LK_DEFAULT_FIELD: case LK_LINK: case LK_FINISH:
    case LK_TEXTURE: case LK_TEXTURE_SAMPLE: case LK_PICTURE: {
        if ((unsigned)a.key >= LK_STRIDE) return (struct look_span){};
        int start = port_look_record_start(a.area);
        // The first edit of a linked area materializes the entire record.
        if ((a.op == LK_SET || a.op == LK_DEFAULT_FIELD) && v[start] >= 0)
            return (struct look_span){start + a.key, 1};
        return (struct look_span){start, LK_STRIDE};
    }
    default: return (struct look_span){0, LK_COUNT};
    }
}

// Identical tags at both ends allow constant-time traversal in either
// direction. Redo swaps values in place. Branching overwrites the redo tail.
static bool valid_log(const int32_t *log, int words) {
    return words >= 5 && words <= LK_LOG_MAX && (unsigned)log[0] < (unsigned)(words - 2)
        && (unsigned)log[1] <= (unsigned)(words - 2);
}

bool look_log_mark(int32_t *log, int words, int cursor, struct look_span span, const int32_t *old) {
    if (!valid_log(log, words) || span.first < 0 || span.count <= 0 ||
        span.count > LK_COUNT || span.first > LK_COUNT - span.count) return false;
    int cap = words - 2, head = log[0], used = log[1];
    int32_t *data = log + 2;
    if ((cursor & 255) == LK_STEPS) {
        unsigned drop = ((unsigned)data[head] >> 8) + 2;
        if (drop > (unsigned)used) return false;
        used -= drop;
        head = (head + drop) % cap;
    }
    if (used + span.count + 2 > cap) return false;
    int pos = head + used, tag = span.first | (span.count << 8);
    data[pos++ % cap] = tag;
    for (int i = 0; i < span.count; ++i) data[pos++ % cap] = old[i];
    data[pos % cap] = tag;
    log[0] = head;
    log[1] = used + span.count + 2;
    return true;
}

bool look_log_swap(int32_t *log, int words, bool redo, int32_t *live) {
    if (!valid_log(log, words)) return false;
    int cap = words - 2, end = log[0] + log[1] + cap;
    int32_t *data = log + 2;
    unsigned tag = data[(end - !redo) % cap];
    int start = tag & 255, count = tag >> 8;
    if (!count || start + count > LK_COUNT || count + 2 > (redo ? cap - log[1] : log[1])) return false;
    int pos = redo ? end + 1 : end - count - 1;
    for (int i = 0; i < count; ++i) {
        int index = (pos + i) % cap;
        int32_t value = data[index];
        data[index] = live[start + i];
        live[start + i] = value;
    }
    log[1] += redo ? count + 2 : -count - 2;
    return true;
}

void look_log_grow(int32_t *out, const int32_t *log, int words) {
    if (!valid_log(log, words)) return;
    out[0] = 0;
    out[1] = log[1];
    for (int i = 0; i < log[1]; ++i) out[2+i] = log[2 + (log[0]+i) % (words-2)];
}
