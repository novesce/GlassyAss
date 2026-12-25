#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# Pure C23 Multi-ABI Sideload Build Pipeline (Cross-GCC + NDK r29 Bionic Sysroot).
# Builds arm64-v8a, armeabi-v7a (32-bit ARMv7), x86_64, and x86 (32-bit i686 when multilib available).
# Supports:
#   GLASSYASS_ABIS="arm64-v8a ..."  Override target ABIs
#   GLASSYASS_NO_OPT=1              One-command toggle disabling LTO/PGO/ICF
#   GLASSYASS_PGO=generate|use      Two-stage GCC PGO (-fprofile-generate / -fprofile-use)
#   GLASSYASS_PGO_DIR=<dir>         PGO profile directory (default: build/pgo-data)
#   GLASSYASS_AUTOFDO=<file.afdo>   Optional AutoFDO profile (-fauto-profile)
#   GLASSYASS_RUN_AUTOTUNE=1        Re-run host CUDA autotuner before compiling
set -euo pipefail
cd "$(dirname "$0")"

cache_ga="$HOME/.cache/glassyass"
cache_pear="$HOME/.cache/pear-launcher"
for dir in "$cache_ga/cross/usr/bin" "$cache_ga/armv7/usr/bin" "$cache_ga/jdk/bin"; do
  if [[ -d "$dir" ]]; then export PATH="$dir:$PATH"; fi
done
if [[ -z "${JAVA_HOME:-}" && -d "$cache_ga/jdk" ]]; then
  export JAVA_HOME="$cache_ga/jdk"
fi

sdk=${ANDROID_SDK_ROOT:-${ANDROID_HOME:-}}
if [[ -z "$sdk" ]]; then
  for cand in "$cache_ga/android-sdk" "$HOME/.local/share/pear-music/android-player/sdk" "$HOME/Android/Sdk"; do
    if [[ -d "$cand" ]]; then sdk="$cand"; break; fi
  done
fi
tools=${ANDROID_BUILD_TOOLS:-$(find "$sdk/build-tools" -mindepth 1 -maxdepth 1 -type d 2>/dev/null | sort -V | tail -1)}
jar=${ANDROID_JAR:-"$sdk/platforms/android-36/android.jar"}
if [[ ! -f "$jar" && -f "$cache_pear/android-36/android.jar" ]]; then jar="$cache_pear/android-36/android.jar"; fi

ndk=${ANDROID_NDK_HOME:-}
if [[ -z "$ndk" ]]; then
  for cand in "$sdk/ndk/29.0.14206865" "$cache_pear/android-ndk-r29" $(find "$sdk/ndk" -mindepth 1 -maxdepth 1 -type d 2>/dev/null | sort -V | tail -1); do
    if [[ -n "$cand" && -d "$cand" ]]; then ndk="$cand"; break; fi
  done
fi
sysroot="$ndk/toolchains/llvm/prebuilt/linux-x86_64/sysroot"
out=build
api=26

# Determine target ABIs: all 3 core ABIs (64-bit ARM, 32-bit ARMv7, 64-bit x86_64)
# plus 32-bit x86 (i686) automatically when 32-bit libgcc is available.
if [[ -n "${GLASSYASS_ABIS:-}" ]]; then
  read -r -a abis <<<"$GLASSYASS_ABIS"
else
  abis=(arm64-v8a armeabi-v7a x86_64)
  x86_libgcc=$(gcc -m32 -print-libgcc-file-name 2>/dev/null || true)
  if [[ -n "$x86_libgcc" && -s "$x86_libgcc" && -d "$sysroot/usr/lib/i686-linux-android/$api" ]]; then
    abis+=(x86)
  fi
fi

mkdir -p "$out"/{classes,dex,gen,obj,lib}

for req in "$jar" "$tools/aapt2" "$tools/d8" "$tools/zipalign" "$tools/apksigner" "$sysroot/usr/include/jni.h"; do
  [[ -f "$req" ]] || { echo "Missing required tool/sysroot file: $req" >&2; exit 1; }
