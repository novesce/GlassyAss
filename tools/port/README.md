# Checking Java arithmetic against GNU23 and CUDA

Run `bash tools/port/migrate.sh` from this checkout. It needs the Android
build environment, a JDK supporting release 17, GCC with GNU23, Python 3,
binutils, nvcc and a local NVIDIA GPU. Use `--cpu-only` to run the Java
and GCC checks on a machine without CUDA.

To include launcher behavior and pixel checks, first build the regular
APK from the same checkout. Select a disposable emulator with ANDROID_SERIAL
and supply a trusted local revision and its matching regular APK.

```sh
bash build.sh
bash tools/port/migrate.sh --against "$base_commit" "$base_apk"
```

Omit the APK for host tests only. To rerun the behavior and pixel tests
without regenerating code, run `bash tools/port/check.sh "$base_commit" "$base_apk"`.
The emulator runner uses temporary files and never installs a package.

## Shipped calculations

The first step checks the [regular](../../native/ported.h) and
[freestanding Legacy](../../legacy/native/legacy_kernels.h) headers.
Both are generated from [Reviewed.java](Reviewed.java), a host-only set of
typed references taken from the Android callbacks. Each name describes its
use in a native batch. Candidate numbers depend on source order and must
never be used in a batch. Reference functions take their parameters in
first-use order, declare only compile-time constants, and return one pure
expression. The generator rejects partial translations and field captures.
The `port_legacy_` prefix selects the integer-only header. It uses
`port_int.h` so old ARM targets need no math library.

After reviewing a candidate, move its calculation into a named reference,
check its parameter order, and call the generated inline function inside
the native plan. Exercise the plan as a whole in a separate test. Run
`bash tools/port/review.sh --write` to regenerate both headers after a
successful differential check. Add `--cpu-only` for hosts without CUDA.
The normal check regenerates into a temporary directory and fails on any
header drift in either target. The host JNI suite runs the CPU check in CI. Android only
builds native plans and the Java platform adapters.

Run `bash tools/port/review.sh --sweep` to benchmark the pinned functions.
Read `build/gnu23-port/reviewed-sweep.json` for code sizes and ten CPU times
per profile. The release-host profile uses the main optimizer flags with
a host ABI. Android builds keep frame and image processing at `-O3` while
compiling selected setup and dispatch units with `-Os -ftree-vectorize`.

## Finding new candidates

The scanner resolves types with javac, using both Android resource namespaces.
It walks src, legacy/src and legacy/modern. Results stay in build/gnu23-port.

* `files.tsv` totals the four method categories and expression count per
  Android source. A partial method can contain many candidate expressions.
* `methods.tsv` distinguishes native declarations, convertible return bodies,
  partially extracted methods and methods needing manual work.
* `kernels.tsv` maps each function to a file, line, method, ordered inputs
  and the original expression. Repeated expressions have separate entries.
* `include/candidates.h` contains inline functions for review. The Java
  reference in `Samples.java` uses the original expressions and declared
  input types. The reference and native evaluator share the same input words.
* `sweep.json` records the tested GCC options, CPU timings, executable text
  sizes and Pareto membership. CUDA verifies the CPU ranking in GPU runs.

The extractor handles up to eight boolean, int and float inputs. It handles
Java wraparound, masked shifts, saturating float casts, signed zero and
selected Math overloads. It declines volatile access, general method calls,
array dereferences, writes and potentially throwing integer division. A
fragment inside a callback is a candidate with explicit scalar inputs.
Its owning Android object, control flow and side effects stay in Java.
Even a complete return expression still needs its calling convention.

## Comparing scans

Keep the first scan directory before changing the source. Record reviewed
bindings in a tab-separated file with columns `kernel` and `function`,
using the first scan's IDs and the permanent helper names. After the next
scan, run this command at the repository root.

```sh
python3 tools/port/map.py before build/gnu23-port bindings.tsv mapping.tsv
```

The map rejects a binding unless the candidate and generated helper match
after renaming parameters and a production source references the helper.
References may include fallback paths. The Java column pairs exact matches
by filename, method, inputs and expression in occurrence order, starting
with unbound candidates. Rewrites and removals both leave that column empty.

## What counts as evidence

Each expression gets 16,384 inputs including integer limits, float bit
patterns, small coordinates, infinities and NaNs. Float results use Java's
canonical NaN representation. The verifier streams up to 256 rows at once.
The harness checks every timed output too. A failed comparison stops the run.
The original `bash tools/port.sh` still checks the reviewed math in native/.

The seven host profiles use the same synthetic workload. Timings exclude disk
reads and result checks. They do not include Android dispatch or JNI.
Host-specific flags and generated candidates never enter an APK automatically.
Keep small operations together in an existing batch before testing on Android.

The optional integration checks exercise launcher behavior, JNI, complete
glass planes, Android lens hashes, foreground occlusion, opaque copies and
texture handoff. They cover specific inputs. They cannot certify every
screen, gesture or phone. Use matched swipe captures with
[the Android pacing comparison](../cuda_opt/README.md) to check frame tails
and PSS. Battery claims require separate energy measurements on hardware.
