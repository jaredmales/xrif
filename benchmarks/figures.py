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
# Display order is shared by every legend, table and bar chart. Filter it to the
# methods present in each comparison, independently of the order of the CSV rows.
CODEC = {
    "stock-rice": "CFITSIO Rice", "jxl": "JPEG XL e1", "astronomy": "QT26",
    "jpeg-ls": "JPEG-LS", "jpeg2000": "JPEG 2000", "bzip2": "bzip2",
    "xrif-rice": "XRIF Rice", "lz4": "LZ4", "lz4hc": "LZ4HC", "zstd": "Zstd",
    "zlib": "zlib", "zlib-adaptive": "Adaptive zlib", "hybrid": "Hybrid", "xz": "XZ 1",
}
CODEC_ORDER = {codec: i for i, codec in enumerate(CODEC)}
METHOD_ORDER = ("auto", "mean-100", "mean-fixed2", "mean-fixed9", "mean-paeth",
                "previous", "pixell", "fixed2", "fixed9", "paeth", "mean", "mean-0",
                "bytepack", "renibble", "bitpack", "none", "adjacent")
# Use the same glyphs on the axes and in each table row. Keep the archived CSV keys stable.
# Reserve red tones for XRIF. Keep QT26 green and the other image codecs cool or neutral.
EXTERNAL = {"jxl": BLUE, "astronomy": "#197d32", "jpeg-ls": "#007991",
            "jpeg2000": "#4946a5", "bzip2": "#586675"}
COLORS = {"stock-rice": INK, "xrif-rice": "#751029", "lz4": "#de4939", "lz4hc": "#a11432",
          "zstd": "#901427", "zlib": "#ba2434", "zlib-adaptive": "#c63126", "hybrid": "#780f21",
          "xz": "#b01949", **EXTERNAL}
MARKERS = {"stock-rice": "*", "xrif-rice": "D", "lz4": "^", "lz4hc": "v", "zstd": "P",
           "zlib-adaptive": "s", "hybrid": "X", "xz": "p", **dict.fromkeys(EXTERNAL, "o")}
# Distinguish the twelve packed series by outline even in monochrome.
PACKING = {
    "lz4": {"bytepack": ">", "renibble": "<", "bitpack": "^"},
    "zstd": {"bytepack": "v", "renibble": "h", "bitpack": "P"},
    "zlib": {"bytepack": (3, 0, 45), "renibble": "p", "bitpack": "d"},
    "zlib-adaptive": {"bytepack": (3, 0, 135), "renibble": "X", "bitpack": "s"},
}
OPS = ("encode", "decode")
plt.rcParams.update({"font.size": 10, "text.color": INK, "axes.labelcolor": MUTED, "axes.titlecolor": INK,
                     "axes.spines.top": False, "axes.spines.right": False, "axes.edgecolor": GRID,
                     "xtick.color": MUTED, "ytick.color": MUTED, "axes.axisbelow": True, "grid.color": GRID,
                     "axes.titleweight": "bold", "pdf.fonttype": 42})


def legend_key(key):
    """Group variants by codec, keeping the AUTO slot independent of the selected predictor."""
    codec, method = key
    mode = "auto" if method.startswith("auto-") else method
    rank = METHOD_ORDER.index(mode) if mode in METHOD_ORDER else len(METHOD_ORDER)
    return CODEC_ORDER[codec], rank, method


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


def label(key, compact=False):
    codec, predictor = key
    suffix = {"none": "", "adjacent": "", "mean-100": "MEAN 100", "mean-0": "MEAN"}.get(
        predictor, predictor.replace("auto-", "").upper())
    if predictor.startswith("auto-"):
        suffix = "AUTO" if compact else f"AUTO ({suffix})"
    return (CODEC[codec] + "  " + suffix).strip()


def symbol(key, workers, fixed=False):
    """Return Matplotlib marker properties for one series and worker count."""
    codec, method = key
    if fixed and codec in PACKING:
        marker = PACKING[codec][method] if method != "none" else (4, 0, 22.5)
    elif method == "fixed9":
        marker = "v"
    else:
        marker = MARKERS[codec]
    color = COLORS[codec]
    return dict(marker=marker, linestyle="none", mec=color, mfc="white" if workers == 4 else color,
                mew=1.45, ms=13 if marker == "*" else 8, zorder=5 if marker == "*" else 3)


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


