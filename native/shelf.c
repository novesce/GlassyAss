// SPDX-License-Identifier: GPL-3.0-only
#include "shelf.h"
#include "ported.h"
#include "home.h"
#include "gnu23.h"
#include "launcher_math.h"
#include "power.h"
#include <math.h>

void shelf_reset(struct shelf_edge *e) {
    // A reset during a cancelled multi-touch stream must not expose its tail.
    *e = (struct shelf_edge){.target = e->target == SHELF_BLOCK ? SHELF_BLOCK : SHELF_NONE};
}

static struct shelf_effect release(struct shelf_edge *e, struct shelf_input in) {
    int actions = SHELF_CONSUME | SHELF_RELEASE;
    if (!e->direction) actions |= SHELF_CANCEL_CHILD;
    if (e->target == SHELF_GROUPS) {
        // Clear the preview unless focus successfully starts the transition.
        actions |= SHELF_PREVIEW;
        if (in.action == SHELF_UP && !e->scrolled && e->shift > 0 && in.opacity > 0)
            actions |= SHELF_OPEN;
    }
    e->target = SHELF_BLOCK;
    e->direction = 0;
    if (in.reduced || fabsf(e->shift) < .5f) {
        e->shift = 0;
        actions |= SHELF_TRANSLATE;
    } else {
        actions |= SHELF_SPRING;
    }
    e->release_shift = e->shift;
    return (struct shelf_effect){actions, e->shift, 0};
}

static struct shelf_effect move(struct shelf_edge *e, struct shelf_input in) {
    int actions = SHELF_CONSUME | SHELF_TRANSLATE;
    if (!e->direction) {
        float dy = in.y - e->anchor;
        if (!e->scrolled && (fabsf(dy) <= in.slop || fabsf(dy) <= fabsf(in.x - e->down_x)))
            return (struct shelf_effect){SHELF_PASS};
        if (dy == 0 || in.can_scroll) {
            // Handoff at the edge pays no second slop. A scroll back to
            // the top cannot turn into a search preview in the same drag.
            e->scrolled = true;
            e->anchor = in.y;
            return (struct shelf_effect){.actions = SHELF_TRACK};
        }
        actions |= SHELF_CANCEL_CHILD;
        e->direction = dy > 0 ? 1 : -1;
        // A new drag may catch a rebound part way through its return.
        e->anchor += (e->scrolled ? 0 : e->direction * in.slop) - 2 * e->shift;
    }
    float offset = (in.y - e->anchor) * .5f;
    e->shift = e->direction > 0 ? fmaxf(0, offset) : fminf(0, offset);
    float preview = 0;
    if (e->target == SHELF_GROUPS && !e->scrolled && e->direction > 0) {
        actions |= SHELF_PREVIEW;
        if (in.pull_distance > 0) preview = library_pull(e->shift / in.pull_distance);
    }
    return (struct shelf_effect){actions, e->shift, preview};
}

struct shelf_effect shelf_touch(struct shelf_edge *e, struct shelf_input in) {
    if (in.action == SHELF_DOWN) {
        // Keep any running spring independent of the new child gesture.
        e->target = in.target;
        e->down_x = in.x;
        e->anchor = in.y;
        e->scrolled = false;
        e->direction = 0;
    }
    if (e->target == SHELF_BLOCK) return (struct shelf_effect){.actions = SHELF_CONSUME};
    if (e->target == SHELF_NONE) return (struct shelf_effect){};
    switch (in.action) {
    case SHELF_DOWN:
        return (struct shelf_effect){.actions = SHELF_TRACK};
    case SHELF_MOVE:
        return move(e, in);
    case SHELF_POINTER_DOWN:
        return release(e, in);
    case SHELF_UP:
    case SHELF_CANCEL:
        if (e->direction) return release(e, in);
        e->target = SHELF_NONE;
        break;
    }
    return (struct shelf_effect){};
}

// Once a child is scrolling, intermediate TRACK moves only replace its
// anchor. Commit the last sample when the child reaches either boundary.
struct shelf_effect shelf_handoff(struct shelf_edge *e, float anchor, float y) {
    if (!e->scrolled || e->direction || (e->target != SHELF_GROUPS && e->target != SHELF_LIST))
        return (struct shelf_effect){};
    e->anchor = anchor;
    return move(e, (struct shelf_input){.action = SHELF_MOVE, .y = y});
}