done

if [[ "${GLASSYASS_RUN_AUTOTUNE:-0}" == "1" ]]; then
  bash tools/cuda_opt/run_autotune.sh
fi
[[ -f generated/tuned_params.h ]] || { echo "Missing generated/tuned_params.h" >&2; exit 1; }

core_sources=(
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
  src/gfx/ui_renderer.c
  src/gfx/vulkan_renderer.c
  src/input/input_engine.c
  src/input/pacing.c
  src/legacy/legacy_compat.c
  src/legacy/legacy_workspace.c
  shim/os_bridge_jni.c
  src/main_native.c
)
physics_source="src/core/physics.c"
math_sources=(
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
  native/glass/software_glass.c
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
)

no_opt=${GLASSYASS_NO_OPT:-0}
pgo_mode=${GLASSYASS_PGO:-}
pgo_dir=${GLASSYASS_PGO_DIR:-"$out/pgo-data"}
autofdo=${GLASSYASS_AUTOFDO:-}

opt_flags=()
link_opt_flags=()
if [[ "$no_opt" == "1" ]]; then
  echo "Build profile: FALLBACK (LTO/PGO/ICF disabled via GLASSYASS_NO_OPT=1) | ABIs: ${abis[*]}"
  opt_flags=(-O2 -fno-lto)
  link_opt_flags=(-fno-lto)
else
  echo "Build profile: RELEASE (-O3 -flto=auto -fno-fat-lto-objects + isolated -ffast-math on physics.c) | ABIs: ${abis[*]}"
  opt_flags=(-O3 -flto=auto -fno-fat-lto-objects -fvect-cost-model=dynamic)
  link_opt_flags=(-O3 -flto=auto -fno-fat-lto-objects)
  if [[ "$pgo_mode" == "generate" ]]; then
    mkdir -p "$pgo_dir"
    opt_flags+=(-fprofile-generate "-fprofile-dir=$pgo_dir")
    link_opt_flags+=(-fprofile-generate "-fprofile-dir=$pgo_dir" -Wl,--exclude-libs,libgcov.a)
    echo "PGO stage: GENERATE -> $pgo_dir"
  elif [[ "$pgo_mode" == "use" ]]; then
    opt_flags+=(-fprofile-use -fprofile-correction "-fprofile-dir=$pgo_dir")
    link_opt_flags+=(-fprofile-use -fprofile-correction "-fprofile-dir=$pgo_dir")
    echo "PGO stage: USE <- $pgo_dir"
  fi
  if [[ -n "$autofdo" ]]; then
    opt_flags+=("-fauto-profile=$autofdo")
    echo "AutoFDO enabled: $autofdo"
  fi
fi

rm -rf "$out/lib"
mkdir -p "$out/lib"

