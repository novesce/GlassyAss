# GlassyAss parity matrix

**The GNU23 migration is partial.** The frozen source and numeric contracts
use `52ef49b37a6c8544feb4fc6981674d7a099f7d7a`. The latest side-by-side
comparison uses `38420c323285b23c1a5fef32a36dec23da3e89ec`. See
[BUILD_STATE.md](BUILD_STATE.md) for the actual APK tests, measurements
and platform limitations. The acceptance matrix below still applies.

## GNU23 coverage added since 38420c3

| Area | Checks | Remaining boundary |
| --- | --- | --- |
| Home and Library | `dialplan` tests alignment, flags and draw decisions. `cards` checks stable mesh indices. `ShelfRound` compares actual filtered Android RGBA output, including alpha holes. | Android owns Views, window surfaces, accessibility, Canvas calls and display timing. |
| Startup and memory | `startup.py`, `pacing.py`, allocator mappings and repeat launches on the API 35 emulator. | No phone, OEM driver change, battery or workload guarantee. |
| Search, folders and widgets | Stable result prefixes, chip positions, drag gaps and changed filter masks. | Provider data, text layout, IME and view updates remain managed. |
| Settings and Mini Apps | Batched material samples, Gallery ranges, Calculator deltas and Weather labels. | Android media, networking, Unicode fallback, controls and activities remain. |
| Legacy | Combined dock projection and page changes compared to the fallback including 20,000 page transitions. | Legacy still has Java platform code and the API 1 fallback. |

## GNU23 coverage added since 65e432e

| Area | Checks | Remaining boundary |
| --- | --- | --- |
| Home and Liquid Glass | `dialplan` covers element selection, page transforms, live controls, hosted widgets and drag poses. `material` checks both packed texture plans. The Android software Canvas comparison covers all 2,340 finish combinations and the glass plane suite compares 450 complete outputs. | Android still executes Canvas commands, bitmap lifecycle and view invalidation. |
| App Library | `library` and `shelf` cover batched geometry, interval reuse and hit testing. `tools/simd/android.sh --shelf` compares the APK texture against the previous eager draw, including worker races and memory trims. | Platform animations and GPU upload timing on physical devices. |
| Folders, widgets and shortcuts | `folder` and `widgets` cover badge positions, motion, folder menus, slot transforms and provider sizing. | RemoteViews, IME and actual widget providers. |
| Preferences and App Lock | `preview`, `setting_plan`, `custom` and `indicator` cover preview draw commands, color selection, panel rows, placement and glyph math. | Android dialogs, accessibility and OEM resources. |
| Control Center and Mini Apps | `control_layout`, `control_settings`, `control_edit`, `gallery`, `weather_plan`, `mini`, `mini_history` and the bridge checks include native drawing plans, calculator operations and weather summaries. | Device services, real accounts, network and photo permissions. |
| Legacy | `tools/legacy/test-port.sh` compares native workspace operations with the fallback. Both paths build for all four Legacy ABIs. | API 1 still needs its Dalvik fallback. The oldest images were unavailable for runtime comparison. |

## GNU23 coverage added since 66265b3

| Area | Checks | Outstanding coverage |
| --- | --- | --- |
| Home | `contact` samples cubic and quintic settle positions in both directions, including intervals marked safe to omit. The Android callback still services input, holds, clock and visibility changes. | Physical device refresh-rate and buffer timing |
| Catalog | `label_cache`, `LabelsTest`, `AppIconTest`, `icon_cache` and `memoryplan` cover damaged snapshots, language and revision changes, UTF-16, individual overrides, deferred copies, reuse masks and window sizes. | OEM resource overlays, work profiles and large installed catalogs |
| Library and folders | `library`, `shelf` and `folder` cover panel geometry, cached rows, clipping, page recycling, indicator, hit testing and edit motions. | Physical device fast-scroll and drag sessions |
| Settings and Control Center | `setting_plan`, `custom`, `control_layout`, `control_settings` and `control_edit` cover slider plans, projection, tile positions and state. | OEM services and permission dialogs |
| Legacy | `legacy_port` compares imported dock edits and incremental search against the Java fallback. | Actual API 1 and API 2 devices |

## GNU23 coverage added since 9905630

