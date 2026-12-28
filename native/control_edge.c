// SPDX-License-Identifier: GPL-3.0-only
#include "control_edge.h"
#include "launcher_math.h"
#include <string.h>
#include "ported.h"
#include <math.h>

static int bound(int n, int lo, int hi) { return n < lo ? lo : n > hi ? hi : n; }

int cc_alpha(int percent) {
    int a = bound(percent, 0, 100) * 256 / 100;
    return a > 255 ? 255 : a;
}

// Inputs are percentages, with -1 preserving the original initial dimensions.
// Use the short side as a ruler and constrain the handle to the safe window.
void cc_edge(int *r, int w, int h, int side, int thickness, int length, int offset, int seven_dp) {
    w = bound(w, 1, 65535);
    h = bound(h, 1, 65535);
    int unit = w < h ? w : h;
    int thick = thickness < 0 ? seven_dp
        : unit / 70 + (unit * 6 / 100) * bound(thickness, 0, 100) / 100;
    int span = length < 0 ? unit / 3
        : unit / 25 + (unit * 45 / 100) * bound(length, 0, 100) / 100;
    thick = bound(thick, 1, unit);
    span = bound(span, 1, unit);
    int horizontal = side == CC_TOP || side == CC_BOTTOM;
    int travel = bound(thick * 2 + 75, 1, horizontal ? h : w);
    r[EDGE_W] = horizontal ? span : thick;
    r[EDGE_H] = horizontal ? thick : span;
    r[EDGE_HIT_W] = horizontal ? span : travel;
    r[EDGE_HIT_H] = horizontal ? travel : span;
    r[EDGE_X] = side == CC_LEFT ? 0 : w - r[EDGE_W];
    r[EDGE_Y] = horizontal ? (side == CC_TOP ? 0 : h - thick)
                           : bound(h * bound(offset, 0, 100) / 100, 0, h - span);
    r[EDGE_RADIUS] = unit / 50;
    // Anchor the extra touch depth inward, including on the two far edges.
    r[EDGE_HIT_X] = side == CC_RIGHT ? w - r[EDGE_HIT_W] : r[EDGE_X];
    r[EDGE_HIT_Y] = side == CC_BOTTOM ? h - r[EDGE_HIT_H] : r[EDGE_Y];

    if (side == CC_TOP) {
        // The system owns the status bar. Let a pull start well below it,
        // including on the first row of icons. Only a downward drag wins.
        // Across apps cc_limit_overlay still trims this to a narrow strip.
        int dp7 = bound(seven_dp, 1, unit);
        int reach = bound(h / 3, 1, 32 * dp7);
        if (reach > travel) r[EDGE_HIT_H] = reach;
        if (thickness < 0 && length < 0) {
            // Center a short grip inside the touch region. Leave the same
            // space for the user's width and length overrides.
            int grip = bound(8 * dp7, 1, span);
            r[EDGE_X] += (span - grip) / 2;
            r[EDGE_W] = grip;
            r[EDGE_H] = bound((3 * dp7 + 3) / 7, 1, thick);
            r[EDGE_Y] = thick - r[EDGE_H];
        }
    }
}

// A Home gesture can start well inside the screen. Over another app
// reserve only the edge, leaving its toolbar buttons available for taps.
void cc_limit_overlay(int *r, int side, int depth) {
    int horizontal = side == CC_TOP || side == CC_BOTTOM;
    int hit = horizontal ? EDGE_HIT_H : EDGE_HIT_W;
    int visible = horizontal ? r[EDGE_H] : r[EDGE_W];
    if (side == CC_TOP) visible += r[EDGE_Y];
    int narrow = bound(depth, visible, r[hit]);
    if (side == CC_RIGHT || side == CC_BOTTOM)
        r[horizontal ? EDGE_HIT_Y : EDGE_HIT_X] += r[hit] - narrow;
    r[hit] = narrow;
}

