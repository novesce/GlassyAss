// SPDX-License-Identifier: GPL-3.0-only
#include "control_layout.h"
#include "gnu23.h"
#include "launcher_math.h"
#include <math.h>

struct control_grid control_grid(int width, int height, bool tablet, int count) {
    int w = gnu_max(1, width), h = gnu_max(1, height);
    int base = gnu_min(w, h) / (tablet ? 2 : 1);
    bool wide = w > h;
    int rows = (count + 3) / 4;
    // Preserve the full short-edge proportions unless a short window
    // would clip the last row. Reserve space beside the vertical indicators.
    if (!wide)
        base = gnu_min(base, (h * 100) / (123 + 22 * rows));
    base = gnu_max(1, base);
    int small = gnu_max(1, base * 18 / 100), gap = base / 25, big = gnu_max(1, base * 2 / 5);
    int span = big * 2 + gap;
    int x = (w - span) / 2, y = base / 10 + 4 * gap + small / 2;
    int extent = w;
    if (wide) {
        int strip = span + (2 + (count + 2) / 3) * (small + gap);
        x = gnu_max(3 * gap, (w - strip) / 2);
        y = (h - big - gap - small) / 2;
        extent = gnu_max(w, x + strip + 2 * gap);
    }
    return (struct control_grid){w, h, base, gap, small, big, extent, x, y, wide};
}

struct control_rect control_rect(const struct control_grid *g, int slot) {
    int x = g->x, y = g->y, b = g->big, s = g->small, gap = g->gap, step = s + gap;
    int right = x + b + gap, below = y + b + gap;
    bool wide = g->landscape;
    switch (slot) {
    case CC_STATUS: {
        int w = wide ? g->width - 2 * (s + gap) : g->base - 2 * gap;
        return (struct control_rect){(g->width - w) / 2, 0, w, g->base * 2 / 15};
    }
    case CC_EDIT:
        return (struct control_rect){wide ? g->width - s : right + b - s / 2,
                                     wide ? gap / 2 : y - 2 * gap - s / 2, s / 2, s / 2};
    case CC_NETWORK: return (struct control_rect){x, y, b, b};
    case CC_MUSIC: return (struct control_rect){right, y, b, b};
    case CC_ROTATION: return (struct control_rect){x, below, s, s};
    case CC_SILENT: return (struct control_rect){x + b - s, below, s, s};
    case CC_TIMEOUT: return (struct control_rect){wide ? right : x, wide ? below : below + step, b, s};
    case CC_LIGHT:
    case CC_AUDIO:
        return (struct control_rect){right + (wide ? b + gap : 0) + (slot - CC_LIGHT) * step,
                                     wide ? y : below, s, wide ? b + step : b};
    default: {
        int n = slot - CC_SHORTCUT;
        if (wide)
            return (struct control_rect){right + b + gap + (2 + n / 3) * step, y + n % 3 * step, s, s};
        return (struct control_rect){x + n % 4 * step, below + (2 + n / 4) * step, s, s};
    }
    }
}

struct control_parts control_parts(const struct control_grid *g) {
    int b = g->base, s = g->small, big = g->big, gap = g->gap;
    int d = b * 128 / 1000, m = b * 32 / 1000, side = b * 14 / 100;
    int size = gnu_min(b, g->height / 2);
    int cover = b * 70 / 100, edge = b * 6 / 100;
    enum { AIRPLANE, WIFI, DATA, BLUETOOTH, HOTSPOT, SYNC };
    static constexpr int order[CC_RADIOS] = {AIRPLANE, DATA, WIFI, BLUETOOTH, SYNC, HOTSPOT};
    const uint32_t orange = 0xd9ca4d02, green = 0xd9237d12, blue = 0xd90020d3;
    struct control_parts p = {
        .time_value = {m, (s-d)/2, d, d},
        .time_label = {d+m+m/2, 0, big-d-2*m-m/2, s},
        .track = {0, b*12/100, big, edge},
        .keys = {0, big-gap-side, big, side},
        .settings = {(g->width-size/2)/2, (g->height+size)/2+gap, size/2, size/7},
        .wide = g->landscape, .gap = gap, .button_pad = b/20, .app_pad = b*24/1000,
        .meter_w = size/3, .meter_h = size,
        .list_width = b*82/100, .row_gap = b/24, .radio_side = b*12/100,
        .row_pad = b/30, .line_pad = (b/30)/2,
        .cover = cover, .card_pad = edge, .card_width = cover+2*edge,
        .key_small = edge, .key_large = b*8/100,
        .detail_color = {orange, blue, green, blue, green, blue}
    };
    for (int j = 0; j < CC_RADIOS; ++j) {
        int id = order[j];
        bool full = j < 3;
        int diameter = full ? side : (side-gap/8)/2;
        p.radio[j] = (struct control_radio){
            .id = id,
            .x = gap + (full ? j%2 : 1)*(gap+side) + (j == 4 ? side-diameter : 0),
            .y = gap + (j < 2 ? 0 : gap+side) + (j == 5 ? side-diameter : 0),
            .side = diameter, .pad = full ? gap : gap/4, .interactive = full,
            .color = id == SYNC ? green : p.detail_color[id]
        };
    }
    return p;
}

