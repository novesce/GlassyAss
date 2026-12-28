# SPDX-License-Identifier: GPL-3.0-only
# Sourced by both packaging scripts and the native-only smoke test.
export LC_ALL=C TZ=UTC SOURCE_DATE_EPOCH=${SOURCE_DATE_EPOCH:-315532800}
export PATH="$PATH:$HOME/.cache/glassyass/cross/usr/bin:$HOME/.cache/glassyass/armv7/usr/bin"
gcc_root=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
source "$gcc_root/tools/gcc/gnu23.sh"
modern_abis=(arm64-v8a armeabi-v7a x86_64 x86)
legacy_abis=(armeabi x86 x86_64 arm64-v8a)

# Keep a separate counter namespace per artifact and ABI. Never let the
# Linux driver implicitly link a glibc libgcov (or compiler startup files).
profile_flags() {
  local dir=${GLASSYASS_PROFILE_DIR:-$gcc_root/build/profiles}/$variant/$abi
  case "$profile" in
    off) ;;
    generate)
      if [[ $variant == legacy ]]; then
        echo "API 1 is freestanding. Use AutoFDO for legacy." >&2
        return 1
      fi
      local gcov="$dir/libgcov.a"
      [[ -s $gcov ]] || { echo "Training requires a matching Android PIC $gcov" >&2; return 1; }
      # Set the GCC dump base from the object basename. Otherwise GCC
      # embeds the absolute build directory even with -fprofile-prefix-path.
      flags+=(-fprofile-generate="${GLASSYASS_PGO_OUTPUT:-/data/data/org.glassyass.launcher/files/pgo}/$abi"
              -fprofile-prefix-path="$PWD" -dumpdir "" -fprofile-update=atomic -fno-profile-values)
      runtime+=("$gcov")
      ;;
    use)
      compgen -G "$dir/*.gcda" >/dev/null || { echo "No GCC counters in $dir" >&2; return 1; }
      flags+=(-fprofile-use="$dir" -fprofile-prefix-path="$PWD" -dumpdir ""
              -fprofile-correction -Werror=missing-profile -Werror=coverage-mismatch)
      ;;
    auto)
      [[ -s "$dir/default.afdo" ]] || { echo "Missing $dir/default.afdo" >&2; return 1; }
      flags+=(-fauto-profile="$dir/default.afdo")
      ;;
    *) echo "GLASSYASS_PGO must be off, generate, use or auto" >&2; return 1 ;;
  esac
}

