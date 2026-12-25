#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# Pure C23 Cross-GCC Multi-ABI Sideload Build for GlassyAss Launcher.
# Supports arm64-v8a, armeabi-v7a, x86_64, and x86 (API 26-36).
set -euo pipefail
cd "$(dirname "$0")"

for dir in "$HOME/.cache/glassyass/jdk/bin" "$HOME/.cache/glassyass/cross/usr/bin" "$HOME/.cache/glassyass/armv7/usr/bin"; do
  if [[ -d "$dir" ]]; then export PATH="$dir:$PATH"; fi
done

cache="$HOME/.cache/pear-launcher"
if [[ -z "${ANDROID_SDK_ROOT:-}" && -z "${ANDROID_HOME:-}" ]]; then
  if [[ -d "$HOME/.cache/glassyass/android-sdk" ]]; then
    sdk="$HOME/.cache/glassyass/android-sdk"
  else
    sdk="$HOME/.local/share/pear-music/android-player/sdk"
  fi
else
  sdk="${ANDROID_SDK_ROOT:-$ANDROID_HOME}"
fi

tools="${ANDROID_BUILD_TOOLS:-$(find "$sdk/build-tools" -mindepth 1 -maxdepth 1 -type d 2>/dev/null | sort -V | tail -1)}"
jar="${ANDROID_JAR:-$sdk/platforms/android-36/android.jar}"
if [[ ! -f "$jar" && -f "$cache/android-36/android.jar" ]]; then jar="$cache/android-36/android.jar"; fi

ndk="${ANDROID_NDK_HOME:-}"
if [[ -z "$ndk" ]]; then
  if [[ -d "$sdk/ndk" ]]; then
    ndk="$(find "$sdk/ndk" -mindepth 1 -maxdepth 1 -type d | sort -V | tail -1)"
  else
    ndk="$cache/android-ndk-r29"
  fi
fi
sysroot="$ndk/toolchains/llvm/prebuilt/linux-x86_64/sysroot"

out=build
api=26
if [[ -n "${GLASSYASS_ABIS:-}" ]]; then
  read -r -a abis <<<"$GLASSYASS_ABIS"
else
  abis=(arm64-v8a armeabi-v7a x86_64)
  if [[ -f "$(gcc -m32 -print-libgcc-file-name 2>/dev/null || true)" ]]; then
    abis+=(x86)
  fi
fi

mkdir -p "$out"/{classes,dex,gen,obj,lib}
for tool in "$jar" "$tools/aapt2" "$sysroot/usr/include/jni.h"; do
  [[ -f "$tool" ]] || { echo "Missing $tool. See README.md." >&2; exit 1; }
done

# Pure C23 sources (core, simd, gfx, input, legacy, minimal JNI bridge, real native/ optics & math)
strict_sources=(
  src/core/arena.c
  src/core/atrace.c
  src/core/catalog_soa.c
  src/core/fuzzy_search.c
  src/core/launcher_state.c
  src/core/persistence.c
  src/core/ringbuf.c
  src/simd/simd_dispatch.c
  src/simd/simd_kernels.c
  src/gfx/atlas_packer.c
  src/gfx/ttf_font.c
  src/gfx/ui_renderer.c
  src/gfx/vulkan_renderer.c
  src/input/input_engine.c
  src/input/pacing.c
  src/legacy/legacy_compat.c
  src/legacy/legacy_workspace.c
  shim/os_bridge_jni.c
  src/main_native.c
  native/art.c
  native/calculator.c
  native/cards.c
  native/control_edge.c
  native/control_edit.c
  native/control_layout.c
  native/control_settings.c
  native/desk.c
  native/dialplan.c
  native/find.c
  native/folder.c
  native/home.c
  native/icon.c
  native/icon_cache.c
  native/indicator.c
  native/launch.c
  native/launcher_glass.c
  native/memoryplan.c
  native/mini.c
  native/mobile.c
  native/panels.c
  native/prefsmodel.c
  native/preview.c
  native/roles.c
  native/scene_cache.c
  native/search.c
  native/sections.c
  native/shelf.c
  native/toggle.c
  native/whitesur.c
  native/widgets.c
  native/workspace.c
  native/glass/software_glass.c
)
fast_math_sources=(
  src/core/physics.c
)

