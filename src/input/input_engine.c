// SPDX-License-Identifier: GPL-3.0-only
// Pure C23 Native AInputQueue + epoll/eventfd Input Engine, Multi-Touch Tracker,
// Palm Rejection, Insets/Cutout/IME Manager, and Gesture Classifier.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "input_engine.h"

#include <errno.h>
#include <math.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/eventfd.h>
#include <unistd.h>

#ifdef __ANDROID__
#include <android/input.h>
#include <android/keycodes.h>
#include <android/looper.h>
#endif

// Standard Android keycodes mirrored for host testing
enum {
    GA_KEYCODE_HOME_VAL = 3,
    GA_KEYCODE_BACK_VAL = 4,
};

static inline int64_t ga_ms_to_ns(uint32_t ms) {
    return (int64_t)ms * 1000000LL;
}

static void ga_evt_push(struct ga_input_engine *eng, struct ga_input_event ev) {
    uint32_t next = (eng->q_head + 1u) % GA_INPUT_EVENT_QUEUE_CAP;
    if (next == eng->q_tail) {
        eng->q_dropped++;
        eng->q_tail = (eng->q_tail + 1u) % GA_INPUT_EVENT_QUEUE_CAP;
    }
    eng->queue[eng->q_head] = ev;
    eng->q_head = next;
}

// ---------------------------------------------------------------------------
// 1. Lifecycle & epoll/eventfd Wakeup Loop
// ---------------------------------------------------------------------------

GA_NODISCARD bool ga_input_init(struct ga_input_engine *eng,
                                int32_t width,
                                int32_t height,
                                float density) {
    if (!eng) return false;
    memset(eng, 0, sizeof(*eng));

    eng->epoll_fd = -1;
    eng->wake_fd = -1;

    float d = density > 0.5f ? density : 1.0f;
    eng->insets.width = width > 0 ? width : 1080;
    eng->insets.height = height > 0 ? height : 1920;
    eng->insets.density = d;
    eng->touch_slop_px = 8.0f * d;
    eng->palm_size_px = 32.0f * d;
    eng->edge_zone_px = 14.0f * d;

    eng->epoll_fd = epoll_create1(EPOLL_CLOEXEC);
    eng->wake_fd = eventfd(0u, EFD_NONBLOCK | EFD_CLOEXEC);
    if (eng->epoll_fd >= 0 && eng->wake_fd >= 0) {
        struct epoll_event ev = {
            .events = EPOLLIN,
            .data.fd = eng->wake_fd,
        };
        (void)epoll_ctl(eng->epoll_fd, EPOLL_CTL_ADD, eng->wake_fd, &ev);
    }
    return true;
}

void ga_input_destroy(struct ga_input_engine *eng) {
    if (!eng) return;
    if (eng->wake_fd >= 0) close(eng->wake_fd);
    if (eng->epoll_fd >= 0) close(eng->epoll_fd);
    memset(eng, 0, sizeof(*eng));
    eng->epoll_fd = -1;
    eng->wake_fd = -1;
}

void ga_input_wake(struct ga_input_engine *eng) {
    if (!eng || eng->wake_fd < 0) return;
    uint64_t one = 1ull;
    ssize_t r = write(eng->wake_fd, &one, sizeof(one));
    (void)r;
}

GA_NODISCARD int ga_input_wait(struct ga_input_engine *eng, int timeout_ms) {
    if (!eng || eng->epoll_fd < 0) return -1;
    struct epoll_event events[4];
    int n = epoll_wait(eng->epoll_fd, events, 4, timeout_ms);
    if (n > 0) {
        for (int i = 0; i < n; ++i) {
            if (events[i].data.fd == eng->wake_fd) {
                uint64_t val = 0ull;
                ssize_t r = read(eng->wake_fd, &val, sizeof(val));
                (void)r;
            }
        }
    }
    return n;
}

