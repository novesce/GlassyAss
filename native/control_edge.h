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
