// SPDX-License-Identifier: GPL-3.0-only
// Comprehensive Unit & Integration Test Suite for Pure C23 Core Engine.
#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#include "../src/core/arena.h"
#include "../src/core/atrace.h"
#include "../src/core/catalog_soa.h"
#include "../src/core/fuzzy_search.h"
#include "../src/core/launcher_state.h"
#include "../src/core/persistence.h"
#include "../src/core/physics.h"
#include "../src/core/ringbuf.h"
#include "../src/simd/simd_dispatch.h"

#include <assert.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

// ---------------------------------------------------------------------------
// 1. Arena, Slab Pool, & Hot-Path Guard Tests
// ---------------------------------------------------------------------------
static void test_arena_and_slab(void) {
    struct ga_arena arena;
    assert(ga_arena_init(&arena, TUNED_ARENA_SLAB_BYTES));
    assert(ga_arena_used(&arena) == 0u);
    assert(ga_arena_remaining(&arena) >= TUNED_ARENA_SLAB_BYTES);

    void *p1 = ga_arena_alloc_aligned64(&arena, 100u);
    void *p2 = ga_arena_alloc_aligned64(&arena, 250u);
    assert(p1 != nullptr && p2 != nullptr);
    assert(((uintptr_t)p1 & 63u) == 0u);
    assert(((uintptr_t)p2 & 63u) == 0u);
    memset(p1, 0xAB, 100u);
    memset(p2, 0xCD, 250u);

    void *zeroed = ga_arena_calloc(&arena, 32u, sizeof(uint64_t), 64u);
    assert(zeroed != nullptr);
    for (int i = 0; i < 32; ++i) {
        assert(((uint64_t *)zeroed)[i] == 0u);
    }

    ga_arena_reset(&arena);
    assert(ga_arena_used(&arena) == 0u);
    ga_arena_trim(&arena);
    assert(arena.trimmed);
    ga_arena_activate(&arena);
    assert(!arena.trimmed);
    ga_arena_destroy(&arena);

    // Slab pool O(1) alloc/free/reuse
    struct ga_slab_pool pool;
    assert(ga_slab_pool_init(&pool, 128u, 64u, TUNED_ARENA_SLAB_BYTES));
    uint32_t cap = ga_slab_capacity(&pool);
    assert(cap > 1000u);
    void *items[128];
    for (uint32_t i = 0u; i < 128u; ++i) {
        items[i] = ga_slab_alloc(&pool);
        assert(items[i] != nullptr);
        assert(((uintptr_t)items[i] & 63u) == 0u);
        memset(items[i], (int)(i & 0xFFu), 128u);
    }
    assert(ga_slab_in_use(&pool) == 128u);
    for (uint32_t i = 0u; i < 64u; ++i) {
        ga_slab_free(&pool, items[i * 2u]);
    }
    assert(ga_slab_in_use(&pool) == 64u);
    for (uint32_t i = 0u; i < 64u; ++i) {
        void *reused = ga_slab_alloc(&pool);
        assert(reused != nullptr);
    }
    assert(ga_slab_in_use(&pool) == 128u);
    ga_slab_reset(&pool);
    ga_slab_trim(&pool);
    assert(pool.trimmed);
    ga_slab_activate(&pool);
    ga_slab_pool_destroy(&pool);

    // Hot-path guard + SHM mirroring
    struct ga_ipc_shm_header shm = {0};
    ga_hot_path_reset_violations();
    ga_hot_path_bind_shm(&shm);
    assert(!ga_hot_path_is_active());
    ga_hot_path_enter();
    assert(ga_hot_path_is_active());
    assert(shm.hot_path_active == 1u);
    ga_hot_path_enter(); // nested
    ga_hot_path_record_alloc_violation();
    assert(ga_hot_path_alloc_violations() == 1u);
    assert(shm.hot_path_alloc_violations == 1u);
    ga_hot_path_exit();
    assert(ga_hot_path_is_active());
    ga_hot_path_exit();
    assert(!ga_hot_path_is_active());
    assert(shm.hot_path_active == 0u);
    ga_hot_path_reset_violations();
    ga_hot_path_bind_shm(nullptr);
    printf("[PASS] arena + slab pool + hot-path guard\n");
}

