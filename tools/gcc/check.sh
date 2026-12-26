#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# Native-only, no SDK packaging, signing or device required.
set -euo pipefail
cd "$(dirname "$0")/../.."
source tools/gcc/android.sh
ndk=${ANDROID_NDK_HOME:-"$HOME/.cache/pear-launcher/android-ndk-r29"}
sysroot="$ndk/toolchains/llvm/prebuilt/linux-x86_64/sysroot"
mkdir -p build/agent2
work=$(mktemp -d "$PWD/build/agent2/gcc.XXXXXXXX")
trap 'rm -rf -- "$work"' EXIT
export TMPDIR=$work
for mode in 0 1; do
  export GLASSYASS_FALLBACK=$mode GLASSYASS_PGO=off
  for abi in "${modern_abis[@]}"; do
    android_library modern "$abi" "$work/$mode" /dev/null tools/gcc/probe.c
  done
  for abi in "${legacy_abis[@]}"; do
    android_library legacy "$abi" "$work/$mode" /dev/null legacy/native/fast.c
  done
done
GLASSYASS_FALLBACK=0 android_library modern x86_64 "$work/repeat" /dev/null tools/gcc/probe.c
cmp "$work/0/lib/x86_64/libglassyass.so" "$work/repeat/lib/x86_64/libglassyass.so"
# Use actual API-26 ELF imports, then simulate a missing API and version.
python3 -B - "$work" "$sysroot" <<'PY'
import sys
from pathlib import Path
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED, ZIP_STORED
from tools.abi.check import check
from tools.gcc.normalize import normalize

root, sysroot = map(Path, sys.argv[1:])
good = (root / "0/lib/x86_64/libglassyass.so").read_bytes()
bad = root / "bad.so"
for name, replacement in ((b"\0sin\0", b"\0xyz\0"), (b"\0LIBC\0", b"\0FAKE\0")):
    assert name in good
    bad.write_bytes(good.replace(name, replacement))
    try:
        check("modern", "x86_64", bad, sysroot)
    except SystemExit as error:
        assert "unavailable at API 26" in str(error), error
    else:
        raise SystemExit(f"unexpectedly accepted {replacement!r}")
# Two synthetic archives, reversed order, different dates and permissions.
items = [("lib/x86_64/test.so", ZIP_STORED), ("test.txt", ZIP_DEFLATED)]
for n in (0, 1):
    path = root / f"{n}.zip"
    with ZipFile(path, "w") as archive:
        for filename, method in items[::1 - 2*n]:
            info = ZipInfo(filename, (2001 + n, 1, 1, 0, 0, 0))
            info.external_attr = (0o100644 + n) << 16
            archive.writestr(info, good, compress_type=method)
    normalize(path)
    with ZipFile(path) as archive:
        for filename, method in items:
            assert archive.read(filename) == good and archive.getinfo(filename).compress_type == method
assert (root / "0.zip").read_bytes() == (root / "1.zip").read_bytes()
PY

# Exercise the actual generate/use flag builder on the host. This executable
# uses host gcov, which must never be linked into the Android libraries.
export GLASSYASS_PROFILE_DIR="$work/profiles" GLASSYASS_PGO_OUTPUT="$work/profiles/modern"
variant=modern abi=host
dir="$GLASSYASS_PGO_OUTPUT/$abi"
mkdir -p "$dir"
ln -s "$(gcc -print-file-name=libgcov.a)" "$dir/libgcov.a"
printf '%s\n' 'int main(int argc, char **argv) { return argc == 42 ? argv[0][0] : 0; }' >"$work/train.c"
for profile in generate use; do
  flags=() runtime=()
  profile_flags
  mkdir "$work/$profile"
  gcc -std=gnu23 -O3 -flto=auto -fno-fat-lto-objects -Werror "${flags[@]}" -c "$work/train.c" \
    -o "$work/$profile/train.o"
  gcc -nostdlib -flto=auto -flinker-output=nolto-rel -r "$work/$profile/train.o" -o "$work/train-rel.o"
  gcc "$work/train-rel.o" "${runtime[@]}" -o "$work/train"
  "$work/train"
done
echo "Release, fallback, negative import tests, deterministic ZIP/ELF and host PGO passed"
