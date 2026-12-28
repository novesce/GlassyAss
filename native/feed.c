// SPDX-License-Identifier: GPL-3.0-only
#include "feed.h"
#include "control_layout.h"
#include "launcher_math.h"
#include "ported.h"
#include <string.h>

unsigned feed_step(struct feed *s, enum feed_event event, bool reduced) {
    unsigned effects = FEED_RENDER;
    switch (event) {
    case FEED_SHOW:
        s->columns = ga_columns(s->columns);
        break;
    case FEED_BEGIN:
        if (s->mode != FEED_VIEW) return 0;
        s->mode = FEED_EDIT;
        effects |= FEED_TOP;
        break;
    case FEED_PICK:
        if (s->mode != FEED_EDIT) return 0;
        s->mode = FEED_PICKER;
        return FEED_OPEN;
    case FEED_BACK:
        if (s->mode == FEED_PICKER) {
            s->mode = FEED_EDIT;
            effects |= FEED_HIDE;
        } else if (s->mode == FEED_EDIT) {
            s->mode = FEED_VIEW;
            if (!reduced) effects |= FEED_FADE_OUT;
        } else {
            return 0;
        }
        break;
    case FEED_RESET:
        s->mode = FEED_VIEW;
        return FEED_HIDE | FEED_TOP;
    case FEED_TWO:
    case FEED_FOUR:
    case FEED_CLOCK:
        if (s->mode != FEED_PICKER) return 0;
        if (event == FEED_CLOCK) s->clock = 1;
        else s->columns = event == FEED_FOUR ? 4 : 2;
        s->mode = FEED_EDIT;
        effects |= FEED_HIDE | FEED_SAVE;
        break;
    case FEED_CLEAR_APPS:
    case FEED_CLEAR_CLOCK:
        if (s->mode != FEED_EDIT) return 0;
        if (event == FEED_CLEAR_CLOCK) s->clock = 0;
        else s->columns = 0;
        effects |= FEED_SAVE;
        break;
    default:
        return 0;
    }
    if (s->mode == FEED_EDIT && !reduced) effects |= FEED_FADE_IN;
    if (s->clock && s->columns == 4) effects |= FEED_WRAP;
    if (!s->clock && !s->columns && s->mode == FEED_VIEW) effects |= FEED_EMPTY;
    return effects;
}

// A catalog scan needs only its first launchable clock and whether a
// blocked entry precludes falling back to the public alarms intent.
struct feed_tiles feed_targets(int ranked, int capacity, bool found_clock, int available) {
    return (struct feed_tiles){ga_max(0, ga_min(ranked, capacity)),
        available >= 0 ? available : found_clock ? FEED_SEARCH : FEED_ALARMS};
}

struct feed_tiles feed_tiles(int ranked, int capacity, const uint8_t *apps, int count) {
    bool found = false;
    for (int i = 0; i < count; ++i) {
        if (apps[i] == FEED_AVAILABLE) return feed_targets(ranked, capacity, true, i);
        if (apps[i] == FEED_BLOCKED) found = true;
    }
    return feed_targets(ranked, capacity, found, -1);
}

struct feed_plan feed_plan(struct feed s, enum feed_event event, unsigned effects, struct feed_metrics m) {
    bool edit = s.mode != FEED_VIEW;
    int flags = edit ? FEED_CONTROLS : 0;
    if (s.mode != FEED_PICKER) flags |= FEED_DISMISSIBLE;
    if (s.columns > 0) flags |= FEED_APPS;
    if (s.columns == 4) flags |= FEED_WIDE;
    flags |= s.clock ? FEED_TIME : FEED_OFFER_CLOCK;
    if (event == FEED_RESET) flags |= FEED_IMMEDIATE;
    return (struct feed_plan){
        .flags = flags,
        .duration = effects & (FEED_FADE_IN | FEED_FADE_OUT) ? 100 : 0,
        .bar = edit ? m.edit_top : m.top,
        .clock_max = m.clock >= 0x1p31f ? INT32_MAX : m.clock > 1 ? (int)ceilf(m.clock) : 0,
        .fill = m.night ? 0x40868587 : 0x33efefef,
        .shade = (uint32_t)m.alpha << 24 | 0x000c0c0c
    };
}

struct feed_lens feed_lens(const struct zero_layout *z, int width, int inset, int top, bool rtl, bool night) {
    if (!z->columns || width <= 0) return (struct feed_lens){};
    const struct zero_span *span = z->columns == 4 ? &z->four : &z->two;
    int left = inset + (width - z->four.width) / 2 + z->pad;
    if (rtl) left += z->four.width - span->width;
    auto plan = feed_plan((struct feed){.columns=z->columns}, FEED_SHOW, FEED_RENDER,
                          (struct feed_metrics){.top=z->top, .night=night});
    return (struct feed_lens){left, top + plan.bar + z->pad, span->inner, z->inner_height,
                             z->radius, plan.fill};
}