// ---------------------------------------------------------------------------
// 2. Lock-Free SPSC Ring Buffer (Single-Threaded & Multi-Threaded)
// ---------------------------------------------------------------------------
struct spsc_thread_args {
    struct ga_ipc_channel *ch;
    uint32_t count;
};

static void *spsc_producer_fn(void *arg) {
    struct spsc_thread_args *a = (struct spsc_thread_args *)arg;
    for (uint32_t i = 1u; i <= a->count; ++i) {
        struct ga_ipc_slot slot = {0};
        slot.type = GA_MSG_BADGE_UPDATE;
        slot.seq = i;
        memcpy(slot.payload, &i, sizeof(i));
        while (!ga_ring_push_os(a->ch, &slot)) {
            sched_yield();
        }
    }
    return nullptr;
}

static void test_ringbuf(void) {
    size_t shm_bytes = ga_ipc_shm_required_bytes(GA_IPC_RING_CAP, 4096u);
    void *mem = nullptr;
    assert(posix_memalign(&mem, 64u, shm_bytes) == 0);
    memset(mem, 0, shm_bytes);

    struct ga_ipc_channel ch;
    assert(ga_ring_init(&ch, mem, shm_bytes, GA_IPC_RING_CAP, 4096u, true));
    assert(ga_ring_pending_os(&ch) == 0u);
    assert(ga_ring_pending_c23(&ch) == 0u);

    // Fill OS ring completely and verify backpressure
    for (uint32_t i = 0u; i < GA_IPC_RING_CAP; ++i) {
        struct ga_ipc_slot s = {.type = GA_MSG_DEVICE_STATE, .seq = i + 1u};
        assert(ga_ring_push_os(&ch, &s));
    }
    assert(ga_ring_pending_os(&ch) == GA_IPC_RING_CAP);
    struct ga_ipc_slot extra = {.type = GA_MSG_NOP, .seq = 999u};
    assert(!ga_ring_push_os(&ch, &extra));

    // Drain & verify FIFO order
    for (uint32_t i = 0u; i < GA_IPC_RING_CAP; ++i) {
        struct ga_ipc_slot out = {0};
        assert(ga_ring_pop_os(&ch, &out));
        assert(out.seq == i + 1u);
    }
    assert(ga_ring_pending_os(&ch) == 0u);
    assert(!ga_ring_pop_os(&ch, &extra));

    // C23 -> OS ring test
    struct ga_ipc_slot cmd = {.type = GA_CMD_TOGGLE_TORCH, .seq = 42u};
    assert(ga_ring_push_c23(&ch, &cmd));
    assert(ga_ring_pending_c23(&ch) == 1u);
    struct ga_ipc_slot cmd_out = {0};
    assert(ga_ring_pop_c23(&ch, &cmd_out));
    assert(cmd_out.type == GA_CMD_TOGGLE_TORCH && cmd_out.seq == 42u);

    // Concurrent SPSC stress test (50,000 messages across threads)
    struct spsc_thread_args args = {.ch = &ch, .count = 50000u};
    pthread_t prod;
    assert(pthread_create(&prod, nullptr, spsc_producer_fn, &args) == 0);
    for (uint32_t i = 1u; i <= args.count; ++i) {
        struct ga_ipc_slot out = {0};
        while (!ga_ring_pop_os(&ch, &out)) {
            sched_yield();
        }
        uint32_t val = 0u;
        memcpy(&val, out.payload, sizeof(val));
        assert(out.seq == i && val == i);
    }
    assert(pthread_join(prod, nullptr) == 0);
    assert(ga_ring_pending_os(&ch) == 0u);

    free(mem);
    printf("[PASS] lock-free SPSC ring buffer (50k concurrent msgs)\n");
}