| Area | Native paths and verification | Remaining device checks |
| --- | --- | --- |
| Home | Catalog identity and role filtering, UTF-16 search batches and saved-order decoding. Checked index construction, queries, folder restoration and page navigation. | Work profiles, OEM labels and unusual historical preference exports |
| Gestures | Panel routes, search geometry and submission policy, swipe and edit decisions, precomputed launch bounds | Interrupted system transitions, split keyboards and physical gesture navigation |
| Settings | Page restoration, choice and menu plans, bulk actions, card geometry and color planning | Rotation, accessibility fonts and every theme combination |
| Widgets | Binding and restore plans, picker, resize and drag geometry, photo results and feed layout | Real provider callbacks, cancellation and third-party widget restore |
| Mini Apps | Gallery selections, viewport and restoration, Weather local timestamps and range geometry | Photo permission changes, live forecast variations and locale-specific UI |
| Legacy | Grid, dock, style, platform choices and compact catalog. Host JNI differential coverage includes invalid inputs. | Physical API 1–2 and 32-bit devices, oversized legacy keys |
| Glass | Strip reuse, strided and ring blur, destination reuse and page return. All 48 radii checked, including replicated edges and guarded row padding. | Device-specific thermal and scheduler effects, hardware SIMD and compositor behavior |

Regular and Legacy builds use GNU23 for native code. Android framework
binding, Views, callbacks, IME, widget hosting, some application logic and
the API 1–2 fallback still use Java. Full UI replacement, exhaustive visual
parity and zero JNI or allocation during every hot path remain open. Keep
the existing Java paths until their replacements satisfy those gates.

## GNU23 coverage added since 9ffbf16

| Surface | Tested natively or through the host bridge | Coverage still needed |
| --- | --- | --- |
| Home | Hold deadlines, tap slop, swipe release, cancellation, edit badges and palette decisions | Touch sampling on physical devices, multi-window and package change races |
| Folders, Library and dock | Page and drag decisions, pinned entries, category layouts, gestures and 65,536 glass plans | Full animation comparisons across densities, wallpapers and scroll speeds |
| Appearance and Control Center | Draft transactions, undo, color edits, picker order, control bounds and permission setup | OEM permission screens, accessibility focus and external editors |
| Widgets and Today | Grid placement, resize handles, drag and restore, photo slots and feed plans | Live third-party providers, profile locks and reconfiguration |
| Mini Apps | Gallery search, decoding and zoom, weather reports, city order, task decisions and Calculator history | Android permission changes, process death and network conditions |
| Legacy | Native input, motion, geometry, frame and dock plans compared with Java | API 1 and 2 fallback, low-memory hardware and non-x86 devices |

The original binary contracts below describe their pinned revision. The
regular build now uses layout word 21 for Android touch slop. The new
contact path reserves −18 for cancelling a scheduled hold and −19 for an
edit badge release. These are consumed by Surface. Existing Home events
keep their values. Pane planning extends the 19 optical words with nine
derived fields. Only the optical prefix is passed to the lens algorithm.
The loader additionally requires `JNI_OnLoad` and `JNI_OnUnload` to manage
optional Android tracing, checked separately from Java native declarations.

## Deployment contracts

The two manifests, `build.sh`, `legacy/build.sh` and `.github/workflows/android.yml` at the reference commit define support. There is no Gradle SDK declaration. Compile SDK below means the default platform jar, independently of the build-tools/NDK version. Both manifests omit a maximum SDK.

| Artifact / layout | Package | minSdk | targetSdk | compile SDK | Native payload |
|---|---|---:|---:|---:|---|
| GlassyAss, regular and embedded Legacy | org.glassyass.launcher | 26 | 36 | 36 | libglassyass.so including legacy/native/fast.c |
| GlassyAss-Legacy, standalone | org.glassyass.launcher.legacy | 1 | 36 | 36 | libfast.so, with Java fallback |

| APK | ABI | Frozen CPU baseline and linkage |
|---|---|---|
| Main | arm64-v8a | ARMv8-A, fixed x18, no outline atomics, aarch64-linux-android API 26 |
| Main | armeabi-v7a | ARMv7-A Thumb, AAPCS Linux softfp, VFPv3-D16, no assumed NEON, arm-linux-androideabi API 26 |
| Main | x86_64 | x86-64 generic, global stack guard, x86_64-linux-android API 26 |
| Standalone | armeabi | ARMv5TE ARM mode, AAPCS Linux soft float |
| Standalone | x86 | i686, 32-bit, stack realignment |
| Standalone | x86_64 | x86-64, 64-bit |
| Standalone | arm64-v8a | ARMv8-A, fixed x18, no outline atomics |

