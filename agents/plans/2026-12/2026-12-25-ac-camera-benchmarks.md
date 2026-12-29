# Camera benchmarks on AC power

The original 24-case CSVs and plots, including Blosc2, are available at Git revision `ea9bf35`. The [adaptive zlib comparison](2026-12-25-adaptive-camera-plots.md) retains these Rice and XRIF measurements and replaces Blosc2 in the current figures.

## Purpose

The earlier figures included runs on battery and concurrent jobs. They also predated the fused PREVIOUS bitpack encoder and decoder. Measure the complete matrix on AC with a consistent worker policy, preserve the full source cubes and keep stock Rice as the reference. Replace the three current camera comparisons and leave the historical standalone benchmark files intact.

## Method

- Use the working tree at `054e8e3` with the native PREVIOUS bitpack changes. The runner's revision field identifies HEAD, so it alone cannot distinguish this build from the earlier stock one. Use the [public benchmark runner](../../../benchmarks/README.md) and the [paired Rice driver](../../../experiments/rice/README.md) in isolated C11 Release builds with GCC 15.2 and OpenMP. The comparison uses LZ4 1.8.3 acceleration 1, Zstd 1.5.7 level −1, zlib 1.3.1 level 6 strategy 3, Blosc2 2.23.0 with shuffle and Zstd level 9, and CFITSIO 4.8.0 Rice with blocks of 32.
- Use the i9-12900HK with AC online and the ACPI performance profile. Check both at invocation boundaries and poll them every three seconds during each job. Run one benchmark process at a time. Use `taskset` to restrict serial cases to logical CPU 2 and four-worker cases to CPUs 2, 4, 6 and 8. The runner probes the requested OpenMP team. The worker count applies to the transforms. Codec time remains part of the full timing.
- Read each entire INT16 cube with the FITS loader. For LZ4, Zstd and zlib, run PREVIOUS with bytepack, renibble and bitpack at one and four workers, plus one serial control with no transforms. Add serial Blosc2, stock Rice and optimized Rice. That gives 24 cases per cube. The paired driver alternates Rice order and requires equal compressed bytes in every pair.
- Every invocation starts with a verified warm-up. Use six measured iterations per case. Blosc2 on PWFS2 and science uses two consecutive batches, each with one warm-up and three measured iterations, to fit the command time limit. All other cases use one warm-up and six measured iterations. The Rice pair runs first on each cube, followed by the XRIF cases in codec order LZ4, Zstd, zlib. Run Blosc2 immediately after XRIF on PWFS1. On the larger cubes, finish the two XRIF suites before starting either Blosc2 series. The CSVs preserve the six encode durations and their median, followed by the decode median and six decode durations, all in nanoseconds. Compute each median from the six samples. Each plot divides encode times by the same cube's stock Rice median and compressed bytes by raw pixel bytes. The table combines worker counts only when both methods produce the same payload length. The payload fraction excludes the FITS container and XRIF header.

## Validation

Both benchmark tests and both Rice experiment tests passed. Verify full-cube dimensions, fingerprints, codec settings, requested and observed worker counts, all timed round trips and their payload lengths against the original comparison. Require positive timings and all six iterations. For new worker counts, compare with the existing single-worker length. Recompute both medians from the saved CSVs and check the plotted numbers against the rendered PDFs. Check row-order independence and reject missing or duplicate references, incorrect fingerprints and unequal payload sizes for Rice or a worker pair. Inspect the overview and detail views after adjusting bounds.

## Results

The 71 invocations ran sequentially on December 25, 2026, from 07:53 to 08:56 MST. AC power and the performance profile were present at every check. The paired Rice driver measures two cases per invocation. All 432 timed round trips verified. All 54 cases repeated from the previous plots retained their input fingerprints, raw sizes and payload lengths. All 27 XRIF worker pairs had the same payload length. Both Rice encoders produced identical streams on each cube.

| Full cube | Stock Rice ms | Optimized Rice ms | Rice speedup | Fastest packed XRIF encode | Encode ms | Decode ms | Payload / raw |
|---|---:|---:|---:|---|---:|---:|---:|
| [PWFS1](../../../benchmarks/plots/pwfs1_rice.csv) | 48.78 | 15.26 | 3.20× | Bitpack + LZ4, 4 workers | 4.69 | 2.24 | 56.14% |
| [PWFS2](../../../benchmarks/plots/pwfs2_rice.csv) | 3226.73 | 951.56 | 3.39× | Renibble + LZ4, 4 workers | 269.02 | 220.64 | 55.04% |
| [Science](../../../benchmarks/plots/science_rice.csv) | 3507.57 | 1031.61 | 3.40× | Bitpack + LZ4, 4 workers | 291.00 | 154.97 | 53.68% |

The last three columns describe the fastest packed XRIF method in each row. On PWFS2, four-worker bitpack + LZ4 traded a longer encode (309.44 ms) for a shorter decode (155.58 ms) and fewer bytes (52.32% of raw). The smallest payloads across all methods were bitpack + zlib on PWFS1 (52.19%), both Rice variants on PWFS2 (46.83%) and Blosc2 on science (47.03%). Science Blosc2 took 188.66 seconds to encode, 53.79 times the stock Rice time.

[The shared plot](https://github.com/jaredmales/xrif/blob/b376733/benchmarks/plots/rice_comparison.gp) uses filled and open markers for each XRIF worker pair. Close timings can cause markers to overlap. Use the adjacent table or CSV for these cases. All three plots passed the numerical and row-order checks, including rejection of invalid input tables. PDF and PNG rebuild commands are in the [benchmark README](../../../benchmarks/README.md#camera-comparison-plots).

The timings describe this machine and workload. AC power and CPU affinity reduce variation, but clocks and system load can still vary. The previous suite used different power and concurrency conditions. Use these measurements for within-cube comparisons. For a precise before-and-after speedup, interleave the two revisions on the same machine under the same conditions.
