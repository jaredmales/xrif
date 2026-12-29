"""Regenerate the December 28 full-camera plots from the archived CSV summaries."""

import argparse
from pathlib import Path
import subprocess

import astronomy_timing
from astronomy_timing import HERE, fig
from sweep import CAMERAS, require

REPORT = ("bitpack_xz_rice_encode", "bitpack_xz_rice_decode", "camera_payloads", "astronomy_timing",
          "bitpack_xz", "spatial", "reference")


def payloads(target, data, external):
    """Compare full-cube payloads with the sum of all independent image payloads."""
    pipelines = {
        ("stock-rice", "adjacent"): fig.CODEC["stock-rice"],
        ("jxl", "none"): fig.CODEC["jxl"],
        ("zstd", "mean-100"): "MEAN + Zstd",
        ("hybrid", "mean-100"): "MEAN + hybrid",
        ("zlib-adaptive", "mean-100"): "MEAN + adaptive zlib",
        ("xz", "mean-100"): "MEAN + XZ",
        ("zlib-adaptive", "fixed9"): "9×9 + adaptive zlib",
        **{(codec, "none"): fig.CODEC[codec] for codec in ("astronomy", "jpeg-ls", "jpeg2000", "bzip2")},
    }
    ordered = sorted(pipelines, key=fig.legend_key)
    page, axes = fig.plt.subplots(1, 3, figsize=(15.4, 6.6))
    page.subplots_adjust(left=.17, right=.99, top=.855, bottom=.15, wspace=.11)
    for cube, ax in zip(CAMERAS, axes):
        _, w, h, frames, fingerprint = CAMERAS[cube]
        images = {r["codec"]: r for r in external if r["cube"] == cube}
        for row in images.values():
            require(row["input_fnv1a64"] == fingerprint and int(row["raw_bytes"]) == frames*w*h*2 and
                    frames == int(row["verified_frames"]) == int(row["frames"]), f"Invalid input for {cube}")
        for i, key in enumerate(ordered):
            codec, name = key[0], pipelines[key]
            row = images[codec] if codec in images else data[cube][key][1]
            value = fig.fraction(row)
            ax.barh(i, value, height=.55, color=fig.COLORS[codec])
            ax.text(value-.012, i, f"{value:.2%}", ha="right", va="center", color="white", weight="bold")
            if cube == "pwfs1":
                ax.plot(-.033, i, transform=ax.get_yaxis_transform(), clip_on=False, **fig.symbol(key, None))
                ax.text(-.07, i, name, transform=ax.get_yaxis_transform(), va="center", ha="right")
        ax.set_yticks([])
        ax.set_ylim(len(pipelines)-.45, -.55)
        ax.set_xlim(0, .70)
        ax.xaxis.set_major_formatter(fig.PercentFormatter(1, decimals=0))
        ax.grid(axis="x")
        ax.set_title(f"{fig.CAMERA[cube]}    /    {frames:,} frames", loc="left")
    fig.save(page, target, "camera_payloads", "Lossless compression    /    Payload as a fraction of raw bytes",
             "Circles  Independent image codecs     •     Red  XRIF     •     MEAN uses up to 100 frames"
             "     •     Shared predictor weights excluded")


