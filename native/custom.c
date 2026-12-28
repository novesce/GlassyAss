// SPDX-License-Identifier: GPL-3.0-only
#include "gnu23.h"
#include "custom.h"
#include "look.h"
#include "ported.h"
#include <math.h>

// Only six ASCII digits, with one optional leading '#'. Zero is an invalid
// sentinel distinct from every opaque color (including black and white).
uint32_t custom_parse(const uint16_t *text, size_t n) {
    if (!text || (n != 6 && n != 7) || (n == 7 && text[0] != '#')) return 0;
    uint32_t rgb = 0;
    for (size_t i = n - 6; i < n; ++i) {
        unsigned c = text[i], hex = c - '0';
        if (hex > 9) {
            unsigned letter = (c | 32u) - 'a';
            if (letter > 5) return 0;
            hex = letter + 10;
        }
        rgb = (rgb << 4) | hex;
    }
    return rgb | 0xff000000u;
}

void custom_code(char *dst, uint32_t color) {
    dst[0] = '#';
    for (int i = 6; i; --i, color >>= 4)
        dst[i] = "0123456789ABCDEF"[color & 15];
}

// Android supplies the unrounded colorToHSV result. Only replace the channel
// that moved. Reconstructing from the three bar positions loses hue at gray,
// saturation at black, and precision on every subsequent drag.
struct custom_picker custom_picker(const float *hsv, int channel, int progress) {
    // Hue affects both ramps. Saturation affects only the value ramp.
    // Moving brightness needs neither gradient to be rebuilt.
    static constexpr int changes[] = {
        CUSTOM_HUE | CUSTOM_SAT_RAMP | CUSTOM_VALUE_RAMP,
        CUSTOM_SATURATION | CUSTOM_VALUE_RAMP, CUSTOM_BRIGHTNESS
    };
    struct custom_picker p = {.changed = (unsigned)channel < 3 ? changes[channel] :
        changes[0] | changes[1] | changes[2]};
    for (int i = 0; port_picker_more_channels(i); ++i) {
        int scale = port_picker_is_hue(i) ? 1 : 100, max = port_picker_channel_max(i);
        float value = channel == i ? gnu_clamp(progress, 0, max) / (float)scale : hsv[i];
        p.hsv[i] = value;
        p.progress[i] = (int)roundf(value * scale);
    }
    p.brightness[0] = p.saturation[0] = p.hsv[0];
    p.saturation[1] = p.saturation[2] = p.brightness[2] = 1;
    p.brightness[1] = p.hsv[1];
    return p;
}

uint64_t custom_picker_updates(const struct custom_picker *p) {
    uint64_t list = port_prefs_picker_value_changed(p->changed) ? 5 : 0;
    if (port_prefs_picker_sat_changed(p->changed)) list = (list << 12) | 4;
    for (int i = 2; i >= 0; --i)
        if (port_prefs_picker_channel_changed(p->changed, i))
            list = (list << 12) | ((unsigned)p->progress[i] << 3) | (unsigned)(i+1);
    return list;
}

struct custom_layout custom_layout(int width, int height, int insets, float d, float font_scale) {
    bool pinned = height - insets >= (int)roundf(490 * d);
    return (struct custom_layout){
        // The original comparison promoted fontScale to double.
        .columns = width < (int)roundf(340 * d) || font_scale > 1.2 ? 2 : 3,
        .pinned = pinned,
        .height = pinned ? gnu_min((int)roundf(132 * d), height / 6) : (int)roundf(106 * d),
    };
}

static bool grid_cells(int32_t *cells, int size, int columns, int selected, int sample_base, bool finishes) {
    static_assert((int)CUSTOM_CELLS == LK_IMAGE && LK_IMAGE > (int)LK_CLAY && LK_IMAGE >= LK_PRESETS);
    if (!cells || size < 1 || size > CUSTOM_CELLS || columns < 1 || columns > CUSTOM_CELLS)
        return false;
    bool tiles = sample_base >= 0;
    for (int i = 0, at = 0; port_custom_more_cells(i, size); ++i, at += CUSTOM_CELL_WORDS) {
        int column = i % columns;
        bool active = port_customize_selected(i, selected);
        cells[at] = column == 0;
        cells[port_offset_1(at)] = i == size - 1 ? port_customize_gap(columns, column + 1) : 0;
        cells[port_offset_2(at)] = active;
        cells[port_offset_3(at)] = tiles ? port_customize_tile_color(i, selected) : port_customize_color(active);
        cells[port_offset_4(at)] = tiles && (!finishes || port_prefs_finish_change(i, selected))
            ? port_customize_index(sample_base, i) : -1;
    }
    return true;
}

