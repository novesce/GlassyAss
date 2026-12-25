# GlassyAss Pure GNU23 (`-std=gnu23`) Build & Verification State

## 1. Architecture & Language Standard
- **Standard:** Pure GNU23 (`-std=gnu23`, `CMAKE_C_EXTENSIONS ON`) across all native TUs (`src/`, `native/`, `shim/os_bridge_jni.c`, `legacy/native/`, `root-lab/`).
- **UI & Engine:** 100% native GNU23 pixel-faithful renderer (`src/gfx/ui_renderer.{h,c}`, `src/gfx/ttf_font.{h,c}`, `src/gfx/vulkan_renderer.{h,c}`, `src/main_native.c`) directly driving all `native/` optics, layout, widget, role, WhiteSur, Control Center, Calculator, Weather, Gallery, and Folder engines + zero-dependency GNU FreeSans Regular & Bold TrueType rasterizer.
- **Zero Java UI:** All 59 pre-migration Java UI files (`src/org/`) and legacy JNI glue (`native/bridge.c`, `native/*_jni.c`) removed. Retained strictly zero-UI Android OS boundary classes in `shim/org/glassyass/launcher/`:
  - `OsBridge.java` (`NativeActivity` subclass + single direct ByteBuffer SPSC ring IPC + startup FreeSans font stream + off-hot-path WhiteSur/PackageManager icon decoder + OS intent/hardware actions)
  - `Updates.java` & `UpdateFeed.java` (official GitHub Releases `JobService` + `PackageInstaller` + `Result` receiver)
  - `ControlMusic.java` (`NotificationListenerService` eligibility stub for `MediaSessionManager`)

## 2. Verified Toolchains & Multi-ABI Support
- **Main `GlassyAss.apk` (API 26–36, `extractNativeLibs="false"`, 16 KiB ELF alignment):**
  - `arm64-v8a`: `aarch64-linux-gnu-gcc 16.2.0` (`-march=armv8-a -ffixed-x18 -mno-outline-atomics`)
  - `armeabi-v7a`: `arm-none-eabi-gcc 16.2.0` / CI `arm-linux-gnu-gcc` (`-march=armv7-a -mthumb -mabi=aapcs-linux -mfloat-abi=softfp -mfpu=vfpv3-d16`)
  - `x86_64`: `gcc 16.2.1` (`-march=x86-64 -mtune=generic -mstack-protector-guard=global`)
  - `x86`: `gcc 16.2.1` (`-m32 -march=i686 -msse2 -mfpmath=sse -mstackrealign -mstack-protector-guard=global`, auto-included when 32-bit `libgcc.a` is present)
- **Standalone `GlassyAss-Legacy-unsigned.apk` (Android 1.0 API 1 – API 36, DEX 035, UTF-16 `aapt`):**
  - `armeabi` (ARMv5TE soft-float), `x86`, `x86_64`, `arm64-v8a` via `legacy/build.sh`.
- **Host CUDA Autotuner (`tools/cuda_opt/`):**
  - RTX 4090 CUDA 13.5, 3 rounds × 144,000 parameter configs -> committed `generated/tuned_params.h` (never linked into APK; CPU-only hosts reuse snapshot via `GLASSYASS_USE_SNAPSHOT=1`).

## 3. Verified Live KVM Emulator Parity (`glassy_api26`, Android 8.0 x86_64)
Every screen captured live and verified 1:1 side-by-side against pre-migration `cdec03c` reference screenshots:
- `01_welcome.png`: Live Home underneath, 7-stop dark scrim, top-right `Skip` pill, bold FreeSans `Welcome to GlassyAss`, wrapped subtitle, 5 dashes, white `Continue` pill.
- `02_home.png`: Exact `Night` (palette 4) flowing ribbon wallpaper, top-right horizontal white Control Center bar, Clock 2×2 widget (`Clock` caption) + Calendar 2×2 widget (`Calendar` caption, red `DECEMBER`, red disc on today), 16 real WhiteSur/Android squircle icons with rims & shadowed FreeSans captions (`Home Settings`, `Weather`, `Calendar` live date, `Gallery`, `Calculator`, `Clock` live hands, `Themes`, `Contacts`, `App Lock`, `Game Picks`, `Control Center`, `App Picks`, `Email`, `Music`, `Settings`, `Gestures Builder`), glossy cyan `LiteFinish.SKY` Aero `"Q Search"` pill & 4-icon Dock (`automatic_mode()` selects `FULL`/`FROST`/`AERO`/`FAST` per `native/power.h`).
- `03_control_center.png`: Vector icons (airplane, green cellular tower, blue Wi-Fi, 3-circle cluster, `"Not Playing"` + filled `<< > >>` triangles, rotation lock, bell-slash, `"30m Screen Timeout"`, yellow sun brightness & blue speaker volume vertical sliders, 9 vector shortcut circles, right 3-page rail).
- `04_search.png`: Live soft keyboard text input (`"Cal"`) filtering ranked results with real icons.
- `05_library.png`: Glossy `"Q App Library"` bar + 2-column category cards (`Suggestions`, `Recently Added`, `Mini Apps`, `Utilities`, `Other`) with 3 big icons + 2×2 mini-icon cluster.
- `06_settings.png`: Live Wallpaper Palette switcher (`Tide/Dusk/Jade/Iris/Night`), 6 Liquid Ass recipes, `Render Mode` (`AUTO/FULL/FROST/AERO/FAST`), `WhiteSur Icons`, `Show App Labels`, `Clock & Calendar`, `Grid Columns`, `Embedded Legacy Home`, `Set Default Home`, `Launcher Updates`, `Welcome Guide`.
- `07_weather.png`: `native/mini.c` painted sunny sky + glowing sun + `21C Sunny` + 10-day forecast glass card.
- `08_calculator.png`: `native/mini.c` `keypad_layout()` + `native/calculator.c` computing `7 + 8 = 15` live from touch taps.
- `09_legacy_home.png`: Embedded Legacy Home (`src/legacy/legacy_workspace.c`) with 6 palettes, 4-pin dock, and `Regular` switch back.

## 4. Verification Gates Summary
- `./test.sh` & `./test.sh --sanitize` (ASan + UBSan + LSan): **100% PASS** (32 `native/` suites + `test_core_c23` + `test_simd_equiv` + `test_legacy_c23` + `test_ttf_font` + `test_scene_c23` across 11 screens with 0 hot-path JNI violations, 0 leaks).
- `UpdateFeedTest.java` against `shim/org/glassyass/launcher/UpdateFeed.java`: **PASS**.
- `readelf -d` / `nm -D` (`tests/check_native.py`): **PASS** across all 4 ABIs (`exports=3`, full RELRO, `BIND_NOW`, NX, W^X, 16 KiB LOAD alignment, zero glibc/libvulkan DT_NEEDED).
- Reproducible signed APK (`./build.sh` × 2): **BIT-FOR-BIT IDENTICAL SHA-256**.
- Fallback / CI / PGO gates (`GLASSYASS_NO_OPT=1`, `GLASSYASS_STRIP_STUB_DEBUG=1`, `GLASSYASS_PGO=generate`, `bash legacy/build.sh`, `make -C root-lab`, `GLASSYASS_USE_SNAPSHOT=1`): **ALL PASS**.
