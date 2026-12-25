#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
set -euo pipefail
cd "$(dirname "$0")/.."
d=build/port
mkdir -p "$d"
javac --release 17 -d "$d" tools/port/Port.java
java -cp "$d" Port
javac --release 17 -d "$d" tools/port/LauncherMath.java "$d/Oracle.java"
java -cp "$d" Oracle
gcc -std=gnu23 -O2 -fvect-cost-model=dynamic -ffp-contract=off -I"$d" -c tools/port/cpu.c -o "$d/cpu.o"
nvcc -O3 -std=c++17 --fmad=false -arch=native -I"$d" tools/port/verify.cu "$d/cpu.o" -o "$d/verify"
"$d/verify" <"$d/samples.bin"
nvcc -O3 -std=c++17 -arch=native tools/port/factors.cu -o "$d/factors"
"$d/factors" >"$d/box_factors.h"
for header in box_factors.h launcher_math.h; do
    if [[ ${1:-} == --write ]]; then
        cp "$d/$header" native/
    else
        cmp "$d/$header" "native/$header"
    fi
done
