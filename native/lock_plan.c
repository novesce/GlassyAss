// SPDX-License-Identifier: GPL-3.0-only
#include "lock_plan.h"
#include "ported.h"

void lock_layout(int32_t out[LOCK_LAYOUT_WORDS], float density, bool dark,
                 int32_t card, int32_t ink, int32_t line) {
    for (int dp = 0; port_lock_cached_dp(dp); ++dp)
        out[dp] = port_dp(dp, density);
    out[LOCK_SEGMENTS] = port_dp(204, density);
    out[LOCK_PILL] = port_dp(290, density);
    out[LOCK_STROKE] = gp_max(1, port_dp(.5f, density));
    out[LOCK_GLASS] = port_lock_glass(dark);
    out[LOCK_EDGE] = port_lock_stroke(dark);
    out[LOCK_CONFIRM_FILL] = port_lock_fill(dark);
    out[LOCK_CONFIRM_EDGE] = port_lock_outline(dark);
    out[LOCK_PILL_TINT] = port_lock_nav_fill(dark);
    for (int state = 0; state < 2; ++state) {
        out[LOCK_BUTTON + state] = port_lock_button(state, dark);
        out[LOCK_LABEL_END + state] = out[port_lock_select_offset(state)];
        out[LOCK_ROW_FILL + state] = port_lock_indication(state, dark, card);
        out[LOCK_DIM + state] = port_lock_scrim(state);
        out[LOCK_PROMPT_GAP + state] = port_lock_inset(state);
        out[LOCK_PROMPT_RADIUS + state] = port_lock_radius(state);
        out[LOCK_TAB_INK + state] = port_lock_nav_ink(state, ink);
        out[LOCK_TAB_FILL + state] = port_lock_nav_line(state, line);
    }

    // Each profile supplies the top and bottom radii for GradientDrawable.
    int radius = out[24];
    for (int i = 0; i < 4; ++i) {
        out[LOCK_CORNERS + 2*i] = port_lock_first(i) ? radius : 0;
        out[LOCK_CORNERS + 2*i + 1] = port_lock_last(i) ? radius : 0;
    }
    for (int flags = 0; flags < LOCK_ROW_STYLES; ++flags) {
        int32_t *row = out + LOCK_ROWS + flags * LOCK_ROW_WORDS;
        row[0] = port_lock_header(flags); // Header visibility, title index, top padding.
        row[1] = port_lock_recommended(flags);
        row[2] = port_lock_header_gap(flags, radius);
        row[3] = port_lock_corners(flags); // Corner profile and divider visibility.
        row[4] = port_lock_divider(flags);
    }
}

// Resolve the paint transitions once, preserving successive rotations and
// inherited paint (the second and third dots in More use the first's fill).
int lock_draw_plan(float out[LOCK_DRAW_WORDS]) {
    enum { LINE, CIRCLE, RECT, ARC, DOT, FILL, WHITE_RECT, WHITE_FILL, ROTATE };
    float art[LOCK_MARK_WORDS];
    lock_marks(art);
    int n = LOCK_MARKS + 1;
    for (int id = 0; id < LOCK_MARKS; ++id) {
        int start = (int)art[id], end = (int)art[port_lock_mark_end(id)];
        bool enlarge = id == 7; // Lock
        out[id] = n;
        for (int i = start; port_lock_mark_valid(i, end); i += LOCK_COMMAND) {
            int op = (int)art[i];
            float x = art[port_lock_mark_arg1(i)], y = art[port_lock_mark_arg2(i)];
            float a = art[port_lock_mark_arg3(i)], b = art[port_lock_mark_arg4(i)], r = art[port_lock_mark_arg5(i)];
            switch (op) {
            case LINE:
                out[n++] = LOCK_LINE;
                out[n++] = x; out[n++] = y; out[n++] = a; out[n++] = b;
                break;
            case CIRCLE: case DOT:
                if (port_lock_dot(op, i, start, enlarge)) out[n++] = LOCK_TINT_FILL;
                out[n++] = LOCK_CIRCLE;
                out[n++] = x; out[n++] = y; out[n++] = a;
                break;
            case ARC: case RECT: case FILL: case WHITE_RECT: case WHITE_FILL:
                if (op != ARC && port_lock_nonrect(op))
                    out[n++] = port_lock_white_rect(op) ? LOCK_WHITE_STROKE :
                               port_lock_filled(op) ? LOCK_TINT_FILL : LOCK_WHITE_FILL;
                out[n++] = op == ARC ? LOCK_ARC : LOCK_RECT;
                out[n++] = x; out[n++] = y; out[n++] = a; out[n++] = b; out[n++] = r;
                break;
            case ROTATE:
                out[n++] = LOCK_ROTATE;
                out[n++] = x;
                break;
            }
        }
    }
    out[LOCK_MARKS] = n;
    return n;
}

void lock_rest(double frames[2][LOCK_FRAME], int32_t style[LOCK_REST_WORDS]) {
    for (int on = 0; on < 2; ++on) {
        int target = port_lock_indicator_value(on);
        frames[on][0] = target;
        frames[on][1] = 0;
        lock_thumb(target, frames[on] + 2);
        style[3*on] = port_lock_indicator_alpha(on);
        style[3*on + 1] = port_lock_indicator_ink(on);
        style[3*on + 2] = port_lock_indicator_radius(on);
    }
}

