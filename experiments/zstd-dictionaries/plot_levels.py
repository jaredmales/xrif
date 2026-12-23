"""Plot the full camwfs sweep from the summary CSV, with the same level axis in each panel."""

import csv
import sys
from pathlib import Path

from matplotlib import pyplot as plt
from matplotlib import ticker

with Path(sys.argv[1]).open() as stream:
    rows = list(csv.DictReader(stream))
levels = [-1, *range(1, 23)]
ink = "#19364b"
plt.rcParams.update({"svg.fonttype": "none", "svg.hashsalt": "camwfs", "text.color": ink,
                     "xtick.color": ink, "ytick.color": ink, "font.size": 10})
fig, axes = plt.subplots(3, 1, figsize=(10, 8), sharex=True)
fig.subplots_adjust(left=.09, right=.97, top=.815, bottom=.095, hspace=.45)
fig.text(.07, .945, "Zstandard levels on camwfs", fontsize=19, weight="bold")
fig.text(.07, .906, "One 120 × 120 × 512 cube    /    Previous-frame differencing and bytepack    /    Single thread")
for ax, key, title in zip(axes, ("encode_ms", "raw_pct", "decode_ms"),
                          ("Encode time in ms  ·  logarithmic scale", "Payload as a percentage of raw size",
                           "Decode time in ms")):
    ax.set_title(title, loc="left", weight="bold", fontsize=11, pad=9)
    for mode, splitter, label, color, marker in (
        ("ordinary", "auto", "Stock Zstd", ink, "o"),
        ("plane", "off", "Raw low bytes, first splitter off", "#c14a1b", "D"),
    ):
        series = [row for row in rows if row["mode"] == mode and row["splitter"] == splitter]
        assert [int(row["level"]) for row in series] == levels
        ax.plot(range(len(levels)), [float(row[key]) for row in series],
                color=color, label=label, marker=marker, markersize=4, lw=1.8)
    ax.spines[:].set_visible(False)
    ax.tick_params(length=0, pad=7)
    ax.grid(axis="y", color="#dae3eb")
    ax.margins(x=.015, y=.10)

axes[0].set_yscale("log")
axes[0].yaxis.set_major_locator(ticker.LogLocator(base=10, subs=(1, 3)))
axes[0].yaxis.set_major_formatter(ticker.StrMethodFormatter("{x:,.0f}"))
axes[0].minorticks_off()
axes[0].yaxis.set_minor_locator(ticker.NullLocator())
axes[1].yaxis.set_major_formatter(ticker.StrMethodFormatter("{x:.0f}%"))
axes[1].yaxis.set_major_locator(ticker.MultipleLocator(1))
axes[2].set_xticks(range(len(levels)), [str(i).replace("-", "−") for i in levels])
axes[2].set_xlabel("Zstandard compression level", labelpad=10, color=ink)
fig.legend(*axes[0].get_legend_handles_labels(), loc="center right", bbox_to_anchor=(.975, .86),
           ncol=2, frameon=False)
fig.savefig(sys.argv[2], metadata={"Date": None})
# Matplotlib leaves spaces before newlines in multiline SVG paths.
output = Path(sys.argv[2])
if output.suffix.lower() == ".svg":
    output.write_text("\n".join(line.rstrip() for line in output.read_text().splitlines()) + "\n")