int cc_edge_frame(int out[EDGE_SIZE], int left, int top, int w, int h, int side,
                  int thickness, int length, int offset, int dp, int opacity, int depth) {
    int r[EDGE_SIZE];
    cc_edge(r,w,h,side,thickness,length,offset,dp);
    if (depth > 0) cc_limit_overlay(r,side,depth);
    // Absolute coordinates wrap as Java ints before conversion to Canvas floats.
    out[0] = (uint32_t)left + r[EDGE_X];
    out[1] = (uint32_t)top + r[EDGE_Y];
    out[2] = (uint32_t)out[0] + r[EDGE_W];
    out[3] = (uint32_t)out[1] + r[EDGE_H];
    out[4] = r[EDGE_RADIUS];
    out[5] = (uint32_t)left + r[EDGE_HIT_X];
    out[6] = (uint32_t)top + r[EDGE_HIT_Y];
    out[7] = (uint32_t)out[5] + r[EDGE_HIT_W];
    out[8] = (uint32_t)out[6] + r[EDGE_HIT_H];
    int alpha = cc_alpha(opacity);
    return alpha | (port_drawer_edge_outline_alpha(alpha) << 8);
}

void cc_color_channels(int out[6], int color) {
    for (int i=0; port_drawer_color_has_channel(i); ++i) {
        *out++ = port_drawer_color_progress(color,i);
        *out++ = port_drawer_color_track_tint(i);
    }
}

// Decide once after Android's gesture slop. Reject outward or perpendicular
// starts so a normal page turn or search keeps its original DOWN event.
int cc_direction(int side, float dx, float dy, int slop) {
    if (!isfinite(dx) || !isfinite(dy)) return -1;
    float x = fabsf(dx), y = fabsf(dy);
    if ((x <= 11 && y <= 11) || dx * dx + dy * dy <= (float)slop * slop) return 0;
    if (y > x) return ((side == CC_TOP && dy > 0) || (side == CC_BOTTOM && dy < 0)) ? 1 : -1;
    return ((side == CC_LEFT && dx > 0) || (side == CC_RIGHT && dx < 0)) ? 1 : -1;
}

static constexpr int sides[] = {CC_LEFT, CC_TOP, CC_BOTTOM, CC_RIGHT};

struct cc_diagrams cc_diagrams(float d) {
    struct cc_diagrams plan = {
        .outer_x=port_control_diagram_outer_rx(d), .outer_y=port_control_diagram_outer_ry(d), .left=port_control_diagram_left(d), .top=port_control_diagram_top(d),
        .right=port_control_diagram_right(d), .bottom=port_control_diagram_bottom(d), .inner_x=port_control_diagram_inner_rx(d), .inner_y=port_control_diagram_inner_ry(d)
    };
    for (int i=0; i<4; ++i) {
        int side = sides[i];
        float x = port_control_diagram_grip_x(side), y = port_control_diagram_grip_y(side);
        plan.grip[i].left = port_control_diagram_grip_left(x,d);
        plan.grip[i].top = port_control_diagram_grip_top(y,d);
        plan.grip[i].right = port_control_diagram_grip_right(x,side,d);
        plan.grip[i].bottom = port_control_diagram_grip_bottom(y,side,d);
        plan.grip[i].rx = port_control_diagram_grip_rx(d);
        plan.grip[i].ry = port_control_diagram_grip_ry(d);
    }
    return plan;
}

void cc_diagram_words(int out[CC_DIAGRAM_WORDS], float density, bool dark) {
    struct cc_diagrams p=cc_diagrams(density);
    int w=ga_dp(40,density), h=ga_dp(72,density);
    out[0]=dark ? 0xff48484a : 0xffc7c7cc;
    out[1]=dark ? 0xff19191c : 0xfff2f2f7;
    out[2]=dark ? 0xff0a84ff : 0xff007aff;
    out[3]=dark ? 0xffffffff : 0xff000000;
    out[4]=w;
    out[5]=h;
    memcpy(out+6,sides,sizeof sides);
    float frames[]={0,0,w,h,p.outer_x,p.outer_y,
                    p.left,p.top,w-p.right,h-p.bottom,p.inner_x,p.inner_y};
    static_assert(sizeof frames+sizeof p.grip==(CC_DIAGRAM_WORDS-10)*sizeof *out);
    memcpy(out+10,frames,sizeof frames);
    memcpy(out+22,p.grip,sizeof p.grip);
}
