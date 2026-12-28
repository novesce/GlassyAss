# SPDX-License-Identifier: GPL-3.0-only
"""Check each GCC-built Android library and its JNI interface before signing."""
import os
import re
import subprocess
import sys
from pathlib import Path


def elf(path, *options):
    return subprocess.check_output(
        ["readelf", "-W", *options, path], text=True, env=dict(os.environ, LC_ALL="C")
    )


def check_armv7(path, headers):
    tags = dict(re.findall(r"^\s+(Tag_\w+): (.+)$", headers, re.M))
    if ("Version5 EABI, soft-float ABI" not in headers
            or tags.get("Tag_CPU_arch") != "v7"
            or tags.get("Tag_CPU_arch_profile") != "Application"
            or tags.get("Tag_FP_arch") != "VFPv3-D16"
            or tags.get("Tag_ABI_enum_size") != "int"
            or "Tag_ABI_VFP_args" in tags or "Tag_Advanced_SIMD_arch" in tags):
        raise SystemExit(f"{path}: expected ARMv7-A softfp, VFPv3-D16 without NEON and 32-bit enums")


def check(path, machine, bits):
    headers = elf(path, "-h", "-l", "-d", "-r", "-A", "-n")
    if not re.search(r"Machine:\s+" + re.escape(machine) + r"\s*$", headers, re.M):
        raise SystemExit(f"{path}: incorrect CPU")
    if (not re.search(rf"Class:\s+ELF{bits}\b", headers) or "little endian" not in headers
            or not re.search(r"Type:\s+DYN\b", headers) or "Library soname: [libglassyass.so]" not in headers):
        raise SystemExit(f"{path}: expected an ELF{bits} Android shared library")
    if machine == "ARM":
        check_armv7(path, headers)
    # The first word of the Android CRT note is the minimum API, little endian.
    if not re.search(r"Android\s+.*description data: 1a 00 00 00\b", headers):
        raise SystemExit(f"{path}: missing Android API 26 CRT note")
    deps = set(re.findall(r"Shared library: \[(.+?)\]", headers))
    if deps - {"libdl.so"} != {"libc.so", "libm.so", "libjnigraphics.so"}:
        raise SystemExit(f"{path}: unexpected dependencies {deps}")
    if re.search(r"\bTLS\b|TLSDESC|__tls_get_addr|GLIBC_|TEXTREL|RELR[SZ]*\b|RPATH|RUNPATH", headers):
        raise SystemExit(f"{path}: unsupported relocation or runtime for Android API 26")
    segments = [line.split() for line in headers.splitlines() if line.strip().startswith("LOAD ")]
    if not segments or any(int(s[-1], 16) < 16384 or (int(s[2], 16) - int(s[1], 16)) % 16384
                           for s in segments):
        raise SystemExit(f"{path}: unaligned load segment")
    if ("GNU_RELRO" not in headers or "BIND_NOW" not in headers
            or not re.search(r"^\s*GNU_STACK\s+.*\sRW\s+(?:0|0x[0-9a-f]+)\s*$", headers, re.M)
            or any("W" in s[-2] and "E" in s[-2] for s in segments)):
        raise SystemExit(f"{path}: expected full RELRO, non-executable stack and separate W/X segments")
    if "GCC:" not in elf(path, "-p", ".comment"):
        raise SystemExit(f"{path}: missing GCC identification")
    symbols = elf(path, "--dyn-syms")
    names = set(re.findall(r"\bFUNC\s+GLOBAL\s+DEFAULT\s+\d+\s+(Java_org_glassyass_launcher_\w+)$",
                           symbols, re.M))
    exports = set(re.findall(r"\b(?:GLOBAL|WEAK)\s+\w+\s+(?!UND\b)\S+\s+(\S+)", symbols))
    # The VM calls both library hooks outside the javac-generated interface.
    expected = names | {"JNI_OnLoad", "JNI_OnUnload"}
    if exports != expected:
        raise SystemExit(f"{path}: JNI exports differ by {exports ^ expected}")
    if not names or "__stack_chk_fail" not in symbols or "__stack_chk_guard" not in symbols:
        raise SystemExit(f"{path}: expected JNI exports and stack protection")
    print(f"{path}: GCC, {len(names)} JNI exports, Android dependencies, hardening and 16 KiB alignment verified")
    return names


root = Path(sys.argv[1])
arm64 = check(root / "arm64-v8a/libglassyass.so", "AArch64", 64)
for abi, machine, bits in (("armeabi-v7a", "ARM", 32), ("x86", "Intel 80386", 32),
                           ("x86_64", "Advanced Micro Devices X86-64", 64)):
    names = check(root / abi / "libglassyass.so", machine, bits)
    if arm64 != names:
        raise SystemExit(f"{abi}: JNI exports differ from arm64-v8a: {arm64 ^ names}")
if len(sys.argv) > 2:
    declared = set()
    for header in Path(sys.argv[2]).glob("org_glassyass_launcher_*.h"):
        declared.update(re.findall(r"JNICALL\s+(Java_org_glassyass_launcher_\w+)", header.read_text()))
    if arm64 != declared:
        raise SystemExit(f"Java/JNI mismatch: missing {declared - arm64}, stale {arm64 - declared}")