static struct control_gauge gauge(int w, int h) {
    struct control_gauge a = {w/4, h-w/5-w/2, w-w/4, h-w/5, {}};
    for (int n = 0; n <= 100; ++n) a.fill[n] = (int)((1 - n/100.f)*h);
    return a;
}

struct control_details control_details(const struct control_grid *g, const struct control_parts *p) {
    int b = g->base;
    struct control_details d = {
        .status_pad = b/80, .bars_w = b*44/1000, .bars_h = b*28/1000, .third = b/3,
        .wifi = b/23, .lock = b/27, .wifi_w = b/16, .icon_h = b/20, .lock_w = b/15,
        .pct_pad = b/90, .cell = b/14, .artist_h = b/12, .keys_h = b/5, .volume_h = b/10,
        .art_size = p->cover/2,
        .label = b*3.5f/100, .timeout = b*3.8f/100, .status = b*3.3f/100,
        .connection = b*3.75f/100, .artist = b*3.f/100, .track = b*4.2f/100,
        .clock = b*2.6f/100, .settings = b*4.f/100,
        .normal = gauge(g->small, control_rect(g, CC_LIGHT).h),
        .expanded = gauge(p->meter_w, p->meter_h)
    };
    float w = d.bars_w/4.f;
    for (int i = 0; i < 4; ++i) {
        d.bar[i].left = i*w;
        d.bar[i].top = d.bars_h*(3-i)*.23f;
        d.bar[i].right = i*w + .77f*w;
    }
    return d;
}

int control_refresh(struct control_sample *s, int active, int battery, int timeout_ms,
                    int volume, int maximum, bool playing, int64_t ms, int64_t total) {
    int dirty = 0;
    if (active >= 0) {
        int delay = control_timeout(timeout_ms/1000);
        dirty = s->active ^ active;
        if (s->battery != battery) dirty |= CC_BATTERY;
        if (s->timeout != delay) dirty |= CC_DELAY;
        s->active = active;
        s->battery = battery;
        s->timeout = delay;
        s->volume = (int)((int64_t)volume * 100 / gnu_max(1, maximum));
    }
    // Player.position clamps known tracks to their duration. Keep unknown
    // time distinct from both an empty remaining label and a real 0:00.
    bool timed = ms >= 0 && total > 0;
    int progress = timed ? (int)(10000.0*gnu_min(ms,total)/total) : 0;
    int64_t elapsed = ms < 0 ? -1 : ms/1000;
    int64_t remaining = timed ? (total-ms)/1000 : ms < 0 ? -1 : -2;
    if (playing != s->playing) dirty |= CC_PLAYING;
    if (progress != s->progress) dirty |= CC_PROGRESS;
    if (elapsed != s->elapsed) dirty |= CC_ELAPSED;
    if (remaining != s->remaining) dirty |= CC_REMAINING;
    if ((playing && ms < 0) != (s->playing && s->elapsed < 0)) dirty |= CC_HIDE_CLOCK;
    s->playing = playing;
    s->progress = progress;
    s->elapsed = elapsed;
    s->remaining = remaining;
    return dirty;
}

int control_level(int initial, float dy, int height) {
    float value = initial - 100.f * dy / gnu_max(1, height);
    return (int)fmaxf(0, fminf(100, value));
}

