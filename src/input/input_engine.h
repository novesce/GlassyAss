// SPDX-License-Identifier: GPL-3.0-only
// Pure C23 Native AInputQueue + epoll/eventfd Input Engine, Multi-Touch Tracker,
// Palm Rejection, Insets/Cutout/IME Manager, and High-Level Gesture Classifier.
#pragma once

#include "../core/ipc_protocol.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    GA_INPUT_MAX_POINTERS       = 10u,
    GA_INPUT_VEL_SAMPLES        = 8u,
    GA_INPUT_EVENT_QUEUE_CAP    = 64u,
    GA_INPUT_LONG_PRESS_MS      = 300u,
    GA_INPUT_REORDER_DWELL_MS   = 650u,
    GA_INPUT_DOUBLE_TAP_MS      = 280u,
    GA_INPUT_EDGE_GRIP_MS       = 80u,
};

enum ga_raw_touch_action : uint8_t {
    GA_TOUCH_DOWN   = 0,
    GA_TOUCH_MOVE   = 1,
    GA_TOUCH_UP     = 2,
    GA_TOUCH_CANCEL = 3,
};

enum ga_input_event_type : uint8_t {
    GA_EVT_NONE                 = 0,
    GA_EVT_TAP                  = 1,
    GA_EVT_DOUBLE_TAP           = 2,
    GA_EVT_LONG_PRESS           = 3,  // 300ms icon menu
    GA_EVT_REORDER_DWELL        = 4,  // 650ms reorder pickup
    GA_EVT_SWIPE_LEFT           = 5,
    GA_EVT_SWIPE_RIGHT          = 6,
    GA_EVT_SWIPE_UP             = 7,
    GA_EVT_SWIPE_DOWN           = 8,
    GA_EVT_CONTROL_CENTER_PULL  = 9,  // Right-edge Control Center pull-down
    GA_EVT_PINCH                = 10,
    GA_EVT_DRAG_START           = 11,
    GA_EVT_DRAG_MOVE            = 12,
    GA_EVT_DRAG_DROP            = 13,
    GA_EVT_KEY_BACK             = 14,
    GA_EVT_KEY_HOME             = 15,
    GA_EVT_KEY_CHAR             = 16,
};

struct ga_input_event {
    enum ga_input_event_type type;
    int32_t  pointer_id;
    int32_t  keycode;
    uint32_t unicode_char;
    float    x, y;
    float    dx, dy;
    float    vx, vy;        // Velocity in px/s
    float    scale;         // Pinch scale ratio (1.0 default)
    int64_t  timestamp_ns;
};

struct ga_vel_sample {
    float   x, y;
    int64_t ts_ns;
};

struct ga_touch_pointer {
    int32_t  id;
    bool     active;
    bool     palm_rejected;
    bool     moved_past_slop;
    bool     long_press_fired;
    bool     reorder_dwell_fired;
    bool     dragging;
    bool     cc_eligible;
    bool     pinch_consumed;
    float    down_x, down_y;
    float    x, y;
    float    touch_major;
    float    touch_minor;
    int64_t  down_ns;
    int64_t  last_ns;
    struct ga_vel_sample history[GA_INPUT_VEL_SAMPLES];
    uint8_t  hist_head;
    uint8_t  hist_count;
};

struct ga_insets_state {
    int32_t width, height;
    int32_t top, bottom, left, right;
    int32_t cutout_top, cutout_bottom, cutout_left, cutout_right;
    int32_t ime_bottom;
    float   density;
    int32_t smallest_dp;
    uint32_t flags;
};

struct ga_safe_rect {
    int32_t left, top, right, bottom;
};

struct ga_input_engine {
    // epoll + eventfd wakeup loop
    int      epoll_fd;
    int      wake_fd;
    void    *android_queue; // AInputQueue* on Android, nullptr on host

    // Screen & insets
    struct ga_insets_state insets;
    float    touch_slop_px;
    float    palm_size_px;      // 32dp equivalent
    float    edge_zone_px;      // 14dp edge palm/grip band

    // Multi-touch state (up to 10 active pointers)
    struct ga_touch_pointer pointers[GA_INPUT_MAX_POINTERS];
    uint32_t active_count;
    uint64_t palm_rejections;

    // Edge-grip suppression & double-tap tracking
    int64_t  last_edge_touch_ns;
    int64_t  last_tap_ns;
    float    last_tap_x;
    float    last_tap_y;

    // 2-finger pinch tracking
    bool     pinch_active;
    float    pinch_initial_dist;
    float    pinch_last_dist;

    // Fixed-capacity event ring queue (zero allocations)
    struct ga_input_event queue[GA_INPUT_EVENT_QUEUE_CAP];
    uint32_t q_head;
    uint32_t q_tail;
    uint32_t q_dropped;
};

// Lifecycle
GA_NODISCARD bool ga_input_init(struct ga_input_engine *eng,
                                int32_t width,
                                int32_t height,
                                float density);
void ga_input_destroy(struct ga_input_engine *eng);

// epoll + eventfd wakeup control
void ga_input_wake(struct ga_input_engine *eng);
GA_NODISCARD int ga_input_wait(struct ga_input_engine *eng, int timeout_ms);

// Android AInputQueue binding & drain (safe no-op on host)
void ga_input_attach_android_queue(struct ga_input_engine *eng, void *ainput_queue, void *alooper);
void ga_input_detach_android_queue(struct ga_input_engine *eng, void *ainput_queue);
uint32_t ga_input_drain_android_queue(struct ga_input_engine *eng);

// Insets, Cutouts, and IME Manager
void ga_insets_apply(struct ga_input_engine *eng, const struct ga_insets_payload *insets);
GA_NODISCARD struct ga_safe_rect ga_insets_safe_rect(const struct ga_insets_state *st,
                                                     bool include_ime) GA_REPRODUCIBLE;
GA_NODISCARD bool ga_insets_point_in_cutout(const struct ga_insets_state *st,
                                            float x, float y) GA_REPRODUCIBLE;
GA_NODISCARD bool ga_insets_ime_visible(const struct ga_insets_state *st) GA_REPRODUCIBLE;

// Raw touch & key injection (used by Android AInputQueue AND host unit tests; ZERO allocs)
void ga_input_feed_touch(struct ga_input_engine *eng,
                         enum ga_raw_touch_action action,
                         int32_t pointer_id,
                         float x,
                         float y,
                         float touch_major_px,
                         float touch_minor_px,
                         int64_t timestamp_ns);

void ga_input_feed_key(struct ga_input_engine *eng,
                       int32_t keycode,
                       uint32_t unicode_char,
                       bool is_down,
                       int64_t timestamp_ns);

// Advance dwell timers (fires 300ms GA_EVT_LONG_PRESS & 650ms GA_EVT_REORDER_DWELL)
void ga_input_tick(struct ga_input_engine *eng, int64_t now_ns);

// Velocity query & high-level event dequeue
void ga_input_pointer_velocity(const struct ga_input_engine *eng,
                               int32_t pointer_id,
                               float *out_vx,
                               float *out_vy);
GA_NODISCARD bool ga_input_poll_event(struct ga_input_engine *eng,
                                      struct ga_input_event *out_evt);
