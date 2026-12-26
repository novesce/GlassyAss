#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Negative controls for both gates. All PNGs here are synthetic."""
import contextlib
import io
from pathlib import Path
import sys
import tempfile
import unittest

sys.dont_write_bytecode = True
from PIL import Image
from frames import check, measure
from verify import ROOT, compare


class GateTests(unittest.TestCase):
    def setUp(self):
        scratch = ROOT / "build/agent0"
        scratch.mkdir(parents=True, exist_ok=True)
        tmp = tempfile.TemporaryDirectory(dir=scratch)
        self.addCleanup(tmp.cleanup)
        self.left, self.right = Path(tmp.name) / "before", Path(tmp.name) / "after"
        self.left.mkdir()
        self.right.mkdir()
        self.a, self.b = self.left / "home.png", self.right / "home.png"
        self.image = Image.new("RGBA", (17, 133), (5, 7, 9, 255))
        self.image.save(self.a)
        self.image.save(self.b)
        output = contextlib.redirect_stdout(io.StringIO())
        output.__enter__()
        self.addCleanup(output.__exit__, None, None, None)

    def test_edge_and_threshold(self):
        self.assertTrue(check(self.left, self.right))
        self.image.putpixel((16, 132), (6, 7, 9, 255))
        self.image.save(self.b)
        count, worst, mean, ssim = measure(self.a, self.b)
        self.assertEqual((count, worst), (1, 1))
        self.assertAlmostEqual(mean, 1 / (17*133*4))
        self.assertLess(ssim, 1)
        self.assertFalse(check(self.left, self.right))
        self.assertFalse(check(self.a, self.b, 1, 1))
        self.assertTrue(check(self.a, self.b, 1, .99))

    def test_alpha(self):
        self.image.putpixel((0, 0), (5, 7, 9, 0))
        self.image.save(self.b)
        self.assertFalse(check(self.a, self.b))
        self.assertEqual(measure(self.a, self.b)[1], 255)

    def test_missing_extra_size_corrupt_empty(self):
        self.image.save(self.left / "extra.png")
        self.assertFalse(check(self.left, self.right))
        self.assertFalse(check(self.right, self.left))
        self.image.crop((0, 0, 16, 133)).save(self.b)
        self.assertFalse(check(self.a, self.b))
        self.b.write_bytes(b"corrupt")
        self.assertFalse(check(self.a, self.b))
        self.b.unlink()
        with self.assertRaises(ValueError):
            check(self.left, self.right)

    def test_vectors(self):
        sample = "order = 1 3 2\nease ~ 0.5\n"
        compare(sample, sample.replace("0.5", "0.5000009"))
        for bad in ("order = 1 3 2", sample.replace("3 2", "2 3"), sample.replace("=", "~"),
                    sample.replace(".5", ".500002"), sample + "extra = 1", sample + sample,
                    sample.replace("0.5", "nan"), ""):
            with self.assertRaises((ValueError, SystemExit)):
                compare(sample, bad)


if __name__ == "__main__":
    unittest.main()