// ---------------------------------------------------------------------------
// 2. Insets, Display Cutouts, and IME Manager
// ---------------------------------------------------------------------------

void ga_insets_apply(struct ga_input_engine *eng, const struct ga_insets_payload *insets) {
    if (!eng || !insets) return;
    eng->insets.width = insets->width > 0 ? insets->width : eng->insets.width;
    eng->insets.height = insets->height > 0 ? insets->height : eng->insets.height;
    eng->insets.top = insets->top;
    eng->insets.bottom = insets->bottom;
    eng->insets.left = insets->left;
    eng->insets.right = insets->right;
    eng->insets.cutout_top = insets->cutout_top;
    eng->insets.cutout_bottom = insets->cutout_bottom;
    eng->insets.cutout_left = insets->cutout_left;
    eng->insets.cutout_right = insets->cutout_right;
    eng->insets.ime_bottom = insets->ime_bottom;
    if (insets->density > 0.5f) {
        eng->insets.density = insets->density;
        eng->touch_slop_px = 8.0f * insets->density;
        eng->palm_size_px = 32.0f * insets->density;
        eng->edge_zone_px = 14.0f * insets->density;
    }
    eng->insets.smallest_dp = insets->smallest_dp;
    eng->insets.flags = insets->flags;
}

GA_NODISCARD struct ga_safe_rect ga_insets_safe_rect(const struct ga_insets_state *st,
                                                     bool include_ime) GA_REPRODUCIBLE {
    struct ga_safe_rect r = {0, 0, 0, 0};
    if (!st) return r;
    int32_t l = st->left > st->cutout_left ? st->left : st->cutout_left;
    int32_t t = st->top > st->cutout_top ? st->top : st->cutout_top;
    int32_t ri = st->right > st->cutout_right ? st->right : st->cutout_right;
    int32_t b = st->bottom > st->cutout_bottom ? st->bottom : st->cutout_bottom;
    if (include_ime && st->ime_bottom > b) b = st->ime_bottom;
    r.left = l;
    r.top = t;
    r.right = (st->width > ri) ? (st->width - ri) : l;
    r.bottom = (st->height > b) ? (st->height - b) : t;
    return r;
}

GA_NODISCARD bool ga_insets_point_in_cutout(const struct ga_insets_state *st,
                                            float x, float y) GA_REPRODUCIBLE {
    if (!st) return false;
    if (st->cutout_top > 0 && y < (float)st->cutout_top) return true;
    if (st->cutout_bottom > 0 && y > (float)(st->height - st->cutout_bottom)) return true;
    if (st->cutout_left > 0 && x < (float)st->cutout_left) return true;
    if (st->cutout_right > 0 && x > (float)(st->width - st->cutout_right)) return true;
    return false;
}

GA_NODISCARD bool ga_insets_ime_visible(const struct ga_insets_state *st) GA_REPRODUCIBLE {
    return st && st->ime_bottom > st->bottom;
}

// ---------------------------------------------------------------------------
// 3. Multi-Touch Tracker, Palm Rejection, Velocity History & Gesture Classifier
// ---------------------------------------------------------------------------

static struct ga_touch_pointer *ga_find_pointer(struct ga_input_engine *eng, int32_t pid) {
    for (uint32_t i = 0; i < GA_INPUT_MAX_POINTERS; ++i) {
        if (eng->pointers[i].active && eng->pointers[i].id == pid) {
            return &eng->pointers[i];
        }
    }
    return nullptr;
}

static struct ga_touch_pointer *ga_alloc_pointer(struct ga_input_engine *eng, int32_t pid) {
    struct ga_touch_pointer *existing = ga_find_pointer(eng, pid);
    if (existing) return existing;
    for (uint32_t i = 0; i < GA_INPUT_MAX_POINTERS; ++i) {
        if (!eng->pointers[i].active) {
            memset(&eng->pointers[i], 0, sizeof(eng->pointers[i]));
            eng->pointers[i].id = pid;
            eng->pointers[i].active = true;
            eng->active_count++;
            return &eng->pointers[i];
        }
    }
    return nullptr;
}

