#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Rank only reference-checked host GCC binaries. No inferred battery or phone results."""
import argparse
import json
from pathlib import Path
import statistics
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "cuda_opt"))
from tune import cpu_front

PLANS = {
    "baseline": ["-O2"],
    "size": ["-Os"],
    "smallest": ["-Oz"],
    "speed": ["-O3"],
    "release-host": ["-O3", "-flto", "-fvect-cost-model=dynamic", "-fipa-pta",
                     "-fno-semantic-interposition", "-ffunction-sections", "-fdata-sections",
                     "-Wl,--gc-sections"],
    "vector": ["-O3", "-fvect-cost-model=dynamic", "-flto", "-march=native"],
    "small-vector": ["-Os", "-ftree-vectorize", "-flto", "-march=native"],
}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("out", type=Path)
    parser.add_argument("--cpu-only", action="store_true")
    args = parser.parse_args()
    out = args.out
    samples = {name: [] for name in PLANS}
    sizes = {}
    binaries = out / "bin"
    binaries.mkdir(exist_ok=True)
    includes = [out / "include"] if (out / "include").is_dir() else [out, out / "native"]
    for name, flags in PLANS.items():
        target = binaries / name
        subprocess.run(["gcc", "-std=gnu23", "-ffp-contract=off", "-fno-math-errno",
                        "-I", HERE, *(f"-I{path}" for path in includes), *flags, HERE / "measure.c", "-lm", "-o", target], check=True)
        sizes[name] = int(subprocess.check_output(["size", target], text=True).splitlines()[1].split()[0])
    # Reverse order across rounds to spread out CPU frequency and thermal drift.
    for order in (list(PLANS), list(reversed(PLANS))):
        for name in order:
            with (out / "samples.bin").open("rb") as corpus:
                result = subprocess.check_output([binaries / name], stdin=corpus, text=True)
            times = list(map(int, result.splitlines()))
            if len(times) != 5 or min(times) <= 0:
                raise ValueError("incomplete host timings")
            samples[name].extend(times)
    points = [(statistics.median(samples[n]), max(samples[n]), sizes[n]) for n in PLANS]
    front = cpu_front(points)
    if not args.cpu_only:
        from cuda import CUDA
        with CUDA(out) as gpu:
            if gpu.front(points) != front:
                raise RuntimeError("CPU/CUDA Pareto disagreement")
    rows = [dict(name=n, flags=PLANS[n], median_ns=m, worst_ns=w, text_bytes=size, pareto=keep)
            for n, (m,w,size), keep in zip(PLANS, points, front)]
    report = dict(target="host-only", cuda_verified=not args.cpu_only, energy_measured=False,
                  candidates=rows, cpu_ns=samples)
    (out / "sweep.json").write_text(json.dumps(report, indent=2) + "\n")
    for item in rows:
        print("{name:14s} {median_ns:10.0f} ns median  {worst_ns:10d} ns worst  "
              "{text_bytes:6d} text bytes  Pareto={pareto}".format(**item))


if __name__ == "__main__":
    main()
