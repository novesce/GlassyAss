// SPDX-License-Identifier: GPL-3.0-only
#include "widgets.h"
#include "launcher_math.h"
#include "look.h"
#include "ported.h"
#include "folder.h"
#include <math.h>
#include <stddef.h>
#include <string.h>

static const double pi = 3.14159265358979323846;

struct photo_size widget_photo_size(int width, int height) {
    // One decoded ARGB tile occupies at most 6.25 MiB, even if both slots
    // hold photos. Keep the aspect ratio so resizing can recrop the source.
    if (width <= 0 || height <= 0) return (struct photo_size){};
    const int edge = 1280;
    int longest = ga_max(width, height), sample = 1;
    while ((int64_t)sample * edge < longest) sample *= 2;
    if (longest > edge) {
        width = ga_max(1, ((int64_t)width * edge + longest / 2) / longest);
        height = ga_max(1, ((int64_t)height * edge + longest / 2) / longest);
    }
    return (struct photo_size){width, height, sample};
}

int widget_grip(float x, float y, float width, float height, float reach) {
    // The center wins ties with the eight dots, even on a tiny 1x1 tile.
    if (!(width > 0 && height > 0 && reach > 0) || !isfinite(x) || !isfinite(y))
        return WIDGET_MOVE;
    float ax = fabsf(x), ay = fabsf(y);
    float left = ax - width * .5f, top = ay - height * .5f;
    float horizontal = left * left + y * y, vertical = top * top + x * x;
    float corner = left * left + top * top;
    float limit = fminf(x * x + y * y, reach * reach);
    if (corner < limit && corner < horizontal && corner < vertical) {
        if (y < 0) return x < 0 ? WIDGET_TOP_LEFT : WIDGET_TOP_RIGHT;
        return x < 0 ? WIDGET_BOTTOM_LEFT : WIDGET_BOTTOM_RIGHT;
    }
    if (fminf(horizontal, vertical) >= limit)
        return WIDGET_MOVE;
    if (horizontal < vertical)
        return x < 0 ? WIDGET_LEFT : WIDGET_RIGHT;
    return y < 0 ? WIDGET_TOP : WIDGET_BOTTOM;
}

static int steps(float distance, float pitch, int count) {
    if (pitch <= 0 || !isfinite(distance)) return 0;
    return (int)roundf(fmaxf(-count, fminf(count, distance / pitch)));
}

struct widget_cells widget_drag(const struct grid *g, struct widget_cells r, int handle,
                                float dx, float dy) {
    if (!g || r.col < 0 || r.row < 0 || r.w < 1 || r.h < 1 ||
        r.w > g->cols || r.h > g->rows ||
        r.col > g->cols - r.w || r.row > g->rows - r.h)
        return r;
    int x = steps(dx, g->cell_w, g->cols), y = steps(dy, g->cell_h, g->rows);
    if (handle == WIDGET_MOVE) {
        r.col = ga_max(0, ga_min(r.col + x, g->cols - r.w));
        r.row = ga_max(0, ga_min(r.row + y, g->rows - r.h));
        return r;
    }
    bool left = handle == WIDGET_LEFT || handle == WIDGET_TOP_LEFT || handle == WIDGET_BOTTOM_LEFT;
    bool right = handle == WIDGET_RIGHT || handle == WIDGET_TOP_RIGHT || handle == WIDGET_BOTTOM_RIGHT;
    bool top = handle == WIDGET_TOP || handle == WIDGET_TOP_LEFT || handle == WIDGET_TOP_RIGHT;
    bool bottom = handle == WIDGET_BOTTOM || handle == WIDGET_BOTTOM_LEFT || handle == WIDGET_BOTTOM_RIGHT;
    int w = r.w, h = r.h;
    if (left) w = ga_max(1, ga_min(r.w - x, r.col + r.w));
    if (right) w = ga_max(1, ga_min(r.w + x, g->cols - r.col));
    if (top) h = ga_max(1, ga_min(r.h - y, r.row + r.h));
    if (bottom) h = ga_max(1, ga_min(r.h + y, g->rows - r.row));

    // Match grid_widgets' app and neighbor reserves. Apply shrinkage first
    // so growing one axis never has to shorten the other. Width wins ties.
    int budget = g->capacity - 1 - (g->widgets == BOTH_WIDGETS);
    if (r.w > budget / r.h) return r;
    w = ga_min(w, budget / ga_min(h, r.h));
    h = ga_min(h, budget / w);
    if (left) r.col += r.w - w;
    if (top) r.row += r.h - h;
    return (struct widget_cells){r.col, r.row, w, h};
}

void clock_dial(bool icon, float out[DIAL_FLOATS]) {
    int major = 0, minor = 12 * 4;
    for (int i = 0; i < 60; ++i) {
        double angle = i * pi / 30;
        double x = sin(angle), y = -cos(angle);
        bool hour = i % 5 == 0;
        double r = .95, length = .07;
        if (icon) {
            // Intersect each ray with the rounded-square icon and its arcs.
            const double offset = .24, edge = .443;
            double a = fabs(x), b = fabs(y);
            r = edge / fmax(a, b);
            if (r * fmin(a, b) > offset) {
                double dot = offset * (a + b);
                r = dot + sqrt(dot * dot - 2 * offset * offset + (edge - offset) * (edge - offset));
            }
            length = hour ? .06 : .038;
        }
        int k = hour ? major : minor;
        out[k] = x * r;
        out[k + 1] = y * r;
        out[k + 2] = x * (r - length);
        out[k + 3] = y * (r - length);
        if (hour) {
            int n = 240 + 2 * (i ? i / 5 - 1 : 11);
            out[n] = x * (icon ? .28 : .73);
            out[n + 1] = y * (icon ? .28 : .73);
            major += 4;
        } else {
            minor += 4;
        }
    }
}

bool month_layout(int offset, int days, float header, int width, int height, float out[MONTH_FLOATS]) {
    if (!out || offset < 0 || offset > 6 || days < 28 || days > 31 ||
        !(header >= 0 && header < 422) || width < 0 || width > 402 || height < 0 || height >= 422 - header)
        return false;
    float first = header + 35 + height;
    float column = (402 - width) / 6.f;
    float row = (457 - first) / ((offset + days + 6) / 7);
    for (int i = 0; i < 7 + days; i++) {
        int cell = i < 7 ? i : i + offset;
        out[2*i] = 55 + width * .5f + (cell % 7) * column;
        out[2*i + 1] = first - height * .5f + (cell / 7) * row;
    }
    out[MONTH_FLOATS - 1] = fminf(30, row * .49f);
    return true;
}

