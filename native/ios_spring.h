// SPDX-License-Identifier: GPL-3.0-only
#ifndef IOS_SPRING_H
#define IOS_SPRING_H

// Standalone GNU23, link with -lm. Unit mass. Positions can be in any
// consistent units, velocities in units/second and all times in seconds.
#include <math.h>
#include <stdint.h>
#include <stdckdint.h>

typedef struct { double position, velocity, target; } ios_spring;
typedef struct { double stiffness, damping; } ios_spring_params;

static constexpr ios_spring_params SPRING_CRISP  = {400., 40.};   // zeta 1
static constexpr ios_spring_params SPRING_SHEET  = {324., 29.52}; // zeta .82
static constexpr ios_spring_params SPRING_BOUNCY = {900., 39.};   // zeta .65
static constexpr double IOS_SPRING_EPSILON = 1e-4;

// Response is the undamped period, not a deadline for settling.
static inline ios_spring_params ios_spring_response(double seconds, double damping_fraction) {
    constexpr double tau = 6.2831853071795864769;
    if (!(seconds > 0) || !(damping_fraction >= 0)) return SPRING_CRISP;
    double omega = tau / seconds;
    ios_spring_params p = {omega * omega, 2 * omega * damping_fraction};
    return p.stiffness > 0 && isfinite(p.stiffness) && isfinite(p.damping) ? p : SPRING_CRISP;
}

[[gnu::const]] static inline ios_spring ios_spring_at(double value) {
    return (ios_spring){.position=value, .target=value};
}

// A retarget never resets the integrator or overwrites gesture momentum.
static inline void ios_spring_retarget(ios_spring *s, double target) {
    if (s != nullptr && isfinite(target)) s->target = target;
}

[[gnu::const]] static inline double ios_spring_dt(double seconds) {
    return seconds > 0 ? fmin(seconds, 1. / 30.) : 0;
}

// For monotonic int64 nanosecond frame clocks. A reset or a backwards
// timestamp cannot cause signed overflow or integrate backwards.
static inline double ios_spring_delta_ns(int64_t now, int64_t previous) {
    typeof(now) elapsed;
    if (now <= previous) return 0;
    if (__builtin_expect(ckd_sub(&elapsed, now, previous), false)) return 1. / 30.;
    return ios_spring_dt(elapsed * 1e-9);
}

static inline bool ios_spring_settled(ios_spring *s) {
    if (fabs(s->position - s->target) > IOS_SPRING_EPSILON ||
        fabs(s->velocity) > IOS_SPRING_EPSILON) return false;
    s->position = s->target;
    s->velocity = 0;
    return true;
}

// Closed-form sample for an absolute display clock. No accumulated error,
// including when the renderer skips frames known to round to the same pixel.
static inline ios_spring ios_spring_crisp_at(ios_spring start, double omega, double elapsed) {
    if (!(elapsed > 0)) return start;
    const double x=start.position-start.target, b=start.velocity+omega*x;
    const double decay=exp(-omega*elapsed);
    start.position=start.target+(x+b*elapsed)*decay;
    start.velocity=(start.velocity-b*omega*elapsed)*decay;
    return start;
}

// Exact transition matrix for x'' + 2*a*x' + k*x = 0, x relative to target.
// Returns true only while another frame is needed.
static inline bool ios_spring_step(ios_spring *s, ios_spring_params params, double seconds) {
    if (s == nullptr || ios_spring_settled(s)) return false;
    const double dt = ios_spring_dt(seconds);
    if (dt == 0) return true;
    if (!(params.stiffness > 0) || !isfinite(params.stiffness) ||
        !(params.damping >= 0) || !isfinite(params.damping)) params = SPRING_CRISP;
    const double a = params.damping * .5, k = params.stiffness;
    const double disc = a*a - k;
    double c, b;
    if (fabs(disc) <= k * 1e-12) {
        *s=ios_spring_crisp_at(*s,a,dt);
        return !ios_spring_settled(s);
    } else if (disc < 0) {
        double w = sqrt(-disc), decay = exp(-a*dt);
        double sine, cosine;
        __builtin_sincos(w*dt, &sine, &cosine);
        c = decay * cosine;
        b = decay * sine / w;
    } else {
        // Two decaying roots avoid exp(-a*t)*cosh(w*t) overflow and
        // cancellation in the slow root for heavily overdamped systems.
        double w = sqrt(disc);
        double slow = exp(-k*dt/(a+w)), fast = exp(-(a+w)*dt);
        c = .5 * (slow+fast);
        b = .5 * (slow-fast) / w;
    }
    double x = s->position - s->target, v = s->velocity;
    s->position = s->target + (c+a*b)*x + b*v;
    s->velocity = (c-a*b)*v - (k*b)*x;
    if (!isfinite(s->position) || !isfinite(s->velocity)) *s = ios_spring_at(s->target);
    return !ios_spring_settled(s);
}

// Continuous exponential drag. retention is the fraction of velocity
// remaining after 1 ms (for example .998), independent of refresh rate.
static inline double ios_spring_project(double position, double velocity, double retention) {
    if (!(retention > 0 && retention < 1) || !isfinite(velocity)) return position;
    return position - velocity / (1000 * log(retention));
}

// Pass the uncompressed gesture coordinate. The visible overshoot approaches
// one viewport asymptotically. Interior points pass through unchanged.
static inline double ios_spring_rubber(double x, double lo, double hi, double viewport) {
    double edge = fmin(hi, fmax(lo, x));
    if (x == edge || !(viewport > 0)) return edge;
    double distance = fabs(x-edge);
    return edge + copysign(viewport / (1 + viewport / (.55*distance)), x-edge);
}

// Recover raw displacement when a finger catches a rebounding view.
// Bound the inverse near its asymptote to keep the next drag finite.
static inline double ios_spring_unrubber(double x, double lo, double hi, double size) {
    const double edge = fmin(hi, fmax(lo,x)), d = x-edge;
    if (d==0 || !(size>0)) return edge;
    return edge + d/(.55*fmax(.001,1-fabs(d)/size));
}

// Stateless sample for timelines with a mandatory handoff deadline. A
// critically damped unit step normalized to hit both endpoints exactly.
// This samples absolute phase, unlike the clamped live frame integrator.
static inline double ios_spring_progress(double phase) {
    if (phase <= 0) return 0;
    if (phase >= 1) return 1;
    constexpr double span = 6.6;
    double t = phase * span;
    return (1 - (1+t)*exp(-t)) / (1 - (1+span)*exp(-span));
}
#endif
