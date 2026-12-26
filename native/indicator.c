// SPDX-License-Identifier: GPL-3.0-only
#include "indicator.h"
#include <math.h>

#define MS INT64_C(1000000)

enum { IDLE, LABEL, STRIP, CANCELLED };

static float opacity(const struct indicator *s, int64_t now) {
    float end = s->toward_dots;
    int64_t elapsed = now - s->fade_ns;
    if (elapsed >= 200 * MS || s->from == end)
        return end;
    if (elapsed <= 0)
        return s->from;
    float u = .5f - .5f * cosf(3.14159265f * (elapsed / (200.f * MS)));
    return s->from + (end - s->from) * u;
}

static void fade(struct indicator *s, bool dots, int64_t now) {
    if (dots != s->toward_dots) {
        s->from = opacity(s, now);
        s->fade_ns = now;
        s->toward_dots = dots;
    }
    s->hide_ns = 0;
}

static void visibility(struct indicator *s, const struct indicator_input *in, struct indicator_frame *f) {
    int64_t now = in->now_ns;
    // Evaluate an overdue timer at its deadline, even after skipped frames.
    if (s->hide_ns && now >= s->hide_ns)
        fade(s, false, s->hide_ns);
    if (in->editing != s->editing)
        fade(s, in->editing, now);
    else if (!in->editing && in->paging != s->paging) {
        if (in->paging)
            fade(s, true, now);
        else if (s->toward_dots)
            s->hide_ns = now + 1999 * MS;
    }
    s->paging = in->paging;
    s->editing = in->editing;
    if (in->reduced)
        s->from = s->toward_dots;
    f->animating = s->from != s->toward_dots && now - s->fade_ns < 200 * MS;
    f->dots_alpha = opacity(s, now);
    f->search_alpha = 1.f - f->dots_alpha;
}

static void layout(const struct indicator_input *in, struct indicator_frame *f) {
    int size = (int)fmaxf(1, roundf(6 * in->density));
    int pitch = 2 * size;
    int visible = in->pages < 5 ? in->pages : 5;
    f->dots_width = size + (visible - 1) * pitch;
    f->dots_left = in->x + truncf((in->w - f->dots_width) / 2);
    if (!f->dots_alpha)
        return;

    float page = fmaxf(0, in->page);
    int last = in->pages - 1;
    if (page >= in->pages || !last)
        page = last;
    // The short strip starts at an integer radius. The scrolling strip
    // instead centers the current page, bounded by the first/last windows.
    float focus = fmaxf(2, fminf(page, last - 2));
    // The window is 4.5 pitches wide. The incoming fifth center can
    // already be visible before focus reaches the next integer.
    int first = in->pages > 5 ? (int)ceilf(focus - 2.25f) : 0;
    for (int i = first; i < first + visible && i <= last; ++i) {
        float x = size / 2 + i * pitch;
        float diameter = size;
        if (in->pages > 5) {
            x = .5f * f->dots_width + (i - focus) * pitch;
            if (x < 0 || x >= f->dots_width)
                continue;
            float edge = fminf(x, f->dots_width - x);
            float taper = i == 0 || i == last ? size / 2 : .7f * pitch;
            if (edge < taper)
                diameter = fmaxf(roundf(4 * in->density), size * edge / taper);
        }
        float weight = fmaxf(0, 1 - fabsf(page - i));
        if (i == 0 && page > last)
            weight = page - last;
        float alpha = roundf(128 + 127 * weight) / 255.f;
        f->dots[f->count++] = (struct indicator_dot){
            f->dots_left + x, in->y + floorf(in->h / 2), diameter, alpha * f->dots_alpha, i};
    }
}

static bool inside(const struct indicator_input *in, float pad) {
    return in->touch_x >= in->x - pad && in->touch_x < in->x + in->w + pad &&
           in->touch_y >= in->y - pad && in->touch_y < in->y + in->h + pad;
}