# Arguments are variant, ABI, output tree, javac bindings and C sources.
# Isolate all per-ABI variables, including the dynamic scope of profile_flags.
android_library() (
  set -euo pipefail
  variant=$1 abi=$2 out=$3 bindings=$4
  shift 4
  prefix=
  case "$abi" in
    arm64-v8a)
      target=aarch64-linux-android
      prefix=aarch64-linux-gnu-
      cpu=(-march=armv8-a -ffixed-x18 -mno-outline-atomics) ;;
    armeabi-v7a)
      target=arm-linux-androideabi
      prefix=${GLASSYASS_ARMV7_PREFIX:-arm-none-eabi-}
      cpu=(-march=armv7-a -mthumb -mabi=aapcs-linux -mfloat-abi=softfp -mfpu=vfpv3-d16 -fno-short-enums) ;;
    armeabi)
      prefix=${GLASSYASS_ARMV7_PREFIX:-arm-none-eabi-}
      cpu=(-march=armv5te -marm -mabi=aapcs-linux -mfloat-abi=soft -fno-short-enums) ;;
    x86)
      target=i686-linux-android
      cpu=(-m32 -march=i686 -mstackrealign)
      # Avoid x87 excess precision and match Bionic's 64-bit long double.
      # The freestanding Legacy engine still needs only i686 integer ops.
      if [[ $variant == modern ]]; then
        cpu+=(-msse2 -mfpmath=sse -mlong-double-64 -mstack-protector-guard=global)
      fi ;;
    x86_64)
      target=x86_64-linux-android
      cpu=(-m64 -march=x86-64 -mtune=generic -mstack-protector-guard=global) ;;
    *) echo "Unsupported ABI $abi" >&2; exit 1 ;;
  esac
  cc=${prefix}gcc
  command -v "$cc" >/dev/null || { echo "Missing $cc. See README.md." >&2; exit 1; }
  mkdir -p "$out/lib/$abi" "$out/obj/$abi"
  objdir=$(cd "$out/obj/$abi" && pwd)
  flags=("${gnu23_flags[@]}" -O3 -fPIC -fvisibility=hidden -fno-plt -fomit-frame-pointer
         -fno-exceptions -fno-unwind-tables -fno-asynchronous-unwind-tables
         -fstrict-aliasing -fmerge-all-constants -ffunction-sections -fdata-sections
         -fvect-cost-model=dynamic -fipa-pta -fno-semantic-interposition
         -fno-math-errno -ffp-contract=off -Wall -Wextra -Werror -Wno-unused-parameter
         -ffile-prefix-map="$gcc_root"=. -ffile-prefix-map="$out"=build
         --sysroot="$sysroot" -nostdinc -nostdlib -isystem "$("$cc" -print-file-name=include)"
         -D__ANDROID__=1)
  link=(--shared --gc-sections -O3 -z relro -z now -z noexecstack -z text
        --no-undefined --exclude-libs=ALL --build-id=sha1
        -z max-page-size=16384 -z common-page-size=16384)
  runtime=() start=() end=()
  if [[ $variant == modern ]]; then
    api=26
    soname=libglassyass.so
    flags+=(-isystem "$sysroot/usr/include/$target" -D_GNU_SOURCE
            -include "$gcc_root/tools/android-gcc.h" -fstack-protector-strong)
    lib="$sysroot/usr/lib/$target/$api"
    crt="$lib"
    link+=(--hash-style=both)
    if [[ $abi == x86 ]]; then
      # GCC -m32 emits calls for 64-bit division. Use only the Android
      # arithmetic objects, never libgcc or libc from the Linux host.
      runtime=("$sysroot"/../lib/clang/*/lib/linux/libclang_rt.builtins-i686-android.a)
      [[ ${#runtime[@]} == 1 && -s ${runtime[0]} ]] || {
        echo "Missing or ambiguous Android i686 builtins in $sysroot" >&2
        exit 1
      }
      set -- "$@" "$gcc_root/tools/gcc/x86-stack.c"
    fi
    if [[ $abi == armeabi-v7a ]]; then
      link+=(--fix-cortex-a8)
      runtime=("${GLASSYASS_ARMV7_LIBGCC:-$("$cc" "${cpu[@]}" -print-libgcc-file-name)}")
      [[ -s ${runtime[0]} ]]
      # r29 tags both CRT objects as NEON. Verify scalar startup instructions
      # before removing their tags. The GCC objects supply the real attributes.
      crt="$objdir"
      for obj in crtbegin_so.o crtend_so.o; do
        "${prefix}objdump" -d --no-show-raw-insn "$lib/$obj" |
          awk '/^[[:space:]]*[[:xdigit:]]+:/ && $2 !~ /^(push|pop|popeq|mov|ldr|add|cmp|b|bx|\.word)$/ {
            print "Unexpected ARM CRT instruction:", $0 > "/dev/stderr"; exit 1
          }'
        "${prefix}objcopy" -R .ARM.attributes "$lib/$obj" "$crt/$obj"
      done
    fi
    start=("$crt/crtbegin_so.o")
    end=("$lib/libjnigraphics.so" "$lib/libm.so" "$lib/libc.so" --as-needed
         "$lib/libdl.so" "$lib/libandroid.so" "$crt/crtend_so.o")
  else
    # API 1 predates every current NDK CRT and libc stub. Use only jni.h.
    api=1
    soname=libfast.so
    flags+=(-ffreestanding -fno-stack-protector)
    link+=(--hash-style=sysv)
  fi
  flags+=(-isystem "$sysroot/usr/include" -D__ANDROID_API__="$api"
          -D__ANDROID_MIN_SDK_VERSION__="$api" -include "$bindings")
  profile=${GLASSYASS_PGO:-off}
  case ${GLASSYASS_FALLBACK:-0} in
    0) flags+=(-flto=auto -fno-fat-lto-objects)
       link+=(--icf=all)
       profile_flags ;;
    1) flags+=(-fno-lto -fno-ipa-icf -fno-merge-all-constants)
       profile=off ;;
    *) echo "GLASSYASS_FALLBACK must be 0 or 1" >&2; exit 1 ;;
  esac
  echo "$abi API $api $cc $("$cc" -dumpfullversion) fallback=${GLASSYASS_FALLBACK:-0} PGO=$profile"
  objects=()
  for source in "$@"; do
    unit=${source#"$gcc_root"/}
    object="$objdir/${unit//\//_}.o"
    # Limit code growth in configuration, inventory and dispatch batches.
    # Keep the bitmap, lens, motion and frame loops at -O3.
    local_flags=()
    name=${unit%.c}
    case "${name%_jni}" in
      native/calculator|native/catalog|native/control_edit|native/control_settings|\
      native/custom|native/desk|native/feed|native/gallery|native/labels|native/lock|\
      native/look|native/mini|native/mini_history|native/prefsmodel|native/preview|\
      native/roles|native/routes|native/setting_plan|native/toggle|native/weather_plan)
        local_flags=(-Os -ftree-vectorize) ;;
    esac
    "$cc" "${cpu[@]}" "${flags[@]}" "${local_flags[@]}" -frandom-seed="$unit" -c "$source" -o "$object"
    objects+=("$object")
  done
  # GNU BFD supports the GCC LTO plugin but lacks --icf. Finish GCC code
  # generation first, then give ordinary ELF objects to the NDK linker.
  if [[ ${GLASSYASS_FALLBACK:-0} == 0 ]]; then
    "$cc" "${cpu[@]}" -Werror -nostdlib --sysroot="$sysroot" -flto=auto -flinker-output=nolto-rel \
      -r "${objects[@]}" -o "$objdir/combined.o"
    objects=("$objdir/combined.o")
  fi
  so="$out/lib/$abi/$soname"
  linker=("$sysroot/../bin/ld.lld")
  if [[ ${GLASSYASS_FALLBACK:-0} == 1 ]]; then
    # Keep the previous GNU linker path independent of NDK linker features.
    linker=("${prefix}ld")
    case $abi in
      armeabi*)
        if [[ $prefix == arm-none-eabi- ]]; then linker=(aarch64-linux-gnu-ld); fi
        linker+=(-m armelf_linux_eabi --no-enum-size-warning) ;;
      x86) linker+=(-m elf_i386) ;;
    esac
    if [[ $variant == modern && ${GLASSYASS_STRIP_STUB_DEBUG:-0} == 1 ]]; then
      # Some BFD builds lack zstd support. Strip private copies only.
      for i in "${!end[@]}"; do
        [[ ${end[i]} == *.so ]] || continue
        stub="$objdir/${end[i]##*/}"
        "$sysroot/../bin/llvm-objcopy" --strip-debug "${end[i]}" "$stub"
        end[i]=$stub
      done
    fi
  fi
  "${linker[@]}" "${link[@]}" -soname "$soname" "${start[@]}" "${objects[@]}" \
    "${runtime[@]}" "${end[@]}" -o "$so"
  "${prefix}strip" --strip-unneeded "$so"
  python3 "$gcc_root/tools/abi/check.py" "$variant" "$abi" "$so" "$sysroot"
)
