# SPDX-License-Identifier: GPL-3.0-only
"""Check the GCC build against both Android ABIs before signing."""
import os
import re
import subprocess
import sys
from pathlib import Path


def elf(path, *options):
    return subprocess.check_output(
        ["readelf", "-W", *options, path], text=True, env=dict(os.environ, LC_ALL="C")
    )


def check(path, machine):
    headers = elf(path, "-h", "-l", "-d", "-r")
    if not re.search(r"Machine:\s+" + re.escape(machine) + r"\s*$", headers, re.M):
        raise SystemExit(f"{path}: incorrect CPU")
    deps = set(re.findall(r"Shared library: \[(.+?)\]", headers))
    if deps != {"libc.so", "libm.so", "libjnigraphics.so"}:
        raise SystemExit(f"{path}: unexpected dependencies {deps}")
    if re.search(r"\bTLS\b|TLSDESC|__tls_get_addr|GLIBC_|TEXTREL|RELR[SZ]*\b", headers):
        raise SystemExit(f"{path}: unsupported relocation or runtime for Android API 26")
    segments = [line.split() for line in headers.splitlines() if line.strip().startswith("LOAD ")]
    if not segments or any(int(line[-1], 16) < 16384 for line in segments):
        raise SystemExit(f"{path}: unaligned load segment")
    if "GCC:" not in elf(path, "-p", ".comment"):
        raise SystemExit(f"{path}: missing GCC identification")
    symbols = elf(path, "--dyn-syms")
    names = set(re.findall(r"\bJava_org_glassyass_launcher_\w+", symbols))
    if not names or "__stack_chk_fail" not in symbols:
        raise SystemExit(f"{path}: expected JNI exports and stack protection")
    print(f"{path}: GCC, {len(names)} JNI exports, Android dependencies and 16 KiB alignment verified")
    return names


root = Path(sys.argv[1])
arm = check(root / "arm64-v8a/libglassyass.so", "AArch64")
x86 = check(root / "x86_64/libglassyass.so", "Advanced Micro Devices X86-64")
if arm != x86:
    raise SystemExit(f"JNI exports differ across architectures: {arm ^ x86}")
if len(sys.argv) > 2:
    declared = set()
    for header in Path(sys.argv[2]).glob("org_glassyass_launcher_*.h"):
        declared.update(re.findall(r"JNICALL\s+(Java_org_glassyass_launcher_\w+)", header.read_text()))
    if arm != declared:
        raise SystemExit(f"Java/JNI mismatch: missing {declared - arm}, stale {arm - declared}")
