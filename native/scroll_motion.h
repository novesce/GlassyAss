// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "ios_spring.h"

// Positions increase towards the end of the content. Outside [0,limit],
// position is the visible (compressed) coordinate, never the raw finger.
enum { SCROLL_MOVE, SCROLL_RELEASE, SCROLL_TICK };
enum { STILL, COAST, REBOUND };
typedef struct { ios_spring axis; int phase; } scroll_motion;

static inline bool scroll_update(scroll_motion *m, int action, double input, double dt,
                                 double extent, double limit, bool elastic) {
    constexpr double retention=.998;
    const double drag = -1000*log(retention);
    ios_spring *s=&m->axis;
    const double edge=fmin(limit,fmax(0,s->position));
    const double size=extent*.5;
    if (action==SCROLL_MOVE) {
        double raw=ios_spring_unrubber(s->position,0,limit,size)+input;
        *s=ios_spring_at(ios_spring_rubber(raw,0,limit,elastic?size:0));
        m->phase=STILL;
    } else if (action==SCROLL_RELEASE) {
        if (edge!=s->position || (edge<=0 && input<0) || (edge>=limit && input>0)) {
            s->target=edge;
            s->velocity=elastic ? .42*input : 0;
            m->phase=REBOUND;
        } else {
            s->velocity=input;
            s->target=ios_spring_project(s->position,input,retention);
            m->phase=input==0 ? STILL : COAST;
        }
    } else if (action==SCROLL_TICK && m->phase==COAST) {
        // Integrate the exponential exactly. Transfer the remaining velocity
        // at impact to the spring, using only the unused part of this tick.
        dt=ios_spring_dt(dt);
        const double decay=exp(-drag*dt);
        const double next=s->position+(s->target-s->position)*(1-decay);
        const double bound=fmin(limit,fmax(0,next));
        if (bound!=next || edge!=s->position) {
            double ratio=(bound-s->position)/(s->target-s->position);
            if (ratio>0 && ratio<1) dt=fmax(0,dt+log(1-ratio)/drag);
            s->velocity=elastic ? s->velocity*fmax(0,1-ratio)*.42 : 0;
            s->position=s->target=bound;
            m->phase=REBOUND;
        } else {
            s->position=next;
            s->velocity*=decay;
            if (fabs(s->target-next)<.5) {
                *s=ios_spring_at(fmin(limit,fmax(0,s->target)));
                m->phase=STILL;
            }
        }
    }
    if (m->phase==REBOUND) {
        s->target=fmin(limit,fmax(0,s->target));
        if (!elastic || !ios_spring_step(s,SPRING_CRISP,dt) ||
            (fabs(s->position-s->target)<.25 && fabs(s->velocity)<3)) {
            *s=ios_spring_at(s->target);
            m->phase=STILL;
        }
    }
    return m->phase!=STILL;
}