float shelf_rebound(struct shelf_edge *e, int64_t elapsed_ns, bool attached) {
    float value = e->release_shift * library_return(elapsed_ns * 1e-9f);
    if (!attached || fabsf(value) < .5f) value = e->release_shift = 0;
    e->shift = value;
    return value;
}

float shelf_present(struct shelf_edge *e, struct shelf_sample *sample,
                    int64_t elapsed_ns, bool attached, bool direct) {
    const float previous = e->shift;
    float value = shelf_rebound(e, elapsed_ns, attached);
    // Test physical pixels, never dp. Don't quantize the shader or alter the
    // spring clock. A delayed callback must catch up immediately. Only hold
    // when Android's rounded window origin also stays in the same pixel.
    // The host replay selected the shortest window and smallest motion
    // threshold giving the full savings on the sampled software trace.
    constexpr int64_t window_ns = 26000000;
    constexpr float threshold = 3.f / 8.f;
    if (direct && value != 0 && !sample->held && sample->time_ns > 0 &&
        elapsed_ns > sample->time_ns && elapsed_ns - sample->time_ns <= window_ns &&
        fabsf(value - previous) < threshold && floorf(value + .5f) == floorf(previous + .5f)) {
        sample->held = true;
        // The next DOWN must catch the position actually on screen.
        e->shift = previous;
        return previous;
    }
    *sample = (struct shelf_sample){.time_ns = elapsed_ns};
    return value;
}

struct shelf_rows shelf_layers(int rows, int pitch, int budget, int top, int bottom) {
    if (top < 0) top = 0;
    if (pitch <= 0 || budget <= 0 || bottom <= top || top / pitch >= rows)
        return (struct shelf_rows){};
    int first = top / pitch, end = 1 + (bottom - 1) / pitch;
    if (end > rows) end = rows;
    if (end - first > budget) {
        // Prefer whole rows, then the more visible of the two clipped edges.
        int after = first + budget;
        if (top % pitch && bottom - after * pitch > pitch - top % pitch) first++;
        end = first + budget;
    }
    return (struct shelf_rows){first, end};
}

static int pixel(int64_t value) {
    return (int)gnu_clamp(value, INT32_MIN, INT32_MAX);
}

static struct shelf_band window(int count, int pitch, int capacity, int padding, int height,
                                int first, int margin) {
    int end = first + capacity;
    struct shelf_band b = {{first, end}, INT32_MIN, INT32_MAX};
    if (first) b.min_scroll = pixel((int64_t)first * pitch + padding - margin);
    if (end != count) b.max_scroll = pixel((int64_t)end * pitch + padding - height + margin);
    return b;
}

// A short cache needs the full viewport comparison on each miss. Otherwise
// the two ends of a window identify *both* exchanges: moving forward drops
// the old head and takes the new tail. Moving back does the reverse.
static int windows(int32_t *out, int words, int count, int pitch, int capacity,
                   int padding, int height, bool transitions) {
    if (capacity <= 0 || capacity >= count || height <= 0 || (int64_t)pitch * capacity < height)
        return 0;
    int n = count - capacity + 1;
    if (n > INT32_MAX / SHELF_WINDOW_WORDS) return 0;
    if (!out) return transitions ? n : 0;
    if (words < n * SHELF_WINDOW_WORDS) return 0;
    int margin = canvas_margin(pitch, capacity, height);
    for (int i = 0; i < n; ++i, out += SHELF_WINDOW_WORDS) {
        struct shelf_band b = window(count, pitch, capacity, padding, height, i, margin);
        out[SHELF_HEAD] = b.rows.first;
        out[SHELF_TAIL] = b.rows.end - transitions;
        out[SHELF_MIN] = b.min_scroll;
        out[SHELF_MAX] = b.max_scroll;
    }
    return n;
}

int shelf_windows(int32_t *out, int words, int count, int pitch, int capacity, int padding, int height) {
    return windows(out, words, count, pitch, capacity, padding, height, false);
}

