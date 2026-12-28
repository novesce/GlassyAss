#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# Host tests only. No APK, SDK mutation, emulator or device required.
set -euo pipefail
export JAVA_TOOL_OPTIONS=${JAVA_TOOL_OPTIONS:--XX:ActiveProcessorCount=2}
cd "$(dirname "$0")/../.."
source tools/gcc/gnu23.sh
sdk=${ANDROID_SDK_ROOT:-${ANDROID_HOME:-$HOME/.local/share/pear-music/android-player/sdk}}
jar=${ANDROID_JAR:-"$sdk/platforms/android-36/android.jar"}
if [[ ! -f "$jar" && -z ${ANDROID_JAR:-} ]]; then jar="$HOME/.cache/pear-launcher/android-36/android.jar"; fi
boot=${LEGACY_ANDROID_JAR:-"$sdk/platforms/android-1/android.jar"}
if [[ ! -f "$boot" && -z ${LEGACY_ANDROID_JAR:-} ]]; then boot="$jar"; fi
[[ -f "$boot" && -f "$jar" ]] || { echo "Missing Android jar: $boot or $jar" >&2; exit 1; }
echo "Workspace boot class path: $boot"
tmp=${TMPDIR:-"$PWD/build"}
mkdir -p "$tmp"
work=$(mktemp -d "$(cd "$tmp" && pwd)/legacy.XXXXXXXX")
trap 'rm -rf -- "$work"' EXIT
jdk=$(dirname "$(readlink -f "$(command -v javac)")")/..
mkdir "$work/classes" "$work/jni"
javac -J-XX:TieredStopAtLevel=1 -encoding UTF-8 -source 8 -target 8 -Xlint:-options \
    -bootclasspath "$boot" -h "$work/jni" -d "$work/classes" \
    legacy/src/org/glassyass/launcher/legacy/Workspace.java
"${CC:-gcc}" "${gnu23_flags[@]}" -O2 -Wall -Wextra -Werror -shared -fPIC \
    -I "$jdk/include" -I "$jdk/include/linux" -include "$work/jni/org_glassyass_launcher_legacy_Workspace.h" \
    legacy/native/fast.c -o "$work/fast.so"
javac -J-XX:TieredStopAtLevel=1 -encoding UTF-8 -source 8 -target 8 -Xlint:-options \
    -bootclasspath "$jar" -cp "$work/classes" -d "$work/classes" legacy/modern/*.java
javac -J-XX:TieredStopAtLevel=1 -encoding UTF-8 -cp "$work/classes:$jar" -d "$work/classes" \
    legacy/tests/{PlanTest,AttachTest,LegacyBatchTest,CompactTest,SmallTest}.java tests/legacy_port.java
for test in PlanTest AttachTest LegacyBatchTest CompactTest SmallTest legacy_port; do
    java -Xcheck:jni -cp "$work/classes:$jar" "org.glassyass.launcher.legacy.$test" "$work/fast.so"
done
