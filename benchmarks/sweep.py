#!/usr/bin/env python3
"""Run verified XRIF benchmark matrices and compare two builds using CSV v1."""

import argparse
import csv
from datetime import datetime, timezone
import hashlib
import io
import itertools
import json
import math
import os
from pathlib import Path
import platform
import re
import shutil
import statistics
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parent
CAMERAS = {
    "pwfs1": ("camwfs_20210924221723911938000.fits", 120, 120, 512, "27e36a9049d3447d"),
    "pwfs2": ("aol0_wfsim.11_20_27.099960459.fits", 120, 120, 30000, "1fc329b160fbbe15"),
    "science": ("camsci1_20191114183721143816929.fits", 1024, 1024, 512, "ac1af64fe7399434"),
}
FIELDS = ("schema_version revision build_type codec_version timing_mode input pattern seed width height "
          "depth frames type byte_order input_fnv1a64 backend codec difference reorder acceleration level "
          "strategy workers_requested workers_observed warmup repeat iteration raw_bytes payload_bytes "
          "encode_ns decode_ns verified").split()
IDENTITY = FIELDS[5:15] + ["raw_bytes"]
SETTINGS = ["codec_version", "timing_mode"] + FIELDS[15:26]
VARIABLE = {"iteration", "encode_ns", "decode_ns"}
MEAN = ("mean-staged", "mean-fused", "mean-tiled", "mean-0")
FIXED = ["lz4", "zstd", "zlib", "zlib-adaptive"]
AUTO = ["lz4", "lz4hc", "zstd", "zlib-adaptive", "hybrid"]


def require(condition, message):
    if not condition:
        raise ValueError(message)


def check_camera(name, row):
    """Accept only the full little-endian cubes used by the camera presets."""
    _, width, height, frames, fp = CAMERAS[name]
    require(row["byte_order"] == "little" and row["input_fnv1a64"] == fp and
            [int(row[k]) for k in ("width", "height", "frames")] == [width, height, frames],
            f"Wrong camera input for {name}")


def check_payload(payloads, name, case, row):
    """All implementations of a predictor must agree on payload size across workers and handles."""
    difference = case.get("difference")
    if difference == "mean":
        difference = "mean-100"
    if difference in MEAN:
        difference = "mean-0"
    key = (name, case["backend"], case.get("codec"), difference, case.get("reorder"))
    payload = (difference if difference in ("mean-0", "mean-100") else row["difference"], row["payload_bytes"])
    require(payloads.setdefault(key, payload) == payload, "Predictor or size differs across implementations, workers or handles")


def preset(name, data):
    if name == "smoke":
        return {"inputs": {"ramp": {"pattern": "ramp-v1"}, "noise": {"pattern": "noise-v1"}},
                "cases": [{"codec": ["lz4", "lz4hc", "fastlz"], "reorder": ["bytepack", "renibble", "bitpack"]},
                          {"codec": "rice"}]}
    inputs = {key: {"file": str(data / value[0])} for key, value in CAMERAS.items()}
    if name in ("mean", "mean-optimization"):
        predictors = ["previous", "pixell", "mean-0"] if name == "mean" else ["previous", "pixell", *MEAN]
        return {"inputs": inputs, "cases": [{"codec": ["lz4", "zstd"], "reorder": "bitpack",
                                              "difference": predictors, "workers": [1, 4]}]}
    cases = [{"backend": "rice"}, {"codec": "rice", "workers": [1, 4]}]
    if name == "jxl":
        cases += [{"backend": "jxl", "workers": [1, 4]},
                  {"codec": "lz4", "difference": "auto", "reorder": "bitpack", "workers": [1, 4]}]
    if name in ("auto", "bitpack", "cameras"):
        cases.append({"codec": AUTO, "difference": "auto", "reorder": "bitpack", "workers": [1, 4]})
    if name == "bitpack":
        cases += [{"codec": ["lz4", "zstd", "zlib-adaptive", "hybrid"], "difference": "mean-100", "reorder": "bitpack", "workers": [1, 4]},
                  {"backend": "jxl", "workers": [1, 4]}]
    if name == "cameras":
        cases += [{"codec": FIXED, "difference": "none", "reorder": "none"},
                  {"codec": FIXED, "difference": ["previous", "pixell"],
                   "reorder": ["bytepack", "renibble", "bitpack"], "workers": [1, 4]}]
    return {"inputs": inputs, "cases": cases}


