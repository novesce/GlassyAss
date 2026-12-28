// SPDX-License-Identifier: GPL-3.0-only
#include "lock_plan.h"
#include "ported.h"

static void row_styles(int32_t *out, int radius) {
    for (int flags = 0; flags < LOCK_ROW_STYLES; ++flags) {
        int32_t *row = out + LOCK_ROWS + flags * LOCK_ROW_WORDS;
        row[0] = port_lock_header(flags); // Header visibility, title index, top padding.
        row[1] = port_lock_recommended(flags);
        row[2] = port_lock_header_gap(flags, radius);
        row[3] = port_lock_corners(flags); // Corner profile and divider visibility.
        row[4] = port_lock_divider(flags);
    }
}

static void theme(int32_t *out, float density, bool dark, int32_t card, int32_t ink, int32_t line) {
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
        out[port_securityui_style_index(LOCK_BUTTON, state)] = port_lock_button(state, dark);
        out[port_securityui_style_index(LOCK_LABEL_END, state)] = out[port_lock_select_offset(state)];
        out[port_securityui_style_index(LOCK_ROW_FILL, state)] = port_lock_indication(state, dark, card);
        out[port_securityui_style_index(LOCK_DIM, state)] = port_lock_scrim(state);
        out[port_securityui_style_index(LOCK_PROMPT_GAP, state)] = port_lock_inset(state);
        out[port_securityui_style_index(LOCK_PROMPT_RADIUS, state)] = port_lock_radius(state);
        out[port_securityui_style_index(LOCK_TAB_INK, state)] = port_lock_nav_ink(state, ink);
        out[port_securityui_style_index(LOCK_TAB_FILL, state)] = port_lock_nav_line(state, line);
    }

    // Each profile supplies the top and bottom radii for GradientDrawable.
    int radius = out[24];
    for (int i = 0; i < 4; ++i) {
        out[LOCK_CORNERS + 2*i] = port_lock_first(i) ? radius : 0;
        out[LOCK_CORNERS + 2*i + 1] = port_lock_last(i) ? radius : 0;
    }
}

