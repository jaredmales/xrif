"""Produce one CSV row per comparison, using paired elapsed-time changes."""

import csv
import sys
from pathlib import Path
from statistics import median, quantiles


def read(path):
    with path.open() as stream:
        return list(csv.DictReader(stream))


def summarize(folder):
    name, reorder, level, frames, groups, cap, *mode = folder.name.split("_")
    rows = read(folder / "times.csv")
    result = dict(
        run=folder.parent.name, cube=name, reorder=reorder, level=level, frames=frames,
        messages=groups, cap_KiB=cap, sample="whole" if "whole" in mode else "split",
        contexts="shared" if "shared" in mode else "separate", raw=rows[0]["raw"],
    )
    settings = read(folder / "setup.csv")
    if not int(cap):
        assert len(rows) == 1 and rows[0]["id"] == rows[0]["id_bytes"] == "0"
        result.update(plain_bytes=rows[0]["compressed"], plain_cctx=rows[0]["cctx"],
                      plain_dctx=rows[0]["dctx"], id_bytes=0, id=0)
        return result
    setup, = settings
    saved = int(setup["bytes"])
    assert 0 < saved == (folder / "saved.zdict").stat().st_size <= int(cap) * 1024
    count = 20 if folder.parent.name == "control" else 10
    if int(frames) > 256 and "shared" not in mode:
        count = 6
    assert len(rows) == 2 * (count + 1)
    result.update(setup, pairs=count)
    if "shared" in mode and int(groups) == 1:
        result["only_id_changed"] = (folder / "only_id_changed.txt").read_text().strip()
    for key, ident in (("plain", "0"), ("trained", setup["id"])):
        arm = [row for row in rows if row["id"] == ident]
        assert [int(row["pair"]) for row in arm] == list(range(count + 1))
        for field in ("raw", "compressed", "id_bytes", "cctx", "dctx"):
            assert len({row[field] for row in arm}) == 1
        result[key + "_bytes"] = int(arm[0]["compressed"])
        result[key + "_cctx"] = arm[0]["cctx"]
        result[key + "_dctx"] = arm[0]["dctx"]
    assert rows[0]["id"] == rows[0]["id_bytes"] == "0"
    assert rows[1]["id"] == setup["id"] != "0"
    result["id_bytes"] = int(rows[1]["id_bytes"])
    delta = result["trained_bytes"] - result["plain_bytes"]
    result["payload_delta"] = delta
    result["net_delta"] = delta + saved
    result["payload_pct"] = round(100 * delta / result["plain_bytes"], 5)
    for field in ("encode", "decode", "compress", "decompress"):
        a, b = ([float(r[field]) for r in rows if r["id"] == ident and r["pair"] != "0"]
                for ident in ("0", setup["id"]))
        result[field + "_plain_ms"] = round(1000 * median(a), 5)
        result[field + "_trained_ms"] = round(1000 * median(b), 5)
        changes = [100 * (y / x - 1) for x, y in zip(a, b)]
        for suffix, value in zip(("q1", "pct", "q3"), quantiles(changes, n=4, method="inclusive")):
            result[field + "_" + suffix] = round(value, 3)
    return result


results = [summarize(f) for root in sys.argv[1:] for f in sorted(Path(root).iterdir()) if f.is_dir()]
fields = dict.fromkeys(key for row in sorted(results, key=len, reverse=True) for key in row)
writer = csv.DictWriter(sys.stdout, fieldnames=fields, lineterminator="\n")
writer.writeheader()
writer.writerows(results)