no_opt="${GLASSYASS_NO_OPT:-0}"
pgo_mode="${GLASSYASS_PGO:-off}"
pgo_dir="${GLASSYASS_PGO_DIR:-/data/local/tmp/glassyass-pgo}"
autofdo_file="${GLASSYASS_AUTOFDO_PROFILE:-}"

if [[ "$no_opt" == "1" ]]; then
  opt_flags=(-O2 -fno-exceptions -fno-unwind-tables -fno-asynchronous-unwind-tables -fvisibility=hidden -ffunction-sections -fdata-sections)
  ld_opt_flags=(-Wl,--gc-sections,-z,relro,-z,now,-z,noexecstack,-z,text,--no-undefined,--hash-style=both)
else
  opt_flags=(
    -O3 -flto=auto -fno-fat-lto-objects -fvisibility=hidden -fno-plt
    -fomit-frame-pointer -fno-exceptions -fno-unwind-tables -fno-asynchronous-unwind-tables
    -fstrict-aliasing -fmerge-all-constants -ffunction-sections -fdata-sections
    -fvect-cost-model=dynamic -fno-semantic-interposition -fno-math-errno -ffp-contract=off
  )
  ld_opt_flags=(-Wl,--gc-sections,-z,relro,-z,now,-z,noexecstack,-z,text,-O3,--no-undefined,--hash-style=both)
fi

pgo_flags=()
if [[ "$pgo_mode" == "generate" ]]; then
  pgo_flags=(-fprofile-generate="$pgo_dir" -fprofile-update=atomic)
elif [[ "$pgo_mode" == "use" ]]; then
  pgo_flags=(-fprofile-use="$pgo_dir" -fprofile-correction)
fi
if [[ -n "$autofdo_file" && -f "$autofdo_file" ]]; then
  pgo_flags+=(-fauto-profile="$autofdo_file")
fi

echo "Building ${#strict_sources[@]}+${#fast_math_sources[@]} pure C23 TUs across ABIs: ${abis[*]} (no_opt=$no_opt pgo=$pgo_mode)"

# 1. Resources + R.java (for R.font.freesans & R.font.freesans_bold)
find "$out/gen" -type f -name 'R.java' -delete
find "$out/dex" -type f -name 'classes*.dex' -delete
"$tools/aapt2" compile --dir res -o "$out/res.zip"

code=${GLASSYASS_VERSION_CODE:-10000}
if [[ -z ${GLASSYASS_VERSION_CODE:-} && -e .git ]]; then
  code=$((10000 + $(git rev-list --count HEAD)))
fi
[[ $code =~ ^[1-9][0-9]{4,9}$ && $code -le 2100000000 ]] || { echo "Invalid Android version code" >&2; exit 1; }

"$tools/aapt2" link -o "$out/unsigned.apk" -I "$jar" --manifest AndroidManifest.xml \
  --replace-version --version-code "$code" --java "$out/gen" "$out/res.zip"

# 2. Compile minimal zero-UI OS bridge Java classes ONLY (no Java UI!)
find "$out/classes" -type f -name '*.class' -delete
javac -encoding UTF-8 -source 11 -target 11 -Xlint:-options -classpath "$jar" -d "$out/classes" \
  $(find shim "$out/gen" -name '*.java' | LC_ALL=C sort)

