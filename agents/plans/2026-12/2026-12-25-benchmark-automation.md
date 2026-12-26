# Benchmark automation and integrated Rice comparisons

## Scope and rationale

The [benchmark framework](2026-12-23-benchmark-framework.md) standardized a single verified case. Sweeps still required local shell loops, timing summaries and manual joins. The camera figures compared stock Rice with a prototype whose four-worker decoder needed a separate restart index. The [production codec](2026-12-25-chunked-rice.md) now carries everything needed for independent decoding.

Keep the opt-in C11 runner as the measurement boundary. Put case selection, revision pairing, summaries and plotting in optional Python scripts. Retain stock CFITSIO Rice as the single-worker denominator. Retire the indexed series and use the public XRIF encoder and decoder at both worker counts. Keep the shared optimized stream code used by method 150 and the separate byte-compatibility experiment. The historical measurements through commit `1b22fdf` describe that earlier comparison.

## Implementation

1. [The runner](../../../benchmarks/xrif_backend.c) exposes the bundled LZ4HC level 9 and FastLZ level 1 methods. Check settings through public accessors and report the versions and levels in the existing CSV v1 fields.
2. Keep `--handles single` as the default. With `--handles persistent`, configure a second XRIF handle for decoding. The handles run sequentially, so the decoder borrows the encoder's raw and reorder buffers. Transfer length and the concrete automatic predictor outside the timers. Release the borrower first even on errors. Report `persistent_handles` separately from `single_handle_switch`. A single available handle still supports the default. Comparison backends reject this option.
3. [The sweep script](../../../benchmarks/sweep.py) expands presets or a JSON matrix, starts a fresh process per case and build, and alternates the first build across paired cases. Require a successful exit, a complete schema and sequence, positive sizes and times, consistent inputs, codec settings and worker counts, and verified samples. Reject changes in size or predictor across workers and handle modes within a build. Reject incompatible paired settings. Publish a new directory only when all cases pass.
4. Keep raw samples, per-case summaries, optional candidate/baseline ratios and environment metadata. Use the median of paired sums for round trips, inclusive quartiles for dispersion, raw MiB per median second for throughput and exact byte counts for payload changes. Record the compiler, command lines and shared library identities where available. Linux affinity uses the first N selected CPUs for N workers. Poll the power supply and profile before, during and after measurements. An unavailable mains reading fails an explicit AC requirement.
5. [The plot script](../../../benchmarks/plot.py) rechecks camera samples and recomputes medians. A single [Rice table](../../../benchmarks/plots/rice.csv) holds the star and both diamonds for each cube. Use a filled diamond for one XRIF worker and an open diamond for four. Count every byte in the chunk directory. Only XRIF's two sizes must agree. Normalize each operation by the matching stock median. The six fixed-predictor figures share these measurements and use the existing 28 other rows per figure.

