#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Compare real launcher code with a frozen, reproducible Java + C baseline."""
import argparse
import math
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
GOLD = HERE / "vectors.txt"
BASE = "52ef49b37a6c8544feb4fc6981674d7a099f7d7a"
UNITS = ("home panels indicator launch widgets dialplan control_layout control_settings "
         "find shelf icon_cache scene_cache").split()
EXTRA = "gnu23.h launcher_math.h search.c search.h glass/blend.h roles.h power.h".split()
FAST = "legacy/native/fast.c"
EPSILON = 1e-6  # absolute, exclusively on ~ rows


def original(path):
    return subprocess.check_output(["git", "show", f"{BASE}:{path}"], cwd=ROOT)


def cases():
    # Arguments are literals shared by both languages. Do not reimplement the
    # expression under test. The labels include the inputs for failure reports.
    for t in ("0", ".0001f", ".0625f", ".25f", ".5f", ".625f", ".875f", ".9999f", "1"):
        yield "~", "quintic", t
        yield "~", "cubic", t
        yield "~", "settlePull", "-98.5f," + t
        yield "=", "interpolate", "71,-102," + t
        yield "=", "interpolate", "-102,71," + t
    for name, samples in {
        "vertical": ["0,12,12", "6,13,12", "7,-14,12", "-4,-14,12"],
        "dismiss": ["1000,-120,-400,400", "1000,-121,0,400", "1000,5,-401,400"],
        "visible": ["0,1", "1,.001f", "2,.999f"],
        "pageTime": ["0", "-.39f", "1", "1.9999f"],
        "pullTime": ["-701", "699", "0", "144", "-368.5f"],
        "cell": ["1,0", "1080,251", "973,0", "480,140"],
        "row": ["0,251", "123,251"],
        "icon": ["90,88,99,82", "96,80,0,75", "77,83,80,75"],
        "base": ["1080,2340,true,false", "1080,0,false,false", "2340,1080,true,true"],
        "buttonWidth": ["165,true", "101,false"],
        "buttonHeight": ["165,true", "101,false"],
        "barTop": ["65,18,95,67", "55,20,120,5"],
        "tail": ["63,251,165", "11,60,75"],
        "columns": ["0", "2", "3", "4", "6"],
    }.items():
        for args in samples:
            yield "=", name, args
    for dy in ("-88.5f", "2", "0"):
        yield "~", "pull", dy
    for args in ("-50,0,100,2", "251,1080,2340,-11.25f", "-720,720,1280,3"):
        yield "~", "shift", args
    for units in ("-1.5f", "-.5f", ".49999997f", ".5f", "5.5f", "8", "61.5f"):
        for density in ("1", "1.5f", "2.8125f", "3.5f"):
            yield "=", "dp", f"{units},{density}"
    for width in (287, 288, 459, 460, 539, 540, 639, 640, 719, 720):
        for height, scale, heap in [(359, 63, 15), (360, 256, 23), (720, 320, 32), (801, 2049, 64)]:
            yield "=", "javaPlan", f"{width},{height},{scale},{heap}"


def expressions(tmp, env, reference):
    lines = []
    for mode, name, args in cases():
        key = f"{name}({args})"
        if reference:
            call = key if name == "javaPlan" else "LauncherMath." + key
            if name in ("vertical", "dismiss", "visible"):
                call = f"({call} ? 1 : 0)"
            if mode == "~":
                call = "(double)" + call
            lines.append(f'System.out.println("{key} {mode} " + {call});')
        else:
            call = f"layout({args})" if name == "javaPlan" else "ga_" + key
            fmt = "%.9g" if mode == "~" else "%d"
            lines.append(f'printf("{key} {mode} {fmt}\\n", {call});')
    if not reference:
        (tmp / "expressions.inc").write_text("\n".join(lines))
        return ""
    # Extract the actual API 1/2 fallback without depending on Android classes.
    java = original("legacy/src/org/glassyass/launcher/legacy/Workspace.java").decode()
    start = java.index("    static int javaPlan(")
    method = java[start:java.index("\n    }", start) + 6]
    (tmp / "LauncherMath.java").write_bytes(original("tools/port/LauncherMath.java"))
    (tmp / "Oracle.java").write_text(
        "class Oracle {\n" + method + "\npublic static void main(String[] args) {\n"
        + "\n".join(lines) + "\n}}\n")
    vm = ["-Djava.io.tmpdir=" + str(tmp), "-XX:-UsePerfData"]
    subprocess.run(["javac", *("-J" + v for v in vm), "-proc:none", "LauncherMath.java", "Oracle.java"],
                   cwd=tmp, env=env, check=True)
    output = subprocess.check_output(["java", *vm, "-cp", ".", "Oracle"], cwd=tmp, env=env, text=True)
    result = []
    for line in output.splitlines():
        key, mode, value = line.split()
        if mode == "~":
            value = format(float(value), ".9g")
        result.append(f"{key} {mode} {value}\n")
    return "".join(result)


