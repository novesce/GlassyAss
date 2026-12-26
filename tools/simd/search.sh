#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# Run from any directory. Optional byte distances override the tuned header.
# Example: tools/simd/search.sh 0 64 128 256
set -euo pipefail
cd "$(dirname "$0")/../.."
out=build/agent4
mkdir -p "$out"
export TMPDIR="$PWD/$out"
flags=(-std=gnu23 -O3 -Wall -Wextra -Werror -D_GNU_SOURCE -ffp-contract=off -fno-math-errno -I native)
for distance in "${@:-tuned}"; do
    override=()
    if [[ $distance != tuned ]]; then
        [[ $distance =~ ^(0|[1-9][0-9]*)$ ]] || exit 2
        override+=("-DGA_PREFETCH_DISTANCE=$distance")
    fi
    "${CC:-gcc}" "${flags[@]}" "${override[@]}" tests/simd_search.c -lm -o "$out/simd-search"
    "$out/simd-search" --bench
done
