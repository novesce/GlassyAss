# GCC GNU23 Android builds

Run `bash tools/gcc/check-gnu23.sh` to check the host compiler. The native
test suite runs this in CI. Both APK builds and the host C and JNI tests
source `tools/gcc/gnu23.sh`, which requires `-std=gnu23` and injects
`native/gnu23.h` into every C file. The probe compiles GNU statement
expressions alongside C23 syntax, then verifies that strict C23 and
GNU17 each fail at the guard.

Run `bash tools/gcc/check.sh` for local compiler and linker probes only.
It builds tiny shared objects for both ABI sets in release and fallback modes,
checks rejected imports and versions, compares two x86-64 links and synthetic
ZIPs, and exercises a host GCC profile round trip.

The ordinary packaging scripts use the API 26 NDK sysroot for the main app.
Legacy API 1 predates the NDK and stays freestanding, without CRT or libc.
GCC performs GNU23 compilation and LTO. NDK LLD folds identical code after GCC
emits a relocatable ELF. Floating-point contraction stays off. For either
script, `GLASSYASS_FALLBACK=1` disables LTO, ICF and all profile flags,
and uses GNU ld. For example, run `GLASSYASS_FALLBACK=1 bash build.sh`.
Use the same SDK, compiler, version code and inputs for reproducibility.
ZIP timestamps use SOURCE_DATE_EPOCH in UTC, with a 1980 floor and default.
Normalization runs before alignment and any existing signing step.

## Optional profiling

Profiles live under `$GLASSYASS_PROFILE_DIR/<modern|legacy>/<abi>/`, defaulting
to `build/profiles/<modern|legacy>/<abi>/`. Supply data for every target.

1. For the main app put a matching API 26 Android PIC `libgcov.a` in each
   ABI directory. Linux glibc and bare-metal runtimes are incompatible.
   Run `GLASSYASS_PGO=generate bash build.sh`.
2. Exercise the training build and ensure the runtime flushes before shutdown.
   A process kill does not flush gcov. Collect the resulting `*.gcda` files
   from `/data/data/org.glassyass.launcher/files/pgo/<abi>/` into the
   respective profile directories. GLASSYASS_PGO_OUTPUT overrides the device
   directory above the ABI. Use a writable path for the training user.
3. Run `GLASSYASS_PGO=use bash build.sh` with matching sources and compilers.
   Missing counters and coverage mismatches fail the build.

For sample-based optimization, supply a GCC-compatible `default.afdo` per ABI
and run either script with `GLASSYASS_PGO=auto`. This is the profiling path
for freestanding legacy builds. The scripts do not gather device data.
