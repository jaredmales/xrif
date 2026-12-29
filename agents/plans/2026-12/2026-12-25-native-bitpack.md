# Native PREVIOUS bitpack acceleration

## Goal and scope

The one-bit experiment retained the stock compressed payload while greatly reducing the cost of bitpack. Bring that transform into the public XRIF encode and decode pipelines without requiring a new format, a new API or AVX2 across the library. Keep the output of the separate difference and reorder operations available to callers. Measure the complete pipeline through the public shared library.

## Implementation

- [Dispatch](../../../src/xrif.c) combines PREVIOUS and BITPACK for multi-frame INT16 and UINT16 series on little-endian machines. Encode uses fusion when compression overwrites the raw buffer. Separate compressed output still exposes the differenced pixels in raw storage. Decode reconstructs directly in either mode. The [PIXELL extension](2026-12-25-pixell-auto.md) adds spatial prediction on one or more frames. Other predictors, single-frame PREVIOUS, big-endian hosts and standalone operations retain staged transforms.
- [The private C11 kernel](../../../src/xrif_bitpack_predict.c) reads the original pixels on encode. Each depth plane starts its first image at zero, predicts row starts from above and other samples from the left. Later frames predict each sample from the same position in the preceding frame. Arithmetic wraps modulo 65536. Code 1 restores −32768. The first sample goes into the least significant bit of each native plane word.
- Portable C transposes the low and high bytes of eight codes with three exchanges each. On x86-64 GCC and Clang builds, a runtime AVX2 check enables 32-sample blocks after the spatial frame. The optimized functions alone target AVX2. Frames shorter than 32 pixels, unaligned boundaries and tails use portable code. The inverse never reads a predictor from an unfinished vector. When the plane stride is a multiple of 4096 bytes, a 1 KiB tile transfers 64 bytes per plane to reduce L1 cache conflicts.
- With OpenMP, encoders own disjoint 4096-sample groups. Decode completes the first frame before distributing successive frames in 512-pixel blocks. Identical static schedules in one team keep every pixel on one worker across frames. Workers may read the same partial byte at a boundary, but write disjoint pixels. Images of at most 512 samples per frame use a single decode loop.
- [Timing](../../../src/xrif.h) assigns the combined work to reorder or unreorder. The corresponding difference or undifference interval and rate are zero. Standalone operations retain their individual meanings.

## Layout and compatibility

The old bitpack stride used the caller's reordered buffer capacity. The codec stored only the minimum padded image extent. On revision `054e8e3`, a 16 × 1 × 10 signed series with a borrowed 512-byte working buffer lost pixels when the working buffer was cleared before LZ4 decode. Its codec input was only 352 bytes. The same case passes after the fix.

[Shared validation](../../../src/xrif_size_internal.h) now derives the stride for both the [staged](../../../src/xrif_reorder_bitpack.c) and combined operations from max(frame bytes, 16) × (frames + 1). Subtract the verbatim first frame for FIRST and PREVIOUS0. Divide the remaining bytes by 32, rounding down, to get the plane stride in 16-bit words. Require enough room for the final partial word before either transform touches its destination. The forward transform clears unused bits and padding.

Standard-sized buffers retain their layout. Oversized buffers now use the same layout as standard-sized ones, including in standalone calls. Surplus capacity no longer changes the stride or makes overlapping planes valid. Old streams that omitted plane data cannot be repaired by changing the decoder. The ABI, public symbols and format identifiers are unchanged.

## Benchmark

Use the public [benchmark runner](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/README.md#camera-inputs) on the three full camera cubes with PREVIOUS, BITPACK, LZ4 1.8.3 acceleration 1 and Zstd 1.5.7 level −1. The build was GCC 15.2 C11 Release with OpenMP and runtime AVX2 on an i9-12900HK on AC. Pin one worker to CPU 2 and four to CPUs 2, 4, 6 and 8. Run worker counts 1, 4, 4, 1 for each cube and codec. Each invocation uses one warm-up and three measured iterations. Check the observed team size, input fingerprint, raw and payload lengths, codec settings and round-trip verification. All 72 measured round trips passed.

Times below are medians in milliseconds for each worker count. The last two columns divide the earlier one-worker stock time by the new one-worker time. The baseline was recorded separately on this host at `054e8e3` with the same inputs, worker count and codec settings. Clock speed and system load can vary between runs.

| Cube | Codec | Payload bytes | 1 encode | 1 decode | 4 encode | 4 decode | 1 encode gain | 1 decode gain |
|---|---|---:|---:|---:|---:|---:|---:|---:|
| PWFS1 | LZ4 | 8278266 | 5.712 | 3.210 | 4.899 | 2.322 | 5.96× | 20.78× |
| PWFS1 | Zstd | 8158941 | 7.501 | 3.744 | 6.720 | 2.940 | 4.79× | 17.90× |
| PWFS2 | LZ4 | 452073730 | 357.000 | 220.965 | 308.574 | 153.595 | 4.79× | 20.92× |
| PWFS2 | Zstd | 442178854 | 537.890 | 257.727 | 477.199 | 209.160 | 3.37× | 17.36× |
| Science | LZ4 | 576386626 | 389.788 | 257.082 | 296.673 | 158.597 | 12.97× | 25.50× |
| Science | Zstd | 564293219 | 567.546 | 290.191 | 473.398 | 194.384 | 8.96× | 23.03× |

For an independent compatibility check, load the original and new shared libraries in separate processes. Encode each full cube with both codecs, using one worker for the original and four for the new library. Compare the payload streams with `cmp`. All six pairs matched byte for byte.

## Validation and follow-up

- The [packing regression](../../../tests/xrif_test_packed_parallel.c) compares the staged reference against the pipeline with one, two and four workers. It checks packed bytes, compressed bytes, decoded pixels, separate storage, oversized working buffers, timestamps, every signed residual, odd frame and depth boundaries, tile strides, insufficient capacity and rejected overlapping planes.
- All 23 Release CTest cases passed with the benchmark runner enabled. The packing, size, capacity and decoder-boundary tests also passed with GCC and `-DXRIF_NO_AVX2` in the C flags, and with Clang 21 without OpenMP. The private macro forces the scalar path for verification.
- GCC ASan and UBSan passed the packing, capacity and decoder-boundary tests with leak detection disabled. The size test reports an unaligned load in bundled FastLZ at `src/fastlz/fastlz.c:108` on both the original and new revisions. It passed when suppressing only alignment diagnostics in that file. Leave the vendored dependency unchanged and track that issue separately.
- C11 and C++17 consumers each linked and round-tripped a multi-plane UINT16 series with static and shared XRIF. All 230 exported shared-library symbols matched the baseline. Check the AVX2 and tile decisions on other CPU families before drawing broader performance conclusions. No big-endian host was available.
