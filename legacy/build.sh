#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# Build the standalone launcher without staging or signing the main app.
set -euo pipefail
export LC_ALL=C
here=$(cd "$(dirname "$0")" && pwd)
root=$(dirname "$here")
source "$root/tools/gcc/android.sh"
cache="$HOME/.cache/pear-launcher"
sdk=${ANDROID_SDK_ROOT:-${ANDROID_HOME:-$HOME/.local/share/pear-music/android-player/sdk}}
tools=${ANDROID_BUILD_TOOLS:-$(find "$sdk/build-tools" -mindepth 1 -maxdepth 1 -type d | sort -V | tail -1)}
jar=${ANDROID_JAR:-"$sdk/platforms/android-36/android.jar"}
if [[ ! -f "$jar" && -z ${ANDROID_JAR:-} ]]; then jar="$cache/android-36/android.jar"; fi
# An original Android 1.0 boot class path catches newer API calls at compile
# time. Keep the modern framework for aapt's manifest attribute definitions.
bootjar=${LEGACY_ANDROID_JAR:-"$sdk/platforms/android-1/android.jar"}
if [[ ! -f "$bootjar" && -z ${LEGACY_ANDROID_JAR:-} ]]; then bootjar="$jar"; fi
ndk=${ANDROID_NDK_HOME:-"$cache/android-ndk-r29"}
sysroot="$ndk/toolchains/llvm/prebuilt/linux-x86_64/sysroot"
include="$sysroot/usr/include"
apk="$root/build/GlassyAss-Legacy-unsigned.apk"
api=1

for input in "$here/AndroidManifest.xml" "$jar" "$bootjar" "$include/jni.h" "$tools"/{aapt,d8,zipalign}; do
  [[ -f "$input" ]] || { echo "Missing $input" >&2; exit 1; }
done
mkdir -p "$root/build"
work=$(mktemp -d "$root/build/legacy.XXXXXXXX")
trap 'rm -rf -- "$work"' EXIT
mkdir "$work"/{classes,dex,gen,jni}

shopt -s globstar nullglob
sources=("$here"/src/**/*.java)
native=("$here"/native/*.c)
(( ${#sources[@]} && ${#native[@]} )) || { echo "Missing Legacy Java or C sources" >&2; exit 1; }

resources=()
if [[ -d "$here/res" ]]; then
  resources+=(-S "$here/res")
fi
mkdir -p "$work/res/drawable"
(cd "$root" && bash "$here/glass.sh" "$work/res")
resources+=(-S "$work/res")
version=()
if [[ -n ${GLASSYASS_VERSION_CODE:-} ]]; then
  version+=(--replace-version --version-code "$GLASSYASS_VERSION_CODE")
fi
# Android 1.0 cannot read UTF-8 resource string pools. Classic aapt can
# force UTF-16 for both the resource table and compiled XML.
"$tools/aapt" package -f --utf16 --min-sdk-version "$api" -I "$jar" \
  -M "$here/AndroidManifest.xml" --auto-add-overlay "${resources[@]}" \
  -m -J "$work/gen" -F "$work/base.apk" "${version[@]}"

echo "Java boot class path: $bootjar"
javac -encoding UTF-8 -source 8 -target 8 -Xlint:-options -bootclasspath "$bootjar" \
  -h "$work/jni" -d "$work/classes" "${sources[@]}" "$work"/gen/**/*.java
# Optional platform services are isolated from the API 1 verifier.
javac -encoding UTF-8 -source 8 -target 8 -Xlint:-options -bootclasspath "$jar" \
  -cp "$work/classes" -d "$work/classes" "$here"/modern/*.java
"$tools/d8" --release --min-api "$api" --thread-count 1 --lib "$jar" \
  --output "$work/dex" "$work"/classes/**/*.class

# Check the pre-NDK fallback against the exact GNU23 policy.
jdk=$(dirname "$(readlink -f "$(command -v javac)")")/..
gcc -std=gnu23 -O2 -shared -fPIC -I "$jdk/include" -I "$jdk/include/linux" \
  "$here/native/fast.c" -o "$work/test.so"
javac -cp "$work/classes:$jar" -d "$work/test" "$here"/tests/{PlanTest,AttachTest,LegacyBatchTest}.java
java -cp "$work/test:$work/classes:$jar" org.glassyass.launcher.legacy.PlanTest "$work/test.so"
java -cp "$work/test:$work/classes:$jar" org.glassyass.launcher.legacy.AttachTest "$work/test.so"
java -cp "$work/test:$work/classes:$jar" org.glassyass.launcher.legacy.LegacyBatchTest "$work/test.so"

# Compile against javac's declarations. Only the JNI function table is needed
# from Android. Current Bionic stubs and CRT objects require much newer CPUs.
for header in "$work"/jni/*.h; do
  printf '#include "%s"\n' "${header##*/}"
done > "$work/jni/bindings.inc"

for abi in "${legacy_abis[@]}"; do
  android_library legacy "$abi" "$work" "$work/jni/bindings.inc" "${native[@]}"
done

python3 - "$work" "$root/LICENSE" <<'PY'
import re
import subprocess
import sys
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED

work = Path(sys.argv[1])
dex = work / "dex/classes.dex"
if (work / "dex/classes2.dex").exists() or dex.read_bytes()[:8] != b"dex\n035\0":
    raise SystemExit("Legacy requires a single DEX 035")
headers = "\n".join(p.read_text() for p in (work / "jni").glob("*.h"))
declared = set(re.findall(r"JNICALL\s+(Java_\w+)", headers))
with ZipFile(work / "base.apk", "a") as apk:
    apk.write(dex, "classes.dex", compress_type=ZIP_DEFLATED)
    apk.write(sys.argv[2], "assets/licenses/GlassyAss.txt", compress_type=ZIP_DEFLATED)
    for lib in sorted(work.glob("lib/*/libfast.so")):
        elf = subprocess.check_output(["readelf", "-W", "-h", "-A", "-d", "--dyn-syms", lib], text=True)
        if "NEEDED" in elf or "TEXTREL" in elf:
            raise SystemExit(f"{lib}: expected a freestanding position-independent library")
        if lib.parent.name == "armeabi" and ("soft-float ABI" not in elf or
                                            not re.search(r"Tag_CPU_arch:\s+v5TE\b", elf)):
            raise SystemExit("armeabi requires ARMv5TE soft float")
        exported = set(re.findall(r"FUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+(Java_\w+)", elf))
        if not declared or exported != declared:
            raise SystemExit(f"{lib}: Java/JNI mismatch {declared ^ exported}")
        apk.write(lib, lib.relative_to(work))
PY
python3 "$root/tools/gcc/normalize.py" "$work/base.apk"
"$tools/zipalign" -P 16 4 "$work/base.apk" "$work/aligned.apk"
"$tools/zipalign" -c -P 16 4 "$work/aligned.apk"
mv -f "$work/aligned.apk" "$apk"
echo "$apk"
