# SPDX-License-Identifier: GPL-3.0-only
"""Verify GCC C23 Android ELF ABI, Bionic linkage, hardening, 16 KiB alignment, and symbol hygiene across all ABIs."""
import os
import re
import subprocess
import sys
from pathlib import Path

ALLOWED_DEPS = {
    "libc.so",
    "libm.so",
    "libdl.so",
    "libandroid.so",
    "liblog.so",
    "libjnigraphics.so",
}

ALLOWED_EXPORTS = {
    "ANativeActivity_onCreate",
    "Java_org_glassyass_launcher_OsBridge_nativeBindIpc",
    "Java_org_glassyass_launcher_OsBridge_nativePushEvent",
}

ABI_SPECS = {
    "arm64-v8a": ("AArch64", 64),
    "armeabi-v7a": ("ARM", 32),
    "x86_64": ("Advanced Micro Devices X86-64", 64),
    "x86": ("Intel 80386", 32),
}


def run_tool(cmd):
    return subprocess.check_output(cmd, text=True, env=dict(os.environ, LC_ALL="C"))


def check_armv7(path: Path, headers: str) -> None:
    tags = dict(re.findall(r"^\s+(Tag_\w+): (.+)$", headers, re.M))
    if ("Version5 EABI, soft-float ABI" not in headers
            or tags.get("Tag_CPU_arch") != "v7"
            or tags.get("Tag_CPU_arch_profile") != "Application"
            or tags.get("Tag_FP_arch") != "VFPv3-D16"
            or tags.get("Tag_ABI_enum_size") != "int"
            or "Tag_ABI_VFP_args" in tags or "Tag_Advanced_SIMD_arch" in tags):
        raise SystemExit(f"{path}: expected ARMv7-A softfp, VFPv3-D16 without NEON and 32-bit enums")


def check_library(path: Path, machine: str, bits: int) -> set[str]:
    headers = run_tool(["readelf", "-W", "-h", "-l", "-d", "-r", "-A", "-n", str(path)])
    if not re.search(r"Machine:\s+" + re.escape(machine) + r"\s*$", headers, re.M):
        raise SystemExit(f"{path}: expected {machine} ELF")
    if (not re.search(rf"Class:\s+ELF{bits}\b", headers)
            or "little endian" not in headers
            or not re.search(r"Type:\s+DYN\b", headers)
            or "Library soname: [libglassyass.so]" not in headers):
        raise SystemExit(f"{path}: invalid ELF{bits} shared library header or soname")
    if machine == "ARM":
        check_armv7(path, headers)
    if not re.search(r"Android\s+.*description data: 1a 00 00 00\b", headers):
        raise SystemExit(f"{path}: missing Android API 26 CRT note")

    deps = set(re.findall(r"Shared library: \[(.+?)\]", headers))
    unexpected = deps - ALLOWED_DEPS
    if unexpected or "libc.so" not in deps or "libm.so" not in deps:
        raise SystemExit(f"{path}: unexpected DT_NEEDED dependencies {deps} (unexpected={unexpected})")
    if "libvulkan.so" in deps:
        raise SystemExit(f"{path}: libvulkan.so must be loaded dynamically via dlopen, not DT_NEEDED")

    if re.search(r"GLIBC_|TEXTREL|RPATH|RUNPATH", headers):
        raise SystemExit(f"{path}: forbidden glibc/TEXTREL/RPATH/RUNPATH entry")

    segments = [line.split() for line in headers.splitlines() if line.strip().startswith("LOAD ")]
    if bits == 64:
        if not segments or any(int(s[-1], 16) < 16384 or (int(s[2], 16) - int(s[1], 16)) % 16384 for s in segments):
            raise SystemExit(f"{path}: load segments must be 16 KiB aligned")

    if ("GNU_RELRO" not in headers
            or "BIND_NOW" not in headers
            or not re.search(r"GNU_STACK\s+.*\sRW\s+0x", headers)
            or any("W" in s[-2] and "E" in s[-2] for s in segments)):
        raise SystemExit(f"{path}: expected full RELRO, BIND_NOW, NX stack, and W^X segments")

    comment = run_tool(["readelf", "-W", "-p", ".comment", str(path)])
    if "GCC:" not in comment:
        raise SystemExit(f"{path}: missing GCC .comment identification")

    nm_out = run_tool(["nm", "-D", "--defined-only", str(path)])
    defined_syms = set()
    for line in nm_out.splitlines():
        parts = line.split()
        if len(parts) >= 3 and parts[1] in {"T", "W", "D", "B", "R"}:
            defined_syms.add(parts[2])
    if defined_syms != ALLOWED_EXPORTS:
        raise SystemExit(f"{path}: symbol hygiene failure; got={sorted(defined_syms)} expected={sorted(ALLOWED_EXPORTS)}")

    print(
        f"{path}: GCC C23 {machine} ELF{bits} verified | deps={sorted(deps)} | "
        f"exports={len(defined_syms)} ({', '.join(sorted(defined_syms))}) | RELRO+BIND_NOW+NX OK"
    )
    return defined_syms


if __name__ == "__main__":
    root = Path(sys.argv[1])
    if root.is_file():
        check_library(root, "AArch64", 64)
    else:
        found = 0
        for abi, (machine, bits) in ABI_SPECS.items():
            so = root / abi / "libglassyass.so"
            if so.is_file():
                check_library(so, machine, bits)
                found += 1
        if found == 0:
            raise SystemExit(f"No libglassyass.so found under {root}")
