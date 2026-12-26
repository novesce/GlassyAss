// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ICON_CACHE_FILE "launcher-icons.bin"
#define ICON_CACHE_LIMIT (40u * 1024u * 1024u)
#define ICON_CACHE_ENTRIES 4096u

struct icon_cache;
struct icon_key {
    uint64_t activity, revision;
};

// Disjoint namespaces even when an activity and a shortcut hash identically.
static inline struct icon_key icon_cache_key(uint64_t id, uint64_t revision, bool shortcut) {
    const uint64_t domain = UINT64_C(1) << 63;
    return (struct icon_key){(id & ~domain) | (shortcut ? domain : 0), revision};
}

// One owner, one scan. Missing entries are normal. No retained caller buffers.
uint64_t icon_cache_hash(const void *data, size_t size, uint64_t seed);
struct icon_cache *icon_cache_open(const char *directory, unsigned edge, uint64_t context);
// Limits new pixel copies for this scan, independently of the on-disk capacity.
struct icon_cache *icon_cache_open_bounded(const char *directory, unsigned edge, uint64_t context,
                                          size_t staging_bytes);
unsigned icon_cache_edge(const struct icon_cache *cache);
// Directory-only probe for destination planning. A reused bitmap still
// requires a verified hit, including the original integrity check.
bool icon_cache_match(struct icon_cache *cache, struct icon_key key, bool verify);
bool icon_cache_get(struct icon_cache *cache, struct icon_key key, void *rgba, size_t stride);
bool icon_cache_put(struct icon_cache *cache, struct icon_key key, const void *rgba, size_t stride);
// Private worker adapter. Keep an immutable Android bitmap instead of a
// second plane. On success the cache owns the reference until release.
// Use a single provider per scan, without mixing in copying puts.
struct icon_provider {
    void *context;
    bool (*copy)(void *context, void *image, unsigned edge, void *rgba, size_t stride);
    void (*release)(void *context, void *image);
};
bool icon_cache_defer(struct icon_cache *cache, struct icon_key key, void *image,
                      struct icon_provider provider);
// Closes even on error. An unchanged scan succeeds without writing.
bool icon_cache_close(struct icon_cache *cache);
void icon_cache_discard(struct icon_cache *cache);

// Reuse the five metadata words per row after hashing. Keep each eligible
// row's absolute tile index (or -1) across all reads of the same batch.
// The suffix contains a count, then reuse (row, clear mask) pairs or hit rows.
enum { ICON_BATCH = 12, ICON_SELECTION = 1 + 3 * ICON_BATCH };
int icon_cache_select(int32_t *out, int count, int offset, int eligible, int plan);
int icon_cache_hits(int32_t *out, int requested, int hits, int capacity);
