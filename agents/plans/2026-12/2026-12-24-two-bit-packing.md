# Fused two-bit packing for PREVIOUS

## Question

[The packing sweep](2026-12-24-k-bit-packing.md) found that two-bit planes cost 0.66–0.94% more space than one-bit planes with Zstd on these cameras. Can a specialized loop approach renibble throughput while retaining most of bitpack's compression? Measure complete encodes and decodes as well as the forward and inverse transforms. A change in byte layout can affect codec time even at similar payload lengths.

## Prototype

The [experiment](../../../experiments/kpack/two_bit.h) implements the sweep's uniform k=2 layout. Use the same 16-bit sign mapping as renibble. In each group of four samples, plane zero collects bits 0–1, plane one collects bits 2–3, and so on. The first sample goes into the two most significant bits of each byte. Zero unused pairs in the last group. Each of the eight planes occupies ceil(N/4) bytes.

- Fuse prediction with packing. Use the left pixel for frame zero, the pixel above for row starts and zero at the origin. Later frames subtract the corresponding pixel in the preceding frame. Reverse the operations in a single pass during unpacking. All arithmetic on differences and reconstructed values wraps modulo 65536.
- The portable kernel transposes two sets of four bytes using masks, shifts and XOR. Each exchange swaps opposing two-bit fields, first across ten bit positions and then across twenty. The same permutation reverses the transpose.
- On x86-64 with GCC or Clang, check AVX2 support at runtime. Two 256-bit loads cover 32 current samples. Subtract the corresponding previous samples and fold the signed differences, then transpose the low and high bytes separately. Shuffle each plane into an eight-byte store. Reverse those steps for decode, restoring the special code 1 to −32768 before adding the predictor.
- The portable loop processes the first frame, any group spanning its end and the tail. Frames shorter than 32 samples also stay portable so the inverse always has a fully reconstructed predictor for each lane. The prototype uses a single worker and one width-by-height image per frame.

## Benchmark scope

The [comparison driver](../../../experiments/kpack/two_bit_compare.c) reuses the benchmark FITS loader, handle setup, direction switches, timers and verification. Baselines call the ordinary XRIF encode and decode APIs. The trial requests a raw-sized reordered buffer via bytepack on an internal handle. It calls the two-bit transform and XRIF's direct compress and decompress operations. No bytepack transform runs in the trial. The driver requires a multiple of four samples for that buffer. The kernel itself handles partial groups. No XRIF header, new reorder ID or library interface is involved.

The timing comparison covers the complete transform and codec in each direction. It excludes input and output files, buffer setup, direction changes, source restoration and byte comparisons. The trial has different API bookkeeping and omits the extra padding of native bitpack and renibble. The observed differences include implementation, fusion and layout effects.

