#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
tmp=$(mktemp -d "$PWD/build/bench-shelf.XXXXXXXX")
trap 'find "$tmp" -depth -delete' EXIT
export TMPDIR="$tmp" CUDA_CACHE_PATH="$tmp/cuda-cache"
nvcc=${NVCC:-/opt/cuda/bin/nvcc}
if [[ ! -x $nvcc ]] && [[ -z ${NVCC:-} ]]; then nvcc=nvcc; fi
flags=(-O2 -fvect-cost-model=dynamic -fno-math-errno -ffp-contract=off -std=gnu23 -D_GNU_SOURCE -Inative -Wall -Wextra -Werror)
for src in native/{cards,home,panels,indicator,art,launcher_glass,mobile,scene_cache,icon_cache,glass/software_glass}.c; do
    "${CC:-gcc}" "${flags[@]}" -c "$src" -o "$tmp/${src##*/}.o"
done
"${CC:-gcc}" "${flags[@]}" -x c -DSHELF_C -c tools/bench-shelf.cu -o "$tmp/check.o"
"$nvcc" -arch=native -O2 -std=c++17 --fmad=false tools/bench-shelf.cu "$tmp"/*.o -Xcompiler=-pthread -o "$tmp/check"
"$tmp/check"
