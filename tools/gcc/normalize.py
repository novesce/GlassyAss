#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Normalize unsigned APK entries before zipalign. Preserve compression choices."""
import os
import sys
from datetime import datetime, timezone
from pathlib import Path
from zipfile import ZipFile, ZipInfo


def normalize(path):
    epoch = max(int(os.environ.get("SOURCE_DATE_EPOCH", 315532800)), 315532800)
    stamp = datetime.fromtimestamp(epoch, timezone.utc).timetuple()[:6]
    tmp = path.with_suffix(".normalized.zip")
    try:
        with ZipFile(path) as source, ZipFile(tmp, "w") as dest:
            entries = source.infolist()
            if len(entries) != len(set(source.namelist())):
                raise ValueError("Duplicate ZIP entry")
            for entry in sorted(entries, key=lambda e: e.filename):
                info = ZipInfo(entry.filename, stamp)
                info.external_attr = (0o40755 if entry.is_dir() else 0o100644) << 16
                dest.writestr(info, source.read(entry), compress_type=entry.compress_type)
        tmp.replace(path)
    finally:
        tmp.unlink(missing_ok=True)


if __name__ == "__main__":
    normalize(Path(sys.argv[1]))
