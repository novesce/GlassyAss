#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# Compile the pinned Java references and prove that the exact inline
# header used by the launcher agrees with their integer and float results.
set -euo pipefail
cd "$(dirname "$0")/../.."
cpu=0 write=0 sweep=0
for arg in "$@"; do
    case "$arg" in
        --cpu-only) cpu=1 ;;
        --write) write=1 ;;
        --sweep) sweep=1 ;;
        *) echo "Usage: $0 [--cpu-only] [--write] [--sweep]" >&2; exit 2 ;;
    esac
done
mkdir -p build
out=$(mktemp -d "$PWD/build/ported.XXXXXXXX")
trap 'rm -rf -- "$out"' EXIT
javac --release 17 -d "$out" tools/port/Extract.java
java -cp "$out" Extract "$out" --reviewed
if (( ! write )); then
    cmp "$out/candidates.h" native/ported.h
    cmp "$out/legacy/native/legacy_kernels.h" legacy/native/legacy_kernels.h
fi
javac --release 17 -d "$out" tools/port/Reviewed.java "$out/Samples.java"
java -cp "$out" Samples "$out/samples.bin"
mkdir "$out/native"
cp native/{port_semantics,port_int}.h "$out/native/"
flags=(-std=gnu23 -O3 -ffp-contract=off -fno-math-errno -I"$out" -I"$out/native")
if ((cpu)); then
    gcc "${flags[@]}" tools/port/measure.c -lm -o "$out/verify"
    "$out/verify" <"$out/samples.bin" >/dev/null
    echo "GCC and reviewed Java results agree"
else
    gcc "${flags[@]}" -c tools/port/cpu.c -o "$out/cpu.o"
    "${NVCC:-nvcc}" -O2 -std=c++17 -arch=native --fmad=false --ftz=false --prec-div=true \
        -I"$out" -I"$out/native" tools/port/verify.cu "$out/cpu.o" -o "$out/verify"
    "$out/verify" <"$out/samples.bin"
fi
if ((write)); then
    cp "$out/candidates.h" native/ported.h
    cp "$out/legacy/native/legacy_kernels.h" legacy/native/
fi

if ((sweep)); then
    # Measure the exact production helpers including Legacy, independently of
    # the as-yet-unreviewed Java expressions scanned by migrate.sh.
    options=()
    if ((cpu)); then options+=(--cpu-only); fi
    python3 -B tools/port/sweep.py "$out" "${options[@]}"
    mkdir -p build/gnu23-port
    mv "$out/sweep.json" build/gnu23-port/reviewed-sweep.json
fi