int shelf_transitions(int32_t *out, int words, int count, int pitch, int capacity, int padding, int height) {
    return windows(out, words, count, pitch, capacity, padding, height, true) * SHELF_WINDOW_WORDS;
}

struct shelf_band shelf_canvas(int count, int pitch, int limit, int scroll, int padding,
                               int height, int previous) {
    int capacity = gnu_min(limit, count);
    if (capacity <= 0 || pitch <= 0)
        return (struct shelf_band){.min_scroll = INT32_MIN, .max_scroll = INT32_MAX};
    int top = pixel((int64_t)scroll - padding);
    int first = canvas_first(count, pitch, capacity, top, pixel((int64_t)top + height), previous);
    return window(count, pitch, capacity, padding, height, first, canvas_margin(pitch, capacity, height));
}

static void difference(struct shelf_rows a, struct shelf_rows b, struct shelf_rows runs[2]) {
    int left = gnu_clamp(b.first, a.first, a.end);
    int right = gnu_clamp(b.end, a.first, a.end);
    runs[0] = (struct shelf_rows){a.first, left};
    runs[1] = (struct shelf_rows){right, a.end};
}

struct shelf_update shelf_update(int count, int pitch, int limit, int scroll, int padding,
                                 int height, struct shelf_rows old) {
    count = gnu_max(0, count);
    old.first = gnu_clamp(old.first, 0, count);
    old.end = gnu_clamp(old.end, old.first, count);
    struct shelf_update update = {
        .band = shelf_canvas(count, pitch, limit, scroll, padding, height, old.first)
    };
    difference(old, update.band.rows, update.drop);
    difference(update.band.rows, old, update.add);
    return update;
}

struct shelf_rows shelf_slide(int count, int pitch, int layers, int scroll, int padding,
                              float shift, int covered, int height, bool visible) {
    int64_t offset = (int64_t)scroll - padding - ga_round(shift);
    return shelf_layers(count, pitch, visible ? layers & (CACHE_HOME - 1) : 0,
                        pixel(offset + covered), pixel(offset + height));
}

struct shelf_search shelf_search_frame(bool listing, float progress, float mode, float body,
                                       int initial, int span, int cancel, int hint, int inset, bool rtl) {
    // The body may already be visible from a pull. Interrupted animations
    // also start from the current width and two independent opacities.
    float target = listing ? 1 : 0;
    mode += (target - mode) * progress;
    body += (target - body) * progress;
    float center = span / 2 - hint / 2;
    float x = center + (inset - center) * mode;
    int delta = span - (listing ? cancel : 0) - initial;
    return (struct shelf_search){mode, body, rtl ? -x : x, initial + (int)(delta * progress)};
}

enum shelf_target shelf_target_at(struct shelf_hit hit, float x, float y) {
    if (hit.closing) return SHELF_BLOCK;
    bool inside = x >= hit.left && x < hit.right && y >= hit.top && y < hit.bottom;
    if (hit.panel) return inside ? SHELF_LIST : SHELF_NONE;
    if (hit.category || (!hit.listing && hit.body && y >= hit.bar_bottom)) return SHELF_BLOCK;
    if (y < hit.bar_bottom) return SHELF_NONE;
    if (!hit.listing) return SHELF_GROUPS;
    return hit.results && !(hit.rail && inside) ? SHELF_LIST : SHELF_NONE;
}

int shelf_begin(struct shelf_edge *edge, struct shelf_hit hit, float x, float y) {
    enum shelf_target target = shelf_target_at(hit, x, y);
    struct shelf_effect r = shelf_touch(edge, (struct shelf_input){
        .action = SHELF_DOWN, .target = target, .x = x, .y = y});
    if (port_shelf_grid_owner(target)) return SO_GRID;
    if (port_shelf_list_owner(target)) return SO_LIST;
    return port_shelf_dispatch_child(r.actions) ? SO_NONE : SO_BLOCK;
}

// Panel coordinates include any residual spring shift and use extents.
// Rail bounds use the absolute right edge and the occupied label height.
enum shelf_owner shelf_begin_region(struct shelf_edge *edge, struct shelf_hit hit,
        float x, float y, float origin) {
    if (hit.panel) hit.right += hit.left;
    else hit.top += origin;
    hit.bottom += hit.top;
    return shelf_begin(edge, hit, x, y);
}

