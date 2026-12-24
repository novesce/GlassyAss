# SPDX-License-Identifier: GPL-3.0-only
"""Fail the build if an unexpected font or unexpected local asset enters a package."""
import sys
import re
from hashlib import sha256
from pathlib import Path
from zipfile import ZipFile

fonts = {".ttf", ".otf", ".ttc", ".otc", ".woff", ".woff2", ".eot", ".dfont"}
magic = {b"OTTO", b"ttcf", b"wOFF", b"wOF2", b"\x00\x01\x00\x00"}
allowed = {
    "res/font/freesans.ttf": "c80858440d8fb618e0ac5ff6f16251dbfa6b3316f00f3cdd17d477297dd87b04",
    "res/font/freesans_bold.ttf": "982534a3731416a15e2756601721f26053f68bf4239011550f3dd23ce6308215",
}
with ZipFile(sys.argv[1]) as apk:
    theme = Path("third_party/whitesur")
    for notice in ("AUTHORS", "COPYING", "ORIGIN.md"):
        assert apk.read("assets/licenses/whitesur/" + notice) == (theme / notice).read_bytes()
    with ZipFile(theme / "source.zip") as src, ZipFile(theme / "apps.zip") as art:
        names = {Path(f).stem for f in src.namelist()}
        assert len(names) == len(src.namelist()) == 1537 and len(art.namelist()) == len(names) + 2
        assert sum(n.endswith("-alternative") for n in names) == 90
        assert {f for f in apk.namelist() if f.startswith("assets/whitesur/")} == {
            "assets/whitesur/" + n + ".webp" for n in names}
        for live in ('date-plate.webp', 'clock-plate.webp'):
            assert apk.read('assets/whitesur-live/' + live) == art.read(live)
        for name in names:
            data = art.read(name + ".webp")
            assert data[:4] == b"RIFF" and data[8:12] == b"WEBP"
            assert apk.read("assets/whitesur/" + name + ".webp") == data
        tables = Path("native/whitesur.c").read_text().split("static const struct match ")[1:3]
        for table in tables:
            rules = re.findall(r'\{"([^"]+)", "ws:([^"]+)"\}', table.split("};")[0])
            assert rules and [k for k, v in rules] == sorted({k for k, v in rules})
            assert all(v in names for k, v in rules)
        print("Verified WhiteSur assets, licenses and exact icon mappings.")
    local = {}
    private_art = 0
    for name in apk.namelist():
        path = Path(name)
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
    elif local or private_art:
        raise SystemExit("System artwork build included private images")
    print(f"Verified GNU FreeSans Regular and Bold only. Verified {len(local)} local images and {private_art} private drawable resources.")
