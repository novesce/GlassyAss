#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# Run at the root of a built tree. No phone access, package installation
# or source rewrite. BASE_APK must correspond to the supplied revision.
set -euo pipefail
cd "$(dirname "$0")/../.."
if [[ $# != 1 && $# != 2 ]]; then
    echo "Usage: $0 BASE_REVISION [BASE_APK]" >&2
    exit 2
fi
rev=$(git rev-parse --verify --end-of-options "$1^{commit}")
test -d build/classes || { echo "Run bash build.sh first" >&2; exit 1; }
bash test.sh
bash tools/test-bridge.sh
python3 -B tools/parity/verify.py
bash tools/gfx/check.sh --against "$rev"
if [[ $# == 1 ]]; then
    echo "Host checks passed. Android pixels untested."
    exit 0
fi
: "${ANDROID_SERIAL:?Select a disposable Android emulator}"
[[ "$ANDROID_SERIAL" == emulator-* && $(adb shell getprop ro.kernel.qemu | tr -d '\r') == 1 ]]
test -s "$2" && test -s build/GlassyAss.apk
out=build/gnu23-port
mkdir -p "$out"
for version in reference current; do
    apk=$2
    if [[ $version == current ]]; then apk=build/GlassyAss.apk; fi
    bash tools/simd/android.sh --glass "$apk" > "$out/$version.lens"
    awk '/ hash=/{print $1, $2, $3}' "$out/$version.lens" > "$out/$version.hash"
    [[ $(wc -l < "$out/$version.hash") == 12 ]]
done
diff -u "$out/reference.hash" "$out/current.hash"
bash tools/simd/android.sh --shelf
echo "Android lens and shelf comparisons passed. Device energy and performance require separate traces."
