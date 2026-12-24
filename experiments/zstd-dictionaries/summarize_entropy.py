"""Count emitted table modes, check frames with stock zstd and compare paired XRIF timings."""

import csv
import subprocess
import sys
from collections import Counter
from pathlib import Path
from statistics import median, quantiles


def inspect_block(block, counts):
    """Read the literals section length, then the three sequence coding modes."""
    kind = block[0] & 3
    form = (block[0] >> 2) & 3
    if kind < 2:
        size = (1, 2, 1, 3)[form]
        length = int.from_bytes(block[:size], "little") >> (3 if size == 1 else 4)
        pos = size + (length if kind == 0 else 1)
    else:
        size = (3, 3, 4, 5)[form]
        bits = (10, 10, 14, 18)[form]
        pos = size + (int.from_bytes(block[:size], "little") >> (4 + bits))
        counts["huf_new" if kind == 2 else "huf_repeat"] += 1
    code = block[pos]
    if code:
        modes = block[pos + (1 if code < 128 else 2 if code < 255 else 3)]
        assert modes & 3 == 0
        for symbol, shift in (("ll", 6), ("of", 4), ("ml", 2)):
            counts[symbol + "_" + ("basic", "rle", "new", "repeat")[(modes >> shift) & 3]] += 1


def inspect(payload, ident):
    """Walk standard frames only. These samples have known sizes and no skippable frames."""
    counts = Counter()
    pos = 0
    while pos < len(payload):
        assert payload[pos:pos + 4] == b"\x28\xb5\x2f\xfd"
        desc = payload[pos + 4]
        single = bool(desc & 32)
        pos += 5 + int(not single)
        width = (0, 1, 2, 4)[desc & 3]
        assert int.from_bytes(payload[pos:pos + width], "little") == ident
        pos += width + (int(single), 2, 4, 8)[desc >> 6]
        counts["frames"] += 1
        while True:
            header = int.from_bytes(payload[pos:pos + 3], "little")
            kind = (header >> 1) & 3
            assert kind != 3
            size = 1 if kind == 1 else header >> 3
            pos += 3
            counts["blocks"] += 1
            if kind == 2:
                inspect_block(payload[pos:pos + size], counts)
            pos += size
            if header & 1:
                break
        if desc & 4:
            pos += 4
    assert pos == len(payload)
    return counts


def summarize(folder):
    camera, reorder, level, images = folder.name.split("_")
    with (folder / "times.csv").open() as stream:
        rows = list(csv.DictReader(stream))
    baseline = [r for r in rows if r["mode"] == "plain"]
    run = folder.parent.name
    modes = 2 if run in ("stock", "splitter") else 9
    assert len(rows) == modes * 19 and len(baseline) == 19
    reference = subprocess.check_output(["zstd", "-dc", folder / "plain.zst"])
    for mode in sorted({row["mode"] for row in rows}):
        arm = [row for row in rows if row["mode"] == mode]
        assert [int(r["pair"]) for r in arm] == list(range(19))
        assert len({(r["id"], r["compressed"]) for r in arm}) == 1
        ident = int(arm[0]["id"])
        dictionary = folder / "tables.zdict"
        args = ["-D", dictionary] if ident else []
        path = folder / (mode + ".zst")
        assert subprocess.check_output(["zstd", "-dc", *args, path]) == reference
        counts = inspect(path.read_bytes(), ident)
        assert counts["frames"] * int(images) == 256
        assert path.stat().st_size == int(arm[0]["compressed"])
        saved = dictionary.stat().st_size if ident else 0
        delta = path.stat().st_size - int(baseline[0]["compressed"])
        result = dict(run=run, camera=camera, reorder=reorder, level=level, images=images, mode=mode,
                      saved=saved, payload=path.stat().st_size, delta=delta, net=delta + saved)
        for key in ("blocks", "huf_new", "huf_repeat", "ll_new", "ll_repeat", "of_new",
                    "of_repeat", "ml_new", "ml_repeat"):
            result[key] = counts[key]
        for key in ("encode", "decode", "compress", "decompress"):
            values = [float(row[key]) for row in arm[1:]]
            changes = [100 * (v / float(b[key]) - 1) for v, b in zip(values, baseline[1:])]
            result[key + "_ms"] = round(1000 * median(values), 4)
            for label, value in zip(("q1", "pct", "q3"), quantiles(changes, n=4, method="inclusive")):
                result[key + "_" + label] = round(value, 3)
        yield result


results = [r for root in sys.argv[1:] for folder in sorted(Path(root).iterdir()) for r in summarize(folder)]
writer = csv.DictWriter(sys.stdout, fieldnames=results[0].keys(), lineterminator="\n")
writer.writeheader()
writer.writerows(results)
