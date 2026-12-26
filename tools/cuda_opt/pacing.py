#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Compare repeated Android presentation traces. CUDA runs on the host only."""
import argparse
import json
import math
from pathlib import Path
import re
import tempfile

from tune import cpu_front


def intervals(text):
    """Use the actual presentation (middle) column, never span idle gestures."""
    lines = text.splitlines()
    period = int(lines[0])
    if period <= 0:
        raise ValueError("missing refresh period")
    previous = None
    values = []
    idle = 0
    for line in lines[1:]:
        if not line.strip():
            continue
        target, present, _ = map(int, line.split())
        if target <= 0 or not 0 < present < 2**63 - 1:
            previous = None
            continue
        if previous:
            gap = target - previous[0]
            delta = present - previous[1]
            if gap >= 100_000_000:
                idle += 1
            elif gap > 0 and delta > 0:
                values.append(delta)
        previous = target, present
    if not values:
        raise ValueError("empty presentation trace")
    return period, values, idle


def measure(directory):
    memory = (directory / "memory").read_text()
    pss, rss = (int(re.search(r"TOTAL " + field + r":\s+(\d+)", memory)[1])
                for field in ("PSS", "RSS"))
    data = [intervals(f.read_text()) for f in sorted(directory.glob("sw[0-9]*")) if f.is_file()]
    if not data or len({r[0] for r in data}) != 1:
        raise ValueError("need one display rate per run")
    period = data[0][0]
    frames = sorted(v for _, values, _ in data for v in values)
    n = len(frames)
    stats = {f"p{p}_ms": frames[math.ceil(n*p/100)-1]/1e6 for p in (50, 95, 99)}
    return dict(period_ns=period, intervals=n, skipped_boundaries=sum(r[2] for r in data),
                **stats, over_1_5_periods=sum(2*v > 3*period for v in frames)/n,
                pss_kib=pss, rss_kib=rss)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runs", type=Path, nargs="+", help="sw1, sw2, ... and memory in each directory")
    parser.add_argument("--cpu-only", action="store_true")
    args = parser.parse_args()
    rows = [measure(path) for path in args.runs]
    if len({r['period_ns'] for r in rows}) != 1:
        parser.error("compare runs at the same refresh rate")
    objectives = ("p95_ms", "p99_ms", "over_1_5_periods", "pss_kib", "rss_kib")
    points = [tuple(row[k] for k in objectives) for row in rows]
    front = cpu_front(points)
    if not args.cpu_only:
        from cuda import CUDA
        with CUDA(Path(tempfile.gettempdir())) as gpu:
            if gpu.front(points) != front:
                raise RuntimeError("CPU/CUDA frontier mismatch")
    print(json.dumps([dict(name=p.name, pareto=keep, **row)
                      for p, keep, row in zip(args.runs, front, rows)], indent=2))


if __name__ == "__main__":
    main()