* Main has no x86 or armeabi payload. Standalone ships armeabi with no separate v7a directory. The ABI set is per APK. Do not infer universal native availability at every API from the union.
* Main builds against API 26 CRT and Bionic stubs, including libm and libjnigraphics. Check each final ELF and runtime dispatch on appropriate hardware. Source flags alone do not verify instruction safety. Standalone uses a freestanding JNI table, no CRT/Bionic dependencies, no DT_NEEDED or TEXTREL. The reference has no API 1 NDK link sysroot. Its base Java boot class path prefers the API 1 jar with platform fallback, modern helpers compile against 36. Preserve single DEX 035, UTF-16 resources, API 1 D8 floor, density/screen declarations and legacy Back behavior.
* Main explicitly sets `extractNativeLibs=false`, `allowBackup=false`, hardware acceleration true on the application and false on Home. Standalone leaves extraction and backup unspecified. Preserve uncompressed native entries and 16 KiB zip alignment. Main local build signs and verifies, standalone local build outputs unsigned. Release workflow signs both, explicitly enables standalone v1 and verifies from API 1. Check effective v1/v2/v3, signer continuity and upgrade on final artifacts. Do not infer effective schemes from apksigner defaults.
* Verify API 1 and 26 floors separately, target 36 and latest available, including both sides of each applicable split below. Every row still needs platform evidence unless separately recorded. New dynamic NDK entry points require runtime version and symbol checks plus exercised fallbacks. No assumption that API 1 can invoke a modern API-level probe.

| API or boundary | Reference route to preserve and exercise |
|---|---|
| Standalone 1–2 | Workspace early Canvas, javaPlan, hardware keys / focus. No native load or IME service required. |
| Standalone 3–20 | Try libfast, catch loader/permission failures, lazily resolve SoftKeys, retain simple animation path. |
| Legacy 21+ | Optional MotionEffects only when accelerated, visible, enough memory/CPUs, power and animation settings permit. Check disabled transitions and missing services. |
| Main 26 | Existing Home/default settings fallback, classic system UI flags/insets, shortcuts, adaptive icon layers, notification listener, Android widgets, old media/bitmap decode and signing APIs. |
| 27–28 | ControlMusic 27 branch. At 28 check signing info/long versions, ImageDecoder vs BitmapFactory, accessibility headings and panes, telephony, widget reconfiguration. |
| 29 | HOME role with Settings fallback, navigation contrast, thermal callbacks, internet/Wi-Fi panels, media volume/thumbnail, retained drawing and library hardware Canvas fallback below 29. |
| 30 | Window context, bars, display cutouts and IME insets/animation vs resize, overlays, legacy library behavior, media handling. Check package visibility queries. |
| 31–32 | Optional widget configuration and size lists, installer user action and mutable result intent. READ_EXTERNAL_STORAGE capped at 32. |
| 33 | READ_MEDIA_IMAGES, Back dispatcher and receiver registration branches. Exercise deny and retry. |
| 34 | Selected photos, full and revoked grants, reselection and empty results. |
| 35–36 and later | Legacy viewport/insets branch at 35, enforced edge-to-edge cases, resize, rotations and return from system dialogs on both packages. Target remains 36. |

## Surface and API acceptance matrix

**All rows require Android interaction and visual verification.** V indicates only a sampled host vector in this directory. Other test names identify existing source suites for follow-up, without claiming a run. Class names refer to `src/org/glassyass/launcher/` unless marked Legacy. Repeat relevant flows after process death and upgrade, with gesture and button navigation, portrait/landscape, cutouts, folded/tablet windows, RTL, scaled type, light/dark/scheduled modes, custom wallpaper and reduced motion. Check permission refusal, revocation and absent handlers.

