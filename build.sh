#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
set -euo pipefail
cd "$(dirname "$0")"
cache="$HOME/.cache/pear-launcher"
sdk=${ANDROID_SDK_ROOT:-${ANDROID_HOME:-$HOME/.local/share/pear-music/android-player/sdk}}
tools=${ANDROID_BUILD_TOOLS:-$(find "$sdk/build-tools" -mindepth 1 -maxdepth 1 -type d | sort -V | tail -1)}
jar=${ANDROID_JAR:-"$sdk/platforms/android-36/android.jar"}
if [[ ! -f "$jar" ]]; then jar="$cache/android-36/android.jar"; fi
ndk=${ANDROID_NDK_HOME:-"$cache/android-ndk-r29"}
sysroot="$ndk/toolchains/llvm/prebuilt/linux-x86_64/sysroot"
out=build
abis=(arm64-v8a armeabi-v7a x86_64)
mkdir -p "$out"/{classes,dex,gen,jni}
for tool in "$jar" "$tools/aapt2" "$sysroot/usr/include/jni.h"; do
  [[ -f "$tool" ]] || { echo "Missing $tool. See README.md."; exit 1; }
done
# Use Bionic headers, CRT and API stubs, never the host or cross libc.
api=26
for dir in "$HOME/.cache/glassyass"/{cross,armv7}/usr/bin; do
  if [[ -d "$dir" ]]; then export PATH="$PATH:$dir"; fi
