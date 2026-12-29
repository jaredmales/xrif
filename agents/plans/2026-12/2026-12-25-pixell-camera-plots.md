# Camera comparison plots with PIXELL prediction

## Purpose

Provide an independent spatial prediction comparison alongside the [PREVIOUS figures](2026-12-25-adaptive-camera-plots.md). PIXELL denotes `XRIF_DIFFERENCE_PIXELL` (310), the left-neighbor predictor used in the earlier camera experiments. It predicts the first column from above and stores each image origin literally. Keep the predictor fixed across all frames. Exclude Blosc2 from both sets.

## Procedure

- Use the same Release benchmark binary as the [adaptive zlib measurements](2026-12-25-adaptive-camera-plots.md), built with GCC 15.2 and OpenMP at `ea9bf35` plus the adaptive changes. Measure the complete PWFS1, PWFS2 and science cubes in order. Check AC power and the performance profile at job boundaries and every three seconds during each job.
- Run one case at a time with `--difference pixell --warmup 1 --repeat 6`. For each of bitpack, renibble and bytepack, run one worker on logical CPU 2, then four workers on CPUs 2, 4, 6 and 8. At each worker count use LZ4 1.8.3 acceleration 1, Zstd 1.5.7 level −1, then ordinary and adaptive zlib 1.3.1 level 6 with Z_RLE. This gives 24 new cases per cube. Include the six existing predictor-independent rows for stock Rice, optimized Rice and the four no-transform controls.
- Record the six encode and decode times and both medians in nanoseconds in the same column order as PREVIOUS. Time the complete public operations. Compare timings across runs cautiously since CPU clocks and system load can vary. For the same input and codec, payload sizes can be compared directly.
- Use the [shared Rice layout](https://github.com/jaredmales/xrif/blob/b376733/benchmarks/plots/rice_comparison.gp) and [adaptive summary](https://github.com/jaredmales/xrif/blob/b376733/benchmarks/plots/zlib_adaptive.gp) with `gnuplot -e 'pixell=1'` to select separate CSVs and write separate PDFs. Give PIXELL figures a visible predictor label. Retain the original PREVIOUS output by default. [Rebuild instructions](../../../benchmarks/README.md#camera-comparison-plots) include the PDF to PNG conversion.

## Bitpack results

The table compares adaptive zlib with four workers. Payload changes are relative to the corresponding PREVIOUS payload and to the stock Rice payload, respectively. Negative values mean fewer bytes. The speedup compares ordinary zlib with adaptive zlib, both using PIXELL, Bitpack and four workers.

| Cube | PIXELL bytes | vs PREVIOUS | vs Rice | PREVIOUS encode (ms) | PIXELL encode (ms) | Speedup vs ordinary zlib |
|---|---:|---:|---:|---:|---:|---:|
| PWFS1 | 8,082,315 | +5.048% | −0.089% | 15.77 | 17.71 | 3.45× |
| PWFS2 | 400,843,029 | −1.712% | −0.937% | 859.65 | 912.34 | 4.05× |
| Science | 538,720,943 | −0.806% | −2.209% | 1,002.68 | 990.75 | 4.34× |

PREVIOUS produced smaller payloads for all 12 codec and packing combinations on PWFS1. PIXELL produced smaller payloads for all 12 on PWFS2. PIXELL also produced smaller payloads for nine of the 12 combinations on the science cube. On that cube the predictor choice mattered more for Bitpack with either zlib variant than for Bitpack with LZ4 or Zstd, where the payload changed by less than 0.1%.

PIXELL with adaptive zlib and Bitpack beat Rice on payload size on all three cubes. Its four-worker encode medians were below those of single-worker optimized Rice on PWFS2 and science. Optimized Rice was faster on all three cubes at one worker each.

## Validation

The run spanned 12:38 to 13:05 MST on December 25. All 432 measured round trips across 72 retained cases verified on AC with the performance profile. The one-worker PWFS2 adaptive Bitpack job was interrupted and the one-worker science adaptive Bytepack job lost AC power. Both were repeated in full. No battery measurements were retained.

All cases matched the expected dimensions, byte counts, input fingerprints, codec settings, requested and observed workers, timing mode and iteration numbers. Payload lengths agreed across all repetitions and all 36 worker pairs. LZ4, Zstd and ordinary zlib Bitpack sizes matched the earlier PIXELL predictor sweep. The six reused reference rows per cube were byte-identical to their PREVIOUS counterparts.

Recomputed all encode and decode medians and checked the plotted values against text extracted from each PDF. Reversing row order preserved each figure. Negative tests rejected missing or duplicate cases, mismatched fingerprints and inconsistent payloads. The original PREVIOUS files were unchanged and the shared scripts reproduced all four PREVIOUS PNGs byte for byte. The benchmark CLI, benchmark verification and adaptive zlib tests passed.

Some ordinary and adaptive markers overlap, especially at one worker. Use the adjacent tables or the linked CSVs to distinguish close measurements.
