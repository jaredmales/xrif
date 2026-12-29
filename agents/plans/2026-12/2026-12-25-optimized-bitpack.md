# Fused PREVIOUS and native bitpack

## Question

Can the [two-bit experiment](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/agents/plans/2026-12/2026-12-24-two-bit-packing.md) accelerate one-bit packing while preserving stock bitpack streams? Keep the changes in [experiments/kpack](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/experiments/kpack/README.md). Compare complete encode and decode times, transform times and payload lengths. A layout change would require a separate compatibility decision.

## Implementation

1. Share the [PREVIOUS predictor](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/experiments/kpack/previous.h) and AVX2 detection with two-bit. The first frame uses the left neighbor, the pixel above at row starts and zero at the origin. Subsequent frames use the preceding frame at the same position. The signed 16-bit residual wraps modulo 65536. Store twice the magnitude plus the sign bit, reserving code 1 for −32768.
2. Use [native bitpack](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/experiments/kpack/bitpack.h) on little-endian hosts. Plane zero holds the sign. Each 16-pixel group occupies one word per plane with the first pixel at bit zero. For a reordered allocation of B bytes, each plane starts 2 × floor(B / 32) bytes after the preceding one. Follow the stock allocation of (frames + 1) × max(frame bytes, 16). Reject strides shorter than ceil(samples / 16) words before reading or writing. Assign every used byte, zero all unused bits and clear the gaps and trailing padding. The earlier width sweep used a different within-byte order and omitted this padding.
3. Fuse prediction and packing, and unpack directly into reconstructed pixels. The portable C loop transposes the low and high bytes of eight codes separately with three mask-and-shift exchanges. The transpose is its own inverse. Use this path for the first frame, groups crossing its end, short frames and tails. A partial group starts with zeroed lanes.
4. On AVX2-capable x86-64 with GCC or Clang, fold 32 temporal differences at once. Gather bits from 32 byte lanes into each plane with a movemask and double the bytes for the next bit. The inverse groups four sets of eight plane bytes with shuffles and applies four parallel 8 × 8 transposes. Interleave low and high bytes, restore the sign and add the predictor. Require at least 32 pixels per frame so each predictor has already been decoded.
5. When the plane stride is divisible by 4096, stage 512 samples in a 1 KiB tile. This moves 64 bytes per plane in one copy instead of repeatedly touching sixteen widely separated lines. On the science cube the stride is 67,239,936 bytes. Corresponding addresses map to the same L1 set on CPU 2, which has 64 sets, 64-byte lines and 12 ways. In exploratory runs, tiling reduced median forward transform time from 664 to 151 ms and inverse time from 163 to 142 ms. These were single batches of three post-warm-up trials. The main comparison uses the tiled version. Recheck the heuristic on other CPUs.

## Measurement protocol

