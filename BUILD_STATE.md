# GlassyAss Pure C23 Sideload Migration — BUILD_STATE.md

## 1. Detected Host & Toolchain Matrix

| Component | Version / Path | Status |
|---|---|---|
| Host OS / CPU | Linux 7.3.7-2-cachyos-bore, AMD Ryzen 9 7950X3D (8 online CPUs), x86_64 | Verified |
| Host GPU / CUDA | NVIDIA GeForce RTX 4090 (24 GiB), Driver 620.85.02, CUDA 13.5 (`/opt/cuda/bin/nvcc`) | Verified |
| Host GCC | `gcc (GCC) 16.2.1 20261122` | Verified |
| Cross GCC (arm64-v8a) | `aarch64-linux-gnu-gcc (GCC) 16.2.0` (`~/.cache/glassyass/cross/usr/bin`) | Bootstrapped & Verified |
| Cross Binutils | `GNU ld (GNU Binutils) 2.47` (`~/.cache/glassyass/cross/usr/bin`) | Bootstrapped & Verified |
| Android NDK Sysroot | NDK r29 (`29.0.14206865`), API 26 Bionic headers + stubs | Bootstrapped & Verified |
| Android SDK | Platform 36 (`android.jar`), Build Tools 35.0.1 (`aapt2`, `d8`, `zipalign`, `apksigner`) | Bootstrapped & Verified |
| Host JDK | Temurin OpenJDK 21.0.13.1 (`~/.cache/glassyass/jdk`) | Bootstrapped & Verified |
| ADB Device | None attached via USB (`lsusb` verified); `scripts/setup_adb.sh` & `scripts/collect_telemetry.sh` ready for live devices | Documented |

## 2. Bionic ABI Shims & GCC 16 C23 Notes

- `tools/android-gcc.h` handles Bionic headers under cross-GCC (`BIONIC_IOCTL_NO_SIGNEDNESS_OVERLOAD`, `_Nonnull`/`_Nullable`/`_Null_unspecified`, `__BIONIC_AVAILABILITY`, `__strftimelike`).
- `tools/pgo_bionic_shim.c` bridges glibc-compiled `libgcov.a` helpers (`__errno_location`, `__isoc23_strtol`, `__aarch64_ldadd{4,8}_relax`, `__aarch64_cas8_sync`) strictly during `GLASSYASS_PGO=generate` instrumentation builds (never linked in release or `GLASSYASS_PGO=use` APKs).
- Target CPU flags: `-march=armv8-a -ffixed-x18 -mno-outline-atomics`.
- C23 features verified on GCC 16.2.0: `nullptr`, `constexpr`, `#embed`, `_Static_assert`, `[[nodiscard]]`, `[[unsequenced]]` / `[[reproducible]]` (post-parameter placement via `GA_*` macros), `<stdatomic.h>`, `alignas(64)`.
- Linker ICF: GNU BFD `aarch64-linux-gnu-ld` 2.47 relies on GCC cross-TU `-fipa-icf` + `-flto=auto`; `build.sh` dynamically enables `-Wl,--icf=all` whenever the active linker advertises `--icf=`.
- `-ffast-math` is strictly isolated to `src/core/physics.c` (non-IEEE spring/gesture/animation physics); all existing `native/` math/glass/optics TUs preserve strict IEEE FP (`-fno-math-errno -ffp-contract=off`).

## 3. Frozen Contracts

- **IPC / Ring-Buffer / Atlas / Persistence Header:** `src/core/ipc_protocol.h`
  - Magic: `GA_IPC_MAGIC = 0x47414950`, `GA_ATLAS_MAGIC = 0x47414154`, `GA_PERSIST_MAGIC = 0x47415053`
  - Single pre-allocated direct `ByteBuffer` (`512B` header + 2×256-slot 320B SPSC rings + 4 MiB bulk staging) verified by `_Static_assert` offset parity against `shim/org/glassyass/launcher/OsBridge.java`.