bool custom_grid(int32_t *cells, int size, int columns, int selected, int sample_base) {
    return grid_cells(cells, size, columns, selected, sample_base, false);
}

struct custom_panel custom_panel(const int32_t *draft, unsigned area, int flags, int overrides) {
    if (!draft || area >= LK_AREAS) return (struct custom_panel){};
    const int32_t *s = look_surface(draft, area);
    int mode = s[LK_MODE], actions = 0;
    if (!(flags & LK_EDGES)) actions |= CUSTOM_PROMPT_COLORS | CUSTOM_PROMPT_TEXTURE;
    if (!(flags & LK_PALETTE)) actions |= CUSTOM_PROMPT_TEXTURE;
    if (area != LK_ALL) {
        if (!(flags & LK_LINKED)) actions |= CUSTOM_LINK_ONE;
    } else if (overrides > 0) actions |= CUSTOM_LINK_ALL;

    struct range { uint8_t op, key, min; uint16_t max; };
    static constexpr struct range ranges[CUSTOM_SLIDERS] = {
        [CUSTOM_OPACITY] = {LK_SET, LK_OPACITY, 0, 100},
        [CUSTOM_SHINE] = {LK_SET, LK_SHINE, 0, 100},
        [CUSTOM_ANGLE] = {LK_SET, LK_ANGLE, 0, 360},
        [CUSTOM_CURVE] = {LK_SET, LK_CURVE, 0, 100},
        [CUSTOM_STROKE] = {LK_SET, LK_STROKE, 0, 50},
        [CUSTOM_DEPTH] = {LK_SET, LK_DEPTH, 0, 100},
        [CUSTOM_GRAIN] = {LK_SET, LK_GRAIN, 3, 128},
        [CUSTOM_WASH] = {LK_GLOBAL, LK_WASH, 0, 100},
        [CUSTOM_FRAME] = {LK_GLOBAL, LK_FRAME, 0, 16},
        [CUSTOM_SIZE] = {LK_GLOBAL, LK_SIZE, 80, 120},
        [CUSTOM_FONT] = {LK_GLOBAL, LK_FONT, LK_FONT_MIN, LK_FONT_MAX},
    };
    struct custom_panel p = {.mode = mode, .pattern = s[LK_PATTERN],
                             .photo = s[LK_PHOTO], .actions = actions};
    for (int i = 0; i < CUSTOM_SLIDERS; ++i) {
        auto r = ranges[i];
        int min = i == CUSTOM_STROKE && mode == LK_OUTLINE ? 1 : r.min;
        const int32_t *values = r.op == LK_GLOBAL ? draft : s;
        p.sliders[i] = (struct custom_slider){r.op, r.key, min, r.max - min, values[r.key]};
    }
    return p;
}

static void add_ink(struct custom_swatch *out, int *count, const int32_t *v,
                    const int32_t *defaults, int key) {
    int32_t value = v[key] ? v[key] : defaults[port_look_color_index(key)];
    out[(*count)++] = (struct custom_swatch){value, key, LK_GLOBAL, LK_GLOBAL, !v[key]};
}

static void add_surface(struct custom_swatch *out, int *count, const int32_t *s, int field) {
    bool automatic = (field == LK_LIGHT || field == LK_PIGMENT) && !s[field];
    out[(*count)++] = (struct custom_swatch){automatic ? -1 : s[field], field, LK_SET,
                                           LK_DEFAULT_FIELD, automatic};
}