// ---------------------------------------------------------------------------
// 3. SoA Catalog + Fuzzy Search Ranking & Latency Benchmark
// ---------------------------------------------------------------------------
static void test_catalog_and_fuzzy_search(void) {
    struct ga_catalog_soa *cat = (struct ga_catalog_soa *)aligned_alloc(64u, sizeof(*cat));
    struct ga_search_scratch *scratch = (struct ga_search_scratch *)aligned_alloc(64u, sizeof(*scratch));
    assert(cat != nullptr && scratch != nullptr);
    ga_catalog_init(cat);

    // Seed 1000 apps including specific ranking test cases
    struct ga_app_wire_record recs[1000];
    memset(recs, 0, sizeof(recs));
    const char *special[] = {
        "Cam",                 // Exact match for "cam"
        "Camera",              // Prefix match for "cam"
        "Open Camera",         // Word-boundary match for "cam"
        "DreamCam Pro",        // Contiguous substring for "cam"
        "Calendar Master",     // Fuzzy subsequence for "cam"
        "Café Notes",          // Accent folding test -> "cafe notes"
        "Google Calendar",     // Fuzzy "gcl"
    };
    for (uint32_t i = 0u; i < 1000u; ++i) {
        recs[i].app_id = 100u + i;
        recs[i].revision = 1u;
        snprintf(recs[i].component, sizeof(recs[i].component), "com.pkg.a%u/.Main", i);
        if (i < 7u) {
            snprintf(recs[i].label, sizeof(recs[i].label), "%s", special[i]);
        } else {
            snprintf(recs[i].label, sizeof(recs[i].label), "Utility Tool %04u", i);
        }
    }
    assert(ga_catalog_ingest_batch(cat, recs, 1000u, true) == 1000u);
    assert((cat->padded_count % TUNED_SOA_CHUNK_WIDTH) == 0u);

    // Verify ranking hierarchy for "cam": Exact > Prefix > Word-Boundary > Substring > Fuzzy
    struct ga_search_hit hits[32];
    uint32_t n = ga_fuzzy_search(cat, "cam", GA_SEARCH_DEFAULT, 32u, scratch, hits);
    assert(n >= 5u);
    assert(cat->app_id[hits[0].app_index] == 100u); // "Cam"
    assert(cat->app_id[hits[1].app_index] == 101u); // "Camera"
    assert(cat->app_id[hits[2].app_index] == 102u); // "Open Camera"
    assert(cat->app_id[hits[3].app_index] == 103u); // "DreamCam Pro"
    assert(cat->app_id[hits[4].app_index] == 104u); // "Calendar Master"
    assert(hits[0].score > hits[1].score && hits[1].score > hits[2].score &&
           hits[2].score > hits[3].score && hits[3].score > hits[4].score);

    // Accent folding & fuzzy subsequence test
    assert(ga_fuzzy_search(cat, "cafe", GA_SEARCH_DEFAULT, 8u, scratch, hits) >= 1u);
    assert(cat->app_id[hits[0].app_index] == 105u);
    assert(ga_fuzzy_search(cat, "gcl", GA_SEARCH_DEFAULT, 8u, scratch, hits) >= 1u);
    assert(cat->app_id[hits[0].app_index] == 106u);

    // Badges, hidden/locked survival across re-ingest, folders, dock pins, overrides, shortcuts
    uint64_t b_id = 101u;
    uint32_t b_cnt = 7u;
    ga_catalog_apply_badges(cat, &b_id, &b_cnt, 1u);
    assert(cat->badge_count[1] == 7u);

    assert(ga_catalog_toggle_hidden(cat, 100u));
    assert(ga_catalog_is_hidden(cat, 0u));
    assert(ga_catalog_toggle_locked(cat, 101u));
    assert(ga_catalog_is_locked(cat, 1u));
    // Hidden app excluded from default search
    uint32_t n_after_hide = ga_fuzzy_search(cat, "cam", GA_SEARCH_DEFAULT, 32u, scratch, hits);
    assert(n_after_hide >= 4u && cat->app_id[hits[0].app_index] == 101u);
    // Re-ingest preserves hidden/locked bitsets
    assert(ga_catalog_ingest_batch(cat, recs, 1000u, true) == 1000u);
    assert(ga_catalog_is_hidden(cat, 0u));
    assert(ga_catalog_is_locked(cat, 1u));

    int32_t fid = ga_catalog_create_folder(cat, "Media", 0u, 101u, 102u);
    assert(fid > 0);
    assert(ga_catalog_merge_into_folder(cat, (uint32_t)fid, 103u));
    assert(cat->folders[0].member_count == 3u);
    assert(ga_catalog_remove_from_folder(cat, (uint32_t)fid, 102u));
    assert(cat->folders[0].member_count == 2u);

    assert(ga_catalog_pin_dock(cat, 101u));
    assert(ga_catalog_pin_dock(cat, 102u));
    assert(cat->dock_pin_count == 2u);
    assert(ga_catalog_unpin_dock(cat, 101u));
    assert(cat->dock_pin_count == 1u && cat->dock_pins[0] == 102u);

    assert(ga_catalog_set_icon_override(cat, 101u, "ws:camera"));
    assert(strcmp(ga_catalog_get_icon_override(cat, 101u), "ws:camera") == 0);

    struct ga_app_shortcut scs[2] = {
        {.app_id = 101u, .rank = 0u, .shortcut_id = "selfie", .label = "Take Selfie"},
        {.app_id = 101u, .rank = 1u, .shortcut_id = "video",  .label = "Record Video"},
    };
    assert(ga_catalog_set_shortcuts(cat, 101u, scs, 2u) == 2u);
    struct ga_app_shortcut sc_out[4];
    assert(ga_catalog_get_shortcuts(cat, 101u, sc_out, 4u) == 2u);

    // Search p99 latency measurement under hot-path guard (ZERO allocs!)
    struct ga_ring_hist search_hist = {0};
    ga_hot_path_reset_violations();
    ga_hot_path_enter();
    for (int i = 0; i < 500; ++i) {
        int64_t t0 = ga_now_monotonic_ns();
        uint32_t found = ga_fuzzy_search(cat, "cam", GA_SEARCH_DEFAULT, 16u, scratch, hits);
        int64_t t1 = ga_now_monotonic_ns();
        assert(found >= 4u);
        ga_hist_record(&search_hist, (uint64_t)(t1 - t0));
    }
    ga_hot_path_exit();
    assert(ga_hot_path_alloc_violations() == 0u);
    struct ga_percentiles sp = ga_hist_percentiles(&search_hist);
    printf("[PASS] catalog SoA + fuzzy search (1000 apps: p50=%.2f us, p99=%.2f us)\n",
           (double)sp.p50 / 1000.0, (double)sp.p99 / 1000.0);

    free(cat);
    free(scratch);
}