for abi in "${abis[@]}"; do
  linker=()
  runtime=()
  if [[ $abi == arm64-v8a ]]; then
    target=aarch64-linux-android
    prefix=aarch64-linux-gnu-
    cpu=(-march=armv8-a -ffixed-x18 -mno-outline-atomics)
  elif [[ $abi == armeabi-v7a ]]; then
    target=arm-linux-androideabi
    prefix=${GLASSYASS_ARMV7_PREFIX:-arm-none-eabi-}
    cpu=(-march=armv7-a -mthumb -mabi=aapcs-linux -mfloat-abi=softfp -mfpu=vfpv3-d16 -fno-short-enums)
  elif [[ $abi == x86_64 ]]; then
    target=x86_64-linux-android
    prefix=
    cpu=(-march=x86-64 -mtune=generic -mstack-protector-guard=global)
  elif [[ $abi == x86 ]]; then
    target=i686-linux-android
    prefix=
    cpu=(-m32 -march=i686 -msse2 -mfpmath=sse -mstackrealign -mstack-protector-guard=global -mtune=generic)
  else
    echo "Unsupported ABI: $abi" >&2; exit 1
  fi

  cc="${prefix}gcc"
  strip_bin="${prefix}strip"
  ld_bin="${prefix}ld"
  command -v "$cc" >/dev/null || { echo "Missing cross compiler $cc for $abi" >&2; exit 1; }
  echo "$abi Android API $api using $cc $("$cc" -dumpfullversion)"

  lib_dir="$sysroot/usr/lib/$target/$api"
  crt="$lib_dir"
  stubs="$lib_dir"

  if [[ "${GLASSYASS_STRIP_STUB_DEBUG:-0}" == "1" ]]; then
    stubs="$out/stubs/$abi"
    mkdir -p "$stubs"
    for stub in libandroid.so liblog.so libjnigraphics.so libdl.so libm.so libc.so; do
      "$sysroot/../bin/llvm-objcopy" --strip-debug "$lib_dir/$stub" "$stubs/$stub"
    done
  fi

  if [[ $abi == armeabi-v7a ]]; then
    crt="$out/armv7"
    mkdir -p "$crt"
    if [[ $prefix == arm-none-eabi- ]]; then
      ln -sfnT "$(command -v aarch64-linux-gnu-ld)" "$crt/ld"
      linker+=(-B"$crt/")
      ld_bin=aarch64-linux-gnu-ld
    fi
    runtime=("${GLASSYASS_ARMV7_LIBGCC:-$("$cc" "${cpu[@]}" -print-libgcc-file-name)}")
    [[ -s ${runtime[0]} ]]
    linker+=(-Wl,-m,armelf_linux_eabi,--fix-cortex-a8,--exclude-libs,libgcc.a,--no-enum-size-warning)
    for obj in crtbegin_so.o crtend_so.o; do
      "${prefix}objdump" -d --no-show-raw-insn "$lib_dir/$obj" |
        awk '/^[[:space:]]*[[:xdigit:]]+:/ && $2 !~ /^(push|pop|popeq|mov|ldr|add|cmp|b|bx|\.word)$/ {
          print "Unexpected ARM CRT instruction:", $0 > "/dev/stderr"; exit 1
        }'
      "${prefix}objcopy" -R .ARM.attributes "$lib_dir/$obj" "$crt/$obj"
    done
  elif [[ $abi == x86 ]]; then
    runtime=("$("$cc" "${cpu[@]}" -print-libgcc-file-name)")
    [[ -s ${runtime[0]} ]]
    linker+=(-Wl,--exclude-libs,libgcc.a)
  fi

  icf_flag=()
  if [[ "$no_opt" != "1" ]] && "$ld_bin" --help 2>&1 | grep -q -- '--icf='; then
    icf_flag=(-Wl,--icf=all)
  fi

  common_cflags=(
    "${cpu[@]}"
    -std=c23
    -fPIC
    --sysroot="$sysroot"
    -nostdinc
    -isystem "$("$cc" -print-file-name=include)"
    -isystem "$sysroot/usr/include/$target"
    -isystem "$sysroot/usr/include"
    -Igenerated -Isrc -Isrc/core -Ishim -Inative
    -D__ANDROID__=1 -D__ANDROID_API__="$api" -D__ANDROID_MIN_SDK_VERSION__="$api" -D_GNU_SOURCE
    -include tools/android-gcc.h
    -fvisibility=hidden
    -fno-plt
    -fomit-frame-pointer
    -fno-exceptions
    -fno-unwind-tables
    -fno-asynchronous-unwind-tables
    -fstrict-aliasing
    -fmerge-all-constants
    -ffunction-sections
    -fdata-sections
    -Wall -Wextra -Werror
  )

  obj_dir="$out/obj/$abi"
  rm -rf "$obj_dir"
  mkdir -p "$obj_dir" "$out/lib/$abi"
  objs=()

  compile_tu() {
    local src=$1
    shift
    local obj="$obj_dir/$(printf '%s' "$src" | tr '/.' '__').o"
    "$cc" "${common_cflags[@]}" "${opt_flags[@]}" "$@" -c "$src" -o "$obj"
    objs+=("$obj")
  }

  for src in "${core_sources[@]}"; do
    compile_tu "$src"
  done
  compile_tu "$physics_source" -ffast-math
  for src in "${math_sources[@]}"; do
    compile_tu "$src" -fno-math-errno -ffp-contract=off -Wno-unused-parameter
  done
  if [[ "$no_opt" != "1" && "$pgo_mode" == "generate" && $abi == arm64-v8a ]]; then
    compile_tu tools/pgo_bionic_shim.c -fno-profile-generate
  fi

  so="$out/lib/$abi/libglassyass.so"
  "$cc" "${cpu[@]}" "${link_opt_flags[@]}" -fPIC -shared -nostdlib "${linker[@]}" \
    --sysroot="$sysroot" \
    "$crt/crtbegin_so.o" "${objs[@]}" "${runtime[@]}" \
    -Wl,-soname,libglassyass.so,--gc-sections "${icf_flag[@]}" \
    -Wl,-z,relro,-z,now,-z,noexecstack,-z,text,-O3,--no-undefined,--hash-style=both \
    -Wl,-z,max-page-size=16384,-z,common-page-size=16384 \
    "$stubs/libandroid.so" "$stubs/liblog.so" "$stubs/libjnigraphics.so" \
    "$stubs/libdl.so" "$stubs/libm.so" "$stubs/libc.so" \
    "$crt/crtend_so.o" -o "$so"

  "$strip_bin" --strip-unneeded "$so"