def run(tmp, reference):
    source = ROOT
    env = dict(os.environ, LC_ALL="C", TMPDIR=str(tmp))
    if reference:
        source = tmp
        paths = EXTRA + [name + suffix for name in UNITS for suffix in (".h", ".c")]
        for path in [FAST, *("native/" + name for name in paths)]:
            (source / path).parent.mkdir(parents=True, exist_ok=True)
            (source / path).write_bytes(original(path))
    prefix = expressions(tmp, env, reference)
    javac = shutil.which("javac")
    if not javac:
        raise SystemExit("A JDK is needed for the legacy JNI declarations")
    headers = Path(javac).resolve().parents[1] / "include"
    native = source / "native"
    args = [os.environ.get("CC", "gcc"), "-std=gnu23", "-Wall", "-Wextra", "-Werror",
            "-O2" if reference else "-O3", "-fno-fast-math", "-ffp-contract=off", "-D_GNU_SOURCE",
            "-I", native, "-I", source, "-I", tmp, "-isystem", headers, "-isystem", headers / "linux",
            HERE / "probe.c", *(native / (name + ".c") for name in UNITS), "-lm", "-o", tmp / "probe"]
    if reference:
        args.append("-DPINNED_REFERENCE")
    subprocess.run(args, cwd=tmp, env=env, check=True)
    output = subprocess.check_output([tmp / "probe"], cwd=tmp, env=env, text=True)
    # Cache bytes are part of the fixture, including the key hashes and packed pixels.
    for name in ("launcher-icons.bin", "launcher-scene.bin"):
        output += f"{name} = {(tmp / name).read_bytes().hex()}\n"
    return prefix + output


def parse(data):
    rows = {}
    for line in data.splitlines():
        key, mode, *values = line.split()
        if key in rows or mode not in ("=", "~") or not values:
            raise ValueError(f"Invalid or duplicate row {key}")
        if mode == "~":
            values = [float(v) for v in values]
            if not all(map(math.isfinite, values)):
                raise ValueError(f"Nonfinite value in {key}")
        rows[key] = (mode, values)
    if not rows:
        raise ValueError("Empty vector set")
    return rows


def compare(expected, actual):
    gold, got = parse(expected), parse(actual)
    errors = []
    peak = 0.
    for key in sorted(gold.keys() | got.keys()):
        if key not in gold or key not in got:
            errors.append(f"{key} {'missing' if key in gold else 'unexpected'}")
            continue
        mode, a = gold[key]
        other, b = got[key]
        if mode != other or len(a) != len(b):
            errors.append(f"{key} changed comparison mode or field count")
            continue
        for index, (x, y) in enumerate(zip(a, b)):
            if mode == "~":
                peak = max(peak, abs(x - y))
                if abs(x - y) <= EPSILON:
                    continue
            if x != y:
                errors.append(f"{key}[{index}] expected {str(x)[:80]}, got {str(y)[:80]}")
    if errors:
        raise SystemExit("\n".join(errors[:16]) + f"\nFAIL: {len(errors)} mismatches")
    exact = sum(len(v) for m, v in gold.values() if m == "=")
    curves = sum(len(v) for m, v in gold.values() if m == "~")
    print(f"PASS {len(gold)} rows, {exact} exact fields, {curves} bounded fields, max abs {peak:.9g}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--reference", action="store_true", help="recheck frozen vectors from pinned Git source")
    group.add_argument("--emit-reference", action="store_true", help="print pinned vectors to stdout")
    group.add_argument("--compare", type=Path, help="compare a saved probe transcript without compiling")
    options = parser.parse_args()
    if options.compare:
        compare(GOLD.read_text(), options.compare.read_text())
        return
    scratch = ROOT / "build/agent0"
    scratch.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=scratch) as work:
        result = run(Path(work), options.reference or options.emit_reference)
    if options.emit_reference:
        parse(result)
        sys.stdout.write(result)
    else:
        compare(GOLD.read_text(), result)


if __name__ == "__main__":
    main()