- **CUDA Autotuner Snapshot:** `generated/tuned_params.h` (RTX 4090, 3 rounds × 144,000 configs, 0.22 ms GPU, Pareto=111)
  - `TUNED_ARENA_SLAB_BYTES = 512 KiB`, `TUNED_RINGBUF_CAPACITY = 256`, `TUNED_SOA_CHUNK_WIDTH = 32`, `TUNED_CACHELINE_ALIGN = 64`, `TUNED_PREFETCH_LOOKAHEAD = 4`, `TUNED_ATLAS_DIM = 2048`, `TUNED_ASTC_MODE = 2 (ASTC_8x8)`, `TUNED_STAGING_BATCH_THRESH = 16`, `TUNED_SWAPCHAIN_IMAGES = 3`, `TUNED_SPRING_SUBSTEPS = 2`, `TUNED_FUZZY_PRUNE_CUTOFF = 128`, `TUNED_GCC_PROFILE_ID = 0`.

## 4. Architecture & Decisions Log

1. **All-CPU 32-Bit & 64-Bit Sideload APKs (Main + Android 1.0 Legacy):**
   - `build.sh` -> `build/GlassyAss.apk` (`9.9 MiB` signed, reproducible, Android 8.0+ / API 26+, pure C23 `libglassyass.so` across ALL 4 ABIs: `arm64-v8a` 163 KiB, `armeabi-v7a` 114 KiB ARMv7-A softfp VFPv3-D16, `x86_64` 226 KiB, `x86` 210 KiB; `classes.dex` = `11.7 KiB` deflated).
   - `legacy/build.sh` -> `build/GlassyAss-Legacy-unsigned.apk` (Android 1.0 / API 1 through Android 16 / API 36, DEX 035, UTF-16 `aapt`, freestanding C23 `libfast.so` across `armeabi` ARMv5TE + `x86` + `x86_64` + `arm64-v8a`, 117,450 plans verified). Main `GlassyAss.apk` also embeds the pure C23 `src/legacy/` Legacy Home mode.
2. **100% Pure C23 UI, Math, Optics & Legacy Layer:**
   - All 59 old Java UI/View/Canvas/Adapter/Business classes, all 4 `legacy/` Java classes, and all 22 old Java-UI `*_jni.c`/`bridge.c` files removed.
   - All 33 original pure C23 math, Liquid Glass optics, wallpaper, blur, layout, widget, folder, search, Control Center, and Mini App modules in `native/` and `native/glass/` are 100% preserved and linked directly.
   - Only the bare zero-logic `shim/org/glassyass/launcher/OsBridge.java` (`NativeActivity` subclass + `MediaBridge` + `InstallReceiver` + `LauncherEntry`) remains for stock Android Binder/ART boundaries, invoked strictly off hot paths via minimal `JNIEnv*` C vtable calls (`shim/os_bridge_jni.c`).
3. **Host-Only CUDA & Isolated `root-lab/`:**
   - Verified zero CUDA and zero `root-lab/` artifacts inside either APK.

## 5. Subagent Ownership & Completion Status

| Agent | Owned Paths | Status |
|---|---|---|
| Audit & Interface Lead | `PARITY_MATRIX.md`, `BUILD_STATE.md`, `src/core/ipc_protocol.h` | DONE |
| CUDA Autotuner | `tools/cuda_opt/`, `generated/tuned_params.h` | DONE |
| C23 Legacy & OS Bridge | `src/legacy/`, `shim/`, `root-lab/`, `scripts/`, `tests/test_legacy_c23.c` | DONE |
| C23 Core & SIMD | `src/core/`, `src/simd/`, `tests/test_simd_equiv.c`, `tests/test_core_c23.c` | DONE |
| Graphics & Pacing | `src/gfx/`, `src/input/`, `tests/test_gfx_input.c` | DONE |
| GCC C23 Build & Integration | `src/main_native.c`, `cmake/`, `CMakeLists.txt`, `build.sh`, `legacy/build.sh`, `AndroidManifest.xml`, `legacy/AndroidManifest.xml`, `test.sh`, `tests/check_native.py`, `tests/test_integration_c23.c` | DONE |

