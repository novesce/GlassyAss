// SPDX-License-Identifier: GPL-3.0-only
#include "physics.h"

#include <math.h>

static constexpr float GA_PI_F = 3.14159265358979323846f;
static constexpr float GA_TAU_F = 6.28318530717958647692f;

static inline float ga_clamp_f(float x, float lo, float hi) {
    return (x < lo) ? lo : ((x > hi) ? hi : x);
}

static inline float ga_abs_f(float x) {
    return (x < 0.0f) ? -x : x;
}

void ga_spring_init(struct ga_spring *s, float pos, float stiffness, float damping, float epsilon) {
    if (s == nullptr) {
        return;
    }
    s->pos = pos;
    s->vel = 0.0f;
    s->target = pos;
    s->stiffness = (stiffness > 1.0f) ? stiffness : 280.0f;
    s->damping = (damping > 0.1f) ? damping : (2.0f * sqrtf(s->stiffness));
    s->epsilon = (epsilon > 1e-5f) ? epsilon : 0.001f;
}

void ga_spring_init_critical(struct ga_spring *s, float pos, float stiffness, float epsilon) {
    float k = (stiffness > 1.0f) ? stiffness : 280.0f;
    ga_spring_init(s, pos, k, 2.0f * sqrtf(k), epsilon);
}

void ga_spring_set_target(struct ga_spring *s, float target) {
    if (s == nullptr) {
        return;
    }
    s->target = target;
}

bool ga_spring_is_settled(const struct ga_spring *s) {
    if (s == nullptr) {
        return true;
    }
    float disp = ga_abs_f(s->target - s->pos);
    float spd = ga_abs_f(s->vel);
    return disp <= s->epsilon && spd <= (s->epsilon * 8.0f);
}

bool ga_spring_step(struct ga_spring *s, float dt_sec) {
    if (s == nullptr) {
        return false;
    }
    float dt = ga_clamp_f(dt_sec, 0.0f, 0.05f);
    if (dt <= 0.0f) {
        return !ga_spring_is_settled(s);
    }

    constexpr uint32_t substeps = (TUNED_SPRING_SUBSTEPS > 0u) ? TUNED_SPRING_SUBSTEPS : 2u;
    const float h = dt / (float)substeps;
    const float k = s->stiffness;
    const float c = s->damping;
    const float target = s->target;

    float pos = s->pos;
    float vel = s->vel;

    // Symplectic / midpoint substep integration for rock-solid stability across 60/90/120/144Hz
    for (uint32_t i = 0u; i < substeps; ++i) {
        float acc1 = k * (target - pos) - c * vel;
        float mid_pos = pos + 0.5f * h * vel;
        float mid_vel = vel + 0.5f * h * acc1;
        float acc2 = k * (target - mid_pos) - c * mid_vel;
        pos += h * mid_vel;
        vel += h * acc2;
    }

    s->pos = pos;
    s->vel = vel;

    if (ga_spring_is_settled(s)) {
        s->pos = target;
        s->vel = 0.0f;
        return false;
    }
    return true;
}

bool ga_fling_step(float *pos, float *vel, float friction, float stop_vel, float dt_sec) {
    if (pos == nullptr || vel == nullptr) {
        return false;
    }
    float dt = ga_clamp_f(dt_sec, 0.0f, 0.05f);
    float f = (friction > 0.1f) ? friction : 4.2f;
    float thresh = (stop_vel > 0.1f) ? stop_vel : 12.0f;

    float v0 = *vel;
    if (ga_abs_f(v0) <= thresh) {
        *vel = 0.0f;
        return false;
    }
    float decay = expf(-f * dt);
    float v1 = v0 * decay;
    // Exact integral of v0 * exp(-f*t) over [0, dt]
    *pos += (v0 - v1) / f;
    *vel = v1;

    if (ga_abs_f(v1) <= thresh) {
        *vel = 0.0f;
        return false;
    }
    return true;
}

float ga_fling_project(float pos, float vel, float friction) {
    float f = (friction > 0.1f) ? friction : 4.2f;
    return pos + (vel / f);
}

float ga_rubber_band(float overscroll, float dim, float coeff) {
    float d = (dim > 1.0f) ? dim : 1.0f;
    float c = (coeff > 0.01f) ? coeff : 0.55f;
    float sign = (overscroll < 0.0f) ? -1.0f : 1.0f;
    float x = ga_abs_f(overscroll);
    float scaled = (1.0f - (1.0f / ((x * c / d) + 1.0f))) * d;
    return sign * scaled;
}

