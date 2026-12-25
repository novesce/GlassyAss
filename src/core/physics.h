// SPDX-License-Identifier: GPL-3.0-only
// Isolated Non-IEEE Spring Physics & Motion Curve Module.
// Compile src/core/physics.c with -ffast-math ONLY on this translation unit.
#pragma once

#include "ipc_protocol.h"
#include <stdint.h>

struct ga_spring {
    float pos;
    float vel;
    float target;
    float stiffness; // k (e.g., 260..420)
    float damping;   // c (critical = 2 * sqrt(k))
    float epsilon;   // settle threshold
};

struct ga_zoom_spring {
    struct ga_spring progress; // 0 = icon, 1 = full screen
    float scale;
    float alpha;
    float corner_radius;
    bool  active;
};

struct ga_folder_spring {
    struct ga_spring open_t; // 0 = closed, 1 = open
    float backdrop_dim;
    float icon_spread;
    bool  open;
};

void ga_spring_init(struct ga_spring *s, float pos, float stiffness, float damping, float epsilon);
void ga_spring_init_critical(struct ga_spring *s, float pos, float stiffness, float epsilon);
void ga_spring_set_target(struct ga_spring *s, float target);
GA_NODISCARD bool ga_spring_is_settled(const struct ga_spring *s);
GA_NODISCARD bool ga_spring_step(struct ga_spring *s, float dt_sec);

// Fling deceleration & projection
GA_NODISCARD bool ga_fling_step(float *pos, float *vel, float friction, float stop_vel, float dt_sec);
GA_NODISCARD float ga_fling_project(float pos, float vel, float friction) GA_UNSEQUENCED;

// Rubber-band edge overscroll (signed overscroll distance, viewport dim, stiffness factor c ~ 0.55)
GA_NODISCARD float ga_rubber_band(float overscroll, float dim, float coeff) GA_UNSEQUENCED;

// Page snap target & spring step
GA_NODISCARD int32_t ga_page_snap_target(float pos_px, float vel_px_s, float page_span_px,
                                         int32_t page_count) GA_UNSEQUENCED;
GA_NODISCARD bool ga_page_spring_step(struct ga_spring *page_spring, int32_t target_page,
                                      float page_span_px, float dt_sec);

// Launch-zoom spring (icon -> full window)
void ga_launch_zoom_begin(struct ga_zoom_spring *z, float start_scale, float start_radius);
GA_NODISCARD bool ga_launch_zoom_step(struct ga_zoom_spring *z, float base_radius, float dt_sec);

// Folder open/close spring
void ga_folder_spring_init(struct ga_folder_spring *f);
void ga_folder_spring_set_open(struct ga_folder_spring *f, bool open);
GA_NODISCARD bool ga_folder_spring_step(struct ga_folder_spring *f, float dt_sec);

// Edit-mode icon jiggle oscillator
void ga_edit_jiggle(float time_sec, uint32_t slot_index,
                    float *out_angle_deg, float *out_dx_dp, float *out_dy_dp);

// Locate-pulse spotlight curve in [0, 1]
GA_NODISCARD float ga_locate_pulse(float elapsed_sec) GA_UNSEQUENCED;

// Control Center elastic pull mapping drag distance + velocity to normalized reveal [0, 1.15]
GA_NODISCARD float ga_cc_elastic_pull(float drag_px, float max_pull_px,
                                      float velocity_px_s) GA_UNSEQUENCED;
