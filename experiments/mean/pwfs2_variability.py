"""Map temporal covariance in the 30,000-frame SCExAO PWFS2 benchmark cube."""

import argparse
from pathlib import Path

from astropy.io import fits
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np


def analyze(source):
    """Compute non-overlapping mean images with FITS scaling applied before averaging."""
    with fits.open(source, memmap=False) as hdus:
        frames = hdus[0].data
        if frames.shape != (30000, 120, 120):
            raise ValueError("Expected the full 120 × 120 × 30,000 PWFS2 cube")
        blocks = frames.reshape(300, 100, 120, 120).mean(axis=1)

    mean = blocks.mean(axis=0)
    delta = blocks - mean
    covariance = (delta[1:] * delta[:-1]).mean(axis=0)
    variance = np.mean(delta**2)
    correlation = [np.mean(delta[k:] * delta[:-k]) / variance for k in range(1, 31)]

    # Each quadrant has a roughly centered pupil. These are diagnostic regions.
    y, x = np.indices(mean.shape)
    radius = np.hypot(y % 60 - 29.5, x % 60 - 29.5)
    print(f"Adjacent covariance in pupil annuli: {covariance[(radius >= 10) & (radius <= 24)].mean():.3f}")
    print(f"Adjacent covariance beyond radius 30: {covariance[radius > 30].mean():.3f}")

    # Remove each block's best fit of a spatial constant and the long-term mean image.
    template = mean - mean.mean()
    centered = delta - delta.mean(axis=(1, 2), keepdims=True)
    scale = (centered * template).mean(axis=(1, 2), keepdims=True) / template.var()
    residual = centered - scale * template
    remaining = np.mean(residual[1:] * residual[:-1]) / covariance.mean()
    print(f"Fraction of adjacent covariance remaining: {remaining:.3%}")
    return mean, covariance, correlation


def render(source, output):
    mean, covariance, correlation = analyze(source)
    fig, axes = plt.subplots(1, 3, figsize=(13.8, 5), width_ratios=(1, 1, 1.13))
    fig.subplots_adjust(left=.04, right=.978, top=.78, bottom=.24, wspace=.31)
    fig.text(.04, .92, "PWFS2   /   How long do changes in the image persist?",
             fontsize=17, weight="bold", color="#132e46")
    images = [(mean, "Mean image", "Detector counts", 380, 540),
              (covariance, "Adjacent blocks", "Covariance (counts²)", -10, 220)]
    for ax, (values, title, label, low, high) in zip(axes, images):
        ax.set_title(title, loc="left", fontsize=13, weight="bold", color="#132e46", pad=9)
        image = ax.imshow(values, origin="lower", vmin=low, vmax=high, interpolation="nearest", cmap="viridis")
        ax.set_xticks([])
        ax.set_yticks([])
        bar = fig.colorbar(image, ax=ax, location="bottom", pad=.04, aspect=32, fraction=.055,
                           extend="max" if values.max() > high else "neither")
        bar.ax.tick_params(labelsize=9)
        bar.set_label(label, fontsize=10)

    ax = axes[2]
    ax.plot(np.arange(1, 31)*100, correlation, marker="o", ms=4, c="#ae1932", lw=2)
    ax.set_title("Correlation of block averages", loc="left", fontsize=13, weight="bold", color="#132e46", pad=9)
    ax.set(xlabel="Separation (frames)", xlim=(0, 3100), ylim=(-.04, .72))
    ax.grid(c="#dce5ed")
    ax.set_axisbelow(True)
    ax.spines[["right", "top"]].set_visible(False)
    for k in (1, 5, 10, 20):
        ax.annotate(f"{correlation[k-1]:.2f}", (k*100, correlation[k-1]), xytext=(7, 6),
                    textcoords="offset points", fontsize=10, weight="bold", color="#82203b")
    fig.text(.04, .037, "SCExAO    /    30,000 frames in 300 consecutive blocks of 100. "
             "Each pixel’s long-term mean is removed before measuring covariance and correlation.",
             color="#476179", fontsize=10)
    output.parent.mkdir(parents=True, exist_ok=True)
    fig.savefig(output, dpi=165)
    plt.close(fig)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--source", type=Path, default=Path("benchmarks/data/aol0_wfsim.11_20_27.099960459.fits"))
    parser.add_argument("--out", type=Path, default=Path("benchmarks/results/pwfs2-variability.png"))
    args = parser.parse_args()
    render(args.source, args.out)