def expand(matrix):
    """Form a product within each case group. Never skip unsupported combinations."""
    require(isinstance(matrix, dict) and set(matrix) == {"inputs", "cases"} and
            isinstance(matrix["inputs"], dict) and isinstance(matrix["cases"], list) and
            matrix["inputs"] and matrix["cases"], "Expected nonempty inputs and cases")
    seen = set()
    for name, source in matrix["inputs"].items():
        require(re.fullmatch(r"[a-zA-Z0-9_-]+", name) and isinstance(source, dict), "Invalid input")
        fits = "file" in source
        allowed = {"file", "first-frame", "frames"} if fits else {"pattern", "seed", "width", "height", "depth", "frames"}
        require(source.keys() <= allowed, f"Invalid input fields for {name}")
        source = dict(source)
        if fits:
            source["file"] = str(Path(source["file"]).resolve())
        for group in matrix["cases"]:
            require(isinstance(group, dict) and group.keys() <=
                    {"backend", "codec", "difference", "reorder", "workers", "handles"}, "Invalid case fields")
            axes = [v if isinstance(v, list) else [v] for v in group.values()]
            require(all(axes), "Empty case axis")
            for values in itertools.product(*axes):
                case = dict(zip(group, values))
                case.setdefault("backend", "xrif")
                case.setdefault("workers", 1)
                require(type(case["workers"]) is int and case["workers"] > 0, "Expected a positive worker count")
                if case["backend"] == "xrif":
                    case.setdefault("codec", "lz4")
                    rice = case["codec"] == "rice"
                    case.setdefault("difference", "none" if rice else "mean")
                    predictor = case["difference"]
                    packed = "bitpack" if predictor in ("mean", "median-moving", "fixed2", "fixed9") or predictor.startswith("mean-") else "bytepack"
                    case.setdefault("reorder", "none" if rice else packed)
                else:
                    require(case["backend"] in ("rice", "blosc2", "jxl") and set(case) == {"backend", "workers"},
                            "Comparison backends have fixed settings")
                key = (name, tuple(sorted(dict({"handles": "single"}, **case).items())))
                require(key not in seen, f"Duplicate case {name} {case}")
                seen.add(key)
                yield name, {**source, "input": "fits" if fits else "synthetic", **case}


def validate(text, options):
    """Validate a complete successful invocation before accepting any samples."""
    reader = csv.DictReader(io.StringIO(text), strict=True)
    require(reader.fieldnames == FIELDS, "Unexpected CSV v1 schema")
    rows = list(reader)
    validate_rows(rows, options)
    return rows