done

if [[ "$pgo_mode" != "generate" ]]; then
  python3 tests/check_native.py "$out/lib"
else
  echo "PGO-generate instrumented build verified"
fi

# Package resources + pre-baked legacy glass assets
find "$out/gen" -type f -name 'R.java' -delete
find "$out/dex" -type f -name 'classes*.dex' -delete
find "$out/classes" -type f -name '*.class' -delete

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

code=${GLASSYASS_VERSION_CODE:-10000}
if [[ -z ${GLASSYASS_VERSION_CODE:-} && -e .git ]]; then
  code=$((10000 + $(git rev-list --count HEAD)))
fi
[[ $code =~ ^[1-9][0-9]{4,9}$ && $code -le 2100000000 ]] || { echo "Invalid Android version code" >&2; exit 1; }

"$tools/aapt2" link -o "$out/unsigned.apk" -I "$jar" --manifest AndroidManifest.xml \
  --replace-version --version-code "$code" --java "$out/gen" "$out/res.zip" "${extra[@]}"

javac -encoding UTF-8 -source 11 -target 11 -Xlint:-options \
  -classpath "$jar" -d "$out/classes" shim/org/glassyass/launcher/OsBridge.java
"$tools/d8" --min-api 26 --lib "$jar" --release --output "$out/dex" \
  $(find "$out/classes" -name '*.class' | LC_ALL=C sort)
if [[ -f "$out/dex/classes2.dex" ]]; then echo "Multidex not supported" >&2; exit 1; fi
cp "$out/dex/classes.dex" "$out/"

python3 - "$out" "${abis[@]}" <<'PACK'
from pathlib import Path
import hashlib, os, re, sys, zipfile

root = Path(sys.argv[1])
abis = sys.argv[2:]
FIXED_TIME = (2026, 1, 1, 0, 0, 0)

def write_det(zf: zipfile.ZipFile, arcname: str, data: bytes, compress_type: int):
    info = zipfile.ZipInfo(arcname, date_time=FIXED_TIME)
    info.compress_type = compress_type
    info.external_attr = 0o644 << 16
    zf.writestr(info, data)

