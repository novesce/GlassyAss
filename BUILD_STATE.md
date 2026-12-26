# GNU23 migration and Home appearance

## Software frame scheduling since 4628c83

- Android traces separated window buffer transfers from UI drawing. On
  the test emulator, most transfer time was in the graphics driver's
  readback and upload. The launcher can avoid submitting redundant frames.
  Android still owns the display queue, fences and CPU placement.
- A GNU23 check uses the existing Linux monotonic spring clock. On direct
  software group returns, one callback can reuse the displayed position
  if the move is less than 3/8 of a physical pixel, the window origin
  rounds identically and the previous sample is at most 26 ms old.
  The spring still runs on absolute time. The next callback, the first
  sample, drag input and the final position never use this shortcut.
- The [CUDA replay](tools/cuda_opt/README.md#software-app-library-rebound)
  checks the 320 timing policies on a host. It selected four holds in
  97 recorded samples. The launcher does not ship CUDA or change its
  Liquid Glass sampling, tessellation or color calculations.
- For software App Library only, Android 12 and later can receive
  [work duration hints](https://developer.android.com/reference/android/os/PerformanceHintManager.Session)
  from the drawing thread. Android 15 and later also receive a preference
  for power efficiency. An unsupported session falls back to ordinary
  scheduling. The session closes when the window hides or the shelf
  detaches. No CPU pinning, governor changes or extra permissions are
  required.

## Software rendering since bed0b10

The prior six-run emulator comparison showed a 0.11 MiB increase in
App Library proportional set size after scrolling. Android's shared system
charge rose by 857 KiB while private memory fell by 720 KiB. Saved memory
maps show higher shares of ART and framework pages, with no corresponding
private increase in those mappings. Compare private memory and heap
allocation alongside PSS when reproducing this test.

- On the direct software path, compatible 512-pixel calendar widgets store
  exact pixel runs and reuse the clock hand bitmap. Each change of owner
  clears just the used regions. Dense calendars, other sizes and recorded
  drawing retain dedicated images. The storage cap is 256 KiB.
- App Library tests both triangles of each cell against icon alpha and
  keeps the mask during vertical rebound. Both triangles are kept wherever
  filtering or a moving icon could expose the glass. The extended mask
  fits inside the existing rectangle buffer. This reduces work submitted
  to software Canvas without changing glass generation or resolution.
- Host checks compared 450 complete glass images against bed0b10. The
  Android shelf test compares 210 frames per run, including fractional
  translation and partial transparency. The clock test checks calendar
  resampling and hand rotation on the shared bitmap. These tests check
  rendering, independent of Android buffer and scheduling delays.

## Rendering and memory since c9eef47

The four performance passes cover Home rendering, App Library, software
glass and appearance editing. Android still manages activities, display
lists, input and bitmap lifetimes.

- Home skips repeated icon preparation for valid cached pages. Software
  clocks share one full-size work bitmap and keep just the populated hand
  regions. Hardware drawing and the fallback keep their original bitmaps.
- App Library sizes its mesh for visible bands and skips offscreen software
  drawing. The 1,259-pixel test uses 32,352 bytes of mesh arrays, down
  from 44,320. Live and pending tiles retain their individual draw paths.
- Single-use glass renders reuse blur storage and process lighting in
  bounded batches. The filter and color calculations retain their order.
- Slider changes update one native field and coalesce previews within
  a frame. Backing pixels for the 13 material tiles fell from 89,344 to
  83,200 bytes. These figures measure buffer storage alone.

Home now uses the application context for the power service. After three
Home recreations in one process followed by forced garbage collection,
the Android 15 emulator retained three destroyed Home instances on build
10058 and none on the local candidate. Eight fixed-time screen comparisons
matched pixel for pixel with the same layout and imported icons.

The GNU23 and CUDA checks matched Java for 21,217,280 reviewed results and
24,412,160 candidate results. CUDA also checked 34,274,688 blur sums.
The candidate sweep exercises expressions outside the shipping native
code. Across both launchers production C and headers now total 27,826
lines including 4,001 generated lines. Java grew by 136 to 23,949 lines
with the Android cache and fallback work. Counts exclude comments and
blank lines.

## Home frames and compact state since 0fb7a83

Home now builds the scene and prepares the Canvas commands in one GNU23
call. Android still owns the display list, views and activity lifecycle.
The catalog batches package grouping, role assignment and search results.
Widget placement, folder motion, Control Center edits, appearance history
and Mini App layout also use native plans. Legacy keeps its Java fallback
on devices without a compatible native runtime.

- The App Library reuses its card buffer for masks after reading the icon
  records. Home keeps two page render nodes. Icon loading and startup
  cache matching need fewer temporary arrays.
- The 13 material tiles use 89,344 bytes of backing pixels, down from
  212,992. This counts tile storage only. Actual process memory depends
  on Android, the screen and the workload.
- Across both builds, production Java fell from 24,069 to 23,813 lines.
  C and headers grew from 26,452 to 27,553 lines, including 4,001 generated
  lines. These counts exclude blank lines and comments. The scanner
  found 343 native declarations, down from 355.

The [migration harness](tools/port/README.md) added 28 reviewed bindings
and retired four. GCC and CUDA matched Java on 21,217,280 results for
the 1,295 reviewed helpers. The scanner found 1,467 candidate expressions,
up from 1,386. The sets overlap, with 74 previous occurrences gone and
155 new ones including indexing and guards. Candidate counts measure
source patterns and do not predict execution time.

Against 0fb7a83, 450 host glass planes and 12 Android lens hashes matched.
The emulator checks also covered 24 glass frames, 24 opaque copies and
48 texture handoffs. With a fixed clock and identical icon data, all eight
sampled screens matched pixel for pixel inside the app area. Android's
status and navigation bars were excluded.

## Native batches and software scrolling since 0dc4d29

The [GNU23 harness](tools/port/README.md) generated 1,636 candidates from
the previous Java source. Of these, 522 have reviewed native bindings
using 460 distinct helpers. This count includes repeated formulas and
expressions that still occur in Java. After removing obsolete helpers,
the regular and Legacy builds have 1,271 pinned functions, up from 835.
That scan of 62 files finds 1,386 candidates, including 205 new
occurrences. Android view callbacks, API calls and compatibility code
still use Java. The scanner counts expressions, not CPU time.

- Surface, folder, widget and control plans batch coordinates and drawing
  operations. The settings gallery shares four backing geometries per
  editor. Power and gesture handlers return several actions at once.
- App Library processes the first visible mesh and its covered faces
  together. A failed batch invalidates the reuse interval. The software
  renderer also requests a full redraw during large shelf rebounds.
  This avoids copying the previous buffer during partial redraws.
- The expanded category reuses one row of item references. The letter
  index reserves one heading per section. Selected setup and dispatch
  units use size optimization with vectorization. Frame and image loops
  keep their speed profile. Host-only CPU options stay off Android.

GCC and CUDA matched Java on 26,804,224 baseline candidate results,
20,824,064 reviewed results and 22,708,224 current candidate results.
The two candidate scans overlap. Native checks matched 450 glass planes
against 0dc4d29. The Android emulator compared 12 lens hashes, 24 covered
frames, 24 opaque copies and 48 shelf handoffs. On one four-swipe trace
at 720 × 1280 with software drawing, Android made 220 buffer reads for
114 Home draws before and 140 reads for 138 draws after. These figures
describe one emulator and do not predict phone battery life.

## UI and memory changes since 673bb78

The two batches started from 2,112 expressions in 62 Android files. Of
those, 624 now use 518 named GNU23 functions, sharing identical buffer
offsets. Sequential glyph reads also replaced 50 repeated index
expressions. Five older references became unused and were removed.

The new scan finds 1,636 candidates, a net reduction of 476. The scanner
also counts arithmetic in new view bindings and checks in compatibility
paths. It reports 342 native declarations, five complete return bodies,
529 partially extractable methods and 1,131 methods for manual review.
Platform callbacks, Canvas calls and the API 1–2 fallback still use Java.

- Home plans retained pages, dial layers, widget positions and glass
  geometry together. Icon scans keep two timestamps per package and
  release decoded jobs as the UI takes ownership.
- App Library reuses its face indices and can restore full coverage
  when an icon changes. Launch animation samples one frame at a time.
- The editor grows its undo storage from four to forty entries on demand.
  Control Center and App Lock use compact programs for drawing icons.
  Legacy reuses the order buffer for search up to 65,536 apps.
- The regular APK stores both unchanged FreeSans files uncompressed.
  This costs about 0.9 MiB in the APK and allows Android to map the fonts
  directly. The previous emulator heap contained two copies of both
  faces after opening App Library. The build checks the font hashes and
  storage method.

The [GNU23 verification harness](tools/port/README.md) compared 13,680,640
results from all 835 shipped functions with Java on GCC and CUDA. A
separate sweep compared 26,804,224 results from the remaining candidates.
Both had zero mismatches. Native tests matched 450 glass planes against
673bb78. The Android emulator matched all 12 lens hashes and checked
covered frames, opaque copies, texture handoff and cache trimming.
These checks cover specific inputs and do not guarantee identical output
on every Android version.

## Batched UI plans since 685aa78

Both integration waves use the [reviewed GNU23 generator](tools/port/README.md).
The 330 selected expressions share 322 named functions after deduplication.
The regular launcher and Legacy build use separate generated headers. GCC
and CUDA each matched 5,275,648 Java results for the shipped functions.

- Home batches folder replay, clock and calendar drawing, icon crop
  placement, menus, insets and sheet layout. Widget pickers pass one
  integer for each row whose visibility changes.
- App Library plans group quadrants, catalog spans, category rows, the
  alphabetical rail and coverage storage. Pane sampling, edge sizing,
  gradient endpoints, bevels and metal texture rows use native plans.
- Control Center, App Lock, welcome pages, customization, Settings,
  Weather and Gallery consume grouped state or layout results.
- Legacy batches sizing, cache limits, layout and the initial frame.
  ARMv5 keeps the integer path. The Java fallback still runs on systems
  that cannot load the native library.

The Android source scan covers 62 files. It found 331 native declarations,
four complete scalar return bodies, 575 partially extractable methods and
1,076 methods without convertible expressions. The 2,112 candidates include
view-type decisions, color selection, array offsets and touch comparisons.
Some are cheaper inside their calling Android method. Others could be
grouped with future icon publication and search work. The scan measures
source constructs. It gives no estimate of time spent executing Java.

The native comparison matched 450 glass planes against 685aa78. The
Android emulator matched 12 lens hashes and repeated App Library coverage,
backdrop and handoff checks. The host also checked 65,536 pane packets,
65,536 gradient layouts and 10,000 Legacy attach plans. These checks cover
specific rendering and behavioral cases. They do not establish battery
life or a frame-time guarantee.

## App Library and source migration since 8c543a0

The Android libraries still use GCC with GNU23 for all seven targets. The
[host migration harness](tools/port/README.md) scans 62 Java sources across
the regular and Legacy apps. It extracts 2,270 scalar expressions including
four complete return bodies. 318 methods are native declarations. 588
methods have partial candidates and 1,055 require manual work. Nothing in
the candidate directory goes into a release automatically.

The Java corpus yielded 37,191,680 matches each for GCC and CUDA, including
edge values and signed-zero cases. Changing one expected result made both
checks fail. Six host compiler configurations passed the same corpus. The
ranking measures synthetic host code. It cannot predict phone battery life.

The software App Library checks only the cards that actually remove mesh
faces from this frame. A 16-byte list shares the native direct buffer.
Uncovered bands use a contiguous index rebase. Partial bands retain their
original ordering. A fully opaque, stationary cached backdrop can replace
destination pixels directly. Alpha transitions keep their original blend.
There is no new bitmap cache or device CUDA requirement.

Host geometry tests cover 6,000 frames. The reference comparison matched
450 glass planes and all 12 repeated Android lens hashes. Each emulator
round also matched 24 icon coverage renders, 24 opaque backdrop copies
and 48 texture handoffs. The tests cover specific rendering paths. Android
filtering and emulator CPU scheduling still cause long frames. No global
frame rate or energy improvement has been established.

## Drawing buffers and startup since 38420c3

Home now uses one Android-owned direct allocation. GNU23 defines a 64-byte
aligned, 30,720-byte window with 192 touch commands and 192 drawing rows,
including the reserved metadata rows. Both slices retain their owner.
The normal path resolves one buffer per frame. Older two-buffer callers
still work. No direct address outlives its JNI call. Android still owns
Canvas, the compositor and window buffers. This is a partial migration.

On the direct software path, the Library reads the actual RGBA icon
planes at layout. GNU23 builds 12 row masks per card, excluding transparent
pixels and guarding both filter taps and the destination edges. Only whole
quads behind static opaque icons can be skipped. Retained vertices and UVs
are unchanged. Slides, zoom, live icons, pending or changed artwork,
fallbacks and color filters retain the original drawing path where needed.

The same-boot cache records only confirmed software rendering. A different
boot or OS fingerprint, missing boot counter or absent entry takes the
normal driver path. The first run still pays for the probe. The update job
is scheduled after the initial launch burst. On software Library settle,
a rate-limited worker asks supported Android allocators to release unused
pages. No kernel parameters or global allocator decay settings change.

### Measurements

Compared published 10052 to a locally signed integrated build on the
same disposable Android 35 x86-64 emulator. Full Liquid Glass, 720 × 1280,
SwiftShader, two vCPUs, a 160% host CPU quota and the same synthetic
catalog. There were no thermal pauses in these timed runs. Physical phone
performance, energy and first installation were not measured.

| Measurement | 10052 | Integrated |
| --- | ---: | ---: |
| Home creation, median ms | 57.94 | 39.76 |
| Home arrangement, median ms | 103.03 | 83.39 |
| Glass availability, median ms | 101.96 | 76.33 |
| First populated draw start, median ms | 151.91 | 140.23 |
| Home PSS after launch, median KiB | 33,660 | 30,080 |
| Library PSS after opening, KiB | 48,182 | 40,420 |
| Library PSS after scrolling, KiB | 43,293 | 39,764 |
| Library PSS on reopen after running trim, KiB | 51,124 | 40,104 |
| Vertical swipe interval p50, ms | 34.67 | 33.80 |
| Vertical swipe interval p95, ms | 55.34 | 55.30 |
| Vertical swipe interval p99, ms | 65.67 | 65.56 |

Startup uses seven baseline and nine candidate process restarts with
warm caches. The clock starts inside Home and excludes process creation
and compositor presentation. Library uses one snapshot sequence per APK
and four pairs of 240 ms swipes with 206 and 222 active presentation
intervals. Tail latency was effectively unchanged. Android filtering,
blending and buffer copies still dominate the software profile. Treat
these figures as observations on one emulator.

In the previous measurements, Library PSS rose even though live native
heap allocations changed by less than 16 KiB. Here the baseline memory
maps showed roughly 4.6 MiB of transient allocator mappings after a slide.
These disappeared on subsequent scrolling. The 3,600 KiB software backdrop
and 1,880 KiB mixed glass texture were live, separate from those transient
pages. The three system display buffers were unchanged. A trial moving the
EGL check to a worker had a 166.74 ms median draw start and was discarded.

### Checks

* The emulator compared 24 full and compacted software frames per process,
  including near-opaque holes, scaling and clipped bands. All matched byte
  for byte. In six alternating 61-sample comparisons the single-card CPU
  median fell by about 8–9%. This excludes the rest of the scroll frame.
* 48 shelf textures per run, 2,340 material comparisons and 450 complete
  glass planes matched. Nine screens were also inspected side by side.
  Clocks, keyboard state and asynchronous blur can change between captures.
  The settled Settings bar matched in repeated checks against signed 10052.
* Normal, sanitizer, musl, JNI bridge, Legacy differential, parity, ABI
  and fallback build checks cover the additional native paths. Original
  JNI declarations are retained. See [PARITY_MATRIX.md](PARITY_MATRIX.md).
* Host CUDA checked the CPU frontiers for startup and pacing. Thirty
  GNU23 host probes shared a digest, the tuner scored 1,024 candidates,
  and all 16 glass kernel variants matched the reference. No host-only
  compiler or ISA settings were applied to Android. See the
  [measurement instructions](tools/cuda_opt/README.md).

## GNU23 UI and renderer work since 65e432e

The native toolchains use GCC GNU23 across all three regular and four
Legacy ABI targets. Six parallel workstreams covered Library and widgets,
Settings and customization, folders and shortcuts, Legacy and App Lock,
Control Center, and Mini Apps. The Android layer still implements Views,
Canvas submission, OS integration and parts of application behavior.
This is a partial source migration. It does not implement a standalone
Vulkan renderer or eliminate the Java runtime, JNI or all frame allocations.

### What changed

* Home batches pane composition, clipping, transforms, drag, edit badges,
  clock and hosted-widget decisions into the existing native scene pass.
  The last reserved row carries the input flags. A draw row remains 128
  bytes and its first float carries an exactly representable opcode. The
  old visibility field is tested as a predicate against the frozen source.
  The material compiler emits texture and non-texture paint sequences.
* Full glass upsampling bounds the two RGBA strip arrays using the actual
  half-resolution source and the tap halo. With the default strip and
  tile sizes their payload is 10,368 bytes per worker, down from 16,128.
  Full-width untouched bands use a contiguous copy. Home allocates the
  lens plane after wallpaper decode and skips it when glass is disabled.
* The first integration still retained an App Library backdrop of up to
  about 480,000 pixels before the first visit. Home now holds a recipe
  referencing the same immutable wallpaper and control blur. The optics
  executor starts the mix during Library construction. Pre-draw can claim
  queued work, or defer a frame if the worker already owns the pixels.
  The worker never writes into the next wallpaper generation. Memory
  pressure can discard a detached shelf without recycling live bitmaps.
  This saves memory on Home before Library use. A visited shelf can
  retain its texture for scrolling and subsequent opens.
* Native plans now cover more of the Library visibility and hit intervals,
  folder edits, menus, provider sizing, Settings previews, color picker,
  App Lock, Control Center, Gallery, Calculator, Weather and Legacy.
  See [PARITY_MATRIX.md](PARITY_MATRIX.md) for the remaining boundaries.

### Reproduction and measurements

The baseline is published build 10051 at
`65e432ef78df3887b95d200e3e7196b3352b11df`. The candidate is a locally
signed build without private assets. Tests used a disposable x86-64 API 35
emulator, 720 × 1280, two vCPUs, 160% host CPU quota, SwiftShader and
Full Liquid Glass on the direct software canvas. The same synthetic
preferences and folder were used throughout. The host throttled under
build load. The thermal guard recorded no emulator pauses in the reported
swipe windows. There was no physical-device or battery measurement.

Medians from three process restarts with warm caches and a warmup swipe
pair before each timed pair. The separate index and search microbenchmarks
use three fresh Android processes and synthetic data. The candidate native
image was byte-identical before and after the deferred texture change.

| Measurement | 10051 | Candidate |
| --- | ---: | ---: |
| Home PSS, KiB | 36,088 | 34,832 |
| Home RSS, KiB | 156,932 | 155,228 |
| Native heap PSS, KiB | 23,793 | 21,865 |
| Time to arrange Home, ms | 119.32 | 80.61 |
| Active swipe interval p99, ms | 50.08 | 44.62 |
| Cold index, ms | 0.355 | 0.228 |
| Search p99, µs | 13.49 | 10.95 |
| Stripped x86-64 library, bytes | 605,600 | 706,136 |

The initial port measured 36,742 KiB median Home PSS. Deferring the
texture saved 1,910 KiB in the same test. The .art mapping alone varied
by 309 KiB across installs. The candidate library grew and was made with
the local cross toolchain, so size and speed can also vary with CI.

A separate test warmed up Home and recorded six pairs of 310 ms swipes.
`tools/cuda_opt/pacing.py` combines the Home layer's SurfaceFlinger
timestamps. It excludes requested-presentation gaps of at least 100 ms,
which can also hide long stalls. The first three windows excluded 17 gaps
each. The repeat excluded 18. Intervals include display scheduling.

| Run | Intervals | p50 / p95 / p99, ms | Above 25 ms | PSS, KiB |
| --- | ---: | --- | ---: | ---: |
| 10051 first | 353 | 23.87 / 36.15 / 56.98 | 39.9% | 36,240 |
| Before shelf deferral | 360 | 20.28 / 34.91 / 39.95 | 33.9% | 36,893 |
| Candidate | 375 | 20.10 / 34.77 / 39.96 | 28.3% | 35,068 |
| 10051 repeat | 349 | 20.84 / 35.01 / 40.33 | 33.5% | 36,874 |

The repeat overlaps the candidate closely. Missed frames remain and the
samples do not establish a universal speedup. First Library pre-draw
after mount took 27.48 ms on 10051 and 18.38 ms on the candidate in one
capture each. Timing the first display commit would require further traces.

### Verification

* Normal and fallback GNU23 builds, host tests including musl and
  sanitizers, cross-GCC checks, Legacy comparisons and Android bridge
  tests passed. The API 1 boot jar was absent. Legacy compiled with the
  existing Android 36 jar fallback. All 129 original native declarations
  remain available. Both the current and reference numeric probes passed
  330 rows with 1,506 exact fields and 619 bounded fields.
* `tools/gfx/check.sh --against 65e432e` matched 450 complete planes.
  The reference and sanitizer comparisons covered 2,812,366 pixels.
  All twelve APK lens hashes matched across three Android rounds.
  Median times in µs for the four cases were 4704 → 4546, 982 → 970,
  8687 → 8438 and 3883 → 3700. The emulator also matched 2,340
  software Canvas finish cases and 144 shelf comparisons, including
  concurrent first use and trim recovery.
* `tools/cuda_opt/probe.py` now times the GNU23 draw planner along with
  scene generation. Six repetitions of six GCC/prefetch variants produced
  one drawing and search digest. CUDA and CPU verification agreed on the
  1,024 model candidates for the host and both Android telemetry sets.
  Android samples only cover the baseline configuration per build.
  The separate `tools/gfx/tune.py --runs 3` sweep measured 16 real host
  kernels, all byte-exact. The fastest host choice scored 0.960 relative
  CPU time. It did not justify changing defaults for other CPUs.
  CUDA runs exclusively on the development host.
* Nine screen pairs were inspected. Second page, Themes, Calculator and
  settled Settings matched between system bars. One earlier Settings
  capture caught the navigation glass before it settled. The others
  include live clocks, folders with blurred live content, recents, icon
  ordering, keyboard and transition differences. They do not prove
  universal visual parity. No app crash appeared during these tests.
  Physical ARM hardware and the minimum and latest Android runtimes
  were not tested.

## Home memory and presentation after 66265b3

The comparison uses signed 10050 at
`66265b3530c11ee5187c1d9036f8a361cf68d2bd` and a locally signed public
candidate. Both use Full Liquid Glass, the same folder and wallpaper,
and the software canvas on a 720 × 1280 API 35 emulator with SwiftShader,
two vCPUs, 2 GiB of RAM and a 160% host CPU quota. The host throttled
during the session. Runs are samples, not portable performance guarantees.

### Why Home grew

Even with a hot icon cache, Home resolved labels through PackageManager
on every scan. Reading resources mapped APK pages from other apps. The
initial trace showed 12,016 KiB of APK PSS immediately after swipes,
then 828 KiB in the next sample of the same process. The native heap
changed by only 191 KiB in those two measurements. Reclaimable file
pages and measurement timing made Home totals especially variable.
One rejected speculative scene also coincided with an extra 4.3 MiB
of native heap until collection.

* The GNU23 label cache verifies one ordered snapshot, keyed by the
  icon configuration, components, resource IDs, package times and UIDs.
  Dynamic or external names go to Android every scan. The emulator
  reused 11 of 13 names. User overrides apply after lookup. The file
  lives in private cache storage and the first launch still loads resources.
* Home releases rejected wallpaper and lens planes before replacement.
  A published plane is never recycled by this path. The icon worker
  probes its directory before allocating bitmaps, reuses live matching
  tiles through weak references and streams deferred cache writes through
  a 256 KiB buffer or one larger tile. Folder, Library and editor work
  uses smaller batches, reusable views and on-demand storage.
* The pager computes the last identical interval with the same cubic
  and quintic float operations and pixel rounding as the renderer.
  Choreographer skips redundant traversals during settling. It continues
  checking vsync and always honors independent updates. The direct CPU
  window omits a redundant opaque background fill. Partial damage was
  rejected because software buffer copyback increased readbacks from
  48 for 48 draws to 79 for 43, raising p99 to 74.05 ms.

### Measurements

Medians across three process restarts following cache population, a
warmup pair and a measured 260 ms swipe in each direction per restart.
Index and search use three fresh synthetic Android benchmark processes.

| Metric | 10050 | Candidate |
| --- | ---: | ---: |
| Home PSS, KiB | 47,963 | 36,624 |
| RSS, KiB | 175,728 | 156,140 |
| APK mappings PSS, KiB | 11,987 | 851 |
| Native heap PSS, KiB | 24,519 | 23,809 |
| Time to arrange Home, ms | 250.14 | 215.17 |
| Active presentation interval p99, ms | 61.14 | 46.91 |
| Cold index, ms | 0.441 | 0.241 |
| Search p99, µs | 14.39 | 15.38 |
| Stripped x86-64 library, bytes | 581,792 | 626,568 |

A separate warmup and six pairs of 310 ms swipes used SurfaceFlinger
latency on the Home layer and immediate process meminfo. All three
captures have eleven boundaries with a requested-presentation gap of
100 ms or more. Those gaps, including any long stalls there, are excluded
from the in-motion numbers. No host thermal pauses occurred inside these
three measured windows. A recording with no valid timestamps was discarded.

| Run | Intervals | p50 / p95 / p99, ms | Intervals >25 ms | PSS, KiB |
| --- | ---: | --- | ---: | ---: |
| 10050 first | 298 | 30.26 / 51.12 / 67.16 | 69.8% | 48,096 |
| Candidate | 337 | 25.43 / 44.91 / 54.98 | 59.1% | 36,772 |
| 10050 repeat | 348 | 25.19 / 43.55 / 74.76 | 55.7% | 54,311 |

On an additional traced swipe pair, the candidate's median guest UI thread
scheduled time inside Home draw was 18.40 ms versus 22.53 and 17.38 ms.
The native frame plan took 11 µs median, 29 µs maximum. Worst buffer
dequeue was 17.36 ms versus 57.65 and 36.29 ms. These traces include
host scheduling effects and SwiftShader readbacks. The candidate improved
the long tail against both runs. The middle of the distribution and CPU
time overlap run-to-run variance. Frame drops remain. No general CPU
or battery reduction follows from these timings. Per-process dma-buf
attribution was unavailable.

### Verification and limits

* Normal and fallback GCC builds passed for both APKs with their original
  ABI sets. The regular build compiles 87 GNU23 units per ABI. The previous
  129 static JNI declarations remain. Host optimized, ASan/UBSan, musl,
  Legacy port, bridge, appearance, GCC and SIMD checks passed. Frozen
  reference and live checks matched on 330 rows, 1,506 exact fields and
  619 bounded fields with no observed drift.
* 450 full glass planes matched 66265b3 byte for byte. The Android
  harness matched all four image hashes in each of three rounds.
  The host CUDA optimizer agreed with CPU results for 1,024 model
  configurations per telemetry set. The presentation comparison in
  `tools/cuda_opt/pacing.py` also verified the CUDA frontier on the initial
  baseline, discarded partial redraw variant and candidate. The device
  runs the existing CPU optics and needs no CUDA library.
* Nine emulator capture pairs were inspected. Settings, Themes and
  Calculator matched between the system bars. The others include clock,
  icon order, suggestions, blur, transition timing or keyboard differences.
  These captures are not evidence of complete visual parity.
* New native coverage includes folder recycling and motion, Library rows
  and clipping, Control Center plans, editor geometry, label and icon caches,
  and Legacy search and pin edits. Android Views, Canvas, input callbacks,
  services, package resolution and Java fallback remain. The requested
  all-native UI, zero JNI on hot paths, universal zero-allocation guarantee,
  physical ARM and API 1/26/36 runtime coverage remain unverified or
  incomplete. Removing these adapters now would lose supported behavior.

## GNU23 renderer and application work after 9905630

This pass compares the public 10049 release and its source at
`9905630f109aca6ea2d3aac3ade540109a3a5754` with the next build. The working
directory for tests is separate from signing and contains public assets only.
The target is GCC in GNU23 mode, including the freestanding Legacy code.
CUDA is an optional host tool. There is no CUDA dependency in the APKs.

### CPU and working memory

* Liquid Glass reuses expanded RGBA texels across columns. The current
  16-column strip at 32 rows uses 16,128 bytes for two stack arrays per
  executing worker. The previous stripe used 2,080 bytes. The kernel uses
  the existing SSE2, AArch64 NEON or portable unpack and preserves the
  fractional sample grid, accumulation order and per-level rounding.
  A geometric bound extends single-row shading to straight edges of
  non-capsule panels. Magnified and corner samples keep the general path.
* A one-shot bake borrows the distinct destination for odd pyramid levels.
  A worker barrier separates each use. Lighting writes even the uncovered
  pixels. Incremental fields keep persistent independent planes. Clear
  lenses skip pixel scratch entirely when all visible panes have zero softness.
* Launcher Glass writes directly into a strided subrectangle. Horizontal
  filtering now needs only the live rows plus one incoming row and two
  rows' worth of running sums. A small panel uses the smaller full plane.
  Folder blur uses the same bounded storage. No extra full-image packing
  or unpacking is required.
* A covered blur can use the existing budgeted Linux prefault path. Sparse
  Home tiles stay demand-paged. On the optics thread, the existing idle
  policy can release cold pages with `MADV_DONTNEED` after a folder bake.
  Unpublished private captures are freed promptly. Navigation retains its
  reusable input, and detached folders drop their backdrop references.
  RenderThread-owned images stay valid. Direct drawing skips GPU prefetch.

Requested scratch sizes from `bash tools/gfx/check.sh --bench` with the same
test driver on both trees, in bytes before page rounding. These exclude
input, output, the worker stack, retained mappings and allocator overhead.

| Probe | 10049 | Candidate |
| --- | ---: | ---: |
| Liquid Glass, padded 516 × 142 dock | 368,705 | 294,793 |
| Launcher Glass, padded 516 × 142 dock | 445,056 | 31,232 |
| Liquid Glass, 319 × 329 folder | 528,178 | 421,685 |
| Zero softness, 313 × 341 | 537,179 | 1,881 |

### Checks and reproduction

* `python3 -B tools/gfx/tune.py` builds 16 actual host GCC variants combining
  two tile heights, four strip widths and two FMA implementations. It rejects
  pixel differences, reverses timing order between rounds and checks CUDA's
  Pareto set against a CPU implementation. The first sweep selected 32 rows,
  16 columns and normal libm or built-in FMA within the 16 KiB array budget.
  Host timings only guide selection. Each new phone needs its own measurement.
  The alternative FMA implementation is confined to the test harness.
* `bash tools/gfx/check.sh` and the sanitizer variant exercised 2,812,366
  pixel checks or outputs each. The old and new production renderers emitted
  identical bytes for the same test inputs. An additional 225 randomized
  lens and 225 overlapping-panel probes matched across 33,698,706 pixels,
  including odd sides, tiny images, large panes and cold scratch resumption.
  `tests/box.c` checks all 48 radii, ring wraparound, the short-image boundary,
  replicated borders and untouched padding against independent scalar math.
* Normal and fallback builds passed import, ISA, linkage and alignment checks
  for all three regular ABIs and all four standalone Legacy ABIs. The
  four Legacy libraries remain freestanding. Platform 36 supplied the
  available boot class path. The historical API 1 jar was unavailable.
* The frozen 330 rows passed 1,506 exact and 619 tolerance checks with zero
  measured delta. All 129 original JNI declarations remain. Bridge tests
  include 65,536 glass packets, 30,000 calculator key comparisons, widget
  requests and editor history. Legacy JNI comparisons include 50,000 grids,
  187,467 inputs, 53,766 frame plans and 89,477 motion plans.

### API 35 measurements

The test device is a disposable Android 15 x86-64 emulator with two vCPUs,
2 GiB RAM and SwiftShader. No phone, personal data or private signing key
was used. `bash tools/simd/android.sh --glass [APK]` uses app_process and the
APK's actual lens JNI entry point with four synthetic ARGB inputs. Values
are medians over three fresh VMs per build, with five warmups and 31 timed
calls per image per VM. Each cell reports median / p95 **thread CPU time**
in milliseconds. Buffers are preallocated. This isolates the calculation
from allocation, UI scheduling, other workers and display latency.

| Lens | Signed 10049 | Local candidate |
| --- | ---: | ---: |
| Liquid Glass dock | 4.671 / 6.066 | 4.348 / 4.611 |
| Launcher Glass dock | 0.968 / 1.210 | 0.936 / 0.988 |
| Liquid Glass folder | 9.344 / 10.306 | 7.755 / 8.018 |
| Zero softness | 3.988 / 4.641 | 3.497 / 3.621 |

All four bitmap hashes matched on each run. The second desktop sweep
favored a different strip width and the experimental FMA path. The APK
retains the first geometry and normal FMA based on the Android results,
without forcing a machine-specific instruction set or a new math mode.
The scores can vary with host frequency and thermal limits.

The normal and sanitized reference runs and the additional regression
comparison can be repeated with the following commands from the repository
root. The last command compiles the renderer at the named trusted revision.

```bash
bash tools/gfx/check.sh --bench
bash tools/gfx/check.sh --sanitize
bash tools/gfx/check.sh --against 9905630
```

### Whole-process observations

Each column uses medians of three starts and swipe pairs, except the last
two rows, which are individual samples from ten visits after visiting the
other screens. Search uses 512 synthetic labels with 128 warmups and
1,024 searches in each fresh VM. The compositor interval includes gaps
below 500 ms. The continuous subset uses submission gaps below 100 ms.
The emulator did not expose a separate per-process dma-buf total.

| Measurement | 10049 | Candidate |
| --- | ---: | ---: |
| First index | 0.526 ms | 0.184 ms |
| Search p99 | 13.044 µs | 10.851 µs |
| Presentation interval p99 | 186.40 ms | 215.24 ms |
| Continuous interval p99 | 39.07 ms | 48.49 ms |
| x86-64 library | 525,288 bytes | 600,776 bytes |
| Home PSS / RSS | 47,795 / 176,156 KiB | 50,277 / 176,248 KiB |
| Tenth folder PSS / RSS | 83,433 / 213,628 KiB | 70,927 / 200,064 KiB |
| After close PSS / RSS | 63,973 / 194,168 KiB | 61,503 / 190,640 KiB |

Home PSS rose mostly in mapped code and resources. The native heap
stayed near 24 MiB there. The repeated-folder samples depend on garbage
collection and other activities. On the ten opens the median elapsed
lens trace went from 20.32 to 35.71 ms and its maximum from 189.33 to
106.30 ms. This includes scheduling delays. The background CPU timings
above do not establish a general improvement in frame pacing or battery use.
The separate CUDA telemetry model agreed with CPU scoring for 1,024
configurations per build. Only the baseline configuration had direct
measurements per build. No modeled winner was deployed.

Nine before/after captures were checked visually and by pixel difference
over the area between the system bars. Page two, Themes, Settings,
Calculator and Search matched exactly. Home, Library, folder and the
shortcut menu included changing clock content, blur or suggestion order.
The captures alone cannot prove pixel equality of those states.
No physical ARM run or API 1, 26 or 36 emulator was available. Native
build coverage does not establish runtime coverage there. Full Java
replacement and the zero-JNI, exhaustive parity and allocation gates
remain open. Keep the platform views and Legacy Java fallback in service.

A longer Full-mode check used a warmup pair then twelve swipes, pooling
continuous presentation intervals from six pairs. The 381 old intervals
had p50 / p95 / p99 of 19.86 / 30.77 / 43.78 ms. The 380 new intervals
had 20.05 / 33.76 / 39.76 ms. This is mixed. The shorter test and this
one use different swipe durations. The glass CPU gains should not be
extrapolated to a general frame rate claim.

## Previous GNU23 integration after 9ffbf16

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