def validate_rows(rows, options):
    require(len(rows) == options["repeat"] > 0, "Incorrect sample count")
    backend = options["backend"]
    codec, diff, reorder, mode = {
        "xrif": (options.get("codec"), options.get("difference"), options.get("reorder"),
                 "persistent_handles" if options.get("handles") == "persistent" else "single_handle_switch"),
        "rice": ("rice", "adjacent", "none", "rice_stream"),
        "blosc2": ("zstd", "none", "shuffle", "blosc2_context"),
        "jxl": ("jxl", "none", "none", "jxl_planes"),
    }[backend]
    expected = dict(schema_version=1, verified=1, backend=backend, input=options["input"], type="int16",
                    codec=codec, reorder=reorder, timing_mode=mode, workers_requested=options["workers"],
                    workers_observed=options["workers"], warmup=options["warmup"], repeat=options["repeat"])
    expected.update(acceleration="1" if codec == "lz4" else "",
                    level={"lz4hc": 9, "fastlz": 1, "xz": 1, "jxl": 1, "zlib": 6, "zlib-adaptive": 6,
                           "zstd": 9 if backend == "blosc2" else -1}.get(codec, ""),
                    strategy="3" if codec in ("zlib", "zlib-adaptive") else "")
    if options["input"] == "synthetic":
        for key, value in dict(width=17, height=13, depth=1, frames=3, pattern="ramp-v1", seed=7919).items():
            expected[key] = options.get(key, value)
    else:
        expected.update(pattern="", seed="", depth=1)
        if "frames" in options:
            expected["frames"] = options["frames"]
    for i, row in enumerate(rows, 1):
        require(None not in row and None not in row.values(), "Malformed CSV row")
        require(all(row[k] == str(v) for k, v in expected.items()) and row["iteration"] == str(i),
                f"Unexpected settings or unverified sample {i}")
        if row["frames"] == "1" and (diff in ("mean", "mean-ema", "mean-moving", "median-moving") or
                                     re.fullmatch(r"mean-[0-9]+", diff)):
            diff = "pixell"
        if row["frames"] == "1" and diff == "mean-paeth":
            diff = "paeth"
        require(row["difference"] in (("auto-previous", "auto-pixell", "auto-mean") if diff == "auto" else (diff,)),
                "Incorrect predictor")
        require(all(row[k] == rows[0][k] for k in FIELDS if k not in VARIABLE), "Inconsistent samples")
        require(row["codec_version"] and row["byte_order"] in ("little", "big") and
                re.fullmatch("[0-9a-f]{16}", row["input_fnv1a64"]), "Missing codec version or invalid input identity")
        for key in ("width", "height", "depth", "frames", "raw_bytes", "payload_bytes", "encode_ns", "decode_ns"):
            require(re.fullmatch("[1-9][0-9]*", row[key]), f"Invalid {key}")
        require(int(row["raw_bytes"]) == 2 * math.prod(int(row[k]) for k in ("width", "height", "depth", "frames")),
                "Raw size mismatch")


def summarize(rows):
    row = rows[0]
    result = {k: v for k, v in row.items() if k not in VARIABLE}
    raw = int(row["raw_bytes"])
    result["payload_fraction"] = int(row["payload_bytes"]) / raw
    enc = [int(r["encode_ns"]) for r in rows]
    dec = [int(r["decode_ns"]) for r in rows]
    for key, samples in (("encode", enc), ("decode", dec), ("roundtrip", [a + b for a, b in zip(enc, dec)])):
        median = statistics.median(samples)
        quartiles = statistics.quantiles(samples, method="inclusive") if len(samples) > 1 else [median] * 3
        result[key + "_median_ns"] = median
        result[key + "_iqr_ns"] = quartiles[2] - quartiles[0]
        result[key + "_mib_s"] = raw * 1e9 / (1024**2 * median)
    return result


def compare(old, new):
    for key in IDENTITY + SETTINGS:
        require(old[key] == new[key], f"Incompatible {key}: {old[key]} vs {new[key]}")
    result = {k: new[k] for k in IDENTITY + SETTINGS}
    result.update(baseline_revision=old["revision"], candidate_revision=new["revision"])
    for key in ("encode", "decode", "roundtrip"):
        result[key + "_relative_time"] = new[key + "_median_ns"] / old[key + "_median_ns"]
    result["payload_change_pct"] = 100 * (int(new["payload_bytes"]) / int(old["payload_bytes"]) - 1)
    return result


def read_info(path):
    try:
        return Path(path).read_text().strip()
    except OSError:
        return None