Use the [comparison runner](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/experiments/kpack/two_bit_compare.c) with PREVIOUS on each full [camera cube](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/README.md#camera-inputs). The two stock methods use XRIF encode and decode. Both prototypes use fused transforms and the direct XRIF codec calls on the same kind of handle. Fast bitpack uses XRIF's own bitpack buffer size. Two-bit uses its unpadded eight-plane layout. Total times include the codec and transform. Input loading, restoring the source, switching direction and checking the result are outside the timers. Differences include API bookkeeping as well as the transform and codec behavior.

Use XRIF `054e8e3` plus the experiment, GCC 15.2 C11 Release, an i9-12900HK on AC, a single worker pinned to logical CPU 2, Zstd 1.5.7 level −1 and LZ4 1.8.3 acceleration 1. Both prototypes selected AVX2. Run renibble, two-bit, bitpack-fast and stock bitpack in order, then reverse the order. Each invocation includes one warm-up followed by three timed round trips. Report six-trial medians. Build checks ran on a separate core during parts of the sweep. Small timing differences can reflect system load or clock variation.

## Measurements

The [timing CSV](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/experiments/kpack/bitpack.csv) includes all measured trials. Pack includes differencing and unpack includes pixel reconstruction. Each time column is an independent median in milliseconds. Payload is the compressed fraction of raw bytes excluding headers.

| Cube | Codec | Method | Payload | Encode | Decode | Pack | Unpack |
|---|---|---|---:|---:|---:|---:|---:|
| PWFS1 | LZ4 | renibble | 59.221% | 7.393 | 4.921 | 2.270 | 2.356 |
| PWFS1 | LZ4 | two-bit | 56.952% | 5.921 | 3.146 | 1.507 | 1.468 |
| PWFS1 | LZ4 | bitpack-fast | 56.141% | 5.457 | 3.079 | 1.641 | 1.647 |
| PWFS1 | LZ4 | bitpack | 56.141% | 34.068 | 66.685 | 29.989 | 65.217 |
| PWFS1 | Zstd | renibble | 55.943% | 11.446 | 6.484 | 2.151 | 2.421 |
| PWFS1 | Zstd | two-bit | 55.642% | 7.934 | 3.511 | 1.479 | 1.395 |
| PWFS1 | Zstd | bitpack-fast | 55.331% | 7.754 | 3.595 | 1.663 | 1.695 |
| PWFS1 | Zstd | bitpack | 55.331% | 35.958 | 67.006 | 29.946 | 65.071 |
| PWFS2 | LZ4 | renibble | 55.041% | 364.094 | 306.389 | 138.389 | 156.264 |
| PWFS2 | LZ4 | two-bit | 53.227% | 362.165 | 203.311 | 87.107 | 83.236 |
| PWFS2 | LZ4 | bitpack-fast | 52.323% | 355.816 | 221.725 | 96.823 | 115.980 |
| PWFS2 | LZ4 | bitpack | 52.323% | 1710.944 | 4622.621 | 1463.608 | 4517.316 |
| PWFS2 | Zstd | renibble | 52.863% | 566.353 | 341.417 | 131.125 | 147.432 |
| PWFS2 | Zstd | two-bit | 51.658% | 534.836 | 250.254 | 83.333 | 79.635 |
| PWFS2 | Zstd | bitpack-fast | 51.178% | 524.522 | 254.526 | 96.875 | 112.729 |
| PWFS2 | Zstd | bitpack | 51.178% | 1812.706 | 4473.629 | 1446.043 | 4337.390 |
| Science | LZ4 | renibble | 56.528% | 478.654 | 386.305 | 168.711 | 188.666 |
| Science | LZ4 | two-bit | 54.916% | 329.206 | 251.755 | 114.407 | 110.844 |
| Science | LZ4 | bitpack-fast | 53.680% | 381.410 | 249.501 | 157.492 | 150.328 |
| Science | LZ4 | bitpack | 53.680% | 5054.208 | 6556.154 | 4839.854 | 6458.301 |
| Science | Zstd | renibble | 53.660% | 792.201 | 485.439 | 170.216 | 191.714 |
| Science | Zstd | two-bit | 52.899% | 587.088 | 332.309 | 115.805 | 112.133 |
| Science | Zstd | bitpack-fast | 52.554% | 571.874 | 286.838 | 157.305 | 150.939 |
| Science | Zstd | bitpack | 52.554% | 5084.944 | 6683.073 | 4744.298 | 6555.155 |

![Throughput for four packing implementations](https://raw.githubusercontent.com/jaredmales/xrif-benchmarks/a4ef6756ebfa6b943865469de7584b74acfa68b0/experiments/kpack/bitpack.png)

## Findings

- Fast bitpack preserved every stock payload length. End-to-end speedups over stock were 3.46–13.25× for encode and 17.58–26.28× for decode. The forward transform alone sped up 14.93–30.73× and the inverse 38.39–43.43×.
- Compared with renibble, fast bitpack used 1.09–5.20% fewer compressed bytes, took 2.27–32.26% less time to encode and 25.45–44.56% less time to decode. The smallest encode difference, on PWFS2 with LZ4, may be within run variation.
- Compared with two-bit, fast bitpack saved 0.56–0.93% of the two-bit payload with Zstd and 1.42–2.25% with LZ4. Each saving is (baseline bytes − fast bytes) / baseline bytes. The payload column above instead divides each method's bytes by raw input bytes.
- Two-bit had the faster transform in both directions throughout. Codec time often closed that gap. With Zstd on the science cube, median decompression time measured as decode minus unpack within each run was 136.34 ms for one-bit and 220.39 ms for two-bit. Fast bitpack finished decoding 13.68% sooner. The largest advantages for two-bit were LZ4 science encode and LZ4 PWFS2 decode, where fast bitpack took 15.86% and 9.06% longer, respectively.

## Validation

- Ran all 11 experiment tests in three C11 builds. GCC Release with OpenMP, Clang 21 Release without OpenMP and GCC with ASan and UBSan all passed. Leak checking was disabled. The changed C sources and headers passed clang-format 21 checks and strict warning checks with GCC and Clang.
- The [compatibility test](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/experiments/kpack/bitpack_check.c) exercises the scalar and AVX2 paths against stock XRIF. It covers every signed residual in every vector lane, row and frame boundaries, short strides, odd widths, partial words, tiled transfers and tails. Synthetic cases include both LZ4 and Zstd. Invalid overlapping planes are rejected before writing.
- On each full camera cube, both the scalar and AVX2 paths reproduced every stock reordered byte including padding. The trial decoded stock LZ4 output and stock XRIF decoded trial LZ4 output to the original pixels.
- All 144 measured round trips verified the original samples. Checked fingerprints, workers, codec versions and settings, payload lengths against the camera benchmarks or two-bit sweep, and all 48 plotted rates against the timing CSV. The earlier two-bit plot renders unchanged.

## Follow-up

See [native PREVIOUS bitpack acceleration](2026-12-25-native-bitpack.md) for the subsequent library integration and public API benchmarks. The conclusions below describe the scope of the original experiment.

Prioritize the existing bitpack format for a production trial. Keep two-bit as a throughput comparison, especially for science LZ4 encode. Before integrating, cover separate output buffers, 3-D frame geometry, unsigned samples, other differencing modes, other host architectures and worker partitioning. Preserve direct reorder semantics and benchmark through the public API. This prototype only exercises one worker on little-endian 2-D signed 16-bit series with PREVIOUS. It changes no library code, public API or format ID.
