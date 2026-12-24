// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <stdbool.h>

// Other keys use ASCII digits or one of . % + - * / =
enum { CALC_CLEAR = 'C', CALC_SIGN = '~', CALC_DOUBLE_ZERO = 'Z', CALC_DELETE = '<', CALC_ENTRY_CLEAR = 'c' };

struct calculator {
    double total; // Retain full precision across chained operations.
    char operation;
    unsigned char entering;
    char display[24]; // Includes room for sign, fractional padding and terminator.
    char expression[56];
};

void calculator_reset(struct calculator *state);
// Returns false without changing state for an invalid key or malformed input.
bool calculator_press(struct calculator *state, int key);
