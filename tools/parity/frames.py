#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Fail closed on mismatched PNG pairs or frame trees. No masks, resizing or alignment."""
import argparse
from pathlib import Path
import sys

import numpy as np
from PIL import Image


def block_ssim(a, b):
    """Area-weighted sum of 8x8 population SSIM, including partial edge blocks."""
    rows, columns = (np.arange(0, n, 8) for n in a.shape)
    counts = np.minimum(8, a.shape[0] - rows)[:, None] * np.minimum(8, a.shape[1] - columns)

    def mean(pixels):
        return np.add.reduceat(np.add.reduceat(pixels, rows, axis=0), columns, axis=1) / counts

    x, y = mean(a), mean(b)
    variance = mean(a*a) - x*x + mean(b*b) - y*y
    covariance = mean(a*b) - x*y
    c1, c2 = (0.01 * 255)**2, (0.03 * 255)**2
    ssim = (2*x*y + c1) * (2*covariance + c2) / ((x*x + y*y + c1) * (variance + c2))
    return float((np.clip(ssim, -1, 1) * counts).sum())


def measure(before, after):
    with Image.open(before, formats=["PNG"]) as original, Image.open(after, formats=["PNG"]) as result:
        if original.size != result.size:
            raise ValueError(f"size changed from {original.size} to {result.size}")
        if original.is_animated or result.is_animated:
            raise ValueError("extract individual lossless frames first")
        width, height = original.size
        left, right = original.convert("RGBA"), result.convert("RGBA")
    changed = total = worst = 0
    similarity = 0.
    # Limit scratch space and avoid threaded BLAS even for full-size captures.
    for y in range(0, height, 128):
        box = (0, y, width, min(y + 128, height))
        a, b = (np.asarray(im.crop(box), dtype=np.int16) for im in (left, right))
        delta = np.abs(a - b)
        count = int(np.count_nonzero(delta.max(axis=2)))
        if count:
            changed += count
            total += int(delta.sum())
            worst = max(worst, int(delta.max()))
            similarity += block_ssim(*(p[:,:,0]*.299 + p[:,:,1]*.587 + p[:,:,2]*.114 for p in (a, b)))
        else:
            similarity += a.shape[0] * width
    pixels = width * height
    return changed, worst, total / (4 * pixels), similarity / pixels


def files(root):
    return {p.relative_to(root): p for p in root.rglob("*") if p.is_file() and p.suffix.lower() == ".png"}


def check(before, after, max_delta=0, min_ssim=1.):
    if before.is_dir() and after.is_dir():
        a, b = files(before), files(after)
    elif before.is_file() and after.is_file():
        a, b = {before.name: before}, {before.name: after}
    else:
        raise ValueError("expected two PNG files or two directories")
    if not a or not b:
        raise ValueError("empty PNG collection")
    ok = True
    for key in sorted(a.keys() | b.keys()):
        if key not in a or key not in b:
            print(f"FAIL {key} missing {'reference' if key not in a else 'candidate'}")
            ok = False
            continue
        try:
            changed, worst, mean, ssim = measure(a[key], b[key])
        except (OSError, ValueError) as error:
            print(f"FAIL {key} {error}")
            ok = False
            continue
        passed = worst <= max_delta and ssim >= min_ssim
        ok &= passed
        print(f"{'PASS' if passed else 'FAIL'} {key} changed={changed} max={worst} "
              f"mean={mean:.9g} ssim={ssim:.12g}")
    return ok


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path)
    parser.add_argument("after", type=Path)
    parser.add_argument("--max-delta", type=int, default=0, help="absolute RGBA channel limit (default 0)")
    parser.add_argument("--min-ssim", type=float, default=1., help="minimum luma SSIM (default 1)")
    args = parser.parse_args()
    if not 0 <= args.max_delta <= 255 or not 0 <= args.min_ssim <= 1:
        parser.error("expected delta 0..255 and SSIM 0..1")
    try:
        return 0 if check(**vars(args)) else 1
    except (ValueError, OSError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    sys.exit(main())
