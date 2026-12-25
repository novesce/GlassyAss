# SPDX-License-Identifier: GPL-3.0-only
"""Fail the build if an unexpected font or unexpected local asset enters a package."""
import sys
import re
import struct
from hashlib import sha256
from pathlib import Path
from zipfile import ZipFile

fonts = {".ttf", ".otf", ".ttc", ".otc", ".woff", ".woff2", ".eot", ".dfont"}
magic = {b"OTTO", b"ttcf", b"wOFF", b"wOF2", b"\x00\x01\x00\x00"}
allowed = {
    "res/font/freesans.ttf": "c80858440d8fb618e0ac5ff6f16251dbfa6b3316f00f3cdd17d477297dd87b04",
    "res/font/freesans_bold.ttf": "982534a3731416a15e2756601721f26053f68bf4239011550f3dd23ce6308215",
}
EXPECTED_ICON_PACK = "b545ba671ff46b12ec839ca94e4975cffd5197301dd8d5faa98d7b63370b49dd"

with ZipFile(sys.argv[1]) as apk:
    bundled = {p.name: p.read_bytes() for p in sorted(Path("assets/local").iterdir()) if p.is_file()}
    assert len(bundled) == 61, f"Expected 61 bundled icon assets, found {len(bundled)}"
    digest = sha256()
    for name in sorted(bundled):
        data = bundled[name]
        digest.update(name.encode("ascii") + b"\x00" + struct.pack(">I", len(data)) + data)
    assert digest.hexdigest() == EXPECTED_ICON_PACK, "Bundled icon pack digest mismatch"

    local = {}
    private_art = 0
    for name in apk.namelist():
        path = Path(name)
        if name.startswith(("assets/whitesur/", "assets/whitesur-live/", "assets/licenses/whitesur/")):
            raise SystemExit(f"Unexpected WhiteSur asset in APK: {name}")
        if name.startswith('res/drawable') and path.name.startswith('local_'):
            private_art += 1
        if name in allowed:
            if sha256(apk.read(name)).hexdigest() != allowed.pop(name):
                raise SystemExit(f"Font checksum mismatch: {name}")
            continue
        if name == "res/font/freefont.xml":
            continue
        if path.suffix.lower() in fonts or "font" in path.parts or "fonts" in path.parts:
            raise SystemExit(f"Unexpected font file in APK: {name}")
        if name.startswith(("res/", "assets/")):
            with apk.open(name) as stream:
                if stream.read(4) in magic:
                    raise SystemExit(f"Unexpected font data in APK: {name}")
        if name.startswith("assets/local/"):
            if path.suffix not in {".png", ".webp"}:
                raise SystemExit(f"Unexpected file in image pack: {name}")
            local[path.name] = apk.read(name)
    if allowed:
        raise SystemExit("GNU FreeSans missing")
    for name, data in bundled.items():
        if local.get(name) != data:
            raise SystemExit(f"Bundled local icon mismatch: {name}")
    if len(sys.argv) > 2 and sys.argv[2]:
        with ZipFile(sys.argv[2]) as source:
            originals = {Path(n).name: n for n in source.namelist()
                         if n.startswith(("res/mipmap-xxxhdpi-v4/", "res/drawable-xhdpi-v4/"))}
            starters = {f"start_wallpaper_{i}.webp": f"res/drawable-xxhdpi-v4/start_wallpaper_{i}.webp"
                        for i in range(1, 9)}
            originals.update(starters)
            required = {role + "_" + layer + ".webp"
                        for role in ("launcher_settings_icon", "settings_icon")
                        for layer in ("foreground", "background")}
            if not required.issubset(local):
                raise SystemExit("Both launcher and system settings require their own adaptive layers")
            if len(local) != 69 or not starters.keys() <= local.keys() or any(source.read(originals[n]) != data for n, data in local.items()):
                raise SystemExit("Local image pack verification failed")
    elif set(local.keys()) != set(bundled.keys()) or private_art:
        raise SystemExit("Unexpected extra local images or private drawable resources")
    print(f"Verified GNU FreeSans Regular and Bold only. Verified {len(local)} bundled icon pack images and {private_art} private drawable resources.")
