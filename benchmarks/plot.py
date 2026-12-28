#!/usr/bin/env python3
"""Render the checked-in camera figures or convert a verified camera sweep."""

import argparse
from collections import defaultdict
import csv
from pathlib import Path
import shutil
import subprocess
import tempfile

import sweep
from sweep import CAMERAS, require

TEMPLATES = sweep.ROOT / "plots"


def measurement(name, rows, fixed):
    """Keep all six observations alongside each plotted median."""
    first = rows[0]
    codec = first["codec"]
    if codec == "rice":
        codec = "stock-rice" if first["backend"] == "rice" else "xrif-rice"
    if fixed:
        data = dict(series=codec, method=first["reorder"])
    else:
        data = dict(cube=name, codec=codec, difference=first["difference"], reorder=first["reorder"])
    data["workers"] = first["workers_observed"]
    for field in ("input_fnv1a64", "raw_bytes", "payload_bytes"):
        data[field] = first[field]
    summary = sweep.summarize(rows)
    for key in ("encode", "decode"):
        data["median_" + key + "_ns"] = summary[key + "_median_ns"]
        for i, row in enumerate(rows, 1):
            data[f"{key}_{i}_ns"] = row[key + "_ns"]
    return data


def convert(run, build, target):
    groups = defaultdict(list)
    with (run / "samples.csv").open(newline="", encoding="utf-8") as stream:
        reader = csv.DictReader(stream, strict=True)
        require(reader.fieldnames == ["dataset", "case", "build"] + sweep.FIELDS, "Unexpected sample schema")
        for row in reader:
            if row["build"] == build:
                groups[int(row["case"])].append(row)
    # Derive counts from the presets without needing the original FITS files on this machine.
    for suite in ("rice", "jxl", "mean", "mean-optimization", "auto", "bitpack", "cameras"):
        expected = list(sweep.expand(sweep.preset(suite, Path("."))))
        if len(groups) == len(expected):
            break
    else:
        raise ValueError("Expected a complete rice, jxl, mean, mean-optimization, auto, bitpack or cameras sweep")
    tables = defaultdict(list)
    payloads = {}
    builds = set()
    for i, (name, case) in enumerate(expected, 1):
        rows = groups[i]
        sweep.validate_rows(rows, dict(case, warmup=1, repeat=6))
        first = rows[0]
        builds.add((first["revision"], first["build_type"]))
        require(first["dataset"] == name, f"Wrong dataset in case {i}")
        sweep.check_camera(name, first)
        sweep.check_payload(payloads, name, case, first)
        if suite == "mean-optimization":
            if case["difference"] in sweep.MEAN:
                tables["mean_optimization"].append(measurement(name, rows, False))
            if case["difference"] in ("previous", "pixell", "mean-0"):
                tables["mean"].append(measurement(name, rows, False))
        elif suite in ("jxl", "mean"):
            tables[suite].append(measurement(name, rows, False))
        elif suite == "bitpack":
            # Keep the matching Rice controls with these timings, separate from fixed-predictor runs.
            tables["bitpack_auto"].append(measurement(name, rows, False))
        elif first["codec"] == "rice":
            tables["rice"].append(measurement(name, rows, False))
        elif case["difference"] == "auto":
            tables["bitpack_auto"].append(measurement(name, rows, False))
        else:
            for predictor, suffix in (("previous", ""), ("pixell", "_pixell")):
                if case["difference"] in (predictor, "none"):
                    tables[name + "_rice" + suffix].append(measurement(name, rows, True))
    require(len(builds) == 1, "Mixed builds")
    for stem, data in tables.items():
        sweep.write_csv(target / (stem + ".csv"), data)
    return suite


def render(target, suite):
    if suite == "rice":
        return
    scripts = []
    includes = ["camera_data"]
    if suite in ("auto", "bitpack", "cameras", "archive"):
        scripts.extend(["bitpack_auto", "bitpack_auto_rice"])
        includes.extend(["bitpack_auto_data", "rice_data"])
    if suite in ("jxl", "archive"):
        scripts.append("jxl")
    if suite in ("mean", "mean-optimization"):
        includes.extend(["bitpack_auto", "bitpack_auto_data"])
    if suite in ("mean", "mean-optimization", "archive"):
        scripts.append("mean")
    if suite == "mean-optimization":
        scripts.append("mean_optimization")
    if suite == "archive":
        includes.append("mean_optimization")
        scripts.append("mean_interleaved")
    fixed = []
    if suite in ("cameras", "archive"):
        includes.append("rice_comparison")
        fixed = [name + "_rice" for name in CAMERAS] + ["zlib_adaptive"]
        scripts += fixed
    if suite == "archive":
        scripts.append("pwfs2_bitplanes_pixell")
    for stem in includes + scripts:
        shutil.copy(TEMPLATES / (stem + ".gp"), target)
    for stem in scripts:
        subprocess.run(["gnuplot", stem + ".gp"], cwd=target, check=True)
        if stem in fixed:
            subprocess.run(["gnuplot", "-e", "pixell=1", stem + ".gp"], cwd=target, check=True)
    for pdf in target.glob("*.pdf"):
        subprocess.run(["pdftoppm", "-singlefile", "-scale-to", "2400", "-png", pdf.name, pdf.stem],
                       cwd=target, check=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--run", type=Path, help="sweep directory, default to checked-in CSVs")
    parser.add_argument("--build", choices=("candidate", "baseline"), default="candidate")
    parser.add_argument("--out", type=Path, required=True, help="new plot directory")
    args = parser.parse_args()
    try:
        require(not args.out.exists(), "Choose a new output directory")
        args.out.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=args.out.parent) as tmp:
            target = Path(tmp) / "plots"
            target.mkdir()
            if args.run:
                suite = convert(args.run, args.build, target)
            else:
                require(args.build == "candidate", "Selecting a build requires --run")
                suite = "archive"
                for path in TEMPLATES.glob("*.csv"):
                    shutil.copy(path, target)
            render(target, suite)
            target.rename(args.out)
    except (OSError, ValueError, TypeError, csv.Error, subprocess.CalledProcessError) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
