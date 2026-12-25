#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
cc=${CC:-gcc}
flags=(-std=c23 -fno-math-errno -ffp-contract=off -D_GNU_SOURCE -I native -I generated -I src -I src/core -I shim -Wall -Wextra -Werror -O2 -fvect-cost-model=dynamic)
if [[ ${1:-} == --musl ]]; then
    cc=musl-gcc
    flags+=(-static)
fi
if [[ ${GLASSYASS_HOST_TUNE:-} == znver4 ]]; then
    flags+=(-mtune=znver4)
fi
san_flags=()
if [[ $# -gt 0 && $1 == --sanitize ]]; then
    san_flags=(-DCOMPARE_GLASS -fsanitize=address,undefined -fno-omit-frame-pointer -g -O1)
    flags+=("${san_flags[@]}")
fi

echo "=== [1/2] Existing GlassyAss UI Math, Optics, Glass & Layout Suites (26 suites) ==="
"$cc" "${flags[@]}" native/{home,panels,indicator,icon,workspace,art,launcher_glass,mobile,glass/software_glass}.c tests/core.c -pthread -lm -o build/test
build/test
for suite in shelf launch preview; do
    "$cc" "${flags[@]}" native/{home,indicator,panels}.c "native/$suite.c" "tests/$suite.c" -lm -o "build/test-$suite"
    "build/test-$suite"
done
"$cc" "${flags[@]}" tests/box.c -o build/test-box
build/test-box
"$cc" "${flags[@]}" tests/textures.c -o build/test-textures
build/test-textures
"$cc" "${flags[@]}" tests/power.c -o build/test-power
build/test-power
"$cc" "${flags[@]}" native/indicator.c tests/indicator.c -lm -o build/test-indicator
build/test-indicator
"$cc" "${flags[@]}" native/{art,launcher_glass,mobile,glass/software_glass}.c tests/launcher_glass.c -pthread -lm -o build/test-glass
build/test-glass
"$cc" "${flags[@]}" native/{cards,art,launcher_glass,mobile,glass/software_glass}.c tests/cards.c -pthread -lm -o build/test-cards
build/test-cards
"$cc" "${flags[@]}" native/{workspace,calculator}.c tests/calculator.c -lm -o build/test-calculator
build/test-calculator
"$cc" "${flags[@]}" native/{workspace,roles,whitesur}.c tests/roles.c -lm -o build/test-roles
build/test-roles
"$cc" "${flags[@]}" native/{art,launcher_glass,mobile,glass/software_glass}.c tests/blur.c -pthread -lm -o build/test-blur
build/test-blur
"$cc" "${flags[@]}" native/mobile.c tests/scratch.c -pthread -o build/test-scratch
build/test-scratch
"$cc" "${flags[@]}" native/{scene_cache,icon_cache}.c tests/scene_cache.c -o build/test-scene-cache
build/test-scene-cache
"$cc" "${flags[@]}" native/{dialplan,widgets}.c tests/dialplan.c -lm -o build/test-dialplan
build/test-dialplan
for suite in desk memoryplan sections prefsmodel control_edge control_settings control_layout control_edit find toggle panels search folder widgets icon_cache mini; do
    "$cc" "${flags[@]}" "native/$suite.c" "tests/$suite.c" -lm -o "build/test-$suite"
    "build/test-$suite"
done

echo "=== [2/2] New Pure C23 Legacy, SIMD Equivalence, Core, Gfx/Input & End-to-End Suites ==="
c23_flags=(-std=c23 -D_GNU_SOURCE -I generated -I src -I src/core -I shim -I native -Wall -Wextra -Werror -O3 "${san_flags[@]}")

# 1. Legacy compatibility + workspace + XML prefs migration + badges + rounded tile + OS bridge mock
"$cc" "${c23_flags[@]}" src/legacy/legacy_compat.c src/legacy/legacy_workspace.c shim/os_bridge_jni.c \
    tests/test_legacy_c23.c -ldl -lm -pthread -o build/test-legacy-c23
build/test-legacy-c23

# 2. SIMD equivalence (Scalar vs dispatched SIMD across all 4 kernels)
"$cc" "${c23_flags[@]}" src/simd/simd_kernels.c src/simd/simd_dispatch.c \
    src/core/catalog_soa.c src/core/atrace.c \
    tests/test_simd_equiv.c -ldl -lm -o build/test-simd-equiv
build/test-simd-equiv

# 3. Core C23 engine (arena/slab/hot-path guard, SPSC ring, SoA catalog, fuzzy search, isolated -ffast-math physics, persistence, 15-screen state machine, atrace)
"$cc" "${c23_flags[@]}" -ffast-math -c src/core/physics.c -o build/physics_test.o
"$cc" "${c23_flags[@]}" src/core/{arena,atrace,catalog_soa,fuzzy_search,launcher_state,persistence,ringbuf}.c \
    src/simd/{simd_dispatch,simd_kernels}.c build/physics_test.o \
    tests/test_core_c23.c -ldl -lm -pthread -o build/test-core-c23
build/test-core-c23

# 4. Graphics, Atlas (ASTC/ETC2/RGBA), 12-screen UI compositor, Multi-touch/Palm-rejection Input, High-Refresh Pacing
"$cc" "${c23_flags[@]}" src/gfx/{atlas_packer,ui_renderer,vulkan_renderer}.c \
    src/input/{input_engine,pacing}.c tests/test_gfx_input.c -ldl -lm -pthread -o build/test-gfx-input
build/test-gfx-input

# 5. Full End-to-End Integration (main_native.c + ALL C23 subsystems, Regular + Standalone Legacy, 0 hot-path alloc/JNI violations)
"$cc" "${c23_flags[@]}" src/core/{arena,atrace,catalog_soa,fuzzy_search,launcher_state,persistence,ringbuf}.c \
    src/simd/{simd_dispatch,simd_kernels}.c src/gfx/{atlas_packer,ui_renderer,vulkan_renderer}.c \
    src/input/{input_engine,pacing}.c src/legacy/{legacy_compat,legacy_workspace}.c \
    shim/os_bridge_jni.c src/main_native.c build/physics_test.o \
    tests/test_integration_c23.c -ldl -lm -pthread -o build/test-integration-c23
build/test-integration-c23
