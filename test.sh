#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build
flags=(-std=c11 -D_GNU_SOURCE -I native -Wall -Wextra -Werror -O3)
if [[ ${GLASSYASS_HOST_TUNE:-} == znver4 ]]; then
    flags+=(-mtune=znver4)
fi
if [[ $# -gt 0 && $1 == --sanitize ]]; then
    flags+=(-DCOMPARE_GLASS -fsanitize=address,undefined -fno-omit-frame-pointer -g -O1)
fi
clang "${flags[@]}" native/{home,panels,indicator,icon,workspace,art,launcher_glass,mobile,glass/software_glass}.c tests/core.c -pthread -lm -o build/test
build/test
clang "${flags[@]}" native/indicator.c tests/indicator.c -lm -o build/test-indicator
build/test-indicator
clang "${flags[@]}" native/{art,launcher_glass,mobile,glass/software_glass}.c tests/launcher_glass.c -pthread -lm -o build/test-glass
build/test-glass
clang "${flags[@]}" native/{workspace,calculator}.c tests/calculator.c -lm -o build/test-calculator
build/test-calculator
for suite in search folder widgets; do
    clang "${flags[@]}" "native/$suite.c" "tests/$suite.c" -lm -o "build/test-$suite"
    "build/test-$suite"
done