static void ga_release_pointer(struct ga_input_engine *eng, struct ga_touch_pointer *p) {
    if (!p || !p->active) return;
    p->active = false;
    if (eng->active_count > 0u) eng->active_count--;
}

static void ga_record_vel_sample(struct ga_touch_pointer *p, float x, float y, int64_t ts_ns) {
    p->history[p->hist_head] = (struct ga_vel_sample){x, y, ts_ns};
    p->hist_head = (uint8_t)((p->hist_head + 1u) % GA_INPUT_VEL_SAMPLES);
    if (p->hist_count < GA_INPUT_VEL_SAMPLES) p->hist_count++;
}

static void ga_compute_pointer_vel(const struct ga_touch_pointer *p, float *out_vx, float *out_vy) {
    float vx = 0.0f, vy = 0.0f;
    if (p && p->hist_count >= 2u) {
        uint8_t newest_idx = (uint8_t)((p->hist_head + GA_INPUT_VEL_SAMPLES - 1u) % GA_INPUT_VEL_SAMPLES);
        uint8_t oldest_idx = (p->hist_count < GA_INPUT_VEL_SAMPLES)
                           ? 0u
                           : p->hist_head;
        const struct ga_vel_sample *a = &p->history[oldest_idx];
        const struct ga_vel_sample *b = &p->history[newest_idx];
        int64_t dt_ns = b->ts_ns - a->ts_ns;
        if (dt_ns > 100000LL) { // > 0.1ms
            float dt_s = (float)dt_ns * 1e-9f;
            vx = (b->x - a->x) / dt_s;
            vy = (b->y - a->y) / dt_s;
        }
    }
    if (out_vx) *out_vx = vx;
    if (out_vy) *out_vy = vy;
}

void ga_input_pointer_velocity(const struct ga_input_engine *eng,
                               int32_t pointer_id,
                               float *out_vx,
                               float *out_vy) {
    if (!eng) {
        if (out_vx) *out_vx = 0.0f;
        if (out_vy) *out_vy = 0.0f;
        return;
    }
    for (uint32_t i = 0; i < GA_INPUT_MAX_POINTERS; ++i) {
        if (eng->pointers[i].active && eng->pointers[i].id == pointer_id) {
            ga_compute_pointer_vel(&eng->pointers[i], out_vx, out_vy);
            return;
        }
    }
    if (out_vx) *out_vx = 0.0f;
    if (out_vy) *out_vy = 0.0f;
}

static bool ga_is_edge_x(const struct ga_input_engine *eng, float x) {
    float w = (float)eng->insets.width;
    return (x <= eng->edge_zone_px) || (x >= w - eng->edge_zone_px);
}

static bool ga_any_other_finger_dragging(const struct ga_input_engine *eng, int32_t exclude_id) {
    for (uint32_t i = 0; i < GA_INPUT_MAX_POINTERS; ++i) {
        const struct ga_touch_pointer *p = &eng->pointers[i];
        if (p->active && !p->palm_rejected && p->id != exclude_id && (p->dragging || p->moved_past_slop)) {
            return true;
        }
    }
    return false;
}

static bool ga_should_reject_palm(struct ga_input_engine *eng,
                                  int32_t pid,
                                  float x,
                                  float major_px,
                                  float minor_px,
                                  int64_t ts_ns,
                                  bool is_down) {
    // 1. Oversized contact area (> 32dp equivalent)
    if (major_px > eng->palm_size_px || minor_px > eng->palm_size_px) {
        return true;
    }
    bool on_edge = ga_is_edge_x(eng, x);
    if (on_edge) {
        // 2. Palm-edge contact while another active finger is dragging
        if (ga_any_other_finger_dragging(eng, pid)) {
            return true;
        }
        // 3. Broad edge contact (> 16dp on screen edge)
        if (major_px > eng->palm_size_px * 0.5f) {
            return true;
        }
        // 4. Rapid repeated edge grips within 80ms
        if (is_down) {
            if (eng->last_edge_touch_ns > 0 &&
                (ts_ns - eng->last_edge_touch_ns) < ga_ms_to_ns(GA_INPUT_EDGE_GRIP_MS)) {
                eng->last_edge_touch_ns = ts_ns;
                return true;
            }
            eng->last_edge_touch_ns = ts_ns;
        }
    }
    return false;
}

