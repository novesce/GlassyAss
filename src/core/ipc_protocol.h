// SPDX-License-Identifier: GPL-3.0-only
// Frozen Binary IPC, SPSC Ring Buffer, SoA Catalog, Atlas Cache, and Persistence Schemas.
// Shared across src/core, src/simd, src/gfx, src/input, src/legacy, and shim/.
#pragma once

#include "tuned_params.h"
#include <stdalign.h>
#include <stdbool.h>
#include <stdint.h>

#if defined(__GNUC__) && !defined(__clang__) && __STDC_VERSION__ >= 202311L
#define GA_NODISCARD [[nodiscard]]
#define GA_UNSEQUENCED [[unsequenced]]
#define GA_REPRODUCIBLE [[reproducible]]
#else
#define GA_NODISCARD
#define GA_UNSEQUENCED
#define GA_REPRODUCIBLE
#endif

// GNU23 extensions (-std=gnu23): branch prediction & type-generic statement-expression clamp
#if defined(__GNUC__)
#define GA_LIKELY(x)   __builtin_expect(!!(x), 1)
#define GA_UNLIKELY(x) __builtin_expect(!!(x), 0)
#define GA_CLAMP(val, lo, hi) ({ \
    typeof(val) _ga_v = (val); \
    typeof(lo)  _ga_lo = (lo); \
    typeof(hi)  _ga_hi = (hi); \
    _ga_v < _ga_lo ? _ga_lo : (_ga_v > _ga_hi ? _ga_hi : _ga_v); \
})
#else
#define GA_LIKELY(x)   (x)
#define GA_UNLIKELY(x) (x)
#endif

// ---------------------------------------------------------------------------
// 1. Frozen Binary IPC Protocol (C23 <-> minimal zero-logic OS Bridge)
// Zero JNI calls on render/scroll/input hot paths. All OS-boundary messages
// flow through a single pre-allocated direct ByteBuffer containing two
// cache-line aligned SPSC rings:
//   - os_to_c23_ring: package scans, icon batches, widget frames, media meta,
//                     insets/cutouts, battery/thermal/low-ram, auth results,
//                     weather HTTP responses, MediaStore photo batches, intents.
//   - c23_to_os_ring: launch activity, bind/configure widget, request icon batch,
//                     torch/brightness/volume/wifi/sync/media-key, IME toggle,
//                     biometric auth prompt, open URL/QR/settings, update install.
// ---------------------------------------------------------------------------
enum {
    GA_IPC_MAGIC            = 0x47414950u, // "GAIP"
    GA_IPC_VERSION          = 1u,
    GA_IPC_RING_CAP         = TUNED_RINGBUF_CAPACITY,
    GA_IPC_PAYLOAD_BYTES    = 256u,
    GA_IPC_BULK_BYTES       = (4u * 1024u * 1024u), // 4 MiB shared icon/photo/catalog bulk staging
    GA_MAX_APPS             = 2048u,
    GA_MAX_FOLDERS          = 128u,
    GA_MAX_FOLDER_ITEMS     = 64u,
    GA_MAX_DOCK_PINS        = 6u,
    GA_MAX_SHORTCUTS        = 8u,
    GA_MAX_LABEL_BYTES      = 96u,
    GA_MAX_COMPONENT_BYTES  = 192u,
    GA_MAX_WEATHER_CITIES   = 8u,
    GA_MAX_LOOK_DRAFTS      = 8u,
    GA_MAX_CUSTOM_TEXTURES  = 8u,
    GA_MAX_CC_SHORTCUTS     = 12u,
};

