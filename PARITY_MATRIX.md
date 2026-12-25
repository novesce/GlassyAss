# GlassyAss Pure C23 Migration — PARITY_MATRIX.md

Every pre-migration feature across all **59** Java classes in `src/org/glassyass/launcher/`, all **13** files in `legacy/`, and all **94** files in `native/` mapped 1:1 to its pure C23 (`-std=c23`) replacement and zero-logic OS boundary contract.

Status Legend:
- `C23-NATIVE`: Implemented 100% in pure C23 (`src/core/`, `src/simd/`, `src/gfx/`, `src/input/`, `src/legacy/`, `native/`).
- `C23+OS-BRIDGE`: Logic, state, layout, and rendering in pure C23; irreducible stock Android Binder/ART syscall invoked off-hot-path via single binary SPSC ring (`shim/org/glassyass/launcher/OsBridge.java` + `shim/os_bridge_jni.c`).

---

## 1. Core Launcher & Home Screen Parity

| Feature Domain | Pre-Migration Source(s) | Pure C23 Target(s) | Mode | Verification Gate |
|---|---|---|---|---|
| Paged Home Grid & Responsive Layout (phone/tablet/foldable/RTL/landscape) | `Home.java`, `Surface.java`, `native/home.c`, `native/dialplan.c` | `native/home.c`, `native/dialplan.c`, `src/core/launcher_state.c`, `src/gfx/ui_renderer.c` | `C23-NATIVE` | `test.sh` + `test_core_c23` + `test_gfx_input` |
| Dock (pins, auto role seeding, drag-to-pin/reorder/swap/unpin) | `Home.java`, `HomeOrder.java`, `native/desk.c`, `native/roles.c` | `native/desk.c`, `native/roles.c`, `src/core/catalog_soa.c`, `src/core/launcher_state.c` | `C23-NATIVE` | `test_core_c23` + `tests/desk.c` |
| Edit Mode (jiggle physics, minus badges, Add Widget/Customize/Mini Apps/Wallpaper bar) | `EditBar.java`, `EditMotion.java`, `Home.java`, `native/widgets.c` | `src/core/physics.c`, `native/widgets.c`, `src/core/launcher_state.c`, `src/gfx/ui_renderer.c` | `C23-NATIVE` | `test_core_c23` + `test_gfx_input` |
| Folders (create, merge, 3-page pagination, rename, drag-reorder, drag-out, blur backdrop, 9-mini zoom) | `FolderPages.java`, `native/folder.c` | `native/folder.c`, `src/core/catalog_soa.c`, `src/core/physics.c`, `src/gfx/ui_renderer.c` | `C23-NATIVE` | `tests/folder.c` + `test_core_c23` + `test_gfx_input` |
| App Drawer / Library (grouped categories, A-Z list, index rail, refractive cards, pull-down search) | `LibraryShelf.java`, `LibraryGlass.java`, `Catalog.java`, `native/cards.c`, `native/shelf.c`, `native/sections.c` | `native/cards.c`, `native/shelf.c`, `native/sections.c`, `src/core/catalog_soa.c`, `src/gfx/ui_renderer.c` | `C23-NATIVE` | `tests/cards.c`, `tests/shelf.c`, `tests/sections.c`, `test_gfx_input` |
| Search & Fuzzy Ranking (exact/prefix/substring/fuzzy, usage/recency, history chips, locate pulse, QR scan) | `HomeSearch.java`, `Catalog.java`, `native/search.c`, `native/find.c` | `src/core/fuzzy_search.c`, `src/simd/simd_kernels.c`, `native/search.c`, `native/find.c`, `OsBridge.java` (QR intent) | `C23+OS-BRIDGE` | `test_simd_equiv` + `test_core_c23` + `tests/search.c` |
| Zero Page (left-of-Home widget dashboard) | `ZeroPage.java`, `native/control_layout.c` | `native/control_layout.c`, `src/core/launcher_state.c`, `src/gfx/ui_renderer.c` | `C23-NATIVE` | `tests/control_layout.c` + `test_gfx_input` |
| Page Transitions (5 effects) & Launch Zoom | `LaunchZoom.java`, `Swipe.java`, `PanelHost.java`, `native/launch.c`, `native/panels.c` | `src/core/physics.c`, `native/launch.c`, `native/panels.c`, `src/gfx/ui_renderer.c` | `C23-NATIVE` | `tests/launch.c` + `tests/panels.c` + `test_core_c23` |
| Shortcut Context Menu & App Shortcuts | `ShortcutMenu.java`, `Home.java`, `native/launch.c` | `native/launch.c`, `src/core/catalog_soa.c`, `src/gfx/ui_renderer.c`, `OsBridge.java` (`LauncherApps`) | `C23+OS-BRIDGE` | `test_core_c23` + `test_gfx_input` |
| Built-in Widgets (Clock analog/live hands, Calendar month grid, Photo widget) | `Surface.java`, `PhotoWidget.java`, `native/dialplan.c`, `native/widgets.c` | `native/dialplan.c`, `native/widgets.c`, `src/gfx/ui_renderer.c`, `OsBridge.java` (photo picker) | `C23+OS-BRIDGE` | `tests/dialplan.c` + `tests/widgets.c` + `test_gfx_input` |
| Hosted Android AppWidgets (2 slots, bind/configure/resize/move/swap) | `WidgetSlots.java`, `WidgetEditor.java`, `native/widgets.c` | `native/widgets.c`, `src/core/launcher_state.c`, `src/gfx/vulkan_renderer.c` (AHB import), `OsBridge.java` (`AppWidgetHost`) | `C23+OS-BRIDGE` | `tests/widgets.c` + `test_core_c23` + `test_gfx_input` |

