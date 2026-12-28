// SPDX-License-Identifier: GPL-3.0-only
#include "calculator.h"
#include "gnu23.h"
#include "home.h" // calculate()
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void calculator_controls(const int keys[MINI_KEYS][KEY_FIELDS], int out[MINI_KEYS][CALC_FIELDS]) {
    static constexpr char operators[]="/*-+";
    for (int i=0;i<MINI_KEYS;++i) {
        memcpy(out[i],keys[i],sizeof keys[i]);
        int action=keys[i][KEY_ACTION];
        const char *op=action ? strchr(operators,action) : nullptr;
        out[i][CALC_ROLE]=op ? (int)(op-operators)+1 :
            action==CALC_DELETE ? CALC_DELETE_BUTTON :
            action==CALC_CLEAR ? CALC_CLEAR_BUTTON : CALC_PLAIN;
        out[i][CALC_TINT]=op ? (int)0xffc86400 : 0;
    }
}

void calculator_style(float density,int out[CALC_STYLE]) {
    out[CALC_KEY_RADIUS]=(int)roundf(200*density);
    out[CALC_KEY_STROKE]=1;
    out[CALC_KEY_RIPPLE]=0x66ffffff;
    out[CALC_KEY_INK]=0xffffffff;
    out[CALC_KEY_SELECTED]=0xffffffff;
    out[CALC_KEY_SP]=36;
    out[CALC_READOUT_PAD]=(int)roundf(9*density);
    static constexpr int rows[][5]={{35,(int)0xffc7c7cc,8,38,1},{80,-1,8,86,2}};
    memcpy(out+CALC_EXPRESSION_ROW,rows,sizeof rows);
    out[CALC_HISTORY_PAD]=(int)roundf(18*density);
    out[CALC_EMPTY_PAD]=4*out[CALC_HISTORY_PAD];
    out[CALC_HISTORY_BG]=0xff101010;
    out[CALC_HISTORY_INK]=0xffffffff;
    out[CALC_HISTORY_MIN]=12;
    out[CALC_HISTORY_MAX]=32;
    out[CALC_HISTORY_SP]=24;
    out[CALC_EMPTY_SP]=18;
    out[CALC_EMPTY_INK]=0xffadadaf;
}

void calculator_reset(struct calculator *state) {
    memset(state, 0, sizeof *state);
    state->display[0] = '0';
}

// Read enough significant digits to round the decimal representation of a
// double. Using printf with the final precision would round binary ties to even.
struct decimal {
    char digits[17];
    int exponent;
};

static bool decimal_parts(double value, struct decimal *out) {
    char text[40];
    // Subnormals may have fewer than 12 meaningful digits. Stop at the
    // shortest round-trip representation, with at least two digits like Java.
    int first = value > 0 && value < DBL_MIN ? 2 : 12;
    for (int n = first; n <= 17; ++n) {
        int size = snprintf(text, sizeof text, "%.*e", n - 1, value);
        if (size <= n || size >= (int)sizeof text)
            return false;
        if (n < 17 && strtod(text, nullptr) != value)
            continue;
        char *e = strchr(text, 'e');
        if (!e || e - text != n + 1 || text[1] != '.')
            return false;
        memset(out->digits, '0', sizeof out->digits);
        out->digits[0] = text[0];
        memcpy(out->digits + 1, text + 2, n - 1);
        out->exponent = (int)strtol(e + 1, nullptr, 10);
        return true;
    }
    return false;
}

// Match the sheet's BigDecimal HALF_UP display. Stripping integer zeros can
// make the scale negative (e.g. 120 -> 1.2E+2). The compact pass retains zeros.
static int render_decimal(char *out, struct decimal d, bool negative, bool compact) {
    int n = compact ? 7 : 12;
    if (d.digits[n] >= '5') {
        int i = n;
        while (i && d.digits[i - 1] == '9')
            d.digits[--i] = '0';
        if (i)
            ++d.digits[i - 1];
        else {
            d.digits[0] = '1';
            ++d.exponent;
        }
    }
    while (!compact && n > 1 && d.digits[n - 1] == '0')
        --n;

    char *p = out;
    if (negative)
        *p++ = '-';
    // Ordinary results such as 10 or 120 must retain their trailing zeros.
    if (!compact && d.exponent >= n && d.exponent < 12)
        n = d.exponent + 1;
    bool scientific = d.exponent < -6 || d.exponent >= n;
    int point = scientific ? 1 : d.exponent + 1;
    // At most 1 sign + "0.00000" + 12 digits, or 12 digits + sign, dot and E±ddd.
    if (point <= 0) {
        *p++ = '0';
        *p++ = '.';
        while (point++ < 0)
            *p++ = '0';
        memcpy(p, d.digits, n);
        p += n;
    } else {
        memcpy(p, d.digits, point);
        p += point;
        if (point < n) {
            *p++ = '.';
            memcpy(p, d.digits + point, n - point);
            p += n - point;
        }
    }
    if (scientific)
        return (int)(p - out) + snprintf(p, 6, "E%+d", d.exponent);
    *p = '\0';
    return (int)(p - out);
}

