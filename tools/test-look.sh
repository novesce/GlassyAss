#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
set -euo pipefail
cd "$(dirname "$0")/.."
source tools/gcc/gnu23.sh
out=build/look-test
mkdir -p "$out"
jdk=$(dirname "$(dirname "$(readlink -f "$(command -v javac)")")")
gcc "${gnu23_flags[@]}" -O3 -ffp-contract=off -Wall -Wextra -Werror -fPIC -shared \
    -I"$jdk/include" -I"$jdk/include/linux" native/look{,_jni}.c -o "$out/libglassyass.so"
javac -d "$out" src/org/glassyass/launcher/Look.java tests/LookTest.java
java -ea -Djava.library.path="$out" -cp "$out" org.glassyass.launcher.LookTest
