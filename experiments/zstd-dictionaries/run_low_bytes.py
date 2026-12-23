"""Run paired ordinary and raw-prefix encodes of complete local FITS recordings."""

import csv
import io
import subprocess
import sys
from pathlib import Path

probe, data, output = (Path(arg).resolve() for arg in sys.argv[1:4])
output.mkdir(exist_ok=True)
selection = sys.argv[4:]
cases = []
if selection == ["levels"]:
    for level in (-1, *range(1, 23)):
        rounds = 12 if level <= 6 else 6 if level <= 16 else 4
        for how in ("low", "fixed"):
            cases.append(("camwfs", level, 512, rounds, how))
elif selection in ([], ["main"], ["control"]):
    if selection != ["control"]:
        cases = [("camwfs", level, frames, 24, "low") for level in (-1, 1, 3) for frames in (1, 16, 64, 256, 512)]
        cases.extend([("aol0", -1, 30000, 6, "low"), ("camsci1", -1, 512, 6, "low")])
    if selection != ["main"]:
        cases.extend(("camwfs", level, 512, 24, "fixed") for level in (-1, 1, 3))
else:
    raise SystemExit("usage: run_low_bytes.py PROBE DATA OUTPUT [main|control|levels]")

for name, level, frames, rounds, how in cases:
    source, = data.glob(name + "_*.fits")
    suffix = "_fixed" if how == "fixed" else ""
    path = output / f"{name}_{level}_{frames}{suffix}.csv"
    print(path.name, flush=True)
    command = [probe, source, "100", str(level), str(frames), how, str(rounds)]
    if selection == ["levels"]:
        command.append("plane")
    run = subprocess.run(command, text=True, capture_output=True)
    if run.returncode:
        raise RuntimeError(run.stderr[-500:])
    timings = list(csv.DictReader(io.StringIO(run.stdout)))
    details = list(csv.reader(io.StringIO(run.stderr)))
    assert len(timings) == len(details)
    with path.open("x") as stream:
        writer = csv.DictWriter(stream, fieldnames=[*timings[0], "copy", "zstd"], lineterminator="\n")
        writer.writeheader()
        for row, (mode, pair, copy, zstd) in zip(timings, details):
            assert row["mode"] == mode and row["pair"] == pair
            writer.writerow(dict(row, copy=copy, zstd=zstd))
