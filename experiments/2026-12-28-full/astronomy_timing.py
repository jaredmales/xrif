"""Plot the recorded Astronomy-Compressor process totals alongside in-memory medians."""

import argparse
from pathlib import Path
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1] / "benchmarks"))
import figures as fig
from sweep import CAMERAS, require

RICE = ("stock-rice", "adjacent")
QT26 = ("astronomy", "none")
METHODS = {
    RICE: fig.CODEC["stock-rice"],
    QT26: fig.CODEC["astronomy"],
    ("hybrid", "mean-100"): "MEAN-100 + hybrid",
    ("zlib-adaptive", "fixed9"): "9×9 + adaptive zlib",
}


def measurements(cube, groups, external):
    """Check frame counts and identical inputs before forming any ratios."""
    matches = [r for r in external if r["cube"] == cube and r["codec"] == "astronomy"]
    require(len(matches) == 1, f"Expected one QT26 result for {cube}")
    cli = matches[0]
    reference = groups[RICE][1]
    require(int(cli["frames"]) == int(cli["verified_frames"]) == CAMERAS[cube][3] and
            all(cli[k] == reference[k] for k in ("input_fnv1a64", "raw_bytes")) and
            int(cli["payload_bytes"]) > 0, f"Input or verification mismatch for {cube}")

    for key in sorted(METHODS, key=fig.legend_key):
        name = METHODS[key]
        if key == QT26:
            yield name, fig.symbol(key, None), cli, ""
            continue
        for workers, row in sorted(groups[key].items()):
            label = name if key == RICE else f"{name}   /   {workers}"
            yield label, fig.symbol(key, workers), row, "median_"


def render(target):
    memory = fig.read(HERE, "summary")
    external = fig.read(HERE, "external")
    page, panels = fig.plt.subplots(3, 3, figsize=(16, 10.5), width_ratios=(1, 1, 1.75), sharey="row")
    page.subplots_adjust(left=.072, right=.99, top=.855, bottom=.114, wspace=.16, hspace=.46)
    page.text(.04, .919, "Green circles show QT26 process times summed across images, including startup and file I/O.  "
              "CFITSIO Rice and XRIF show median in-memory times for each cube.", color=fig.MUTED, fontsize=11)

    for cube, (enc, dec, table) in zip(CAMERAS, panels):
        _, width, height, frames, _ = CAMERAS[cube]
        enc.set_title(f"{fig.CAMERA[cube]}    /    Encode", loc="left")
        dec.set_title("Decode", loc="left")
        table.set_title(f"{frames:,} frames    ·    {width} × {height} pixels    ·    Elapsed seconds", loc="left")
        for ax in (enc, dec):
            ax.set_xscale("log")
            ax.set_xlim(.115, 65)
            ax.set_xticks([.2, .5, 1, 2, 5, 10, 20, 50], ["0.2×", "0.5×", "1×", "2×", "5×", "10×", "20×", "50×"])
            ax.tick_params(axis="x", labelsize=9)
            ax.grid()
            ax.axvline(1, ls="--", color=fig.MUTED, lw=1)
        enc.set_ylabel("Payload / raw")
        enc.yaxis.set_major_formatter(fig.PercentFormatter(1, decimals=1))
        # The time denominator is always CFITSIO Rice, regardless of display order.
        groups = fig.cases(memory, cube)
        rice = [fig.milliseconds(groups[RICE][1], op) / 1000 for op in fig.OPS]
        cells, symbols = [], []
        for label, style, row, prefix in measurements(cube, groups, external):
            seconds = [float(row[prefix + op + "_ns"]) / 1e9 for op in fig.OPS]
            require(min(seconds) > 0, "Missing elapsed time")
            for ax, elapsed, base in zip((enc, dec), seconds, rice):
                ax.plot(elapsed / base, fig.fraction(row), **style)
            cells.append([label, *(f"{v:.4f}" if v < 1 else f"{v:.3f}" for v in seconds), f"{fig.fraction(row):.3%}"])
            symbols.append([style])
        enc.margins(y=.14)
        fig.table(table, cells, ["Method / workers", "Encode", "Decode", "Raw %"], [.44, .18, .18, .20], symbols)

    page.text(.04, .053, "Time relative to CFITSIO Rice for the same camera and operation    •    Lower and further left is better", color=fig.MUTED)
    target.mkdir(parents=True, exist_ok=True)
    fig.save(page, target, "astronomy_timing", "QT26    /    Full-camera timings",
             "QT26 uses its own threading     /     Red  XRIF     /     Filled  1 worker     Open  4 workers")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, required=True)
    render(parser.parse_args().out)
