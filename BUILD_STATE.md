# GNU23 migration and Home appearance

## GNU23 integration after 9ffbf16

The source and device comparison for this pass uses GitHub main at
`9ffbf16b38ef348e4d9bf784e8501058c8eb4c75`. The older, frozen regression
vectors remain pinned to `52ef49b`. Both APKs keep their package names,
SDK levels, CPU baselines, signing paths and separate icon downloads.
Local APKs use a test certificate. Public signing runs on main.

### Changes

* Home input now sends a single contact event for motion, hold cancellation,
  swipe release and edit badges. The Android adapter checks app identity
  before asking to remove an item. Native plans also cover folder paging,
  dock edits, Library section placement and search gestures.
* GNU23 prepares the Home palette and glass sampling records, including
  the folder backdrop, optical padding, tint and navigation blur. The
  navigation worker reuses its record only after the previous job completes.
  Renderer detection probes EGL and GLES dynamically and caches the result.
* Native code handles customization edits, color selection, widget placement,
  the widget feed, Control Center editing, Gallery search and gestures,
  calculator history, weather formatting and Mini App task decisions.
  Legacy adds native input, rendering decisions, motion and dock logic.
* Optional Android tracing records named sections for Home input, frame
  planning, lenses, texture generation, Library glass, icon batches and
  search. The regular library resolves the hooks on load. The scopes carry
  fixed labels and no search strings. Standalone Legacy has no trace dependency.

### Checks

The normal, sanitizer and static musl host suites passed. Both APKs built
with GCC in GNU23 mode. The regular libraries passed API 26 import, CPU,
16 KiB alignment and export checks. The four Legacy libraries passed
freestanding checks. All 129 original static native declarations remain.
The pinned host comparison passed 330 rows and 2,125 fields with zero
measured delta. The reference and optimized glass tests compared 2,600,682
pixels byte for byte, including a sanitizer run.

After `bash build.sh`, run `bash tools/test-bridge.sh` with a JDK and the
Android 36 platform jar. CI runs these tests with JNI checking. They cover
widget editing, Control Center setup, draft isolation, 65,536 glass sampling
records and 30,000 Calculator keypresses with history restoration. Run
`bash tools/legacy/test-port.sh` to repeat the Legacy comparisons, including
187,467 input samples, 53,766 frame plans, 89,477 motion plans and 12,520
dock edits.

### Scope

The conversion is partial. The Android activities, Views, Canvas drawing,
widget hosting, permissions, IME, storage and parts of application logic
still use Java. The standalone API 1–2 path retains its framework fallback.
Removing these adapters would break existing users. Full native rendering,
a zero-JNI frame loop, proof of zero allocations and the complete age,
device and profile matrix remain open. The full API matrix is in
[PARITY_MATRIX.md](PARITY_MATRIX.md).

### Measurements on API 35

The test used a disposable x86-64 emulator with two virtual CPUs, 2 GiB RAM,
SwiftShader, 720 × 1280 and Full rendering on the software Canvas. It kept
a two-item folder and the rendering choice across in-place installs.
A slow icon download previously occupied the sole worker used for the
folder lens. It now runs separately, shares a pending transfer across
Home recreation and checks that icons are still enabled before applying.

Medians below use three fresh processes per APK. Each process had a warm-up
swipe pair and one measured pair. The arrangement time is the launch log's
`arranged` milestone with cached icons. For search, run
`ANDROID_SERIAL=emulator-5554 bash tools/simd/android.sh` after building.
The separate ART probe uses the APK's code, 512 synthetic items and
personalization off. It times the first index construction after label
folding and 1,024 searches after 128 warm-ups in each of three new VMs.

| Metric | 9ffbf16 | This build |
| --- | ---: | ---: |
| Home arranged | 143.51 ms | 99.74 ms |
| First search index | 0.573 ms | 0.499 ms |
| Search p99 | 16.561 µs | 14.878 µs |
| Presentation interval p99, gaps below 500 ms | 134.93 ms | 129.29 ms |
| Presentation interval p99 during continuous submissions | 35.04 ms | 35.36 ms |
| Process PSS | 46,240 KiB | 48,877 KiB |
| Process RSS | 177,044 KiB | 176,528 KiB |
| x86-64 native library | 471,264 bytes | 543,656 bytes |

The first interval row includes delayed draws after motion settles. The
second excludes consecutive submissions spaced 100 ms or more apart.
Both use actual SurfaceFlinger presentation timestamps. At 59–63 intervals
per run the p99 is a maximum. The continuous swipe difference is small
and does not establish a speedup. The opt-in trace also caught a 185 ms
folder lens operation on the background worker. A separate scheduling
capture found a 110 ms operation with 41 ms on CPU. Slow lenses remain
possible. No per-process dmabuf measurement was available.

Android tracing on the final debug build captured 42 Home input events,
100 frame plans, three lens jobs and five searches. The median native
frame plan was 12 µs. This excludes Android painting and presentation.
The CUDA harness used separate input sets for each APK, each with three
rounds and five measured metrics. CPU and GPU agreed for 1,024 plans per
set. Only one tuning configuration was measured, so the portable defaults
remain unchanged.

Four of nine final captures matched pixel for pixel at x=0–719 and
y=60–1179. These were page two, Themes, Settings and Calculator. Home,
the shortcut menu and the folder include a live clock and its reflection.
Search and Library have recent suggestions that changed with use. I also
checked the edit badge, cancellation, both glass styles on a folder and
the light and dark confirmation dialogs. This is partial visual coverage.
The emulator crash log contained an earlier failed standalone benchmark
that created Home without a main Looper. The corrected harness initialized
the main Looper before creating Home and completed all six benchmark runs.
No launcher crash was observed in these checks.

