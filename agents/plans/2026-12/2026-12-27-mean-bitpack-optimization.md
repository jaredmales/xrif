# Fusing mean image prediction with BITPACK

## Objective

The [initial experiment](2026-12-27-mean-prediction.md) spends an extra pass writing residuals before encoding and another adding the mean after decoding. Test eliminating these passes, then test computing and packing one spatial tile at a time. Keep the original rounded reference, residuals, PIXELL encoding of the reference, padding and payload identical. Keep MEAN experimental in the benchmark runner. No public method, header ID or change to automatic prediction.

## Implementation

1. Move the existing internal 16-bit BITPACK range functions into a [private header](../../../src/xrif_bitpack_kernels.h). The AVX2 blocks accept a predictor pointer for the current range. PREVIOUS supplies the preceding frame. MEAN supplies the same reference for each frame. Scalar tails use the same predictor and folding convention, including INT16_MIN. The normal XRIF dispatcher retains its spatial and temporal traversal rules. The header is shared only at build time.
2. The [mean benchmark](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/experiments/mean/predictors.c) uses the validated geometry of the expanded XRIF handle, with N residual frames followed by one PIXELL-differenced reference. Clear unused plane bytes exactly as in XRIF. Encode reads raw pixels and the reference together and sends residuals directly to BITPACK. Only after the last reference read may PIXELL modify that frame. On decode, decompress first, unpack the last frame and undo PIXELL, then reconstruct each original frame independently. The reference must come entirely from the payload.
3. Keep `mean-staged` as the baseline. `mean-fused` retains the original 64-bit mean calculation and fuses subtraction and addition. `mean-tiled` assigns spatial tiles to workers and packs the corresponding positions across every frame immediately after averaging. `mean` computes the same means in tiles and then packs complete frames in sequential order within each worker's range. The three optimized modes use the same decoder. Timing differences between their decoders indicate run-to-run variation.
4. A 65,536-frame stack of INT16_MIN samples sums to −2,147,483,648, exactly representable in a signed 32-bit lane. Always widen before adding the rounding bias. Through that limit, the two new averaging paths use 4,096-pixel tiles of signed 32-bit sums and widen eight signed input samples at a time on AVX2 machines. A scalar loop covers other CPUs. Beyond the limit use 2,048-pixel tiles with 64-bit sums. Either accumulator fits in 16 KiB per worker. Depth planes retain independent means and PIXELL boundaries.
5. A frame with a multiple of eight samples starts on a byte boundary in each bit plane. This also holds for every tile start. On little-endian hosts this permits disjoint writes without atomic operations. For other geometries or byte orders, `mean` uses the staged path. Explicit `mean-fused` and `mean-tiled` reject them to avoid mislabeled timings. Forced implementations are benchmark-only options.

## Measurement design

