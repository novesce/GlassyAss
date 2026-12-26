# Offline launcher tuning

Run from the repository root. Python 3's standard library suffices for the
CPU path. The checked-in generated/tuned_params.h contains only portable
integer constants. No tool, CUDA library or telemetry file belongs in the APK.

```sh
python3 -B tools/cuda_opt/tune.py --backend cpu --out build/cuda-opt
cmp generated/tuned_params.h build/cuda-opt/tuned_params.h
python3 -B tools/cuda_opt/test.py -v
```

The first command enumerates plans and regenerates the baseline without
inventing measurements. The default backend is auto. It tries nvcc (override
with NVCC) and a local GPU, then reports failures and uses the CPU. Explicit
`--backend cuda` fails on CUDA errors. Add `--verify` to check all estimates,
scores and Pareto memberships against CPU. Set TEST_CUDA=1 for GPU unit tests.

## Capture and score

Keep each device, ABI, workload and refresh rate in a separate series.
Use a fresh process for each round and a distinct round ID per configuration.
Use baseline for the unchanged build. Supply a CSV with this exact header.

```csv
round,device,config,p99_frame_ms,search_p99_us,cold_index_ms,pss_mb,binary_size_kb
```

PSS uses MiB and binary size uses KiB. Use the same stripped library and
ABI convention across rounds. Leave unavailable fields empty. Only positive
finite values are accepted. The optional importer appends one row from
existing captures. It never connects to Android.

```sh
python3 -B tools/cuda_opt/ingest.py build/rounds.csv --device avd --round 1 \
  --framestats build/gfxinfo.txt --meminfo build/meminfo.txt \
  --search-us build/search-us.txt --binary build/lib/x86_64/libglassyass.so
python3 -B tools/cuda_opt/tune.py --telemetry build/rounds.csv --device avd \
  --backend cuda --verify --out build/cuda-opt
```

For subsequent rounds change the ID and capture files. Add `--cold-ms` with
measured index construction time when available. The importer reads a single
process's dumpsys meminfo and gfxinfo framestats. It excludes flagged and
unfinished frames and uses FrameCompleted minus IntendedVsync. For Perfetto
durations use `--frame-ms FILE` instead. Both duration files take one positive
number per line. Percentiles use nearest rank. Keep timing sources consistent.

## Search and deployment

* sweep.csv includes the baseline, all individual levels, all isolated pairs,
  observed configurations and seeded mixed samples. Default count is 1024,
  maximum 4096. Each v1 ID encodes level indices in AXES order. ASTC and ETC2
  share one mix axis, with remaining pixels uncompressed. Prefetch is in bytes.
* For each metric, use medians from at least two distinct rounds per plan.
  Fit a log-linear ridge model with an unpenalized intercept, unit penalty
  and one indicator per nonbaseline level. Use observed medians directly,
  clip predictions to the observed range and identify measured columns in
  measured_metrics. Unseen levels have zero fitted effect. Repeated baseline
  alone supplies a constant reference and cannot establish gains.
* The GPU shares model coefficients per block and uses warp reductions for
  inference and dominance tests. Minimize the weighted sum in CSV units.
  Default `--weights 1,0.001,0.01,0.1,0.0001` is a starting preference.
  Zero-weight metrics are excluded from scoring and Pareto comparisons.
  Missing weighted evidence leaves both outputs blank. Equal vectors tie.
  summary.json reports counts, backend, weights, and legal GCC profiles.
* Use `--trial CONFIG` to create a separate trial.h under the output directory.
  Apply the associated GCC profile externally, keeping ABI and strict FP
  constraints. Confirm the intended code consumes each changed knob. Rerun
  parity checks and gather new rounds under that ID. The model proposes
  experiments and cannot establish visual, physics or ranking equivalence.
