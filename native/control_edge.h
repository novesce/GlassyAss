// SPDX-License-Identifier: GPL-3.0-only
#pragma once
enum cc_side { CC_TOP = 1, CC_BOTTOM, CC_LEFT, CC_RIGHT };
enum cc_edge_field { EDGE_X, EDGE_Y, EDGE_W, EDGE_H, EDGE_HIT_W, EDGE_HIT_H,
                     EDGE_RADIUS, EDGE_HIT_X, EDGE_HIT_Y, EDGE_SIZE };
void cc_edge(int *box, int width, int height, int side, int thickness, int length, int offset,
             int seven_dp);
void cc_limit_overlay(int *box, int side, int depth);
int cc_direction(int side, float dx, float dy, int slop);
int cc_alpha(int percent);
// Absolute Canvas bounds, radius, then the hit Rect. Return both paint alphas.
int cc_edge_frame(int out[EDGE_SIZE], int left, int top, int w, int h, int side,
                  int thickness, int length, int offset, int dp, int opacity, int depth);
void cc_color_channels(int out[6], int color);

// Two shared frames followed by the four grips in display order.
struct cc_diagrams {
    float outer_x, outer_y, left, top, right, bottom, inner_x, inner_y;
    struct { float left, top, right, bottom, rx, ry; } grip[4];
};
struct cc_diagrams cc_diagrams(float density);

// Four palette words, two rounded pixel dimensions, four sides, then
// six complete round rectangles (outer, inset and four grips).
enum { CC_DIAGRAM_WORDS = 10 + 6*6 };
void cc_diagram_words(int out[CC_DIAGRAM_WORDS], float density, bool dark);
