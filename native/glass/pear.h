// SPDX-License-Identifier: GPL-3.0-only
#ifndef PEAR_NATIVE_H
#define PEAR_NATIVE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
struct lens {
    float cx, cy, hw, hh, corner, depth, intensity, opacity;
};
_Static_assert(sizeof(struct lens) == 32, "glass lens layout");
#endif
