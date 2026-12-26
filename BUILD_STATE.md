# GNU23 migration and Home appearance

## Integration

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

## Verification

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

## Remaining gates

Full native replacement is incomplete. Android Views, Canvas, system
services and input still use Java and JNI. No all-native Vulkan or GLES
backend, zero-allocation guarantee, zero-JNI trace or complete screen
parity is claimed. The View implementation remains until the migration
gates pass. The API 1–2 fallback still needs Java. API 1, 26 and 36
runtime behavior, real ARM SIMD paths, work profiles, physical device
latency, battery, dmabuf and the complete device matrix are unverified.

## Measurements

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
