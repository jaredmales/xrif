"""Render verified XRIF camera measurements with a headless Matplotlib backend."""

import csv
from collections import defaultdict
from statistics import median

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
from matplotlib.ticker import FuncFormatter, LogLocator, MaxNLocator, PercentFormatter

from sweep import CAMERAS, require

INK, MUTED, GRID = "#132e46", "#476179", "#dce5ed"
BLUE, TEAL = "#205dab", "#008673"
CAMERA = dict(zip(CAMERAS, ("PWFS1", "PWFS2", "Science")))
CODEC = {"stock-rice": "Stock Rice", "xrif-rice": "XRIF Rice", "lz4": "LZ4", "lz4hc": "LZ4HC",
         "zstd": "Zstd", "zlib": "zlib", "zlib-adaptive": "Adaptive zlib", "hybrid": "Hybrid", "jxl": "JPEG XL e1"}
COLORS = dict(zip(CODEC, (INK, BLUE, "#ca4738", TEAL, "#7150ab", "#c0770c", "#a53377", "#407941", "#576371")))
OPS = ("encode", "decode")
plt.rcParams.update({"font.size": 10, "text.color": INK, "axes.labelcolor": MUTED, "axes.titlecolor": INK,
                     "axes.spines.top": False, "axes.spines.right": False, "axes.edgecolor": GRID,
                     "xtick.color": MUTED, "ytick.color": MUTED, "axes.axisbelow": True, "grid.color": GRID,
                     "axes.titleweight": "bold", "pdf.fonttype": 42})


def read(target, stem):
    with (target / (stem + ".csv")).open(newline="", encoding="utf-8") as src:
        return list(csv.DictReader(src, strict=True))


def save(fig, target, stem, title, note):
    fig.suptitle(title, x=.04, ha="left", fontsize=19, weight="bold")
    fig.text(.04, .018, note, color=MUTED)
    for fmt in ("png", "pdf"):
        fig.savefig(target / f"{stem}.{fmt}", dpi=160, bbox_inches="tight", pad_inches=.23)
    plt.close(fig)


def cases(rows, cube, fixed=False):
    """Group equal payloads and check the full-cube fingerprint before pairing workers."""
    result = defaultdict(dict)
    _, w, h, frames, fingerprint = CAMERAS[cube]
    for r in rows:
        if r.get("cube", cube) != cube:
            continue
        require(r["input_fnv1a64"] == fingerprint and int(r["raw_bytes"]) == 2*w*h*frames,
                f"Unexpected camera input for {cube}")
        key = (r["series"], r["method"]) if fixed else (r["codec"], r["difference"])
        worker = int(r["workers"])
        pair = result[key]
        require(worker in (1, 4) and worker not in pair, f"Duplicate or unexpected worker for {key}")
        require(float(r["payload_bytes"]) > 0 and all(float(r[f"median_{op}_ns"]) > 0 for op in OPS),
                f"Invalid measurement for {key}")
        pair[worker] = r
    for key, pair in result.items():
        single = key[0] == "stock-rice" or (fixed and key[1] == "none")
        require(set(pair) == ({1} if single else {1, 4}), f"Missing worker for {key}")
        require(len({row["payload_bytes"] for row in pair.values()}) == 1, f"Unequal payloads for {key}")
    require(result, f"No data for {cube}")
    return result


def label(key):
    codec, predictor = key
    suffix = {"none": "", "adjacent": "", "mean-100": "MEAN 100", "mean-0": "MEAN"}.get(
        predictor, predictor.replace("auto-", "").upper())
    return (CODEC[codec] + "  " + suffix).strip()


def milliseconds(row, op):
    return float(row[f"median_{op}_ns"]) / 1e6


def fraction(row):
    return int(row["payload_bytes"]) / int(row["raw_bytes"])


def paired_bars(ax, series, title, labels, colors=(BLUE, TEAL)):
    for idx, (values, color) in enumerate(zip(series, colors)):
        y = [i + (idx - .5) * .34 for i in range(len(labels))]
        ax.barh(y, values, height=.27, color=color)
    ax.set_yticks(range(len(labels)), labels)
    ax.set_ylim(len(labels)-.5, -.5)
    ax.grid(axis="x")
    ax.set_title(title, loc="left")