enum ga_ipc_msg_type : uint16_t {
    GA_MSG_NOP                  = 0,
    // OS -> C23
    GA_MSG_CATALOG_BATCH        = 1,  // Bulk offset/count of ga_app_wire_record
    GA_MSG_ICON_BATCH           = 2,  // Bulk offset/count of ga_icon_wire_record (RGBA or AHB id)
    GA_MSG_PACKAGE_CHANGED      = 3,  // Package added/removed/changed/external media
    GA_MSG_INSETS_CHANGED       = 4,  // System bars + display cutout + IME height
    GA_MSG_DEVICE_STATE         = 5,  // RAM, lowRam, heapClass, thermal, powerSave, darkMode, animScales
    GA_MSG_WIDGET_FRAME         = 6,  // Hosted AppWidget surface/bitmap update for slot 0/1
    GA_MSG_MEDIA_SESSION        = 7,  // Active NotificationListener media title/artist/state/pos/dur
    GA_MSG_SHORTCUT_BATCH       = 8,  // LauncherApps dynamic/static shortcuts for an app
    GA_MSG_BADGE_UPDATE         = 9,  // Notification badge counts / work-profile status
    GA_MSG_AUTH_RESULT          = 10, // Biometric/Keyguard App Lock authorization result
    GA_MSG_GALLERY_BATCH        = 11, // MediaStore photo list batch
    GA_MSG_WEATHER_RESPONSE     = 12, // Open-Meteo geocoding or forecast JSON/parsed payload
    GA_MSG_UPDATE_STATUS        = 13, // Self-updater manifest/download/verify status
    GA_MSG_WALLPAPER_PIXELS     = 14, // User/system wallpaper RGBA buffer
    GA_MSG_ACCESSIBILITY_ACTION = 15, // Accessibility focus/click/scroll / Recents hook
    GA_MSG_INTENT_HOME_NEW      = 16, // onNewIntent(HOME) reset signal
    GA_MSG_LEGACY_PREFS_IMPORT  = 17, // Migrated legacy SharedPreferences blob
    GA_MSG_FONT_DATA            = 18, // Bulk TTF font bytes (flags: 0=FreeSans Regular, 1=FreeSans Bold)
    GA_MSG_DEFAULT_HANDLERS     = 19, // Default dial/sms/web/email packages (4 x 64B strings)
    GA_MSG_KEY_INPUT            = 20, // Soft/hardware keyboard text or key event

    // C23 -> OS
    GA_CMD_SCAN_APPS            = 100, // Request full PackageManager/LauncherApps batch
    GA_CMD_FETCH_ICONS          = 101, // Request up to TUNED_STAGING_BATCH_THRESH icons
    GA_CMD_LAUNCH_APP           = 102, // Launch component + optional launch-zoom rect + work profile
    GA_CMD_LAUNCH_SHORTCUT      = 103, // Launch LauncherApps shortcut
    GA_CMD_UNINSTALL_APP        = 104, // Request package delete
    GA_CMD_APP_INFO             = 105, // Open Android App Info
    GA_CMD_SET_DEFAULT_HOME     = 106, // Trigger RoleManager / HOME chooser
    GA_CMD_BIND_WIDGET          = 107, // Start AppWidgetHost pick/bind/configure for slot 0/1
    GA_CMD_REMOVE_WIDGET        = 108, // Release AppWidgetHost binding
    GA_CMD_RESIZE_WIDGET        = 109, // Notify AppWidgetHostView of new dp bounds
    GA_CMD_TOGGLE_TORCH         = 110, // CameraManager torch mode
    GA_CMD_SET_BRIGHTNESS       = 111, // Local or Settings.System brightness
    GA_CMD_SET_VOLUME           = 112, // AudioManager stream volume
    GA_CMD_SET_SILENT           = 113, // Ringer mode
    GA_CMD_SET_ROTATION         = 114, // Settings.System accelerometer_rotation
    GA_CMD_SET_TIMEOUT          = 115, // Settings.System screen_off_timeout
    GA_CMD_MEDIA_KEY            = 116, // Play/Pause/Next/Prev
    GA_CMD_OPEN_SETTINGS        = 117, // Open Android system settings (wifi/bt/battery/notif/overlay/etc)
    GA_CMD_SCAN_QR              = 118, // Launch installed QR scanner intent
    GA_CMD_REQUEST_AUTH         = 119, // Request BiometricPrompt/Keyguard for App Lock
    GA_CMD_SET_IME              = 120, // Show/hide soft keyboard
    GA_CMD_QUERY_GALLERY        = 121, // Request MediaStore query / photo access
    GA_CMD_FETCH_WEATHER        = 122, // Request Open-Meteo geocode or forecast fetch
    GA_CMD_CHECK_UPDATE         = 123, // Check/download/install sideload update APK
    GA_CMD_PICK_IMAGE           = 124, // Open document picker (wallpaper / photo widget / texture / CC bg)
    GA_CMD_IMPORT_ICON_PACK     = 125, // Open picker for WhiteSur/custom/local icon pack ZIP/APK
    GA_CMD_A11Y_ANNOUNCE        = 126, // Accessibility announcement / node bounds sync
    GA_CMD_FETCH_ICON_SPEC      = 127, // Request single/batch icon decode by spec ("ws:...", "ws-live:...", "pkg/cls")
};

struct ga_ipc_slot {
    alignas(64) uint16_t type;
    uint16_t flags;
    uint32_t seq;
    uint32_t bulk_offset;
    uint32_t bulk_length;
    uint8_t  payload[GA_IPC_PAYLOAD_BYTES];
};
_Static_assert(sizeof(struct ga_ipc_slot) % 64 == 0, "ga_ipc_slot must be 64B aligned");

