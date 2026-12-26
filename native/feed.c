// SPDX-License-Identifier: GPL-3.0-only
#include "feed.h"
#include "launcher_math.h"

unsigned feed_step(struct feed *s, enum feed_event event, bool reduced) {
    unsigned effects = FEED_RENDER;
    switch (event) {
    case FEED_SHOW:
        s->columns = ga_columns(s->columns);
        break;
    case FEED_BEGIN:
        if (s->mode != FEED_VIEW) return 0;
        s->mode = FEED_EDIT;
        effects |= FEED_TOP;
        break;
    case FEED_PICK:
        if (s->mode != FEED_EDIT) return 0;
        s->mode = FEED_PICKER;
        return FEED_OPEN;
    case FEED_BACK:
        if (s->mode == FEED_PICKER) {
            s->mode = FEED_EDIT;
            effects |= FEED_HIDE;
        } else if (s->mode == FEED_EDIT) {
            s->mode = FEED_VIEW;
            if (!reduced) effects |= FEED_FADE_OUT;
        } else {
            return 0;
        }
        break;
    case FEED_RESET:
        s->mode = FEED_VIEW;
        return FEED_HIDE | FEED_TOP;
    case FEED_TWO:
    case FEED_FOUR:
    case FEED_CLOCK:
        if (s->mode != FEED_PICKER) return 0;
        if (event == FEED_CLOCK) s->clock = 1;
        else s->columns = event == FEED_FOUR ? 4 : 2;
        s->mode = FEED_EDIT;
        effects |= FEED_HIDE | FEED_SAVE;
        break;
    case FEED_CLEAR_APPS:
    case FEED_CLEAR_CLOCK:
        if (s->mode != FEED_EDIT) return 0;
        if (event == FEED_CLEAR_CLOCK) s->clock = 0;
        else s->columns = 0;
        effects |= FEED_SAVE;
        break;
    default:
        return 0;
    }
    if (s->mode == FEED_EDIT && !reduced) effects |= FEED_FADE_IN;
    if (s->clock && s->columns == 4) effects |= FEED_WRAP;
    if (!s->clock && !s->columns && s->mode == FEED_VIEW) effects |= FEED_EMPTY;
    return effects;
}

struct feed_tiles feed_tiles(int ranked, int capacity, const uint8_t *apps, int count) {
    struct feed_tiles out = {ga_max(0, ga_min(ranked, capacity)), FEED_ALARMS};
    for (int i = 0; i < count; ++i) {
        if (apps[i] == FEED_AVAILABLE) {
            out.clock_target = i;
            break;
        }
        if (apps[i] == FEED_BLOCKED) out.clock_target = FEED_SEARCH;
    }
    return out;
}
