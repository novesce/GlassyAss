#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
cc=${CC:-gcc}
flags=(-std=gnu23 -fno-math-errno -ffp-contract=off -D_GNU_SOURCE -I generated -I src -I native -Wall -Wextra -Werror -O2 -fvect-cost-model=dynamic)
if [[ ${1:-} == --musl ]]; then
    cc=musl-gcc
    flags+=(-static)
fi
if [[ ${GLASSYASS_HOST_TUNE:-} == znver4 ]]; then
    flags+=(-mtune=znver4)
fi
if [[ $# -gt 0 && $1 == --sanitize ]]; then
    flags+=(-DCOMPARE_GLASS -fsanitize=address,undefined -fno-omit-frame-pointer -g -O1)
fi

# 1. All native/ optics, math, layout, widget, role, and Mini App C23 unit tests
"$cc" "${flags[@]}" native/{home,panels,indicator,icon,workspace,art,launcher_glass,mobile,glass/software_glass}.c tests/core.c -pthread -lm -o build/test
build/test
for suite in shelf launch preview; do
    "$cc" "${flags[@]}" native/{home,indicator,panels}.c "native/$suite.c" "tests/$suite.c" -lm -o "build/test-$suite"
    "build/test-$suite"
done
"$cc" "${flags[@]}" tests/box.c -o build/test-box && build/test-box
"$cc" "${flags[@]}" tests/textures.c -o build/test-textures && build/test-textures
"$cc" "${flags[@]}" tests/power.c -o build/test-power && build/test-power
"$cc" "${flags[@]}" native/indicator.c tests/indicator.c -lm -o build/test-indicator && build/test-indicator
"$cc" "${flags[@]}" native/{art,launcher_glass,mobile,glass/software_glass}.c tests/launcher_glass.c -pthread -lm -o build/test-glass && build/test-glass
"$cc" "${flags[@]}" native/{cards,art,launcher_glass,mobile,glass/software_glass}.c tests/cards.c -pthread -lm -o build/test-cards && build/test-cards
"$cc" "${flags[@]}" native/{workspace,calculator}.c tests/calculator.c -lm -o build/test-calculator && build/test-calculator
"$cc" "${flags[@]}" native/{workspace,roles,whitesur}.c tests/roles.c -lm -o build/test-roles && build/test-roles
"$cc" "${flags[@]}" native/{art,launcher_glass,mobile,glass/software_glass}.c tests/blur.c -pthread -lm -o build/test-blur && build/test-blur
"$cc" "${flags[@]}" native/mobile.c tests/scratch.c -pthread -o build/test-scratch && build/test-scratch
"$cc" "${flags[@]}" native/{scene_cache,icon_cache}.c tests/scene_cache.c -o build/test-scene-cache && build/test-scene-cache
"$cc" "${flags[@]}" native/{dialplan,widgets}.c tests/dialplan.c -lm -o build/test-dialplan && build/test-dialplan
for suite in desk memoryplan sections prefsmodel control_edge control_settings control_layout control_edit find toggle panels search folder widgets icon_cache mini; do
    "$cc" "${flags[@]}" "native/$suite.c" "tests/$suite.c" -lm -o "build/test-$suite"
    "build/test-$suite"
done

# 2. Pure C23 core, SIMD equivalence, legacy C23, FreeSans TTF, and full 11-screen scene integration tests
"$cc" "${flags[@]}" -Wno-unused-parameter \
    src/core/{arena,atrace,catalog_soa,fuzzy_search,launcher_state,persistence,physics,ringbuf}.c \
    src/simd/{simd_dispatch,simd_kernels}.c \
    tests/test_core_c23.c -pthread -lm -o build/test-core-c23
build/test-core-c23

"$cc" "${flags[@]}" -Wno-unused-parameter \
    src/core/{atrace,catalog_soa}.c \
    src/simd/{simd_dispatch,simd_kernels}.c \
    tests/test_simd_equiv.c -lm -o build/test-simd-equiv
build/test-simd-equiv

"$cc" "${flags[@]}" -Wno-unused-parameter \
    src/legacy/{legacy_compat,legacy_workspace}.c \
    shim/os_bridge_jni.c \
    tests/test_legacy_c23.c -lm -o build/test-legacy-c23
build/test-legacy-c23

"$cc" "${flags[@]}" src/gfx/ttf_font.c tests/test_ttf_font.c -lm -o build/test-ttf-font
build/test-ttf-font

"$cc" "${flags[@]}" -Wno-unused-parameter \
    src/core/{arena,atrace,catalog_soa,fuzzy_search,launcher_state,persistence,physics,ringbuf}.c \
    src/simd/{simd_dispatch,simd_kernels}.c \
    src/gfx/{atlas_packer,ttf_font,ui_renderer,vulkan_renderer}.c \
    src/legacy/{legacy_compat,legacy_workspace}.c \
    shim/os_bridge_jni.c \
    native/{art,calculator,control_layout,dialplan,home,icon,indicator,launcher_glass,mini,mobile,panels,prefsmodel,roles,whitesur,widgets,workspace,glass/software_glass}.c \
    tests/test_scene_c23.c -pthread -lm -o build/test-scene-c23
build/test-scene-c23