## 2. Icons, Atlas, Glass Optics & Live Look Editor Parity

| Feature Domain | Pre-Migration Source(s) | Pure C23 Target(s) | Mode | Verification Gate |
|---|---|---|---|---|
| WhiteSur Icon Pack (1,537 WebP + live clock/date plates + picker) | `WhiteSur.java`, `Artwork.java`, `native/whitesur.c` | `native/whitesur.c`, `src/core/catalog_soa.c`, `src/gfx/atlas_packer.c`, `src/gfx/ui_renderer.c` | `C23-NATIVE` | `tests/check_assets.py` + `tests/roles.c` + `test_gfx_input` |
| Adaptive Icon Fitting, Continuous Squircle Mask & Custom Icon Packs | `Artwork.java`, `IconPack.java`, `IconCache.java`, `native/icon.c`, `native/icon_cache.c` | `native/icon.c`, `native/icon_cache.c`, `src/simd/simd_kernels.c`, `src/gfx/atlas_packer.c`, `OsBridge.java` (file picker) | `C23+OS-BRIDGE` | `test_simd_equiv` + `tests/icon_cache.c` + `test_gfx_input` |
| Notification Badges & Work Profile Badges | `Home.java`, `Catalog.java`, `Artwork.java` | `src/legacy/legacy_compat.c` (`ga_legacy_compose_badge_rgba`), `src/core/catalog_soa.c`, `OsBridge.java` (`UserManager`/`LauncherApps`) | `C23+OS-BRIDGE` | `test_legacy_c23` + `test_core_c23` |
| Liquid Glass / Pear Optics / Frost / Aero / Fast Rendering Modes & Power Budget | `GlassOptions.java`, `GlassPane.java`, `LauncherRim.java`, `LiteFinish.java`, `PowerBudget.java`, `SoftwareDisplay.java`, `native/glass/software_glass.c`, `native/launcher_glass.c`, `native/art.c`, `native/power.h` | `native/glass/software_glass.c`, `native/launcher_glass.c`, `native/art.c`, `native/power.h`, `src/gfx/vulkan_renderer.c`, `src/gfx/ui_renderer.c` | `C23-NATIVE` | `tests/launcher_glass.c` + `tests/blur.c` + `tests/power.c` + `test_gfx_input` |
| Live Look Editor (7 presets, 8 drafts, Undo/Redo, 9 per-surface Coating modes, 13 textures + 8 custom, Color Picker) | `Look.java`, `Customize.java`, `LookPreview.java`, `Coating.java`, `ColorPicker.java`, `Textures.java`, `native/textures.h` | `native/textures.h`, `src/core/launcher_state.c`, `src/core/persistence.c`, `src/gfx/ui_renderer.c` | `C23-NATIVE` | `tests/textures.c` + `test_core_c23` + `test_gfx_input` |
| Scene & Icon Persistent Disk Caches | `IconCache.java`, `Surface.java`, `native/scene_cache.c`, `native/icon_cache.c`, `native/memoryplan.c` | `native/scene_cache.c`, `native/icon_cache.c`, `src/gfx/atlas_packer.c`, `src/core/arena.c` | `C23-NATIVE` | `tests/scene_cache.c` + `tests/icon_cache.c` + `test_gfx_input` |

## 3. Control Center, Settings, Security & Mini Apps Parity

