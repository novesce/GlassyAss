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
mkdir -p "$out"/{classes,dex,gen,jni,lib/{arm64-v8a,x86_64}}
for tool in "$jar" "$tools/aapt2" "$sysroot/usr/include/jni.h"; do
  [[ -f "$tool" ]] || { echo "Missing $tool. See README.md."; exit 1; }
done
# GCC provides only its intrinsic headers and compiler. Never search the
# Linux target's libc, CRT or runtime libraries when linking against Bionic.
api=26
if ! command -v aarch64-linux-gnu-gcc >/dev/null && [[ -x "$HOME/.cache/glassyass/cross/usr/bin/aarch64-linux-gnu-gcc" ]]; then
  export PATH="$PATH:$HOME/.cache/glassyass/cross/usr/bin"
fi
sources=(native/{home,launch,panels,panels_jni,shelf,shelf_jni,indicator,icon,workspace,mobile,art,launcher_glass,bridge,glass/software_glass}.c
         native/{control_edge,control_edge_jni,control_settings,control_settings_jni,control_edit,control_edit_jni,control_layout,control_layout_jni}.c
         native/{cards,cards_jni,toggle,toggle_jni,find,find_jni,preview,preview_jni,roles,roles_jni}.c
         native/{widgets,calculator,calculator_jni,folder,folder_jni,search,search_jni,icon_cache,icon_cache_jni,scene_cache,scene_cache_jni}.c)
# Prevent a previous application ID or extra DEX from leaking into a rebuild.
find "$out/gen" -type f -name 'R.java' -delete
find "$out/dex" -type f -name 'classes*.dex' -delete
"$tools/aapt2" compile --dir res -o "$out/res.zip"
extra=()
if [[ -n "${GLASSYASS_ICON_APK:-}" && -n "${GLASSYASS_SETTINGS_ART:-}" ]]; then
  art=$(mktemp -d "$out/art.XXXXXXXX")
  trap 'rm -rf -- "$art"' EXIT
  python3 tests/private_settings_art.py "$GLASSYASS_SETTINGS_ART" "$art"
  "$tools/aapt2" compile --dir "$art" -o "$art/icons.zip"
  extra+=("$art/icons.zip")
fi
"$tools/aapt2" link -o "$out/unsigned.apk" -I "$jar" --manifest AndroidManifest.xml --java "$out/gen" "$out/res.zip" "${extra[@]}"
find "$out/classes" -type f -name '*.class' -delete
find "$out/jni" -name 'org_glassyass_launcher_*.h' -delete
javac -h "$out/jni" -encoding UTF-8 -source 11 -target 11 -Xlint:-options -classpath "$jar" -d "$out/classes" $(find src "$out/gen" -name '*.java' | LC_ALL=C sort)
# Compile against the actual declarations. A stale JNI signature must
# fail the build on the host rather than crashing on a user's device.
(cd "$out/jni" && printf '#include "jni/%s"\n' org_glassyass_launcher_*.h) >"$out/native-bindings.h"
for abi in arm64-v8a x86_64; do
  if [[ $abi == arm64-v8a ]]; then
    arch=aarch64
    prefix=aarch64-linux-gnu-
    # Android reserves x18. Avoid runtime dispatch helpers from Linux libgcc.
    cpu=(-march=armv8-a -ffixed-x18 -mno-outline-atomics)
  else
    arch=x86_64
    prefix=
    cpu=(-march=x86-64 -mtune=generic -mstack-protector-guard=global)
  fi
  cc="${prefix}gcc"
  target="$arch-linux-android"
  lib="$sysroot/usr/lib/$target/$api"
  so="$out/lib/$abi/libglassyass.so"
  command -v "$cc" >/dev/null || { echo "Missing $cc. See README.md."; exit 1; }
  echo "$abi Android API $api using $cc $("$cc" -dumpfullversion)"
  "$cc" "${cpu[@]}" -std=c11 -O3 -flto=auto -ffp-contract=off -fPIC -shared \
    --sysroot="$sysroot" -nostdinc -nostdlib -isystem "$("$cc" -print-file-name=include)" \
    -isystem "$sysroot/usr/include/$target" -isystem "$sysroot/usr/include" \
    -D__ANDROID__=1 -D__ANDROID_API__="$api" -D__ANDROID_MIN_SDK_VERSION__="$api" \
    -include tools/android-gcc.h -include "$out/native-bindings.h" -D_GNU_SOURCE -fvisibility=hidden \
    -fstack-protector-strong -ffunction-sections -fdata-sections -Wall -Wextra -Wno-unused-parameter \
    -Werror=implicit-function-declaration "$lib/crtbegin_so.o" "${sources[@]}" \
    -Wl,-soname,libglassyass.so,--gc-sections,-z,relro,-z,now,-z,noexecstack,-z,max-page-size=16384,--no-undefined,--hash-style=both \
    "$lib/libjnigraphics.so" "$lib/libm.so" "$lib/libc.so" "$lib/crtend_so.o" -o "$so"
  "${prefix}strip" --strip-unneeded "$so"
done
python3 tests/check_native.py "$out/lib" "$out/jni"
"$tools/d8" --min-api 26 --lib "$jar" --release --output "$out/dex" $(find "$out/classes" -name '*.class' | LC_ALL=C sort)
if [[ -f "$out/dex/classes2.dex" ]]; then echo "Multidex not supported" >&2; exit 1; fi
cp "$out/dex/classes.dex" "$out/"
python3 - "$out" <<'PACK'
from pathlib import Path
import sys, zipfile, os, hashlib, re
root=Path(sys.argv[1])
with zipfile.ZipFile(root/'unsigned.apk', 'a') as apk:
    for notice in ('COPYING','CREDITS','AUTHORS','README','ORIGIN.md'):
        apk.write('third_party/freefont/'+notice, 'assets/licenses/freefont/'+notice,compress_type=zipfile.ZIP_DEFLATED)
    apk.write('LICENSE', 'assets/licenses/GlassyAss.txt',compress_type=zipfile.ZIP_DEFLATED)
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
    for abi in ('arm64-v8a','x86_64'):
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
