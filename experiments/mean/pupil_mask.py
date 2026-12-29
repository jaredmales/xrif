"""Compare lossless regional layouts using the real XRIF BITPACK encoders."""

import argparse
import csv
import io
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

from astropy.io import fits
import numpy as np
import zstandard as zstd

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "benchmarks"))
from sweep import CAMERAS, check_camera, require

# Count an extra v1 header for the second stream. The first header is common to all cases.
XRIF_HEADER = 56
MASK_HEADER = struct.Struct("<4sHHI")  # version tag, original shape and compressed bitmap length


def masks(cube, pupil_controls, outliers=False):
    """Restrict the geometric controls to PWFS. Noise selection uses no geometry."""
    if pupil_controls and not outliers:
        _, height, width = cube.shape
        require((height, width) == (120, 120), "Expected 120x120 PWFS frames")
        y, x = np.indices((height, width))
        radius = np.hypot(y % 60 - 29.5, x % 60 - 29.5)
        yield "disk", radius < 30
        yield "annulus", (radius >= 6) & (radius <= 27)

    # Match sample_frame() in xrif_mean_kernels.h. Cluster log standard deviations
    # so the threshold tracks the ratio of the two noise scales.
    n = min(100, len(cube))
    sample = cube[(np.arange(n) * len(cube) + len(cube) // 2) // n]
    sigma = sample.std(axis=0)
    if outliers:
        # One dominant noise population can leave only a small variable source.
        high = sigma > 2 * np.median(sigma)
        require(high.any() and not high.all(), "No separate high-variance region")
        yield "outliers", high
        return

    noise = np.log(np.maximum(1, sigma))
    cut = noise.mean()
    for _ in range(16):
        high = noise > cut
        require(high.any() and not high.all(), "No separation in pixel noise")
        cut = (noise[high].mean() + noise[~high].mean()) / 2
    yield "sigma", noise > cut


def pack_mask(mask):
    """Serialize one bitmap for the cube and reconstruct the decoder's selection from it."""
    bits = np.packbits(mask, bitorder="little")
    compressed = zstd.ZstdCompressor(level=1).compress(bits)
    packet = MASK_HEADER.pack(b"PMS1", *mask.shape, len(compressed)) + compressed
    magic, height, width, length = MASK_HEADER.unpack_from(packet)
    require(magic == b"PMS1" and len(packet) == MASK_HEADER.size + length, "Bad mask header")
    raw = zstd.ZstdDecompressor().decompress(packet[MASK_HEADER.size:])
    decoded = np.unpackbits(np.frombuffer(raw, np.uint8), bitorder="little", count=height * width)
    decoded = decoded.astype(bool).reshape(height, width)
    require(np.array_equal(mask, decoded), "Mask did not round trip")
    return len(compressed), decoded


def measure(binaries, tmp, source, codec, difference):
    """Get instrumented Hybrid plane lengths or a standard Zstd measurement, ignoring time."""
    profiler = codec == "hybrid"
    exe = binaries / ("xrif_hybrid_profile" if profiler else "xrif_benchmark")
    command = [exe, "--input", "fits", "--file", source, "--codec", codec, "--difference", difference,
               "--reorder", "bitpack", "--workers", "1", "--warmup", "0", "--repeat", "1"]
    result = subprocess.check_output(command, cwd=tmp, text=True)
    rows = list(csv.DictReader(io.StringIO(result)))
    require(len(rows) == (36 if profiler else 1), "Unexpected result count")
    first = rows[0]
    require(all(row["verified"] == "1" and row["difference"] == difference and
                row["payload_bytes"] == first["payload_bytes"] for row in rows), "Unverified result")
    if profiler:
        encoder = rows[:16]
        require([int(r["plane"]) for r in encoder] == list(range(16)), "Unexpected plane order")
        require(all(r["direction"] == "encode" and r["stored_bytes"] == rows[18+i]["stored_bytes"]
                    for i, r in enumerate(encoder)), "Plane lengths disagree")
        first["planes"] = [int(r["stored_bytes"]) for r in encoder]
    else:
        require(first["codec"] == "zstd" and first["level"] == "-1", "Unexpected Zstd settings")
    return first


def experiment(binaries, tmp, data, camera, difference, outliers):
    """Keep each pixel's time series intact and retain raster order within each region."""
    source = data / CAMERAS[camera][0]
    with fits.open(source, memmap=False) as hdus:
        cube = hdus[0].data
        require(cube.min() >= -32768 and cube.max() <= 32767, "Expected signed 16-bit counts")
        cube = cube.astype(np.int16, copy=False)
    raw = cube.nbytes
    result = []

    def record(name, outside, bitmap, layout, first, second=None):
        extra = (MASK_HEADER.size + bitmap if bitmap else 0) + (XRIF_HEADER if second else 0)
        a, b = int(first["payload_bytes"]), int(second["payload_bytes"]) if second else 0
        size = a + b + extra
        row = dict(camera=camera, difference=difference, mask=name, outside=outside, bitmap_bytes=bitmap, layout=layout,
                   first_bytes=a, second_bytes=b, metadata_bytes=extra, payload_bytes=size, raw_bytes=raw,
                   payload_fraction=f"{size/raw:.9f}")
        for i in range(16):
            row[f"plane_{i}"] = ""
            if "planes" in first and (not second or "planes" in second):
                row[f"plane_{i}"] = first["planes"][i] + (second["planes"][i] if second else 0)
        result.append(row)
        print(camera, name, layout, size, f"{size/raw:.5%}", flush=True)

    def run(path, codec):
        return measure(binaries, tmp, path, codec, difference)

    plain = run(source, "zstd")
    check_camera(camera, plain)
    hybrid = run(source, "hybrid")
    require(plain["input_fnv1a64"] == hybrid["input_fnv1a64"], "Unexpected Hybrid input")
    record("none", 0, 0, "hybrid", hybrid)
    record("none", 0, 0, "zstd", plain)

    for name, mask in masks(cube, camera != "science" and difference == "mean-100", outliers):
        bitmap, restored = pack_mask(mask)
        outside = int((~mask).sum())
        parts = []
        path = tmp / "region.fits"
        for selection, decoder in ((mask, restored), (~mask, ~restored)):
            pixels = np.ascontiguousarray(cube[:, selection], dtype=np.int16)
            fits.writeto(path, pixels[:, None, :], overwrite=True)
            # The runner verifies decoding to these FITS samples. Check the inverse
            # permutation against the original in blocks to bound scratch memory.
            with fits.open(path) as hdus:
                for start in range(0, len(cube), 256):
                    block = slice(start, start + 256)
                    require(np.array_equal(hdus[0].data[block, 0], cube[block, decoder]), "Region mismatch")
            del pixels
            h = run(path, "hybrid")
            z = run(path, "zstd")
            require(h["input_fnv1a64"] == z["input_fnv1a64"], "Region input mismatch")
            parts.append((h, z))
        (hi, zi), (ho, zo) = parts
        record(name, outside, bitmap, "hybrid+hybrid", hi, ho)
        record(name, outside, bitmap, "hybrid+zstd", hi, zo)
        record(name, outside, bitmap, "zstd+zstd", zi, zo)

        # A single XRIF stream with the same gather inside every frame.
        order = np.r_[np.flatnonzero(mask), np.flatnonzero(~mask)]
        inverse = np.argsort(np.r_[np.flatnonzero(restored), np.flatnonzero(~restored)])
        require(np.array_equal(order[inverse], np.arange(mask.size)), "Permutation mismatch")
        grouped = np.take(cube.reshape(len(cube), -1), order, axis=1).reshape(cube.shape)
        fits.writeto(path, grouped, overwrite=True)
        del grouped
        record(name, outside, bitmap, "grouped", run(path, "hybrid"))
    return result


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--bin-dir", type=Path, required=True, help="Directory with runner and Hybrid profiler")
    parser.add_argument("--data", type=Path, default=Path("benchmarks/data"))
    parser.add_argument("--camera", choices=CAMERAS, help="Select one cube (default: both PWFS cubes)")
    parser.add_argument("--outliers", action="store_true",
                        help="Select pixels above twice the median temporal standard deviation instead of clustering")
    parser.add_argument("--difference", choices=("mean-100", "mean-ema"), default="mean-100",
                        help="The leaky mean comparison uses only the noise mask")
    parser.add_argument("--out", type=Path, default=Path("benchmarks/results/pupil-mask.csv"))
    args = parser.parse_args()
    rows = []
    with tempfile.TemporaryDirectory() as tmp:
        for camera in ([args.camera] if args.camera else ("pwfs1", "pwfs2")):
            rows.extend(experiment(args.bin_dir.resolve(), Path(tmp), args.data.resolve(), camera,
                                   args.difference, args.outliers))
    args.out.parent.mkdir(parents=True, exist_ok=True)
    with args.out.open("w", newline="") as out:
        writer = csv.DictWriter(out, fieldnames=rows[0], lineterminator="\n")
        writer.writeheader()
        writer.writerows(rows)