static void result(struct calculator *state, double value) {
    struct decimal d;
    if (!isfinite(value) || !decimal_parts(fabs(value), &d)) {
        calculator_reset(state);
        memcpy(state->display, "Error", sizeof "Error");
        return;
    }
    if (render_decimal(state->display, d, value < 0, false) > 14)
        render_decimal(state->display, d, value < 0, true);
}

static void enter(struct calculator *state, int key) {
    char *s = state->display;
    if (!state->entering)
        memcpy(s, "0", 2);
    state->entering = 1;
    if (strchr(s, 'E'))
        return;
    size_t n = strlen(s);
    if (key == '.') {
        if (!strchr(s, '.') && n + 1 < sizeof state->display)
            memcpy(s + n, ".", 2);
    } else if (n < 12) {
        // The original limit is checked before the entire 00 key is appended.
        if (n == 1 && s[0] == '0') {
            if (key == CALC_DOUBLE_ZERO)
                return;
            n = 0;
        }
        if (key == CALC_DOUBLE_ZERO)
            memcpy(s + n, "00", 3);
        else {
            s[n] = (char)key;
            s[n + 1] = '\0';
        }
    }
}

bool calculator_press(struct calculator *state, int key) {
    if (!state)
        return false;
    if (key == CALC_CLEAR) {
        calculator_reset(state);
        return true;
    }
    bool entry = false, binary = false;
    switch (key) {
    case '0' ... '9':
    case '.':
    case CALC_DOUBLE_ZERO:
        entry = true;
        break;
    case '+': case '-': case '*': case '/':
        binary = true;
        break;
    case '=': case CALC_SIGN: case '%': case CALC_DELETE: case CALC_ENTRY_CLEAR:
        break;
    default:
        return false;
    }

    char *s = state->display;
    if (!memchr(s, '\0', sizeof state->display) || !memchr(state->expression, '\0', sizeof state->expression) ||
        state->entering > 1 || !isfinite(state->total) ||
        (state->operation && !strchr("+-*/", state->operation)))
        return false;
    if (strcmp(s, "Error") == 0)
        calculator_reset(state);
    char *end;
    double x = strtod(s, &end);
    if (end == s || *end || !isfinite(x) || strspn(s, "0123456789E+-.") != strlen(s))
        return false;

    if (!state->operation) state->expression[0] = 0;
    if (key == CALC_ENTRY_CLEAR || key == CALC_DELETE) {
        if (key == CALC_DELETE && state->entering && !strchr(s, 'E') &&
            strlen(s) > (size_t)(1 + (s[0] == '-')))
            s[strlen(s) - 1] = 0;
        else if (key == CALC_DELETE && state->operation && !state->entering) {
            state->operation = 0;
            state->expression[0] = 0;
        } else {
            memcpy(s, "0", 2);
            state->entering = 0;
        }
    } else if (entry) {
        enter(state, key);
    } else if (key == CALC_SIGN) {
        result(state, -x);
    } else if (key == '%') {
        bool relative = state->operation == '+' || state->operation == '-';
        result(state, (relative ? state->total : 1) * x / 100);
    } else {
        // A second operator replaces the pending one without applying it.
        char equation[56] = {};
        if (key == '=' && state->operation && state->entering) {
            struct calculator lhs = {};
            result(&lhs, state->total);
            snprintf(equation, sizeof equation, "%s %c %s =", lhs.display, state->operation, s);
        }
        if (state->entering || !state->operation)
            state->total = calculate(state->total, x, state->operation);
        state->operation = binary ? (char)key : 0;
        state->entering = 0;
        result(state, state->total);
        if (state->operation)
            snprintf(state->expression, sizeof state->expression, "%s %c", s, key);
        else
            memcpy(state->expression, equation, sizeof equation);
    }
    return true;
}
