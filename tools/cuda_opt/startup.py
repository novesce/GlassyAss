#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Compare GlassyLoad process restart traces, excluding warmup run zero."""
import argparse
import json
import math
from pathlib import Path
import re
import statistics
import tempfile

from tune import cpu_front


def sample(log, memory):
    stages = {}
    for name, value in re.findall(r'GlassyLoad: (created|arranged|home-draw|home-glass) (\d+) us', log):
        if name in stages:
            raise ValueError("multiple launches in one sample")
        stages[name] = int(value) / 1000
    pss = re.search(r'TOTAL PSS:\s+(\d+)', memory)
    if len(stages) != 4 or not pss or stages['home-draw'] < stages['arranged']:
        raise ValueError("incomplete Full Home capture")
    return stages | {'pss': int(pss[1])}


def measure(directory):
    logs = sorted(p for p in directory.iterdir() if re.fullmatch(r'log[1-9]\d*', p.name))
    samples = [sample(p.read_text(), (directory / ('mem' + p.name[3:])).read_text()) for p in logs]
    if len(samples) < 3:
        raise ValueError("need at least three process restarts per variant")
    med = {name: statistics.median(s[name] for s in samples) for name in samples[0]}
    tail = sorted(s['home-draw'] for s in samples)[math.ceil(.9 * len(samples)) - 1]
    return dict(name=directory.name, n=len(samples), created_ms=med['created'],
                arranged_ms=med['arranged'], glass_ms=med['home-glass'],
                draw_ms=med['home-draw'], draw_p90_ms=tail, pss_kib=med['pss'])


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("runs", type=Path, nargs="+", help="directories of paired logN/memN samples")
    parser.add_argument("--cpu-only", action="store_true")
    args = parser.parse_args()
    rows = [measure(path) for path in args.runs]
    fields = ('arranged_ms', 'glass_ms', 'draw_ms', 'draw_p90_ms', 'pss_kib')
    points = [tuple(row[k] for k in fields) for row in rows]
    front = cpu_front(points)
    if not args.cpu_only:
        from cuda import CUDA
        with CUDA(Path(tempfile.gettempdir())) as gpu:
            if gpu.front(points) != front:
                raise RuntimeError("CPU/CUDA startup frontier mismatch")
    print(json.dumps([dict(**row, pareto=keep) for row, keep in zip(rows, front)], indent=2))


if __name__ == "__main__":
    main()
