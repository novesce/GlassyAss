# SPDX-License-Identifier: GPL-3.0-only
"""Plan one build per pushed commit, including both sides of a merge."""

import json
import os
import re
import subprocess
from pathlib import Path


def commit(value):
    if not re.fullmatch(r"[0-9a-f]{40}", value):
        raise ValueError("Invalid commit ID")
    return value


def revisions(event, head):
    head = commit(head)
    if "before" not in event:
        return [head]  # Manual run

    before = commit(event["before"])
    pushed = [commit(item["id"]) for item in event.get("commits", [])]
    # A new branch has no previous tip. A force push may orphan its old
    # tip before checkout. The push payload is capped at 2,048 commits.
    if before != "0" * 40 and subprocess.run(
        ["git", "cat-file", "-e", before + "^{commit}"], stderr=subprocess.DEVNULL
    ).returncode == 0:
        rev_range = before + ".." + head
    elif pushed and len(pushed) < 2048 and head in pushed:
        return list(dict.fromkeys(pushed))
    elif "commits" in event and not pushed:
        return [head]  # Existing commit given another ref, or a rewind
    else:
        # No reliable lower bound. Prefer rebuilding ancestors to dropping
        # part of a large initial push.
        rev_range = head
    history = subprocess.check_output(
        ["git", "rev-list", "--reverse", "--topo-order", rev_range], text=True
    )
    return [commit(line) for line in history.splitlines()] or [head]


def matrix(shas):
    # Small pushes get one artifact/job per revision. Larger pushes amortize
    # toolchain setup and stay below the Actions limit of 256 matrix jobs.
    width = (len(shas) + 31) // 32
    rows = []
    for start in range(0, len(shas), width):
        group = shas[start : start + width]
        name = group[0] if len(group) == 1 else f"batch-{len(rows) + 1}-{group[0][:12]}"
        rows.append({"name": name, "revisions": " ".join(group)})
    return {"include": rows}


if __name__ == "__main__":
    event = json.loads(Path(os.environ["GITHUB_EVENT_PATH"]).read_text())
    plan = matrix(revisions(event, os.environ["GITHUB_SHA"]))
    with open(os.environ["GITHUB_OUTPUT"], "a") as output:
        print("matrix=" + json.dumps(plan, separators=(",", ":")), file=output)