def table(ax, rows, heading, widths):
    ax.set_axis_off()
    tab = ax.table(cellText=rows, colLabels=heading, colWidths=widths, bbox=(0, 0, 1, 1), cellLoc="right")
    tab.auto_set_font_size(False)
    tab.set_fontsize(9.5)
    for (i, j), cell in tab.get_celld().items():
        cell.set_linewidth(0)
        cell.set_facecolor("#e2ecf3" if not i else ("#f2f6fa" if i % 2 else "white"))
        cell.set_text_props(ha="right" if j else "left", weight="bold" if not i else "normal")


def timing(target, stem, data, title):
    n = max(map(len, data.values()))
    fig, axes = plt.subplots(3, 3, figsize=(15, 4 + n*1.05), width_ratios=(1, 1, 1.65))
    fig.subplots_adjust(left=.175, right=.99, top=.93, bottom=.066, wspace=.18, hspace=.4)
    for (cube, group), row in zip(data.items(), axes):
        labels = list(map(label, group))
        for idx, op in enumerate(OPS):
            values = [[milliseconds(pair[w], op) for pair in group.values()] for w in (1, 4)]
            paired_bars(row[idx], values, f"{CAMERA[cube]}   /   {op.title()} (ms)" if not idx else "Decode (ms)",
                        labels if not idx else [""] * n)
        cells = [[*(format(milliseconds(p[w], op), ".2f" if milliseconds(p[w], op)<1000 else ".0f") for op in OPS for w in (1, 4)),
                  f"{int(p[1]['payload_bytes']):,}", f"{fraction(p[1]):.2%}"] for p in group.values()]
        table(row[2], cells, ["Enc 1", "Enc 4", "Dec 1", "Dec 4", "Bytes", "Raw %"], [.14]*4 + [.27, .17])
    save(fig, target, stem, title, "Blue  1 worker     •     Green  4 workers     /     Median times in ms, including transforms")


def relative(target, stem, data, op, title, fixed=False):
    jpeg = stem == "jxl"
    fig, axes = plt.subplots(len(data), 2, figsize=(16, 1.8 + len(data)*(9 if fixed else 4.6)),
                             width_ratios=(1.15, 1), squeeze=False)
    fig.subplots_adjust(left=.07, right=.985, top=.92 if not fixed else .87, bottom=.09 if not fixed else .14,
                        wspace=.13, hspace=.35)
    for (cube, group), (ax, info) in zip(data.items(), axes):
        reference = milliseconds(group["stock-rice", "adjacent"][1], op)
        detail = ax
        if fixed:
            region = ax.get_subplotspec().subgridspec(2, 1, hspace=.4)
            ax.remove()
            ax = fig.add_subplot(region[0])
            detail = fig.add_subplot(region[1])
            detail.set_title("Packed cases and Rice", loc="left")
        elif jpeg:
            region = ax.get_subplotspec().subgridspec(1, 2, wspace=.32)
            ax.remove()
            ax = fig.add_subplot(region[0])
            detail = fig.add_subplot(region[1])
            detail.set_title("Decode", loc="left")
        ax.set_xscale("log")
        ax.grid()
        ax.axvline(1, color=MUTED, lw=1, ls="--")
        ax.set_title(f"{CAMERA[cube]}   /   Encode" if jpeg else
                     f"{CAMERA[cube]}     /     Stock Rice   {reference:.2f} ms", loc="left")
        rows = []
        for key, pair in group.items():
            codec, mode = key
            marker = {"stock-rice": "*", "xrif-rice": "D", "jxl": "v", "lz4hc": "v"}.get(codec)
            if not marker:
                marker = {"bytepack": "o", "renibble": "^", "bitpack": "s", "none": "X",
                          "mean-100": "s"}.get(mode, "o")
            color = COLORS[codec]
            ratios = [milliseconds(r, op) / reference for _, r in sorted(pair.items())]
            y = fraction(pair[1])
            def draw(panel, values):
                panel.plot(values, [y]*len(values), color=color, lw=1, alpha=.48)
                for j, x in enumerate(values):
                    panel.plot(x, y, marker=marker, mec=color, mfc=color if not j else "white", mew=1.5,
                               ms=13 if marker == "*" else 7, zorder=5 if marker == "*" else 3)

            draw(ax, ratios)
            if jpeg:
                base = milliseconds(group["stock-rice", "adjacent"][1], "decode")
                draw(detail, [milliseconds(pair[w], "decode") / base for w in sorted(pair)])
                rates = [f"{int(pair[w]['raw_bytes'])*1000/2**20/milliseconds(pair[w], op_):.1f}" if w in pair else "—"
                         for op_ in OPS for w in (1, 4)]
                rows.append([label(key), *rates, f"{y:.2%}"])
            else:
                if fixed and (mode != "none" or codec == "xrif-rice"):
                    draw(detail, ratios)
                delta = y/fraction(group["stock-rice", "adjacent"][1])-1
                rows.append([label(key), f"{ratios[0]:.3g}×", f"{ratios[1]:.3g}×" if len(ratios)>1 else "—",
                             f"{y:.2%}", f"{delta:+.1%}"])
        for panel in dict.fromkeys([ax, detail]):
            if panel != ax:
                panel.set_xscale("log")
                panel.grid()
                panel.axvline(1, color=MUTED, lw=1, ls="--")
            panel.yaxis.set_major_formatter(PercentFormatter(1, decimals=1))
            panel.xaxis.set_major_locator(LogLocator(subs=(1, 2, 5)))
            panel.xaxis.set_major_formatter(FuncFormatter(lambda x, _: f"{x:g}×"))
            panel.set(xlabel="Time / stock Rice time", ylabel="Payload / raw" if panel == ax or fixed else "")
            panel.margins(.1, .12)
        if jpeg:
            table(info, rows, ["MiB/s", "Enc 1", "Enc 4", "Dec 1", "Dec 4", "Raw %"], [.37]+[.126]*5)
        else:
            table(info, rows, ["Codec and method", "1 worker", "4 workers", "Fraction", "Δ Rice"],
                  [.4,.15,.15,.15,.15])
        for i, key in enumerate(group, 1):
            info.tables[0][i, 0].get_text().set_color(COLORS[key[0]])
    marks = "Circles  BYTEPACK    Triangles  RENIBBLE    Squares  BITPACK" if fixed else "Circles  AUTO    Squares  MEAN 100"
    if jpeg:
        marks = "Triangles  JPEG XL    Circles  LZ4    /    Raw MiB per second"
    save(fig, target, stem, title, "★ Stock Rice    ◆ XRIF Rice     /     Filled  1 worker     Open  4 workers     /     " + marks)