| Surface / source | Behavior to preserve | Host evidence or remaining dependency |
|---|---|---|
| LauncherEntry, Home, Welcome | MAIN/LAUNCHER no-history trampoline, MAIN/HOME/DEFAULT/LAUNCHER_APP, singleTask, clear task, excluded from Recents, chooser, repeated Home, first-run five pages, skip/replay/upgrade | Activity/task and role tests |
| Home, Catalog, HomeOrder | Worker scan, package add/change/remove, exported activities, locale order, dial/smsto/https/mailto handlers, store, Google/Games folders, first paint and incremental icons | roles, desk, memoryplan, package changes |
| Surface, SettingsPreview | Dock and page pitch, caption bounds, search pill, indicator fades/hold/repeat, page effects and overscroll, density, cutouts, RTL rail and dual widget slots | V grid, edges, scene, paging, fling, curves. core, indicator, preview, dialplan |
| PanelHost, Swipe, EditMotion | First/last edges, vertical routes and overrides, settle, resume, cancellation, multi-pointer handoff, velocity, edit wobble, haptics | V panel, motion. panels, real input stream |
| EditBar, ShortcutMenu, HomeOrder | Blank edit, icon hold 300 ms, 16 dp drag, insert after 650 ms, edge dwell, pin/unpin/reorder/full swap, grouping, minus, uninstall confirmation, system and shortcut exceptions | desk, core, launch, persistence |
| FolderPages, GlassPane | Open/close, rename, membership, remove, page, reorder, drag cancel, backdrop blur, hosted-widget exclusion, transform and bounce | folder, blur, Android interpolators |
| HomeSearch, Catalog, LaunchZoom | Fold NFD/remove marks and ROOT lowercase, visible-only suggestions, usage/recents, history chips, IME pull, locate folder/page and pulse, QR scanner fallback | V pre-folded UTF-16 ranking, search margins, focus, row arrival, locate. find, search, IME and normalization remain |
| LibraryShelf, LibraryGlass | Group previews, full categories, custom group order/rename/assign, recent and hidden cards, alphabetical list, ICU rail/haptics, pull/search, scroll restoration and rebound | V library geometry, pull/spring. sections, shelf, cards |
| Home, LauncherEntry, LaunchZoom | Launch from dock/grid/shortcut/folder/library/search, source rect, handoff, instant mode, app info and missing target, shortcut host permission | V launch samples. launch, system task/transition |
| ZeroPage, WidgetSlots, WidgetEditor | Clock/calendar updates, widget search, bind/configure/deny/reconfigure, delete IDs, move/resize/handles/swap/cancel, page vs widget scrolling | V placement and ZeroPage formulas. widgets, WidgetEditorTest, provider lifecycle |
| PhotoWidget, Gallery | Photo slot import/replacement, sampling/cropping, albums, file/folder search, grid zoom, partial access and permission UI | widgets, mini, MediaStore |
| Artwork, IconPack, IconCache | Adaptive masking and fallback plate, live icons, personal override, verified external icon pack and reset, cache invalidation and worker publication | V synthetic cache bytes. AppIconTest, IconPackTest, roles, icon_cache |
| SettingsHub, SettingsPreview | Default Home, General, style, grid shrink confirmation, placement, labels, app names, search, library, Mini visibility, animations/transitions, force reload and restore | prefsmodel, preview, local upgrade |
| Customize, Look, LookPreview, ColorPicker | Seven presets, eight drafts, hold compare, undo/redo, apply/cancel, linked/independent surfaces, widget and icon styling, swipes, color reset/hex | LookTest, GA1 round trip and visual previews |
| GlassOptions, Coating, Textures, LiteFinish, LauncherRim | Wallpaper, Pear and Launcher optics, rims, gradients, 13 patterns, imported images and deletion across looks, blur/scrim, light/dark/system/schedule | V sampled blending only. textures, launcher_glass, box, blur, scene_cache |
| PowerBudget, SoftwareDisplay | Auto Legacy at smallest tier, manual Legacy/regular Fast return, Aero/Frost/Full, memory/thermal/visibility trimming, Canvas fallback | power, memoryplan, scratch, real devices |
| Catalog, Guard, LockPanel, LockIndicator | Hidden vs concealed, protected access and disclosure, device credential, cancel/stale result, relock, screen off/unlock, secure previews, launch from every entry | Guard applies only to launcher actions. Validate Recents and accessibility exposure |
| Mini, MiniTask | Separate singleTask roots for Settings, Themes, Lock, Games, Controls, Apps, Calculator, Gallery, Weather. Hide/show, cold task restore and guarded previews | mini, Recents and Back |
| Calculator, Weather | Keypad, state and errors. City search, units, saved forecasts, refresh, delete, offline failure and attribution | calculator, mini, network/UI |
| ControlPanel, ControlEdgeWindow, ControlPosition, ControlBackground | Edge location, hide vs disable, foreground/background overlay, protection and permission revocation, own chosen image, control/music/connectivity pages, pull/dismiss | V pager math and snaps. control_edge, control_layout |
| ControlSettings, ControlEditor, ControlEditorPicker, ControlEditorPreview, ControlGlyphs | Setup, preview, recorder shortcut, permissions, battery/autostart settings, 12 slots, swap/remove/save, app lock and hidden rules, accessible reorder | V switch track. control_edit, control_settings, ControlEntryTest |
| ControlActions, ControlMusic | Torch/camera, brightness/timeout/rotation/write settings, volume/silent, Wi-Fi, Bluetooth, airplane, data, hotspot, sync, battery/display, media keys vs opt-in sessions/progress, filtered listener | toggle, controls, provider and hardware state |
| Updates, UpdateFeed, Updates.Result | Job schedule/manual check, feed parsing, version and signer validation, install permission, PackageInstaller confirmation/result/failure | UpdateFeedTest, installer and network |
| Preferences and migration | Preserve home order JSON, dockPins, guard/hidden/concealed sets, overrides, usage, widgets, looks/assets, update preferences and Legacy activity preferences including newline pins. Confirm reset explicitly | Upgrade from populated reference install. No general backup/export UI identified |
| Accessibility and profiles | Pane titles, headings, live regions, focus order, hidden descendants, rail scrolling, slot movement, edit badges and Recents behavior | No dedicated cross-user catalog/work badge or notification-count pipeline identified. PackageManager scan and myUserHandle shortcuts. Work-profile behavior unverified |
| Embedded Legacy | Auto/manual switch, independent pins/style, Regular Home return, shared locks/private filtering and icon policy | V legacy plan. Integration required |
| Standalone Legacy Home, Workspace, SoftKeys, MotionEffects | Baked dock and wallpaper, four pins, paging, vertical list, search/IME, palette, size/columns/names, heap-bounded icons, manual update. Separate package without regular widgets, lock, packs, Mini Apps or updater | V legacy plan. PlanTest and early-API fallback/device tests |