int shelf_decide(int actions) {
    if (port_shelf_dispatch_child(actions)) return port_shelf_track_drag(actions) ? SD_TRACK : SD_PASS;
    int op;
    if (!port_shelf_stop_rebound(actions))
        op = port_shelf_apply_pull(actions) ? SD_DRAG : SD_CONSUME;
    else if (port_shelf_start_rebound(actions))
        op = port_shelf_cancel_child(actions) ? SD_CANCEL_SPRING : SD_SPRING;
    else if (actions & SHELF_RELEASE)
        op = port_shelf_cancel_child(actions) ? SD_CANCEL_RESET : SD_RESET;
    else
        op = SD_CATCH;
    return op | (port_shelf_focus_search(actions) ? SD_OPEN : port_shelf_show_pull(actions) ? SD_PREVIEW : 0);
}

int shelf_drag(struct shelf_edge *edge, struct shelf_input in, bool tracking, float anchor,
               float out[SHELF_PULL_WORDS]) {
    struct shelf_effect r = tracking && in.action == SHELF_MOVE
        ? shelf_handoff(edge, anchor, in.y) : shelf_touch(edge, in);
    if (r.actions > 0 && (r.actions & (SHELF_TRANSLATE | SHELF_PREVIEW))) {
        out[0] = r.shift;
        if (port_shelf_show_pull(r.actions)) {
            out[1] = r.preview;
            out[2] = port_shelf_pull_visibility(r.preview);
            out[3] = 1 - r.preview;
        }
    }
    return shelf_decide(r.actions);
}

struct shelf_adjustment shelf_contact_step(struct shelf_contact *c,
        enum shelf_contact_event event, int x, int y, int scroll, int slop, int height, bool follow) {
    if (event == SC_BEGIN) {
        *c = (struct shelf_contact){.x = x, .y = y, .scroll = scroll, .active = true, .following = follow};
        return (struct shelf_adjustment){.actions = SC_ACTIVE | (follow ? SC_FOLLOW : 0)};
    }
    if (!c->active) return (struct shelf_adjustment){};
    // ScrollView clamps at both ends. Use the actual movement, never the
    // requested lead. Any independent scroll ends this contact immediately.
    int moved = c->following ? scroll - c->scroll : 0;
    if (event == SC_SAMPLE) {
        struct shelf_adjustment r = {.actions = SC_ACTIVE};
        if (c->following) {
            int dy = (int)((unsigned)c->y - (unsigned)y);
            int dx = (int)((unsigned)c->x - (unsigned)x);
            int next = shelf_follow(dx, c->previous, dy, slop);
            c->previous = dy;
            r.actions |= SC_FOLLOW;
            if (next != moved) {
                r.actions |= SC_SCROLL_TO;
                r.value = (int)((unsigned)c->scroll + (unsigned)next);
            }
        }
        return r;
    }
    c->active = c->following = false;
    struct shelf_adjustment r = {.actions = SC_END};
    if (event == SC_FINISH && moved) {
        r.actions |= SC_SCROLL_TO;
        r.value = c->scroll;
    }
    if (event == SC_INTERCEPT && scroll == c->scroll + moved) {
        int delta = shelf_takeover(c->y, y, slop, height);
        // The first confirmed drag may be smaller than the preview.
        if (moved > 0 && delta >= 0 && delta < moved) delta = moved;
        if (moved < 0 && delta <= 0 && delta > moved) delta = moved;
        if (delta != moved) {
            r.actions |= SC_SCROLL_BY;
            r.value = delta - moved;
        }
    }
    return r;
}

int64_t shelf_dispatch(struct shelf_edge *edge, struct shelf_contact *contact,
        struct shelf_input in, bool tracking, float anchor, int scroll, float out[SHELF_PULL_WORDS]) {
    int decision = shelf_drag(edge, in, tracking, anchor, out);
    struct shelf_adjustment finish = {};
    if (in.action == SHELF_UP || in.action == SHELF_CANCEL)
        finish = shelf_contact_step(contact, SC_FINISH, 0, 0, scroll, 0, 0, false);
    return decision * (INT64_C(1) << 40) | ((int64_t)finish.actions << 32) | (uint32_t)finish.value;
}
