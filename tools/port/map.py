#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Join two candidate scans to reviewed GNU23 helpers and their production references."""
import argparse
from collections import Counter, defaultdict, deque
import csv
from pathlib import Path
import re


def read(path):
    with path.open(newline="") as src:
        return list(csv.DictReader(src, delimiter="\t", quoting=csv.QUOTE_NONE))


def key(row):
    return tuple(row[k] for k in ("file", "method", "inputs", "java"))


def definitions(path):
    # Both forms come from Extract. Ignore only formatting and parameter names.
    for found in re.finditer(r"^GA_PORT_INLINE (\w+) (\w+)\(([^)]*)\)\s*\{([^}]*)\}", path.read_text(), re.M):
        result, name, args, body = found.groups()
        params = [part.split() for part in args.split(",") if part.strip() not in ("", "void")]
        names = {param: f"p{i}" for i, (_, param) in enumerate(params)}
        body = re.sub(r"\b\w+\b", lambda m: names.get(m[0], m[0]), body)
        yield name, (result, tuple(t for t, _ in params), "".join(body.split())), found[0]


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    for arg in ("before", "after", "bindings", "output"):
        cli.add_argument(arg, type=Path)
    args = cli.parse_args()
    old = read(args.before / "kernels.tsv")
    remaining = defaultdict(deque)
    for row in read(args.after / "kernels.tsv"):
        remaining[key(row)].append(row["kernel"])
    bound = {}
    for row in read(args.bindings):
        uid = row["kernel"]
        if uid in bound:
            raise ValueError(f"duplicate binding {uid}")
        bound[uid] = row["function"]
    kernels = {k: (body, text) for k, body, text in definitions(args.before / "include/candidates.h")}
    if set(kernels) != {r["kernel"] for r in old} or len(kernels) != len(old) or bound.keys() - kernels.keys():
        raise ValueError("inconsistent kernel IDs")
    headers = {Path("native/ported.h"), Path("legacy/native/legacy_kernels.h")}
    shipped = {k: body for path in headers for k, body, _ in definitions(path)}
    calls = defaultdict(list)
    for directory in ("native", "legacy/native"):
        for path in sorted(Path(directory).rglob("*")):
            if path in headers or path.suffix not in (".c", ".h"):
                continue
            for number, line in enumerate(path.read_text().splitlines(), 1):
                for name in re.findall(r"\b(port_\w+)\s*\(", line):
                    calls[name].append(f"{path}:{number}")
    for uid, name in bound.items():
        if not calls[name] or shipped.get(name) != kernels[uid][0]:
            raise ValueError(f"{uid} does not match a referenced production helper {name}")

    # Match identical source occurrences one-to-one, reserving matches for
    # unbound entries first. A match alone cannot establish a runtime path.
    for row in sorted(old, key=lambda r: r["kernel"] in bound):
        uid = row["kernel"]
        fn = bound.get(uid, "")
        matches = remaining[key(row)]
        row["generated_gnu23"] = kernels[uid][1]
        row["integrated_function"] = fn
        row["production_references"] = " ".join(calls[fn])
        row["java_match_after"] = matches.popleft() if matches else ""
    with args.output.open("w", newline="") as dst:
        writer = csv.DictWriter(dst, fieldnames=list(old[0]), delimiter="\t", lineterminator="\n")
        writer.writeheader()
        writer.writerows(old)
    print(len(old), "mapped,", len(bound), "bindings,", len(set(bound.values())), "distinct helpers")
    print(Counter((bool(r["integrated_function"]), bool(r["java_match_after"])) for r in old))


if __name__ == "__main__":
    main()