done
# Every translation unit, including JNI glue, uses one release profile.
# Keep the baseline ISA on each ABI and strict FP for glass and gesture math.
sources=(native/*.c native/glass/*.c legacy/native/fast.c)
optimize=(-O2 -fvect-cost-model=dynamic -flto=auto -fipa-pta -fno-semantic-interposition
          -fno-math-errno -ffp-contract=off -fmerge-all-constants
          -fno-unwind-tables -fno-asynchronous-unwind-tables)
echo "Optimizing ${#sources[@]} GNU23 translation units per ABI"
# Prevent a previous application ID or extra DEX from leaking into a rebuild.
find "$out/gen" -type f -name 'R.java' -delete
find "$out/dex" -type f -name 'classes*.dex' -delete
"$tools/aapt2" compile --dir res -o "$out/res.zip"
mkdir -p "$out/compact/drawable" "$out/compact/layout"
bash legacy/glass.sh "$out/compact"
cp legacy/res/layout/viewport.xml "$out/compact/layout/"
"$tools/aapt2" compile --dir "$out/compact" -o "$out/compact.zip"
extra=("$out/compact.zip")
if [[ -n "${GLASSYASS_ICON_APK:-}" && -n "${GLASSYASS_SETTINGS_ART:-}" ]]; then
  art=$(mktemp -d "$out/art.XXXXXXXX")
  trap 'rm -rf -- "$art"' EXIT
  python3 tests/private_settings_art.py "$GLASSYASS_SETTINGS_ART" "$art"
  "$tools/aapt2" compile --dir "$art" -o "$art/icons.zip"
  extra+=("$art/icons.zip")
fi
# Archives have no .git directory. CI passes the full-history count of each
# revision, so a descendant always has a higher code and reruns are stable.
code=${GLASSYASS_VERSION_CODE:-10000}
if [[ -z ${GLASSYASS_VERSION_CODE:-} && -e .git ]]; then
  code=$((10000 + $(git rev-list --count HEAD)))
fi
[[ $code =~ ^[1-9][0-9]{4,9}$ && $code -le 2100000000 ]] || { echo "Invalid Android version code" >&2; exit 1; }
"$tools/aapt2" link -o "$out/unsigned.apk" -I "$jar" --manifest AndroidManifest.xml \
  --replace-version --version-code "$code" --java "$out/gen" "$out/res.zip" "${extra[@]}"
find "$out/classes" -type f -name '*.class' -delete
find "$out/jni" -name 'org_glassyass_launcher_*.h' -delete
javac -h "$out/jni" -encoding UTF-8 -source 11 -target 11 -Xlint:-options -classpath "$jar" -d "$out/classes" \
  legacy/src/org/glassyass/launcher/legacy/Workspace.java legacy/modern/*.java \
  $(find src "$out/gen" -name '*.java' | LC_ALL=C sort)
# Compile against the actual declarations. A stale JNI signature must
# fail the build on the host rather than crashing on a user's device.
(cd "$out/jni" && printf '#include "jni/%s"\n' org_glassyass_launcher_*.h) >"$out/native-bindings.h"
for abi in "${abis[@]}"; do
  linker=()
  runtime=()
  if [[ $abi == arm64-v8a ]]; then
    target=aarch64-linux-android
    prefix=aarch64-linux-gnu-
    # Android reserves x18. Avoid runtime dispatch helpers from Linux libgcc.
    cpu=(-march=armv8-a -ffixed-x18 -mno-outline-atomics -fno-plt)
  elif [[ $abi == armeabi-v7a ]]; then
    target=arm-linux-androideabi
    prefix=${GLASSYASS_ARMV7_PREFIX:-arm-none-eabi-}
    cpu=(-march=armv7-a -mthumb -mabi=aapcs-linux -mfloat-abi=softfp -mfpu=vfpv3-d16 -fno-short-enums)
  else
    target=x86_64-linux-android
    prefix=
    cpu=(-march=x86-64 -mtune=generic -mstack-protector-guard=global -fno-plt)
  fi
  cc="${prefix}gcc"
  lib="$sysroot/usr/lib/$target/$api"
  crt="$lib"
  stubs="$lib"
  if [[ ${GLASSYASS_STRIP_STUB_DEBUG:-0} == 1 ]]; then
    # Azure's cross BFD lacks zstd. Strip only debug data from private
    # copies of the NDK link stubs. Never edit the SDK or ship these stubs.
    stubs="$out/stubs/$abi"
    mkdir -p "$stubs"
    for stub in libjnigraphics.so libm.so libc.so; do
      "$sysroot/../bin/llvm-objcopy" --strip-debug "$lib/$stub" "$stubs/$stub"
    done
  fi
  mkdir -p "$out/lib/$abi"
  so="$out/lib/$abi/libglassyass.so"
  command -v "$cc" >/dev/null || { echo "Missing $cc. See README.md."; exit 1; }
  echo "$abi Android API $api using $cc $("$cc" -dumpfullversion)"
  if [[ $abi == armeabi-v7a ]]; then
    # Azure Linux ships a Linux ARM linker. Local bare-metal toolchains
    # need the 32-bit emulation from AArch64 ld to honor -z relro.
    crt="$out/armv7"
    mkdir -p "$crt"
    if [[ $prefix == arm-none-eabi- ]]; then
      ln -sfnT "$(command -v aarch64-linux-gnu-ld)" "$crt/ld"
      linker+=(-B"$crt/")
    fi
    # Azure's ARM libgcc is hard-float only. CI supplies GCC's softfp
    # multilib instead. Only arithmetic helpers are linked from it.
    runtime=("${GLASSYASS_ARMV7_LIBGCC:-$("$cc" "${cpu[@]}" -print-libgcc-file-name)}")
    [[ -s ${runtime[0]} ]]
    linker+=(-Wl,-m,armelf_linux_eabi,--fix-cortex-a8,--exclude-libs,libgcc.a,--no-enum-size-warning)
    # r29 tags both CRT objects as NEON. Check that their code is entirely
    # scalar before letting GCC's objects specify the actual FP requirements.
    for obj in crtbegin_so.o crtend_so.o; do
      "${prefix}objdump" -d --no-show-raw-insn "$lib/$obj" |
        awk '/^[[:space:]]*[[:xdigit:]]+:/ && $2 !~ /^(push|pop|popeq|mov|ldr|add|cmp|b|bx|\.word)$/ {
          print "Unexpected ARM CRT instruction:", $0 > "/dev/stderr"; exit 1
        }'
      "${prefix}objcopy" -R .ARM.attributes "$lib/$obj" "$crt/$obj"
    done
  fi
  "$cc" "${cpu[@]}" -std=gnu23 "${optimize[@]}" -fPIC -shared "${linker[@]}" \
    --sysroot="$sysroot" -nostdinc -nostdlib -isystem "$("$cc" -print-file-name=include)" \
    -isystem "$sysroot/usr/include/$target" -isystem "$sysroot/usr/include" \
    -D__ANDROID__=1 -D__ANDROID_API__="$api" -D__ANDROID_MIN_SDK_VERSION__="$api" \
    -include tools/android-gcc.h -include "$out/native-bindings.h" -D_GNU_SOURCE -fvisibility=hidden \
    -fstack-protector-strong -ffunction-sections -fdata-sections -Wall -Wextra -Wno-unused-parameter \
    -Werror=implicit-function-declaration "$crt/crtbegin_so.o" "${sources[@]}" "${runtime[@]}" \
    -Wl,-soname,libglassyass.so,--gc-sections,-O3,-z,relro,-z,now,-z,noexecstack,-z,text,--no-undefined,--hash-style=both \
    -Wl,-z,max-page-size=16384,-z,common-page-size=16384 \
    "$stubs/libjnigraphics.so" "$stubs/libm.so" "$stubs/libc.so" "$crt/crtend_so.o" -o "$so"
  "${prefix}strip" --strip-unneeded "$so"
done
python3 tests/check_native.py "$out/lib" "$out/jni"
"$tools/d8" --min-api 26 --lib "$jar" --release --output "$out/dex" $(find "$out/classes" -name '*.class' | LC_ALL=C sort)
if [[ -f "$out/dex/classes2.dex" ]]; then echo "Multidex not supported" >&2; exit 1; fi
cp "$out/dex/classes.dex" "$out/"
python3 - "$out" "${abis[@]}" <<'PACK'
from pathlib import Path
import sys, zipfile, os, hashlib, re
root=Path(sys.argv[1])
with zipfile.ZipFile(root/'unsigned.apk', 'a') as apk:
    for notice in ('COPYING','CREDITS','AUTHORS','README','ORIGIN.md'):
        apk.write('third_party/freefont/'+notice, 'assets/licenses/freefont/'+notice,compress_type=zipfile.ZIP_DEFLATED)
    apk.write('LICENSE', 'assets/licenses/GlassyAss.txt',compress_type=zipfile.ZIP_DEFLATED)
    ws = Path('third_party/whitesur')
    for notice in ('COPYING', 'AUTHORS', 'ORIGIN.md'):
        apk.write(ws/notice, 'assets/licenses/whitesur/'+notice, compress_type=zipfile.ZIP_DEFLATED)
    # Flat assets let Android open just one WebP without unpacking a theme.
    with zipfile.ZipFile(ws/'apps.zip') as icons:
        for name in icons.namelist():
            if Path(name).name != name or not name.endswith('.webp'):
                raise SystemExit('Unexpected WhiteSur asset')
            folder = 'whitesur-live' if name in ('date-plate.webp', 'clock-plate.webp') else 'whitesur'
            apk.writestr('assets/'+folder+'/'+name, icons.read(name), compress_type=zipfile.ZIP_STORED)
    # Private optional artwork pack. No code, resources.arsc or app data are imported.
    reference=os.environ.get('GLASSYASS_ICON_APK', '')
    if reference and not Path(reference).is_file():
        raise FileNotFoundError(reference)
    if reference and Path(reference).is_file():
        if hashlib.file_digest(open(reference,'rb'),'sha256').hexdigest() != '4277bc59ea16beb9d4e24d94223907b3acc14aa5fb1b3410ccd722a940cbff8d':
            raise ValueError('Expected the Super Launcher OS 1.0.1 base APK for the local artwork pack')
        with zipfile.ZipFile(reference) as source:
            layers=0
            for path in source.namelist():
                name=Path(path).name
                if re.fullmatch(r'res/mipmap-xxxhdpi-v4/[a-z_]+_(foreground|background)\.webp',path):
                    layers+=1
                elif re.fullmatch(r'res/drawable-xxhdpi-v4/start_wallpaper_[1-8]\.webp',path):
                    pass  # The eight bundled starter choices.
                elif path not in ('res/drawable-xhdpi-v4/clock_bg.png','res/drawable-xhdpi-v4/hour.png',
                                   'res/drawable-xhdpi-v4/minute.png','res/drawable-xhdpi-v4/second.png'):
                    continue
                apk.writestr('assets/local/'+name,source.read(path),compress_type=zipfile.ZIP_DEFLATED)
            print('Local pack contains',layers,'adaptive layers')
    for abi in sys.argv[2:]:
        name=f'lib/{abi}/libglassyass.so'
        apk.write(root/name,name)
    apk.write(root/'classes.dex','classes.dex',compress_type=zipfile.ZIP_DEFLATED)
PACK
"$tools/zipalign" -f -P 16 4 "$out/unsigned.apk" "$out/aligned.apk"
key="$HOME/.local/share/glassyass/debug.jks"
if [[ ! -f "$key" ]]; then
  (umask 077; mkdir -p "$(dirname "$key")"
   keytool -genkeypair -keystore "$key" -storepass android -keypass android -alias androiddebugkey \
       -keyalg RSA -keysize 3072 -validity 10000 -dname "CN=Android Debug,O=Android,C=US")
fi
artifact="$out/GlassyAss.apk"
if [[ -n "${GLASSYASS_ICON_APK:-}" ]]; then artifact="$out/GlassyAss-local-icons.apk"; fi
"$tools/apksigner" sign --ks "$key" --ks-pass pass:android --out "$artifact" "$out/aligned.apk"
"$tools/apksigner" verify "$artifact"
"$tools/zipalign" -c -P 16 4 "$artifact"
python3 tests/check_assets.py "$artifact" "${GLASSYASS_ICON_APK:-}"
ls -lh "$artifact"