static int phase(int64_t t, int delay, int period) {
    return t > delay ? (int)((t - delay) % period) : 0;
}

// Low 32 bits reproduce Java's wrapping slot hash, including widget slots.
void edit_pose(int slot, bool widget, int64_t t, float out[3]) {
    if (t < 0) {
        out[0] = out[1] = out[2] = 0;
        return;
    }
    uint32_t key = ((uint32_t)slot + 11u) * 0x9e3779b9u;
    key ^= key >> 16;
    int base = 120 + (key & 255) % 10, turn = 3 * base / 2, period = 2 * base;
    int delay = ((key >> 8) & 255) % 50;
    int dx = widget ? ((key >> 16) & 255) % 50 : 0;
    int dy = (key >> 24) % 50;
    double rate = 2 * pi / period;
    float distance = widget ? 1.f : 1.2f;
    out[0] = distance * (float)sin(rate * phase(t, dx, period));
    out[1] = distance * (float)cos(rate * phase(t, dy, period));
    out[2] = (widget ? -.4f : -1.5f) * (float)cos(pi * phase(t, delay, 2 * turn) / turn);
}

// Expand just the arguments consumed by each Canvas call. Keep each cap,
// repeated radius and rotation in draw order, without padded primitive rows.
int widget_glyph_plan(const float *a, float *out) {
    static_assert(MG_COUNT * (1 + 4 * 7 + 5) <= WIDGET_GLYPH_WORDS);
    enum { ROTATE = 5, FILL, STROKE };
    int n = MG_COUNT;
    for (int symbol = 0; symbol < MG_COUNT; ++symbol) {
        out[symbol] = n;
        int base = symbol * MG_STRIDE;
        if (a[base] != 0) {
            out[n++] = ROTATE;
            out[n++] = a[base];
        }
        float stroke = a[port_offset_1(base)];
        out[n++] = port_widget_glyph_fill(stroke) ? FILL : STROKE;
        if (port_widget_glyph_has_width(stroke)) out[n++] = stroke;
        int end = port_offset_3(base) + (int)a[port_offset_2(base)] * MG_STEP;
        for (int i = port_offset_3(base); port_widget_glyph_more(i, end); i += MG_STEP) {
            out[n++] = a[i];
            out[n++] = a[port_offset_1(i)];
            out[n++] = a[port_offset_2(i)];
            switch ((int)a[i]) {
            case MG_RECT:
                out[n++] = a[port_offset_3(i)];
                out[n++] = a[port_offset_4(i)];
                out[n++] = a[port_offset_5(i)];
                out[n++] = a[port_offset_5(i)];
                break;
            case MG_CIRCLE:
                out[n++] = a[port_offset_3(i)];
                break;
            case MG_LINE:
                out[n++] = a[port_offset_3(i)];
                out[n++] = a[port_offset_4(i)];
                break;
            }
        }
        out[n++] = 0;
    }
    return n;
}

// Widget preferences store unsigned bytes, even for invalid or stale
// coordinates. Leave clamping and collision resolution to grid_widgets.
static uint32_t pack(struct widget_cells r) {
    return (uint32_t)r.col | (uint32_t)r.row << 8 | (uint32_t)r.w << 16 | (uint32_t)r.h << 24;
}

static struct widget_cells unpack(uint32_t v) {
    return (struct widget_cells){v & 255, v >> 8 & 255, v >> 16 & 255, v >> 24};
}

static const struct widget_cells stock[2] = {{0, 0, 2, 2}, {2, 0, 2, 2}};

// Three centered lines. Reserve the value before fitting secondary detail.
// Re-plan only when a tile changes size or the user adjusts its typography.
void widget_tile(int w,int h,float density,int zoom,int corner,float out[TILE_FLOATS]) {
    constexpr float radius[] = {.19f, 0, .09f, .27f, .50f};
    const float width = (float)ga_max(w,1), height = (float)ga_max(h,1);
    const float edge=fminf(width,height), scale=ga_min(145,ga_max(70,zoom))*.01f;
    const float d=fminf(10,fmaxf(.5f,density));
    const bool detail = edge>=88*d && height>=94*d;
    float minor=fminf(17*d*scale,edge*.118f);
    float main=fminf(64*d*scale, fminf(width*.42f, height*(detail?.37f:.51f)));
    const float r=radius[(unsigned)corner<sizeof radius/sizeof *radius?corner:0]*edge;
    float body=width-(r>edge*.32f?edge*.36f:edge*.17f);
    const float data[TILE_FLOATS] = {
        [TILE_X] = width * .5f,
        [TILE_CENTER] = height * (detail ? .195f : .25f),
        [TILE_CENTER + 1] = height * (detail ? .51f : .62f),
        [TILE_CENTER + 2] = height * .82f,
        [TILE_SIZE] = minor, [TILE_SIZE + 1] = main, [TILE_SIZE + 2] = detail ? minor : 0,
        [TILE_BODY] = body, [TILE_RADIUS] = r, [TILE_ELLIPSIS] = body + 1,
        [TILE_BASE_SIZE] = main
    };
    memcpy(out,data,sizeof data);
}

void widget_tile_paint(int kind, int mode, bool dark, int32_t ink, const float layout[TILE_FLOATS],
                       int32_t paint[TILE_WORDS]) {
    bool original = mode == LK_ORIGINAL;
    uint32_t start = kind == WIDGET_BATTERY ? 0xff186744 :
                     kind == WIDGET_WEATHER || kind == WIDGET_FORECAST ? 0xff2671c2 :
                     kind == WIDGET_ASSIST ? 0xff6446bd :
                     kind == WIDGET_CALENDAR || kind == WIDGET_WEEK || kind == WIDGET_AGENDA ? 0xff322b38 :
                     kind == WIDGET_APPS || kind == WIDGET_DIGITAL || kind == WIDGET_DIAL ? 0xff27364c :
                     kind == WIDGET_TODAY ? 0xff9a334c : 0xff393254;
    paint[TILE_START] = original ? start : 0;
    paint[TILE_END] = original ? 0xff161b2b : 0;
    paint[TILE_INK] = ink ? ink : (original || dark ? -1 : (int32_t)0xff17171a);
    paint[TILE_COUNT] = layout[TILE_SIZE + 2] > 0 ? 3 : 2;
    paint[TILE_BOLD] = TILE_VALUE;
}