def table(ax, rows, heading, widths, symbols=None):
    """Draw a full-axis table with optional Matplotlib markers beside the series labels."""
    ax.set_axis_off()
    first_text = 1 if symbols else 0
    if symbols:
        require(len(symbols) == len(rows), "Expected a marker key for each table row")
        widths = [.092] + [.908 * w for w in widths]
        heading = [""] + heading
        rows = [[""] + row for row in rows]
    tab = ax.table(cellText=rows, colLabels=heading, colWidths=widths, bbox=(0, 0, 1, 1), cellLoc="right")
    tab.auto_set_font_size(False)
    tab.set_fontsize(9.5)
    for (i, j), cell in tab.get_celld().items():
        cell.set_linewidth(0)
        cell.set_facecolor("#e2ecf3" if not i else ("#f2f6fa" if i % 2 else "white"))
        cell.set_text_props(ha="left" if j == first_text else "right", weight="bold" if not i else "normal")
    if symbols:
        for i, markers in enumerate(symbols, 1):
            y = 1 - (i + .5) / (len(rows) + 1)
            for j, style in enumerate(markers):
                x = widths[0] * (j + .5) / len(markers)
                ax.plot(x, y, transform=ax.transAxes, **style)


def time_points(ax, series, title, labels, keys):
    """Keep slow codecs visible alongside the short timings on a logarithmic axis."""
    ax.set_xscale("log")
    for i, (key, times) in enumerate(zip(keys, zip(*series))):
        ax.plot(times, [i, i], color=COLORS[key[0]], lw=1, alpha=.5)
        for w, value in zip((1, 4), times):
            ax.plot(value, i, **symbol(key, w))
    ax.set_yticks(range(len(labels)), labels)
    ax.set_ylim(len(labels)-.5, -.5)
    ax.margins(x=.1)
    ax.grid(axis="x")
    ax.set_title(title, loc="left")
    ax.xaxis.set_major_locator(LogLocator(subs=(1, 2, 5)))
    ax.xaxis.set_major_formatter(FuncFormatter(lambda x, _: f"{x/1000:g}k" if x >= 1000 else f"{x:g}"))
    ax.tick_params(axis="x", labelsize=9)


def timing(target, stem, data, title, logarithmic=False):
    n = max(map(len, data.values()))
    fig, axes = plt.subplots(3, 3, figsize=(15, 4 + n*1.05), width_ratios=(1, 1, 1.65))
    fig.subplots_adjust(left=.175, right=.99, top=.93, bottom=.066, wspace=.18, hspace=.4)
    for (cube, group), row in zip(data.items(), axes):
        group = {key: group[key] for key in sorted(group, key=legend_key)}
        labels = list(map(label, group))
        for idx, op in enumerate(OPS):
            values = [[milliseconds(pair[w], op) for pair in group.values()] for w in (1, 4)]
            heading = f"{CAMERA[cube]}   /   {op.title()} (ms)" if not idx else "Decode (ms)"
            ticks = labels if not idx else [""] * n
            if logarithmic:
                time_points(row[idx], values, heading, ticks, group)
            else:
                paired_bars(row[idx], values, heading, ticks)
        cells = [[*(format(milliseconds(p[w], op), ".2f" if milliseconds(p[w], op)<1000 else ".0f") for op in OPS for w in (1, 4)),
                  f"{int(p[1]['payload_bytes']):,}", f"{fraction(p[1]):.2%}"] for p in group.values()]
        symbols = [[symbol(key, w) for w in (1, 4)] for key in group] if logarithmic else None
        table(row[2], cells, ["Enc 1", "Enc 4", "Dec 1", "Dec 4", "Bytes", "Raw %"], [.14]*4 + [.27, .17], symbols)
    note = "Filled  1 worker     Open  4 workers     /     Blue  JPEG XL     Red  XRIF" if logarithmic else (
        "Blue  1 worker     •     Green  4 workers")
    save(fig, target, stem, title, note + "     /     Median times in ms, including transforms")