def adaptive(target, suffix, data):
    labels, gains, rows = [], [[], []], []
    for cube, group in data.items():
        for method in ("bytepack", "renibble", "bitpack"):
            labels.append(f"{CAMERA[cube]}   {method.upper()}")
            normal, adaptive = (group[c, method] for c in ("zlib", "zlib-adaptive"))
            for values, w in zip(gains, (1, 4)):
                values.append(milliseconds(normal[w], "encode") / milliseconds(adaptive[w], "encode"))
            rows.append([*(f"{v[-1]:.2f}×" for v in gains),
                         *(f"{milliseconds(p[4], 'encode'):.2f}" for p in (normal, adaptive)),
                         f"{fraction(adaptive[4])/fraction(normal[4])-1:+.2%}"])
    fig, (ax, info) = plt.subplots(1, 2, figsize=(14, 6))
    fig.subplots_adjust(left=.18, right=.99, top=.8, bottom=.14)
    paired_bars(ax, gains, "Encode speedup", labels)
    ax.axvline(1, color=INK, ls="--")
    table(info, rows, ["1 worker", "4 workers", "zlib ms", "Adaptive ms", "Δ bytes"], [.18,.2,.18,.24,.2])
    save(fig, target, "zlib_adaptive"+suffix, "Adaptive zlib    /    " + ("PIXELL" if suffix else "PREVIOUS"),
         "Blue  1 worker    •    Green  4 workers     /     Time columns use four workers. Values above 1× indicate faster encoding.")