// ---------------------------------------------------------------------------
// 4. Spring Physics & Motion Curve Tests
// ---------------------------------------------------------------------------
static void test_physics(void) {
    // Test stability across 60Hz, 90Hz, 120Hz, 144Hz
    const float dts[] = {1.0f / 60.0f, 1.0f / 90.0f, 1.0f / 120.0f, 1.0f / 144.0f};
    for (size_t i = 0u; i < 4u; ++i) {
        struct ga_spring s;
        ga_spring_init_critical(&s, 0.0f, 320.0f, 0.001f);
        ga_spring_set_target(&s, 1080.0f);
        int steps = 0;
        while (ga_spring_step(&s, dts[i]) && steps < 600) {
            assert(isfinite(s.pos) && isfinite(s.vel));
            steps++;
        }
        assert(fabsf(s.pos - 1080.0f) < 0.01f);
        assert(steps < 400);
    }

    // Fling deceleration matches projection
    float pos = 0.0f, vel = 3000.0f;
    float proj = ga_fling_project(pos, vel, 4.5f);
    while (ga_fling_step(&pos, &vel, 4.5f, 1.0f, 1.0f / 120.0f)) {
    }
    assert(fabsf(pos - proj) < 5.0f);

    // Rubber band monotonicity & bounding
    float rb1 = ga_rubber_band(100.0f, 1000.0f, 0.55f);
    float rb2 = ga_rubber_band(500.0f, 1000.0f, 0.55f);
    assert(rb1 > 0.0f && rb2 > rb1 && rb2 < 1000.0f);
    assert(ga_rubber_band(-100.0f, 1000.0f, 0.55f) < 0.0f);

    // Page snap, zoom, folder, jiggle, locate pulse, CC elastic pull
    assert(ga_page_snap_target(400.0f, 1800.0f, 1080.0f, 4) == 1);
    assert(ga_page_snap_target(-200.0f, -500.0f, 1080.0f, 4) == 0);
    assert(ga_page_snap_target(9000.0f, 500.0f, 1080.0f, 4) == 3);

    struct ga_zoom_spring z;
    ga_launch_zoom_begin(&z, 1.0f, 24.0f);
    int zsteps = 0;
    while (ga_launch_zoom_step(&z, 24.0f, 1.0f / 120.0f) && zsteps < 400) zsteps++;
    assert(!z.active && z.corner_radius <= 0.5f);

    struct ga_folder_spring fs;
    ga_folder_spring_init(&fs);
    ga_folder_spring_set_open(&fs, true);
    for (int k = 0; k < 200; ++k) (void)ga_folder_spring_step(&fs, 1.0f / 120.0f);
    assert(fs.backdrop_dim > 0.35f && fs.icon_spread > 0.95f);

    float ang = 0.0f, dx = 0.0f, dy = 0.0f;
    ga_edit_jiggle(0.35f, 3u, &ang, &dx, &dy);
    assert(fabsf(ang) <= 2.2f && fabsf(dx) <= 1.0f && fabsf(dy) <= 1.0f);

    assert(ga_locate_pulse(0.0f) == 0.0f);
    assert(ga_locate_pulse(0.30f) > 0.1f);
    assert(ga_locate_pulse(1.2f) == 0.0f);

    float cc_pull = ga_cc_elastic_pull(400.0f, 240.0f, 200.0f);
    assert(cc_pull > 1.0f && cc_pull <= 1.15f);
    printf("[PASS] spring physics & motion curves\n");
}

