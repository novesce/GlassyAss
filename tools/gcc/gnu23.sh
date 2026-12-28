# SPDX-License-Identifier: GPL-3.0-only
# Sourced by both Android builds and the host C/JNI tests. Force the
# dialect check into every translation unit, including new standalone .c files.
gnu23_flags=(-std=gnu23 -include "$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)/native/gnu23.h")
