#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Source audit. Preserve the pinned manifest and native entry points even as more are added."""
from pathlib import Path
import re
import subprocess
import sys
from xml.etree import ElementTree as ET

sys.dont_write_bytecode = True
from verify import ROOT, BASE, original

ANDROID = "{http://schemas.android.com/apk/res/android}"


def manifest(data):
    root = ET.fromstring(data)
    # Ignore formatting, attribute order and comments, but keep filter/component order.
    def tree(node):
        return node.tag, sorted(node.attrib.items()), [tree(child) for child in node]
    return tree(root)


def bindings(path, data):
    # Current static methods use simple argument types with an optional [].
    # Retain the type sequence; spelling of argument names is irrelevant.
    source = re.sub(r"/\*.*?\*/", "", data.decode(), flags=re.S)
    source = re.sub(r"//.*", "", source)
    package = re.search(r"(?m)^package\s+([\w.]+);", source).group(1)
    for result, method, args in re.findall(
            r"\bstatic\s+native\s+([\w.\[\]]+)\s+(\w+)\s*\(([^)]*)\)\s*;", source):
        types = ",".join(s.split()[-2] for s in args.split(",") if s.strip())
        yield f"{package}.{Path(path).stem}.{method}({types})->{result}"


def main():
    errors = []
    config = ROOT / "tools/gcc/android.sh"
    script = config.read_text() if config.exists() else ""
    for variant, prefix in (("modern", ""), ("legacy", "legacy/")):
        path = prefix + "AndroidManifest.xml"
        baseline = original(path)
        if manifest(baseline) != manifest((ROOT / path).read_bytes()):
            errors.append(f"{path} changed relative to {BASE[:7]}")
        xml = ET.fromstring(baseline)
        sdk = xml.find("uses-sdk")
        minimum = sdk.get(ANDROID + "minSdkVersion")
        target = sdk.get(ANDROID + "targetSdkVersion")
        path = prefix + "build.sh"
        old, current = original(path).decode(), (ROOT / path).read_text()
        jars = r"platforms/android-(\d+)/android.jar"
        compile_sdk = re.search(jars, old)[1]
        if re.findall(jars, current) != re.findall(jars, old):
            errors.append(f"{path} platform jar defaults changed")
        if variant == "modern":
            abis = re.search(r"(?m)^abis=\(([^)]+)\)", old)[1].split()
        else:
            abis = re.findall(r"(?m)^build_abi (\S+)", old)
        if script and variant + "_abis[@]" in current:
            actual = re.search(rf"(?m)^{variant}_abis=\(([^)]+)\)", script)
            found = actual[1].split() if actual else []
        elif variant == "modern":
            actual = re.search(r"(?m)^abis=\(([^)]+)\)", current)
            found = actual[1].split() if actual else []
        else:
            found = re.findall(r"(?m)^build_abi (\S+)", current)
        if sorted(found) != sorted(abis):
            errors.append(f"{variant} ABI declarations changed to {found}")
        print(f"{xml.get('package')} baseline min={minimum} target={target} platform={compile_sdk} "
              f"ABIs={','.join(abis)}")
    files = subprocess.check_output(["git", "ls-tree", "-r", "--name-only", BASE, "--",
                                     "src", "legacy/src", "legacy/modern"], cwd=ROOT, text=True)
    before, now = set(), set()
    for path in files.splitlines():
        if path.endswith(".java"):
            before.update(bindings(path, original(path)))
            if (ROOT / path).is_file():
                now.update(bindings(path, (ROOT / path).read_bytes()))
    if len(before) != 129:
        errors.append(f"Incomplete baseline parser ({len(before)} of 129)")
    errors.extend("Missing binding " + name for name in sorted(before - now))
    print(f"{len(before & now)}/{len(before)} original static native declarations retained")
    if errors:
        raise SystemExit("\n".join(errors))
    print("PASS source contracts")


if __name__ == "__main__":
    main()