int custom_colors(struct custom_swatch *out, const int32_t *v, const int32_t *defaults,
                  int page, unsigned area, const int32_t *bindings, int count) {
    if (area >= LK_AREAS || (unsigned)count > CUSTOM_BINDINGS) return 0;
    int n=0;
    for (int i=0; i<count; ++i) {
        if (((bindings[i]>>8)&255)!=CE_INK) continue;
        if (n>=CUSTOM_SWATCHES) return 0;
        int key=bindings[i]&255;
        if (page==LK_MATERIALS) {
            if (key>=LK_STRIDE) return 0;
            add_surface(out,&n,look_surface(v,area),key);
        } else if (key==0) {
            int32_t accent=v[LK_ACCENT] ? v[LK_ACCENT] : defaults[LK_ACCENT-LK_INK];
            out[n++]=(struct custom_swatch){accent,0,LK_MATCH,LK_MATCH,false};
        } else {
            if (key<LK_INK || key>=LK_DIAL) return 0;
            add_ink(out,&n,v,defaults,key);
        }
    }
    return n;
}

int custom_swatches(struct custom_swatch *out, const int32_t *v, const int32_t *defaults,
                    int page, unsigned area, int flags, int slot, bool active) {
    int32_t bindings[CUSTOM_BINDINGS];
    int n=custom_bind(bindings,page,flags,slot,active,false,0);
    return custom_colors(out,v,defaults,page,area,bindings,n);
}

// Append complete grids in binding order. Plain choices carry the edit
// value (or -1 to ignore reselection) in place of a thumbnail index.
static int append_grid(int32_t *out, int size, int columns, int selected, int base, bool transition) {
    if (!grid_cells(out, size, columns, selected, base, base == 0)) return 0;
    if (base < 0) {
        for (int i = 0; port_prefs_more_choices(i, size); ++i, out += CUSTOM_CELL_WORDS)
            out[4] = port_prefs_choice_editable(out[2]) ? (transition ? port_offset_1(i) : i) : -1;
    }
    return size * CUSTOM_CELL_WORDS;
}

int custom_page(int32_t *out, const int32_t *v, const struct custom_panel *p,
                const struct custom_swatch *rows, int count, int page, int columns,
                int flags, int slot, bool active, int *first_grid) {
    enum { PANEL = 4 + 5 * CUSTOM_SLIDERS, FINISHES = LK_CLAY + 1 };
    static_assert(sizeof(*p) == PANEL * sizeof(*out));
    static_assert(PANEL + 3 * LK_STRIDE + (FINISHES + LK_IMAGE) * CUSTOM_CELL_WORDS <= CUSTOM_PAGE_WORDS);
    static_assert(PANEL + 3 * LK_DIAL + 12 * CUSTOM_CELL_WORDS <= CUSTOM_PAGE_WORDS);
    if (columns != 2 && columns != 3) return 0;
    int n = 0;
    if (page != LK_MOTION) {
        int keys = page == LK_MATERIALS ? LK_STRIDE : LK_DIAL;
        n = port_prefs_swatch_base(keys);
        __builtin_memcpy(out, p, sizeof *p);
        __builtin_memset(out + PANEL, 0, (n - PANEL) * sizeof *out);
        for (int i = 0; i < count; ++i) {
            struct custom_swatch s = rows[i];
            if ((unsigned)s.key >= (unsigned)keys) return 0;
            int at = port_prefs_swatch_base(s.key);
            out[at] = s.value;
            out[port_offset_1(at)] = s.op;
            out[port_offset_2(at)] = s.reset;
        }
    }
    *first_grid = n;
    switch (page) {
    case LK_MATERIALS:
        n += append_grid(out+n, FINISHES, columns, p->mode, 0, false);
        if (flags & LK_PALETTE)
            n += append_grid(out+n, LK_IMAGE, columns, p->pattern, FINISHES, false);
        break;
    case LK_WIDGETS:
        n += append_grid(out+n, 2, 2, slot, -1, false);
        if (!active && port_prefs_clock_options(slot)) {
            n += append_grid(out+n, 3, columns, v[LK_DIAL], -1, false);
            if (flags & LK_CLOCK_FACE) n += append_grid(out+n, 2, 2, v[LK_SECONDS], -1, false);
        }
        n += append_grid(out+n, 2, 2, v[LK_CAPTIONS], -1, false);
        break;
    case LK_ICONS:
        n += append_grid(out+n, 3, columns, v[LK_ICON_MODE], -1, false);
        n += append_grid(out+n, 2, 2, v[LK_LABELS], -1, false);
        if (flags & LK_ICON_NAMES) {
            n += append_grid(out+n, 3, columns, v[LK_WEIGHT], -1, false);
            n += append_grid(out+n, 4, columns, v[LK_SHADOW], -1, false);
        }
        break;
    case LK_MOTION:
        n += append_grid(out+n, 7, columns, v[LK_UP], -1, false);
        n += append_grid(out+n, 7, columns, v[LK_DOWN], -1, false);
        n += append_grid(out+n, 5, columns, (int32_t)((uint32_t)v[LK_TRANSITION] - 1), -1, true);
        n += append_grid(out+n, 2, 2, v[LK_REDUCED], -1, false);
        break;
    }
    return n;
}

