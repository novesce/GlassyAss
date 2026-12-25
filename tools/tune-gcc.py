#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Host GCC search over safe options. CUDA rejects even one mismatching pixel.
CLOCK_THREAD_CPUTIME_ID is a work metric, not a phone energy measurement."""
from concurrent.futures import ThreadPoolExecutor
from itertools import product
from pathlib import Path
from statistics import median, geometric_mean
from subprocess import check_output, run, PIPE
import os, random, sys

os.chdir(Path(__file__).resolve().parent.parent)
out = Path("build/gcc-search")
out.mkdir(parents=True, exist_ok=True)
cpu = int(sys.argv[1]) if len(sys.argv)>1 else min(os.sched_getaffinity(0))
levels = ["-O3","-O2","-Os","-Oz"]
vector = ["", "-fvect-cost-model=dynamic", "-fvect-cost-model=unlimited"]
loop = ["", "-funroll-loops"]
align = ["", "-fno-align-functions -fno-align-jumps -fno-align-loops -fno-align-labels"]
profiles = [" ".join(f for f in p if f) for p in product(levels,vector,loop,align)]
common = "-std=gnu23 -fno-semantic-interposition -fipa-pta -flto=1 -fno-math-errno -ffp-contract=off -D_GNU_SOURCE -DDUMP_PIXELS -Inative -ffunction-sections -fdata-sections -Wl,--gc-sections".split()
def exe(i):
    return out/f"cc{i:02d}"
def compile_one(i):
    run(["gcc", *profiles[i].split(), *common, "tools/bench-controls.c",
         "native/launcher_glass.c","native/mobile.c","-pthread","-lm","-o",exe(i)],check=True)
    return int(check_output(["size",exe(i)]).splitlines()[-1].split()[0])

print("GCC", check_output(["gcc","-dumpfullversion"],text=True).strip(), "profiles",len(profiles), flush=True)
run(["nvcc","-O3","-std=c++17","-arch=native","tools/port/compare.cu","-o",out/"compare"],check=True)
order = list(range(len(profiles)))
with ThreadPoolExecutor(max_workers=min(4,len(os.sched_getaffinity(0)))) as pool:
    sizes = list(pool.map(compile_one,order))
measurements = [[] for _ in profiles]
rng = random.Random(1234)
for trial in range(3):
    rng.shuffle(order)
    for i in order:
        with exe(i).with_suffix(".rgba").open("wb") as fp:
            p = run(["taskset","-c",str(cpu),exe(i)],stdout=fp,stderr=PIPE,check=True,text=True)
        times = [float(row.split()[4]) for row in p.stderr.splitlines()]
        assert len(times)==4
        measurements[i].append(times)
    paths = [exe(i).with_suffix(".rgba") for i in range(len(profiles))]
    checks = check_output([out/"compare",paths[0],*paths],text=True).splitlines()
    assert len(checks)==len(paths)
    for i, row in enumerate(checks):
        pixels, errors = map(int,row.split())
        if errors or pixels!=194**2 + 432**2*2 + 194*432:
            raise SystemExit(f"verification failed {profiles[i]} {row}")
    print(f"CUDA verified {pixels*len(paths):,} pixels in round {trial+1}",flush=True)
timings = [list(map(median,zip(*rows))) for rows in measurements]
scores = [geometric_mean(t/b for t,b in zip(row,timings[0])) for row in timings]
with (out/"results.tsv").open("w") as fp:
    print("id\ttext\trelative_time\trim194\trim432\tglass194\tglass432\tflags", file=fp)
    for i in sorted(order,key=scores.__getitem__):
        row = (i,sizes[i],round(scores[i],4),*timings[i],profiles[i])
        print(*row,sep="\t",file=fp)
        if i==0 or not any(scores[j]<=scores[i] and sizes[j]<=sizes[i] and
                            (scores[j]<scores[i] or sizes[j]<sizes[i]) for j in order):
            print(*row)