Follow the [benchmark instructions](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/README.md#mean-image) using `--suite mean-optimization`. Run PREVIOUS, PIXELL and all four MEAN variants on each full camera cube with LZ4 acceleration 1 and Zstd level −1. Pin one worker to CPU 2 and four workers to CPUs 2, 4, 6 and 8. Use passive OpenMP waiting, close binding, one warm-up and six timed iterations. Count the PIXELL reference inside both time and bytes. Compare median elapsed times at fixed camera, codec, operation and worker count.

The staged control uses the complete XRIF pipeline and its internal performance collection. Fused paths use the same runner timers around averaging, transforms, reference handling and the public standalone codec calls. They do not collect the internal stage timings from `xrif_encode` and `xrif_decode`. Allocation, the input copy, direction changes, verification and reporting are outside all timers. Software versions and inputs match the initial experiment. All four implementations are in one Release binary.

A preliminary sweep measured the mean and residual packing loops on synthetic data shaped like the three cubes. Immediate packing at tile widths 256, 512, 1,024, 2,048 and 4,096 trades input reuse against strided writes into 16 output planes. Sequential packing after 4,096-pixel mean tiles was faster across these geometries at both worker counts. On a science-sized stack with one worker, the two phases took about 220 ms when packing sequentially, about 250 ms with immediate 4,096-pixel tiles and over 430 ms with 512-pixel tiles. These loop measurements exclude the codec and serve only to choose a candidate for the full comparison.

## Validation design

- Compare staged and optimized packed buffers, padding, compressed LZ4 bytes and decoded input. Poison all scratch space and raw storage outside the payload before decoding. Exercise signed extrema, half ties, wraparound, depth crossings, partial tiles, scalar tails, a 4,096-byte plane stride and 65,535, 65,536 and 65,537 frames.
- Check one and four workers, persistent handles, unaligned fallback, missing features, scalar and AVX2 builds, and sanitizer coverage. Compare the core kernel with the standalone staged operations for NONE, PREVIOUS and PIXELL.
- Verify fingerprints and payload lengths across all worker counts and implementations. Recompute medians from the six observations. Match the rendered percentages to the same-worker ratios and ensure the archive reproduces all figures.

## Results and default

The [sequential full-cube measurements](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/experiments/mean/sequential.csv) cover all 72 cases and 432 timed round trips. The first sweep was interrupted. The completed run used the same preset, runner, CPU binding and verification with a temporary per-case checkpoint. The CPU was throttling under changing system load despite continuous AC power. Some repetitions took more than twice as long as others. The three implementations sharing the same decoder sometimes produced very different timings. Use this run to check compression and reconstruction. **Its timing ratios are unreliable.** All six camera and codec combinations reproduced the original compressed lengths at both worker counts in every implementation. The original full-cube plot and CSV remain unchanged.

For the [timing comparison](https://github.com/jaredmales/xrif/blob/b376733/benchmarks/plots/mean_interleaved.png), a temporary harness used the same Release benchmark adapter with the first 512 PWFS1, 1,024 PWFS2 and 16 science frames. It read each selection once, reused one session for the four variants, restored the input before each round trip, verified decoded bytes and checked payload lengths. For each camera, codec and worker count, warm up each mode once. Run 12 rounds rotating the starting implementation and reversing the order for the middle four rounds. Each mode occupies each position three times. The [576 raw observations](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/plots/mean_interleaved.csv) record the order, lengths and elapsed times. The archive regenerates this figure directly from those samples.

For each case, divide the elapsed time of each variant by the staged time from the same round, then take the median of the 12 ratios. Below, each cell gives the median percentage **reduction in elapsed time** across the six camera and codec combinations at that worker count. The full-cube and interleaved datasets are separate.

| Implementation vs staged | Encode, 1 worker | Encode, 4 workers | Decode, 1 worker | Decode, 4 workers |
|---|---:|---:|---:|---:|
| Fused, original averaging | 6.9% | 5.0% | 18.0% | 11.3% |
| Tiled, immediate packing | 10.8% | 4.2% | 18.6% | 11.8% |
| Stream, tiled averaging then frame-order packing | 14.2% | 7.7% | 18.3% | 12.2% |

The default reduced encode and decode time in all 12 matched cases. With the same fused decoder, the small differences across the last three decode columns of the figure reflect timing variation. Frame-order packing won 10 of 12 encode comparisons against immediate packing. Both four-worker science cases favored immediate packing on the 16-frame selection, by about 2–3%. These observations support frame-order packing as the general MEAN default. Recheck representative full datasets on an idle machine before choosing a shape-dependent policy. This does not change the runner's overall PREVIOUS default.

## Verification completed

- All 27 Release tests passed. The three benchmark tests also passed on a serial one-handle build with MEAN unavailable. C11 and C++17 consumers round-tripped NONE with BITPACK against both static and shared XRIF.
- The targeted benchmark verification and packed parallel tests passed under AddressSanitizer, LeakSanitizer and UndefinedBehaviorSanitizer with native AVX2 and again with AVX2 disabled. Dedicated one- and four-worker persistent cases covered all MEAN modes. The new byte comparisons matched at the accumulation boundaries and with partial tiles and vectors.
- Independently checked all full-run input fingerprints and sizes, sample medians, 72 plotted interleaved percentage changes and 24 staged times. The archive reproduced the existing 14 PNGs byte for byte and added the interleaved figure.
