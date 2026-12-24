// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
struct area {
    uint8_t *base;
    size_t len, used;
};
struct area area_new(size_t bytes, bool prefault);
void area_free(struct area *a);
// Dirty storage for short-lived optics. Initialize every byte before reading.
struct area scratch_new(size_t bytes);
// For filters which will write the entire area, including both blur axes.
struct area scratch_dense(size_t bytes);
void scratch_free(struct area *a);
// End of a scene batch. Discard cold pages, retaining the address range.
void scratch_idle(void);
void scratch_trim(void);
void *take(struct area *a, size_t bytes);
typedef void raster_fn(void *, int, int);
void raster_compute(raster_fn *f, void *ctx, int rows, size_t bytes);
void start_tiles(void);
void stop_tiles(void);