static void ga_update_pinch(struct ga_input_engine *eng, int64_t ts_ns) {
    struct ga_touch_pointer *a = nullptr;
    struct ga_touch_pointer *b = nullptr;
    uint32_t valid = 0u;
    for (uint32_t i = 0; i < GA_INPUT_MAX_POINTERS; ++i) {
        if (eng->pointers[i].active && !eng->pointers[i].palm_rejected) {
            if (!a) a = &eng->pointers[i];
            else if (!b) b = &eng->pointers[i];
            valid++;
        }
    }
    if (valid == 2u && a && b) {
        float dx = b->x - a->x;
        float dy = b->y - a->y;
        float dist = sqrtf(dx * dx + dy * dy);
        if (dist < 1.0f) dist = 1.0f;
        if (!eng->pinch_active) {
            eng->pinch_active = true;
            eng->pinch_initial_dist = dist;
            eng->pinch_last_dist = dist;
        } else if (fabsf(dist - eng->pinch_last_dist) >= 2.0f * eng->insets.density) {
            a->pinch_consumed = true;
            b->pinch_consumed = true;
            float scale = dist / eng->pinch_initial_dist;
            eng->pinch_last_dist = dist;
            ga_evt_push(eng, (struct ga_input_event){
                .type = GA_EVT_PINCH,
                .pointer_id = a->id,
                .x = (a->x + b->x) * 0.5f,
                .y = (a->y + b->y) * 0.5f,
                .scale = scale,
                .timestamp_ns = ts_ns,
            });
        }
    } else {
        eng->pinch_active = false;
    }
}