## Frozen binary boundaries

These are in-process contracts in the original code. No cross-process launcher ring or GPU atlas format was present. Maintain native byte order, 32-bit int/float words and the original view/worker lifetimes. Never persist JNI pointers or ABI-dependent opaque state. New transports need explicit versioning and conversion at these boundaries.

| Producer / consumer | Format |
|---|---|
| Home.size ↔ native/bridge.c | 41 int32 words. 0–13 width, height, top, bottom, left, right, columns, pill width, tablet tier, fold, RTL, labels, percent, widget mask. 19–20 effect/slop, 28–29 rows/offset, 30–37 two col/row/w/h requests, 38 edit hint. Return 14–18 label/icon/pins/cols/pitch, 21–26 shelf, 27 cell height, 30–37 resolved slots, 38–40 rows/y/x. Folder flags one byte per item. |
| Home.touch, Surface ↔ home.h, dialplan.h | Event IDs 0–10, action IDs −1 through −17, positive or zero app slots. Milliseconds to monotonic ns. Scene 192 × 32 bytes, 8 floats kind/slot/x/y/w/h/alpha/flags. Kinds 1–10, at most 191 draws. Last entry carries the repeat interval in whole microseconds in kind, locate slot/scale/dim, wallpaper displacement and overhang in w/h, haptic in alpha and wait ms in flags. Parallel rows 192 × 128 bytes, 32 floats, visible/moving/pose[3]/center[2]/caption[2] then kind union at word 9. |
| Launch and dials | Launch box six ints, zoom 181 × 8 floats at 1 ms, L/T/R/B/radius/icon/dim/alpha. Minute 60 × 5 floats, date 34. |
| Catalog.SearchIndex ↔ search_direct | 8-byte aligned native buffer. Six int32 fields 0x53495801, bytes, n, UTF-16 units u, max query q, metrics 0/1. Order[n], exclusive ends[n], optional opened int64[n], hit scratch 16n bytes and uses int32[n], KMP int32[q], query uint16[q], labels uint16[u], final n tier bytes only without metrics. Exact size 24 + (36 or 9)n + 6q + 2u. Query length separate. Stable input order for ties. |
| Roles, sections and order | role_placement eight opaque bytes per item. sections.h defines 8-word app and 5-word label rows, counters, eight recents, group/member/heading/offer/scratch arrays. desk.h defines 3n restore words and complemented folder markers. Preserve persisted keys separately. |
| PanelHost, ControlPanel, ControlSettings, ZeroPage | Panel frame prefix nine floats kind/progress/panelX/panelY/homeX/scale/homeAlpha/open/ms. Control bounds extent then 9–21 xywh int quads. Pager first three floats shifts, four ints visible/selected/ms/tracking. Switch five floats progress/L/T/R/B plus returned ARGB. Zero layout 58 words, spans at 16 and 37. |
| LibraryGlass, Swipe, FolderPages, HomeSearch, LibraryShelf | Card positions int32 xy pairs plus final reuse interval pair, mesh grid 12, batch 16, float vertices/UV and short indices. Other view-private state sizes queried from native, never portable serialized structs. |
| Home, label_cache.c | Private `launcher-labels-v1.bin` stores a 24-byte header and ordered length-prefixed UTF-16 rows. Maximum 1 MiB, 4,096 rows, 1,024 units per row. Validate context, ordered signature, count, checksum and exact row boundaries. Misses use PackageManager. |
| IconPack, icon_cache.c, scene_cache.c | Verified runtime pack, separate from the app. Packed RGBA_8888 cache planes. launcher-icons.bin magic 0x474149434f4e0001, 32-byte header, 24-byte records, activity high bit for shortcuts, 4096 entries/40 MiB limit. launcher-scene.bin magic 0x47415343454e4502, 304-byte header with 64 key slots, shared rows and hashes, full wallpaper plus glass tail, 1,300,000 pixel bound. Invalid caches must miss safely. |
| Look, optics and Legacy | GA1 followed by 176 comma-delimited signed integers, 41 global and 9 × 15 surface fields, linked mode −1, 1500-character limit. Separate 19-word optics. The six-word settings prefix now precedes three 19-word plans for blurred, sharp and open-folder rendering. Legacy plan takes dp width/height, Q8 density and heap MiB, returns columns/icon pixels/LRU count at bit offsets 0/8/16. |