See the [commands and matrix example](../../../benchmarks/README.md#automated-sweeps). The camera presets assume the [three full INT16 cubes](2026-12-25-bitpack-auto-benchmarks.md#method) with known little-endian fingerprints. Custom matrices support other data. The scripts never fetch a cube or silently drop an unavailable case.

## Camera run

Measured on AC with the performance profile on an i9-12900HK, Linux x86-64, December 25, 21:37–21:44 MST. GCC 15.2 Release, OpenMP, CFITSIO, LZ4 1.8.3, zlib 1.3.1 and Zstd 1.5.7. The build was `1b22fdf` plus the runner and BITPACK changes here. The `auto` suite used CPU 2 for serial cases, CPUs 2, 4, 6 and 8 for four-worker cases, close binding and passive waiting. One verified warm-up and six measured iterations per case. Both XRIF Rice and automatic BITPACK used the default single handle. The automatic cases selected PREVIOUS on PWFS1 and PIXELL on PWFS2 and science.

Each time below is the XRIF median divided by the **single-worker stock Rice** median for that cube and direction. The size change is relative to the stock payload.

| Cube | Encode 1 | Encode 4 | Decode 1 | Decode 4 | Stock bytes | XRIF bytes | Change |
|---|---:|---:|---:|---:|---:|---:|---:|
| PWFS1 | 0.326× | 0.100× | 0.605× | 0.187× | 8,089,500 | 8,090,205 | +0.0087% |
| PWFS2 | 0.320× | 0.096× | 0.601× | 0.179× | 404,633,760 | 404,675,194 | +0.0102% |
| Science | 0.300× | 0.090× | 0.631× | 0.186× | 550,890,846 | 550,941,809 | +0.0093% |

All 198 measured round trips verified, and all 33 sizes matched their earlier counterparts. The 156 unique fixed-predictor and control cases reuse the [earlier](2026-12-25-ac-camera-benchmarks.md) [adaptive](2026-12-25-adaptive-camera-plots.md) and [PIXELL](2026-12-25-pixell-camera-plots.md) AC measurements. Rechecked them against their original CSV v1 samples. The fixed plots now divide by the new stock medians. Small differences between separate runs may reflect clock and load changes. The complete 189-case sweep is available for a fresh run.

## Historical ratios

Both discrepancies in the original review reproduce by changing the dynamically loaded Zstd version. The archived Blosc executable identifies Blosc2 2.13.1. Repeated its level 9, two-byte shuffle, automatic block size workload with both Blosc2 2.13.1 and 2.23.0 on the PWFS1 physical pixels. Both versions gave the same result for each Zstd runtime. For PWFS2, ran the same XRIF binary on the entire cube with PREVIOUS, BITPACK and Zstd level −1. All cases decoded exactly.

| Workload | Raw bytes | Zstd 1.5.5 payload | Fraction | Zstd 1.5.7 payload | Fraction |
|---|---:|---:|---:|---:|---:|
| PWFS1 Blosc2 | 14,745,600 | 8,577,643 | 0.581709 | 8,576,657 | 0.581642 |
| PWFS2 XRIF | 864,000,000 | 442,179,227 | 0.511782 | 442,178,854 | 0.511781 |

The first column of fractions matches the saved results. The historical runtime cannot be established from the old files alone. Blosc2's library information reported its build-time Zstd 1.5.7 even with 1.5.5 loaded. This is why the Linux provenance includes resolved shared library paths and hashes.

## Portability, checks and follow-up

- Big-endian QEMU s390x exposed six BITPACK failures with one and ten frames. The encoder used the first byte of a native 16-bit value as its least significant byte. The decoder reads planes by significance. Select low and high bytes with a mask and shift in [the encoder](../../../src/xrif_reorder_bitpack.c). This preserves little-endian output. Packed words remain native order. This correction makes no new guarantee of cross-endian file interchange.
- All 16 transform checks passed on s390x after the fix. On both s390x and MinGW-w64 under Wine, 18 measured serial round trips each covered the two handle modes for LZ4, LZ4HC, FastLZ and XRIF Rice, plus stock Rice. Both modes produced matching sizes within each platform. The regression uses 120 × 120 × 10 noise with native fingerprints `23ec3db4c453d208` (big) and `12cad76b7a652786` (little). Native Windows timing and physical big-endian performance remain unverified.
- All 27 Release CTests passed with the optional dependencies. All three benchmark tests passed in a minimal serial build with one handle and no optional codecs, FITS or stock comparisons. The two-handle ASan/UBSan build flagged an existing unaligned load at `src/fastlz/fastlz.c:108`. All three benchmark tests passed with only `alignment:fastlz.c` suppressed and leak detection disabled. Review the bundled code separately.
- Ran the synthetic smoke suite, a seven-case paired comparison with an earlier build, all 189 camera combinations on one frame per cube, and both handle modes for every XRIF codec at one and four workers on 32 PWFS1 frames. The latter sweep also included stock Rice and Blosc2. Recomputed all 402 stored encode and decode medians including repeated controls, rendered the figures and checked the updated tables and symbols. Timing is descriptive, with no performance gate.