* The emitted tuned_params.h selects only measured plans with two complete
  rounds for both the baseline and candidate. Compression, nonbaseline spring
  substeps and pruning remain trial-only. Host data never selects a new header.
  Use `--header generated/tuned_params.h` only for deliberate regeneration.
  The shipped snapshot disables prefetch, compression and pruning.

## Optional Linux smoke benchmark

```sh
python3 -B tools/cuda_opt/probe.py build/cuda-opt/host.csv
python3 -B tools/cuda_opt/tune.py --telemetry build/cuda-opt/host.csv --verify
```

This sequential GCC GNU23 probe measures six builds across strict GCC profiles
and prefetch distances. Each process constructs a synthetic packed UTF-16
index of 2048 entries and times 400 Home scene and drawing plans alongside
search_direct queries. The plans cover software and retained pages, folders,
editing and the glass dock. The digest includes the same per-frame instructions
consumed by Android. The probe records Linux PSS and executable size. It
compares command and result digests across builds. The reserved host- device
prefix keeps these diagnostics separate from Android. They measure neither
display presentation nor device startup, GPU atlas costs or APK size.

## Presentation measurements

For each build, use a separate directory. After one warmup swipe pair,
clear SurfaceFlinger latency on the Home layer before each measured pair
and save its raw latency output as `sw1`, `sw2`, etc. Save the process
`dumpsys meminfo` output immediately after the last pair as `memory`. Keep
device, refresh rate, scene, profile, gestures and thermal limits fixed.

```sh
python3 -B tools/cuda_opt/pacing.py build/old build/new
```

This compares measured p95 and p99 presentation intervals, the fraction
above 1.5 display periods, PSS and RSS. The CUDA Pareto result must match
the CPU calculation. Use `--cpu-only` without a GPU. Pending or missing
timestamps break a sequence. A gap of at least 100 ms between requested
presentations counts as a skipped boundary. That filter excludes pauses
between gestures and can also exclude long stalls. Inspect the raw trace
and report the boundaries alongside the in-motion percentiles. An interval
alone cannot distinguish a late frame from a deliberately unchanged scene.

### Home startup

For each Full profile variant, record repeated fresh processes under the same
ABI, resolution, CPU budget and synthetic app catalog on a disposable emulator.
Enable the GlassyLoad debug tag and save the launch process's GlassyLoad
logcat as `log1`, `log2`, etc. Save the corresponding `dumpsys meminfo` at
the same delay after each start as `mem1`, `mem2`, etc. Use `log0` for the
excluded cache warmup. The script needs at least three measured runs per build.
Keep first installation, warm caches and renderer changes in separate sets.

```sh
python3 -B tools/cuda_opt/startup.py build/start-before build/start-after
```

The CUDA frontier checks median Home arrangement, glass availability,
populated draw start, p90 draw start and PSS against a CPU calculation.
`--cpu-only` skips CUDA. Times start with Home initialization and end at the
instrumented code, excluding process creation and display presentation. Do
not substitute the draw marker for frame latency or a system launch time.

## Software App Library rebound

Replay the captured Android 15 software spring callbacks on the host.
Each line of the fixture contains a relative monotonic timestamp in
microseconds and a signed offset in physical pixels. A zero finishes the
current return. The fixture contains four returns from a 60 Hz emulator.

```sh
mkdir -p build/cuda-opt
nvcc -O2 -arch=native --fmad=false -std=c++17 tools/cuda_opt/rebound.cu -o build/cuda-opt/rebound
build/cuda-opt/rebound < tools/cuda_opt/rebound.txt
```

The sweep varies maximum sample age from 1 to 40 ms and displacement
from 1/16 to 1/2 pixel. Each CUDA result must agree with the host replay.
It maximizes the number of single samples that could reuse the previous
screen position, then minimizes the allowed age and displacement in that
order. A callback after a hold and the endpoint always draw. This models
potential savings at the recorded times. Recheck actual presentation
times and CPU use on Android after changing the policy. The GNU23 tests
in `tests/shelf.c` check the live decision against the original spring.