void ga_input_feed_touch(struct ga_input_engine *eng,
                         enum ga_raw_touch_action action,
                         int32_t pointer_id,
                         float x,
                         float y,
                         float touch_major_px,
                         float touch_minor_px,
                         int64_t timestamp_ns) {
    if (!eng) return;

    if (action == GA_TOUCH_DOWN) {
        struct ga_touch_pointer *p = ga_alloc_pointer(eng, pointer_id);
        if (!p) return;
        p->down_x = x;
        p->down_y = y;
        p->x = x;
        p->y = y;
        p->touch_major = touch_major_px;
        p->touch_minor = touch_minor_px;
        p->down_ns = timestamp_ns;
        p->last_ns = timestamp_ns;
        ga_record_vel_sample(p, x, y, timestamp_ns);

        if (ga_should_reject_palm(eng, pointer_id, x, touch_major_px, touch_minor_px, timestamp_ns, true)) {
            p->palm_rejected = true;
            eng->palm_rejections++;
            return;
        }

        // Control Center right-edge top pull-down eligibility
        float w = (float)eng->insets.width;
        float h = (float)eng->insets.height;
        bool top_right_zone = (x >= w * 0.65f) && (y <= h * 0.18f + (float)eng->insets.top);
        bool right_edge_zone = (x >= w - 24.0f * eng->insets.density) && (y <= h * 0.55f);
        p->cc_eligible = top_right_zone || right_edge_zone;

        ga_update_pinch(eng, timestamp_ns);
        return;
    }

    struct ga_touch_pointer *p = ga_find_pointer(eng, pointer_id);
    if (!p) return;

    if (action == GA_TOUCH_CANCEL) {
        ga_release_pointer(eng, p);
        ga_update_pinch(eng, timestamp_ns);
        return;
    }

    if (p->palm_rejected) {
        if (action == GA_TOUCH_UP) ga_release_pointer(eng, p);
        return;
    }

    // Dynamic palm check on move (palm flattening mid-gesture)
    if (action == GA_TOUCH_MOVE &&
        ga_should_reject_palm(eng, pointer_id, x, touch_major_px, touch_minor_px, timestamp_ns, false)) {
        p->palm_rejected = true;
        eng->palm_rejections++;
        return;
    }

    float prev_x = p->x;
    float prev_y = p->y;
    p->x = x;
    p->y = y;
    p->touch_major = touch_major_px;
    p->touch_minor = touch_minor_px;
    p->last_ns = timestamp_ns;
    ga_record_vel_sample(p, x, y, timestamp_ns);

    float dx = x - p->down_x;
    float dy = y - p->down_y;
    float dist = sqrtf(dx * dx + dy * dy);

    if (action == GA_TOUCH_MOVE) {
        if (dist > eng->touch_slop_px) {
            p->moved_past_slop = true;
            if ((p->long_press_fired || p->reorder_dwell_fired) && !p->dragging) {
                p->dragging = true;
                ga_evt_push(eng, (struct ga_input_event){
                    .type = GA_EVT_DRAG_START,
                    .pointer_id = p->id,
                    .x = x, .y = y, .dx = dx, .dy = dy,
                    .scale = 1.0f,
                    .timestamp_ns = timestamp_ns,
                });
            }
        }
        if (p->dragging) {
            float vx = 0.0f, vy = 0.0f;
            ga_compute_pointer_vel(p, &vx, &vy);
            ga_evt_push(eng, (struct ga_input_event){
                .type = GA_EVT_DRAG_MOVE,
                .pointer_id = p->id,
                .x = x, .y = y,
                .dx = x - prev_x, .dy = y - prev_y,
                .vx = vx, .vy = vy,
                .scale = 1.0f,
                .timestamp_ns = timestamp_ns,
            });
        }
        ga_update_pinch(eng, timestamp_ns);
        return;
    }

    // GA_TOUCH_UP
    float vx = 0.0f, vy = 0.0f;
    ga_compute_pointer_vel(p, &vx, &vy);

    if (p->dragging) {
        ga_evt_push(eng, (struct ga_input_event){
            .type = GA_EVT_DRAG_DROP,
            .pointer_id = p->id,
            .x = x, .y = y, .dx = dx, .dy = dy, .vx = vx, .vy = vy,
            .scale = 1.0f,
            .timestamp_ns = timestamp_ns,
        });
    } else if (!eng->pinch_active && !p->pinch_consumed) {
        float swipe_thresh = 36.0f * eng->insets.density;
        if (!p->moved_past_slop && !p->long_press_fired && !p->reorder_dwell_fired) {
            // Tap or Double-Tap
            float dtap_r = 28.0f * eng->insets.density;
            float tdx = x - eng->last_tap_x;
            float tdy = y - eng->last_tap_y;
            bool is_double = (eng->last_tap_ns > 0)
                          && ((timestamp_ns - eng->last_tap_ns) <= ga_ms_to_ns(GA_INPUT_DOUBLE_TAP_MS))
                          && (tdx * tdx + tdy * tdy <= dtap_r * dtap_r);
            if (is_double) {
                eng->last_tap_ns = 0;
                ga_evt_push(eng, (struct ga_input_event){
                    .type = GA_EVT_DOUBLE_TAP,
                    .pointer_id = p->id,
                    .x = x, .y = y, .scale = 1.0f,
                    .timestamp_ns = timestamp_ns,
                });
            } else {
                eng->last_tap_ns = timestamp_ns;
                eng->last_tap_x = x;
                eng->last_tap_y = y;
                ga_evt_push(eng, (struct ga_input_event){
                    .type = GA_EVT_TAP,
                    .pointer_id = p->id,
                    .x = x, .y = y, .scale = 1.0f,
                    .timestamp_ns = timestamp_ns,
                });
            }
        } else if (dist >= swipe_thresh) {
            // Directional Swipe or Right-Edge Control Center Pull-Down
            enum ga_input_event_type et = GA_EVT_NONE;
            if (fabsf(dx) >= fabsf(dy)) {
                et = (dx < 0.0f) ? GA_EVT_SWIPE_LEFT : GA_EVT_SWIPE_RIGHT;
            } else if (dy > 0.0f && p->cc_eligible) {
                et = GA_EVT_CONTROL_CENTER_PULL;
            } else {
                et = (dy < 0.0f) ? GA_EVT_SWIPE_UP : GA_EVT_SWIPE_DOWN;
            }
            ga_evt_push(eng, (struct ga_input_event){
                .type = et,
                .pointer_id = p->id,
                .x = x, .y = y, .dx = dx, .dy = dy, .vx = vx, .vy = vy,
                .scale = 1.0f,
                .timestamp_ns = timestamp_ns,
            });
        }
    }

    ga_release_pointer(eng, p);
    ga_update_pinch(eng, timestamp_ns);
}

