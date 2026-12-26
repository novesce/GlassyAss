#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# Compare old and new renderers inside one Android software Canvas process.
# No launcher installation or access to a personal device is required.
set -euo pipefail
cd "$(dirname "$0")/../.."
ref=52ef49b37a6c8544feb4fc6981674d7a099f7d7a
src=src/org/glassyass/launcher
mkdir -p build
work=$(mktemp -d "$PWD/build/look.XXXXXXXX")
trap 'rm -rf -- "$work"' EXIT
mkdir -p "$work/classes" "$work/dex"
git show "$ref:$src/Look.java" | sed -E 's/\bLook\b/OldLook/g' > "$work/OldLook.java"
bash tools/test-look.sh
javac -cp build/look-test -d "$work/classes" "$work/OldLook.java" tools/look/Compare.java
java -ea -Djava.library.path=build/look-test -cp "build/look-test:$work/classes" org.glassyass.launcher.Compare
[[ ${1:-} == --emulator ]] || exit 0
[[ ${ANDROID_SERIAL:-} =~ ^emulator-[0-9]+$ && $(adb shell getprop ro.kernel.qemu | tr -d '\r') == 1 ]]
sdk=${ANDROID_SDK_ROOT:-${ANDROID_HOME:-$HOME/.local/share/pear-music/android-player/sdk}}
tools=${ANDROID_BUILD_TOOLS:-$(find "$sdk/build-tools" -mindepth 1 -maxdepth 1 -type d | sort -V | tail -1)}
jar=${ANDROID_JAR:-$sdk/platforms/android-36/android.jar}
[[ -f $jar ]] || jar="$HOME/.cache/pear-launcher/android-36/android.jar"
abi=$(adb shell getprop ro.product.cpu.abi | tr -d '\r')
unzip -p "${2:-build/GlassyAss.apk}" "lib/$abi/libglassyass.so" > "$work/libglassyass.so"
remote=/data/local/tmp/$(basename "$work")
adb shell mkdir "$remote"
trap 'adb shell rm -rf "$remote"; rm -rf -- "$work"' EXIT
git show "$ref:$src/Coating.java" | sed -E 's/\bCoating\b/Original/g' > "$work/Original.java"
sed "s|System.loadLibrary(\"glassyass\")|System.load(\"$remote/libglassyass.so\")|" "$src/Look.java" > "$work/Look.java"
# Keep the exact tile factory but omit the Activity-dependent photo picker.
{ sed '/private File dir/,$d' "$src/Textures.java"; echo '}'; } > "$work/Textures.java"
mkdir "$work/graphics"
javac --release 11 -cp "$jar" -d "$work/graphics" "$work"/{Look,Original,Textures}.java \
    "$src/Coating.java" tools/look/Render.java
"$tools/d8" --min-api 26 --lib "$jar" --output "$work/dex" "$work"/graphics/org/glassyass/launcher/*.class
adb push "$work/libglassyass.so" "$work/dex/classes.dex" "$remote/" >/dev/null
adb shell "cd $remote && chmod 444 classes.dex && CLASSPATH=$remote/classes.dex app_process / org.glassyass.launcher.Render"