int control_meter_step(struct control_meter *m, int event, float y, int progress,
                       int height, int slop, bool pressed, bool sound, bool expanded) {
    switch (event) {
    case METER_DOWN:
        *m = (struct control_meter){.level = progress, .start = progress, .y = y};
        return METER_PRESS | (expanded ? 0 : METER_WAIT);
    case METER_HOLD:
        return pressed && !m->moving ? METER_LONG : 0;
    case METER_MOVE: {
        float dy = y - m->y;
        if (!pressed || (!m->moving && fabsf(dy) <= slop)) return 0;
        int effects = m->moving ? 0 : METER_CLEAR;
        m->moving = true;
        m->level = control_level(m->start, dy, height);
        if (m->level != progress) effects |= METER_SET | (sound ? 0 : METER_APPLY);
        return effects;
    }
    case METER_UP:
        // Volume is committed once on release, brightness follows the finger.
        m->level = progress;
        return METER_CLEAR | METER_RELEASE |
            (!pressed ? 0 : !m->moving ? METER_CLICK : sound ? METER_APPLY : 0);
    case METER_CANCEL:
    case METER_POINTER:
        return METER_CLEAR | METER_RELEASE;
    default:
        return 0;
    }
}

int control_timeout(int seconds) {
    static constexpr int limits[] = {20, 40, 70, 150, 350, 650};
    static constexpr int times[] = {15, 30, 60, 120, 300, 600, 1800};
    int n = 0;
    while (n < (int)gnu_countof(limits) && seconds >= limits[n]) ++n;
    return times[n];
}

// The vertical pager interchanges touch axes. Drag distance and velocity
// are measured in widths, while page transforms cover a full height.
struct control_motion control_drag(float start, float dy, int width) {
    width = gnu_max(1, width);
    float page = (ga_round(start * width) - dy) / width;
    float bounded = fminf(2, fmaxf(0, page));
    return (struct control_motion){bounded, (bounded - page) * width / 3};
}

struct control_snap control_snap(float page, int start, float dy, int velocity, int width, float density) {
    width = gnu_max(1, width);
    int pos = ga_round(page * width), target = pos / width;
    float speed = fabsf((float)velocity);
    if ((int)fabsf(dy) > (int)(25 * density) && speed > (int)(400 * density))
        target += velocity < 0;
    else
        target += (int)(((float)pos / width - target) + (target >= start ? .4f : .6f));
    target = gnu_clamp(target, 0, 2);
    float remaining = (float)(target * width - pos) / width;
    int duration = ga_pageTime(remaining);
    if (speed > 0) {
        float angle = (fminf(fabsf(remaining), 1) - .5f) * .47123894f;
        float half = width / 2;
        float distance = (float)sin((double)angle) * half + half;
        duration = 4 * ga_round(fabsf(distance / speed) * 1000.f);
    }
    return (struct control_snap){target, gnu_min(duration, 600)};
}

static int display(struct control_pager *p, float page, float pull) {
    // Scroll positions are integral before the page transformer runs.
    int pos = ga_round(page * p->width);
    p->page = (float)pos / p->width;
    p->pull = pull;
    int previous = p->visible;
    p->visible = p->moved = 0;
    for (int i = 0; i < 3; ++i) {
        float shift = ga_shift(i*p->width - pos, p->width, p->height, pull);
        if (shift != p->shift[i]) p->moved |= 1 << i;
        p->shift[i] = shift;
        if (ga_visible(i, p->page)) p->visible |= 1 << i;
    }
    p->toggled = previous ^ p->visible;
    p->moved = (p->moved & p->visible) | (p->toggled & p->visible);
    return CC_DISPLAY;
}

void control_pager_init(struct control_pager *p, int width, int height, int slop, float density) {
    *p = (struct control_pager){.width = gnu_max(1, width), .height = height, .slop = slop, .density = density};
    display(p, 0, 0);
}

static int move(struct control_pager *p, float dy) {
    if (p->dismiss) return display(p, p->start, ga_pull(dy));
    struct control_motion m = control_drag(p->start, dy, p->width);
    return display(p, m.page, m.pull);
}

static int settle(struct control_pager *p, int target, int duration, bool reduced) {
    p->selected = target;
    if (reduced || !duration || (p->page == target && !p->pull)) {
        p->ms = 0;
        return CC_SELECT | display(p, target, 0);
    }
    p->from = ga_round(p->page * p->width);
    p->over = p->pull;
    p->ms = p->over ? ga_pullTime(p->over) : duration;
    return CC_SELECT | CC_ANIMATE | (p->over ? CC_SPRING : 0);
}

