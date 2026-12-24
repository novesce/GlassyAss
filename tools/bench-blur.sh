#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
tmp=$(mktemp -d "$PWD/build/bench-blur.XXXXXXXX")
trap 'find "$tmp" -depth -delete' EXIT
export TMPDIR="$tmp" CUDA_CACHE_PATH="$tmp/cuda-cache"
cc=${CC:-clang}
nvcc=${NVCC:-/opt/cuda/bin/nvcc}
if [[ ! -x $nvcc && -z ${NVCC:-} ]]; then nvcc=nvcc; fi
for unit in art mobile; do
    "$cc" -O3 -std=c11 -D_GNU_SOURCE -ffunction-sections -fdata-sections -I native \
        -c "native/$unit.c" -o "$tmp/$unit.o"
done
"$nvcc" -O3 -std=c++17 -arch=native -Xlinker=--gc-sections -Xcompiler=-pthread \
    tools/bench-blur.cu "$tmp/art.o" "$tmp/mobile.o" -o "$tmp/check"
"$tmp/check"
