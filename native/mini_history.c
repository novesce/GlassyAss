// SPDX-License-Identifier: GPL-3.0-only
#include "mini_history.h"
#include "gnu23.h"
#include "ported.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

int mini_clear_key(const struct calculator *state, int key) {
    if (key=='!') return CALC_CLEAR; // Long press always clears the entire entry.
    return key==CALC_CLEAR && state->entering ? CALC_ENTRY_CLEAR : key;
}

static bool valid_text(const struct calculator *s) {
    return memchr(s->display,0,sizeof s->display) && memchr(s->expression,0,sizeof s->expression) &&
           (!strcmp(s->display,"Error") || !s->display[strspn(s->display,"0123456789E+-.")]) &&
           !s->expression[strspn(s->expression,"0123456789E+-.* /=")];
}

bool mini_frame(const struct calculator *s, char out[HISTORY_FRAME]) {
    if (!valid_text(s)) return false;
    int n=snprintf(out,HISTORY_FRAME,"%c%s\n%s",s->entering?'c':'C',s->expression,s->display);
    return n>0 && n<HISTORY_FRAME;
}

// A key can change only the accumulator or pending operation. Bind just the
// changed display fields and leave the full frame for save/copy and legacy IO.
int mini_changes(const struct calculator *before, const struct calculator *after) {
    if (!valid_text(after)) return -1;
    int changes=after->entering ? 0 : MINI_ALL_CLEAR;
    if (!before || strncmp(before->expression,after->expression,sizeof after->expression))
        changes|=MINI_EXPRESSION;
    if (!before || strncmp(before->display,after->display,sizeof after->display))
        changes|=MINI_VALUE;
    if (!before || before->entering!=after->entering) changes|=MINI_CLEAR;
    return changes;
}

bool mini_bind(int changes, uint8_t flags[BIND_FIELDS]) {
    if (port_calculator_invalid_changes(changes)) return false;
    flags[BIND_EXPRESSION]=port_calculator_bind_expression(changes);
    flags[BIND_VALUE]=port_calculator_bind_value(changes);
    flags[BIND_CLEAR]=port_calculator_bind_clear(changes);
    flags[BIND_ALL_CLEAR]=port_calculator_bind_all_clear(changes);
    return true;
}

static uint16_t glyph(char ch) {
    switch (ch) {
    case '*': return u'×';
    case '/': return u'÷';
    case '-': return u'−';
    default: return ch;
    }
}

int mini_display(const struct calculator *s, uint16_t out[HISTORY_FRAME]) {
    if (!s || !out || !valid_text(s)) return -1;
    int n=0;
    for (const char *p=s->expression; *p; ++p) out[n++]=glyph(*p);
    int split=n;
    out[n++]='\n';
    for (const char *p=s->display; *p; ++p) out[n++]=glyph(*p);
    out[n]=0;
    return split;
}

// Snapshots, not rendered strings, preserve the unrounded accumulator across
// recall and configuration changes. Only completed equations enter the ring.
bool mini_record(struct mini_history *h, const struct calculator *s) {
    if (h->count>HISTORY_LIMIT || h->first>=HISTORY_LIMIT || !valid_text(s) ||
        s->entering || s->operation || !isfinite(s->total) || !strchr(s->expression,'=') ||
        !s->display[0] || !strcmp(s->display,"Error")) return false;
    unsigned slot = (h->first+h->count)%HISTORY_LIMIT;
    h->entries[slot] = *s;
    if (h->count==HISTORY_LIMIT) h->first = (slot+1)%HISTORY_LIMIT;
    else ++h->count;
    return true;
}

const struct calculator *mini_entry(const struct mini_history *h, unsigned index) {
    if (h->count>HISTORY_LIMIT || h->first>=HISTORY_LIMIT || index>=h->count) return nullptr;
    return &h->entries[(h->first+index)%HISTORY_LIMIT];
}