int control_pager_step(struct control_pager *p, enum control_event event, float x, float y,
                       int value, bool reduced) {
    switch (event) {
    case CC_DOWN:
        p->x = x;
        p->down = p->y = y;
        p->tracking = 1;
        p->dismiss = y > p->height - ga_dp(32, p->density);
        return 0;
    case CC_ABANDON:
        // A second pointer before capture leaves the gesture with the child.
        p->tracking = 0;
        return 0;
    case CC_GO:
        if (value < 0 || value > 2) return 0;
        return settle(p, value, ga_pageTime(value - p->page), reduced);
    case CC_FRAME:
        if (p->over != 0)
            return display(p, (float)p->selected, ga_settlePull(p->over, x));
        return display(p, (float)ga_interpolate(p->from, p->selected * p->width,
                                                ga_quintic(x)) / p->width, 0);
    default:
        break;
    }
    if (!p->tracking) return 0;
    float dy = y - p->y;
    switch (event) {
    case CC_PROBE: {
        float dx = x - p->x;
        if (!ga_vertical(dx, dy, p->slop)) {
            if (fabsf(dx) > p->slop) p->tracking = 0;
            return 0;
        }
        p->dismiss = p->dismiss && dy < 0;
        if (p->width > p->height && !p->dismiss) return 0;
        p->start = p->page;
        p->y += copysignf(p->slop, dy);
        // The intercepting MOVE cancels the child and is never redelivered.
        return CC_CAPTURE | move(p, y - p->y);
    }
    case CC_MOVE:
        return move(p, dy);
    case CC_UP:
        p->tracking = 0;
        if (!p->dismiss) {
            struct control_snap snap = control_snap(p->page, p->selected, y - p->down, value, p->width, p->density);
            return settle(p, snap.page, snap.ms, reduced);
        }
        if (ga_dismiss(p->height, dy, value, ga_dp(400, p->density))) return CC_DISMISS;
        return settle(p, p->selected, ga_pageTime(p->selected - p->page), reduced);
    case CC_CANCEL:
        p->tracking = 0;
        return settle(p, p->selected, ga_pageTime(p->selected - p->page), reduced);
    default:
        return 0;
    }
}

static struct zero_span widget_span(int columns, int cell, int row, int pad) {
    int width = columns * cell, inner = width - 2 * pad;
    int pitch = inner / columns, half = row - pad, trim = gnu_max(0, pitch - half);
    struct zero_span span = {.width = width, .inner = inner, .tile_width = pitch,
                             .tile_height = half - trim, .count = columns * 2};
    for (int i = 0; i < span.count; ++i) {
        span.offsets[i].start = i % columns * pitch;
        span.offsets[i].top = i < columns ? trim : half;
    }
    return span;
}

struct zero_layout zero_layout(struct zero_screen s) {
    bool phone = s.smallest_dp < 500 && s.width_dp < 600;
    int width = s.width > 0 ? s.width : s.fallback_width;
    float d = s.density;
    int cell = ga_cell(width, s.pitch);
    int row = ga_row(s.row, cell);
    int icon = ga_icon(row, cell, s.icon, ga_dp(58, d));
    int pad = (cell - icon) / 2;
    int base = ga_base(width, s.height, phone, s.landscape);
    int button_h = ga_buttonHeight(base, phone);
    // Round the two gaps separately, as in the original view.
    int top = ga_barTop(ga_dp(phone && s.landscape ? 10 : 20, d),
                        ga_dp(12, d) + ga_dp(8, d), button_h, s.inset);
    int tail = ga_tail(top, row, icon);
    int edge = (int)(.4f * icon);
    return (struct zero_layout){
        .icon = icon, .pad = pad, .button_w = ga_buttonWidth(base, phone), .button_h = button_h,
        .top = top, .columns = ga_columns(s.columns), .tail = tail,
        .alpha = 204 * tail / gnu_max(1, s.inset + tail), .edit_top = gnu_max(top, button_h + ga_dp(8, d)),
        .height = 2 * row, .inner_height = 2 * row - 2 * pad,
        .remove = edge, .margin = gnu_max(0, pad - edge / 2),
        .text = fminf(ga_dp(16, d), button_h * .63f), .clock = icon * .68f, .radius = .474f * icon,
        .two = widget_span(2, cell, row, pad), .four = widget_span(4, cell, row, pad)
    };
}