bool widget_tile_fit(float layout[TILE_FLOATS]) {
    // Always fit from the unscaled size, even after a wider clock or forecast.
    float width = layout[TILE_MEASURED], body = layout[TILE_BODY];
    float size = layout[TILE_BASE_SIZE];
    if (width > body && isfinite(width)) size = size * body / width;
    if (size != layout[TILE_SIZE + TILE_VALUE]) {
        layout[TILE_SIZE + TILE_VALUE] = size;
        return true;
    }
    for (int i = 0; i < TILE_LINES; ++i) {
        const float *metrics = layout + TILE_METRICS + 2 * i;
        layout[TILE_BASELINE + i] = layout[TILE_CENTER + i] - (metrics[0] + metrics[1]) * .5f;
    }
    return false;
}

static bool hosted(int id) {
    return id>0 || id==WIDGET_PHOTO || (id<=WIDGET_TODAY && id>=WIDGET_LAST);
}

struct widget_request widget_requests(unsigned mask, uint32_t left, uint32_t right,
                                      int left_id, int right_id) {
    struct widget_request r = {.cells = {unpack(left), unpack(right)}};
    // A bound provider or photo needs a request even on a short grid.
    // An enabled explicit placement must retain priority over that fallback.
    if (((mask & LEFT_WIDGET) && left) || ((mask & RIGHT_WIDGET) && right)) return r;
    if (!left && hosted(left_id)) r.cells[0] = stock[0];
    if (!right && hosted(right_id)) r.cells[1] = stock[1];
    return r;
}

unsigned widget_save(unsigned mask, const uint32_t initial[2], const struct widget_cells fitted[2],
                     uint32_t out[2]) {
    out[0] = pack(fitted[0]);
    out[1] = pack(fitted[1]);
    // A no-op Done must not overwrite a tall request clamped after rotation.
    if (initial[0] == out[0] && initial[1] == out[1]) return 0;
    return mask & BOTH_WIDGETS;
}

int widget_writes(unsigned changed, const uint32_t saved[2], int out[4]) {
    if (port_hosted_save_unchanged(changed)) return 0;
    int n = 0;
    for (int i = 0; i < 2; ++i) {
        if (!port_hosted_save_slot(changed, i)) continue;
        out[n++] = i;
        out[n++] = saved[i];
    }
    return n;
}

static void capture(struct widget_editor *e, const struct widget_cells fitted[2]) {
    e->preview = (struct widget_request){{fitted[0], fitted[1]}, -e->selected};
}

bool widget_begin(struct widget_editor *e, const struct widget_cells fitted[2], int slot,
                  uint32_t initial[2]) {
    if ((unsigned)slot > 1) return false;
    *e = (struct widget_editor){.pointer = -1, .selected = slot};
    initial[0] = pack(fitted[0]);
    initial[1] = pack(fitted[1]);
    // Explicitly opening an otherwise suppressed row opts into compact fit.
    bool compact = !initial[slot];
    capture(e, compact ? stock : fitted);
    return compact;
}

static const struct { int cols, rows; } presets[WIDGET_PRESETS] = {{1,1}, {2,2}, {4,2}, {4,4}};

bool widget_change(struct widget_editor *e, const struct widget_cells fitted[2],
                   enum widget_change action, int preset, const struct grid *g, float dx, float dy) {
    int slot = e->selected;
    if ((unsigned)slot >= 2) return false;
    struct widget_cells next;
    switch (action) {
    case WIDGET_CAPTURE:
        capture(e, fitted);
        return true;
    case WIDGET_SWAP:
        capture(e, fitted);
        e->preview.cells[0] = fitted[1];
        e->preview.cells[1] = fitted[0];
        return true;
    case WIDGET_RESIZE:
        if (!g || (unsigned)preset >= WIDGET_PRESETS) return false;
        // A previous preset may have been shifted inward by the fitter.
        // Resize from the visible cell, keeping the neighbor's request.
        next = fitted[slot];
        if (next.w == presets[preset].cols && next.h == presets[preset].rows) return false;
        next.w = presets[preset].cols;
        next.h = presets[preset].rows;
        if (next.w > g->cols || next.h > g->rows ||
            next.w * next.h > g->capacity - 1 - (g->widgets == BOTH_WIDGETS)) return false;
        next.col = ga_min(next.col, g->cols - next.w);
        next.row = ga_min(next.row, g->rows - next.h);
        if (e->preview.priority != -slot) capture(e, fitted);
        e->preview.cells[slot] = next;
        return true;
    case WIDGET_TRACK:
        dx -= e->down_x;
        dy -= e->down_y;
        [[fallthrough]];
    case WIDGET_DRAG:
        if (!g || !isfinite(dx) || !isfinite(dy)) return false;
        next = widget_drag(g, unpack(e->start), e->handle, dx, dy);
        break;
    case WIDGET_CANCEL:
        next = unpack(e->start);
        break;
    default:
        return false;
    }
    uint32_t target = pack(next);
    if (target == e->target) return false;
    e->target = target;
    if (target == e->start) {
        e->preview = (struct widget_request){{unpack(e->before[0]), unpack(e->before[1])}, e->priority};
    } else {
        // Preserve the displaced neighbor's original request across drags.
        // Recapture the fitted pair only when changing the priority slot.
        if (e->preview.priority != -slot) capture(e, fitted);
        e->preview.cells[slot] = next;
    }
    return true;
}

struct widget_toolbar widget_toolbar(struct widget_view v, int cols, int rows, unsigned mask,
                                     int width, int height, int left, int right, int bottom) {
    int l = v.x - left, r = width - right - v.x - cols * v.pitch;
    int below = height - bottom - v.y - rows * v.row;
    float d = v.density;
    // Move the controls into a dock gutter only if the bottom grips
    // would be obscured. Resolve equal gutters to the right.
    struct widget_toolbar t = {
        .hint = below >= ga_dp(118, d), .swap = mask == BOTH_WIDGETS,
        .pad_x = ga_dp(6, d), .pad_y = ga_dp(4, d), .hint_height = ga_dp(20, d),
        .button_height = ga_dp(39, d), .margin = ga_dp(2, d)
    };
    if (!t.hint && ga_max(l, r) >= ga_dp(64, d)) {
        t.side = l > r ? -1 : 1;
        t.width = ga_min(ga_dp(104, d), ga_max(l, r) - ga_dp(8, d));
    } else {
        t.width = ga_max(1, ga_min(width - left - right - ga_dp(20, d), ga_dp(408, d)));
    }
    int budget = cols * rows - (mask == BOTH_WIDGETS ? 2 : mask != 0);
    for (int i = 0; i < WIDGET_PRESETS; i++) {
        int x = presets[i].cols, y = presets[i].rows;
        t.sizes[i].cols = x;
        t.sizes[i].rows = y;
        t.sizes[i].enabled = x <= cols && y <= rows && x * y <= budget;
    }
    return t;
}

