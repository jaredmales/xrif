"""Run the dictionary experiment against the three local FITS cubes."""

import subprocess
import sys
from pathlib import Path

program, data, output = (Path(arg).resolve() for arg in sys.argv[1:4])
output.mkdir()
cubes = {"camwfs": (512, 256), "aol0": (30000, 256), "camsci1": (512, 4)}
reorders = {"byte": 100, "renibble": 200, "bit": 300, "raw": -1}


def run(name, frames, groups, capacity, pairs, reorder="byte", level=-1, mode=None):
    """Save each dictionary alongside its setup measurements and paired batch times."""
    folder = output / f"{name}_{reorder}_{level}_{frames}_{groups}_{capacity}"
    if mode:
        folder = folder.with_name(folder.name + "_" + mode)
    folder.mkdir()
    print(folder.name, flush=True)
    source, = data.glob(f"{name}_*.fits")
    training = cubes[name][1] if capacity else 0
    args = [reorders[reorder], level, frames, groups, training, capacity, pairs]
    if mode:
        args.append(mode)
    with (folder / "times.csv").open("w") as times, (folder / "setup.csv").open("w") as setup:
        setup.write("training_bytes,samples,train_s,bytes,header,id,cdict,ddict,prepare_c_s,prepare_d_s\n")
        setup.flush()
        result = subprocess.run([program, source, *map(str, args)], cwd=folder, stdout=times, stderr=setup)
    if result.returncode:
        raise RuntimeError(f"{folder.name} failed\n{(folder / 'setup.csv').read_text()}")


if sys.argv[4:] == ["shared"]:
    run("camsci1", 508, 1, 32, 10, mode="shared")
    run("camwfs", 256, 1, 32, 10, mode="shared")
    for level in (-1, 1):
        run("camwfs", 1, 256, 32, 10, level=level, mode="shared")
    sys.exit()

if sys.argv[4:] == ["control"]:
    for level in (1, -1):
        for capacity in (8, 32):
            for mode in (None, "whole"):
                run("camwfs", 1, 256, capacity, 20, level=level, mode=mode)
    sys.exit()

for name, (total, training) in cubes.items():
    run(name, total, 1, 0, 0)
    held = 16 if name == "camsci1" else 256
    for frames in sorted({1, 16, held}):
        for capacity in (8, 32, 64):
            run(name, frames, held // frames, capacity, 10)

for frames in (1, 16, 256):
    for method in ("renibble", "bit", "raw"):
        run("camwfs", frames, 256 // frames, 32, 10, reorder=method)
    for level in (1, 3):
        run("camwfs", frames, 256 // frames, 32, 10, level=level)

for name in ("aol0", "camsci1"):
    total, training = cubes[name]
    run(name, total - training, 1, 32, 6)