## Previous pass at 9ffbf16

### Integration

The reference is GitHub main at `52ef49b37a6c8544feb4fc6981674d7a099f7d7a`.
The initial audit used an older checkout. After fetching nine changes, the
new comparison used the signed APK, source and build contracts at this
revision. The separate verified icon download and four-worker renderer
remain in place. The public build contains no private icon archive.

* Both APKs use GCC with `-std=gnu23`, strict floating point, per-ABI ISA
  baselines, LTO and identical code folding. The fallback flag switches to
  GNU ld without LTO, PGO or ICF. The previous Android SDK levels and ABI
  sets are in [the matrix](PARITY_MATRIX.md). The Legacy native library
  stays freestanding because there is no API 1 NDK sysroot.
* Theme presets, validation, history, import and export, material plans and
  Home tints run in GNU23. Java binds plans to Android Canvas, bitmap
  shaders, views and system APIs. Legacy batches catalog, layout and
  search operations and keeps the early Android fallback. Native search
  dispatches by CPU features. Glass sampling reuses work across pixels.
* A photo uses its original brightness unless the user adds a wash.
  Brightness is sampled at load time. Moving wallpaper is optional and
  uses the page coordinate in the existing frame buffer. Static motion
  follows the page divided by the larger of three or the last page index.
  The crop is capped at 24 percent. It stays still on one page and with
  reduced motion. Android's wallpaper setting is untouched.
* The folder takes a reduced copy of Home on open, before dimming. The
  outside scene is softened and dimmed. A separate lens samples the
  undimmed scene. The original material uses a thin adjustable tint.
  Launcher glass uses the dock's day or night tint and directional rim.
  With blur disabled the wallpaper is the optical source. Opaque custom
  finishes and the low-memory profiles still take priority.
* Local APKs used an isolated test identity. Release signing stays in the
  existing GitHub deployment environment. No physical device was used.

### Verification

The normal build and `GLASSYASS_FALLBACK=1` built all three main ABIs and
all four standalone Legacy ABIs. The main libraries passed JNI export,
API 26 import, hardening and alignment checks. Legacy had no dynamic
library imports. No Android 1 platform jar was available locally, so
the Legacy source check used the API 36 boot class path. Desktop GCC
profile generation and consumption passed. Android profile training
needs matching Android instrumentation libraries and device profiles.

* `bash test.sh`, its sanitizer and musl variants, and the source contract
  checks passed. The 129 original native signatures remain. The pinned
  oracle and port matched 330 vector rows with 1,506 exact fields and
  619 bounded fields. Maximum sampled error was zero.
* The old and new customization implementations matched 6,587 snapshots
  and 25,200 import mutations. The API 35 x86-64 Android Canvas harness
  matched 2,340 bitmap pairs exactly, including resizes and four densities.
  The emulator ran with 2 GiB, two virtual CPUs and SwiftShader. A fresh
  install and an in-place update were exercised there. Widget placement,
  update feed and icon pack host tests passed.
* The launcher comparison used identical 720 × 1280 emulator dimensions.
  The 11 editor preview crops at (61,210)–(659,420) matched pixel for
  pixel. Whole screens differed, including the live clock, suggestions
  after interactions and the updated light controls. The settings launch
  capture only shows the splash screen. It does not verify every pane.
  Manual checks covered light and dark confirmations, light and dark
  wallpaper, movement, and both glass modes in a user-created folder.
* Legacy layout tests compared 117,450 plans. The additional JNI harness
  exercised 50,000 geometry cases, 16,817 apps, 2,254 queries and 804 docks.
* The host CUDA suite passed nine tests including a 1,031-plan CPU/GPU
  comparison. Eighteen host probes agreed on scene and search output.
  The portable tuning header remains the default. CUDA is host-only.

### Remaining gates

Full native replacement is incomplete. Android Views, Canvas, system
services and input still use Java and JNI. No all-native Vulkan or GLES
backend, zero-allocation guarantee, zero-JNI trace or complete screen
parity is claimed. The View implementation remains until the migration
gates pass. The API 1–2 fallback still needs Java. API 1, 26 and 36
runtime behavior, real ARM SIMD paths, work profiles, physical device
latency, battery, dmabuf and the complete device matrix are unverified.

### Measurements

Three independent app starts per APK on the API 35 emulator used a warm-up
swipe pair and one timed pair per start. SurfaceFlinger presentation
intervals exclude idle gaps of 500 ms or more and invalid timestamps.
With only 44–48 intervals per run, p99 is effectively the slowest sample.

| Median of three runs | GitHub 52ef49b | Local candidate |
| --- | ---: | ---: |
| Presentation interval p99 | 35.82 ms | 40.06 ms |
| Process PSS | 41,329 KiB | 41,453 KiB |
| Process RSS | 170,104 KiB | 170,228 KiB |
| x86-64 native library | 264,056 bytes | 471,264 bytes |

The measured frame tails were mixed, ranging from 33.97 to 48.20 ms before
and 35.33 to 40.96 ms after. This run showed no reliable improvement in
whole-launcher frame pacing. The native library grew. For the host synthetic
library search at zero prefetch, p50 was 15.37 µs with scalar KMP, 6.19 µs
with SSE4.2 and 5.64 µs with AVX2. All three produced matching results.
The glass reference and optimized builds matched 2,600,682 pixels in both
normal and sanitized runs. The CPU and CUDA searches agreed for 1,024
candidates on the host data and on the measured emulator metrics. No
Android search or cold-index sample was supplied to the model, so the full
five-metric device score remains unavailable.
