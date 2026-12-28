#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# Optional desktop-only correctness check and CPU benchmark.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
tmp=$(mktemp -d "$PWD/build/bench-filter.XXXXXXXX")
trap 'find "$tmp" -depth -delete' EXIT
export TMPDIR="$tmp" CUDA_CACHE_PATH="$tmp/cuda-cache"
cc=${CC:-gcc}
nvcc=${NVCC:-/opt/cuda/bin/nvcc}
if [[ ! -x $nvcc ]] && [[ -z ${NVCC:-} ]]; then nvcc=nvcc; fi
# Match IEEE single-precision operations across CPU and GPU.
flags=(-O2 -fno-math-errno -std=gnu23 -D_GNU_SOURCE -ffp-contract=off -Inative -Wall -Wextra -Werror)
# Exercise the 32-bit ARM path on hosts that normally select packed 64-bit lanes.
if [[ ${GA_TEST_SWAR:-0} == 1 ]]; then flags+=(-DGA_TEST_SWAR); fi
"$cc" "${flags[@]}" -c native/mobile.c -o "$tmp/mobile.o"
"$cc" "${flags[@]}" -x c -DFILTER_C -c tools/bench-filter.cu -o "$tmp/renderer.o"
"$nvcc" -arch=native -O3 -std=c++17 --fmad=false --prec-sqrt=true --prec-div=true \
    tools/bench-filter.cu "$tmp/renderer.o" "$tmp/mobile.o" -Xcompiler=-pthread -o "$tmp/check"
"$tmp/check"
