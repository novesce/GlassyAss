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
flags=(-std=gnu23 -ffp-contract=off -fno-math-errno -D_GNU_SOURCE -Wall -Wextra -Werror)
if [[ ${1:-} == --bench ]]; then
    flags+=(-DMEASURE_SCRATCH -Wl,--wrap=scratch_new,--wrap=scratch_dense)
fi
if [[ ${1:-} == --sanitize ]]; then
    flags+=(-O1 -fsanitize=address,undefined -fno-omit-frame-pointer -DCOMPARE_GLASS)
else
    flags+=(-O3 -fvect-cost-model=dynamic)
fi
if [[ ${1:-} == --against ]]; then
    rev=$(git rev-parse --verify --end-of-options "${2:?expected a trusted local revision}^{commit}")
    git archive "$rev" native generated | tar -xC "$tmp"
    for root in "$tmp" "$PWD"; do
        "$cc" "${flags[@]}" -I "$root/native" "$root"/native/{art,launcher_glass,mobile,glass/software_glass}.c \
            tests/glass_stress.c -pthread -lm -o "$tmp/stress"
        if [[ $root == "$tmp" ]]; then
            "$tmp/stress" > "$tmp/reference.rgba"
        else
            "$tmp/stress" | cmp - "$tmp/reference.rgba"
        fi
    done
    echo "Matched 450 complete glass planes against $rev"
    exit 0
fi
flags+=(-I native)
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
