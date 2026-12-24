// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define SCENE_CACHE_FILE "launcher-scene.bin"
#define SCENE_CACHE_KEYS 64u
#define SCENE_CACHE_PIXELS 1300000u

struct scene_plane {
    void *pixels;
    uint32_t width, height;
    size_t stride, capacity; // bytes
};

// A layout hint for speculative reads. The live key must match before use.
bool scene_hint(const char *directory, int32_t *key, size_t count, int32_t size[2]);
// Both planes use the packed RGBA_8888 layout required by Home.bake.
// A failed load leaves both buffers untouched.
bool scene_cache(const char *directory, const int32_t *key, size_t count,
                 struct scene_plane bg, struct scene_plane glass, bool store);