void widget_controls(struct widget_toolbar *t, int left, int top, int right, int bottom) {
    bool rail = t->side != 0;
    t->button_width = port_widget_action_start(rail);
    t->button_weight = port_widget_action_end(rail);
    t->left = rail ? left + t->pad_y : 0;
    t->top = rail ? top : 0;
    t->right = rail ? right + t->pad_y : 0;
    t->bottom = rail ? bottom : bottom + t->pad_y;
}

struct widget_frame widget_bounds(struct widget_view v, struct widget_cells r) {
    float x = v.x + r.col * v.pitch, y = v.y + r.row * v.row;
    float right = x + r.w * v.pitch, bottom = y + r.h * v.row;
    float pad = fmaxf(ga_dp(4, v.density), (v.pitch - v.icon) * .25f);
    pad = fminf(pad, fminf(right - x, bottom - y) * .25f);
    return (struct widget_frame){x + pad, y + pad, right - pad, bottom - pad};
}

static bool contains(struct widget_frame f, float x, float y) {
    return x >= f.left && x < f.right && y >= f.top && y < f.bottom;
}

int widget_select(struct widget_editor *e, const struct widget_cells fitted[2],
                  struct widget_view v, float x, float y) {
    int slot = e->selected;
    if ((unsigned)slot >= 2) return -1;
    struct widget_frame f = widget_bounds(v, fitted[slot]);
    struct widget_frame other = widget_bounds(v, fitted[1 - slot]);
    // An extended grip must not swallow the move target of a tiny neighbor.
    float reach = ga_dp(22, v.density);
    bool in_other = contains(other, x, y);
    if (in_other)
        reach = fminf(reach, hypotf(x - (other.left + other.right) * .5f,
                                    y - (other.top + other.bottom) * .5f));
    int handle = widget_grip(x - (f.left + f.right) * .5f, y - (f.top + f.bottom) * .5f,
                             f.right - f.left, f.bottom - f.top, reach);
    // A current grip can extend beyond its frame. The first touch in the
    // other tile only selects/moves it, even if it lands near an edge.
    if (handle == WIDGET_MOVE && !contains(f, x, y)) {
        if (!in_other) return -1;
        slot = 1 - slot;
    }
    e->selected = slot;
    e->handle = handle;
    e->down_x = x;
    e->down_y = y;
    e->before[0] = pack(e->preview.cells[0]);
    e->before[1] = pack(e->preview.cells[1]);
    e->priority = e->preview.priority;
    e->start = e->target = pack(fitted[slot]);
    return slot;
}

int widget_input(struct widget_editor *e, const struct widget_cells fitted[2],
                 const struct grid *g, struct widget_view view, int action, int argument,
                 int action_index, float x, float y) {
    if ((unsigned)e->selected >= 2) return WI_IDLE;
    enum widget_change change;
    if (action == WI_DOWN) {
        int selected = e->selected;
        int slot = widget_select(e, fitted, view, x, y);
        if (port_tiles_missed_slot(slot)) return WI_IDLE;
        e->pointer = argument;
        return port_tiles_changed_selection(selected, slot) ? slot : WI_IDLE;
    }
    if (action == WI_SWAP || action == WI_RESIZE) {
        if (!port_tiles_toolbar_idle(e->pointer)) return WI_IDLE;
        change = action == WI_SWAP ? WIDGET_SWAP : WIDGET_RESIZE;
    } else {
        if (port_tiles_without_pointer(e->pointer)) return WI_IDLE;
        int index = argument;
        if (action == WI_CANCEL || port_tiles_lost_pointer_index(index)) {
            e->pointer = -1;
            change = WIDGET_CANCEL;
        } else {
            // A second finger lifting must not commit the owner's drag.
            if (action == WI_UP || (action == WI_POINTER_UP && index == action_index))
                e->pointer = -1;
            else if (action != WI_MOVE)
                return WI_IDLE;
            change = WIDGET_TRACK;
        }
    }
    return widget_change(e, fitted, change, argument, g, x, y) ? WI_LAYOUT | e->selected : WI_IDLE;
}

static bool label_matches(const uint16_t *labels, int start, int end,
                          const uint16_t *query, int length) {
    if (!length) return true;
    for (int j = start; j <= end - length; ++j)
        if (labels[j] == query[0] && !memcmp(labels + j, query, (size_t)length * sizeof *query))
            return true;
    return false;
}

int widget_filter(const uint16_t *labels, int units, const int *ends, int count,
                  const uint16_t *query, int length, uint8_t *visible) {
    int start = 0, matches = 0;
    for (int i = 0; i < count; i++) {
        int end = ends[i];
        if (end < start || end > units) return -1;
        bool found = label_matches(labels, start, end, query, length);
        visible[i] = found;
        matches += found;
        start = end;
    }
    return matches;
}

int widget_filter_changes(const uint16_t *labels, int units, int32_t *index, int count,
                          const uint16_t *query, int length, bool narrowing) {
    int start = 0, matches = 0;
    int32_t *mask = index + count;
    for (int i = 0; i < count; mask += 2) {
        uint32_t previous = mask[0], hidden = 0;
        for (uint32_t bit = 1; bit && i < count; bit <<= 1, ++i) {
            int end = index[i];
            if (end < start || end > units) return -1;
            if ((narrowing && (previous & bit)) || !label_matches(labels, start, end, query, length))
                hidden |= bit;
            else
                ++matches;
            start = end;
        }
        mask[0] = hidden;
        mask[1] = hidden ^ previous;
    }
    return matches;
}

int widget_filter_plan(const uint16_t *labels, int units, int32_t *index, int words, int count,
                       const uint16_t *query, int length, bool narrowing, int offset) {
    // Bound the generated index arithmetic and allow a partially filled picker.
    if (!index || count <= 0 || offset < 0 || offset > INT32_MAX / 16 - count ||
        words < count + 1) return -1;
    int out = words - count - 1;
    if (words < port_widget_picker_capacity(count)) return -1;
    int matches = widget_filter_changes(labels, units, index, count, query, length, narrowing);
    if (matches < 0) return -1;
    index[out++] = port_widget_empty_visibility(matches > 0); // Empty-state visibility.
    for (int i = count, left = count; port_widget_remaining(left); i += 2, left -= 32) {
        uint32_t bits = index[port_widget_next(i)];
        // Ignore any stale high bits in the final, partial block.
        if (left < 32) bits &= (1u << left) - 1;
        for (; port_widget_mask_present(bits); bits &= port_widget_mask_predecessor(bits)) {
            int bit = __builtin_ctz(bits);
            int child = port_widget_index(offset, bit);
            int visibility = port_widget_empty_visibility((index[i] & port_widget_bit(bit)) != 0);
            index[out++] = (child << 4) | visibility;
        }
        if (left > 32) offset += 32;
    }
    return out;
}

