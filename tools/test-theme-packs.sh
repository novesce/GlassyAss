#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
set -euo pipefail
cd "$(dirname "$0")/.."
source tools/gcc/gnu23.sh
out=$(mktemp -d)
trap 'rm -rf -- "$out"' EXIT
cc=${CC:-gcc}
flags=("${gnu23_flags[@]}" -Wall -Wextra -Werror -I native -O2)
"$cc" "${flags[@]}" native/{theme_pack,roles,workspace}.c tests/theme_pack.c -lm -o "$out/catalog"
"$out/catalog"
jdk=${JAVA_HOME:-$(dirname "$(dirname "$(readlink -f "$(command -v javac)")")")}
"$jdk/bin/javac" --release 11 -d "$out" -h "$out" src/org/glassyass/launcher/{ThemePacks,UpdateFeed}.java \
    tests/ThemePacksTest.java
"$cc" "${flags[@]}" -I"$jdk/include" -I"$jdk/include/linux" -fPIC -shared \
    -include "$out/org_glassyass_launcher_ThemePacks.h" native/theme_pack{,_jni}.c -o "$out/libthemes.so"
jvm=()
if "$jdk/bin/java" --enable-native-access=ALL-UNNAMED -version >/dev/null 2>&1; then
    jvm+=(--enable-native-access=ALL-UNNAMED)
fi
"$jdk/bin/java" "${jvm[@]}" -ea -Xcheck:jni -Djava.library.path="$out" -cp "$out" org.glassyass.launcher.ThemePacksTest "$@"
