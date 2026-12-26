#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# Verify the shipped header first, then scan for new candidates on the host.
set -euo pipefail
cd "$(dirname "$0")/../.."
cpu=()
if [[ ${1:-} == --cpu-only ]]; then cpu=(--cpu-only); shift; fi
if (( $# )) && [[ $1 != --against || $# -lt 2 || $# -gt 3 ]]; then
    echo "Usage: $0 [--cpu-only] [--against BASE_REVISION [BASE_APK]]" >&2
    exit 2
fi
bash tools/port/review.sh "${cpu[@]}"
out=build/gnu23-port
mkdir -p "$out"/{classes,legacy,modern,compact/drawable,include}
rm -f "$out/sweep.json"
sdk=${ANDROID_SDK_ROOT:-${ANDROID_HOME:-$HOME/.local/share/pear-music/android-player/sdk}}
tools=${ANDROID_BUILD_TOOLS:-$(find "$sdk/build-tools" -mindepth 1 -maxdepth 1 -type d | sort -V | tail -1)}
jar=${ANDROID_JAR:-"$sdk/platforms/android-36/android.jar"}
if [[ ! -f "$jar" && -z ${ANDROID_JAR:-} ]]; then jar="$HOME/.cache/pear-launcher/android-36/android.jar"; fi
# Generate the two resource namespaces from this checkout. Never depend
# on stale R classes lying around from a previous Android build.
"$tools/aapt2" compile --dir res -o "$out/res.zip"
bash legacy/glass.sh "$out/compact"
mkdir -p "$out/compact/layout"
cp legacy/res/layout/viewport.xml "$out/compact/layout"
"$tools/aapt2" compile --dir "$out/compact" -o "$out/compact.zip"
"$tools/aapt2" link -o "$out/resources.apk" -I "$jar" --manifest AndroidManifest.xml \
  --java "$out/modern" "$out/res.zip" "$out/compact.zip"
"$tools/aapt2" compile --dir legacy/res -o "$out/legacy.zip"
"$tools/aapt2" link -o "$out/legacy.apk" -I "$jar" --manifest legacy/AndroidManifest.xml \
  --java "$out/legacy" "$out/legacy.zip" -R "$out/compact.zip" --auto-add-overlay
javac --release 17 -d "$out/classes" tools/port/Extract.java
java -cp "$out/classes" Extract "$out" "$jar" "$out/modern/org/glassyass/launcher/R.java" \
  "$out/legacy/org/glassyass/launcher/legacy/R.java"
javac --release 17 -d "$out/classes" "$out/Samples.java"
java -cp "$out/classes" Samples "$out/samples.bin"
mv "$out/candidates.h" "$out/eval.h" "$out/include/"
cp native/{port_semantics,port_int}.h "$out/include/"
if (( ! ${#cpu[@]} )); then
    gcc -std=gnu23 -O2 -ffp-contract=off -fno-math-errno -Itools/port -I"$out/include" \
        -c tools/port/cpu.c -o "$out/cpu.o"
    "${NVCC:-nvcc}" -O2 -std=c++17 -arch=native --fmad=false --ftz=false --prec-div=true \
        -Itools/port -I"$out/include" tools/port/verify.cu "$out/cpu.o" -o "$out/verify"
    "$out/verify" <"$out/samples.bin"
fi
python3 -B tools/port/sweep.py "$out" "${cpu[@]}"
if (( $# )); then
    shift
    bash tools/port/check.sh "$@"
fi