# 3. Compile pure C23 libglassyass.so for every target ABI
for abi in "${abis[@]}"; do
  linker=()
  runtime=()
  abi_extra_flags=()
  if [[ $abi == arm64-v8a ]]; then
    target=aarch64-linux-android
    prefix=aarch64-linux-gnu-
    cpu=(-march=armv8-a -ffixed-x18 -mno-outline-atomics)
    page_flags=(-Wl,-z,max-page-size=16384,-z,common-page-size=16384)
  elif [[ $abi == armeabi-v7a ]]; then
    target=arm-linux-androideabi
    prefix=${GLASSYASS_ARMV7_PREFIX:-arm-none-eabi-}
    cpu=(-march=armv7-a -mthumb -mabi=aapcs-linux -mfloat-abi=softfp -mfpu=vfpv3-d16 -fno-short-enums)
    page_flags=(-Wl,-z,max-page-size=16384,-z,common-page-size=16384)
  elif [[ $abi == x86_64 ]]; then
    target=x86_64-linux-android
    prefix=
    cpu=(-march=x86-64 -mtune=generic -mstack-protector-guard=global)
    page_flags=(-Wl,-z,max-page-size=16384,-z,common-page-size=16384)
  elif [[ $abi == x86 ]]; then
    target=i686-linux-android
    prefix=
    cpu=(-m32 -march=i686 -msse2 -mfpmath=sse -mstackrealign -mstack-protector-guard=global)
    page_flags=()
  else
    echo "Unsupported ABI: $abi" >&2
    exit 1
  fi

  cc="${prefix}gcc"
  command -v "$cc" >/dev/null || { echo "Missing $cc. See README.md." >&2; exit 1; }
  echo "$abi Android API $api using $cc $("$cc" -dumpfullversion)"

  lib="$sysroot/usr/lib/$target/$api"
  crt="$lib"
  stubs="$lib"
  if [[ ${GLASSYASS_STRIP_STUB_DEBUG:-0} == 1 ]]; then
    stubs="$out/stubs/$abi"
    mkdir -p "$stubs"
    for stub in libandroid.so liblog.so libjnigraphics.so libdl.so libm.so libc.so; do
      "$sysroot/../bin/llvm-objcopy" --strip-debug "$lib/$stub" "$stubs/$stub"
    done
  fi

  if [[ $abi == armeabi-v7a ]]; then
    crt="$out/armv7"
    mkdir -p "$crt"
    if [[ $prefix == arm-none-eabi- ]]; then
      ln -sfnT "$(command -v aarch64-linux-gnu-ld)" "$crt/ld"
      linker+=(-B"$crt/")
    fi
    runtime=("${GLASSYASS_ARMV7_LIBGCC:-$("$cc" "${cpu[@]}" -print-libgcc-file-name)}")
    [[ -s ${runtime[0]} ]]
    linker+=(-Wl,-m,armelf_linux_eabi,--fix-cortex-a8,--exclude-libs,libgcc.a,--no-enum-size-warning)
    for obj in crtbegin_so.o crtend_so.o; do
      "${prefix}objcopy" -R .ARM.attributes "$lib/$obj" "$crt/$obj"
    done
  elif [[ $abi == x86 ]]; then
    runtime=("$("$cc" -m32 -print-libgcc-file-name)")
    linker+=(-Wl,--exclude-libs,libgcc.a)
  fi

  abi_obj="$out/obj/$abi"
  rm -rf "$abi_obj"
  mkdir -p "$abi_obj" "$out/lib/$abi"

  common_inc=(
    --sysroot="$sysroot" -nostdinc
    -isystem "$("$cc" "${cpu[@]}" -print-file-name=include)"
    -isystem "$sysroot/usr/include/$target"
    -isystem "$sysroot/usr/include"
    -Igenerated -Isrc -Inative
    -D__ANDROID__=1 -D__ANDROID_API__="$api" -D__ANDROID_MIN_SDK_VERSION__="$api"
    -include tools/android-gcc.h -D_GNU_SOURCE
    -fPIC -fstack-protector-strong
    -Wall -Wextra -Wno-unused-parameter -Werror=implicit-function-declaration
  )

  objs=()
  idx=0
  for src in "${strict_sources[@]}"; do
    o="$abi_obj/s_${idx}.o"
    "$cc" "${cpu[@]}" -std=gnu23 "${opt_flags[@]}" "${pgo_flags[@]}" "${common_inc[@]}" -c "$src" -o "$o"
    objs+=("$o")
    idx=$((idx + 1))
  done

  # Isolated -ffast-math TU strictly for non-IEEE spring/gesture physics
  for src in "${fast_math_sources[@]}"; do
    o="$abi_obj/f_${idx}.o"
    "$cc" "${cpu[@]}" -std=gnu23 "${opt_flags[@]}" -ffast-math "${pgo_flags[@]}" "${common_inc[@]}" -c "$src" -o "$o"
    objs+=("$o")
    idx=$((idx + 1))
  done

  if [[ "$pgo_mode" == "generate" ]]; then
    o="$abi_obj/pgo_shim.o"
    "$cc" "${cpu[@]}" -std=gnu23 -O2 -fvisibility=hidden "${common_inc[@]}" -c tools/pgo_bionic_shim.c -o "$o"
    objs+=("$o")
    runtime+=("$("$cc" "${cpu[@]}" -print-file-name=libgcov.a)")
    linker+=(-Wl,--exclude-libs,libgcov.a)
  fi

  so="$out/lib/$abi/libglassyass.so"
  "$cc" "${cpu[@]}" -std=gnu23 "${opt_flags[@]}" "${pgo_flags[@]}" -shared -nostdlib "${linker[@]}" \
    "$crt/crtbegin_so.o" "${objs[@]}" "${runtime[@]}" \
    -Wl,-soname,libglassyass.so "${ld_opt_flags[@]}" "${page_flags[@]}" \
    "$stubs/libandroid.so" "$stubs/liblog.so" "$stubs/libjnigraphics.so" "$stubs/libdl.so" \
    "$stubs/libm.so" "$stubs/libc.so" "$crt/crtend_so.o" -o "$so"

  "${prefix}strip" --strip-unneeded "$so"
