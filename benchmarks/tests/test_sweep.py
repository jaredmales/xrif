"""Exercise summary statistics, paired runs and failure handling without local data."""

import csv
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import plot
import sweep

RUNNER = sys.argv.pop(1)


class SweepTest(unittest.TestCase):
    def test_default_predictor(self):
        cases = list(sweep.expand({"inputs": {"a": {}}, "cases": [{}, {"codec": "rice"}]}))
        self.assertEqual([(c["difference"], c["reorder"]) for _, c in cases],
                         [("mean", "bitpack"), ("none", "none")])

    def test_presets(self):
        for name, count in (("smoke", 20), ("rice", 9), ("jxl", 21), ("mean", 36),
                            ("mean-optimization", 72), ("auto", 39), ("bitpack", 69), ("cameras", 195)):
            cases = list(sweep.expand(sweep.preset(name, Path("."))))
            self.assertEqual(len(cases), count)
            if name in ("auto", "bitpack", "cameras"):
                hc = [(cube, case["difference"], case["reorder"], case["workers"])
                      for cube, case in cases if case.get("codec") == "lz4hc"]
                self.assertCountEqual(hc, [(cube, "auto", "bitpack", w) for cube in sweep.CAMERAS for w in (1, 4)])
        with self.assertRaises(ValueError):
            list(sweep.expand({"inputs": {"a": {}}, "cases": [{}, {"codec": "lz4"}]}))

    def test_bitpack_comparison(self):
        auto = list(sweep.expand(sweep.preset("auto", Path("."))))
        cases = list(sweep.expand(sweep.preset("bitpack", Path("."))))
        self.assertEqual([case for case in cases if case in auto], auto)
        extras = [(name, opts.get("codec"), opts.get("difference"), opts.get("reorder"), opts["workers"])
                  for name, opts in cases if (name, opts) not in auto and opts["backend"] == "xrif"]
        self.assertCountEqual(extras, [(name, codec, "mean-100", "bitpack", w)
                                       for name in sweep.CAMERAS for codec in ("lz4", "zstd", "zlib-adaptive", "hybrid") for w in (1, 4)])
        self.assertCountEqual([(name, opts["workers"]) for name, opts in cases if opts["backend"] == "jxl"],
                              [(name, w) for name in sweep.CAMERAS for w in (1, 4)])

    def test_mean_optimization(self):
        matrix = sweep.preset("mean-optimization", Path("."))
        cases = [(name, opts) for name, opts in sweep.expand(matrix) if opts["difference"] in sweep.MEAN]
        self.assertEqual(len(cases), 48)
        lengths = {}
        for name, opts in cases:
            sweep.check_payload(lengths, name, opts, dict(difference=opts["difference"], payload_bytes="123"))
        self.assertEqual(len(lengths), 6)
        with self.assertRaises(ValueError):
            sweep.check_payload(lengths, name, opts, dict(difference="mean", payload_bytes="124"))

    def test_sampled_mean(self):
        matrix = {"inputs": {"data": {}}, "cases": [{"difference": ["mean", "mean-64", "mean-100", "mean-17"],
                                                       "workers": [1, 4]}]}
        lengths = {}
        for name, opts in sweep.expand(matrix):
            self.assertEqual(opts["reorder"], "bitpack")
            method = opts["difference"]
            size = {"mean": "123", "mean-64": "125", "mean-100": "123", "mean-17": "128"}[method]
            sweep.check_payload(lengths, name, opts, dict(difference=method, payload_bytes=size))
        self.assertEqual(len(lengths), 3)
        with self.assertRaises(ValueError):
            sweep.check_payload(lengths, name, opts, dict(difference=method, payload_bytes="124"))

    def test_jxl(self):
        matrix = sweep.preset("jxl", Path("."))
        workers = [(name, case["workers"]) for name, case in sweep.expand(matrix) if case["backend"] == "jxl"]
        self.assertCountEqual(workers, [(name, w) for name in sweep.CAMERAS for w in (1, 4)])
        if "jxl=" in subprocess.check_output([RUNNER, "--list"], text=True):
            options = dict(backend="jxl", input="synthetic", workers=1, repeat=2, warmup=1)
            result = subprocess.check_output([RUNNER, "--backend", "jxl", "--repeat", "2"], text=True)
            rows = sweep.validate(result, options)
            with self.assertRaises(ValueError):
                sweep.validate_rows([dict(r, level="7") for r in rows], options)

    def test_statistics(self):
        rows = [dict(raw_bytes="1048576", payload_bytes="262144", encode_ns=str(a), decode_ns=str(b))
                for a, b in [(1, 10), (2, 3), (3, 1), (4, 8)]]
        summary = sweep.summarize(rows)
        self.assertEqual(summary["payload_fraction"], .25)
        self.assertEqual(summary["encode_iqr_ns"], 1.5)
        self.assertEqual(summary["encode_mib_s"], 4e8)
        self.assertEqual(summary["roundtrip_median_ns"], 8)
        self.assertEqual(sweep.summarize(rows[:1])["decode_iqr_ns"], 0)

    def test_rice_table(self):
        samples = [dict(codec="rice", backend="xrif", difference="none", reorder="none", workers_observed="4",
                        input_fnv1a64="0123456789abcdef", raw_bytes="400", payload_bytes="205",
                        encode_ns=str(i), decode_ns=str(20 - i)) for i in range(1, 7)]
        row = plot.measurement("example", samples, False)
        self.assertEqual(row["codec"], "xrif-rice")
        self.assertEqual(row["median_encode_ns"], 3.5)
        self.assertEqual(row["median_decode_ns"], 16.5)
        self.assertEqual(row["decode_6_ns"], "14")
        stock = [dict(r, backend="rice", difference="adjacent", workers_observed="1", payload_bytes="200")
                 for r in samples]
        self.assertEqual(plot.measurement("example", stock, False)["codec"], "stock-rice")
        payloads = {}
        sweep.check_payload(payloads, "example", {"backend": "rice"}, stock[0])
        case = {"backend": "xrif", "codec": "rice"}
        sweep.check_payload(payloads, "example", case, samples[0])
        with self.assertRaises(ValueError):
            sweep.check_payload(payloads, "example", case, dict(samples[0], workers_observed="1", payload_bytes="206"))

    def test_validation(self):
        case = next(sweep.expand({"inputs": {"a": {}}, "cases": [{}]}))[1]
        result = subprocess.check_output([RUNNER, "--repeat", "2"], text=True)
        rows = sweep.validate(result, dict(case, warmup=1, repeat=2))
        for key, value in (("verified", "0"), ("workers_observed", "2"), ("raw_bytes", "1"),
                           ("encode_ns", "0"), ("iteration", "1"), ("payload_bytes", "0")):
            with self.subTest(key=key), self.assertRaises(ValueError):
                sweep.validate_rows([rows[0], dict(rows[1], **{key: value})], dict(case, warmup=1, repeat=2))
        old = sweep.summarize(rows)
        new = dict(old, encode_median_ns=old["encode_median_ns"] / 2)
        self.assertEqual(sweep.compare(old, new)["encode_relative_time"], .5)
        for field in ("codec_version", "input_fnv1a64", "timing_mode", "difference", "workers_requested"):
            with self.subTest(field=field), self.assertRaises(ValueError):
                sweep.compare(old, dict(new, **{field: "changed"}))

    def test_pair(self):
        with tempfile.TemporaryDirectory() as tmp:
            matrix = Path(tmp) / "cases.json"
            out = Path(tmp) / "results"
            args = [sys.executable, "-B", str(sweep.ROOT / "sweep.py"), "--runner", RUNNER,
                    "--against", RUNNER, "--out", str(out), "--matrix", str(matrix), "--repeat", "2"]
            spec = {"inputs": {"a": {}}, "cases": [{"codec": ["lz4hc", "unknown"]}]}
            matrix.write_text(json.dumps(spec))
            self.assertNotEqual(subprocess.run(args, capture_output=True).returncode, 0)
            self.assertFalse(out.exists())
            spec["cases"][0]["codec"][1] = "fastlz"
            matrix.write_text(json.dumps(spec))
            subprocess.run(args, check=True)
            meta = json.loads((out / "run.json").read_text())
            self.assertEqual([entry["build"] for entry in meta["runs"]],
                             ["baseline", "candidate", "candidate", "baseline"])
            for file, count in (("samples", 8), ("summary", 4), ("comparison", 2)):
                with (out / (file + ".csv")).open() as stream:
                    self.assertEqual(len(list(csv.DictReader(stream))), count)


if __name__ == "__main__":
    unittest.main()