void ga_input_feed_key(struct ga_input_engine *eng,
                       int32_t keycode,
                       uint32_t unicode_char,
                       bool is_down,
                       int64_t timestamp_ns) {
    if (!eng || !is_down) return;
    enum ga_input_event_type et = GA_EVT_KEY_CHAR;
    if (keycode == GA_KEYCODE_BACK_VAL) et = GA_EVT_KEY_BACK;
    else if (keycode == GA_KEYCODE_HOME_VAL) et = GA_EVT_KEY_HOME;

    ga_evt_push(eng, (struct ga_input_event){
        .type = et,
        .pointer_id = -1,
        .keycode = keycode,
        .unicode_char = unicode_char,
        .scale = 1.0f,
        .timestamp_ns = timestamp_ns,
    });
}

void ga_input_tick(struct ga_input_engine *eng, int64_t now_ns) {
    if (!eng || eng->pinch_active) return;
    for (uint32_t i = 0; i < GA_INPUT_MAX_POINTERS; ++i) {
        struct ga_touch_pointer *p = &eng->pointers[i];
        if (!p->active || p->palm_rejected || p->moved_past_slop) continue;
        int64_t held_ns = now_ns - p->down_ns;
        if (!p->long_press_fired && held_ns >= ga_ms_to_ns(GA_INPUT_LONG_PRESS_MS)) {
            p->long_press_fired = true;
            ga_evt_push(eng, (struct ga_input_event){
                .type = GA_EVT_LONG_PRESS,
                .pointer_id = p->id,
                .x = p->x, .y = p->y, .scale = 1.0f,
                .timestamp_ns = now_ns,
            });
        }
        if (!p->reorder_dwell_fired && held_ns >= ga_ms_to_ns(GA_INPUT_REORDER_DWELL_MS)) {
            p->reorder_dwell_fired = true;
            ga_evt_push(eng, (struct ga_input_event){
                .type = GA_EVT_REORDER_DWELL,
                .pointer_id = p->id,
                .x = p->x, .y = p->y, .scale = 1.0f,
                .timestamp_ns = now_ns,
            });
        }
    }
}

GA_NODISCARD bool ga_input_poll_event(struct ga_input_engine *eng,
                                      struct ga_input_event *out_evt) {
    if (!eng || !out_evt || eng->q_head == eng->q_tail) return false;
    *out_evt = eng->queue[eng->q_tail];
    eng->q_tail = (eng->q_tail + 1u) % GA_INPUT_EVENT_QUEUE_CAP;
    return true;
}

// ---------------------------------------------------------------------------
// 4. Android AInputQueue Integration (guarded with #ifdef __ANDROID__)
// ---------------------------------------------------------------------------

