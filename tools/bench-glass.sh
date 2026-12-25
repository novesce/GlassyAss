#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
tmp=$(mktemp -d "$PWD/build/bench-glass.XXXXXX")
trap 'rm -rf -- "$tmp"' EXIT
export TMPDIR="$tmp"
flags=(-O3 -ffp-contract=off -std=gnu23 -D_GNU_SOURCE -I native -Wall -Wextra -Werror
       -ffunction-sections -fdata-sections -Wl,--gc-sections)
sources=(native/{home,art,launcher_glass,mobile,glass/software_glass}.c tools/bench-glass.c)
for path in reference fused; do
    extra=()
    if [[ $path == reference ]]; then extra=(-DGLASS_BENCH_REFERENCE); fi
    "${CC:-gcc}" "${flags[@]}" "${extra[@]}" "${sources[@]}" -pthread -lm -o "$tmp/$path"
done
for path in reference fused; do
    echo "$path"
    "$tmp/$path" | tee "$tmp/$path.txt"
    awk '/^paint_/ {print $1, $2, $NF}' "$tmp/$path.txt" > "$tmp/$path.hashes"
done
diff -u "$tmp/reference.hashes" "$tmp/fused.hashes"
