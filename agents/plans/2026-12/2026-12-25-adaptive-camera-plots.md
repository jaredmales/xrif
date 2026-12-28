# Adaptive zlib on full camera cubes

## Comparison

Extend the [camera comparisons](../../../benchmarks/README.md#camera-comparison-plots) with [adaptive zlib](2026-12-25-adaptive-zlib.md). Omit Blosc2 from the plots and the timed run to avoid its long encode times. The Blosc2 benchmark remains available.

Reuse the 23 non-Blosc2 cases per cube from the [earlier AC run](2026-12-25-ac-camera-benchmarks.md), preserved in Git at `ea9bf35`. These include the paired, byte-identical stock and optimized Rice results. Measure seven additional cases per cube on the same host. This extends an earlier run, so small timing differences may reflect changes in system load or clocks. The measurements compare the complete XRIF pipelines, including any transform changes since the earlier run.

## Procedure

1. Build the public C11 Release runner on `ea9bf35` plus the adaptive encoder changes using GCC 15.2, OpenMP, FITS input and zlib 1.3.1. Use the i9-12900HK on AC with the performance profile. Check power and profile before and after each job and every three seconds during it. Run one benchmark process at a time.
2. Process all frames of PWFS1, PWFS2 and science in that order. Select `--codec zlib-adaptive`, which uses level 6 and Z_RLE. Run Bitpack, Renibble and Bytepack with PREVIOUS at one and four workers, then one worker with no transforms. Keep PREVIOUS fixed to compare compression choices independently of automatic prediction. PWFS2 is the 30,000-frame `aol0_wfsim` cube.
3. Pin one worker to CPU 2 and four to CPUs 2, 4, 6 and 8. Perform one verified warm-up and six measured round trips per case. Retain complete invocations only. The four-worker Bitpack invocations for PWFS2 and science and the science control were interrupted and rerun in full. Exclude FITS loading, setup and verification from timing.
4. Check the full cube dimensions, input fingerprints, raw bytes, effective codec settings, worker counts, verification flags and iteration numbers. Require positive times and consistent payload lengths across all repetitions and both worker counts. Retain the six encode and decode durations in nanoseconds and compute each median from those values.
5. In the [Rice plots](https://github.com/jaredmales/xrif/blob/b376733/benchmarks/plots/rice_comparison.gp), divide encode time by the stock Rice median for that cube. Keep payload bytes divided by raw bytes on the vertical axis. Removing Blosc2 lets the overview use a narrower time range. In the [adaptive summary](https://github.com/jaredmales/xrif/blob/b376733/benchmarks/plots/zlib_adaptive.gp), divide ordinary zlib time by adaptive time with matching worker counts. Report the percentage change in payload relative to ordinary zlib. The no-transform controls appear only in the Rice plots.

## Results

The table shows end-to-end encode speedups over ordinary zlib. The time columns are the adaptive four-worker medians in milliseconds. Payload changes use the ordinary zlib byte count with the same packing method as the denominator.

| Full cube | Reorder | 1 worker | 4 workers | Encode ms | Decode ms | Payload change |
|---|---|---:|---:|---:|---:|---:|
| PWFS1 | Bytepack | 1.08× | 3.76× | 20.76 | 41.58 | +0.008% |
| PWFS1 | Renibble | 1.08× | 3.66× | 20.33 | 40.54 | -0.015% |
| PWFS1 | Bitpack | 1.39× | 3.76× | 15.77 | 23.94 | -0.019% |
| PWFS2 | Bytepack | 1.04× | 3.59× | 1158.63 | 2702.83 | +0.008% |
| PWFS2 | Renibble | 1.06× | 3.61× | 1156.55 | 2642.87 | +0.012% |
| PWFS2 | Bitpack | 1.32× | 4.25× | 859.65 | 1621.86 | +0.009% |
| Science | Bytepack | 1.01× | 3.37× | 1447.17 | 3019.92 | +0.003% |
| Science | Renibble | 1.02× | 3.43× | 1440.77 | 3116.30 | +0.005% |
| Science | Bitpack | 1.34× | 4.30× | 1002.68 | 1798.36 | +0.011% |

Bitpack had the largest single-worker benefit on all three cameras. With four workers, adaptive Bitpack encoded PWFS2 and science faster than single-worker optimized Rice. On PWFS1, optimized Rice took 15.26 ms and adaptive Bitpack took 15.77 ms. Stock Rice still has the smallest payload on PWFS2 under PREVIOUS. The earlier automatic prediction results used PIXELL on PWFS2 and science and should be compared separately.

## Validation

The run lasted from 12:20 to 12:31 MST on December 25. All 126 measured adaptive round trips verified on AC with the performance profile. The nine packed worker pairs matched in payload size. The ordinary zlib CSVs were checked against all 126 earlier measured round trips. The other baseline rows match the earlier comparison unchanged. All three focused tests for the benchmark and adaptive codec passed.

Recomputed the medians and checked all speedups, time ratios, payload fractions and size changes against text extracted from the PDFs. Reversing the input rows produced identical figures. Negative tests rejected missing and duplicate cases, inconsistent input fingerprints and mismatched worker or Rice payload sizes. Some markers overlap when methods yield nearly identical results. The adjacent tables and summary preserve individual values. The [benchmark README](../../../benchmarks/README.md#camera-comparison-plots) links the PNGs, source CSVs and rebuild instructions.
