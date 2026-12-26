#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Collect repeated Linux process data from the launcher's scene and search code."""
import argparse
import csv
import os
from pathlib import Path
import subprocess
import tempfile

from tune import AXES, BASE, FIELDS, HERE, PROFILES, ROOT, config_id


def collect(out, rounds):
    out.parent.mkdir(parents=True, exist_ok=True)
    rows, reference = [], None
    with tempfile.TemporaryDirectory(dir=out.parent.resolve()) as tmp:
        builds = []
        for profile, distance in [(i, 0) for i in range(len(PROFILES))] + [
                (0, d) for d in AXES["PREFETCH_DISTANCE"][1:]]:
            key = list(BASE)
            key[list(AXES).index("PREFETCH_DISTANCE")] = AXES["PREFETCH_DISTANCE"].index(distance)
            key[list(AXES).index("GCC_PROFILE")] = profile
            name = config_id(tuple(key))
            exe = Path(tmp) / name
            command = [os.environ.get("CC", "gcc"), "-std=gnu23", "-D_GNU_SOURCE",
                       "-Wall", "-Wextra", "-Werror", "-Inative", *PROFILES[profile].split(),
                       f"-DGA_PREFETCH_DISTANCE={distance}", HERE / "probe.c", "native/home.c",
                       "native/panels.c", "native/indicator.c", "native/dialplan.c",
                       "native/widgets.c", "native/search.c", "-lm", "-o", exe]
            subprocess.run(command, check=True, cwd=ROOT, env=dict(os.environ, TMPDIR=tmp))
            builds.append((name, exe))
        for r in range(rounds):
            for name, exe in (reversed(builds) if r % 2 else builds):
                frame, search, cold, pss, checksum = map(int, subprocess.check_output([exe]).split())
                if reference is not None and checksum != reference:
                    raise RuntimeError(f"scene/drawing/search output mismatch in {name}")
                reference = checksum
                rows.append([r+1, "host-linux", name, frame/1e6, search/1e3,
                             cold/1e6, pss/1024 if pss else "", exe.stat().st_size/1024])
    with out.open("w", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(FIELDS)
        writer.writerows(rows)
    print(f"{len(rows)} host probes, matching scene/drawing/search digest {reference}")


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("out", type=Path)
    cli.add_argument("--rounds", type=int, choices=range(2, 11), default=3)
    args = cli.parse_args()
    collect(args.out, args.rounds)