unsigned feed_commands(unsigned effects, struct feed_plan *p) {
    if (port_feed_ignored(effects)) return 0;
    if (port_feed_fade_in(effects)) p->flags |= FR_FADE;
    if (port_feed_wrap_clock(effects)) p->flags |= FR_WRAP;
    if (port_feed_empty_row(effects)) p->flags |= FR_EMPTY;
    bool immediate = p->flags & FEED_IMMEDIATE;
    unsigned ops = port_feed_fade_out(effects) ? FEED_CMD_FADE : port_feed_render_now(effects) ? FEED_CMD_RENDER : 0;
    if (port_feed_open_picker(effects)) ops = ops << 4 | FEED_CMD_OPEN;
    if (port_feed_persist(effects)) ops = ops << 4 | FEED_CMD_SAVE;
    if (port_feed_scroll_top(effects)) ops = ops << 4 | (immediate ? FEED_CMD_TOP : FEED_CMD_SCROLL);
    if (immediate) ops = ops << 4 | FEED_CMD_CANCEL;
    if (port_feed_hide_picker(effects)) ops = ops << 4 | FEED_CMD_HIDE;
    return ops;
}

bool feed_dispatch(struct feed_render_plan *p, unsigned ops, int flags) {
    int n = 0;
    for (unsigned remaining = ops; port_feed_dispatch_more(remaining); remaining >>= 4) {
        int cmd = port_feed_dispatch_command(remaining);
        // The animated render is distinct from the deferred fade-out callback.
        p->commands[n++] = cmd == FEED_CMD_RENDER && port_feed_render_animated(flags) ? FEED_CMD_RENDER_ANIMATED : cmd;
    }
    if (n < 8) p->commands[n] = 0;
    return port_feed_dispatch_handled(ops);
}

static int metric(const void *layout, int offset) {
    int value;
    memcpy(&value, (const uint8_t *)layout + offset, sizeof value);
    return value;
}

void feed_render_plan(struct feed_render_plan *p, const void *layout, int span,
                      struct feed_tiles tiles, int flags) {
    p->inner = metric(layout, port_offset_4(span));
    p->clock_inner = metric(layout, port_offset_4(64));
    p->pitch = metric(layout, port_offset_8(span));
    p->tile_height = metric(layout, port_offset_12(span));
    p->positions = port_offset_20(span);
    p->end = p->positions + 8 * tiles.count;
    p->apps_event = port_feed_remove_event(false);
    p->clock_event = port_feed_remove_event(true);
    p->wrap = port_feed_render_new_line(flags);
    p->empty = port_feed_render_add(flags);
    int target = tiles.clock_target;
    p->clock_action = port_feed_clock_alarms(target) ? FC_ALARMS : port_feed_clock_search(target) ? FC_SEARCH : FC_APP;
    p->search = port_feed_search_suggestion(tiles.count);
}

bool feed_style(const struct zero_layout *z,float density,int out[FS_FIELDS]) {
    if (!z || !out || !(density>0 && density<=64)) return false;
    static_assert(sizeof(float)==sizeof(int));
    out[FS_ICON]=z->icon;
    out[FS_PAD]=z->pad;
    out[FS_BUTTON_W]=z->button_w;
    out[FS_BUTTON_H]=z->button_h;
    out[FS_TAIL]=z->tail;
    out[FS_HEIGHT]=z->height;
    out[FS_INNER_H]=z->inner_height;
    out[FS_REMOVE]=z->remove;
    out[FS_MARGIN]=z->margin;
    memcpy(out+FS_TEXT,&z->text,sizeof(float));
    memcpy(out+FS_CLOCK,&z->clock,sizeof(float));
    memcpy(out+FS_RADIUS,&z->radius,sizeof(float));
    static constexpr int dp[]={60,20,22,14,12,36,4,29,72,48,44};
    static_assert(gnu_countof(dp)==FS_SCROLL_MS-FS_BOTTOM);
    for (int i=FS_BOTTOM;i<FS_SCROLL_MS;i++) out[i]=ga_dp(dp[i-FS_BOTTOM],density);
    out[FS_SCROLL_MS]=250;
    out[FS_FROST]=0x42ffffff;
    out[FS_SHEET]=0xda252529;
    out[FS_HANDLE]=0x77ffffff;
    out[FS_REMOVE_INK]=0xff242426;
    out[FS_REMOVE_FILL]=0xffeeeeee;
    out[FS_PICK_WIDE]=FEED_FOUR;
    out[FS_PICK_SMALL]=FEED_TWO;
    out[FS_PICK_CLOCK]=FEED_CLOCK;
    return true;
}

void feed_children(int flags,int effects,uint8_t out[FEED_CHILDREN]) {
    int n=0;
    if (flags&FEED_APPS) out[n++]=FC_APPS;
    if (flags&FEED_TIME) {
        if (port_feed_render_new_line(effects)) out[n++]=FC_NEXT_LINE;
        out[n++]=FC_CLOCK;
    }
    if (port_feed_render_add(effects) && n<FEED_CHILDREN-1) out[n++]=FC_ADD;
    out[n]=FC_END;
}