def predictor_comparison(target, data, reference):
    """Show payload changes from the matching MEAN-100 control, including small reference deltas."""
    labels = {"pixell": "PIXELL", "fixed2": "2×2", "fixed9": "9×9", "paeth": "Paeth",
              "mean-100": "MEAN-100", "mean-fixed2": "MEAN + 2×2", "mean-fixed9": "MEAN + 9×9",
              "mean-paeth": "MEAN + Paeth"}
    methods = ["mean-fixed2", "mean-fixed9", "mean-paeth"] if reference else ["pixell", "fixed2", "fixed9", "paeth"]
    codecs = sorted(("zstd", "zlib-adaptive"), key=fig.CODEC_ORDER.get)
    predictors = sorted(["mean-100", *methods], key=fig.METHOD_ORDER.index)
    title = "MEAN-100 reference prediction" if reference else "Spatial predictors vs. MEAN-100"
    page, panels = fig.plt.subplots(3, 2, figsize=(15.2, 10.8), width_ratios=(1, 1.9))
    page.subplots_adjust(left=.125, right=.99, bottom=.08, top=.91, wspace=.09, hspace=.36)

    for cube, (ax, info) in zip(CAMERAS, panels):
        rows, series = [], []
        for codec in codecs:
            base = int(data[cube][codec, "mean-100"][1]["payload_bytes"])
            values = []
            for mode in predictors:
                pair = data[cube][codec, mode]
                delta = int(pair[1]["payload_bytes"]) - base
                values.append(delta if reference else delta / base)
                change = (f"{delta:+,d}" if delta else "0") if reference else f"{delta/base:+.3%}"
                times = [fig.milliseconds(pair[w], op) for op in fig.OPS for w in (1, 4)]
                rows.append([f"{fig.CODEC[codec]}   {labels[mode]}", f"{fig.fraction(pair[1]):.3%}", change,
                             *(f"{t:,.2f}" if t < 100 else f"{t:,.0f}" for t in times)])
            series.append(values)
        unit = "Change in bytes" if reference else "Payload change"
        fig.paired_bars(ax, series, f"{fig.CAMERA[cube]}    /    {unit}", [labels[p] for p in predictors],
                        colors=[fig.COLORS[c] if c == "zstd" else "#ee8476" for c in codecs])
        for bar in ax.containers[codecs.index("zlib-adaptive")]:
            bar.set_hatch("///")
            bar.set_edgecolor("white")
            bar.set_linewidth(0)
        ax.axvline(0, color=fig.INK, lw=.8)
        ax.margins(x=.16)
        formatter = fig.FuncFormatter(lambda x, _: f"{x:,.0f}") if reference else fig.PercentFormatter(1, decimals=1)
        ax.xaxis.set_major_formatter(formatter)
        ax.xaxis.set_major_locator(fig.MaxNLocator(nbins=5))
        fig.table(info, rows, ["Method", "Raw %", "Δ bytes" if reference else "Δ MEAN", "Enc 1", "Enc 4",
                               "Dec 1", "Dec 4"], [.30, .115, .125] + [.115]*4)
    page.legend([bars[0] for bars in ax.containers], [fig.CODEC[c] for c in codecs], loc="lower left",
                bbox_to_anchor=(.032, .025), ncol=2, frameon=False)
    fig.save(page, target, "reference" if reference else "spatial", title,
             "Change vs. MEAN-100 with the same codec     /     Median times in ms for 1 and 4 workers")


def render(target):
    target.mkdir(parents=True, exist_ok=True)
    rows = fig.read(HERE, "summary")
    external = fig.read(HERE, "external")
    require(len(rows) == 159 and len(external) == 12, "Incomplete camera run")
    groups = {cube: fig.cases(rows, cube) for cube in CAMERAS}
    payloads(target, groups, external)
    astronomy_timing.render(target)
    for reference in (False, True):
        predictor_comparison(target, groups, reference)
    standard = [row for row in rows if row["repeat"] == "6"]
    require(len(standard) == 75, "Expected the BITPACK and XZ cases")
    # Keep measured AUTO times, including selection. XZ only has a fixed MEAN-100 run.
    standard = [r for r in standard if r["difference"] != "mean-100" or
                (r["codec"], "auto-mean") not in groups[r["cube"]]]
    for include_xz, prefix in ((False, "bitpack_auto"), (True, "bitpack_xz")):
        selected = [r for r in standard if include_xz or r["codec"] != "xz"]
        data = {c: fig.cases(selected, c) for c in CAMERAS}
        for op in fig.OPS:
            fig.relative(target, prefix + "_rice_" + op, data, op, f"{op.title()} time vs. CFITSIO Rice")
        timed = {c: {k: pair for k, pair in g.items() if not k[0].endswith("rice")} for c, g in data.items()}
        title = "Full camera cubes    ·    Log time scale" if include_xz else "Camera results"
        fig.timing(target, prefix, timed, title, logarithmic=include_xz)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--pdf", type=Path, help="Assemble the seven-page report with pdfunite")
    args = parser.parse_args()
    render(args.out)
    if args.pdf:
        subprocess.run(["pdfunite", *(args.out / f"{name}.pdf" for name in REPORT), args.pdf], check=True)