int32_t ga_page_snap_target(float pos_px, float vel_px_s, float page_span_px, int32_t page_count) {
    if (page_count <= 1 || page_span_px <= 1.0f) {
        return 0;
    }
    float projected = ga_fling_project(pos_px, vel_px_s, 5.0f);
    float page_f = projected / page_span_px;
    int32_t target = (int32_t)floorf(page_f + 0.5f);
    if (target < 0) {
        target = 0;
    }
    if (target >= page_count) {
        target = page_count - 1;
    }
    return target;
}

bool ga_page_spring_step(struct ga_spring *page_spring, int32_t target_page,
                         float page_span_px, float dt_sec) {
    if (page_spring == nullptr || page_span_px <= 1.0f) {
        return false;
    }
    page_spring->target = (float)target_page * page_span_px;
    return ga_spring_step(page_spring, dt_sec);
}

void ga_launch_zoom_begin(struct ga_zoom_spring *z, float start_scale, float start_radius) {
    if (z == nullptr) {
        return;
    }
    ga_spring_init(&z->progress, 0.0f, 360.0f, 34.0f, 0.001f);
    z->progress.target = 1.0f;
    z->scale = start_scale;
    z->alpha = 1.0f;
    z->corner_radius = start_radius;
    z->active = true;
}

bool ga_launch_zoom_step(struct ga_zoom_spring *z, float base_radius, float dt_sec) {
    if (z == nullptr || !z->active) {
        return false;
    }
    bool moving = ga_spring_step(&z->progress, dt_sec);
    float t = ga_clamp_f(z->progress.pos, 0.0f, 1.05f);
    z->scale = 1.0f + 0.12f * t;
    z->alpha = ga_clamp_f(1.0f - 0.15f * t, 0.0f, 1.0f);
    z->corner_radius = base_radius * ga_clamp_f(1.0f - t, 0.0f, 1.0f);
    if (!moving) {
        z->active = false;
    }
    return z->active;
}

void ga_folder_spring_init(struct ga_folder_spring *f) {
    if (f == nullptr) {
        return;
    }
    // Slight underdamping for tactile glass folder pop
    ga_spring_init(&f->open_t, 0.0f, 340.0f, 31.0f, 0.001f);
    f->backdrop_dim = 0.0f;
    f->icon_spread = 0.0f;
    f->open = false;
}

void ga_folder_spring_set_open(struct ga_folder_spring *f, bool open) {
    if (f == nullptr) {
        return;
    }
    f->open = open;
    f->open_t.target = open ? 1.0f : 0.0f;
}

bool ga_folder_spring_step(struct ga_folder_spring *f, float dt_sec) {
    if (f == nullptr) {
        return false;
    }
    bool moving = ga_spring_step(&f->open_t, dt_sec);
    float t = ga_clamp_f(f->open_t.pos, 0.0f, 1.1f);
    f->backdrop_dim = ga_clamp_f(t * 0.42f, 0.0f, 0.50f);
    f->icon_spread = t;
    return moving;
}

void ga_edit_jiggle(float time_sec, uint32_t slot_index,
                    float *out_angle_deg, float *out_dx_dp, float *out_dy_dp) {
    float phase = (float)(slot_index % 17u) * 0.6180339f * GA_TAU_F;
    float w_rot = 15.5f + (float)(slot_index % 5u) * 0.35f;
    float w_xy  = 11.2f + (float)(slot_index % 3u) * 0.40f;
    float angle = sinf(time_sec * w_rot + phase) * 2.15f;
    float dx    = cosf(time_sec * w_xy + phase * 0.7f) * 0.85f;
    float dy    = sinf(time_sec * (w_xy * 1.13f) + phase * 1.3f) * 0.85f;
    if (out_angle_deg != nullptr) *out_angle_deg = angle;
    if (out_dx_dp != nullptr)     *out_dx_dp = dx;
    if (out_dy_dp != nullptr)     *out_dy_dp = dy;
}

float ga_locate_pulse(float elapsed_sec) {
    constexpr float duration = 1.1f;
    if (elapsed_sec <= 0.0f || elapsed_sec >= duration) {
        return 0.0f;
    }
    float u = elapsed_sec / duration;
    float envelope = sinf(u * GA_PI_F);
    float beats = 0.5f - 0.5f * cosf(u * 2.0f * GA_TAU_F);
    return ga_clamp_f(envelope * (0.35f + 0.65f * beats), 0.0f, 1.0f);
}

float ga_cc_elastic_pull(float drag_px, float max_pull_px, float velocity_px_s) {
    float span = (max_pull_px > 1.0f) ? max_pull_px : 240.0f;
    float eff = drag_px + velocity_px_s * 0.045f;
    if (eff <= 0.0f) {
        return 0.0f;
    }
    if (eff <= span) {
        return eff / span;
    }
    float extra = eff - span;
    float damped = ga_rubber_band(extra, span * 0.45f, 0.55f);
    return ga_clamp_f(1.0f + (damped / span), 0.0f, 1.15f);
}
