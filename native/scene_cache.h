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

// Rows above this offset can be sampled from the unchanged wallpaper.
// Keep the complete texture when the proof fails or savings are small.
unsigned scene_shared_rows(struct scene_plane bg, struct scene_plane glass, unsigned crop_top);

// Returns width, wallpaper height and glass height. Recheck the key before use.
bool scene_hint(const char *directory, int32_t *key, size_t count, int32_t size[3]);
// Both planes are packed RGBA_8888. Glass can contain only the unshared tail.
// A failed load leaves both buffers untouched.
bool scene_cache(const char *directory, const int32_t *key, size_t count,
                 struct scene_plane bg, struct scene_plane glass, bool store);