def power():
    online = {p.parent.name: read_info(p) for p in Path("/sys/class/power_supply").glob("*/online")
              if read_info(p.parent / "type") == "Mains"}
    return {"ac": online, "profile": read_info("/sys/firmware/acpi/platform_profile")}


def build_info(runner):
    caps = subprocess.check_output([runner, "--list"], text=True)
    info = {"runner": str(runner), "sha256": hashlib.sha256(runner.read_bytes()).hexdigest(), "capabilities": caps}
    # The runner uses shared XRIF. Blosc2 may also load a different Zstd than it was built with.
    if sys.platform.startswith("linux") and shutil.which("ldd"):
        libraries = subprocess.run(["ldd", runner], capture_output=True, text=True)
        info["libraries"] = {}
        for line in libraries.stdout.splitlines():
            match = re.match(r"\s*(lib(?:xrif|blosc2|cfitsio|jxl|zstd|lzma|z\.|gomp|omp|lz4)\S*) => (/.+) \(", line)
            if match:
                path = Path(match[2]).resolve()
                info["libraries"][match[1]] = dict(path=str(path), sha256=hashlib.sha256(path.read_bytes()).hexdigest())
    for parent in runner.parents:
        cache = read_info(parent / "CMakeCache.txt")
        if cache:
            info["cmake"] = [line for line in cache.splitlines() if re.match(
                r"(XRIF_|CMAKE_(C_COMPILER:|C_FLAGS|BUILD_TYPE|GENERATOR:|C_STANDARD:|HOME_DIRECTORY:))", line)]
            commands = read_info(parent / "compile_commands.json")
            if commands:
                info["compile"] = [c["command"] for c in json.loads(commands)
                                   if Path(c["file"]).name in ("xrif.c", "runner.c") and "command" in c]
            for file in (parent / "CMakeFiles").glob("*/CMakeCCompiler.cmake"):
                compiler = read_info(file) or ""
                if re.search(r'set\(CMAKE_C_COMPILER "', compiler):
                    info["compiler"] = dict(re.findall(r'set\(CMAKE_C_COMPILER_(ID|VERSION) "([^"]+)"', compiler))
                    break
            break
    return info


def run_case(runner, options, cpus, require_ac):
    cmd = [str(runner)]
    for key, value in options.items():
        cmd.extend(["--" + key, str(value)])
    env = os.environ.copy()
    if cpus:
        count = options["workers"]
        require(1 <= count <= len(cpus), "Insufficient CPUs for requested workers")
        selected = cpus[:count]
        cmd = ["taskset", "-c", ",".join(map(str, selected))] + cmd
        env.update(OMP_PLACES=",".join("{%d}" % i for i in selected), OMP_PROC_BIND="close", OMP_DYNAMIC="false")

    def check_power():
        state = power()
        require(not require_ac or "1" in state["ac"].values(), "AC power required")
        return state

    before = check_power()
    started = datetime.now(timezone.utc).isoformat()
    with subprocess.Popen(cmd, stdout=subprocess.PIPE, text=True, env=env) as proc:
        try:
            while True:
                try:
                    text, _ = proc.communicate(timeout=3)
                    break
                except subprocess.TimeoutExpired:
                    require(check_power() == before, "Power state changed during case")
        except BaseException:
            proc.kill()
            raise
    require(proc.returncode == 0, f"Runner exited {proc.returncode}: {cmd}")
    require(check_power() == before, "Power state changed during case")
    return validate(text, options), dict(command=cmd, started=started, power=before,
                                         openmp={k: v for k, v in env.items() if k.startswith("OMP_")})


def write_csv(path, rows):
    with path.open("w", newline="", encoding="utf-8") as f:
        writer = csv.DictWriter(f, fieldnames=list(rows[0]), lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)