bool widget_orientation(int exif, float matrix[9]) {
    // EXIF 2..8, in Android Matrix row order. Bitmap.createBitmap supplies
    // translation for the transformed bounds, including mirrored rotations.
    static const int8_t basis[][4] = {
        {-1, 0, 0, 1}, {-1, 0, 0, -1}, {1, 0, 0, -1}, {0, 1, 1, 0},
        {0, -1, 1, 0}, {0, -1, -1, 0}, {0, 1, -1, 0}
    };
    if (exif < 2 || exif > 8) return false;
    const int8_t *m = basis[exif - 2];
    float values[] = {m[0], m[1], 0, m[2], m[3], 0, 0, 0, 1};
    memcpy(matrix, values, sizeof values);
    return true;
}

unsigned widget_replace(int slot, int old_id, int new_id, int other_id, unsigned mask, unsigned next) {
    if ((unsigned)slot > 1) return 0;
    // An uninstall while widgets are globally off must preserve saved
    // visibility. Only clear a span when the slot itself is removed.
    unsigned actions = mask != next ? WIDGET_WRITE_MASK : 0;
    if (!(next & (1u << slot)) && new_id == WIDGET_BUILTIN) actions |= WIDGET_CLEAR_CELLS;
    if (old_id == WIDGET_PHOTO && new_id != WIDGET_PHOTO) actions |= WIDGET_DELETE_PHOTO;
    if (old_id > 0 && old_id != new_id && old_id != other_id) actions |= WIDGET_RELEASE_ID;
    return actions;
}

unsigned widget_commit(int32_t slots[4], int index, int current, unsigned mask,
                       enum widget_visibility visibility) {
    if ((unsigned)index > 1) return 0;
    int bit = port_tiles_visibility_bit(index);
    unsigned next = visibility == WV_SHOW ? mask | bit :
                    visibility == WV_REMOVE ? mask & port_tiles_clear_visibility(bit) : mask;
    unsigned actions = widget_replace(index, slots[index], current, slots[port_tiles_other_slot(index)], mask, next);
    slots[index] = current;
    // Supersede any outstanding decode, including when re-showing the same View.
    slots[2 + index] = (int32_t)((uint32_t)slots[2 + index] + 1);
    return actions | next << 4;
}

unsigned widget_inventory(int *owned, int count, int left, int right, int pending) {
    unsigned present = 0;
    for (int i = 0; i < count; ++i) {
        int id = owned[i];
        if (id == left) present |= LEFT_WIDGET;
        if (id == right) present |= RIGHT_WIDGET;
        if (!port_widget_inventory_positive(id) || id == left || id == right || id == pending) owned[i] = 0;
    }
    return present;
}

enum widget_restore widget_restore(int slot, int id, bool attached, bool failed, unsigned present) {
    if ((unsigned)slot > 1) return WIDGET_KEEP;
    if (id == WIDGET_PHOTO && !attached) return WIDGET_LOAD_PHOTO;
    if (id <= 0) return WIDGET_KEEP;
    if (!(present & (1u << slot))) return WIDGET_MISSING;
    if (!attached) return WIDGET_LOAD_PROVIDER;
    return failed ? WIDGET_RETRY : WIDGET_KEEP;
}

int widget_restore_plan(int left, int right, unsigned attached, unsigned failed, unsigned present) {
    int plan = 0;
    for (int i = 0; i < 2; ++i) {
        int id = i ? right : left;
        bool active = attached & (1u << i), retry = failed & (1u << i);
        int action, safe;
        if (id <= WIDGET_TODAY && id >= WIDGET_LAST)
            action = safe = active ? WIDGET_REFRESH_TILE : WIDGET_LOAD_TILE;
        else {
            action = widget_restore(i, id, active, retry, present);
            safe = action == WIDGET_MISSING ? (int)widget_restore(i, id, active, retry, BOTH_WIDGETS) : action;
        }
        plan |= (action | safe << 4) << (8 * i);
    }
    return plan;
}

// AppWidgetProviderInfo flags. Android supplies zero features before API 28.
enum { HOME_SCREEN = 1, RECONFIGURABLE = 1, HIDE_FROM_PICKER = 2, CONFIG_OPTIONAL = 4 };

bool widget_pickable(int category, int features) {
    return (category & HOME_SCREEN) && !(features & HIDE_FROM_PICKER);
}

int widget_providers(int32_t *pairs, int count) {
    int used = 0;
    for (int i = 0; port_widget_provider_more(i, count); ++i)
        if (widget_pickable(pairs[port_widget_provider_category(i)], pairs[port_widget_provider_features(i)])) pairs[used++] = i;
    return used;
}

unsigned widget_menu(int slot, unsigned mask, int id, bool attached, bool configure, int features) {
    if ((unsigned)slot > 1) return 0;
    bool visible = mask & (1u << slot);
    unsigned actions = visible ? WIDGET_EDIT : attached ? WIDGET_SHOW : 0;
    if (id == WIDGET_PHOTO) actions |= WIDGET_CHANGE_PHOTO;
    if (id > 0 && attached && configure && (features & RECONFIGURABLE)) actions |= WIDGET_CONFIGURE;
    if (attached || id > 0 || !visible) actions |= WIDGET_RESTORE;
    if (!visible && id == WIDGET_BUILTIN) actions |= WIDGET_EMPTY;
    return actions;
}

int widget_menu_plan(int index, unsigned actions, int out[WIDGET_MENU_WORDS]) {
    out[0] = port_hosted_title_empty(actions) ? 2 : port_hosted_title_hidden(actions) ? 1 : 0;
    out[1] = port_offset_1(index);
    out[2] = port_hosted_enable_bit(index);
    int n = 3;
    if (port_hosted_move_row(actions)) out[n++] = WR_EDIT;
    else if (port_hosted_show_row(actions)) out[n++] = WR_SHOW;
    out[n++] = WR_CUSTOMIZE;
    out[n++] = port_hosted_change_photo(actions) ? WR_CHANGE : WR_CHOOSE;
    out[n++] = WR_PICK;
    if (port_hosted_configure_row(actions)) out[n++] = WR_SETTINGS;
    if (port_hosted_restore_row(actions)) out[n++] = WR_RESTORE;
    if (port_hosted_remove_row(actions)) out[n++] = WR_REMOVE;
    return n;
}

