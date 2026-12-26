// SPDX-License-Identifier: GPL-3.0-only
#include "contact.h"
#include "launch.h"
#include <math.h>

static bool stationary(const struct contact *p, float x, float y) {
    return fabsf(x - p->x) <= p->slop && fabsf(y - p->y) <= p->slop;
}

struct contact_result contact_event(struct home *s, int type, float x, float y, int64_t ns,
                                    int velocity, const struct command *scene, int count) {
    struct contact_result out = {NONE, {NONE, NONE}};
    if (!s || !s->pages) return out;
    struct contact *p = &s->contact;
    if (type == DOWN) {
        p->x = x;
        p->y = y;
        p->badge = s->editing ? badge_at(s, scene, count, x, y) : NONE;
        out.action = input(s, type, x, y, ns);
        // Only empty-space editing is excluded from the system gesture margins.
        bool inside = x >= p->left && x < p->right && y >= p->top && y < p->bottom;
        p->hold = p->badge == NONE && !s->indicator_down && (s->press >= 0 || inside);
        out.data[0] = !p->hold ? -1 : s->press >= 0 ? 300 : 0;
        out.data[1] = p->badge;
        return out;
    }
    if (type == LONG_PRESS) {
        if (!p->hold) return out;
        x = p->x;
        y = p->y;
    }
    bool drop = type == MOVE && p->hold && !stationary(p, x, y);
    if (drop || type != MOVE) p->hold = false;
    if (type == UP) {
        int badge = p->badge;
        p->badge = NONE;
        if (badge != NONE && stationary(p, x, y)) {
            bool inside = s->editing && badge == badge_at(s, scene, count, x, y);
            input(s, CANCEL, x, y, ns);
            if (inside) {
                out.action = REMOVE_BADGE;
                out.data[0] = badge;
            }
            return out;
        }
        s->velocity = velocity;
    } else if (type == CANCEL || type == POINTER_CHANGE) {
        p->badge = NONE;
    }
    out.action = input(s, type, x, y, ns);
    if (type == UP && out.action == CONTEXT && s->editing && s->folders &&
            s->src >= 0 && s->src < s->count && s->folders[s->src])
        out.action = s->src;
    if (out.action <= CONTEXT) {
        out.data[0] = s->src;
        out.data[1] = s->dst;
    } else if (drop && out.action == NONE) {
        out.action = DROP_TIMER;
    }
    return out;
}
