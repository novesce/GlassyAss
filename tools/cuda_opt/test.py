#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-only
"""Small, deterministic optimizer tests. All fixture telemetry is synthetic."""
import csv
import json
import os
from pathlib import Path
import random
import subprocess
import sys
import tempfile
import unittest

import ingest
import pacing
import startup
import tune


def changed(**changes):
    return tuple(changes.get(name, 0) for name in tune.AXES)


class TunerTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.tmp = Path(tmp.name)
        self.data = self.tmp / "rounds.csv"

    def test_startup(self):
        for i in (0, 1, 2, 3):
            log = ''.join(f"GlassyLoad: {name} {t} us\n" for name, t in
                          [('created', 500), ('home-glass', 700), ('arranged', 990), ('home-draw', i*1000)])
            (self.tmp / f"log{i}").write_text(log)
            (self.tmp / f"mem{i}").write_text(f"TOTAL PSS: {100+i} TOTAL RSS: 300")
        row = startup.measure(self.tmp)
        self.assertEqual((row['n'], row['draw_ms'], row['draw_p90_ms'], row['pss_kib']), (3, 2, 3, 102))
        for bad in (log + log, 'GlassyLoad: created 6500 us'):
            with self.assertRaises(ValueError):
                startup.sample(bad, 'TOTAL PSS: 124')

    def write(self, *rows):
        with self.data.open("w", newline="") as stream:
            writer = csv.writer(stream)
            writer.writerow(tune.FIELDS)
            writer.writerows(rows)

    def command(self, *args, fail=False):
        env = dict(os.environ, NVCC=str(self.tmp / "absent-nvcc"))
        result = subprocess.run([sys.executable, "-B", tune.HERE / "tune.py", "--out", self.tmp,
                                 *args], env=env, text=True, capture_output=True)
        self.assertEqual(result.returncode, 2 if fail else 0, result.stderr)
        if not fail:
            return json.loads((self.tmp / "summary.json").read_text())

    def test_candidate_coverage(self):
        plans = tune.candidates(1024, {})
        self.assertEqual(plans, tune.candidates(1024, {}))
        self.assertEqual(len({tune.features(k) for k in plans}), 1024)
        for k in plans:
            self.assertEqual(k, tune.decode(tune.config_id(k)))
            p = tune.params(k)
            self.assertLessEqual(p["ASTC_PERCENT"] + p["ETC2_PERCENT"], 100)
            self.assertEqual(p["RING_CAPACITY"] & (p["RING_CAPACITY"]-1), 0)
            self.assertEqual(p["PREFETCH_DISTANCE"] % 64, 0)
            self.assertNotIn("fast-math", tune.PROFILES[p["GCC_PROFILE"]])
        for i, x in enumerate(tune.AXES.values()):
            for j, y in enumerate(tune.AXES.values()):
                if i > j:
                    self.assertEqual(len({(k[i], k[j]) for k in plans}), len(x)*len(y))
        for bad in ("wrong-id", "v1-" + "9" * 15, "v1-" + "0" * 15):
            with self.assertRaises(ValueError):
                tune.decode(bad)

    def test_fallback_and_snapshot(self):
        summary = self.command()
        self.assertEqual(summary["backend"], "cpu")
        self.assertIsNone(summary["pareto_count"])
        self.assertIsNone(summary["best_estimate"])
        header = self.tmp / "tuned_params.h"
        self.assertEqual(header.read_bytes(), (tune.ROOT / "generated/tuned_params.h").read_bytes())
        self.command("--backend", "cuda", fail=True)
        self.command("--weights", "0,0,0,0,0", fail=True)
        self.command("--weights", "1,1,nan,1,0", fail=True)
        self.command("--weights", "1,1,-1,1,1", fail=True)
        self.command("--count", "4097", fail=True)

    def test_bad_telemetry(self):
        first = ["a", "test", "baseline", 5, 4, 3, 2, 1]
        for bad in (first, first[:-1], ["b", "test", "bogus", 5, 4, 3, 2, 1],
                    ["b", "test", "baseline", "", "", "", "", ""],
                    *[["b", "test", "baseline", x, 4, 3, 2, 1] for x in ("nan", "inf", 0, -3)]):
            self.write(first, bad)
            with self.assertRaises(ValueError):
                tune.read_csv(self.data)
        self.write(first, ["b", "other", *first[2:]])
        with self.assertRaises(ValueError):
            tune.read_csv(self.data)
        self.assertEqual(tune.read_csv(self.data, "other")[0], "other")

    def test_partial_and_repeated(self):
        self.write(["a", "test", "baseline", 4, 5, None, 8, 9],
                   ["b", "test", "baseline", 6, None, None, 10, 9])
        _, rows = tune.read_csv(self.data)
        medians, _ = tune.aggregate(rows)
        self.assertEqual(medians[tune.BASE], [5, None, None, 9, 9])
        args = ("--backend", "cpu", "--telemetry", self.data)
        self.assertIsNone(self.command(*args)["pareto_count"])
        summary = self.command(*args, "--weights", "1,0,0,0.5,0")
        self.assertEqual(summary["pareto_count"], 1024)
        with (self.tmp / "sweep.csv").open() as file:
            row = next(csv.DictReader(file))
        self.assertEqual(float(row["score"]), 9.5)
        self.assertEqual(row["search_p99_us"], "")

    def test_selection_and_trial(self):
        safe = tune.config_id(changed(PREFETCH_DISTANCE=2))
        unsafe = tune.config_id(changed(MIX=1, SEARCH_PRUNE_CUTOFF=1, SPRING_SUBSTEPS=2))
        rows = [[r, "test", config, v, v, v, v, v]
                for config, v in [("baseline", 9), (safe, 4), (unsafe, 1)] for r in (1, 2)]
        self.write(*rows)
        args = ("--backend", "cpu", "--telemetry", self.data)
        summary = self.command(*args, "--trial", unsafe)
        self.assertEqual(summary["best_estimate"], unsafe)
        self.assertEqual(summary["header_config"], safe)
        self.assertIn("#define GA_PREFETCH_DISTANCE 128", (self.tmp / "tuned_params.h").read_text())
        self.assertIn("#define GA_ETC2_PERCENT 100", (self.tmp / "trial.h").read_text())
        self.write(*(rows[:3] + rows[4:]))
        self.assertEqual(self.command(*args)["header_config"], "baseline")
        self.write(*[[r[0], "host-linux", *r[2:]] for r in rows])
        self.assertEqual(self.command(*args)["header_config"], "baseline")

    def test_surrogate(self):
        keys = [tune.BASE, changed(ALIGNMENT=1), changed(ALIGNMENT=1, SOA_WIDTH=1)]
        medians = {keys[0]: [1]*5, keys[1]: [8]*5}
        values, scores, front = tune.evaluate(keys, medians, [1, 2, 3, 4, 5], None)
        # Unit ridge on one binary variable gives slope log(8)/3,
        # intercept log(8)/3. Unseen SoA effect remains zero.
        self.assertAlmostEqual(values[2][0], 4)
        self.assertAlmostEqual(scores[2], 60)
        self.assertEqual(front, [True, False, False])

    def test_presentation(self):
        raw = ("16666666\n0 0 0\n10 40 11\n1000 4000 1100\n"
               "1001 9223372036854775807 1101\n1002 7000 1200\n"
               "100001002 100007000 1201\n100001003 100012000 1202\n")
        self.assertEqual(pacing.intervals(raw), (16666666, [3960, 5000], 1))
        with self.assertRaises(ValueError):
            pacing.intervals("16666666\n0 0 0")
        (self.tmp / "sw1").write_text(raw)
        (self.tmp / "memory").write_text("TOTAL PSS: 125  TOTAL RSS: 512")
        run = pacing.measure(self.tmp)
        self.assertEqual((run["p99_ms"], run["pss_kib"], run["rss_kib"]), (.005, 125, 512))

    def test_front(self):
        points = [(2, 4), (4, 2), (2, 4), (2, 5), (3, 3), (8, 8)]
        self.assertEqual(tune.cpu_front(points), [True, True, True, False, True, False])

    def test_capture(self):
        stats = self.tmp / "frames"
        stats.write_text("---PROFILEDATA---\nFlags,IntendedVsync,Other,FrameCompleted,\n"
                         "0,1,0,2500001,\n1,1,0,100000001,\n0,1,0,9223372036854775807,\n"
                         "0,10,0,5,\n---PROFILEDATA---\n")
        mem = self.tmp / "meminfo"
        mem.write_text("TOTAL PSS: 36,864    TOTAL RSS: 100000\n")
        self.assertEqual(ingest.pss_mb("  TOTAL    2048  1024\n"), 2)
        with self.assertRaises(ValueError):
            ingest.pss_mb("TOTAL RSS: 42")
        search = self.tmp / "queries"
        search.write_text("\n".join(map(str, range(1, 101))))
        cmd = [sys.executable, "-B", tune.HERE / "ingest.py", self.data, "--device", "test",
               "--round", "one", "--framestats", stats, "--meminfo", mem, "--search-us", search]
        subprocess.run(cmd, check=True)
        self.assertNotEqual(subprocess.run(cmd, capture_output=True).returncode, 0)
        self.assertEqual(tune.read_csv(self.data)[1][tune.BASE], [[2.5, 99, None, 36, None]])

    @unittest.skipUnless(os.environ.get("TEST_CUDA") == "1", "opt in with TEST_CUDA=1")
    def test_gpu(self):
        from cuda import CUDA
        rng = random.Random(71)
        keys = tune.candidates(1031, {})
        medians = {k: [rng.randrange(1, 100) for _ in tune.METRICS] for k in keys[:52]}
        with CUDA(self.tmp) as gpu:
            for weights in ([1, 1, 1, 1, 1], [0, 0, 1, 0, 0]):
                self.assertEqual(tune.evaluate(keys, medians, weights, gpu),
                                 tune.evaluate(keys, medians, weights, None))
            for n in (1, 7, 8, 31, 32, 33, 257):
                rows = [(rng.randrange(5), rng.randrange(5)) for _ in range(n)]
                self.assertEqual(gpu.front(rows), tune.cpu_front(rows))


if __name__ == "__main__":
    unittest.main()
