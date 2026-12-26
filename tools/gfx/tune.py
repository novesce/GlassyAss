# SPDX-License-Identifier: GPL-3.0-only
"""Compare real GCC kernels; CUDA computes the non-dominated CPU/working-set choices."""
import argparse
import itertools
import math
import os
from pathlib import Path
import re
import statistics
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'tools/cuda_opt'))
from cuda import CUDA


def run(*args, **kw):
    return subprocess.run(args, check=True, cwd=ROOT, capture_output=True, **kw)


def measure(tmp, runs):
    gcc = [os.getenv('CC', 'gcc'), '-std=gnu23', '-O3', '-fvect-cost-model=dynamic',
           '-ffp-contract=off', '-fno-math-errno', '-D_GNU_SOURCE', '-I', 'native',
           '-Wall', '-Wextra', '-Werror']
    common = []
    for name in ['native/mobile.c', 'native/launcher_glass.c', 'tests/gfx.c']:
        obj = tmp / (Path(name).stem + '.o')
        run(*gcc, '-c', name, '-o', obj)
        common.append(obj)

    def build(path, *flags):
        run(*gcc, *flags, *common, 'native/art.c', 'native/glass/software_glass.c',
            '-pthread', '-lm', '-o', path)

    ref = tmp / 'scalar'
    build(ref, '-DGLASS_BENCH_REFERENCE')
    expected = run(ref).stdout
    results = {}
    for rows, strip, libm in itertools.product((16, 32), (0, 8, 16, 32), (0, 1)):
        path = tmp / f'r{rows}-s{strip}-libm{libm}'
        flags = [f'-DGA_ROWS={rows}', f'-DGA_STRIP={strip}']
        if not libm:
            flags += ['-include', 'tools/gfx/test_fma.h']
        build(path, *flags)
        if run(path).stdout != expected:
            raise RuntimeError(f'pixel mismatch in {path.name}')
        # Exact payload of the two variable-size on-stack color arrays.
        size = ((rows + 1) // 2 + 11) * 16 * (5 + (strip // 2 + 11 if strip else 0))
        results[path] = (size, [])
    for n in range(runs):
        for path in (reversed(results) if n % 2 else results):
            log = run(path, '--bench').stderr.decode()
            times = [float(t) for t in re.findall(r'mode 2, .*?median ([.0-9]+) ms', log)]
            if len(times) != 3 or min(times) <= 0:
                raise RuntimeError(log)
            results[path][1].append(times)
    names, points = [], []
    for path, (size, samples) in results.items():
        names.append(path.name)
        points.append([*(statistics.median(v) for v in zip(*samples)), size])
    return names, points


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--runs', type=int, default=3)
    p.add_argument('--cpu-only', action='store_true')
    args = p.parse_args()
    if args.runs < 1:
        p.error('use at least one round')
    with tempfile.TemporaryDirectory() as folder:
        tmp = Path(folder)
        names, points = measure(tmp, args.runs)
        keep = [not any(all(x <= y for x, y in zip(other, point)) and other != point
                        for other in points) for point in points]
        if not args.cpu_only:
            with CUDA(tmp) as gpu:
                selected = gpu.front(points)
                if keep != selected:
                    raise RuntimeError('CPU/CUDA Pareto disagreement')
                keep = selected
        print('kernel dock_ms folder_ms clear_ms stripe_bytes frontier (all images byte-exact)')
        for name, row, ok in zip(names, points, keep):
            print(name, *row, 'keep' if ok else '-')
        # Equal workload weights. A 16 KiB budget leaves L1 space for taps and pixels.
        base = points[0]
        score, winner = min((math.prod(v / b for v, b in zip(row[:3], base)) ** (1 / 3), name)
                            for name, row, ok in zip(names, points, keep) if ok and row[3] <= 16384)
        print(f'host pick {winner}, relative CPU time {score:.3f} (no build settings changed)')


if __name__ == '__main__':
    main()