## Reproduction and gate status

Run from the project root on a Linux host with Python 3, GCC GNU23 and a JDK. Reference checks also need the pinned Git object. Frame checks and negative controls require Pillow and NumPy. Scratch stays under `build/agent0/`.

```sh
tools/parity/contracts.py
tools/parity/verify.py --reference
tools/parity/verify.py
tools/parity/test.py
tools/parity/frames.py BEFORE AFTER
bash tools/test-bridge.sh  # after the regular APK build
bash tools/legacy/test-port.sh
```

* Source check passed for both manifest trees, platform jar defaults, declared ABI lists and 129/129 original static native signatures. This compares declarations, not compiled exports or executed build commands.
* [Vectors](tools/parity/vectors.txt) came from `verify.py --emit-reference` using Git blobs from the full revision above. The script executes all 20 LauncherMath methods and the exact Workspace.java javaPlan body on the host JVM. Remaining references run the original C implementation, including internal search scores, direct batches and synthetic cache writers. The current check runs the C equivalents at O3, reference C at O2, strict FP and contraction off. No APK build. `--compare FILE` checks a saved transcript.
* Both reference and working-tree host comparisons passed 330 rows, 1,506 exact fields and 619 bounded fields, maximum observed absolute error 0. Exact fields include grouped tuples and cache byte strings. `=` requires identical tokens, including hex double scores. `~` permits only finite absolute error ≤ 0.000001. No fast-math approval. The probe exercises seven displays, two pages each, seven settle times, 91 release combinations, 27 ranked queries across three modes and 40 Legacy plans. Input cases and column order are in [probe.c](tools/parity/probe.c) and [verify.py](tools/parity/verify.py).
* Four synthetic gate tests passed, covering negative vector controls, edge pixels, alpha, mismatched sizes, corrupt, missing, extra and empty PNG sets. Supply two PNGs or matching relative paths in two trees. Default thresholds require maximum RGBA delta 0 and luma SSIM 1. SSIM uses area-weighted 8×8 population windows including partial edges. No masks or rescaling. Pair frames by state and elapsed time, fix clock/content/fonts/insets and inspect visually. The separate emulator comparison is documented in BUILD_STATE.md.
* Open gates include complete Java and framework interpolation coverage, text and locale behavior, end-to-end functional parity, hardware SIMD, target ELF/API/ISA and signing checks, real frame diffs, cold index/search/frame percentiles and memory telemetry, hot-path allocation/JNI tracing, GPU fallback and lifecycle verification, device-calibrated tuning and consolidated commit. Host matches establish sampled regression coverage only.
