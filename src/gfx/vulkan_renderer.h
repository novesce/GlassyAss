// SPDX-License-Identifier: GPL-3.0-only
// Pure C23 Vulkan 1.1+ Renderer (dlopen/vkGetInstanceProcAddr, Zero Hard Link Dependency)
// + Complete Software Framebuffer Fallback (ANativeWindow_lock & Host RGBA8888).
#pragma once

#include "../core/ipc_protocol.h"
#include "atlas_packer.h"
#include "ui_renderer.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum ga_gfx_backend : uint8_t {
    GA_GFX_NONE     = 0,
    GA_GFX_VULKAN   = 1,
    GA_GFX_SOFTWARE = 2,
};

// Surface transform bits matching VkSurfaceTransformFlagBitsKHR
enum ga_surface_transform : uint32_t {
    GA_TRANSFORM_IDENTITY_BIT                  = 0x00000001u,
    GA_TRANSFORM_ROTATE_90_BIT                 = 0x00000002u,
    GA_TRANSFORM_ROTATE_180_BIT                = 0x00000004u,
    GA_TRANSFORM_ROTATE_270_BIT                = 0x00000008u,
    GA_TRANSFORM_HORIZONTAL_MIRROR_BIT         = 0x00000010u,
    GA_TRANSFORM_HORIZONTAL_MIRROR_ROT_90_BIT  = 0x00000020u,
    GA_TRANSFORM_HORIZONTAL_MIRROR_ROT_180_BIT = 0x00000040u,
    GA_TRANSFORM_HORIZONTAL_MIRROR_ROT_270_BIT = 0x00000080u,
};

struct ga_vk_caps {
    char     device_name[256];
    uint32_t vendor_id;
    uint32_t device_id;
    uint32_t api_version;
    uint32_t device_type; // Matches VkPhysicalDeviceType
    bool     is_software_gpu;
    bool     has_astc_ldr;
    bool     has_etc2;
    bool     has_push_descriptor;
    bool     has_descriptor_indexing;
    bool     has_descriptor_heap;
    bool     has_ahb_external_memory;
    uint32_t max_image_dim_2d;
};

struct ga_vk_ahb_image {
    uint64_t image_handle;
    uint64_t memory_handle;
    uint64_t view_handle;
    uint32_t width;
    uint32_t height;
    uint32_t format;
    bool     valid;
};

struct ga_gfx_renderer {
    enum ga_gfx_backend backend;
    struct ga_vk_caps   caps;

    uint32_t width;
    uint32_t height;
    uint32_t pre_transform;
    float    pre_transform_mat2[4]; // Column-major 2x2 rotation matrix for shaders

    // Swapchain / frame-in-flight tracking
    uint32_t swapchain_image_count;
    uint32_t frame_index;
    uint32_t acquired_image_idx;
    bool     swapchain_needs_recreate;
    bool     surface_valid;
    uint64_t frame_counter;
    uint64_t swapchain_recreations;

    // Cache directory for VkPipelineCache persistence
    char     cache_dir[256];
    bool     pipeline_cache_loaded;

    // Opaque native window (ANativeWindow* on Android, nullptr on host)
    void    *native_window;

    // Pre-allocated zero-hot-path-alloc staging ring buffers
    struct ga_draw_quad *staged_quads[TUNED_SWAPCHAIN_IMAGES];
    uint32_t             staged_count[TUNED_SWAPCHAIN_IMAGES];

    // Software fallback backbuffer (resized only on resize, never per-frame)
    uint32_t *sw_framebuffer;
    uint32_t  sw_fb_cap_pixels;

    // Opaque Vulkan state (allocated once at init on Android; nullptr on host)
    void    *vk_state;
};

// Capability & Pre-Transform Helpers (pure C23, testable on host)
GA_NODISCARD bool ga_gfx_is_software_device_name(const char *name) GA_REPRODUCIBLE;
GA_NODISCARD enum ga_tex_format ga_gfx_choose_atlas_format(const struct ga_vk_caps *caps) GA_REPRODUCIBLE;
void ga_vk_pretransform_matrix(uint32_t transform_bit, float out_mat2[4]);

// Lifecycle (cold-path only)
GA_NODISCARD bool ga_gfx_init(struct ga_gfx_renderer *r,
                              void *native_window,
                              uint32_t width,
                              uint32_t height,
                              const char *cache_dir,
                              bool force_software);
void ga_gfx_destroy(struct ga_gfx_renderer *r);

// Window / rotation / foldable resize & teardown hooks
GA_NODISCARD bool ga_gfx_on_window_resized(struct ga_gfx_renderer *r,
                                           uint32_t width,
                                           uint32_t height);
void ga_gfx_on_window_destroyed(struct ga_gfx_renderer *r);
GA_NODISCARD bool ga_gfx_on_window_created(struct ga_gfx_renderer *r,
                                           void *native_window,
                                           uint32_t width,
                                           uint32_t height);

// Pipeline cache persistence (atomic write on pause/shutdown)
GA_NODISCARD bool ga_gfx_save_pipeline_cache(struct ga_gfx_renderer *r);

// Zero-copy AHardwareBuffer import (Android API 26+, safe false return on host/software)
GA_NODISCARD bool ga_vk_import_ahb(struct ga_gfx_renderer *r,
                                   void *ahb_ptr,
                                   struct ga_vk_ahb_image *out_img);
void ga_vk_release_ahb(struct ga_gfx_renderer *r, struct ga_vk_ahb_image *img);

// Hot-Path Frame Submission (ZERO malloc/free, ZERO JNI)
GA_NODISCARD bool ga_gfx_begin_frame(struct ga_gfx_renderer *r);
void ga_gfx_submit_quads(struct ga_gfx_renderer *r,
                         const struct ga_draw_list *list,
                         const struct ga_atlas_packer *atlas);
GA_NODISCARD bool ga_gfx_end_frame(struct ga_gfx_renderer *r,
                                   const struct ga_draw_list *list,
                                   const struct ga_atlas_packer *atlas);

// Present a pre-rendered RGBA8888 framebuffer directly via Vulkan swapchain or ANativeWindow_lock (ZERO allocs).
GA_NODISCARD bool ga_gfx_present_pixels(struct ga_gfx_renderer *r,
                                        const uint32_t *src_rgba,
                                        uint32_t width,
                                        uint32_t height);

// Complete Deterministic Software Framebuffer Rasterizer (RGBA8888)
// Used on software fallback devices AND host unit tests. Zero allocations!
void ga_gfx_render_sw(uint32_t *dst_rgba,
                      uint32_t width,
                      uint32_t height,
                      uint32_t stride_pixels,
                      const struct ga_draw_list *list,
                      const struct ga_atlas_packer *atlas);
