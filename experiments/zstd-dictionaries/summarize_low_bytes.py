"""Compute paired changes relative to ordinary compression of the same recording."""

import csv
import sys
from pathlib import Path
from statistics import median, quantiles


def read(path):
    with path.open() as stream:
        return list(csv.DictReader(stream))


def summarize(path):
    camera, level, images, *fixed = path.stem.split("_")
    rows = read(path)
    if sweep:
        assert (camera, images) == ("camwfs", "512")
        expected = baseline[camera, "-1", images]
        rounds = 12 if int(level) <= 6 else 6 if int(level) <= 16 else 4
    else:
        expected = baseline[camera, level, images]
        rounds = 24 if camera == "camwfs" else 6
    groups = int(expected["records"])
    plane = int(expected["raw"]) // (2 * groups)
    prefixes = {"ordinary": 0, "plane": plane}
    if not sweep and plane > 131072 and plane % 131072:
        prefixes["aligned"] = plane // 131072 * 131072
    assert len(rows) == (rounds + 1) * len(prefixes)
    plain = [row for row in rows if row["mode"] == "ordinary"][1:]
    payload = int(plain[0]["compressed"])
    if not fixed and (camera, level, images) in baseline:
        assert payload == int(baseline[camera, level, images]["payload"])
    for mode, prefix in prefixes.items():
        samples = [row for row in rows if row["mode"] == mode]
        assert [int(r["pair"]) for r in samples] == list(range(rounds + 1))
        assert all(int(r["prefix"]) == prefix and r["raw"] == expected["raw"] for r in samples)
        size, = {int(r["compressed"]) for r in samples}
        if mode == "ordinary":
            assert size == payload
        samples = samples[1:]
        result = dict(cube=camera, level=level, images=images, records=groups, splitter="off" if fixed else "auto", mode=mode,
                      pairs=rounds, skipped_per_record=prefix, payload=size, delta_bytes=size - payload,
                      delta_pct=round(100 * (size / payload - 1), 5))
        for key in ("encode", "decode", "compress", "decompress", "copy", "zstd"):
            values = [float(r[key]) for r in samples]
            result[key + "_ms"] = round(1000 * median(values), 5)
            if key == "copy":
                continue
            diffs = [v - float(r[key]) for v, r in zip(values, plain)]
            result[key + "_saved_ms"] = round(-1000 * median(diffs), 5) or 0.0
            changes = [100 * d / float(r[key]) for d, r in zip(diffs, plain)]
            for suffix, value in zip(("q1", "pct", "q3"), quantiles(changes, n=4, method="inclusive")):
                result[key + "_" + suffix] = round(value, 3)
        if sweep:
            result["raw_pct"] = round(100 * size / int(expected["raw"]), 5)
            result["peak_cctx_bytes"] = max(int(row["cctx"]) for row in rows)
        yield result


baseline = {(r["cube"], r["level"], r["images_per_record"]): r
            for r in read(Path(__file__).with_name("overhead.csv")) if r["reorder"] == "100"}
if sys.argv[2:] not in ([], ["levels"]):
    raise SystemExit("usage: summarize_low_bytes.py RUNS [levels]")
sweep = sys.argv[2:] == ["levels"]
paths = sorted(Path(sys.argv[1]).glob("*.csv"))
if sweep:
    expected_names = [f"camwfs_{level}_512{suffix}.csv" for level in (-1, *range(1, 23)) for suffix in ("", "_fixed")]
    assert sorted(expected_names) == [path.name for path in paths]
    paths = [Path(sys.argv[1]) / name for name in expected_names]
results = [row for path in paths for row in summarize(path)]
writer = csv.DictWriter(sys.stdout, fieldnames=results[0], lineterminator="\n")
writer.writeheader()
writer.writerows(results)
