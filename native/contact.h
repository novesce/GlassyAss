// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "home.h"

// Android supplies the active pointer and platform velocity. One native
// transaction owns the entire gesture, including the separate edit badge.
enum { DROP_TIMER = -18, REMOVE_BADGE = -19 };

struct contact_result {
    int action;
    int data[2]; // DOWN: hold delay and badge. Other actions: source and destination.
};
struct contact_result contact_event(struct home *s, int type, float x, float y, int64_t ns,
                                    int velocity, const struct command *scene, int count);