// Keep presentation and the rules that select fields together. Bits above
// LK_CAN_REDO describe Android state for this one editor transaction.
enum { ACTIVE_SLOT=1<<22, RIGHT_SLOT=1<<23, LIGHTWEIGHT=1<<24, BARE_PLATE=1<<25 };
static_assert(LK_CAN_REDO < (int)ACTIVE_SLOT);
struct editor_row {
    const char *caption;
    uint32_t require, omit;
    uint8_t kind, key;
};

#define ROW(kind,key,text,on,off) {text,on,off,CE_##kind,key}
#define LINE(kind,key,text) ROW(kind,key,text,0,0)
#define HEADING(text) LINE(HEADING,0,text)
#define NOTE(text) LINE(NOTE,0,text)
#define INK(key,text) LINE(INK,LK_##key,text)
#define LINK(key,text) LINE(LINK,CE_##key,text)
#define SLIDER(key,text) LINE(SLIDER,CUSTOM_##key,text)
#define CHOOSE(key,text) LINE(OPTIONS,LK_##key,text)

static const struct editor_row materials[] = {
    ROW(NOTE,0,"Hides the plate. Icons and controls keep their touch areas.",BARE_PLATE,LK_EDGES),
    ROW(NOTE,0,"Original uses your rendering settings. Choose Tinted glass to layer color or texture over it.",0,BARE_PLATE|LK_EDGES),
    ROW(ADD_TEXTURE,0,"Add a texture",0,LK_EDGES),
    ROW(PALETTE,0,"Glass tint",LK_EDGES|LK_PALETTE|LK_TINTED,0),
    ROW(PALETTE,0,"Palette",LK_EDGES|LK_PALETTE,LK_TINTED),
    ROW(INK,LK_TINT,"Base color",LK_EDGES|LK_PALETTE,0),
    ROW(INK,LK_END,"Second color",LK_EDGES|LK_PALETTE|LK_SECOND,0),
    ROW(NOTE,0,"Tint overlays your current material. Full rendering with Liquid Ass enabled keeps refraction.",LK_EDGES|LK_PALETTE|LK_TINTED,0),
    ROW(SLIDER,CUSTOM_OPACITY,"Tint strength",LK_EDGES|LK_TINTED,0),
    ROW(SLIDER,CUSTOM_OPACITY,"Opacity",LK_EDGES,LK_TINTED),
    ROW(TEXTURES,0,"Texture",LK_EDGES|LK_PALETTE,0),
    ROW(INK,LK_PIGMENT,"Image tint",LK_EDGES|LK_PALETTE|LK_HAS_TEXTURE|LK_IMAGE_PATTERN,0),
    ROW(INK,LK_PIGMENT,"Texture color",LK_EDGES|LK_PALETTE|LK_HAS_TEXTURE,LK_IMAGE_PATTERN),
    ROW(SLIDER,CUSTOM_DEPTH,"Texture strength",LK_EDGES|LK_PALETTE|LK_HAS_TEXTURE,0),
    ROW(SLIDER,CUSTOM_GRAIN,"Tile size",LK_EDGES|LK_PALETTE|LK_TILE_SIZE,0),
    ROW(HEADING,0,"Lighting",LK_EDGES|LK_PALETTE,0),
    ROW(INK,LK_LIGHT,"Highlight color",LK_EDGES|LK_PALETTE,0),
    ROW(SLIDER,CUSTOM_SHINE,"Raised edge",LK_EDGES|LK_PALETTE|LK_RAISED,0),
    ROW(SLIDER,CUSTOM_SHINE,"Shine",LK_EDGES|LK_PALETTE,LK_RAISED),
    ROW(SLIDER,CUSTOM_ANGLE,"Direction",LK_EDGES|LK_PALETTE,0),
    ROW(EDGES,0,"Edges",LK_EDGES,0),
    ROW(SLIDER,CUSTOM_CURVE,"Corner radius",LK_EDGES|LK_RADIUS,0),
    ROW(INK,LK_EDGE,"Rim color",LK_EDGES,0),
    ROW(SLIDER,CUSTOM_STROKE,"Rim width",LK_EDGES,0),
    LINK(OPTICS,"Liquid Ass optics & rendering")
};
static const struct editor_row colors[] = {
    HEADING("Quick palette"), LINE(INK,0,"Match accents"),
    NOTE("Sets highlights, switches, dots, Control Center, calendar and second hand together. Fine-tune them below."),
    HEADING("Home"), INK(SKY,"Wallpaper wash"), SLIDER(WASH,"Wash strength"),
    INK(INK,"Icon names"), INK(SHADE,"Label shadow"), INK(PEBBLE,"Search pill"),
    INK(DOT,"Page dots"), INK(FOLDER,"Folder title"), INK(LIBRARY,"Library labels"),
    INK(RESULT,"Search results"), HEADING("Control Center"), INK(RADIO,"Active radios"),
    INK(METER,"Slider fill"), HEADING("Settings"), INK(ACCENT,"Accent"), INK(SWITCH,"Switches"),
    INK(PANEL,"Background"), INK(CARD,"Cards"), INK(TEXT,"Headings & text"), INK(SUB,"Secondary text"),
    NOTE("Auto follows the current theme. Reset any color in its picker."),
    LINE(RESET,0,"Reset these colors")
};
#define CLOCK_ROW(kind,key,text,on,off) ROW(kind,key,text,on,ACTIVE_SLOT|RIGHT_SLOT|off)
#define CALENDAR(kind,key,text) ROW(kind,key,text,RIGHT_SLOT,ACTIVE_SLOT)
static const struct editor_row widgets[] = {
    ROW(NOTE,0,"Change the frame here. Open Widget options for size, shape and interaction settings.",ACTIVE_SLOT,0),
    ROW(SLIDER,CUSTOM_FRAME,"Frame padding",ACTIVE_SLOT,0),
    CLOCK_ROW(OPTIONS,LK_DIAL,"Clock",0,0),
    CLOCK_ROW(INK,LK_FACE,"Face",LK_CLOCK_FACE,0),
    CLOCK_ROW(INK,LK_MARK,"Dial markings",LK_CLOCK_FACE,0),
    CLOCK_ROW(INK,LK_CLOCK,"Hands",LK_CLOCK_FACE,0),
    CLOCK_ROW(OPTIONS,LK_SECONDS,"Second hand",LK_CLOCK_FACE,0),
    CLOCK_ROW(INK,LK_HAND,"Second hand color",LK_CLOCK_FACE|LK_SECOND_HAND,0),
    CLOCK_ROW(NOTE,0,"Lightweight rendering pauses the second hand.",LK_CLOCK_FACE|LIGHTWEIGHT,0),
    CLOCK_ROW(INK,LK_CLOCK,"Time",0,LK_CLOCK_FACE),
    CALENDAR(HEADING,0,"Calendar"), CALENDAR(INK,LK_MONTH,"Month & highlight"),
    CALENDAR(INK,LK_TODAY,"Today’s number"), CALENDAR(INK,LK_DAY,"Dates"),
    CALENDAR(INK,LK_WEEKEND,"Weekends"), CHOOSE(CAPTIONS,"Widget names"),
    ROW(NOTE,0,"Turn on icon names to make room for widget names.",LK_WIDGET_NAMES|LK_LABEL_HINT,0),
    ROW(INK,LK_WIDGET_INK,"Widget names",LK_WIDGET_NAMES,0),
    LINK(WIDGET_OPTIONS,"Widget options"), HEADING("Placement"), LINK(MOVE,"Move, resize or replace"),
    LINK(ADD,"Add a widget")
};
static const struct editor_row icons[] = {
    LINK(PACKS,"Icon Packs"), LINK(FONTS,"Fonts"), HEADING("Icon size"),
    SLIDER(SIZE,"Size"), CHOOSE(ICON_MODE,"Icon colors"),
    ROW(INK,LK_ICON,"Icon tint",LK_ICON_TINT,0), CHOOSE(LABELS,"Icon names"),
    ROW(SLIDER,CUSTOM_FONT,"Text size",LK_ICON_NAMES,0),
    ROW(OPTIONS,LK_WEIGHT,"Weight",LK_ICON_NAMES,0),
    ROW(INK,LK_INK,"Text color",LK_ICON_NAMES,0),
    ROW(OPTIONS,LK_SHADOW,"Shadow",LK_ICON_NAMES,0),
    ROW(INK,LK_SHADE,"Shadow color",LK_ICON_NAMES|LK_SHADOW_COLOR,0),
    HEADING("Apps"), LINK(ICONS,"Change individual icons"), LINK(RENAME,"Rename apps"),
    LINK(GRID,"Grid & spacing")
};
static const struct editor_row motion[] = {
    CHOOSE(UP,"Swipe up"), CHOOSE(DOWN,"Swipe down"),
    NOTE("On Home, the default downward swipe opens Search. Widgets and the Control Center edge keep their own gestures."),
    CHOOSE(TRANSITION,"Page transition"), CHOOSE(REDUCED,"Motion"),
    NOTE("System and lightweight rendering preferences can also reduce motion."),
    LINK(ANIMATIONS,"App launch animations")
};
static const struct editor_row more[] = {
    HEADING("Home"), LINK(WALLPAPER,"Wallpaper & photos"), LINK(GRID,"Grid, rows & spacing"),
    LINK(ADD,"Widgets"), LINK(STYLE,"Home style"), LINK(OPTICS,"Liquid Ass optics & rendering"),
    LINK(APPEARANCE,"Light, dark & automatic"), HEADING("Apps & panels"), LINK(LIBRARY,"App Library"),
    LINK(MINIS,"Mini Apps"), LINK(CONTROLS,"Control Center"), LINK(SEARCH,"Search"),
    LINK(GENERAL,"General settings")
};
struct editor_section { const struct editor_row *rows; unsigned count; };
#define SECTION(a) {a,gnu_countof(a)}
static const struct editor_section sections[] = {
    [LK_MATERIALS]=SECTION(materials), [LK_COLORS]=SECTION(colors), [LK_WIDGETS]=SECTION(widgets),
    [LK_ICONS]=SECTION(icons), [LK_MOTION]=SECTION(motion), [LK_MORE]=SECTION(more)
};
static struct editor_section section(int page) {
    if ((unsigned)page>=gnu_countof(sections) || sections[page].count>CUSTOM_BINDINGS)
        return (struct editor_section){};
    return sections[page];
}
int custom_titles(int page, const char *titles[static CUSTOM_BINDINGS]) {
    auto s=section(page);
    for (unsigned i=0;i<s.count;++i) titles[i]=s.rows[i].caption;
    return (int)s.count;
}
int custom_bind(int32_t out[static CUSTOM_BINDINGS], int page, int flags,
                int slot, bool active, bool lite, int mode) {
    auto s=section(page);
    uint32_t state=(flags & (ACTIVE_SLOT-1)) | (active ? ACTIVE_SLOT : 0) |
        (slot ? RIGHT_SLOT : 0) | (lite ? LIGHTWEIGHT : 0) | (mode==LK_BARE ? BARE_PLATE : 0);
    int n=0;
    for (unsigned i=0;i<s.count;++i) {
        const struct editor_row *r=&s.rows[i];
        if ((state&r->require)==r->require && !(state&r->omit))
            out[n++]=(int)(i<<16 | r->kind<<8 | r->key);
    }
    return n;
}
