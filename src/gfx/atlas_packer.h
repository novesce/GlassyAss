// SPDX-License-Identifier: GPL-3.0-only
// Pure C23 Texture Atlas Packer (Guillotine/Shelf + ASTC/ETC2/RGBA8 Encoders +
// Staging Batch Queue + Mmap Disk Cache + Native Bitmap/SDF Glyph Rasterizer).
#pragma once

#include "../core/ipc_protocol.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    GA_ATLAS_MAX_ENTRIES        = 4096u,
    GA_ATLAS_HASH_CAP           = 8192u, // Power of 2, > 2x max entries
    GA_ATLAS_MAX_FREE_RECTS     = 2048u,
    GA_ATLAS_STAGING_CAP        = 64u,
    GA_ATLAS_GLYPH_KEY_TAG      = 0x474C5950u, // Namespace tag for glyphs
};

struct ga_atlas_rect {
    uint16_t x;
    uint16_t y;
    uint16_t w;
    uint16_t h;
};

struct ga_atlas_dirty_rect {
    uint64_t key_id;
    uint16_t x;
    uint16_t y;
    uint16_t w;
    uint16_t h;
    uint32_t format;
    uint32_t byte_offset;
    uint32_t byte_len;
};

typedef bool (*ga_atlas_upload_fn)(void *ctx,
                                   const struct ga_atlas_dirty_rect *rects,
                                   uint32_t count,
                                   const uint8_t *tex_bytes);

struct ga_atlas_staging {
    struct ga_atlas_dirty_rect items[GA_ATLAS_STAGING_CAP];
    uint32_t count;
    uint32_t threshold; // Defaults to TUNED_STAGING_BATCH_THRESH
    uint64_t total_flushes;
    uint64_t total_uploaded_rects;
};

struct ga_atlas_packer {
    struct ga_atlas_header header;
    uint32_t dim;               // Width == Height (default TUNED_ATLAS_DIM)
    uint32_t block_w;
    uint32_t block_h;
    uint32_t bytes_per_block;   // 16 for ASTC/ETC2, 4 for RGBA8888
    uint32_t tex_row_bytes;
    uint32_t tex_total_bytes;

    // Backing buffers (allocated once at init or mmapped from disk cache; zero hot-path allocs)
    uint8_t *tex_data;          // Compressed or RGBA8888 GPU-uploadable buffer
    uint8_t *rgba_shadow;       // Optional RGBA8888 shadow for software fallback sampling
    bool     tex_mmapped;
    size_t   mmap_size;
    void    *mmap_base;

    // Entry pool + open-addressing hash table + LRU touch stamps
    struct ga_atlas_entry entries[GA_ATLAS_MAX_ENTRIES];
    uint32_t              entry_last_used[GA_ATLAS_MAX_ENTRIES];
    uint32_t              hash_slots[GA_ATLAS_HASH_CAP]; // 0 = empty, index+1 otherwise
    uint32_t              entry_count;
    uint32_t              use_clock;
    uint32_t              evictions;

    // Guillotine free rectangle list + shelf fallback cursor
    struct ga_atlas_rect  free_rects[GA_ATLAS_MAX_FREE_RECTS];
    uint32_t              free_count;
    uint16_t              shelf_x;
    uint16_t              shelf_y;
    uint16_t              shelf_h;

    // Staging batch upload queue
    struct ga_atlas_staging staging;
};

// Lifecycle (cold-path allocation only at init/destroy)
GA_NODISCARD bool ga_atlas_init(struct ga_atlas_packer *atlas,
                                uint32_t dim,
                                enum ga_tex_format format,
                                uint64_t context_hash,
                                bool keep_rgba_shadow);
void ga_atlas_destroy(struct ga_atlas_packer *atlas);
void ga_atlas_reset(struct ga_atlas_packer *atlas);

// Lookup & packing (zero allocations on hot path)
GA_NODISCARD const struct ga_atlas_entry *ga_atlas_find(struct ga_atlas_packer *atlas,
                                                        uint64_t key_id);

