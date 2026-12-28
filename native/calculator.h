// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <stdbool.h>
#include "mini.h"

// Other keys use ASCII digits or one of . % + - * / =
enum { CALC_CLEAR = 'C', CALC_SIGN = '~', CALC_DOUBLE_ZERO = 'Z', CALC_DELETE = '<', CALC_ENTRY_CLEAR = 'c' };

// Extend keypad_keys with the control role and selected operator tint.
// Positive roles are one-based slots in the operator flags from Mini.bindKey.
enum { CALC_DELETE_BUTTON=-2, CALC_CLEAR_BUTTON=-1, CALC_PLAIN=0 };
enum { CALC_ROLE=KEY_FIELDS, CALC_TINT, CALC_FIELDS };
void calculator_controls(const int keys[MINI_KEYS][KEY_FIELDS], int out[MINI_KEYS][CALC_FIELDS]);

// Pixel dimensions, then two readout rows (initial sp, ink, auto-size
// bounds in dp and LinearLayout weight). History auto-sizing stays in sp.
enum { CALC_KEY_RADIUS, CALC_KEY_STROKE, CALC_KEY_RIPPLE, CALC_KEY_INK, CALC_KEY_SELECTED,
       CALC_KEY_SP, CALC_READOUT_PAD, CALC_EXPRESSION_ROW, CALC_VALUE_ROW=CALC_EXPRESSION_ROW+5,
       CALC_HISTORY_PAD=CALC_VALUE_ROW+5, CALC_EMPTY_PAD, CALC_HISTORY_BG, CALC_HISTORY_INK,
       CALC_HISTORY_MIN, CALC_HISTORY_MAX, CALC_HISTORY_SP, CALC_EMPTY_SP, CALC_EMPTY_INK,
       CALC_STYLE };
void calculator_style(float density,int out[CALC_STYLE]);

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
