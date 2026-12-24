#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
# Optional Linux desktop check. Requires Clang, nvcc and a CUDA device.
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
tmp=$(mktemp -d "$PWD/build/bench-icons.XXXXXXXX")
trap 'find "$tmp" -depth -delete' EXIT
export TMPDIR="$tmp" CUDA_CACHE_PATH="$tmp/cuda-cache"
cc=${CC:-clang}
nvcc=${NVCC:-/opt/cuda/bin/nvcc}
if [[ ! -x $nvcc ]]; then nvcc=nvcc; fi
flags=(-O3 -std=c11 -Wall -Wextra -Werror -I native)
# Build production C with the host C compiler. The second object exposes
# the internal scan to the validator and contains the former scalar loop.
"$cc" "${flags[@]}" -c native/icon.c -o "$tmp/icon.o"
"$cc" "${flags[@]}" -x c -DICON_BENCH_C -c tools/bench-icons.cu -o "$tmp/reference.o"
"$nvcc" -O3 -std=c++17 -arch=native tools/bench-icons.cu "$tmp/icon.o" "$tmp/reference.o" -o "$tmp/check"
"$tmp/check"