Run on the three full [benchmark cubes](../../../benchmarks/README.md#camera-comparison-plots) at XRIF `054e8e3` plus the experiment. Use a C11 GCC 15.2 Release build with the usual project options, an i9-12900HK on AC, one worker pinned to logical CPU 2, LZ4 1.8.3 acceleration 1 and Zstd 1.5.7 level −1. Only the trial's vector routines explicitly target AVX2. For each cube and codec run renibble, two-bit and bitpack, then reverse that order. Each invocation performs one warm-up and three measured round trips. Report the median of all six measurements. CPU frequency and system load can vary. Some build checks ran on a separate core during the sweep. Treat small timing differences cautiously.

## Measurements

The [timing CSV](../../../experiments/kpack/two_bit.csv) includes all measured trials. Pack includes differencing and unpack includes pixel reconstruction. Each time column is an independent median in milliseconds. Payload is the compressed fraction of raw bytes excluding headers.

| Cube | Codec | Method | Payload | Encode | Decode | Pack | Unpack |
|---|---|---|---:|---:|---:|---:|---:|
| PWFS1 | LZ4 | renibble | 59.221% | 7.272 | 5.063 | 2.156 | 2.479 |
| PWFS1 | LZ4 | two-bit | 56.952% | 5.829 | 3.064 | 1.437 | 1.369 |
| PWFS1 | LZ4 | bitpack | 56.141% | 33.886 | 67.228 | 29.778 | 65.666 |
| PWFS1 | Zstd | renibble | 55.943% | 11.334 | 6.373 | 2.130 | 2.363 |
| PWFS1 | Zstd | two-bit | 55.642% | 7.853 | 3.344 | 1.462 | 1.362 |
| PWFS1 | Zstd | bitpack | 55.331% | 35.342 | 67.424 | 29.499 | 65.559 |
| PWFS2 | LZ4 | renibble | 55.041% | 363.196 | 298.673 | 137.684 | 151.430 |
| PWFS2 | LZ4 | two-bit | 53.227% | 353.157 | 199.709 | 83.891 | 81.537 |
| PWFS2 | LZ4 | bitpack | 52.323% | 1746.452 | 4748.593 | 1494.363 | 4643.957 |
| PWFS2 | Zstd | renibble | 52.863% | 572.066 | 341.197 | 132.542 | 146.548 |
| PWFS2 | Zstd | two-bit | 51.658% | 552.555 | 255.147 | 84.428 | 80.070 |
| PWFS2 | Zstd | bitpack | 51.178% | 1820.286 | 4641.977 | 1453.814 | 4505.918 |
| Science | LZ4 | renibble | 56.528% | 487.560 | 389.559 | 170.044 | 190.520 |
| Science | LZ4 | two-bit | 54.916% | 333.747 | 256.716 | 115.329 | 113.051 |
| Science | LZ4 | bitpack | 53.680% | 4421.881 | 6643.345 | 4204.114 | 6543.295 |
| Science | Zstd | renibble | 53.660% | 802.148 | 497.218 | 171.472 | 197.576 |
| Science | Zstd | two-bit | 52.899% | 586.392 | 333.403 | 116.660 | 112.339 |
| Science | Zstd | bitpack | 52.554% | 4594.351 | 6702.600 | 4250.159 | 6571.953 |

![Throughput for the three packing methods](../../../experiments/kpack/two_bit.png)

## Interpretation

The AVX2 prototype reduced median transform time compared with renibble by 31–39% on encode and 41–46% on decode. Whole-operation savings varied with the codec and input. On PWFS2 with Zstd, the forward transform dropped from 132.54 ms to 84.43 ms, but overall encode time fell only 19.51 ms. More time went to the codec. On science with LZ4, both stages benefited and overall encode time fell by 31.55%.

Across these six comparisons the two-bit payload was 0.54–3.83% smaller than renibble and 0.56–2.30% larger than native bitpack. On this CPU, the existing bitpack implementation spends most of its time packing and unpacking. The large speedups over bitpack compare with today's scalar implementation. An equally optimized one-bit implementation could produce a different ranking.

### PWFS1 compiler and fallback checks

For a separate sensitivity check, repeat the two batches on PWFS1 using the final driver and also give the entire GCC build `-mavx2`. The following pairs are median encode and decode times in milliseconds. The portable column forces the C implementation. All lengths matched the main comparison.

| Build | Codec | Renibble | Two-bit AVX2 | Two-bit portable | Bitpack |
|---|---|---:|---:|---:|---:|
| Default | LZ4 | 7.524 / 4.915 | 5.891 / 2.997 | 15.206 / 14.791 | 34.261 / 70.879 |
| Default | Zstd | 11.974 / 6.722 | 8.030 / 3.474 | 16.981 / 15.386 | 36.085 / 71.586 |
| AVX2 throughout | LZ4 | 6.881 / 4.392 | 5.991 / 3.004 | 15.225 / 14.949 | 34.506 / 71.137 |
| AVX2 throughout | Zstd | 11.337 / 5.966 | 8.011 / 3.479 | 17.233 / 15.273 | 36.679 / 71.866 |

## Validation and next steps

- All 108 measured main round trips passed, with the original input fingerprints. Payload sizes matched the [two-bit sweep](../../../experiments/kpack/results.csv) or the native baselines in the camera plots. The separate PWFS1 check passed another 96 measured round trips.
- The [layout test](../../../experiments/kpack/two_bit_check.c) checks both paths against XRIF differences packed by an independent scalar reference, including every 16-bit delta in each lane, odd row widths, short frames, groups crossing the first frame boundary, incomplete vectors and dirty unused pairs. Synthetic runner tests exercise both codecs and both implementations.
- The six CTest cases passed with GCC Release, GCC with AVX2 enabled globally, GCC with ASan and UBSan, and Clang 21 Release without OpenMP. The sanitizer build also passed PWFS1 with both kernels and codecs. Leak detection was disabled. These checks were on one x86-64 host.
- Keep this experimental until it has a distinct format ID, checked padded capacities for arbitrary geometry, staged transforms and tests for the other predictors. The current fallback loses to renibble on PWFS1. Test additional architectures and compare a similarly vectorized one-bit path before choosing a default. A parallel inverse would need to preserve temporal dependencies.
