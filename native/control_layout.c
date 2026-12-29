// SPDX-License-Identifier: GPL-3.0-only
#include "control_layout.h"
#include "ios_spring.h"
#include "gnu23.h"
#include "launcher_math.h"
#include "ported.h"
#include <math.h>
#include <stddef.h>
#include <string.h>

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
    struct control_gauge a = {.left=w/4, .top=h-w/5-w/2, .right=w-w/4, .bottom=h-w/5,
                              .width=w, .height=h};
    a.pose = control_pose(a.left,a.top,a.right,a.bottom);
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
        d.bar[i].bottom = d.bars_h;
        d.bar[i].radius = 2;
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

static constexpr int button_flags[CC_BUTTONS] = {CC_LOCKED,CC_MUTED,CC_FLASH,CC_APPEARANCE,CC_SAVER};

void control_present(struct control_panel *p, int changed) {
    enum { VISIBLE = 0, INVISIBLE = 4, GONE = 8 };
    enum { OFF, ON, SETTINGS };
    const struct control_sample *s = &p->sample;
    int active = s->active, battery = s->battery;
    // New ImageViews start unselected and white. On focus-only updates
    // none of these bits is dirty, even when playback changes.
    static constexpr uint32_t inks[CC_BUTTONS]={0xffec6b69,0xff685cdc,0xff1878fe,0xff1878fe,0xff1878fe};
    int buttons=p->initial ? active : changed;
    for (int i=0; i<CC_BUTTONS; ++i)
        p->button_ink[i]=!(buttons & button_flags[i]) ? 0 : active & button_flags[i] ? inks[i] : 0xffffffff;
    if (p->initial) {
        changed = -1;
        p->initial = 0;
        p->pending = 0;
    }
    p->pending |= port_control_music_changes(changed);
    p->progress = port_pending_progress(p->pending) ? s->progress : -1;
    p->clock = port_pending_clock(p->pending) ? (s->elapsed < 0 && s->playing ? INVISIBLE : VISIBLE) : -1;
    p->elapsed = port_pending_elapsed(p->pending);
    p->remaining = port_pending_remaining(p->pending);
    p->play = port_skip_playback(changed) ? -1 : s->playing;

    p->name = port_airplane_changed(changed) ? (port_airplane_active(active) ? GONE : VISIBLE) : -1;
    p->wifi = port_wifi_changed(changed) ? (port_wifi_active(active) ? VISIBLE : GONE) : -1;
    p->lock = port_lock_changed(changed) ? (port_lock_active(active) ? VISIBLE : GONE) : -1;
    p->mute = port_mute_changed(changed) ? (port_mute_active(active) ? VISIBLE : GONE) : -1;
    if (p->name >= 0) {
        for (int i = 0; port_valid_signal_bar(i); ++i)
            p->bars[i] = port_signal_bar_lit(active, i, p->reception) ? 0xffffffff : 0x55ffffff;
    }
    // Unknown battery leaves the status strip alone but clears a shortcut.
    p->battery_ink = port_update_battery(changed, battery) ? (port_low_battery(battery) ? 0xffff514b : 0xffffffff) : 0;
    p->battery_level = port_battery_changed(changed) ? port_battery_level(battery) : -1;
    p->minutes = !port_uses_seconds(s->timeout);
    p->timeout = port_skip_timeout(changed) ? -1 : p->minutes ? port_timeout_minutes(s->timeout) : s->timeout;

    // Both the compact and expanded copies use the same radio index.
    p->radio_count = 0;
    for (int i = 0; i < CC_RADIOS; ++i) {
        if (port_skip_radio(changed, i)) continue;
        int j = p->radio_count++;
        p->radios[j].id = i;
        p->radios[j].state = port_radio_active(active, i) ? ON : i == 4 ? SETTINGS : OFF;
    }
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

// Prepend in reverse callback order. The result lives in a register
// even across nested events (performLongClick can replace the meter).
uint32_t control_meter_actions(int effects) {
    uint32_t ops = port_drawer_meter_release(effects) ? CM_RELEASE : 0;
    if (port_drawer_meter_long_click(effects)) ops = ops << 4 | CM_LONG;
    if (port_drawer_meter_click(effects)) ops = ops << 4 | CM_CLICK;
    if (port_drawer_meter_apply(effects)) ops = ops << 4 | CM_APPLY;
    if (port_drawer_meter_set(effects)) ops = ops << 4 | CM_SET;
    if (port_drawer_meter_clear(effects)) ops = ops << 4 | CM_CLEAR;
    if (port_drawer_meter_wait(effects)) ops = ops << 4 | CM_WAIT;
    if (port_drawer_meter_press(effects)) ops = ops << 4 | CM_PRESS;
    return ops;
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

void control_presets(struct control_presets *out) {
    for (int level = 0; level <= 100; ++level) out->brightness[level] = port_control_brightness(level);
    out->ink[0] = port_control_slider_tint(false);
    out->ink[1] = port_control_slider_tint(true);
    for (int save=0; save<=1; ++save) {
        out->header_size[save] = port_drawer_header_text_size(save);
        out->header_color[save] = port_drawer_header_fill(save);
    }
    for (int page = 0; port_drawer_editor_has_indicator(page); ++page) {
        out->rail_start[page] = offsetof(struct control_presets,rail)/4 + port_drawer_rail_page_offset(page);
        out->preview_words[page] = port_drawer_preview_command_words(page);
        out->preview_icons[page] = port_drawer_preview_icon_count(page);
        out->preview_access[page] = port_drawer_preview_accessibility(page);
        out->preview_label[page] = port_drawer_preview_has_label(page) ? (port_drawer_preview_music_label(page) ? 1 : 2) : 0;
        for (int i = 0; port_control_has_page(i); ++i) {
            out->rail[page][i].alpha = port_control_dot_alpha(i, page);
            out->rail[page][i].scale = port_control_dot_scale(i, page);
            out->rail[page][i].selected = port_control_selected(i, page);
            out->rail[page][i].accessibility = port_control_page_accessibility(i, page);
        }
    }
}

// Arrange rail records in Android setter order for a single forward read.
void control_preset_words(int32_t out[CC_PRESET_WORDS]) {
    struct control_presets p;
    static_assert(offsetof(struct control_presets,rail)==103*4 &&
                  offsetof(struct control_presets,rail_start)==139*4 && CC_PRESET_WORDS==158);
    control_presets(&p);
    memcpy(out,&p,sizeof p);
    for (int page=0; page<3; ++page) {
        for (int i=0, at=p.rail_start[page]; port_drawer_rail_has_dot(i); ++i, at+=4) {
            int alpha=out[at], scale=out[port_offset_1(at)], selected=out[port_offset_2(at)];
            out[at]=selected;
            out[at+1]=alpha;
            out[at+2]=scale;
        }
    }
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
                                                ios_spring_progress(x)) / p->width, 0);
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

uint64_t control_page_actions(const struct control_pager *p, int effects, bool initial) {
    if (port_drawer_pager_dismiss(effects)) return CP_DISMISS;
    uint64_t ops = port_drawer_pager_capture(effects) ? CP_CAPTURE : 0;
    if (port_drawer_pager_animate(effects)) ops = ops << 6 | (port_drawer_pager_spring(effects) ? CP_SPRING : CP_ANIMATE);
    if (port_drawer_pager_display(effects)) {
        int mask = p->visible, moved = initial ? mask : p->moved, toggled = initial ? 7 : p->toggled;
        if (port_drawer_timeline_revealed(toggled,mask)) ops = ops << 6 | CP_TIMELINE;
        for (int i=2; i>=0; --i) {
            int bit = port_drawer_page_bit(i);
            if (port_drawer_page_toggled(toggled,bit)) ops = ops << 6 | (CP_SHOW + port_drawer_page_visibility(mask,bit) + i);
            if (port_drawer_page_moved(moved,bit)) ops = ops << 6 | (CP_MOVE_PAGE + i);
        }
    }
    if (port_drawer_pager_select(effects)) ops = ops << 6 | CP_SELECT;
    if (port_drawer_pager_cancel_animation(effects)) ops = ops << 6 | CP_CANCEL;
    return ops;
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

// The 24-unit controls and 30-unit settings marks use the same Canvas
// primitives. Keep rotations as individual operations: pre-transforming the
// vertices or joining adjacent strokes changes antialiasing and round caps.

int control_vectors(float out[CV_CAPACITY]) {
    // Immutable Android Paths, including opposite winding for the cutouts.
    static constexpr float paths[] = {
        12,
        CP_MOVE,12,22, CP_CUBIC,8,19,1,14,1,8, CP_CUBIC,1,2,8,0,12,6,
        CP_CUBIC,16,0,23,2,23,8, CP_CUBIC,23,14,16,19,12,22, CP_END,
        CP_MOVE,1,9, CP_LINE,4,9, CP_LINE,7,11, CP_LINE,10,11, CP_LINE,7,2,
        CP_LINE,10,2, CP_LINE,16,10, CP_CUBIC,20,10,23,10,23,12,
        CP_CUBIC,23,14,20,14,16,14, CP_LINE,10,22, CP_LINE,7,22, CP_LINE,10,13,
        CP_LINE,7,13, CP_LINE,4,15, CP_LINE,1,15, CP_LINE,2,12, CP_CLOSE, CP_END,
        CP_MOVE,5,6, CP_LINE,17,17, CP_LINE,11,22, CP_LINE,11,2,
        CP_LINE,17,7, CP_LINE,5,18, CP_END,
        CP_MOVE,4,17, CP_CUBIC,8,12,3,4,12,3, CP_CUBIC,21,4,16,12,20,17,
        CP_QUAD,21,19,18,19, CP_LINE,6,19, CP_QUAD,3,19,4,17, CP_END,
        CP_MOVE,1,4, CP_LINE,12,12, CP_LINE,1,20, CP_CLOSE, CP_END,
        CP_MOVE,11,4, CP_LINE,23,12, CP_LINE,11,20, CP_CLOSE, CP_END,
        CP_MOVE,5,2, CP_LINE,21,12, CP_LINE,5,22, CP_CLOSE, CP_END,
        CP_MOVE,1,9, CP_LINE,5,9, CP_LINE,10,4, CP_LINE,10,20,
        CP_LINE,5,15, CP_LINE,1,15, CP_CLOSE, CP_END,
        CP_MOVE,6,5, CP_LINE,18,5, CP_LINE,15,10, CP_LINE,15,22, CP_LINE,9,22,
        CP_LINE,9,10, CP_CLOSE, CP_HOLE,12,12,1.55f, CP_END,
        CP_BOX,1,6,23,21,3, CP_HOLE,12,13.5f,4.5f, CP_END,
        CP_MOVE,15,2, CP_CUBIC,4,1,-1,15,8,21, CP_CUBIC,15,25,22,19,22,15,
        CP_CUBIC,14,18,9,8,15,2, CP_END,
        CP_MOVE,2,11, CP_LINE,22,2, CP_LINE,13,22, CP_LINE,11,13, CP_CLOSE, CP_END
    };
    int at = CV_PATHS;
    memcpy(out+at,paths,sizeof paths);
    at += gnu_countof(paths);

#define GLYPH(index, ...) do { \
        static constexpr float ops[] = {__VA_ARGS__,CV_END}; \
        if (at > CV_CAPACITY-(int)gnu_countof(ops)) return 0; \
        out[index] = at; \
        memcpy(out+at,ops,sizeof ops); \
        at += gnu_countof(ops); \
    } while (0)
#define TWICE(...) __VA_ARGS__,__VA_ARGS__
#define FOUR(...) TWICE(__VA_ARGS__),TWICE(__VA_ARGS__)
#define EIGHT(...) FOUR(__VA_ARGS__),FOUR(__VA_ARGS__)

    GLYPH(0, CV_FILL,FOUR(CV_BOX,2,2,11,11,2,CV_ROTATE,90));
    GLYPH(1, CV_LINE,3,12,21,12,CV_LINE,12,3,12,21);
    GLYPH(2, CV_FILL,CV_PATH,0);
    GLYPH(3, CV_FILL,CV_PATH,1);
    GLYPH(4, CV_STROKE,2.2f,CV_ARC,1,1,23,23,141,78,CV_ARC,1,1,23,23,-39,78,
          CV_ARC,5,5,19,19,146,68,CV_ARC,5,5,19,19,-34,68,
          CV_LINE,12,11,12,22,CV_FILL,CV_CIRCLE,12,11,2.7f);
    GLYPH(5, CV_STROKE,3,CV_BUTT,CV_ARC,4,14,20,30,230,80,CV_ARC,-1,9,25,35,230,80,
          CV_ARC,-6,4,30,40,230,80,CV_ROUND,CV_FILL,CV_WEDGE,7,17,17,27,230,80);
    GLYPH(6, CV_PATH,2);
    GLYPH(7, TWICE(CV_ARC,3,3,21,21,193,145,CV_LINE,21,3,21,10,CV_LINE,21,10,15,9,CV_ROTATE,180));
    GLYPH(8, CV_ROTATE,-40,CV_BOX,0,7,14,17,5,CV_BOX,10,7,24,17,5,CV_LINE,7,12,17,12);
    GLYPH(9, CV_ARC,1.5f,1.5f,22.5f,22.5f,292,317,CV_LINE,6,1,9,3,CV_LINE,9,3,6,6,
          CV_BOX,9,7,15,14,3,CV_FILL,CV_BOX,7,11,17,18,2);
    GLYPH(10,CV_FILL,CV_PATH,3,CV_CIRCLE,12,3,1.8f,CV_WEDGE,9,18,15,23,0,180,
          CV_STROKE,2.2f,CV_LINE,2,2,22,22);
    GLYPH(11,CV_ROTATE,180,CV_FILL,CV_PATH,4,CV_PATH,5);
    GLYPH(12,CV_FILL,CV_PATH,4,CV_PATH,5);
    GLYPH(13,CV_FILL,CV_PATH,6);
    GLYPH(14,CV_FILL,CV_BOX,4,2,10,22,1,CV_BOX,14,2,20,22,1);
    GLYPH(15,CV_FILL,CV_OVAL,2,15,10,22,CV_OVAL,14,12,22,19,CV_STROKE,2,
          CV_LINE,9,18,9,5,CV_LINE,21,16,21,2,CV_STROKE,4,CV_LINE,10,6,20,3.5f);
    GLYPH(16,CV_FILL,CV_CIRCLE,12,12,5,CV_STROKE,1.6f,EIGHT(CV_RAY,CV_ROTATE,45));
    GLYPH(17,CV_FILL,CV_BOX,6,1,18,4,1,CV_PATH,8);
    GLYPH(18,CV_CIRCLE,12,13,9,CV_LINE,10,1,14,1,CV_LINE,19,6,21,4,
          CV_LINE,12,13,15,7,CV_FILL,CV_CIRCLE,12,13,1.7f);
#define KEYS(y) CV_CIRCLE,8,y,1.2f,CV_CIRCLE,12,y,1.2f,CV_CIRCLE,16,y,1.2f
    GLYPH(19,CV_BOX,4,2,20,22,3,CV_FILL,CV_BOX,7,5,17,9,1,KEYS(12),KEYS(15),KEYS(18));
#undef KEYS
    GLYPH(20,CV_FILL,CV_PATH,9,CV_BOX,7,3,17,8,2);
    GLYPH(21,CV_CIRCLE,12,12,10,CV_FILL,CV_CIRCLE,12,12,6.7f);
    GLYPH(22,FOUR(CV_LINE,2,8,2,3,CV_LINE,2,3,7,3,CV_ROTATE,90),CV_BOX,7,8,17,16,1);
    GLYPH(23,CV_STROKE,1.6f,CV_BOX,1,6,20,18,3,CV_LINE,23,10,23,14,CV_FILL,CV_CHARGE);
    GLYPH(24,CV_FILL,CV_BOX,8,1,16,15,4,CV_STROKE,2,CV_ARC,5,5,19,18,0,180,
          CV_LINE,12,18,12,22,CV_LINE,9,22,15,22);
    GLYPH(25,CV_CIRCLE,12,12,10,CV_FILL,CV_WEDGE,2,2,22,22,90,180);
    GLYPH(26,CV_FILL,CV_PATH,10);
    GLYPH(27,CV_BOX,3,2,21,22,3,CV_LINE,4,8,20,8,CV_LINE,7,12,17,12,CV_LINE,7,16,14,16);
#define TOOTH CV_LINE,12,2,12,4,CV_ROTATE,36
    GLYPH(28,CV_STROKE,3,CV_CIRCLE,12,12,7.4f,EIGHT(TOOTH),TWICE(TOOTH),
          CV_STROKE,1.6f,CV_CIRCLE,12,12,3.4f);
#undef TOOTH
    GLYPH(29,CV_FILL,CV_PATH,11);
    GLYPH(30,CV_FILL,CV_CIRCLE,12,12,5,CV_STROKE,1.6f);

    // ControlSettings.Icon order. Directional mirroring uses the View's RTL.
#define CHEVRON CV_LINE,12,9,18,15,CV_LINE,18,15,12,21
    GLYPH(31,CV_STROKE,1.8f,CHEVRON);
    GLYPH(32,CV_STROKE,2.2f,CHEVRON);
#undef CHEVRON
    GLYPH(33,CV_STROKE,3.4f,CV_LINE,3,15,11,23,CV_LINE,11,23,27,7);
    GLYPH(34,CV_STROKE,1.2f,EIGHT(CV_OVAL,11,4,19,15,CV_ROTATE,45));
    GLYPH(35,CV_FILL,CV_BOX,5,6,12,24,2,CV_BOX,15,6,25,13,2,CV_BOX,15,16,25,24,2);
    GLYPH(36,CV_ROTATE,40,CV_FILL,CV_BOX,8,4,22,13,1.8f,CV_BOX,8,14,22,17,1.5f,
          CV_BOX,12.5f,16,17.5f,26,2.5f,CV_ACCENT,CV_CIRCLE,15,23,1);
    GLYPH(37,CV_CIRCLE,15,15,9,CV_FILL,CV_CIRCLE,15,15,5);
    GLYPH(38,CV_STROKE,1.45f,CV_CIRCLE,15,15,10,CV_OVAL,10,5,20,25,
          CV_LINE,5,15,25,15,CV_LINE,7,10,23,10,CV_LINE,7,20,23,20);
    GLYPH(39,CV_ARC,6,6,24,24,-55,290,CV_LINE,15,4,15,15);
    GLYPH(40,CV_BOX,10,6,20,24,2,CV_LINE,14,21,16,21,
          TWICE(CV_LINE,6,10,6,20,CV_LINE,3,13,3,17,CV_MIRROR));

#define SPEAKER(x) CV_TRANSLATE,x,CV_FILL,CV_PATH,7,CV_STROKE,1.65f
#define WAVE(r) CV_ARC,10-(r),12-(r),10+(r),12+(r),-41,82
    GLYPH(41,SPEAKER(4),CV_LINE,-1,4,15,20);
    GLYPH(42,SPEAKER(2),WAVE(5));
    GLYPH(43,SPEAKER(2),WAVE(5),WAVE(8));
    GLYPH(44,SPEAKER(0),WAVE(5),WAVE(8));
    GLYPH(45,SPEAKER(0),WAVE(5),WAVE(8),WAVE(11));
    GLYPH(46,SPEAKER(2)); // Negative Drawable level, outside the normal meter range.
#undef WAVE
#undef SPEAKER
#undef EIGHT
#undef FOUR
#undef TWICE
#undef GLYPH

    for (int n=0; n<CV_LEVELS; n++) {
        int i = CV_SYMBOLS + port_control_level_angle(n);
        out[i] = port_control_level_radius(n);
        out[i+1] = port_control_level_y(n);
        out[i+2] = out[CV_VOLUME+(n==0 ? 0 : n<=33 ? 1 : n<45 ? 2 : n<=66 ? 3 : 4)];
    }
    return at;
}

int64_t control_position(int64_t position, int64_t updated, int64_t now,
                         float speed, int64_t duration) {
    if (position < 0) return -1;
    if (updated > 0) {
        // Java promotes the elapsed long to float, then truncates the
        // product to long. A media provider can report a non-finite speed.
        float delta = (float)(now > updated ? now-updated : 0) * speed;
        int64_t advance = isnan(delta) ? 0 : delta >= 0x1p63f ? INT64_MAX :
                          delta <= -0x1p63f ? INT64_MIN : (int64_t)delta;
        // A wrapped Java sum is negative in this case, hence clamps to 0.
        if (advance > INT64_MAX-position) return 0;
        position += advance;
    }
    if (duration > 0 && position > duration) return duration;
    return position < 0 ? 0 : position;
}

static int operand(struct control_art *art, int *used, float value) {
    int k = 0;
    while (k < *used && art->table[k] != value) ++k;
    if (k == CV_VALUES) return -1;
    if (k == *used) art->table[(*used)++] = value;
    return k;
}

// Recognize only a vertical stroke on the rotation axis followed by a
// rotation. The painter still issues each pair in its original order.
// Keep the actual end coordinate for a fixed tooth, or use the live level.
static int spokes(struct control_art *art, int *used, int at, const float *src,
                  int available, float pivot) {
    bool ray = *src == CV_RAY;
    int stride = ray ? 3 : 7;
    if (available < stride || src[stride-2] != CV_ROTATE ||
        (!ray && (src[1] != pivot || src[3] != pivot))) return 0;
    int count = 1;
    while (count < INT8_MAX && (count+1)*stride <= available &&
           !memcmp(src, src+count*stride, stride * sizeof *src)) ++count;
    if (!ray && count == 1) return 0;
    int center = operand(art, used, pivot);
    int top = operand(art, used, ray ? 4.6f : src[2]);
    int angle = operand(art, used, src[stride-1]);
    int bottom = ray ? -1 : operand(art, used, src[4]);
    if (center < 0 || top < 0 || angle < 0 || (!ray && bottom < 0)) return -1;
    int8_t run[] = {CV_RAY, count, center, top, angle, bottom};
    memcpy(art->code + at, run, sizeof run);
    return stride * count;
}

// Intern once at load time. The packed stream contains ready-to-call Canvas
// arguments, including both corner radii and the arc's useCenter flag.
int control_art(struct control_art *art) {
    float a[CV_CAPACITY];
    int end = control_vectors(a);
    if (!end) return 0;
    int i = CV_PATHS, used = 0, at = 0;
    int paths = (int)a[i++], symbol = 0;
    art->code[at++] = paths;
    bool painted = false;
    while (i < end) {
        // Two bytes for a possible initial stroke plus the largest verb.
        if (at > CV_CAPACITY-10) return 0;
        if (!paths && symbol < CV_SYMBOLS && i == (int)a[symbol]) {
            art->table[CV_VALUES + symbol++] = at;
            painted = false;
        }
        int op = (int)a[i++];
        bool mark = symbol > CV_MARKS && symbol <= CV_VOLUME;
        float pivot = mark ? 15 : 12;
        if (!paths) {
            // Defer the old unconditional stroke until a primitive needs
            // it. A fill or explicit width before that point supersedes it.
            if (op == CV_FILL || op == CV_STROKE) painted = true;
            if (!painted && ((op >= CV_LINE && op <= CV_PATH) || op == CV_RAY || op == CV_CHARGE)) {
                int width = operand(art, &used, mark ? 1.9f : 2.f);
                if (width < 0) return 0;
                art->code[at++] = CV_STROKE;
                art->code[at++] = width;
                painted = true;
            }
            if (op == CV_RAY || op == CV_LINE) {
                int n = spokes(art, &used, at, a+i-1, end-i+1, pivot);
                if (n < 0 || (!n && op == CV_RAY)) return 0;
                if (n) {
                    i += n-1;
                    at += 6;
                    continue;
                }
            }
            // A trailing paint change cannot affect any draw in this or
            // the following self-contained program (zero brightness or negative volume).
            if (op == CV_STROKE && i+1 < end && a[i+1] == CV_END) {
                ++i;
                continue;
            }
        }
        art->code[at++] = op;
        if (!op) {
            if (paths) --paths;
            continue;
        }
        // Operands are contiguous in the source program. Consume each
        // value once, independently of the packed destination offsets.
        int count;
        static constexpr float battery[] = {3,8,16,1};
        static constexpr float mirror[] = {-1,1};
        const float *args = a+i;
        if (paths) {
            switch (op) {
            case CP_MOVE: case CP_LINE: count = 2; break;
            case CP_HOLE: count = 3; break;
            case CP_QUAD: count = 4; break;
            case CP_BOX: count = 5; break;
            case CP_CUBIC: count = 6; break;
            case CP_CLOSE: continue;
            default: return 0;
            }
        } else {
            switch (op) {
            case CV_PATH:
                if (i >= end) return 0;
                art->code[at++] = (int)a[i++];
                continue;
            case CV_MIRROR: args = mirror; count = gnu_countof(mirror); break;
            case CV_CHARGE: args = battery; count = gnu_countof(battery); break;
            case CV_ROTATE: case CV_STROKE: case CV_TRANSLATE: count = 1; break;
            case CV_CIRCLE: count = 3; break;
            case CV_LINE: case CV_OVAL: count = 4; break;
            case CV_BOX: count = 5; break;
            case CV_ARC: case CV_WEDGE: count = 6; break;
            default: continue;
            }
        }
        if (args == a+i) {
            if (count > end - i) return 0;
            i += count;
        }
        for (int j = 0; j < count; ++j) {
            int k = operand(art, &used, args[j]);
            if (k < 0) return 0;
            art->code[at++] = k;
        }
        if (!paths && (op == CV_ROTATE || op == CV_MIRROR)) {
            int k = operand(art, &used, pivot);
            if (k < 0) return 0;
            art->code[at++] = k;
            art->code[at++] = k;
        }
        // Rounded rectangles store one radius, Canvas consumes rx and ry.
        if (count == 5 || (!paths && op == CV_CHARGE)) {
            art->code[at] = art->code[at - 1];
            ++at;
        }
        if (!paths && (op == CV_ARC || op == CV_WEDGE)) art->code[at++] = port_control_glyph_use_center(op);
    }
    if (symbol != CV_SYMBOLS || paths) return 0;
    // Separate columns remove the per-level stride from the redraw path.
    // Include the two distinct out-of-range speaker variants.
    for (int n=-1; n<=CV_LEVELS; ++n) {
        int row = CV_SYMBOLS + port_control_glyph_level_stride(n);
        if (port_control_glyph_valid_level(n)) {
            art->table[CV_LIGHT+n] = a[row];
            art->table[CV_BATTERY+n] = a[port_offset_1(row)];
        }
        float volume = port_control_glyph_below_zero(n) ? a[46] : port_control_glyph_above_full(n) ? a[45] : a[port_offset_2(row)];
        int id = CV_VOLUME;
        while (id < CV_SYMBOLS && a[id] != volume) ++id;
        if (id == CV_SYMBOLS) return 0;
        art->table[CV_SOUND+n+1] = art->table[CV_VALUES+id];
    }
    // Symbol order from control_edit.c. The editor always uses level 70,
    // including both volume occurrences. Store offsets, not drawable IDs.
    static constexpr int preview[] = {3,5,4,6,8,7,15,11,13,12,9,10,16,CV_VOLUME};
    static_assert(CV_PREVIEW + gnu_countof(preview) == CV_TABLE);
    for (size_t j = 0; j < gnu_countof(preview); ++j)
        art->table[CV_PREVIEW+j] = art->table[preview[j] == CV_VOLUME
            ? CV_SOUND+1+CV_PREVIEW_LEVEL : CV_VALUES+preview[j]];
    return at;
}

int control_panel_layout(int32_t out[CC_LAYOUT_WORDS], int w, int h, bool tablet, int count, int target) {
    if (count < 0 || count > 12) return 0;
    struct control_grid g = control_grid(w,h,tablet,count);
    // Reserve the page switcher before packing the grid. Leave the glyphs
    // at their original optical size and use the gaps for input.
    target = gnu_clamp(target,0,gnu_min(g.width,g.height)/4);
    if (!g.landscape && target > g.x)
        g.x = gnu_max(0,w - target - 2*g.big - g.gap);
    struct control_parts p = control_parts(&g);
    struct control_details d = control_details(&g,&p);
    int transfer = 0;
    if (target) {
        // Give the three transport buttons equal room without pushing the
        // two-column connectivity group or the rail out of the viewport.
        transfer = gnu_min(gnu_max(0,3*target-g.big),gnu_max(0,g.big-2*target-g.gap/2));
        p.keys.w = p.track.w = g.big + transfer;
        p.keys.h = gnu_max(p.keys.h,gnu_min(target,g.big/2));
        p.keys.y = g.big - p.keys.h - g.gap/2;
        int half = (g.big-transfer)/2;
        for (int j=0;j<CC_RADIOS;++j) {
            struct control_radio *a = &p.radio[j];
            if (a->interactive) {
                int side = gnu_min(half,gnu_max(a->side,target));
                a->pad += (side-a->side)/2;
                a->side = side;
                a->x = (j%2)*half + (half-side)/2;
                a->y = (j/2)*(g.big/2) + (g.big/2-side)/2;
            } else {
                // Center the noninteractive symbols in the fourth quadrant.
                int size = gnu_min(a->side,gnu_max(1,(half-g.gap/2)/2));
                a->x = half + (half-2*size)/2 + (j == 4 ? size : 0);
                a->y = g.big*3/4 - size + (j == 5 ? size : 0);
                a->side = size;
            }
        }
        p.radio_side = gnu_max(target,p.radio_side);
        d.volume_h = gnu_max(target,d.volume_h);
        p.settings.h = gnu_max(target,p.settings.h);
    }
    static_assert(sizeof p == 84*4 && sizeof p+sizeof d == CC_EXTENT*4);
    static_assert(offsetof(struct control_details,normal)==(127-84)*4 &&
                  offsetof(struct control_details,expanded)==(237-84)*4 &&
                  offsetof(struct control_gauge,fill)==9*4);
    memcpy(out,&p,42 * sizeof *out);
    memcpy(out+84,&d,sizeof d);
    // The visual radio order differs from the connection list's id order.
    // Pack each radio in binding order for a single forward read.
    for (int j=0; port_control_radio_has_row(j); ++j) {
        int r = port_control_radio_offset(j);
        const struct control_radio *a = &p.radio[j];
        out[r] = a->id;
        out[port_offset_1(r)] = a->x;
        out[port_offset_2(r)] = a->y;
        out[port_offset_3(r)] = a->side;
        out[port_offset_4(r)] = a->pad;
        out[port_offset_5(r)] = a->interactive;
        out[port_offset_6(r)] = a->color;
    }
    int32_t *slots = out+CC_EXTENT;
    slots[0] = g.extent;
    int total = port_control_layout_slot_count(count);
    for (int slot=0; slot<total; ++slot) {
        struct control_rect r = control_rect(&g,slot);
        if (slot == CC_EDIT && target > r.w) {
            int top = g.landscape ? 0 : control_rect(&g,CC_STATUS).h;
            int size = gnu_min(target,gnu_max(r.w,g.y-top));
            r.x = g.landscape ? w-size-g.gap : r.x+r.w-size;
            r.y = top + gnu_max(0,(g.y-top-size)/2);
            r.w = r.h = size;
        } else if (slot == CC_NETWORK) r.w -= transfer;
        else if (slot == CC_MUSIC) { r.x -= transfer; r.w += transfer; }
        int i = port_control_slot_offset(slot);
        slots[i] = r.x;
        slots[port_offset_1(i)] = r.y;
        slots[port_offset_2(i)] = r.w;
        slots[port_offset_3(i)] = r.h;
    }
    return CC_EXTENT + port_control_slot_offset(total);
}

// The same definitions drive glyph lookup, the two radio copies, live
// subscriptions, editor defaults and media keys. Slots are one-based here
// because zero in a directory binding means no state subscription.
struct glyph_name { char name[16]; uint8_t vector, local, button; };
struct action { struct glyph_name glyph; const char *label; };
static const struct action actions[] = {
    {{"airplane",3,3,0}, "Airplane Mode"}, {{"wifi",5,6,0}, "Wi-Fi"},
    {{"data",4,5,0}, "Cellular Data"}, {{"bluetooth",6,7,0}, "Bluetooth"},
    {{"hotspot",8,9,0}, "Personal Hotspot"}, {{"sync",7,8,0}, "Sync"},
    {{"rotation",9,10,1}, "Portrait Orientation Lock"}, {{"silent",10,11,2}, "Silent Mode"},
    {{"flash",17,18,3}, "Flash"}, {{"alarm",18,19,0}, "Alarm"},
    {{"calculator",19,20,0}, "Calculator"}, {{"camera",20,21,0}, "Camera"},
    {{"record",21,22,0}, "Screen Record"}, {{"appearance",25,25,4}, "Appearance"},
    {{"battery",23,23,5}, "Battery"}, {{"voice",24,24,0}, "Voice Memo"},
    {{"settings",28,26,0}, "Settings"},
    {{"previous",11,12,0}, "Previous"}, {{"play",13,14,0}, "Play"},
    {{"next",12,13,0}, "Next"}, {{"pause",14,15,0}, "Pause"}
};
static_assert(gnu_countof(actions) == CC_ACTIONS);

int control_actions(uint16_t out[CC_ACTION_CHARS], int32_t probes[CC_PROBES]) {
    int at = 0;
    for (int i = 0; i < CC_ACTIONS; ++i) {
        const struct glyph_name *g = &actions[i].glyph;
        if (i < CC_RADIOS) probes[i] = (1 << (8+i)) | i;
        if (g->button) {
            int slot = g->button-1;
            probes[CC_RADIOS+slot] = (button_flags[slot] << 8) | i;
        }
        const char *fields[] = {g->name, actions[i].label};
        for (size_t j = 0; j < gnu_countof(fields); ++j) {
            const char *s = fields[j];
            if (at) {
                if (at == CC_ACTION_CHARS) return 0;
                out[at++] = '\n';
            }
            while (*s) {
                if (at == CC_ACTION_CHARS) return 0;
                out[at++] = *s++;
            }
        }
    }
    return at;
}

// Android supplies changes in metadata references. A playback transition
// affects the track fallback only when there is no title. Losing a title
// also restores the launcher label when the session provides no artist.
int control_media_plan(const struct control_panel *p, bool initial, int changes,
                       bool title, bool artist, bool title_changed, bool artist_changed,
                       bool visible) {
    int plan = visible && p->pending ? CC_SHOW_TIME : 0;
    if (initial || title_changed || (!title && (changes & CC_PLAYING)))
        plan |= title ? CC_TITLE : p->sample.playing ? CC_PLAYING_TEXT : CC_IDLE;
    if (initial || artist_changed || (!artist && title_changed))
        plan |= (artist ? CC_ARTIST : title ? CC_BLANK : CC_LAUNCHER) << CC_ARTIST_SHIFT;
    if (p->play >= 0) {
        int play = CC_ACTIONS - CC_KEYS + 1, pause = CC_ACTIONS - 1;
        plan |= (p->play ? pause : play) << CC_KEY_SHIFT;
    }
    return plan;
}

// A binding packs the vector, optional Android artwork and optional live
// button slot. Aliases can share a vector without inheriting the private
// resource or system-state subscription of its canonical name.
int control_directory(uint16_t out[CC_DIRECTORY]) {
    static const struct glyph_name names[] = {
        {"plus",1,1,0}, {"favorites",2,2,0}, {"page_network",4,4,0}, {"network",4,0,0},
        {"rotate",9,0,0}, {"dnd",10,0,0}, {"focus",10,0,0},
        {"page_music",15,16,0}, {"music",15,17,0}, {"brightness",16,0,0},
        {"sound",41,0,0}, {"volume",41,0,0}, {"torch",17,0,0}, {"flashlight",17,0,0},
        {"clock",18,0,0}, {"timer",18,0,0}, {"calc",19,0,0}, {"screen_record",21,0,0},
        {"screenrecord",21,0,0}, {"screenshot",22,0,0}, {"saver",23,0,0},
        {"microphone",24,0,0}, {"recorder",24,0,0}, {"dark",25,0,0}, {"dark_mode",25,0,0},
        {"night",26,0,0}, {"night_shift",26,0,0}, {"nightlight",26,0,0},
        {"note",27,0,0}, {"notes",27,0,0}, {"location",29,0,0}
    };
    static_assert(gnu_countof(names) + CC_ACTIONS < CC_BUCKETS);
    memset(out,0,CC_BUCKETS*sizeof *out);
    int at=CC_BUCKETS;
    for (size_t i=0; i<CC_ACTIONS+gnu_countof(names); ++i) {
        const struct glyph_name *entry = i < CC_ACTIONS ? &actions[i].glyph : &names[i-CC_ACTIONS];
        int length=(int)strlen(entry->name);
        if (at+3+length>CC_DIRECTORY) return 0;
        uint32_t hash=0;
        for (int j=0; j<length; ++j) hash=31*hash+entry->name[j];
        int bucket=hash%CC_BUCKETS;
        while (out[bucket]) bucket=(bucket+1)%CC_BUCKETS;
        out[bucket]=at;
        out[at++]=length;
        out[at++]=entry->vector | entry->local<<6 | entry->button<<11;
        for (int j=0; j<length; ++j) out[at++]=entry->name[j];
        out[at++] = i >= CC_RADIOS+CC_FIXED && i < CC_ACTIONS-CC_KEYS ? i : 0;
    }
    return at;
}
