# Mean image prediction for 16-bit camera cubes

## Question and approach

Does a per-pixel average of the selected frames predict a sample better than its temporal or spatial neighbor? Does the reduction survive the cost of computing and transmitting the reference? For a stationary pixel with independent noise of variance σ², subtracting the previous frame gives variance 2σ². Subtracting the same stack's unrounded mean gives (1 − 1/N)σ² for N frames. Under a Gaussian approximation this suggests about half a bit per sample for long stacks. Motion, drift and correlated noise can change the result.

1. Keep MEAN in the [benchmark adapter](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/src/xrif_backend.c). Use the original dimensions in CSV and reserve one additional frame internally. Check both the frame count and the expanded byte count before allocating. The extra frame spans every depth plane. A borrowed XRIF handle applies PIXELL to the reference. Two handles are required, or three with a persistent decoder.
2. [Compute the signed mean](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/experiments/mean/predictors.c) over the selected frames with 64-bit sums, rounding to nearest with ties away from zero. Even the largest supported frame count fits with rounding bias. Assign 2,048-pixel tiles to workers for summation, with 16 KiB of scratch per worker. Subtract the rounded reference from every frame modulo 65536, retaining all N residuals. No original frame can be dropped just because a rounded mean is available.
3. Append the PIXELL differences of the reference. Pack all N+1 frames with NONE and BITPACK, then compress as one stream. Include all of that work in encode time. Decode the entire stream, undo PIXELL on the last frame and add the reference back modulo 65536. Verify against the original N frames. Only the input bytes count toward raw throughput. The numerator of the payload fraction includes the compressed reference and any packing overhead.
4. Allow [the existing BITPACK kernel](../../../src/xrif_bitpack_predict.c) to process precomputed residuals using a zero predictor. Otherwise MEAN would also pay for switching from the vectorized kernel to an older lookup-table implementation. Little-endian INT16 and UINT16 NONE cases with compression on raw use the combined path. Decode supports both buffer modes. This charges zero time to the empty difference or undifference stage. Standalone operations and separate-buffer encoding remain the reference. The public API, serialized bytes, method IDs and automatic predictor selection stay unchanged.
5. Compare the [full camera suite](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/README.md#mean-image) and verify short prefixes separately. This experiment does not define an XRIF file header for MEAN. Reading such a stream requires knowing that the final frame is a reference.

## Full cubes

The [original six samples per case](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/plots/mean.csv) use the staged implementation, now called `mean-staged`. The [original plot](https://github.com/jaredmales/xrif/blob/b376733/benchmarks/plots/mean.png) summarizes those timings. The [follow-up](2026-12-27-mean-bitpack-optimization.md) measures the optimized implementation separately. Base revision `02a21fc` with this experiment, Linux x86-64, i9-12900HK on AC, balanced profile, GCC 15.2 Release, LZ4 1.8.3 acceleration 1 and Zstd 1.5.7 level −1. One or four OpenMP workers bound to CPU 2 or CPUs 2, 4, 6 and 8, passive waiting. Each case had one warm-up. No FITS I/O, input copies, initial allocations, direction changes or verification inside the timers.

For each camera and codec, the comparison is against whichever of PREVIOUS and PIXELL had the **smaller payload**. Saving is the relative reduction in compressed bytes. Times are MEAN medians divided by the matching baseline median, with one worker followed by four. A value below 1 is faster.

| Camera | Codec | Baseline | Baseline % raw | MEAN % raw | Saving | Encode time 1 / 4 | Decode time 1 / 4 |
|---|---|---|---:|---:|---:|---:|---:|
| PWFS1 | LZ4 | PREVIOUS | 56.14 | 53.06 | 5.49% | 1.36 / 0.88 | 1.20 / 0.84 |
| PWFS1 | Zstd | PREVIOUS | 55.33 | 52.14 | 5.76% | 1.23 / 1.13 | 1.20 / 1.05 |
| PWFS2 | LZ4 | PIXELL | 51.63 | 49.16 | 4.78% | 1.33 / 1.22 | 0.84 / 1.03 |
| PWFS2 | Zstd | PIXELL | 50.51 | 47.73 | 5.51% | 1.18 / 1.17 | 0.88 / 1.05 |
| Science | LZ4 | PIXELL | 53.64 | 51.01 | 4.91% | 1.34 / 1.07 | 1.04 / 1.17 |
| Science | Zstd | PREVIOUS | 52.55 | 50.40 | 4.10% | 1.22 / 0.97 | 1.14 / 1.06 |

The four-worker PWFS1 LZ4 PREVIOUS encode was slower than its own single-worker run. Treat small differences and apparent speedups cautiously. This sweep measures end-to-end cost on one host, including a separate residual pass for MEAN. The previous-frame and spatial paths already fuse prediction with packing.

## Entropy and reference costs

Independently compute signed means from the physical FITS samples. Form 65,536-bin histograms of the wrapped 16-bit differences, with PIXELL on frame zero for PREVIOUS. Sum −p log₂(p) for nonempty bins to obtain zero-order empirical entropy. The MEAN column excludes the reference. The next column pools its PIXELL differences with the residuals and multiplies the entropy by (N+1)/N to express bits per original sample. The measurements describe symbol frequencies and omit spatial structure, bit-plane coding and codec overhead.

| Cube | Frames | PREVIOUS | PIXELL | MEAN | MEAN incl. reference | Mean calculation, ms 1 / 4 |
|---|---:|---:|---:|---:|---:|---:|
| PWFS1 | 512 | 8.294 | 8.755 | 7.785 | 7.801 | 1.79 / 0.52 |
| PWFS2 | 30,000 | 7.444 | 7.405 | 6.918 | 6.918 | 103.37 / 35.11 |
| Science | 512 | 7.992 | 8.008 | 7.485 | 7.498 | 114.44 / 34.27 |

The last column is a separate diagnostic of the averaging loop alone, using one warm-up and six measured calls with the same CPU binding. Each mean matched an independent NumPy calculation at both worker counts. Cache state can differ from the full sweep.

To estimate the marginal cost of the stored reference, compress the same residuals alone using NONE and BITPACK, then subtract that length from the full MEAN payload. This includes changes in padding, plane alignment and codec decisions. The residual-only control cannot reconstruct the original data by itself.

| Camera | LZ4 extra bytes | Zstd extra bytes | Largest share of MEAN payload |
|---|---:|---:|---:|
| PWFS1 | 15,917 | 15,633 | 0.204% |
| PWFS2 | 7,387 | 8,565 | 0.0021% |
| Science | 561,378 | 544,572 | 0.103% |

## Short stacks

[Prefix sizes](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/experiments/mean/prefix.csv) use the same inputs and codec settings with one worker, starting at frame zero. Run each predictor with `--frames N --warmup 0 --repeat 1` for N from 1 through 20, then 32, 64 and 128. Record only verified byte counts. Recompute the mean for each prefix. The first N that beat **both** alternatives was 16 / 14 on PWFS1, 15 / 14 on PWFS2 and 14 / 17 on science, in LZ4 / Zstd order. These crossings depend on the data. At 32 frames the reduction was already 1.96–3.57%.

## Checks and follow-up

- All 27 Release tests passed. The [benchmark tests](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/tests/test_runner.c) inspect the unpacked residuals and PIXELL reference for two depth planes, signed half ties and wraparound. A 65,539-frame constant sequence exercises sums beyond the 32-bit range. CLI tests include a single frame, odd dimensions, multiple workers, a FITS range and invalid configurations.
- [BITPACK tests](../../../tests/xrif_test_packed_parallel.c) compare the packed bytes, LZ4 output and reconstruction to the staged implementation, including every 16-bit pattern, partial vectors, both signednesses and one, two and four workers. The test fixture now frees its existing borrowed scratch allocation after deleting the handle. AddressSanitizer, LeakSanitizer and UndefinedBehaviorSanitizer passed the packed and benchmark verification tests and dedicated one- and four-worker cases with AVX2 disabled. The serial one-handle build passed all three benchmark tests with MEAN unavailable. C11 and C++17 consumers round-tripped NONE with BITPACK against both static and shared XRIF.
- All 216 measured round trips and 36 warm-ups passed, with matching payload lengths across worker counts. Checked the figure against the raw observations and regenerated the complete archive with identical PNGs.
- The [follow-up experiment](2026-12-27-mean-bitpack-optimization.md) fuses reference subtraction and addition with BITPACK and retains this implementation as a control. Test moving scenes and nonzero starting frames before considering automatic selection or a format change.
