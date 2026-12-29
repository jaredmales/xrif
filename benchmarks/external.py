#!/usr/bin/env python3
"""Benchmark lossless command-line codecs on a single FITS plane, including startup and file I/O."""

import argparse
import csv
import hashlib
from pathlib import Path
import subprocess
import sys
import tempfile
import time

CODECS = ("astronomy", "jpeg-ls", "jpeg2000", "bzip2")


def read_plane(path, frame):
    """Return the same physical signed 16-bit samples used by the XRIF camera runner."""
    from astropy.io import fits
    import numpy as np

    with fits.open(path) as hdus:
        hdu = hdus[0]
        header = hdu.header
        if (header["BITPIX"] != 16 or header.get("BSCALE", 1) != 1 or
                header.get("BZERO", 0) not in (0, 32768) or len(hdu.shape) not in (2, 3)):
            raise ValueError("expected a 16-bit integer FITS image or cube")
        if not 0 <= frame < (hdu.shape[0] if len(hdu.shape) == 3 else 1):
            raise ValueError("frame outside input")
        image = hdu.section[frame] if len(hdu.shape) == 3 else hdu.section[:, :]
        if not np.all(np.isfinite(image) & (image >= -32768) & (image <= 32767)):
            raise ValueError("input contains undefined or out-of-range samples")
        return image.shape, image.astype("<i2").tobytes()


def commands(codec, raw, packed, restored, shape, compressor, weights):
    height, width = shape
    if codec == "astronomy":
        # Upstream allocates 10 MiB per bitplane. Bound even three bytes per symbol plus termination.
        if min(shape) < 9 or 3 * (width * height + 1) > 10 * 1024**2:
            raise ValueError("unsupported plane size for Astronomy-Compressor")
        return ([compressor, "cmp", raw, packed, "4", weights],
                [compressor, "dec", packed, restored, "4", weights])
    if codec == "bzip2":
        return (["bzip2", "-9c", raw], ["bzip2", "-dc", packed])
    ffmpeg = ["ffmpeg", "-nostdin", "-v", "error"]
    encoder = ["jpegls"] if codec == "jpeg-ls" else ["libopenjpeg", "-format", "j2k", "-irreversible", "0"]
    return (ffmpeg + ["-f", "rawvideo", "-pixel_format", "gray16le", "-video_size", f"{width}x{height}",
                      "-i", raw, "-frames:v", "1", "-c:v", *encoder, "-f", "image2", "-update", "1", packed],
            ffmpeg + ["-i", packed, "-pix_fmt", "gray16le", "-f", "rawvideo", restored])


def trial(codec, raw, original, shape, compressor, weights):
    suffix = {"jpeg-ls": ".jls", "jpeg2000": ".j2k"}.get(codec, ".bin")
    packed, restored = raw.with_suffix(suffix), raw.with_name("decoded.raw")
    encode, decode = commands(codec, raw, packed, restored, shape, compressor, weights)
    times = []
    for command, output in ((encode, packed), (decode, restored)):
        output.unlink(missing_ok=True)
        start = time.perf_counter_ns()
        if codec == "bzip2":
            with output.open("xb") as stream:
                subprocess.run(command, check=True, stdout=stream)
        else:
            subprocess.run(command, check=True, stdout=subprocess.DEVNULL)
        times.append(time.perf_counter_ns() - start)
        if output.stat().st_size == 0:
            raise ValueError(f"{codec} produced empty output")
    if restored.read_bytes() != original:
        raise ValueError(f"{codec} decode mismatch")
    return packed.stat().st_size, *times


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("fits", type=Path)
    parser.add_argument("--frame", type=int, default=0)
    parser.add_argument("--codec", action="append", choices=CODECS)
    parser.add_argument("--compressor", type=Path)
    parser.add_argument("--weights", type=Path)
    parser.add_argument("--repeat", type=int, default=3)
    parser.add_argument("--warmup", type=int, default=1)
    args = parser.parse_args()
    if args.repeat < 1 or args.warmup < 0:
        parser.error("repeat must be positive and warmup nonnegative")
    codecs = args.codec or CODECS
    if "astronomy" in codecs:
        if not args.compressor or not args.weights:
            parser.error("astronomy needs --compressor and --weights")
        values = [int(w) for w in args.weights.read_text().strip().split(",")]
        if len(values) != 76 or min(values) < 0 or sum(values) != 1000:
            parser.error("expected 76 nonnegative integer weights summing to 1000")
    shape, original = read_plane(args.fits, args.frame)
    height, width = shape
    writer = csv.writer(sys.stdout, lineterminator="\n")
    writer.writerow("input frame width height input_sha256 codec weights_sha256 iteration raw_bytes "
                    "payload_bytes encode_process_ns decode_process_ns verified".split())
    with tempfile.TemporaryDirectory() as directory:
        raw = Path(directory) / f"frame-u16le-1x{height}x{width}.raw"
        raw.write_bytes(original)
        for codec in codecs:
            digest = hashlib.sha256(args.weights.read_bytes()).hexdigest() if codec == "astronomy" else ""
            for i in range(-args.warmup, args.repeat):
                result = trial(codec, raw, original, shape, args.compressor, args.weights)
                if i >= 0:
                    writer.writerow([args.fits.name, args.frame, width, height, hashlib.sha256(original).hexdigest(),
                                     codec, digest, i, len(original), *result, 1])


if __name__ == "__main__":
    main()
