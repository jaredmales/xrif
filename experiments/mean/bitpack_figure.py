"""Illustrate XRIF MEAN-100 and 16-bit BITPACK on a PWFS2 or science frame."""

import argparse
from pathlib import Path
import sys

from astropy.io import fits
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.colors import ListedColormap
from matplotlib.patches import Rectangle
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "benchmarks"))
from sweep import CAMERAS


def data(source, index, camera="pwfs2"):
    """Read the selected image and the centers of the MEAN-100 time intervals."""
    _, width, height, frames, _ = CAMERAS[camera]
    with fits.open(source, do_not_scale_image_data=True) as hdus:
        cube, header = hdus[0].data, hdus[0].header
        if cube.shape != (frames, height, width) or not 0 <= index < frames:
            raise ValueError(f"Expected a valid frame index in the full {camera} cube")
        if header["BITPIX"] != 16 or header.get("BSCALE", 1) != 1 or "BLANK" in header:
            raise ValueError("Expected unscaled 16-bit FITS samples without missing values")
        if header.get("BZERO", 0) != 32768:
            raise ValueError("Expected the unsigned offset of 32768")
        offset = 32768
        n = 100
        indices = (np.arange(n) * len(cube) + len(cube)//2) // n
        # Accumulate one frame at a time to avoid a 100-frame copy for megapixel cameras.
        total = np.zeros((height, width), dtype=np.int32)
        for i in indices:
            if cube[i].max() >= 0:
                raise ValueError("Reference samples exceed the signed 16-bit range")
            total += cube[i]
        image = cube[index].astype(np.int32) + offset
    if image.max() > 32767:
        raise ValueError("Expected nonnegative camera counts in the signed 16-bit range")
    mean = (total + n * offset + n//2) // n
    return mean, image, image - mean


def planes(residual):
    """Group the sign and 15 magnitude bits in the order used by XRIF for INT16."""
    code = (2 * np.abs(residual) + (residual < 0)) & 65535
    return ((code[None, :, :] >> np.arange(16)[:, None, None]) & 1).astype(np.uint8)


def mosaic(bits):
    """Keep FITS orientation inside tiles and read the 16 tiles across, then down."""
    _, height, width = bits.shape
    tiles = bits.reshape(4, 4, height, width)[::-1].transpose(0, 2, 1, 3).reshape(4*height, 4*width)
    if width == 120:
        return np.repeat(np.repeat(tiles, 2, axis=0), 2, axis=1)
    return tiles


def render(source, index, output, camera="pwfs2"):
    mean, image, residual = data(source, index, camera)
    packed = mosaic(planes(residual))
    ink, muted = "#102c43", "#476179"
    binary = ListedColormap(["#102335", "#f3fcff"])
    # Align square panels to device pixels at the exported PNG resolution.
    width, height, side, dpi = 2200, 2580, 960, 200
    plt.rcParams.update({"pdf.fonttype": 42, "font.size": 11, "text.color": ink})
    fig = plt.figure(figsize=(width/dpi, height/dpi), dpi=dpi)

    def text(x, y, label, **opts):
        fig.text(x/width, y/height, label, va="center", **opts)

    def panel(x, y, title, detail, pixels, cmap, limits, ticks=None):
        text(x, y+side+57, title, fontsize=15, weight="bold")
        text(x+side, y+side+57, detail, ha="right", fontsize=11, color=muted)
        ax = fig.add_axes([x/width, y/height, side/width, side/height])
        view = ax.imshow(pixels, cmap=cmap, vmin=limits[0], vmax=limits[1], origin="lower",
                         interpolation="none", extent=(0, 1, 0, 1))
        ax.set_axis_off()
        if ticks is not None:
            scale = fig.add_axes([(x+16)/width, (y-55)/height, (side-32)/width, 23/height])
            bar = fig.colorbar(view, cax=scale, orientation="horizontal", ticks=ticks, extend="both", extendfrac=.025)
            bar.outline.set_visible(False)
            scale.tick_params(length=0, pad=4, colors=muted, labelsize=10)
        else:
            for edge in (.25, .5, .75):
                ax.axvline(edge, color="#7893a6", lw=.45)
                ax.axhline(edge, color="#7893a6", lw=.45)
            for i, color in enumerate(binary.colors):
                left = x + i*104
                fig.add_artist(Rectangle((left/width, (y-65)/height), 31/width, 31/height,
                                         transform=fig.transFigure, facecolor=color, edgecolor=muted, lw=.6))
                text(left+45, y-50, str(i), color=muted)
            text(x+side, y-50, "Sign first, then magnitude from low to high", ha="right", fontsize=10, color=muted)
            text(x+side, y-99, "Read left to right, then top to bottom", ha="right", fontsize=10, color=muted)

    text(90, 2496, "XRIF bit packing", fontsize=21, weight="bold")
    if camera == "science":
        label = "camSCI1   /   Science"
        counts = ("viridis", (500, 800), np.arange(500, 801, 50))
        difference = ("RdBu_r", (-150, 150), np.arange(-150, 151, 50))
    else:
        label = "SCExAO   /   PWFS2"
        counts = ("viridis", (380, 520), np.arange(380, 521, 20))
        difference = ("RdBu_r", (-90, 90), np.arange(-90, 91, 30))
    text(2110, 2496, f"{label}     •     {image.shape[1]} × {image.shape[0]} pixels     •     16 bits per pixel",
         ha="right", color=muted, fontsize=11)
    panel(90, 1370, "A   Mean image", "100 sampled frames", mean, *counts)
    panel(1150, 1370, "B   Single image", f"Frame {index+1:,}", image, *counts)
    panel(90, 163, "C   Difference", "Single image − mean", residual, *difference)
    panel(1150, 163, "D   Bitpacked difference", "16 bit planes", packed, binary, (0, 1))
    text(90, 41, "Scales in detector counts. Color limits affect display only.", fontsize=10, color=muted)
    output.mkdir(parents=True, exist_ok=True)
    for extension in ("png", "pdf"):
        fig.savefig(output / f"{camera}-bitpack.{extension}", dpi=dpi)
    plt.close(fig)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--camera", choices=("pwfs2", "science"), default="pwfs2")
    parser.add_argument("--source", type=Path, help="Override the selected camera's FITS path")
    parser.add_argument("--index", type=int, help="Zero-based frame index (default: middle frame)")
    parser.add_argument("--out", type=Path, default=Path("benchmarks/results"))
    args = parser.parse_args()
    filename, _, _, frames, _ = CAMERAS[args.camera]
    source = args.source or Path("benchmarks/data") / filename
    render(source, frames//2 if args.index is None else args.index, args.out, args.camera)