enum widget_result widget_result(int code, bool ok, int pending, int slot, int allocated) {
    if (code == WIDGET_PICK_PHOTO || code == WIDGET_PICK_PHOTO + 1)
        return !ok ? WIDGET_CONSUME : code == WIDGET_PICK_PHOTO ? WIDGET_FIRST_PHOTO : WIDGET_SECOND_PHOTO;
    // Reconfiguration operates on a live ID, including when canceled.
    if (code == WIDGET_RECONFIGURE) return WIDGET_CONSUME;
    if (code != WIDGET_BIND && code != WIDGET_SETUP) return WIDGET_UNHANDLED;
    if (code != pending || (unsigned)slot > 1 || allocated <= 0) return WIDGET_CONSUME;
    return ok ? WIDGET_VERIFY : WIDGET_ABANDON;
}

enum widget_binding widget_binding(int code, bool matches, int allocated, int returned,
                                   bool configure, int features, int sdk) {
    if (!matches || allocated <= 0 || returned != allocated) return WIDGET_REJECT;
    // A provider can opt out of initial setup only if it can be configured later.
    const int optional = RECONFIGURABLE | CONFIG_OPTIONAL;
    if (code == WIDGET_BIND && configure && (sdk < 31 || (features & optional) != optional))
        return WIDGET_PROMPT;
    return WIDGET_ATTACH;
}

struct widget_style widget_style(int mode, int curve, int inset, float density) {
    bool frame = mode != LK_ORIGINAL && mode != LK_BARE;
    if (!frame) inset = 0;
    return (struct widget_style){frame, inset, ga_dp(inset, density), mode == LK_ORIGINAL ? 1 : curve * .01f};
}

struct widget_size widget_content(int width, int height, int inset) {
    return (struct widget_size){ga_max(1, width - 2 * inset), ga_max(1, height - 2 * inset)};
}

unsigned widget_frames(struct widget_host *host, const float *plan, int length,
                       const struct widget_slot_sample slots[2], unsigned shown, unsigned previous) {
    if (!host || !plan || length < 10) return 0;
    unsigned changes = 0;
    for (int i = 0; port_widget_valid_slot(i); ++i) {
        if (port_widget_slot_hidden(shown, i)) continue;
        struct widget_slot_sample s = slots[i];
        if ((unsigned)s.at > (unsigned)(length - 10) ||
            (unsigned)s.pose > (unsigned)(length - 3)) continue;
        int at = s.at, pose = s.pose;
        struct widget_operands next = {
            {plan[at], plan[port_offset_1(at)], plan[at + 2], plan[at + 3]},
            {plan[pose], plan[port_offset_1(pose)], plan[port_offset_2(pose)]}, s.x, s.y,
            plan[port_offset_4(at)], plan[port_offset_5(at)], plan[port_offset_6(at)],
            plan[port_offset_7(at)], plan[port_offset_8(at)], plan[port_offset_9(at)]
        };
        auto old = &host->last[i];
        unsigned dirty = WH_ALL;
        unsigned state = host->state[i];
        if (state & WH_FRESH) old->editing = false;
        if (state & (WH_FRESH | WH_RETRY)) old->published = (struct widget_size){};
        if ((previous & port_widget_slot_bit(i)) && !(state & WH_FRESH)) {
            dirty = 0;
            const struct widget_operands *v = &old->values;
            if (old->inset != s.inset || memcmp(v->size, next.size, sizeof next.size)) dirty |= WH_SIZE;
            if (v->x != s.x || v->y != s.y) dirty |= WH_POSITION;
            if (v->pivot_x != next.pivot_x || v->pivot_y != next.pivot_y) dirty |= WH_PIVOT;
            if (v->rotation != next.rotation) dirty |= WH_ROTATION;
            if (v->tilt != next.tilt) dirty |= WH_TILT;
            if (v->scale != next.scale) dirty |= WH_SCALE;
            if (v->alpha != next.alpha) dirty |= WH_ALPHA;
            if (memcmp(v->pose, next.pose, sizeof next.pose)) dirty |= WH_POSE;
        }
        if (port_widget_size_dirty(dirty))
            host->content[i] = widget_content((int)next.size[2], (int)next.size[3], s.inset);
        if (dirty) {
            old->values = next;
            old->inset = s.inset;
        }
        // Drag previews resize the local frame only. The first committed
        // frame may have identical rows. Retry failures only on host start.
        if ((state & WH_PROVIDER) && !host->preview) {
            struct widget_size size = host->content[i];
            if (size.width != old->published.width || size.height != old->published.height) {
                old->published = size;
                dirty |= WH_PUBLISH;
            }
        }
        if (!port_widget_same_mode(old->editing, host->editing)) {
            old->editing = host->editing;
            host->accessibility = port_widget_accessibility(host->editing);
            host->focus = port_widget_focus(host->editing);
            dirty |= WH_EDIT_MODE;
        }
        changes |= dirty << (8 * i);
    }
    return changes;
}

unsigned widget_updates(unsigned changes, unsigned shown) {
    unsigned updates = 0;
    for (int i = 0; port_widget_update_more(i); ++i, changes >>= 8) {
        if (port_widget_update_hidden(shown, i)) continue;
        unsigned ops = 0x8000u | port_widget_update_size(changes) | port_widget_update_publish(changes) << 2 | port_widget_update_edit(changes) << 3 |
            port_widget_update_pose(changes) << 4 | port_widget_update_position(changes) << 7 | port_widget_update_pivot(changes) << 9 |
            port_widget_update_rotation(changes) << 11 | port_widget_update_tilt(changes) << 12 | port_widget_update_scale(changes) << 13 |
            port_widget_update_alpha(changes) << 14;
        updates |= ops << (16 * i);
    }
    return updates;
}

// Return the first command byte in the existing direct buffer. An idle
// frame needs no View reads, but a deferred retry still needs acknowledging.
int widget_replay(struct widget_host *host, unsigned changes, unsigned shown, unsigned previous) {
    if (!changes && shown == previous &&
        !(host->state[0] & WH_RETRY && (shown & 1)) &&
        !(host->state[1] & WH_RETRY && (shown & 2))) return 0;
    unsigned dirty = widget_updates(changes, shown);
    uint8_t *out = host->replay;
    for (int i = 0; i < 2; ++i, dirty >>= 16) {
        if (port_hosted_hide_slot(dirty)) {
            *out++ = 0xff;
            continue;
        }
        int base = port_hosted_operand_base(i);
        for (int ops = port_hosted_setters(dirty); port_hosted_has_setters(ops); ops &= port_hosted_setter_predecessor(ops)) {
            int op = __builtin_ctz(ops);
            *out++ = op;
            if (op == 2) {
                *out++ = port_hosted_width_address(i);
                *out++ = port_hosted_height_address(i);
            } else if (op != 3) {
                *out++ = port_hosted_operand_address(base, op);
            }
        }
        *out++ = 0xfe;
    }
    return offsetof(struct widget_host, replay);
}

