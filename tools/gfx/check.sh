#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# Compare changing navigation backdrops with the original scalar compositor.
set -euo pipefail
cd "$(dirname "$0")/../.."
mkdir -p build/agent5
tmp=$(mktemp -d "$PWD/build/agent5/gfx.XXXXXX")
trap 'rm -rf -- "$tmp"' EXIT
export TMPDIR="$tmp"
cc=${CC:-gcc}
flags=(-std=gnu23 -ffp-contract=off -fno-math-errno -D_GNU_SOURCE -I native -Wall -Wextra -Werror)
if [[ ${1:-} == --sanitize ]]; then
    flags+=(-O1 -fsanitize=address,undefined -fno-omit-frame-pointer -DCOMPARE_GLASS)
else
    flags+=(-O3 -fvect-cost-model=dynamic)
fi
"$cc" "${flags[@]}" -O1 -c tests/gfx.c -o "$tmp/gfx.o"
for file in launcher_glass mobile; do
    "$cc" "${flags[@]}" -c "native/$file.c" -o "$tmp/$file.o"
done
for mode in reference live; do
    extra=()
    if [[ $mode == reference ]]; then extra=(-DGLASS_BENCH_REFERENCE); fi
    "$cc" "${flags[@]}" "${extra[@]}" "$tmp/"*.o native/{art,glass/software_glass}.c \
        -pthread -lm -o "$tmp/$mode"
    "$tmp/$mode" > "$tmp/$mode.rgba"
done
cmp "$tmp/reference.rgba" "$tmp/live.rgba"
echo 'Glass planes match byte for byte.'
if [[ ${1:-} == --bench ]]; then "$tmp/live" --bench > /dev/null; fi