static void touch(struct indicator *s, const struct indicator_input *in, struct indicator_frame *f) {
    float x = in->touch_x - f->dots_left;
    if (in->event == INDICATOR_DOWN) {
        s->press = IDLE;
        s->repeat_ns = 0;
        if (inside(in, 0)) {
            if ((s->toward_dots || f->animating) && x >= 0 && x < f->dots_width)
                s->press = STRIP;
            else if (!s->toward_dots || f->animating)
                s->press = LABEL;
        }
    }
    if (s->press == IDLE)
        return;
    f->consumed = true;
    if (in->event == INDICATOR_CANCEL || in->event == INDICATOR_UP) {
        f->search = in->event == INDICATOR_UP && s->press == LABEL && inside(in, in->slop);
        s->press = IDLE;
        s->repeat_ns = 0;
        return;
    }
    if (s->press == LABEL && in->event == INDICATOR_MOVE && !inside(in, in->slop))
        s->press = CANCELLED;
    if (s->press != STRIP)
        return;
    f->holding_dots = true;
    if (in->event == INDICATOR_DOWN || in->event == INDICATOR_MOVE) {
        s->direction = x < f->dots_width * .5f ? -1 : 1;
        s->interval_ms = x < 0 || x > f->dots_width ? 100 : 300;
    }
    if (in->now_ns >= s->repeat_ns) {
        int target = (int)floorf(in->page + .5f) + s->direction;
        target = target < 0 ? 0 : target >= in->pages ? in->pages - 1 : target;
        // The listener remembers the last strip request independently of scrolling.
        if (target != s->last_target) {
            s->last_target = target;
            f->target = target;
        }
        s->repeat_ns = in->now_ns + s->interval_ms * MS;
    }
}

struct indicator_frame indicator_update(struct indicator *s, struct indicator_input in) {
    struct indicator_frame f = {.target = -1};
    if (in.pages <= 0 || in.w <= 0 || in.h <= 0 || in.density <= 0) {
        *s = (struct indicator){};
        return f;
    }
    visibility(s, &in, &f);
    layout(&in, &f);
    touch(s, &in, &f);
    int64_t deadline = s->hide_ns;
    if (s->repeat_ns && (!deadline || s->repeat_ns < deadline))
        deadline = s->repeat_ns;
    if (deadline > in.now_ns)
        f.wait_ms = (int)((deadline - in.now_ns + MS - 1) / MS);
    return f;
}

void lock_rows(int8_t *rows, int count, int split, bool picker) {
    for (int i = 0; i < count; ++i) {
        bool first = i == 0 || i == split;
        bool last = i + 1 == count || i + 1 == split;
        rows[i] = (first ? LOCK_FIRST : 0) | (last ? LOCK_LAST : 0)
                | (picker && first ? LOCK_HEADER : 0)
                | (i < split ? LOCK_RECOMMENDED : 0) | (i ? LOCK_HEADER_GAP : 0);
    }
}

static int lock_clamp(int value, int low, int high) {
    int limited = value < high ? value : high;
    return limited > low ? limited : low;
}

// Inputs are inset-relative content width/height and anchor left/right/top.
// The first pass supplies MeasureSpecs and both modal widths. Placement
// uses the actual measured panel, including a possible scroll viewport.
void lock_overlay(int32_t *v, float density, bool rtl, int w, int h) {
    int gap = (int)roundf(8 * density), inset = (int)roundf(16 * density);
    int width = v[0], height = v[1], top = v[4];
    v[5] = lock_clamp(width - inset, 1, (int)roundf(320 * density));
    v[6] = lock_clamp(height - inset, 1, INT32_MAX);
    int minimum = (int)roundf(200 * density);
    v[7] = minimum < v[5] ? minimum : v[5];
    v[8] = lock_clamp(width - inset, 1, (int)roundf(280 * density));
    v[9] = lock_clamp((int)roundf(.5f * density), 1, INT32_MAX);
    v[10] = lock_clamp((int)density, 1, INT32_MAX);
    int x = rtl ? v[2] : v[3] - w;
    int y = top + (int)roundf(52 * density);
    if (y + h + gap > height) y = top - gap - h;
    v[11] = lock_clamp(x, gap, width - w - gap);
    v[12] = lock_clamp(y, gap, height - h - gap);
    v[13] = rtl ? 0 : w;
    v[14] = y < top ? h : 0;
}

