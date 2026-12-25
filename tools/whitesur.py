#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Rebuild the offline WhiteSur artwork. CI only needs the two checked-in ZIPs."""
import argparse
import concurrent.futures
from pathlib import Path
import subprocess
import tempfile
import xml.etree.ElementTree as ET
from zipfile import ZipFile, ZipInfo, ZIP_DEFLATED, ZIP_STORED

base = Path("third_party/whitesur")


def write(archive, name, data, compression):
    entry = ZipInfo(name)
    entry.external_attr = 0o100644 << 16
    archive.writestr(entry, data, compress_type=compression)


def sources(tree):
    icons = sorted((tree / "src/apps/scalable").glob("*.svg"))
    assert len(icons) == 1446 and all(p.is_file() and not p.is_symlink() for p in icons)
    alternatives = sorted((tree / "alternative/apps/scalable").glob("*.svg"))
    assert len(alternatives) == 90 and all(p.is_file() and not p.is_symlink() for p in alternatives)
    with ZipFile(base / "source.zip", "w") as src:
        for p in icons + [tree / "src/devices/scalable/input-dialpad.svg"]:
            write(src, p.name, p.read_bytes(), ZIP_DEFLATED)
        for p in alternatives:
            write(src, p.stem + "-alternative.svg", p.read_bytes(), ZIP_DEFLATED)


def convert():
    with tempfile.TemporaryDirectory() as temp:
        d = Path(temp)
        flags = subprocess.check_output(["pkg-config", "--cflags", "--libs", "librsvg-2.0", "libwebp"],
                                        text=True).split()
        exe = d / "raster"
        subprocess.run(["gcc", "-O2", "-std=gnu23", "tools/whitesur.c", *flags, "-o", exe], check=True)
        with ZipFile(base / "source.zip") as src:
            files = sorted(src.namelist())
            assert len(set(files)) == len(files) == 1537
            for f in files:
                assert Path(f).name == f and f.endswith(".svg")
                (d / f).write_bytes(src.read(f))

        def image(f):
            out = (d / f).with_suffix(".webp")
            subprocess.run([exe, d / f, out], check=True)
            return out

        # Two extra plates keep the original dial and binding. The launcher
        # draws local hands and dates over them. Retain every unmodified icon
        # for manual selection. These indices refer to the pinned SVG source.
        ET.register_namespace("", "http://www.w3.org/2000/svg")
        ET.register_namespace("xlink", "http://www.w3.org/1999/xlink")
        calendar = ET.parse(d / "calendar.svg")
        cal = calendar.getroot()
        assert cal[4].get("d").startswith("M6.265 5.85")
        cal.remove(cal[4])
        calendar.write(d / "date-plate.svg")
        clock = ET.parse(d / "preferences-system-time.svg")
        face = clock.getroot()
        assert len(face[2]) == 4 and len(face[5]) == 3
        del face[2][2:]
        del face[5][:2]
        clock.write(d / "clock-plate.svg")
        files += ["date-plate.svg", "clock-plate.svg"]
        with concurrent.futures.ThreadPoolExecutor(4) as pool, ZipFile(d / "apps.zip", "w") as dst:
            for p in pool.map(image, files):
                write(dst, p.name, p.read_bytes(), ZIP_STORED)
        (base / "apps.zip").write_bytes((d / "apps.zip").read_bytes())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, help="optional local checkout of the pinned release")
    args = parser.parse_args()
    if args.source:
        sources(args.source)
    convert()