void ga_input_attach_android_queue(struct ga_input_engine *eng, void *ainput_queue, void *alooper) {
    if (!eng) return;
    eng->android_queue = ainput_queue;
#ifdef __ANDROID__
    if (ainput_queue && alooper) {
        AInputQueue_attachLooper((AInputQueue *)ainput_queue,
                                 (ALooper *)alooper,
                                 1, nullptr, eng);
    }
#else
    (void)alooper;
#endif
}

void ga_input_detach_android_queue(struct ga_input_engine *eng, void *ainput_queue) {
    if (!eng) return;
#ifdef __ANDROID__
    if (ainput_queue) {
        AInputQueue_detachLooper((AInputQueue *)ainput_queue);
    }
#else
    (void)ainput_queue;
#endif
    if (eng->android_queue == ainput_queue) {
        eng->android_queue = nullptr;
    }
}

uint32_t ga_input_drain_android_queue(struct ga_input_engine *eng) {
    if (!eng) return 0u;
    uint32_t count = 0u;
#ifdef __ANDROID__
    AInputQueue *q = (AInputQueue *)eng->android_queue;
    if (!q) return 0u;
    AInputEvent *ev = nullptr;
    while (AInputQueue_getEvent(q, &ev) >= 0) {
        if (AInputQueue_preDispatchEvent(q, ev)) continue;
        int32_t handled = 0;
        int32_t type = AInputEvent_getType(ev);
        if (type == AINPUT_EVENT_TYPE_MOTION) {
            int32_t raw_act = AMotionEvent_getAction(ev);
            int32_t masked = raw_act & AMOTION_EVENT_ACTION_MASK;
            int32_t ptr_idx = (raw_act & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK)
                            >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT;
            int64_t ts = AMotionEvent_getEventTime(ev);
            size_t ptr_cnt = AMotionEvent_getPointerCount(ev);

            if (masked == AMOTION_EVENT_ACTION_MOVE) {
                for (size_t i = 0; i < ptr_cnt; ++i) {
                    ga_input_feed_touch(eng, GA_TOUCH_MOVE,
                                        AMotionEvent_getPointerId(ev, i),
                                        AMotionEvent_getX(ev, i),
                                        AMotionEvent_getY(ev, i),
                                        AMotionEvent_getTouchMajor(ev, i),
                                        AMotionEvent_getTouchMinor(ev, i),
                                        ts);
                }
                handled = 1;
            } else if ((size_t)ptr_idx < ptr_cnt) {
                enum ga_raw_touch_action act = GA_TOUCH_CANCEL;
                if (masked == AMOTION_EVENT_ACTION_DOWN || masked == AMOTION_EVENT_ACTION_POINTER_DOWN) {
                    act = GA_TOUCH_DOWN;
                } else if (masked == AMOTION_EVENT_ACTION_UP || masked == AMOTION_EVENT_ACTION_POINTER_UP) {
                    act = GA_TOUCH_UP;
                }
                ga_input_feed_touch(eng, act,
                                    AMotionEvent_getPointerId(ev, (size_t)ptr_idx),
                                    AMotionEvent_getX(ev, (size_t)ptr_idx),
                                    AMotionEvent_getY(ev, (size_t)ptr_idx),
                                    AMotionEvent_getTouchMajor(ev, (size_t)ptr_idx),
                                    AMotionEvent_getTouchMinor(ev, (size_t)ptr_idx),
                                    ts);
                handled = 1;
            }
        } else if (type == AINPUT_EVENT_TYPE_KEY) {
            int32_t kact = AKeyEvent_getAction(ev);
            int32_t kc = AKeyEvent_getKeyCode(ev);
            int64_t ts = AKeyEvent_getEventTime(ev);
            ga_input_feed_key(eng, kc, 0u, kact == AKEY_EVENT_ACTION_DOWN, ts);
            if (kc == AKEYCODE_BACK || kc == AKEYCODE_HOME) handled = 1;
        }
        AInputQueue_finishEvent(q, ev, handled);
        count++;
    }
#endif
    return count;
}