| Feature Domain | Pre-Migration Source(s) | Pure C23 Target(s) | Mode | Verification Gate |
|---|---|---|---|---|
| Control Center (3 pages, 12 customizable shortcuts, edge handle, brightness/volume hold-expand, live radio/torch/timeout/rotation/silent) | `ControlPanel.java`, `ControlActions.java`, `ControlBackground.java`, `ControlEdgeWindow.java`, `ControlEditor.java`, `ControlEditorPicker.java`, `ControlEditorPreview.java`, `ControlGlyphs.java`, `ControlPosition.java`, `ControlSettings.java`, `native/control_*.c` | `native/control_*.c`, `src/core/launcher_state.c`, `src/input/input_engine.c`, `src/gfx/ui_renderer.c`, `OsBridge.java` (CameraManager/AudioManager/Settings.System/Overlay) | `C23+OS-BRIDGE` | `tests/control_*.c` + `test_core_c23` + `test_gfx_input` |
| Control Center Media Controls (active sessions without reading notification content) | `ControlMusic.java` | `src/core/launcher_state.c`, `src/gfx/ui_renderer.c`, `OsBridge.MediaBridge` (`NotificationListenerService` + `MediaSessionManager`) | `C23+OS-BRIDGE` | `test_core_c23` + `AndroidManifest.xml` check |
| Settings Hub (Grid preview, Appearance schedule, Rendering, Optics, Icons, Mini Apps, Guide, Backup/Restore, Default Launcher) | `SettingsHub.java`, `SettingsPreview.java`, `Welcome.java`, `native/prefsmodel.c`, `native/preview.c` | `native/prefsmodel.c`, `native/preview.c`, `src/core/launcher_state.c`, `src/core/persistence.c`, `src/gfx/ui_renderer.c`, `OsBridge.java` (`RoleManager`) | `C23+OS-BRIDGE` | `tests/prefsmodel.c` + `tests/preview.c` + `test_core_c23` |
| App Lock & Concealed/Private Apps | `Guard.java`, `LockPanel.java`, `LockIndicator.java`, `native/toggle.c` | `native/toggle.c`, `src/core/catalog_soa.c`, `src/core/launcher_state.c`, `OsBridge.java` (`KeyguardManager`/`BiometricPrompt`) | `C23+OS-BRIDGE` | `tests/toggle.c` + `test_core_c23` |
| Mini App: Calculator (20-key keypad, history, clipboard) | `Calculator.java`, `Mini.java`, `MiniTask.java`, `native/calculator.c`, `native/mini.c` | `native/calculator.c`, `native/mini.c`, `src/core/launcher_state.c`, `src/gfx/ui_renderer.c` | `C23-NATIVE` | `tests/calculator.c` + `tests/mini.c` + `test_gfx_input` |
| Mini App: Gallery (MediaStore opt-in, collections, zoom, viewer) | `Gallery.java`, `Mini.java`, `native/mini.c` | `native/mini.c`, `src/core/launcher_state.c`, `src/gfx/ui_renderer.c`, `OsBridge.java` (`MediaStore`) | `C23+OS-BRIDGE` | `tests/mini.c` + `test_core_c23` + `test_gfx_input` |
| Mini App: Weather (Open-Meteo, 8 cached cities, C/F, 24h/10d sky & symbols) | `Weather.java`, `Mini.java`, `native/mini.c` | `native/mini.c`, `src/core/launcher_state.c`, `src/core/persistence.c`, `src/gfx/ui_renderer.c`, `OsBridge.java` (HTTPS fetch) | `C23+OS-BRIDGE` | `tests/mini.c` + `test_core_c23` + `test_gfx_input` |
| Sideload Self-Updater & Verification | `UpdateFeed.java`, `Updates.java` | `src/core/launcher_state.c`, `OsBridge.InstallReceiver` (`PackageInstaller`) | `C23+OS-BRIDGE` | `test_core_c23` + `AndroidManifest.xml` check |
| Intents, Home Entry (excluded from Recents), Accessibility & Recents Hooks | `LauncherEntry.java`, `Home.java`, `MiniTask.java` | `src/main_native.c`, `src/core/launcher_state.c`, `OsBridge.java` + `OsBridge.LauncherEntry` | `C23+OS-BRIDGE` | `AndroidManifest.xml` + `test_core_c23` |

## 4. Legacy-Support Layer Rewritten in Pure C23 (`src/legacy/`)

