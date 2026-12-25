#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-only
set -euo pipefail
res=$1
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
gcc -O2 -ffp-contract=off -std=gnu23 -D_GNU_SOURCE -I native -Wall -Wextra -Werror \
    -ffunction-sections -fdata-sections -Wl,--gc-sections \
    native/{home,art,launcher_glass,mobile,glass/software_glass}.c legacy/glass.c \
    -pthread -lm -o "$tmp/bake"
"$tmp/bake" > "$tmp/pinned_glass.rgb"
"$tmp/bake" wallpaper > "$tmp/legacy_sky.rgb"
for name in pinned_glass legacy_sky; do
python3 - "$tmp/$name.rgb" "$res/drawable/$name.png" <<'PY'
import struct, sys, zlib

def chunk(name, data):
    return struct.pack('>I', len(data)) + name + data + struct.pack('>I', zlib.crc32(name + data))

with open(sys.argv[1], 'rb') as f:
    w, h = map(int, f.readline().split())
    rows = b''.join(b'\0' + f.read(w*3) for _ in range(h))
    assert len(rows) == (w*3+1)*h and not f.read(1)
with open(sys.argv[2], 'wb') as f:
    f.write(b'\x89PNG\r\n\x1a\n')
    f.write(chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, 2, 0, 0, 0)))
    f.write(chunk(b'IDAT', zlib.compress(rows, 9)))
    f.write(chunk(b'IEND', b''))
PY
done
