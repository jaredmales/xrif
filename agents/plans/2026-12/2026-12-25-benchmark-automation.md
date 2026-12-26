# Benchmark automation and integrated Rice comparisons

## Scope and rationale

The [benchmark framework](2026-12-23-benchmark-framework.md) standardized a single verified case. Sweeps still required local shell loops, timing summaries and manual joins. The camera figures compared stock Rice with a prototype whose four-worker decoder needed a separate restart index. The [production codec](2026-12-25-chunked-rice.md) now carries everything needed for independent decoding.

Keep the opt-in C11 runner as the measurement boundary. Put case selection, revision pairing, summaries and plotting in optional Python scripts. Retain stock CFITSIO Rice as the single-worker denominator. Retire the indexed series and use the public XRIF encoder and decoder at both worker counts. Keep the shared optimized stream code used by method 150 and the separate byte-compatibility experiment. The historical measurements through commit `1b22fdf` describe that earlier comparison.

## Implementation

1. [The runner](../../../benchmarks/xrif_backend.c) exposes the bundled LZ4HC level 9 and FastLZ level 1 methods. Check settings through public accessors and report the versions and levels in the existing CSV v1 fields.
2. Keep `--handles single` as the default. With `--handles persistent`, configure a second XRIF handle for decoding. The handles run sequentially, so the decoder borrows the encoder's raw and reorder buffers. Transfer length and the concrete automatic predictor outside the timers. Release the borrower first even on errors. Report `persistent_handles` separately from `single_handle_switch`. A single available handle still supports the default. Comparison backends reject this option.
3. A single [Rice table](../../../benchmarks/plots/rice.csv) holds the star and both diamonds for each cube. Use a filled diamond for one XRIF worker and an open diamond for four. Count every byte in the chunk directory. Only XRIF's two sizes must agree. Normalize each operation by the matching stock median. The six fixed-predictor figures share these measurements and use the existing 28 other rows per figure.

## Camera run

Measured on AC with the performance profile on an i9-12900HK, Linux x86-64, December 25, 21:37–21:44 MST. GCC 15.2 Release, OpenMP, CFITSIO, LZ4 1.8.3, zlib 1.3.1 and Zstd 1.5.7. The build was `1b22fdf` plus the runner and BITPACK changes here. The `auto` suite used CPU 2 for serial cases, CPUs 2, 4, 6 and 8 for four-worker cases, close binding and passive waiting. One verified warm-up and six measured iterations per case. Both XRIF Rice and automatic BITPACK used the default single handle. The automatic cases selected PREVIOUS on PWFS1 and PIXELL on PWFS2 and science.

Each time below is the XRIF median divided by the **single-worker stock Rice** median for that cube and direction. The size change is relative to the stock payload.

| Cube | Encode 1 | Encode 4 | Decode 1 | Decode 4 | Stock bytes | XRIF bytes | Change |
|---|---:|---:|---:|---:|---:|---:|---:|
| PWFS1 | 0.326× | 0.100× | 0.605× | 0.187× | 8,089,500 | 8,090,205 | +0.0087% |
| PWFS2 | 0.320× | 0.096× | 0.601× | 0.179× | 404,633,760 | 404,675,194 | +0.0102% |
| Science | 0.300× | 0.090× | 0.631× | 0.186× | 550,890,846 | 550,941,809 | +0.0093% |

All 198 measured round trips verified, and all 33 sizes matched their earlier counterparts. The 156 unique fixed-predictor and control cases reuse the [earlier](2026-12-25-ac-camera-benchmarks.md) [adaptive](2026-12-25-adaptive-camera-plots.md) and [PIXELL](2026-12-25-pixell-camera-plots.md) AC measurements. Rechecked them against their original CSV v1 samples. The fixed plots now divide by the new stock medians. Small differences between separate runs may reflect clock and load changes.

## Portability, checks and follow-up

- Big-endian QEMU s390x exposed six BITPACK failures with one and ten frames. The encoder used the first byte of a native 16-bit value as its least significant byte. The decoder reads planes by significance. Select low and high bytes with a mask and shift in [the encoder](../../../src/xrif_reorder_bitpack.c). This preserves little-endian output. Packed words remain native order. This correction makes no new guarantee of cross-endian file interchange.
- All 16 transform checks passed on s390x after the fix. On both s390x and MinGW-w64 under Wine, 18 measured serial round trips each covered the two handle modes for LZ4, LZ4HC, FastLZ and XRIF Rice, plus stock Rice. Both modes produced matching sizes within each platform. The regression uses 120 × 120 × 10 noise with native fingerprints `23ec3db4c453d208` (big) and `12cad76b7a652786` (little). Native Windows timing and physical big-endian performance remain unverified.
