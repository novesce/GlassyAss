#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
set -euo pipefail
cd "$(dirname "$0")/../.."
source tools/gcc/gnu23.sh
cc=${CC:-gcc}

# Exercise real syntax. A compiler version string or an accepted flag alone
# does not test GNU statement expressions or the C23 header implementation.
"$cc" "${gnu23_flags[@]}" -Wall -Wextra -Werror -x c -fsyntax-only - <<'C'
#include <stdckdint.h>
static_assert(__STDC_VERSION__ == 202311L);
[[gnu::always_inline]] static inline bool sum(int *out, int step) {
    constexpr int ceiling = 10;
    auto bounded = gnu_clamp(step, 0, ceiling);
    typeof(bounded) delta = bounded;
    return out != nullptr && !ckd_add(out, *out, delta);
}
C

# Override the shared flag intentionally. Verify the guard itself rejects
# both modes, not merely that an expression was unsupported.
for wrong in c23 gnu17; do
    if diagnostic=$("$cc" "${gnu23_flags[@]}" -std="$wrong" -x c -fsyntax-only /dev/null 2>&1); then
        echo "GNU23 guard accepted -std=$wrong" >&2
        exit 1
    fi
    if [[ $diagnostic != *"Expected GCC in GNU23 mode"* ]]; then
        echo "$diagnostic" >&2
        exit 1
    fi
done
echo "GNU23 syntax verified. Strict C23 and GNU17 rejected."