// Precompute both directions. A layout-direction change between animation
// and paint must not change the physical spring or need another JNI sample.
void lock_thumb(float progress, double *bounds) {
    for (int i = 0; i < 2; ++i) {
        float left = -28.f + 21.f * (i ? 1.f - progress : progress);
        bounds[2*i] = left;
        bounds[2*i+1] = left + 35.f;
    }
}

// One shared command stream in canonical 24dp coordinates. Keep separate
// lines with round caps and the original successive Canvas rotations.
int lock_marks(float *out) {
    enum { LINE, CIRCLE, RECT, ARC, DOT, FILL, WHITE_RECT, WHITE_FILL, ROTATE };
    int n = LOCK_MARKS + 1, mark = 0;
#define BEGIN() (out[mark++] = n)
#define DRAW(op,a,b,c,d,r) do { \
    out[n++] = (op); out[n++] = (a); out[n++] = (b); \
    out[n++] = (c); out[n++] = (d); out[n++] = (r); \
} while (0)
    BEGIN(); // Search
    DRAW(CIRCLE,-2,-2,7,0,0);
    DRAW(LINE,3,3,9,9,0);
    BEGIN(); // Close
    DRAW(LINE,-6,-6,6,6,0);
    DRAW(LINE,6,-6,-6,6,0);
    BEGIN(); // More
    for (int x = -7; x <= 7; x += 7) DRAW(DOT,x,0,1.6f,0,0);
    BEGIN(); // Select
    DRAW(CIRCLE,0,0,9,0,0);
    DRAW(LINE,-4,0,-1,3,0);
    DRAW(LINE,-1,3,5,-3,0);
    for (int secure = 1; secure >= 0; --secure) {
        BEGIN(); // Secure, Unlock
        DRAW(RECT,-7,-1,7,10,2);
        DRAW(LINE,-4,-1,-4,-5,0);
        DRAW(ARC,-4,-9,4,-1,180);
        if (secure) DRAW(LINE,4,-5,4,-1,0);
        DRAW(LINE,0,3,0,6,0);
    }
    BEGIN(); // Categories
    for (int x = -8; x <= 2; x += 10)
        for (int y = -8; y <= 2; y += 10) DRAW(RECT,x,y,x+6,y+6,1);
    BEGIN(); // Lock
    DRAW(FILL,-12,-12,12,12,6);
    DRAW(WHITE_RECT,-3.5f,-7,3.5f,3,4);
    DRAW(WHITE_FILL,-6,-2,6,7,2);
    DRAW(DOT,0,2,1.3f,0,0);
    DRAW(FILL,-.7f,2,.7f,5,1);
    BEGIN(); // Home
    DRAW(LINE,-10,0,0,-9,0);
    DRAW(LINE,0,-9,10,0,0);
    DRAW(LINE,-7,-2,-7,8,0);
    DRAW(LINE,7,-2,7,8,0);
    DRAW(LINE,-7,8,7,8,0);
    BEGIN(); // Settings
    DRAW(CIRCLE,0,0,7,0,0);
    DRAW(CIRCLE,0,0,2.5f,0,0);
    for (int i = 0; i < 8; ++i) {
        DRAW(LINE,0,-7,0,-9,0);
        DRAW(ROTATE,45,0,0,0,0);
    }
    out[mark] = n;
#undef DRAW
#undef BEGIN
    return n;
}