// ---------------------------------------------------------------------------
// 5 & 6. Launcher State Machine (All 15 Screens) + Persistence Round-Trip
// ---------------------------------------------------------------------------
static void test_launcher_state_and_persistence(void) {
    size_t shm_bytes = ga_ipc_shm_required_bytes(GA_IPC_RING_CAP, 65536u);
    void *shm_mem = nullptr;
    assert(posix_memalign(&shm_mem, 64u, shm_bytes) == 0);
    struct ga_ipc_channel ipc;
    assert(ga_ring_init(&ipc, shm_mem, shm_bytes, GA_IPC_RING_CAP, 65536u, true));

    struct ga_launcher_state *st = (struct ga_launcher_state *)aligned_alloc(64u, sizeof(*st));
    struct ga_launcher_state *st2 = (struct ga_launcher_state *)aligned_alloc(64u, sizeof(*st2));
    assert(st != nullptr && st2 != nullptr);
    assert(ga_launcher_init(st, &ipc));
    assert(ga_launcher_init(st2, nullptr));

    // Push a catalog batch via IPC ring + bulk staging
    struct ga_app_wire_record recs[4] = {0};
    for (uint32_t i = 0u; i < 4u; ++i) {
        recs[i].app_id = 500u + i;
        snprintf(recs[i].component, sizeof(recs[i].component), "com.ga.app%u/.Act", i);
        snprintf(recs[i].label, sizeof(recs[i].label), "App %u", i);
    }
    memcpy(ipc.bulk, recs, sizeof(recs));
    struct ga_ipc_slot batch_slot = {
        .type = GA_MSG_CATALOG_BATCH, .flags = 1u, .seq = 1u,
        .bulk_offset = 0u, .bulk_length = (uint32_t)sizeof(recs),
    };
    assert(ga_ring_push_os(&ipc, &batch_slot));
    assert(ga_launcher_process_ipc(st, 1000000000LL) == 1u);
    assert(st->catalog.count == 4u);

    // Traverse ALL 15 screens cleanly
    for (int scr = 0; scr < (int)GA_SCREEN_COUNT; ++scr) {
        struct ga_action nav = {.type = GA_ACT_NAVIGATE, .arg0 = scr};
        assert(ga_launcher_handle_action(st, &nav, 1016000000LL + scr * 16000000LL));
        assert(st->screen == (enum ga_screen)scr);
    }

    // Look / Customize: presets, drafts, 16-deep undo/redo
    struct ga_action a_p1 = {.type = GA_ACT_LOOK_PRESET, .arg0 = 2};
    struct ga_action a_p2 = {.type = GA_ACT_LOOK_PRESET, .arg0 = 5};
    assert(ga_launcher_handle_action(st, &a_p1, 2000000000LL));
    assert(st->look.current.active_preset == 2u);
    assert(ga_launcher_handle_action(st, &a_p2, 2016000000LL));
    assert(st->look.current.active_preset == 5u);
    struct ga_action a_undo = {.type = GA_ACT_LOOK_UNDO};
    struct ga_action a_redo = {.type = GA_ACT_LOOK_REDO};
    assert(ga_launcher_handle_action(st, &a_undo, 2032000000LL));
    assert(st->look.current.active_preset == 2u);
    assert(ga_launcher_handle_action(st, &a_redo, 2048000000LL));
    assert(st->look.current.active_preset == 5u);

    struct ga_action a_save = {.type = GA_ACT_LOOK_SAVE_DRAFT, .arg0 = 3, .text = "Night Glass"};
    assert(ga_launcher_handle_action(st, &a_save, 2064000000LL));
    assert(ga_launcher_handle_action(st, &a_p1, 2080000000LL));
    struct ga_action a_load = {.type = GA_ACT_LOOK_LOAD_DRAFT, .arg0 = 3};
    assert(ga_launcher_handle_action(st, &a_load, 2096000000LL));
    assert(st->look.current.active_preset == 5u);

    // Control Center: 3 pages, torch toggle, slider hold-expand, media key
    struct ga_action a_cc = {.type = GA_ACT_CC_SET_PAGE, .arg0 = GA_CC_PAGE_MUSIC};
    assert(ga_launcher_handle_action(st, &a_cc, 2100000000LL));
    assert(st->cc.page == GA_CC_PAGE_MUSIC);
    struct ga_action a_torch = {.type = GA_ACT_CC_TOGGLE_TORCH};
    assert(ga_launcher_handle_action(st, &a_torch, 2116000000LL));
    assert(st->cc.torch == 1u);
    assert(ga_ring_pending_c23(&ipc) >= 1u);

    // Widget Editor: swap + cancel rollback, then swap + done commit
    assert(st->widgets.slots[0].kind == GA_WIDGET_CLOCK);
    assert(st->widgets.slots[1].kind == GA_WIDGET_CALENDAR);
    struct ga_action w_beg = {.type = GA_ACT_WIDGET_EDIT_BEGIN};
    struct ga_action w_swp = {.type = GA_ACT_WIDGET_EDIT_SWAP};
    struct ga_action w_can = {.type = GA_ACT_WIDGET_EDIT_CANCEL};
    struct ga_action w_don = {.type = GA_ACT_WIDGET_EDIT_DONE};
    assert(ga_launcher_handle_action(st, &w_beg, 2200000000LL));
    assert(ga_launcher_handle_action(st, &w_swp, 2216000000LL));
    assert(st->widgets.slots[0].kind == GA_WIDGET_CALENDAR);
    assert(ga_launcher_handle_action(st, &w_can, 2232000000LL));
    assert(st->widgets.slots[0].kind == GA_WIDGET_CLOCK); // Rolled back!
    assert(ga_launcher_handle_action(st, &w_beg, 2248000000LL));
    assert(ga_launcher_handle_action(st, &w_swp, 2264000000LL));
    assert(ga_launcher_handle_action(st, &w_don, 2280000000LL));
    assert(st->widgets.slots[0].kind == GA_WIDGET_CALENDAR); // Committed!

    // App Lock PIN gate
    st->settings.app_lock.enabled = 1u;
    st->settings.app_lock.pin_hash = ga_hash_pin_str("2580");
    assert(ga_catalog_toggle_locked(&st->catalog, 500u));
    struct ga_action a_launch = {.type = GA_ACT_LAUNCH_APP, .id0 = 500u};
    assert(ga_launcher_handle_action(st, &a_launch, 2300000000LL));
    assert(st->screen == GA_SCREEN_APP_LOCK);
    struct ga_action a_bad_pin = {.type = GA_ACT_APP_LOCK_SUBMIT_PIN, .text = "0000"};
    assert(!ga_launcher_handle_action(st, &a_bad_pin, 2316000000LL));
    assert(st->settings.app_lock.failed_attempts == 1u);
    struct ga_action a_ok_pin = {.type = GA_ACT_APP_LOCK_SUBMIT_PIN, .text = "2580"};
    assert(ga_launcher_handle_action(st, &a_ok_pin, 2332000000LL));
    assert(st->settings.app_lock.unlocked == 1u && st->screen == GA_SCREEN_HOME);

    // Calculator mini app: 12 * 3 + 6 = 42
    const char *keys = "12*3+6=";
    for (const char *k = keys; *k != '\0'; ++k) {
        struct ga_action ck = {.type = GA_ACT_CALC_KEY, .arg0 = (int32_t)*k};
        assert(ga_launcher_handle_action(st, &ck, 2400000000LL));
    }
    assert(strcmp(st->calc.display, "42") == 0);

    // Hot-path frame stepping with ZERO allocation violations
    ga_hot_path_reset_violations();
    for (int f = 0; f < 60; ++f) {
        (void)ga_launcher_step_frame(st, 3000000000LL + (int64_t)f * 8333333LL);
    }
    assert(ga_hot_path_alloc_violations() == 0u);

    // Persistence atomic save/load, checksum tamper rejection, backup/restore, v1 & legacy KV migration
    char path_state[128];
    char path_backup[128];
    snprintf(path_state, sizeof(path_state), "/tmp/ga_test_state_%d.bin", (int)getpid());
    snprintf(path_backup, sizeof(path_backup), "/tmp/ga_test_backup_%d.bin", (int)getpid());

    st->settings.grid_cols = 5u;
    st->settings.grid_rows = 6u;
    st->weather.fahrenheit = 1u;
    assert(ga_persist_save_atomic(st, path_state));
    assert(ga_persist_load(st2, path_state));
    assert(st2->settings.grid_cols == 5u && st2->settings.grid_rows == 6u);
    assert(st2->look.current.active_preset == 5u);
    assert(st2->widgets.slots[0].kind == GA_WIDGET_CALENDAR);
    assert(st2->weather.fahrenheit == 1u);

    // Verify checksum tamper detection
    size_t req = ga_persist_required_bytes();
    uint8_t *raw = (uint8_t *)malloc(req);
    assert(ga_persist_serialize(st, raw, req) == req);
    raw[req - 17u] ^= 0xFFu; // Corrupt payload byte
    assert(!ga_persist_deserialize(st2, raw, req));
    free(raw);

    // Backup & Restore API
    assert(ga_persist_backup_to_file(st, path_backup));
    assert(ga_launcher_init(st2, nullptr));
    assert(ga_persist_restore_from_file(st2, path_backup));
    assert(st2->settings.grid_cols == 5u && st2->look.drafts[3].active == 1u);

    // v1 migration test
    struct ga_persist_v1_payload v1 = {
        .grid_cols = 4u, .grid_rows = 7u, .appearance_mode = GA_APPEAR_DARK,
        .render_mode = GA_RENDER_FROST, .glass_enabled = 1u, .dock_pin_count = 1u,
        .dock_pins = {501u}
    };
    assert(ga_persist_migrate_v1(st2, (const uint8_t *)&v1, sizeof(v1)));
    assert(st2->settings.grid_cols == 4u && st2->settings.appearance_mode == GA_APPEAR_DARK);
    assert(st2->catalog.dock_pin_count == 1u && st2->catalog.dock_pins[0] == 501u);

    // Legacy KV migration test
    const char *kv = "columns=6\nrows=8\nappearance=2\noptics_0=44\nfahrenheit=1\n";
    assert(ga_persist_migrate_legacy_kv(st2, kv, strlen(kv)));
    assert(st2->settings.grid_cols == 6u && st2->settings.grid_rows == 8u && st2->settings.optics[0] == 44);

    (void)unlink(path_state);
    (void)unlink(path_backup);
    ga_launcher_destroy(st);
    ga_launcher_destroy(st2);
    free(st);
    free(st2);
    free(shm_mem);
    printf("[PASS] launcher_state (all 15 screens) + persistence + backup/restore + migration\n");
}

