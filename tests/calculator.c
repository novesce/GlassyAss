// SPDX-License-Identifier: GPL-3.0-only
#include "calculator.h"
#include <assert.h>
#include <float.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static void sequence(struct calculator *c, const char *keys, const char *expected) {
    for (const char *p = keys; *p; ++p)
        assert(calculator_press(c, *p));
    if (strcmp(c->display, expected)) {
        fprintf(stderr, "Keys %s gave %s, expected %s\n", keys, c->display, expected);
        assert(0);
    }
}

static void appearance(void) {
    for (int i=8;i<=80;++i) {
        float d=i/16.f;
        int p[CALC_STYLE];
        calculator_style(d,p);
        assert(p[CALC_KEY_RADIUS]==(int)roundf(200*d) && p[CALC_KEY_STROKE]==1);
        assert(p[CALC_KEY_RIPPLE]==0x66ffffff && p[CALC_KEY_INK]==-1 && p[CALC_KEY_SELECTED]==-1);
        assert(p[CALC_KEY_SP]==36 && p[CALC_READOUT_PAD]==(int)roundf(9*d));
        const int rows[]={35,(int)0xffc7c7cc,8,38,1,80,-1,8,86,2};
        assert(!memcmp(p+CALC_EXPRESSION_ROW,rows,sizeof rows));
        assert(p[CALC_HISTORY_PAD]==(int)roundf(18*d) && p[CALC_EMPTY_PAD]==4*(int)roundf(18*d));
        assert(p[CALC_HISTORY_MIN]==12 && p[CALC_HISTORY_MAX]==32 && p[CALC_HISTORY_SP]==24);
        assert((unsigned)p[CALC_EMPTY_INK]==0xffadadaf && (unsigned)p[CALC_HISTORY_BG]==0xff101010);
    }
}

static void controls(void) {
    const char actions[]="<C%/789*456-123+~0.=";
    const int roles[MINI_KEYS]={[0]=CALC_DELETE_BUTTON,[1]=CALC_CLEAR_BUTTON,
                                [3]=1,[7]=2,[11]=3,[15]=4};
    int keys[MINI_KEYS][KEY_FIELDS], plan[MINI_KEYS][CALC_FIELDS];
    for (int i=0;i<MINI_KEYS;++i) {
        keys[i][KEY_ACTION]=actions[i];
        for (int j=1;j<KEY_FIELDS;++j) keys[i][j]=i*KEY_FIELDS+j;
    }
    calculator_controls(keys,plan);
    for (int i=0;i<MINI_KEYS;++i) {
        assert(!memcmp(keys[i],plan[i],sizeof keys[i]));
        assert(plan[i][CALC_ROLE]==roles[i]);
        assert(plan[i][CALC_TINT]==(roles[i]>0 ? (int)0xffc86400 : 0));
    }
}

static void entry(void) {
    struct calculator c;
    calculator_reset(&c);
    sequence(&c, "", "0");
    sequence(&c, "00ZZ", "0");
    sequence(&c, "..Z7.", "0.007");
    sequence(&c, "=", "0.007");
    sequence(&c, ".6", "0.6");
    sequence(&c, "C~", "0");
    sequence(&c, "12.00~4", "-124");
    sequence(&c, "~", "124");
    sequence(&c, "C123456789012345", "123456789012");
    sequence(&c, ".7", "123456789012.");
    sequence(&c, "C12345678901Z8", "1234567890100");
    sequence(&c, "C100~23.", "-10023.");
    sequence(&c, "C23+93<=", "32");
    assert(!strcmp(c.expression, "23 + 9 ="));
    sequence(&c, "5+8c12=", "17");
    sequence(&c, "C12+<", "12");
    assert(!*c.expression && !c.operation);
    sequence(&c, "C12~<<", "0");
    sequence(&c, "=7", "7");
}

static void arithmetic(void) {
    struct calculator a, b;
    calculator_reset(&a);
    calculator_reset(&b);
    sequence(&a, "9+", "9");
    sequence(&b, "1/3*", "0.333333333333");
    sequence(&a, "-*4==", "36");
    sequence(&b, "3=", "1"); // The chained total was not rounded to the display.
    sequence(&a, "8+2*3=", "30");
    sequence(&a, "7+=", "7");
    sequence(&a, "9+~=", "9");
    sequence(&a, "1-7=", "-6");
    sequence(&a, "C.1+.2=", "0.3");
    sequence(&a, "55+2C=", "0");
    sequence(&a, "25%", "0.25");
    sequence(&a, "C200+10%", "20");
    sequence(&a, "=", "220");
    sequence(&a, "200-10%=", "180");
    sequence(&a, "200*10%=", "20");
    sequence(&a, "200/10%=", "2000");
}

static void formatting(void) {
    struct calculator c;
    calculator_reset(&c);
    sequence(&c, "120=", "120");
    sequence(&c, "1/1000000=", "0.000001");
    sequence(&c, "1/10000000=", "1E-7");
    sequence(&c, "2/3=", "0.666666666667");
    sequence(&c, "1/300=", "0.003333333");
    sequence(&c, "1/3=~", "-0.3333333");
    sequence(&c, "899999999997/2=", "449999999999"); // HALF_UP at an even digit.
    sequence(&c, "999999999999/2=", "500000000000");
    sequence(&c, "999999999999*999999999999=", "1.000000E+24");
    sequence(&c, "246913578025*5=", "1.234568E+12");
    sequence(&c, "1/7=~", "-0.1428571");
}

static void errors(void) {
    struct calculator c;
    calculator_reset(&c);
    sequence(&c, "1/0=", "Error");
    assert(!c.entering && !c.operation && c.total == 0);
    sequence(&c, ".5+2=", "2.5");
    sequence(&c, "0/0+", "Error");
    sequence(&c, "7=", "7");
    sequence(&c, "5/0=C", "0");
    sequence(&c, "1*2", "2");
    c.total = DBL_MAX;
    sequence(&c, "=", "Error");
    sequence(&c, "1*2", "2");
    c.total = DBL_TRUE_MIN;
    sequence(&c, "=", "9.9E-324"); // Smallest subnormal doubled.
    sequence(&c, "/100=", "0");
}

static void malformed(void) {
    struct calculator c;
    calculator_reset(&c);
    sequence(&c, "12+4", "4");
    struct calculator saved;
    memcpy(&saved, &c, sizeof c);
    assert(!calculator_press(nullptr, '0'));
    assert(!calculator_press(&c, 0));
    assert(!calculator_press(&c, INT_MAX));
    assert(!calculator_press(&c, INT_MIN));
    assert(!calculator_press(&c, '1' + 256));
    assert(!calculator_press(&c, ' '));
    assert(!memcmp(&c, &saved, sizeof c));
    memset(c.display, '9', sizeof c.display);
    assert(!calculator_press(&c, '.'));
    memcpy(c.display, "NaN", 4);
    assert(!calculator_press(&c, '+'));
    memcpy(c.display, "1E+999", 7);
    assert(!calculator_press(&c, '='));
    memcpy(c.display, "2e!", 4);
    assert(!calculator_press(&c, '='));
    sequence(&c, "C1", "1");
    c.operation = '!';
    assert(!calculator_press(&c, '='));
    c.operation = '+';
    c.total = NAN;
    assert(!calculator_press(&c, '1'));
    sequence(&c, "C1+", "1");
    memset(c.expression, '9', sizeof c.expression);
    assert(!calculator_press(&c, '2'));
    sequence(&c, "C", "0");
}

int main(void) {
    appearance();
    controls();
    entry();
    arithmetic();
    formatting();
    errors();
    malformed();
    return 0;
}