struct ga_app_wire_record {
    alignas(64) uint64_t app_id;         // 64-bit FNV1a/SipHash of component + user_serial
    uint64_t revision;       // versionCode + lastUpdateTime hash
    uint32_t user_serial;    // 0 = personal, >0 = work profile
    uint32_t flags;          // bit0=system, bit1=game, bit2=work_profile, bit3=mini_app, bit4=exported
    uint32_t category;       // Android ApplicationInfo.category or -1
    uint32_t badge_count;    // Notification badge dot/count
    int64_t  install_time;   // Unix ms
    char     component[GA_MAX_COMPONENT_BYTES];
    char     label[GA_MAX_LABEL_BYTES];
};

struct ga_icon_wire_record {
    alignas(64) uint64_t app_id;
    uint64_t revision;
    uint32_t width;
    uint32_t height;
    uint32_t stride;
    uint32_t format;         // 0=RGBA8888, 1=ASTC4x4, 2=ASTC6x6, 3=ASTC8x8, 4=ETC2, 5=AHB_HANDLE
    uint32_t pixel_offset;   // Offset into bulk staging buffer
    uint32_t pixel_bytes;
};

struct ga_insets_payload {
    int32_t width, height;
    int32_t top, bottom, left, right;
    int32_t cutout_top, cutout_bottom, cutout_left, cutout_right;
    int32_t ime_bottom;
    float   density;
    int32_t smallest_dp;
    uint32_t flags;          // bit0=rtl, bit1=tablet, bit2=large_tablet, bit3=folded_out, bit4=dark
};

struct ga_device_state_payload {
    uint64_t total_ram_bytes;
    uint64_t free_ram_bytes;
    int32_t  api_level;
    int32_t  heap_class_mb;
    int32_t  cpu_count;
    int32_t  battery_pct;
    float    animator_scale;
    float    transition_scale;
    uint32_t flags; // bit0=low_ram, bit1=power_save, bit2=thermal_hot, bit3=wifi, bit4=bt, bit5=sync, bit6=torch, bit7=auto_rotate, bit8=silent, bit9=has_overlay, bit10=has_write_settings, bit11=has_notif_access
};

// ---------------------------------------------------------------------------
// 2. Frozen Atlas Cache Header & Disk Persistence Magic
// ---------------------------------------------------------------------------
enum {
    GA_ATLAS_MAGIC          = 0x47414154u, // "GAAT"
    GA_ATLAS_VERSION        = 1u,
    GA_PERSIST_MAGIC        = 0x47415053u, // "GAPS"
    GA_PERSIST_VERSION      = 2u,
};

enum ga_tex_format : uint32_t {
    GA_TEX_RGBA8888 = 0,
    GA_TEX_ASTC_4x4 = 1,
    GA_TEX_ASTC_6x6 = 2,
    GA_TEX_ASTC_8x8 = 3,
    GA_TEX_ETC2_RGBA = 4,
};

struct ga_atlas_header {
    alignas(64) uint32_t magic;
    uint32_t version;
    uint32_t width;
    uint32_t height;
    uint32_t format;        // enum ga_tex_format
    uint32_t entry_count;
    uint64_t context_hash;
    uint64_t checksum;
    uint32_t reserved[6];
};
_Static_assert(sizeof(struct ga_atlas_header) == 64, "ga_atlas_header must be 64B");

struct ga_atlas_entry {
    uint64_t key_id;
    uint64_t revision;
    uint16_t x, y, w, h;
    uint16_t pad_l, pad_t, pad_r, pad_b;
    uint32_t flags;         // bit0=filled, bit1=adaptive_crop, bit2=whitesur, bit3=custom_pack
    uint32_t reserved;
};
_Static_assert(sizeof(struct ga_atlas_entry) == 40, "ga_atlas_entry must be 40B");

// ---------------------------------------------------------------------------
// 3. Shared Memory Header placed at byte 0 of the single IPC ByteBuffer
// ---------------------------------------------------------------------------
struct ga_ipc_shm_header {
    alignas(64) uint32_t magic;
    uint32_t version;
    uint32_t ring_capacity;
    uint32_t bulk_capacity;
    // Cache-line isolated producer/consumer indices (accessed with C11/C23 atomics)
    alignas(64) _Atomic uint32_t os_head;
    alignas(64) _Atomic uint32_t os_tail;
    alignas(64) _Atomic uint32_t c23_head;
    alignas(64) _Atomic uint32_t c23_tail;
    alignas(64) _Atomic uint32_t hot_path_active;
    alignas(64) _Atomic uint64_t hot_path_jni_violations;
    alignas(64) _Atomic uint64_t hot_path_alloc_violations;
};