void lock_bindings(const int32_t *layout, int8_t *columns, float corners[4][8]) {
    for (int i = 0; i < 4; ++i) {
        float top = layout[port_lock_corner_top(i)], bottom = layout[port_lock_corner_bottom(i)];
        for (int j = 0; j < 8; ++j) corners[i][j] = j < 4 ? top : bottom;
    }
    for (int key = 0; key < LOCK_ROW_STYLES; ++key) {
        int at = LOCK_ROWS + key * LOCK_ROW_WORDS;
        columns[key] = layout[at];
        columns[LOCK_ROW_STYLES + key] = layout[port_offset_1(at)];
        columns[2*LOCK_ROW_STYLES + key] = layout[port_offset_2(at)] ? 24 : 0;
        columns[3*LOCK_ROW_STYLES + key] = layout[port_offset_3(at)];
        columns[4*LOCK_ROW_STYLES + key] = layout[port_offset_4(at)];
    }
}

// Intern exact float operands once. Each view starts at its byte offset
// and replays until END, including both copies of a radius or arc angle.
int lock_glyphs(int8_t *code, float palette[LOCK_PALETTE]) {
    float draw[LOCK_DRAW_WORDS];
    lock_draw_plan(draw);
    int n = LOCK_MARKS, used = 0;
    for (int id = 0; id < LOCK_MARKS; ++id) {
        if (n > UINT8_MAX) return 0;
        code[id] = (int8_t)n;
        int end = draw[port_offset_1(id)];
        for (int i = draw[id]; port_lock_glyph_more(i, end);) {
            int op = draw[i++], count;
            if (n >= LOCK_DRAW_WORDS) return 0;
            code[n++] = op;
            switch (op) {
            case LOCK_LINE: count = 4; break;
            case LOCK_CIRCLE: count = 3; break;
            case LOCK_RECT: case LOCK_ARC: count = 5; break;
            case LOCK_ROTATE: count = 1; break;
            default: continue;
            }
            if (count > end - i || n + count + (count == 5) >= LOCK_DRAW_WORDS) return 0;
            for (int j = 0; j < count; ++j) {
                float value = draw[i++];
                int k = 0;
                while (k < used && palette[k] != value) ++k;
                if (k == LOCK_PALETTE) return 0;
                if (k == used) palette[used++] = value;
                code[n++] = k;
            }
            if (count == 5) {
                code[n] = code[n - 1];
                ++n;
            }
        }
        if (n >= LOCK_DRAW_WORDS) return 0;
        code[n++] = LOCK_END;
    }
    return n;
}

void lock_switches(double out[2][LOCK_FRAME + 3]) {
    double frames[2][LOCK_FRAME];
    int32_t style[LOCK_REST_WORDS];
    lock_rest(frames, style);
    for (int on = 0; on < 2; ++on) {
        memcpy(out[on], frames[on], sizeof frames[on]);
        int at = port_lock_rest_selection(on);
        out[on][LOCK_FRAME] = style[port_lock_rest_track(on)];
        out[on][LOCK_FRAME+1] = style[port_offset_1(at)];
        out[on][LOCK_FRAME+2] = style[port_offset_2(at)];
    }
}

void lock_summary(int32_t *layout, int n, bool locked, int32_t line) {
    layout[LOCK_SUMMARY] = port_lock_summary_empty(n);
    layout[LOCK_STATUS] = port_lock_status_empty(n) ? 0 : port_lock_status_single(n) ? 1 : 2;
    for (int i = 0; i < 2; ++i) {
        bool on = i == 0;
        layout[LOCK_FILTER_ON + i] = port_lock_filter_selected(locked, on);
        layout[LOCK_FILTER_ON_FILL + i] = port_lock_filter_fill(locked, on, line);
    }
    layout[LOCK_EMPTY] = port_lock_empty_unlocked(locked);
}

// A negative subject denotes a numeric count, otherwise the index of
// the last name to join. Only two or three names need a conjunction.
void lock_selection(int32_t *out, int n, bool locked, bool picker, bool all) {
    out[LOCK_VERB] = picker || port_lock_action_lock(locked);
    out[LOCK_COUNT] = port_lock_action_empty(n) ? 0 : port_lock_action_single(n) ? 1 : 2;
    out[LOCK_ENABLED] = port_lock_action_enabled(n);
    out[LOCK_ALPHA] = gp_bits(port_lock_action_alpha(n));
    out[LOCK_SKIP] = port_lock_confirm_empty(n);
    out[LOCK_QUOTED] = port_lock_confirm_quoted(n);
    out[LOCK_SUBJECT] = port_lock_confirm_number(all, n) ? (port_lock_confirm_singular(n) ? LOCK_COUNT_SINGLE : LOCK_COUNT_PLURAL)
                        : port_lock_confirm_name(n) ? LOCK_SINGLE_NAME : port_lock_confirm_last(n);
    out[LOCK_KEEP] = port_lock_confirm_keep(all);
    out[LOCK_FEEDBACK_ONE] = port_lock_feedback_single(n);
}
