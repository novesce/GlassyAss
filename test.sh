#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
source tools/gcc/gnu23.sh
mkdir -p build
cc=${CC:-gcc}
flags=("${gnu23_flags[@]}" -fno-math-errno -ffp-contract=off -D_GNU_SOURCE -I native -Wall -Wextra -Werror -O2 -fvect-cost-model=dynamic)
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
CC="$cc" bash tools/gcc/check-gnu23.sh
"$cc" "${flags[@]}" tests/ios_spring.c -lm -o build/test-springs
build/test-springs
"$cc" "${flags[@]}" native/{home,panels,indicator,icon,workspace,art,launcher_glass,mobile,glass/software_glass}.c tests/core.c -pthread -lm -o build/test
build/test
"$cc" "${flags[@]}" native/{home,indicator,panels,launch,contact}.c tests/contact.c -lm -o build/test-contact
build/test-contact
"$cc" "${flags[@]}" tests/trace_scope.c -o build/test-trace-scope
build/test-trace-scope
for suite in shelf launch preview; do
    "$cc" "${flags[@]}" native/{home,indicator,panels}.c "native/$suite.c" "tests/$suite.c" -lm -o "build/test-$suite"
    "build/test-$suite"
done
"$cc" "${flags[@]}" tests/box.c -o build/test-box
build/test-box
"$cc" "${flags[@]}" tests/clock_patch.c -o build/test-clock-patch
build/test-clock-patch
"$cc" "${flags[@]}" tests/textures.c -o build/test-textures
build/test-textures
"$cc" "${flags[@]}" native/{material,look}.c tests/material.c -lm -o build/test-material
build/test-material
"$cc" "${flags[@]}" tests/power.c -o build/test-power
build/test-power
"$cc" "${flags[@]}" native/indicator.c tests/indicator.c -lm -o build/test-indicator
build/test-indicator
"$cc" "${flags[@]}" native/{art,launcher_glass,mobile,glass/software_glass}.c tests/launcher_glass.c -pthread -lm -o build/test-glass
build/test-glass
"$cc" "${flags[@]}" native/{cards,art,launcher_glass,mobile,glass/software_glass}.c tests/cards.c -pthread -lm -o build/test-cards
build/test-cards
"$cc" "${flags[@]}" native/cards.c tests/cover_extra.c -lm -o build/test-cover-extra
build/test-cover-extra
"$cc" "${flags[@]}" native/{workspace,calculator}.c tests/calculator.c -lm -o build/test-calculator
build/test-calculator
"$cc" "${flags[@]}" native/{workspace,roles}.c tests/roles.c -lm -o build/test-roles
build/test-roles
"$cc" "${flags[@]}" native/{art,launcher_glass,mobile,glass/software_glass}.c tests/blur.c -pthread -lm -o build/test-blur
build/test-blur
"$cc" "${flags[@]}" native/mobile.c tests/scratch.c -pthread -o build/test-scratch
build/test-scratch
"$cc" "${flags[@]}" native/{scene_cache,icon_cache}.c tests/scene_cache.c -lm -o build/test-scene-cache
build/test-scene-cache
"$cc" "${flags[@]}" native/{label_cache,icon_cache}.c tests/label_cache.c -lm -o build/test-label-cache
build/test-label-cache
"$cc" "${flags[@]}" native/{dialplan,widgets}.c tests/dialplan.c -lm -o build/test-dialplan
build/test-dialplan
"$cc" "${flags[@]}" native/{catalog,desk,search,sections}.c tests/catalog.c -lm -o build/test-catalog
build/test-catalog
"$cc" "${flags[@]}" native/{routes,find,widgets,launch}.c tests/routes.c -lm -o build/test-routes
build/test-routes
for suite in setting_plan weather_plan look custom feed gallery library mini_history desk memoryplan sections prefsmodel control_edge control_settings control_layout control_edit find toggle panels search folder widgets icon_cache mini; do
    "$cc" "${flags[@]}" "native/$suite.c" "tests/$suite.c" -lm -o "build/test-$suite"
    "build/test-$suite"
done

# Batched UI plans, checked against the Android calculations they replaced.
check_plan() {
    local name=$1
    shift
    "$cc" "${flags[@]}" "$@" "tests/$name.c" -lm -o "build/test-$name"
    "build/test-$name"
}
check_plan icon_preset native/icon_preset.c
check_plan theme_pack native/{theme_pack,roles,workspace}.c
check_plan surface_plan native/{surface_plan,dialplan,widgets}.c
check_plan control_presentation native/control_{layout,edit}.c
check_plan library_layout native/library.c
check_plan widget_plan native/widgets.c
check_plan folder_plan native/folder.c
check_plan lock_plan native/{lock_plan,indicator,toggle}.c
check_plan catalog_sections native/{catalog,sections}.c
check_plan launch_shell native/{launch_shell,routes,widgets,find,launch,panels}.c
check_plan surface_batch native/{surface_plan,dialplan,widgets}.c
check_plan control_batch native/control_{layout,edit,edge,settings}.c
check_plan library_batch native/{library,cards}.c
check_plan widgets_batch native/{widgets,feed}.c
check_plan folders_batch native/{folder,routes,find,launch,widgets}.c
check_plan mini_batch native/{mini,gallery,weather_plan}.c
check_plan welcome_preview native/{preview,setting_plan,home,panels,indicator}.c
check_plan settings_batch native/{custom,look,preview,setting_plan,home,panels,indicator}.c
check_plan setting_options native/{setting_plan,prefsmodel}.c
check_plan icons_batch native/{catalog,sections,find,icon_cache}.c
check_plan lock_batch native/{lock_plan,lock_controls,control_edge,control_edit,indicator,toggle}.c
check_plan canvas_batch native/{surface_plan,dialplan,widgets}.c
check_plan drawer_batch native/control_{layout,edge}.c
check_plan folder_batch native/folder.c
check_plan hosted_batch native/{widgets,feed}.c
check_plan shelf_batch native/library.c
check_plan coats_batch native/{look,material,pane}.c
check_plan prefs_batch native/{custom,setting_plan}.c
check_plan inventory_batch native/{catalog,sections,desk,find}.c
check_plan mainui_batch native/{roles,workspace,home,launch_shell,panels,indicator}.c
check_plan securityui_batch native/{lock_plan,indicator}.c
check_plan energy_batch
check_plan scene_batch native/{surface_plan,dialplan,widgets}.c
check_plan controls_batch native/{control_settings,control_edit,control_edge,lock_controls}.c
check_plan samples_batch native/{preview,setting_plan,home,panels,indicator}.c
check_plan taps_batch native/{shelf,sections,library,home,panels,indicator}.c
check_plan tiles_v58 native/{widgets,feed}.c
check_plan style_v58 native/{look,prefsmodel}.c
check_plan apps_v58 native/{gallery,mini}.c
check_plan draw_v58 native/{surface_plan,dialplan,widgets}.c
check_plan desk_v58 native/{roles,workspace,home,indicator,panels}.c
check_plan rank_v58 native/{catalog,sections,search}.c
check_plan glasscfg_v58 native/{material,look}.c
check_plan touch_v58 native/{folder,folder_swipe,home,indicator,panels}.c
check_plan cc_v58 native/{control_layout,control_settings}.c
check_plan lockscreen_v58 native/{lock_plan,indicator}.c
check_plan listing_v58 native/{library,shelf,home,panels,indicator}.c