| Pre-Migration Legacy File / Behavior | Pure C23 Replacement | Verification Gate |
|---|---|---|
| `legacy/native/fast.c` & `Workspace.javaPlan()` layout planner (cols, icon_px, LRU limit) | `src/legacy/legacy_workspace.c` (`ga_legacy_plan`) | `test_legacy_c23` (bit-exact across all WxHxDxHeap) |
| `legacy/src/org/glassyass/launcher/legacy/Workspace.java` (6 palettes, columns/scale/labels prefs, 4-pin dock + auto role seeding, paged desktop, vertical search/library, swipe/up gestures, early-canvas API 1/2 invalidation, rounded icon tile compositor) | `src/legacy/legacy_workspace.c` + `src/legacy/legacy_compat.c` (`ga_legacy_round_tile_rgba`, `ga_legacy_migrate_prefs`) | `test_legacy_c23` + `test_gfx_input` |
| `legacy/src/org/glassyass/launcher/legacy/Home.java` (lifecycle, `onNewIntent` reset, Back key unwind, `onLowMemory` trim) | `src/legacy/legacy_workspace.c` (`ga_legacy_reset`, `ga_legacy_back`, `ga_legacy_trim`) + `src/main_native.c` | `test_legacy_c23` |
| `legacy/modern/MotionEffects.java` (API 21+ guard, `!lowRam`, `heap>=96`, `cpus>=2`, `ram>1GiB`, `!powerSave`, animator/transition scales) | `src/legacy/legacy_workspace.c` (`ga_legacy_motion_ready`) + `src/core/physics.c` | `test_legacy_c23` |
| `legacy/modern/SoftKeys.java` (API 3+ IME guard) | `src/legacy/legacy_workspace.c` (`ga_legacy_softkeys_supported`) + `GA_CMD_SET_IME` | `test_legacy_c23` |
| Runtime API-level branching & `dlopen`/`dlsym` fallbacks (`AChoreographer_postFrameCallback64`, `APerformanceHint_*`, `AHardwareBuffer_*`, `ANativeWindow_setFrameRate`, `ATrace_*`, `libvulkan.so`) | `src/legacy/legacy_compat.c` (`ga_compat_init`, `android_get_device_api_level()`) | `test_legacy_c23` + cross-GCC `readelf -d` check |
| Legacy SharedPreferences XML migration (`paletteLegacy`, `labelsLegacy`, `columnsLegacy`, `scaleLegacy`, `pins`, regular `"home"` keys) | `src/legacy/legacy_compat.c` (`ga_legacy_migrate_prefs`) + `src/core/persistence.c` | `test_legacy_c23` + `test_core_c23` |

## 5. Performance, SIMD, Vulkan, CUDA & Root-Lab Parity

| Requirement | Implementation | Verification Gate |
|---|---|---|
| Host-only CUDA autotuner & committed snapshot | `tools/cuda_opt/{autotune.cu,telemetry.py,run_autotune.sh}` -> `generated/tuned_params.h` | RTX 4090 3-round run (PASS) + `GLASSYASS_USE_SNAPSHOT=1` (PASS) |
| Zero hot-path `malloc`/`free` & zero hot-path JNI | `src/core/arena.c` (`ga_hot_path_enter`/`exit`), `shim/os_bridge_jni.c` (`hot_path_jni_violations`) | `test_core_c23` asserts 0 alloc violations & 0 JNI violations |
| ARM64 runtime SIMD dispatch (`AT_HWCAP`/`/proc/cpuinfo`: NEON, DotProd, SVE, SVE2) + prefetch | `src/simd/simd_dispatch.c`, `src/simd/simd_kernels.c` | `test_simd_equiv` + cross-GCC `arm64-v8a` compile |
| Vulkan (`preTransform`, `VkPipelineCache`, bindless/push/`VK_EXT_descriptor_heap`, `AHardwareBuffer`, ASTC/ETC2, fence recycling) + software fallback | `src/gfx/vulkan_renderer.c`, `src/gfx/atlas_packer.c`, `src/gfx/ui_renderer.c` | `test_gfx_input` + cross-GCC `arm64-v8a` compile |
| `AInputQueue`, `epoll`/`eventfd`, multi-touch, palm rejection, IME/cutout insets, `AChoreographer`, `APerformanceHint_*` | `src/input/input_engine.c`, `src/input/pacing.c`, `src/main_native.c` | `test_gfx_input` + cross-GCC `arm64-v8a` compile |
| ADB setup scripts & isolated `root-lab/` | `scripts/{setup_adb.sh,collect_telemetry.sh}`, `root-lab/{binder_probe.c,io_uring_cache.c,affinity_governor.c,Makefile}` | `root-lab` C23 compile + excluded from APK |
