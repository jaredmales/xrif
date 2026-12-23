"""Measure no-dictionary XRIF record sizes over the complete local FITS inputs."""

import csv
import io
import subprocess
import sys
from pathlib import Path


def measure(program, source, level, frames, reorder=100):
    """Produce one set of byte counts for all records covering one cube."""
    command = [program, source, str(reorder), str(level), str(frames), "overhead"]
    output = subprocess.check_output(command, text=True)
    rows = list(csv.DictReader(io.StringIO(output)))
    assert all(int(row["first"]) == i * frames for i, row in enumerate(rows))
    totals = {k: sum(int(r[k]) for r in rows) for k in rows[0] if k != "first"}
    size = totals["payload"] + totals["xrif"]
    tables = sum(totals[k] for k in ("huffman", "fse_ll", "fse_of", "fse_ml", "single_symbol"))
    framing = sum(totals[k] for k in ("frame", "blocks", "literal_headers", "jump_tables", "sequence_headers"))
    overhead = totals["xrif"] + framing + tables
    assert overhead + totals["raw_blocks"] + totals["literals"] + totals["sequences"] == size
    return dict(
        cube=source.name.split("_")[0], level=level, reorder=reorder, images_per_record=frames,
        records=len(rows), saved=size, table_bytes=tables, zstd_framing=framing, metadata=overhead,
        table_pct=round(100 * tables / size, 6), metadata_pct=round(100 * overhead / size, 6),
        with_end_bits_pct=round(100 * (overhead + totals["end_bits"] / 8) / size, 6), **totals
    )


program, data = map(Path, sys.argv[1:])
writer = None
for camera, count in (("camwfs", 512), ("aol0", 30000), ("camsci1", 512)):
    source, = data.glob(camera + "_*.fits")
    cases = [(-1, 1, 100), (-1, 16, 100), (-1, count, 100)]
    if camera == "camwfs":
        cases = [(level, 2**power, 100) for level in (-1, 1, 3) for power in range(10)]
        cases.extend((-1, count, reorder) for reorder in (200, 300))
    for level, frames, reorder in cases:
        result = measure(program, source, level, frames, reorder)
        assert result["records"] * frames == count
        if writer is None:
            writer = csv.DictWriter(sys.stdout, fieldnames=result.keys(), lineterminator="\n")
            writer.writeheader()
        writer.writerow(result)
        sys.stdout.flush()