bool widget_editable(int slot, int rows, unsigned mask) {
    return (unsigned)slot <= 1 && rows > 0 && (mask & (1u << slot));
}

void widget_outline(struct widget_view v, struct widget_cells cells, float out[WIDGET_OUTLINE]) {
    struct widget_frame f = widget_bounds(v, cells);
    out[0] = f.left;
    out[1] = f.top;
    out[2] = f.right;
    out[3] = f.bottom;
    out[4] = (f.left + f.right) * .5f;
    out[5] = (f.top + f.bottom) * .5f;
    out[6] = ga_dp(2, v.density);
    out[7] = ga_dp(18, v.density);
    out[8] = ga_dp(8, v.density);
    out[9] = ga_dp(6, v.density);
}

enum widget_photo_action widget_photo_finish(bool restore, bool live, bool current, bool decoded) {
    if (!live || !current) return PHOTO_DISCARD;
    if (restore) return decoded ? PHOTO_DISPLAY : PHOTO_PLACEHOLDER;
    return decoded ? PHOTO_COMMIT : PHOTO_LOAD_ERROR;
}

static struct widget_style frame_style(int mode, int curve, int inset, int override, float density) {
    struct widget_style s = widget_style(mode, curve, inset, density);
    if (override >= 0) {
        // Explicit padding applies even to unframed tiles. Match Home.dp's
        // Math.round(float), independently of the default material rounding.
        s.inset = ga_min(override, 16);
        s.padding = gp_round(s.inset * density);
    }
    return s;
}

struct widget_size widget_bind_content(int width, int height, int mode, int inset, int override) {
    if (width <= 0 || height <= 0) return (struct widget_size){};
    struct widget_style s = frame_style(mode, 0, inset, override, 1);
    return widget_content(width, height, s.inset);
}

static void choice(int32_t *out, int value, const int32_t *values, int count) {
    out[0] = 0; // Unknown saved values show the first entry without rewriting preferences.
    for (int i = 0; i < count; ++i) {
        out[1+i] = values[i];
        if (value == values[i]) out[0] = i;
    }
}

void widget_setup(const int32_t *look, float density, unsigned dirty, int32_t plans[2 * WS_WORDS]) {
    static constexpr int32_t zoom[] = {80, 100, 118, 140};
    static constexpr int32_t corners[] = {0, 1, 2, 3, 4};
    static constexpr int32_t padding[] = {-1, 0, 4, 8, 12, 16};
    static_assert(WS_TEXT + 1 + gnu_countof(zoom) == WS_CORNERS);
    static_assert(WS_CORNERS + 1 + gnu_countof(corners) == WS_PADDING);
    static_assert(WS_PADDING + 1 + gnu_countof(padding) == WS_WORDS);
    for (int i = 0; i < 2; ++i) {
        if (!(dirty & (1u << i))) continue;
        int32_t *p = plans + i * WS_WORDS;
        int id = p[WS_ID], shape = p[WS_SHAPE], inset = p[WS_INSET], size = p[WS_ZOOM];
        const int32_t *area = look_surface(look, LK_LEFT + i);
        struct widget_style s = frame_style(area[LK_MODE], area[LK_CURVE], look[LK_FRAME], inset, density);
        if (shape) s.curve = shape == 1 ? 0 : shape == 2 ? .09f/.19f : shape == 3 ? .27f/.19f : .5f/.19f;
        unsigned flags = (s.frame ? WO_FRAME : 0) | (shape != 1 ? WO_CLIP : 0);
        if (p[WS_ACTIVE]) {
            flags |= WO_ATTACHED;
            if (p[WS_LOCKED]) flags |= WO_LOCKED;
            if (id == WIDGET_PHOTO) flags |= WO_PHOTO | (p[WS_FIT] ? WO_FIT : 0);
        }
        if (id == WIDGET_ZONE) flags |= WO_ZONE;
        if (id == WIDGET_WEATHER || id == WIDGET_FORECAST) flags |= WO_WEATHER;
        if (id <= WIDGET_TODAY && id >= WIDGET_LAST) flags |= WO_TEXT;
        p[WS_FLAGS] = flags;
        p[WS_CURVE] = gp_bits(s.curve);
        p[WS_DP] = s.inset;
        p[WS_PX] = s.padding;
        choice(p + WS_TEXT, size, zoom, gnu_countof(zoom));
        choice(p + WS_CORNERS, shape, corners, gnu_countof(corners));
        choice(p + WS_PADDING, inset, padding, gnu_countof(padding));
    }
}

void widget_grips(struct widget_view v, struct widget_cells cells, float out[WIDGET_GRIPS]) {
    float frame[WIDGET_OUTLINE];
    widget_outline(v, cells, frame);
    float side = fminf(frame[2] - frame[0], frame[3] - frame[1]);
    if (!(side > 0)) {
        memset(out, 0, WIDGET_GRIPS * sizeof *out);
        out[4] = -1;
        return;
    }
    float scale = frame[8] > 0 ? fminf(1, side / (5 * frame[8])) : 1;
    memcpy(out, frame, 4 * sizeof *out);
    out[4] = frame[6];
    out[5] = fminf(frame[7], 1.5f * frame[8] * scale);
    out[6] = frame[8] * scale;
    out[7] = frame[9] * scale;
    // Preserve paint order at the corners, including on very small grids.
    static constexpr uint8_t points[] = {0,1, 4,1, 2,1, 0,5, 2,5, 0,3, 4,3, 2,3};
    static_assert(8 + gnu_countof(points) == WIDGET_GRIPS);
    for (unsigned i = 0; i < gnu_countof(points); ++i) out[8+i] = frame[points[i]];
}

// One small display list per widget resize or data change. Coordinates are
// local pixels. Text refers to localized strings, icons to filtered apps.
struct board { int32_t *out; int used; };

static inline void primitive(struct board *b, int op, int id, float x, float y,
                             float width, float height, int color, int weight) {
    if (b->used > BOARD_WORDS - BOARD_STRIDE) return;
    int32_t *p = b->out + b->used;
    p[0] = op; p[1] = id; p[2] = lroundf(x); p[3] = lroundf(y);
    p[4] = lroundf(width); p[5] = lroundf(height); p[6] = color; p[7] = weight;
    b->used += BOARD_STRIDE;
}
static inline void board_text(struct board *b, int index, float x, float y, float w, float size, int ink, bool bold) {
    primitive(b, BW_TEXT, index, x, y, w, fmaxf(1,size), ink, bold);
}