def relative(target, stem, data, op, title, fixed=False):
    jpeg = stem == "jxl"
    # Split only when the same codec appears with both AUTO and explicit MEAN-100.
    split = not fixed and any(mode.startswith("auto-") and (codec, "mean-100") in group
                              for group in data.values() for codec, mode in group)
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
        elif jpeg or split:
            region = ax.get_subplotspec().subgridspec(1, 2, wspace=.18)
            ax.remove()
            ax = fig.add_subplot(region[0])
            detail = fig.add_subplot(region[1], sharey=ax, sharex=ax if split else None)
            detail.tick_params(labelleft=False)
            detail.set_title("MEAN-100" if split else "Decode", loc="left")
        ax.set_xscale("log")
        ax.grid()
        ax.axvline(1, color=MUTED, lw=1, ls="--")
        if split:
            selected = {mode[5:].upper() for _, mode in group if mode.startswith("auto-")}
            subtitle = "AUTO" + (f" ({next(iter(selected))})" if len(selected) == 1 else "")
            info.set_title(f"CFITSIO Rice    /    {reference:.2f} ms", loc="left")
        else:
            subtitle = "Encode" if jpeg else f"CFITSIO Rice   {reference:.2f} ms"
        ax.set_title(f"{CAMERA[cube]}   /   {subtitle}", loc="left")
        rows, symbols = [], []
        for key in sorted(group, key=legend_key):
            pair = group[key]
            codec, mode = key
            markers = [symbol(key, w, fixed) for w in sorted(pair)]
            symbols.append(markers)
            ratios = [milliseconds(r, op) / reference for _, r in sorted(pair.items())]
            y = fraction(pair[1])

            def draw(panel, values):
                panel.plot(values, [y]*len(values), color=COLORS[codec], lw=1, alpha=.48)
                for x, style in zip(values, markers):
                    panel.plot(x, y, **style)

            if not split or mode != "mean-100":
                draw(ax, ratios)
            if split and not mode.startswith("auto-"):
                draw(detail, ratios)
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
                rows.append([label(key, compact=split), f"{ratios[0]:.3g}×", f"{ratios[1]:.3g}×" if len(ratios)>1 else "—",
                             f"{y:.2%}", f"{delta:+.1%}"])
        for panel in dict.fromkeys([ax, detail]):
            if panel != ax:
                panel.set_xscale("log")
                panel.grid()
                panel.axvline(1, color=MUTED, lw=1, ls="--")
            panel.yaxis.set_major_formatter(PercentFormatter(1, decimals=1))
            wide = panel.get_xlim()[1] / panel.get_xlim()[0] > 200
            panel.xaxis.set_major_locator(LogLocator(subs=(1, 3) if split and wide else (1, 2, 5)))
            panel.xaxis.set_major_formatter(FuncFormatter(lambda x, _: f"{x:g}×"))
            panel.set(xlabel="Time / CFITSIO Rice time", ylabel="Payload / raw" if panel == ax or fixed else "")
            panel.margins(.1, .12)
            if split or jpeg:
                panel.tick_params(axis="x", labelsize=9)
        if jpeg:
            table(info, rows, ["Method (MiB/s)", "Enc 1", "Enc 4", "Dec 1", "Dec 4", "Raw %"], [.37]+[.126]*5, symbols)
        else:
            table(info, rows, ["Codec and method", "1 worker", "4 workers", "Fraction", "Δ Rice"],
                  [.4, .15, .15, .15, .15], symbols)
    note = "Filled  1 worker     Open  4 workers     /     Star  CFITSIO Rice     Red  XRIF"
    if jpeg:
        note += "     /     Throughput in raw MiB/s"
    if split:
        note += "     /     Both panels include the same comparison codecs"
    save(fig, target, stem, title, note)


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
    ordered = sorted(groups, key=lambda k: (k[0], CODEC_ORDER[k[1]], int(k[2])))
    for ax, op in zip(axes, OPS):
        labels = []
        for i, (cube, codec, worker) in enumerate(ordered):
            group = groups[cube, codec, worker]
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
    colors = {"zstd": BLUE, "lz4": TEAL, "zlib": "#b05113", "zlib-adaptive": "#7353a5"}
    for j, codec in enumerate(sorted(colors, key=CODEC_ORDER.get)):
        values = [int(r[codec.replace("-", "_")+"_bytes"]) / int(r["plane_bytes"]) for r in data]
        ax.bar([i+(j-1.5)*.21 for i in range(16)], values, width=.2, label=CODEC[codec], color=colors[codec])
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
        relative(target, "jxl", {c: cases(rows, c) for c in CAMERA}, "encode", "Lossless JPEG XL effort 1    /    Time vs. CFITSIO Rice")
    if suite in ("auto", "bitpack", "cameras", "archive"):
        rows = read(target, "bitpack_auto")
        rice = [] if any(r["codec"] == "stock-rice" for r in rows) else read(target, "rice")
        require(len(rows + rice) in (39, 69), "Incomplete BITPACK comparison")
        groups = {c: cases(rows + rice, c) for c in CAMERA}
        xr = {c: {k: v for k, v in g.items() if not k[0].endswith("rice")} for c, g in groups.items()}
        timing(target, "bitpack_auto", xr, "BITPACK    /    Camera results")
        for op in OPS:
            relative(target, "bitpack_auto_rice_"+op, groups, op, f"BITPACK    /    {op.title()} time vs. CFITSIO Rice")
    if suite in ("cameras", "archive"):
        rice = read(target, "rice")
        for suffix in ("", "_pixell"):
            data = {}
            for cube in CAMERA:
                stem = cube + "_rice" + suffix
                data[cube] = cases(read(target, stem), cube, fixed=True)
                group = {**data[cube], **cases(rice, cube)}
                mode = "PIXELL" if suffix else "PREVIOUS"
                relative(target, stem, {cube: group}, "encode", f"{CAMERA[cube]}    /    {mode} encode time vs. CFITSIO Rice", True)
            adaptive(target, suffix, data)
