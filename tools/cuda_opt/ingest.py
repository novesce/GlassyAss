#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Turn existing capture files into one CSV row. Does not connect to a device."""
import argparse
import csv
import math
from pathlib import Path
import re

from tune import FIELDS, decode


def p99(samples):
    values = sorted(samples)
    if not values or not all(math.isfinite(v) and v > 0 for v in values):
        raise ValueError("expected strictly positive duration samples")
    return values[(99 * len(values) + 99) // 100 - 1]


def frame_ms(text):
    # dumpsys gfxinfo <package> framestats. Parse by name across API layouts.
    # Skip flagged frames and the sentinel for an incomplete frame.
    start = finish = flags = None
    for row in csv.reader(text.splitlines(), skipinitialspace=True):
        if "IntendedVsync" in row:
            start = row.index("IntendedVsync")
            finish = row.index("FrameCompleted")
            flags = row.index("Flags")
        elif start is not None and len(row) > max(start, finish, flags):
            if not row[flags].isdigit() or int(row[flags]) != 0:
                continue
            begin, end = int(row[start]), int(row[finish])
            if 0 < begin < end < (1 << 63) - 1:
                yield (end - begin) / 1e6
        elif row and "---PROFILEDATA---" in row[0]:
            start = None


def pss_mb(text):
    for pattern in (r"\bTOTAL PSS:\s*([0-9,]+)", r"^\s*TOTAL\s+([0-9,]+)\s"):
        matches = re.findall(pattern, text, re.MULTILINE)
        if matches:
            if len(matches) != 1:
                raise ValueError("expected meminfo for a single process and round")
            return int(matches[0].replace(",", "")) / 1024
    raise ValueError("missing TOTAL PSS in dumpsys meminfo")


def durations(path):
    return p99(float(line) for line in path.read_text().splitlines() if line.strip())


def append(args):
    decode(args.config)
    if not args.device.strip() or not args.round.strip():
        raise ValueError("round and device are required")
    frame = None
    if args.framestats:
        frame = p99(frame_ms(args.framestats.read_text()))
    elif args.frame_ms:
        frame = durations(args.frame_ms)
    values = [frame, durations(args.search_us) if args.search_us else None, args.cold_ms,
              pss_mb(args.meminfo.read_text()) if args.meminfo else None,
              args.binary.stat().st_size / 1024 if args.binary else None]
    if all(x is None for x in values) or any(x is not None and not 0 < x <= 1e12 for x in values):
        raise ValueError("supply at least one positive measurement")
    new = not args.csv.exists() or not args.csv.stat().st_size
    if not new:
        # Validate existing header and check for accidental duplicate imports.
        with args.csv.open(encoding="utf-8-sig", newline="") as stream:
            reader = csv.reader(stream)
            if tuple(next(reader, ())) != FIELDS:
                raise ValueError("incompatible CSV header")
            if any([x.strip() for x in row[:3]] ==
                   [args.round.strip(), args.device.strip(), args.config] for row in reader):
                raise ValueError("duplicate device/config/round")
    with args.csv.open("a", newline="") as stream:
        writer = csv.writer(stream)
        if new:
            writer.writerow(FIELDS)
        writer.writerow([args.round.strip(), args.device.strip(), args.config, *values])


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("csv", type=Path)
    cli.add_argument("--device", required=True)
    cli.add_argument("--round", required=True)
    cli.add_argument("--config", default="baseline")
    frames = cli.add_mutually_exclusive_group()
    frames.add_argument("--framestats", type=Path, help="dumpsys gfxinfo PACKAGE framestats")
    frames.add_argument("--frame-ms", type=Path, help="frame durations in ms, one per line")
    cli.add_argument("--search-us", type=Path, help="query durations in us, one per line")
    cli.add_argument("--cold-ms", type=float)
    cli.add_argument("--meminfo", type=Path, help="dumpsys meminfo PACKAGE")
    cli.add_argument("--binary", type=Path, help="corresponding stripped native library")
    try:
        append(cli.parse_args())
    except (OSError, ValueError, csv.Error) as exc:
        cli.error(str(exc))