done

python3 tests/check_native.py "$out/lib"

# 4. DEX compilation
"$tools/d8" --min-api 26 --lib "$jar" --release --output "$out/dex" $(find "$out/classes" -name '*.class' | LC_ALL=C sort)
if [[ -f "$out/dex/classes2.dex" ]]; then echo "Multidex not supported" >&2; exit 1; fi
cp "$out/dex/classes.dex" "$out/"

# 5. Reproducible APK packaging (preserve exact WhiteSur 1,537 WebPs + live plates + licenses + 16KiB alignment)
python3 - "$out" "${abis[@]}" <<'PACK'
from pathlib import Path
import sys, zipfile, os, hashlib, re

root = Path(sys.argv[1])
FIXED_DT = (2026, 1, 1, 0, 0, 0)

def write_fixed(zf, arcname, data, compress_type=zipfile.ZIP_DEFLATED):
    zi = zipfile.ZipInfo(arcname, date_time=FIXED_DT)
    zi.compress_type = compress_type
    zi.external_attr = 0o644 << 16
    zf.writestr(zi, data, compress_type=compress_type)

with zipfile.ZipFile(root / 'unsigned.apk', 'a') as apk:
    for notice in ('COPYING', 'CREDITS', 'AUTHORS', 'README', 'ORIGIN.md'):
        write_fixed(apk, 'assets/licenses/freefont/' + notice, Path('third_party/freefont/' + notice).read_bytes())
    write_fixed(apk, 'assets/licenses/GlassyAss.txt', Path('LICENSE').read_bytes())
    ws = Path('third_party/whitesur')
    for notice in ('COPYING', 'AUTHORS', 'ORIGIN.md'):
        write_fixed(apk, 'assets/licenses/whitesur/' + notice, (ws / notice).read_bytes())
    with zipfile.ZipFile(ws / 'apps.zip') as icons:
        for name in sorted(icons.namelist()):
            if Path(name).name != name or not name.endswith('.webp'):
                raise SystemExit('Unexpected WhiteSur asset')
            folder = 'whitesur-live' if name in ('date-plate.webp', 'clock-plate.webp') else 'whitesur'
            write_fixed(apk, 'assets/' + folder + '/' + name, icons.read(name), compress_type=zipfile.ZIP_STORED)
    for abi in sorted(sys.argv[2:]):
        name = f'lib/{abi}/libglassyass.so'
        write_fixed(apk, name, (root / name).read_bytes(), compress_type=zipfile.ZIP_STORED)
    write_fixed(apk, 'classes.dex', (root / 'classes.dex').read_bytes(), compress_type=zipfile.ZIP_DEFLATED)
PACK

"$tools/zipalign" -f -P 16 4 "$out/unsigned.apk" "$out/aligned.apk"
key="$HOME/.local/share/glassyass/debug.jks"
if [[ ! -f "$key" ]]; then
  (umask 077; mkdir -p "$(dirname "$key")"
   keytool -genkeypair -keystore "$key" -storepass android -keypass android -alias androiddebugkey \
       -keyalg RSA -keysize 3072 -validity 10000 -dname "CN=Android Debug,O=Android,C=US")
fi
artifact="$out/GlassyAss.apk"
"$tools/apksigner" sign --ks "$key" --ks-pass pass:android --out "$artifact" "$out/aligned.apk"
"$tools/apksigner" verify "$artifact"
"$tools/zipalign" -c -P 16 4 "$artifact"
python3 tests/check_assets.py "$artifact"
ls -lh "$artifact"