def sweep(args, output):
    matrix = json.loads(args.matrix.read_text()) if args.matrix else preset(args.suite, args.data)
    cases = list(expand(matrix))
    runners = {"candidate": args.runner.resolve(strict=True)}
    if args.against:
        runners["baseline"] = args.against.resolve(strict=True)
    info = {key: build_info(path) for key, path in runners.items()}
    cpus = [int(i) for i in args.cpus.split(",")] if args.cpus else []
    require(len(set(cpus)) == len(cpus), "Duplicate CPU")
    affinity = sorted(os.sched_getaffinity(0)) if hasattr(os, "sched_getaffinity") else None
    require(not cpus or (affinity and set(cpus) <= set(affinity)), "CPUs unavailable")
    cpuinfo = read_info("/proc/cpuinfo") or ""
    model = next((line.split(":", 1)[1].strip() for line in cpuinfo.splitlines() if line.startswith("model name")),
                 platform.processor())
    meta = dict(platform=platform.platform(), cpu=model, affinity=affinity, matrix=matrix, builds=info, runs=[])
    inputs = {}
    payloads = {label: {} for label in runners}
    raw, summaries, comparisons = [], [], []
    for i, (name, case) in enumerate(cases):
        options = dict(case, warmup=args.warmup, repeat=args.repeat)
        pair = {}
        for label in (list(runners) if i % 2 else list(reversed(runners))):
            print(f"[{i+1}/{len(cases)}] {label} {name} {case}", file=sys.stderr, flush=True)
            rows, log = run_case(runners[label], options, cpus, args.require_ac)
            first = rows[0]
            if not args.matrix and args.suite != "smoke":
                check_camera(name, first)
            for field in ("revision", "build_type"):
                require(info[label].setdefault(field, first[field]) == first[field], f"Changing {field}")
            require(log["power"] == meta.setdefault("power", log["power"]), "Power changed between cases")
            identity = tuple(first[k] for k in IDENTITY)
            require(inputs.setdefault(name, identity) == identity, f"Input changed for {name}")
            check_payload(payloads[label], name, case, first)
            tags = dict(dataset=name, case=i + 1, build=label)
            meta["runs"].append({**tags, **log})
            raw.extend({**tags, **r} for r in rows)
            pair[label] = summarize(rows)
            summaries.append({**tags, **pair[label]})
        if args.against:
            comparisons.append(dict(dataset=name, case=i+1, **compare(pair["baseline"], pair["candidate"])))
    write_csv(output / "samples.csv", raw)
    write_csv(output / "summary.csv", summaries)
    if comparisons:
        write_csv(output / "comparison.csv", comparisons)
    (output / "run.json").write_text(json.dumps(meta, indent=2) + "\n")


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--runner", type=Path, required=True)
    p.add_argument("--against", type=Path, help="baseline binary, alternate first build for successive cases")
    p.add_argument("--out", type=Path, required=True, help="new result directory")
    source = p.add_mutually_exclusive_group()
    source.add_argument("--suite", default="smoke",
                        choices=("smoke", "rice", "jxl", "mean", "mean-optimization", "auto", "bitpack", "cameras"))
    source.add_argument("--matrix", type=Path, help="JSON inputs and case groups")
    p.add_argument("--data", type=Path, default=ROOT / "data")
    p.add_argument("--warmup", type=int, default=1)
    p.add_argument("--repeat", type=int, default=6)
    p.add_argument("--cpus", help="ordered Linux CPU IDs, e.g. 2,4,6,8")
    p.add_argument("--require-ac", action="store_true")
    args = p.parse_args()
    try:
        require(args.repeat > 0 and args.warmup >= 0, "Invalid counts")
        require(not args.out.exists(), "Choose a new output directory")
        args.out.parent.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=args.out.parent) as tmp:
            target = Path(tmp) / "results"
            target.mkdir()
            sweep(args, target)
            target.rename(args.out)
    except (OSError, ValueError, TypeError, csv.Error, subprocess.CalledProcessError) as error:
        p.error(str(error))


if __name__ == "__main__":
    main()
