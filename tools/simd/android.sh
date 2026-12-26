#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# Run after build.sh, using a disposable Android emulator. The benchmark
# uses synthetic inputs and loads the APK without installing or launching it.
set -euo pipefail
cd "$(dirname "$0")/../.."
: "${ANDROID_SERIAL:?Select a disposable emulator with ANDROID_SERIAL}"
[[ $ANDROID_SERIAL == emulator-* && $(adb shell getprop ro.kernel.qemu | tr -d '\r') == 1 ]]
sdk=${ANDROID_SDK_ROOT:-${ANDROID_HOME:-$HOME/.local/share/pear-music/android-player/sdk}}
tools=${ANDROID_BUILD_TOOLS:-$(find "$sdk/build-tools" -mindepth 1 -maxdepth 1 -type d | sort -V | tail -1)}
jar=${ANDROID_JAR:-$sdk/platforms/android-36/android.jar}
[[ -f $jar ]] || jar="$HOME/.cache/pear-launcher/android-36/android.jar"
entry=SearchRound
source=tools/simd/SearchRound.java
if [[ ${1:-} == --glass ]]; then
    entry=LensRound
    source=tools/gfx/LensRound.java
    shift
elif [[ ${1:-} == --clock ]]; then
    entry=ClockRound
    source=tools/gfx/ClockRound.java
    shift
elif [[ ${1:-} == --shelf ]]; then
    entry=ShelfRound
    source=tools/gfx/ShelfRound.java
    shift
fi
apk=${1:-build/GlassyAss.apk}
abi=$(adb shell getprop ro.product.cpu.abi | tr -d '\r')
work=$(mktemp -d "$PWD/build/search.XXXXXXXX")
remote=/data/local/tmp/$(basename "$work")
trap 'rm -rf -- "$work"' EXIT
mkdir "$work/dex"
javac --release 11 -cp "build/classes:$jar" -d "$work" "$source"
"$tools/d8" --min-api 26 --lib "$jar" --classpath build/classes --output "$work/dex" \
    "$work/org/glassyass/launcher/${entry}.class"
unzip -p "$apk" "lib/$abi/libglassyass.so" > "$work/libglassyass.so"
adb shell mkdir "$remote"
trap 'adb shell rm -rf "$remote"; rm -rf -- "$work"' EXIT
adb push -q "$work/libglassyass.so" "$work/dex/classes.dex" "$remote/"
adb push -q "$apk" "$remote/launcher.apk"
adb shell "cd $remote && chmod 444 classes.dex launcher.apk && chmod 555 libglassyass.so"
for round in 1 2 3; do
    adb shell "CLASSPATH=$remote/classes.dex:$remote/launcher.apk app_process -Djava.library.path=$remote / org.glassyass.launcher.$entry"
done