GA_NODISCARD bool ga_atlas_insert_rgba(struct ga_atlas_packer *atlas,
                                       uint64_t key_id,
                                       uint64_t revision,
                                       const uint8_t *rgba,
                                       uint16_t w,
                                       uint16_t h,
                                       uint32_t flags,
                                       struct ga_atlas_entry *out_entry);

// Flush staging queue when count >= threshold or force == true
GA_NODISCARD uint32_t ga_atlas_flush_staging(struct ga_atlas_packer *atlas,
                                             bool force,
                                             ga_atlas_upload_fn upload_cb,
                                             void *upload_ctx);

// Normalized UV helper
void ga_atlas_entry_uv(const struct ga_atlas_packer *atlas,
                       const struct ga_atlas_entry *entry,
                       float out_uv[4]);

// Disk cache persistence & mmap loader (MADV_WILLNEED / MADV_DONTNEED)
GA_NODISCARD bool ga_atlas_save_cache(struct ga_atlas_packer *atlas, const char *path);
GA_NODISCARD bool ga_atlas_load_cache_mmap(struct ga_atlas_packer *atlas,
                                           const char *path,
                                           uint64_t expected_context_hash,
                                           bool keep_rgba_shadow);
void ga_atlas_advise_cache(const struct ga_atlas_packer *atlas, bool will_need);

// Pure C23 Block Texture Encoders & Decoders (for GPU upload & verification)
void ga_encode_astc_block(const uint8_t *rgba,
                          uint32_t stride_bytes,
                          uint32_t img_w,
                          uint32_t img_h,
                          uint32_t bx,
                          uint32_t by,
                          uint32_t block_w,
                          uint32_t block_h,
                          uint8_t out_block[16]);

void ga_decode_astc_block(const uint8_t block[16],
                          uint32_t block_w,
                          uint32_t block_h,
                          uint8_t *out_rgba,
                          uint32_t out_stride_bytes);

void ga_encode_etc2_rgba_block(const uint8_t *rgba,
                               uint32_t stride_bytes,
                               uint32_t img_w,
                               uint32_t img_h,
                               uint32_t bx,
                               uint32_t by,
                               uint8_t out_block[16]);

void ga_decode_etc2_rgba_block(const uint8_t block[16],
                               uint8_t out_rgba[4 * 4 * 4]);

// Format metadata helpers
void ga_tex_format_block_dim(enum ga_tex_format fmt,
                             uint32_t *out_bw,
                             uint32_t *out_bh,
                             uint32_t *out_bpb);

GA_NODISCARD uint64_t ga_atlas_fnv1a64(const void *data, size_t len) GA_REPRODUCIBLE;

// Native Embedded 8x16 / 16x24 Bitmap & Smooth SDF Glyph Rasterizer
GA_NODISCARD uint64_t ga_glyph_key(uint32_t codepoint, uint8_t size_bucket) GA_UNSEQUENCED;

// Rasterizes a single glyph into an RGBA8888 alpha mask (white RGB + alpha).
// out_w and out_h are written; buf must hold at least out_w * out_h * 4 bytes (max 16*24*4 = 1536).
void ga_glyph_rasterize(uint32_t codepoint,
                        uint8_t size_bucket, // 0 = 8x16, 1 = 16x24
                        uint8_t *out_rgba,
                        uint16_t *out_w,
                        uint16_t *out_h);

// Packs glyph into atlas if absent and returns entry.
GA_NODISCARD const struct ga_atlas_entry *ga_atlas_get_glyph(struct ga_atlas_packer *atlas,
                                                             uint32_t codepoint,
                                                             uint8_t size_bucket);

// Direct bitmap row lookup for software text rasterizer (returns 8-bit row mask for 8x8 base glyph)
GA_NODISCARD uint8_t ga_font8x8_row(uint32_t codepoint, uint32_t row) GA_UNSEQUENCED;
