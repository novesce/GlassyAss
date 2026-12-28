#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Reject wrong-ABI and post-minSdk imports, including versioned and weak ones."""
import os
import re
import subprocess
import sys
from pathlib import Path

# readelf machine, class, NDK library directory (API 1 has no NDK stubs).
TARGETS = {
    "arm64-v8a": ("AArch64", 64, "aarch64-linux-android"),
    "armeabi-v7a": ("ARM", 32, "arm-linux-androideabi"),
    "armeabi": ("ARM", 32, None),
    "x86_64": ("Advanced Micro Devices X86-64", 64, "x86_64-linux-android"),
    "x86": ("Intel 80386", 32, "i686-linux-android"),
}


def run(*args):
    return subprocess.check_output(args, text=True, env=dict(os.environ, LC_ALL="C"))


def names(path, option):
    return {s.split()[0] for s in run("nm", "-D", "-P", option, path).splitlines() if s.strip()}


def check(variant, abi, path, sysroot):
    def require(condition, message):
        if not condition:
            raise SystemExit(f"{path}: {message}")

    modern = variant == "modern"
    require(variant in ("modern", "legacy") and abi in TARGETS, "unknown variant or ABI")
    machine, bits, triple = TARGETS[abi]
    require(triple if modern else abi != "armeabi-v7a", "wrong ABI set")
    elf = run("readelf", "-W", "-h", "-l", "-d", "-A", "-n", "-V", "--dyn-syms", path)
    require(re.search(rf"Machine:\s+{re.escape(machine)}\s*$", elf, re.M)
            and f"ELF{bits}" in elf and "little endian" in elf
            and re.search(r"Type:\s+DYN\b", elf), f"expected {abi} shared object")
    soname = "libglassyass.so" if modern else "libfast.so"
    require(f"Library soname: [{soname}]" in elf, "incorrect SONAME")
    require(not re.search(r"TEXTREL|RPATH|RUNPATH|\bTLS\b|RELR[SZ]*\b|GLIBC_|__tls_get_addr", elf),
            "unsupported loader feature")
    require("GNU_RELRO" in elf and "BIND_NOW" in elf and "(HASH)" in elf
            and re.search(r"^\s*GNU_STACK\s+.*\sRW\s+\S+\s*$", elf, re.M), "missing hardening or SysV hash")
    loads = [s.split() for s in elf.splitlines() if s.strip().startswith("LOAD ")]
    require(loads and all(int(s[-1], 16) >= 16384 and (int(s[2], 16) - int(s[1], 16)) % 16384 == 0
                          and "W E" not in " ".join(s) and "WE" not in s[-2] for s in loads),
            "expected 16 KiB aligned W^X loads")
    if machine == "ARM":
        tags = dict(re.findall(r"^\s+(Tag_\w+): (.+)$", elf, re.M))
        require("soft-float ABI" in elf and tags.get("Tag_CPU_arch") == ("v7" if modern else "v5TE")
                and tags.get("Tag_FP_arch") == ("VFPv3-D16" if modern else None)
                and "Tag_ABI_VFP_args" not in tags and "Tag_Advanced_SIMD_arch" not in tags,
                "unexpected ARM instruction set or calling convention")
    require(not re.search(r"x86-64-v[234]", elf), "non-baseline x86 ISA requirement")
    deps = set(re.findall(r"Shared library: \[(.*?)\]", elf))
    imports = names(path, "--undefined-only")
    if not modern:
        require(not deps and not imports and "(VERSYM)" not in elf, "API 1 must be freestanding")
        print(f"{abi} API 1 verified freestanding")
        return

    require(re.search(r"Android\s+.*description data: 1a 00 00 00\b", elf), "wrong API 26 CRT note")
    require(deps <= {"libc.so", "libm.so", "libjnigraphics.so", "libdl.so", "libandroid.so"},
            f"unexpected dependencies {sorted(deps)}")
    # An unversioned reference may bind to the default (@@) version only.
    exports = {}
    for dep in deps:
        stub = sysroot / "usr/lib" / triple / "26" / dep
        defined = names(stub, "--defined-only")
        exports[dep] = {s.replace("@@", "@") for s in defined}
        exports[dep].update(s.split("@@")[0] for s in defined if "@@" in s)
    missing = imports.difference(*exports.values())
    # --as-needed omits libdl when all probes are weak. Only permit the
    # optional loader entry points, and validate the actual ABI's API 26
    # default exports. Strong imports still require a DT_NEEDED provider.
    weak = set(re.findall(r"\bWEAK\s+DEFAULT\s+UND\s+(\S+)", elf))
    optional = missing & weak & {"dlopen", "dlsym", "dlclose"}
    if optional:
        loader = names(sysroot / "usr/lib" / triple / "26/libdl.so", "--defined-only")
        missing -= optional & {s.split("@@")[0] for s in loader}
    require(not missing, f"unavailable at API 26: {sorted(missing)}")
    # libc and libm both use LIBC. Verify the actual DT_VERNEED provider.
    provider = {}
    library = None
    for line in elf.splitlines():
        if match := re.search(r"File: (\S+)\s+Cnt:", line):
            library = match[1]
        if match := re.search(r"Name: (\S+)\s+Flags:.*Version: (\d+)", line):
            provider[match[2]] = (library, match[1])
    for symbol, index in re.findall(r"\bUND\s+(\S+@\S+)\s+\((\d+)\)", elf):
        library, version = provider.get(index, (None, None))
        require(symbol in exports.get(library, ()) and symbol.endswith(f"@{version}"),
                f"invalid symbol version for {symbol} in {library}")
    print(f"{abi} verified {len(imports)} imports against API 26")


if __name__ == "__main__":
    check(sys.argv[1], sys.argv[2], Path(sys.argv[3]), Path(sys.argv[4]))
