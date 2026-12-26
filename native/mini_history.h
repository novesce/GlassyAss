// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "calculator.h"
#include <stdint.h>

enum { HISTORY_LIMIT = 50, HISTORY_FRAME = 84 };
struct mini_history {
    unsigned count, first;
    struct calculator entries[HISTORY_LIMIT];
};

enum { MINI_EXPRESSION=1, MINI_VALUE=2, MINI_CLEAR=4, MINI_ALL_CLEAR=8 };
enum { BIND_EXPRESSION, BIND_VALUE, BIND_CLEAR, BIND_ALL_CLEAR, BIND_FIELDS };
bool mini_bind(int changes, uint8_t flags[BIND_FIELDS]);
int mini_changes(const struct calculator *before, const struct calculator *after);
int mini_clear_key(const struct calculator *state, int key);
bool mini_frame(const struct calculator *state, char out[HISTORY_FRAME]);
// Visible UTF-16 equation, newline and value. Return the newline offset.
// Saved frames and clipboard values always retain their ASCII operators.
int mini_display(const struct calculator *state, uint16_t out[HISTORY_FRAME]);
bool mini_record(struct mini_history *history, const struct calculator *state);
const struct calculator *mini_entry(const struct mini_history *history, unsigned index);