def optimization(target, stem):
    paired = stem == "mean_interleaved"
    groups = defaultdict(dict)
    for r in read(target, stem):
        key = (r["cube"], r["codec"], r["workers"])
        idx = r["difference"], r.get("round", "0")
        require(idx not in groups[key], "Repeated mean measurement")
        groups[key][idx] = r
    require(len(groups) == 12, "Missing mean cases")
    fig, axes = plt.subplots(1, 2, figsize=(14, 8))
    fig.subplots_adjust(left=.22, top=.84, bottom=.13)
    modes = ["mean-fused", "mean-tiled", "mean" if paired else "mean-0"]
    for ax, op in zip(axes, OPS):
        labels = []
        for i, ((cube, codec, worker), group) in enumerate(sorted(groups.items())):
            require(len({r["payload_bytes"] for r in group.values()}) == 1, "Inconsistent mean payload")
            labels.append(f"{CAMERA[cube]}   {CODEC[codec]}    {worker}w")
            field = op+"_ns" if paired else "median_"+op+"_ns"
            for j, mode in enumerate(modes):
                delta = median(float(group[mode, str(k)][field]) / float(group["mean-staged", str(k)][field])-1
                               for k in (range(1, 13) if paired else [0]))
                ax.barh(i + (j-1)*.24, delta, height=.2, color=[BLUE, TEAL, "#cd7034"][j],
                        label=mode.upper() if not i else None)
        ax.set_yticks(range(len(labels)), labels if ax == axes[0] else [""]*len(labels))
        ax.invert_yaxis()
        ax.axvline(0, color=INK)
        ax.xaxis.set_major_locator(MaxNLocator(5))
        ax.xaxis.set_major_formatter(PercentFormatter(1))
        ax.grid(axis="x")
        ax.set_title(op.title()+" time change", loc="left")
    axes[1].legend(ncol=3, loc="lower right", bbox_to_anchor=(1, 1.06), frameon=False)
    save(fig, target, stem, "MEAN    /    Time relative to the staged implementation",
         ("Median of 12 paired changes" if paired else "Change in median time") + "    •    Negative values indicate less time")


def bitplanes(target):
    stem = "pwfs2_bitplanes_pixell"
    data = read(target, stem)
    require([int(r["plane"]) for r in data] == list(range(16)), "Expected 16 planes")
    fig, ax = plt.subplots(figsize=(14, 6))
    fig.subplots_adjust(top=.8, bottom=.18)
    for j, codec in enumerate(("zstd", "lz4", "zlib", "zlib-adaptive")):
        values = [int(r[codec.replace("-", "_")+"_bytes"]) / int(r["plane_bytes"]) for r in data]
        ax.bar([i+(j-1.5)*.21 for i in range(16)], values, width=.2, label=CODEC[codec], color=COLORS[codec])
    ax.yaxis.set_major_formatter(PercentFormatter(1))
    ax.set_xticks(range(16))
    ax.grid(axis="y")
    ax.legend(ncol=4, loc="lower right", bbox_to_anchor=(1, 1), frameon=False)
    ax.set(xlabel="Bit plane", ylabel="Payload / plane size")
    save(fig, target, stem, "PWFS2    /    Compression by bit plane", "PIXELL and BITPACK    •    Each plane compressed separately")


def render(target, suite):
    if suite == "archive":
        bitplanes(target)
    if suite in ("mean-optimization", "archive"):
        optimization(target, "mean_interleaved" if suite == "archive" else "mean_optimization")
    if suite in ("mean", "mean-optimization", "archive"):
        rows = read(target, "mean")
        require(len(rows) == 36, "Expected 36 mean cases")
        timing(target, "mean", {c: cases(rows, c) for c in CAMERA}, "BITPACK    /    Temporal and spatial prediction")
    if suite in ("jxl", "archive"):
        rows = read(target, "jxl")
        require(len(rows) == 21, "Expected 21 JPEG XL cases")
        relative(target, "jxl", {c: cases(rows, c) for c in CAMERA}, "encode", "Lossless JPEG XL effort 1    /    Time vs. Rice")
    if suite in ("auto", "bitpack", "cameras", "archive"):
        rows = read(target, "bitpack_auto")
        rice = [] if any(r["codec"] == "stock-rice" for r in rows) else read(target, "rice")
        require(len(rows + rice) in (39, 69), "Incomplete BITPACK comparison")
        groups = {c: cases(rows + rice, c) for c in CAMERA}
        xr = {c: {k: v for k, v in g.items() if not k[0].endswith("rice")} for c, g in groups.items()}
        timing(target, "bitpack_auto", xr, "BITPACK    /    Camera results")
        for op in OPS:
            relative(target, "bitpack_auto_rice_"+op, groups, op, f"BITPACK    /    {op.title()} time vs. Rice")
    if suite in ("cameras", "archive"):
        rice = read(target, "rice")
        for suffix in ("", "_pixell"):
            data = {}
            for cube in CAMERA:
                stem = cube + "_rice" + suffix
                data[cube] = cases(read(target, stem), cube, fixed=True)
                group = {**data[cube], **cases(rice, cube)}
                mode = "PIXELL" if suffix else "PREVIOUS"
                relative(target, stem, {cube: group}, "encode", f"{CAMERA[cube]}    /    {mode} encode time vs. Rice", True)
            adaptive(target, suffix, data)
