"""Run single-threaded experiments, with each table file assigned a distinct local ID."""

import subprocess
import sys
from pathlib import Path

probe, data, root = (Path(arg).resolve() for arg in sys.argv[1:4])
control = sys.argv[4:] == ["control"]
root.mkdir()
cases = [
    ("camwfs", 100, -1),
    ("camwfs", 100, 1),
    ("camwfs", 100, 3),
    ("camwfs", 200, -1),
    ("aol0", 100, -1),
]
for num, (camera, reorder, level) in enumerate(cases):
    source, = data.glob(camera + "_*.fits")
    for frames in (1, 16, 256):
        if control and (num not in (0, 2) or frames == 16):
            continue
        folder = root / f"{camera}_{reorder}_{level}_{frames}"
        folder.mkdir()
        print(folder.name, flush=True)
        ident = 500000 + 1000 * num + frames
        args = [probe, source, str(reorder), str(level), str(frames), "entropy", str(ident), "18"]
        with (folder / "times.csv").open("w") as stream:
            subprocess.run(args, cwd=folder, stdout=stream, check=True)