// ---------------------------------------------------------------------------
// 7. ATrace & Telemetry Ring Histogram + /proc/self/smaps_rollup Parser
// ---------------------------------------------------------------------------
static void test_atrace_and_telemetry(void) {
    ga_atrace_init(true);
    ga_atrace_begin("unit_test_section");
    ga_atrace_end();

    struct ga_ring_hist h = {0};
    for (uint64_t v = 1u; v <= 100u; ++v) {
        ga_hist_record(&h, v * 1000u);
    }
    struct ga_percentiles p = ga_hist_percentiles(&h);
    assert(p.sample_count == 100u);
    assert(p.p50 == 50000u);
    assert(p.p99 == 99000u);
    assert(p.max_val == 100000u);

    const char *fake_smaps =
        "55a1-7fff ---p 00000000 00:00 0 [rollup]\n"
        "Rss:               18432 kB\n"
        "Pss:               14200 kB\n"
        "Pss_Anon:           8192 kB\n"
        "Pss_File:           6008 kB\n"
        "Dmabuf:             1024 kB\n";
    const char *fake_status = "Name:\tglassyass\nVmRSS:\t18432 kB\n";
    struct ga_mem_telemetry mem = {0};
    assert(ga_telemetry_parse_proc_mem(fake_smaps, fake_status, &mem));
    assert(mem.rss_kb == 18432u && mem.pss_kb == 14200u && mem.dmabuf_kb == 1024u);

    // Live /proc/self check on Linux
    struct ga_mem_telemetry live = {0};
    assert(ga_telemetry_read_proc_mem(&live));
    assert(live.rss_kb > 0u && live.pss_kb > 0u);
    printf("[PASS] atrace + telemetry histograms + /proc/self mem (RSS=%llu KB, PSS=%llu KB)\n",
           (unsigned long long)live.rss_kb, (unsigned long long)live.pss_kb);
}

int main(void) {
    printf("=== GlassyAss Pure C23 Core Engine Test Suite ===\n");
    test_arena_and_slab();
    test_ringbuf();
    test_catalog_and_fuzzy_search();
    test_physics();
    test_launcher_state_and_persistence();
    test_atrace_and_telemetry();
    printf("ALL CORE C23 TESTS PASSED.\n");
    return 0;
}