int widget_board(int kind, int w, int h, float d, int zoom, int count, const int32_t clock[4],
                 int32_t out[BOARD_WORDS]) {
    if (w < 1 || h < 1 || d <= 0 || !clock || !out) return 0;
    struct board b = {out, 0};
    float side = ga_min(w,h), cx = w*.5f, cy = h*.5f;
    float z = ga_min(140,ga_max(65,zoom)) * .01f;
    float font = fminf(16*d, side*.09f)*z;
    constexpr int accent = (int)0xffff655e;
    constexpr int white = -1;
    constexpr int black = (int)0xff16171c;
    if (kind == WIDGET_CALENDAR || kind == WIDGET_WEEK) {
        bool week = kind == WIDGET_WEEK;
        int first = ga_max(0,ga_min(6,clock[0])), days = ga_max(28,ga_min(31,clock[1]));
        int today = ga_max(1,ga_min(days,clock[2]));
        if (week) {
            today = 1 + (first + today - 1) % 7;
            first = 0;
            days = 7;
        }
        int rows = (first+days+6)/7;
        float dx = w*.89f/7, dy = h*.73f/(rows+1);
        float size = fminf(dx*.67f,dy*.71f)*fminf(1.16f,z);
        board_text(&b,0,cx,h*.135f,w*.87f,fminf(h*.135f,font*1.16f),accent,true);
        for (int i=0;i<7;i++) {
            float x = cx+(i-3)*dx;
            board_text(&b,1+i,x,h*.22f+dy*.5f,dx,size*.83f,0,true);
        }
        for (int day=1;day<=days;day++) {
            int slot=first+day-1;
            float x=cx+(slot%7-3)*dx, y=h*.22f+dy*(slot/7+1.5f);
            if (day==today) primitive(&b,BW_DISK,0,x,y,fminf(dx,dy)*.5f,0,accent,0);
            board_text(&b,day+7,x,y,dx,size,day==today?white:0,day==today);
        }
    } else if (kind == WIDGET_WORLD || kind == WIDGET_DIAL) {
        bool world=kind==WIDGET_WORLD;
        int cols=!world?1:w>h*1.65f?4:2;
        float width=(float)w/cols, height=world && cols==2?h*.5f:h;
        float r=fminf(width*.405f,height*(world?.345f:.455f));
        for(int i=0;i<(world?4:1);i++) {
            float x=width*(i%cols+.5f), y=height*(i/cols+(world?.411f:.5f));
            int mins=ga_max(0,clock[i])%1440;
            bool night=world && (mins<360 || mins>=1080);
            int ink=night?white:black;
            primitive(&b,BW_DISK,i,x,y,r,0,night?black:white,0);
            // Only the hands move. Four dials otherwise need 16 sin/cos
            // pairs just to place their quarter-hour marks each update.
            static constexpr float axis[15]={0,.5f,.8660254f,1,.8660254f,.5f,0,
                -.5f,-.8660254f,-1,-.8660254f,-.5f,0,.5f,.8660254f};
            float radius=r*(world?.83f:.791f);
            for(int n=0;n<12;n+=world?3:1) {
                float tx=x+radius*axis[n], ty=y-radius*axis[n+3];
                if(world) primitive(&b,BW_DISK,i,tx,ty,fmaxf(1,r*.044f),0,ink,0);
                else board_text(&b,n?n-1:11,tx,ty,r*.43f,r*.214f,ink,true);
            }
            for(int hand=0;hand<2;hand++) {
                float a=mins*(float)(2*pi)/(hand?60:720), length=r*(hand?.67f:.46f);
                primitive(&b,BW_HAND,i,x,y,x+sinf(a)*length,y-cosf(a)*length,ink,ga_max(1,(int)(r*(hand?.048f:.075f))));
            }
            primitive(&b,BW_DISK,i,x,y,fmaxf(1,r*.055f),0,accent,0);
            if(world) {
                board_text(&b,i,x,height*(i/cols+.879f),width*.93f,fminf(font,height*.123f),0,true);
                primitive(&b,BW_ACTION,i,x-width*.5f,height*(i/cols),width,height,0,0);
            }
        }
    } else if (kind==WIDGET_APPS) {
        int cols=w>1.56f*h?4:2;
        if(w<92*d) cols=1;
        int rows=h<92*d?1:2;
        int n=ga_min(count,cols*rows);
        if(n<=0) board_text(&b,0,cx,cy,w*.9f,font,0,true);
        float dx=(float)w/cols,dy=(float)h/rows;
        for(int i=0;i<n;i++)
            primitive(&b,BW_ICON,i,(i%cols)*dx,(i/cols)*dy,dx,dy,0,ga_max(1,(int)fminf(64*d,.733f*fminf(dx,dy))));
    } else if (kind==WIDGET_FORECAST || kind==WIDGET_AGENDA) {
        int n=ga_min(5,ga_min(count,ga_max(1,(int)(h/(28*d))-1)));
        float step=.76f*h/(n+1), size=fminf(step*.62f,font);
        board_text(&b,0,cx,h*.135f,w*.89f,size*1.15f,kind==WIDGET_AGENDA?accent:0,true);
        for(int i=0;i<n;i++) {
            float y=.239f*h+step*(i+.63f);
            if(kind==WIDGET_FORECAST && count>1) {
                board_text(&b,1+i*2,w*.237f,y,w*.34f,size,0,true);
                board_text(&b,2+i*2,w*.657f,y,w*.55f,size,0,false);
            } else board_text(&b,i+1,cx,y,w*.89f,size,0,i==0);
        }
    } else if (kind==WIDGET_ASSIST || kind==WIDGET_STYLE) {
        board_text(&b,0,cx,h*.177f,w*.85f,font*1.13f,0,true);
        int n=h>=120*d?2:1;
        float dy=h*.67f/n;
        for(int i=0;i<n;i++) {
            float y=h*.294f+(i+.5f)*dy;
            primitive(&b,BW_PILL,i,w*.07f,y-dy*.426f,w*.86f,dy*.852f,0x30a5acbf,0);
            board_text(&b,i+1,cx,y,w*.8f,fminf(font,dy*.48f),0,true);
            primitive(&b,BW_ACTION,i,0,y-dy*.5f,w,dy,0,0);
        }
    }
    return b.used;
}