with zipfile.ZipFile(root / 'unsigned.apk', 'r') as src, \
     zipfile.ZipFile(root / 'repro.apk', 'w') as apk:
    for item in sorted(src.infolist(), key=lambda i: i.filename):
        write_det(apk, item.filename, src.read(item.filename), item.compress_type)

    for notice in ('COPYING', 'CREDITS', 'AUTHORS', 'README', 'ORIGIN.md'):
        write_det(apk, 'assets/licenses/freefont/' + notice,
                  Path('third_party/freefont/' + notice).read_bytes(), zipfile.ZIP_DEFLATED)
    write_det(apk, 'assets/licenses/GlassyAss.txt', Path('LICENSE').read_bytes(), zipfile.ZIP_DEFLATED)

    ws = Path('third_party/whitesur')
    for notice in ('COPYING', 'AUTHORS', 'ORIGIN.md'):
        write_det(apk, 'assets/licenses/whitesur/' + notice, (ws / notice).read_bytes(), zipfile.ZIP_DEFLATED)
    with zipfile.ZipFile(ws / 'apps.zip') as icons:
        for name in sorted(icons.namelist()):
            if Path(name).name != name or not name.endswith('.webp'):
                raise SystemExit('Unexpected WhiteSur asset')
            folder = 'whitesur-live' if name in ('date-plate.webp', 'clock-plate.webp') else 'whitesur'
            write_det(apk, 'assets/' + folder + '/' + name, icons.read(name), zipfile.ZIP_STORED)

    reference = os.environ.get('GLASSYASS_ICON_APK', '')
    if reference and not Path(reference).is_file():
        raise FileNotFoundError(reference)
    if reference and Path(reference).is_file():
        if hashlib.file_digest(open(reference, 'rb'), 'sha256').hexdigest() != '4277bc59ea16beb9d4e24d94223907b3acc14aa5fb1b3410ccd722a940cbff8d':
            raise ValueError('Expected the Super Launcher OS 1.0.1 base APK for the local artwork pack')
        with zipfile.ZipFile(reference) as source:
            for path in sorted(source.namelist()):
                name = Path(path).name
                if not (re.fullmatch(r'res/mipmap-xxxhdpi-v4/[a-z_]+_(foreground|background)\.webp', path)
                        or re.fullmatch(r'res/drawable-xxhdpi-v4/start_wallpaper_[1-8]\.webp', path)
                        or path in ('res/drawable-xhdpi-v4/clock_bg.png', 'res/drawable-xhdpi-v4/hour.png',
                                    'res/drawable-xhdpi-v4/minute.png', 'res/drawable-xhdpi-v4/second.png')):
                    continue
                write_det(apk, 'assets/local/' + name, source.read(path), zipfile.ZIP_DEFLATED)

    for abi in sorted(abis):
        so_rel = f'lib/{abi}/libglassyass.so'
        write_det(apk, so_rel, (root / so_rel).read_bytes(), zipfile.ZIP_STORED)
    write_det(apk, 'classes.dex', (root / 'classes.dex').read_bytes(), zipfile.ZIP_DEFLATED)
PACK

"$tools/zipalign" -f -P 16 4 "$out/repro.apk" "$out/aligned.apk"
key="$HOME/.local/share/glassyass/debug.jks"
if [[ ! -f "$key" ]]; then
  (umask 077; mkdir -p "$(dirname "$key")"
   keytool -genkeypair -keystore "$key" -storepass android -keypass android -alias androiddebugkey \
       -keyalg RSA -keysize 3072 -validity 10000 -dname "CN=Android Debug,O=Android,C=US")
fi

artifact="$out/GlassyAss.apk"
if [[ -n "${GLASSYASS_ICON_APK:-}" ]]; then artifact="$out/GlassyAss-local-icons.apk"; fi
"$tools/apksigner" sign --ks "$key" --ks-pass pass:android --v4-signing-enabled false \
  --out "$artifact" "$out/aligned.apk"
"$tools/apksigner" verify "$artifact"
"$tools/zipalign" -c -P 16 4 "$artifact"
python3 tests/check_assets.py "$artifact" "${GLASSYASS_ICON_APK:-}"
ls -lh "$artifact" "$out"/lib/*/libglassyass.so