## 6. Final Verification Results

- [x] **31/31 Host C23 Test Suites (`./test.sh`):** PASS (all 26 original math/optics/glass/layout suites + 5 new pure-C23 Legacy, SIMD, Core, Gfx/Input, Integration suites).
- [x] **ASan + UBSan (`./test.sh --sanitize`):** PASS across all 31 suites.
- [x] **SIMD Equivalence (`test_simd_equiv`):** PASS — `fuzzy_score`, `downscale_2x` (11,356 Mpix/s AVX2 vs 2,031 Mpix/s scalar), `cull_soa` (5,259 Mitems/s vs 721 Mitems/s) exact match; `atlas_mask` <=1 LSB match; ARM64 NEON/DotProd/SVE/SVE2 cross-compiled with 0 warnings.
- [x] **Hot-Path Isolation (`test_core_c23` & `test_integration_c23`):** PASS — `hot_alloc_violations = 0`, `hot_jni_violations = 0`.
- [x] **Telemetry & Benchmarks (Host C23):**
  - 10,000-app C scene render: `p50 = 440 ns`, `p99 = 450 ns`
  - 1,000-app SoA fuzzy search: `p50 = 1.87 us`, `p99 = 1.90 us`
  - End-to-end 30-frame SW framebuffer integration: Regular Home `p99 = 15.55 ms`, Legacy Home `p99 = 1.88 ms`
  - Process memory (`/proc/self/smaps_rollup`): `RSS = 3,428 KB`, `PSS = 882 KB`
  - Binary size (`lib/arm64-v8a/libglassyass.so`): `166,032 B` (163 KiB); `classes.dex`: `11,748 B` deflated.
- [x] **Cross-GCC Release (`./build.sh`, all 4 ABIs) + Reproducibility:** PASS — 0 warnings (`-Wall -Wextra -Werror`) across `arm64-v8a` (163K), `armeabi-v7a` (114K), `x86_64` (226K), `x86` (210K); CMake CLI (`cmake/aarch64-android-gcc.cmake`) verified PASS.
- [x] **One-Command Fallback (`GLASSYASS_NO_OPT=1 ./build.sh`):** PASS.
- [x] **Two-Stage GCC PGO Hook (`GLASSYASS_PGO=generate ./build.sh`):** PASS.
- [x] **Standalone Android 1.0 Legacy APK (`bash legacy/build.sh`):** PASS (`build/GlassyAss-Legacy-unsigned.apk`, `minSdkVersion=1`, DEX 035, UTF-16 `aapt`, `armeabi` ARMv5TE + `x86` + `x86_64` + `arm64-v8a`, 117,450 plans verified).
- [x] **ABI & Symbol Hygiene (`readelf -d`, `nm -D`, `check_native.py`):** PASS — `DT_NEEDED` = `{libandroid.so, liblog.so, libjnigraphics.so, libdl.so, libm.so, libc.so}` (dynamic `dlopen` Vulkan/ADPF/Choreographer64/ATrace), `exports = {ANativeActivity_onCreate, Java_org_glassyass_launcher_OsBridge_nativeBindIpc, Java_org_glassyass_launcher_OsBridge_nativePushEvent}`, 16 KiB LOAD alignment, RELRO + BIND_NOW + NX stack.
- [x] **Asset & Font Audit (`tests/check_assets.py`):** PASS (1,537 WhiteSur WebPs + live plates + GNU FreeSans Regular & Bold only).
- [x] **Isolated `root-lab/`:** PASS (`make -C root-lab` clean under `-std=c23 -Wall -Wextra -Werror`, verified excluded from APKs).
- [x] **Host CUDA Autotuner & CPU Fallback:** PASS (RTX 4090 3-round sweep + `GLASSYASS_USE_SNAPSHOT=1` CPU-only fallback).