void lock_layout(int32_t out[LOCK_LAYOUT_WORDS], float density, bool dark,
                 int32_t card, int32_t ink, int32_t line) {
    theme(out, density, dark, card, ink, line);
    row_styles(out, out[24]);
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

static void row_columns(const int32_t *layout, int8_t *columns) {
    for (int key = 0; key < LOCK_ROW_STYLES; ++key) {
        int at = LOCK_ROWS + key * LOCK_ROW_WORDS;
        columns[port_securityui_row_header_index(key)] = layout[at];
        columns[port_securityui_row_title_index(key)] = layout[port_offset_1(at)];
        columns[port_securityui_row_gap_index(key)] = layout[port_offset_2(at)] ? 24 : 0;
        columns[port_securityui_row_profile_index(key)] = layout[port_offset_3(at)];
        columns[port_securityui_row_divider_index(key)] = layout[port_offset_4(at)];
    }
}

void lock_bindings(const int32_t *layout, int8_t *columns, float corners[4][8]) {
    for (int i = 0; i < 4; ++i) {
        float top = layout[port_lock_corner_top(i)], bottom = layout[port_lock_corner_bottom(i)];
        for (int j = 0; j < 8; ++j) corners[i][j] = j < 4 ? top : bottom;
    }
    if (columns) row_columns(layout, columns);
}

// All dialogs share the same row columns. A gap is a dp index, so the
// column table can be built at unit density alongside the glyph palette.
void lock_shared(int8_t *columns) {
    int32_t layout[LOCK_LAYOUT_WORDS];
    row_styles(layout, 24);
    row_columns(layout, columns);
    for (int size = 0; size < LOCK_ROW_STYLES; ++size)
        columns[LOCK_BIND_BYTES + size] = port_securityui_center_bold(size);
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

// Fixed-size marks are measured at the rounded px size. Preserve both
// divisions before multiplying by density, including for the two Lock sizes.
void lock_panel(int32_t layout[LOCK_LAYOUT_SIZE], float corners[4][8], float density,
                bool dark, int32_t card, int32_t ink, int32_t line) {
    theme(layout, density, dark, card, ink, line);
    layout[LOCK_TOTAL] = layout[LOCK_PRESELECTED] = 0;
    lock_bindings(layout, nullptr, corners);
    // The summary reuses the corner slots once the profiles are ready.
    memset(layout + LOCK_SUMMARY, 0, (LOCK_SCALE - LOCK_SUMMARY) * sizeof *layout);
    // Menu, tab, search, clear, summary and picker. The clear button has
    // a taller touch target but its glyph still fits the shorter axis.
    static const struct { int width, height; bool enlarge; } marks[LOCK_SCALE_COUNT] = {
        {20, 20, false}, {22, 22, false}, {24, 24, false},
        {32, 40, false}, {52, 52, true}, {72, 72, true}
    };
    for (int i = 0; i < LOCK_SCALE_COUNT; ++i) {
        int32_t *box = layout + LOCK_MARK_BOX + i * LOCK_BOX_WORDS;
        int w = layout[marks[i].width], h = layout[marks[i].height];
        box[LOCK_BOX_WIDTH] = w;
        box[LOCK_BOX_HEIGHT] = h;
        box[LOCK_BOX_CX] = gp_bits(w * .5f);
        box[LOCK_BOX_CY] = gp_bits(h * .5f);
        float size = gp_min(w, h) / density;
        layout[LOCK_SCALE + i] = gp_bits(density * port_securityui_mark_scale(marks[i].enlarge, size));
    }
    // Glass follows half the rounded height. The solid fallback uses rounded 27dp.
    layout[LOCK_PILL_RADIUS] = gp_bits(layout[54] * .5f);
}

void lock_summary(int32_t *layout, int n, bool locked, int32_t line) {
    layout[LOCK_SUMMARY] = port_lock_summary_empty(n);
    layout[LOCK_STATUS] = port_lock_status_empty(n) ? 0 : port_lock_status_single(n) ? 1 : 2;
    for (int i = 0; port_securityui_filter_more(i); ++i) {
        bool on = port_securityui_filter_locked(i);
        layout[port_securityui_filter_state_index(i)] = port_lock_filter_selected(locked, on);
        layout[port_securityui_filter_fill_index(i)] = port_lock_filter_fill(locked, on, line);
        layout[LOCK_CHANGE + i] = port_securityui_filter_change(locked, on);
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
    int last = port_lock_confirm_number(all, n) ? (port_lock_confirm_singular(n) ? LOCK_COUNT_SINGLE : LOCK_COUNT_PLURAL)
                        : port_lock_confirm_name(n) ? LOCK_SINGLE_NAME : port_lock_confirm_last(n);
    out[LOCK_SUBJECT] = last;
    out[LOCK_FORMAT] = port_securityui_subject_numeric(last) ? (port_securityui_subject_singular(last) ? LOCK_APP : LOCK_APPS)
                       : port_securityui_subject_name(last) ? LOCK_ONE : port_securityui_subject_three(last) ? LOCK_THREE : LOCK_TWO;
    out[LOCK_KEEP] = port_lock_confirm_keep(all);
    out[LOCK_FEEDBACK_ONE] = port_lock_feedback_single(n);
}

// The launcher has already kept only the first visible activity per package.
static const char *const priorities[] = {
    "com.facebook.katana", "com.facebook.orca", "com.instagram.android", "org.telegram.messenger",
    "com.whatsapp", "com.zing.zalo", "com.zhiliaoapp.musically", "com.ss.android.ugc.trill",
    "com.google.android.apps.photos", "com.google.android.apps.messaging", "com.snapchat.android",
    "com.viber.voip", "jp.naver.line.android", "com.twitter.android", "com.discord", "com.google.android.gm"
};
enum { PRIORITIES = sizeof priorities / sizeof *priorities };
static_assert(PRIORITIES * LOCK_PRIORITY_STEP + 3 <= INT8_MAX);

int8_t lock_priority(const char *package) {
    for (int i = 0; i < PRIORITIES; ++i)
        if (!strcmp(package, priorities[i])) return (i + 1) * LOCK_PRIORITY_STEP;
    return 0;
}

struct lock_group lock_group_rows(int8_t *state, int32_t *order, int count, bool picker, bool locked) {
    struct lock_group result = {};
    int split = 0;
    if (picker) {
        // Move at most four recommendations to the front. Lower priorities
        // stay interleaved with other apps in their original launcher order.
        int ranked[PRIORITIES + 1] = {};
        for (int i = 0; i < count; ++i) {
            int rank = state[i] / LOCK_PRIORITY_STEP;
            if (!(state[i] & LOCK_REQUIRED) && rank > 0 && rank <= PRIORITIES)
                ranked[rank] = i + 1;
        }
        for (int r = 1; r <= PRIORITIES && split < 4; ++r) {
            if (!ranked[r]) continue;
            int i = ranked[r] - 1;
            order[split++] = i;
            state[i] |= LOCK_EXCLUDED;
        }
        result.selected = gp_min(split, 3);
    }
    result.shown = split;
    for (int i = 0; i < count; ++i) {
        bool required = state[i] & LOCK_REQUIRED;
        result.protected_count += required;
        if (!(state[i] & LOCK_EXCLUDED) && (picker ? !required : port_lockscreen_filter_matches(required, locked)))
            order[result.shown++] = i;
    }
    lock_rows(state, result.shown, split, picker);
    for (int i = 0; i < result.selected; ++i) state[i] |= LOCK_CHECKED;
    return result;
}

bool lock_targets(int32_t *out, int n, const int32_t *order, const int8_t *state, int shown, bool all) {
    if (n <= 0 || n > shown) return false;
    int used = 0;
    for (int i = 0; i < shown; ++i) {
        if (!all && !(state[i] & LOCK_CHECKED)) continue;
        if (used == n) return false;
        out[used++] = order[i];
    }
    return used == n;
}

// Match the view insertion order, including the weighted list and the
// separately scrolling settings card. A positive scroll index includes
// ListView's nonselectable header. Search has no header.
int lock_screen_plan(int32_t out[LS_WORDS], struct lock_screen s) {
    const bool home = s.page == LP_HOME, select = s.page == LP_SELECT;
    const bool pick = s.page == LP_PICK, setup = s.page == LP_SETUP;
    out[LS_DISMISS_BACK] = home || setup;
    out[LS_DRAFT] = select || pick;
    out[LS_SELECT] = select;
    out[LS_NAV] = home || s.page == LP_SETTINGS;
    out[LS_SCROLL] = s.preserve && s.shown ? gp_min(s.first, s.shown - (s.page == LP_SEARCH)) : -1;
    out[LS_SHIFT] = s.rtl ? -1 : 1;
    out[LS_DURATION] = s.preserve ? -1 : s.reduced ? 0 : 300;
    out[LS_MORE] = s.shown != 0;
    out[LS_MORE_ALPHA] = gp_bits(s.shown ? 1.f : .4f);

    int n = LS_BLOCKS;
    // Each block has fixed arity. The longest variant is the settings card.
    #define BLOCK(...) do { \
        const int32_t block[] = {__VA_ARGS__}; \
        if (sizeof block > (LS_WORDS - n) * sizeof *out) return 0; \
        memcpy(out + n, block, sizeof block); \
        n += sizeof block / sizeof *out; \
    } while (0)
    if (setup || s.page == LP_SETTINGS) {
        BLOCK(LB_TITLE, setup ? LT_APP_LOCK : LT_SETTINGS);
        BLOCK(LB_CARD, 16);
        BLOCK(LB_CENTER, setup ? LT_SETUP : LT_METHOD, 16, LC_INK, 16);
        BLOCK(LB_CENTER, setup ? LT_SETUP_HELP : LT_METHOD_HELP, 14, LC_SECONDARY, 8);
        BLOCK(LB_CENTER, LT_SCOPE, 12, LC_MUTED, 12);
        BLOCK(LB_GAP, 16);
        BLOCK(LB_BUTTON, LT_SECURITY, 1);
        BLOCK(LB_GAP, 8);
        BLOCK(LB_BUTTON, LT_DONE, 0);
    } else {
        if (pick) {
            BLOCK(LB_PICKER);
            BLOCK(LB_CENTER, LT_PICK, 20, LC_INK, 32);
            BLOCK(LB_CENTER, LT_SCOPE, 14, LC_MUTED, 8);
            BLOCK(LB_GAP, 32);
        } else if (s.page == LP_SEARCH) {
            BLOCK(LB_SEARCH);
            BLOCK(LB_CENTER, LT_NO_MATCH, 16, LC_INK, 92);
            BLOCK(LB_CENTER, LT_SPELLING, 12, LC_MUTED, 4);
        } else {
            BLOCK(LB_TITLE, LT_APP_LOCK);
            BLOCK(LB_SUMMARY);
            BLOCK(LB_GAP, 24);
            if (select) {
                BLOCK(LB_COUNT);
            } else {
                BLOCK(LB_FILTERS);
                BLOCK(LB_GAP, 16);
                if (s.category) {
                    BLOCK(LB_CATEGORY);
                    BLOCK(LB_GAP, 12);
                }
                if (!s.shown) {
                    if (!s.locked || s.category) {
                        BLOCK(LB_CENTER, LT_EMPTY, 16, LC_INK, 32);
                    } else {
                        BLOCK(LB_CARD, 24);
                        BLOCK(LB_CENTER, LT_FIRST, 16, LC_INK, 16);
                        BLOCK(LB_CENTER, LT_SCOPE, 12, LC_MUTED, 4);
                        BLOCK(LB_GAP, 16);
                        BLOCK(LB_BUTTON, LT_CHOOSE, 1);
                    }
                }
            }
        }
        BLOCK(LB_LIST, pick ? 32 : 24);
        if (select || pick) {
            BLOCK(LB_FOOTER, select ? 24 : 16);
            BLOCK(LB_GAP, 8);
            BLOCK(LB_BUTTON, pick ? LT_NOT_NOW : LT_CANCEL, 0);
        }
    }
    BLOCK(LB_END);
    #undef BLOCK
    return n;
}

// A draft tap updates one checked bit and the entire footer together.
// A negative row means presentation only, including frozen bulk targets.
void lock_decision(int32_t out[LD_WORDS], enum lock_page page, int n, int row,
                   bool locked, bool all, bool category) {
    if (row >= 0 && (page == LP_SELECT || page == LP_PICK)) {
        row ^= LOCK_CHECKED;
        if (row & LOCK_CHECKED) {
            if (n < INT32_MAX) ++n;
        } else if (n > 0) --n;
    }
    lock_selection(out, n, locked, page == LP_PICK, all);
    out[LD_ROW] = row;
    out[LD_COUNT] = n;
    out[LD_COMMIT] = page == LP_SEARCH ? LD_REFRESH : page == LP_PICK ? LD_PICKED :
                     all || page == LP_SELECT ? LD_FEEDBACK : out[LOCK_KEEP] ? LD_KEEP : LD_HOME;
    out[LD_ALL_TITLE] = all && !category;
}

// Search never has a split or draft. Shrinking only changes the last
// visible row. When growing, initialize the newly exposed suffix.
void lock_search_rows(int8_t *state, int previous, int count) {
    if (!count || previous == count) return;
    if (previous < count) {
        if (previous) state[previous - 1] &= ~LOCK_LAST;
        memset(state + previous, LOCK_HEADER_GAP, count - previous);
        if (!previous) state[0] = LOCK_FIRST;
    }
    state[count - 1] |= LOCK_LAST;
}

// Select already contains the unchecked ring and both separate, round-cap
// strokes. Preserve the joint's overdraw and draw the white tick last.
int lock_indicator_art(const int8_t *marks, int words, float values[LI_VALUES],
                       int8_t out[LI_BYTES]) {
    enum { SELECT = 3, RING = 4, TICK = 2 * 5 };
    if (words < LOCK_MARKS) return 0;
    int start = (uint8_t)marks[SELECT];
    if (start + RING + TICK >= words) return 0;
    const int8_t *select = marks + start;
    if (select[0] != LOCK_CIRCLE || select[RING] != LOCK_LINE ||
        select[RING + 5] != LOCK_LINE || select[RING + TICK] != LOCK_END) return 0;

    enum { LEFT = LOCK_PALETTE, TOP, RIGHT, BOTTOM, SHADOW_TOP, SHADOW_BOTTOM, KNOB_TOP, RADIUS };
    static constexpr float dimensions[] = {-30, -13, 30, 13, -10, 12, -11, 11};
    static_assert(LOCK_PALETTE + gnu_countof(dimensions) == LI_VALUES);
    memcpy(values + LOCK_PALETTE, dimensions, sizeof dimensions);
    static constexpr int8_t slider[] = {
        LOCK_RECT, LEFT, TOP, RIGHT, BOTTOM, BOTTOM, BOTTOM,
        LI_SHADOW, SHADOW_TOP, SHADOW_BOTTOM, RADIUS,
        LI_KNOB, KNOB_TOP, RADIUS, RADIUS,
        LOCK_END
    };
    static_assert(LI_PROGRAMS + 2 * (RING + 1) + 1 + TICK + sizeof slider <= LI_BYTES);
    int n = LI_PROGRAMS;
    for (int on = 0; on <= 1; ++on) {
        out[on] = n;
        memcpy(out + n, select, RING);
        n += RING;
        int radius = port_lock_indicator_radius(on);
        int i = 0;
        while (i < LOCK_PALETTE && values[i] != radius) ++i;
        if (i == LOCK_PALETTE) return 0;
        out[n - 1] = i;
        if (on) {
            out[n++] = LOCK_WHITE_FILL;
            memcpy(out + n, select + RING, TICK);
            n += TICK;
        }
        out[n++] = LOCK_END;
    }
    out[LI_SWITCH] = n;
    memcpy(out + n, slider, sizeof slider);
    return n + sizeof slider;
}
