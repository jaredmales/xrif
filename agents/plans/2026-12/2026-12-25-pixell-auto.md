# Accelerate PIXELL bitpack and select the predictor per cube

## Problem

The [camera plots](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/README.md) use PREVIOUS for every packed XRIF case. PREVIOUS exploits similarity between exposures. PIXELL can produce smaller payloads on PWFS2 but previously paid for a separate spatial transform and the older bitpack loops. Keep the existing predictor numbers and make the choice optional. Preserve the plots as a fixed PREVIOUS comparison.

## Implementation

1. Extend the [native bitpack kernel](../../../src/xrif_bitpack_predict.c) and its [dispatch](../../../src/xrif.c) to combine PIXELL and BITPACK on little-endian INT16 and UINT16 images. This also accelerates the spatial first frame of multi-frame PREVIOUS. Encode directly from the original pixels when compression uses raw storage. Separate compressed output retains the differenced raw samples. Decode reconstructs directly in either mode. Standalone transforms remain available.
2. Predict from zero at each depth-plane origin, from above at other row starts and from the left elsewhere. Use modulo-65536 arithmetic. The AVX2 path reconstructs with prefix sums, including carries across lanes and cache tiles. End each spatial vector within its row. A final overlapping vector covers complete bytes left over in a row, including the last 24 pixels at width 120. Only repeat pixels owned by that worker. Use portable C for small ranges, partial bytes and machines without AVX2. Parallel encoders own disjoint packed bytes. PIXELL decoders own complete spatial images, so a single plane decodes on one worker.
3. Add [xrif_encode_auto](../../../src/xrif.h) through the [operation registry](../../../src/xrif_operations.h). Call it instead of xrif_encode on a configured handle containing 16-bit integer samples. Each call selects anew under the same exclusive access as encode. Include sampling in the first transform's time. Leave the selected method available through xrif_difference_method, subsequent fixed encodes and header writing. Restore the previous method on failure. The normal partial-buffer rules still apply.
4. Keep the header unchanged. PREVIOUS is 101 and PIXELL is 310. A reader needs only the stored method. No decoder sampling, extra payload or new handle field is required.
5. Support `--difference previous|pixell|auto` for all three packed methods in the [runner](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/README.md#choosing-a-predictor). Keep PREVIOUS as the default. CSV v1 uses `auto-previous` and `auto-pixell` for measured calls that include selection.

## Estimator and limits

The predictors agree on frame zero. For each of the next four available frames, sample at most 512 groups of eight pixels, distributed across the frame with a deterministic offset within each stratum. Handle a short last group without reading the next frame. Fold each predictor's residuals as in BITPACK and count planes containing both zeros and ones per group. Uniform bytes tend to compress well. Choose the smaller total, breaking ties toward PREVIOUS. A single frame uses PIXELL. The estimator reads at most 16,384 target pixels plus their predictors, allocates no buffers and never runs a trial codec.

This estimates payload size. It does not estimate speed or model any particular codec. A change in scene after the sampled frames, a short sequence or a different packing scheme can change the winner. Use a fixed predictor when predictable throughput matters. Evaluate more independent sequences before making any default change.

## Camera measurements

GCC 15.2, C11 Release, AVX2 and OpenMP on an i9-12900HK. Use the full cubes and fingerprints from the [AC suite](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/agents/plans/2026-12/2026-12-25-ac-camera-benchmarks.md), BITPACK, Zstd 1.5.7 level −1 and compression on raw. Pin one worker to CPU 2 or four workers to CPUs 2, 4, 6 and 8. Each case used one warm-up and three measured calls. All 54 measured round trips verified. Check the input fingerprint, worker count, codec settings and exact payload against the earlier staged results. Times below are median encode / decode milliseconds including the codec. Small timing differences are within run-to-run variation.

| Cube | Workers | PREVIOUS | PIXELL | Auto |
|---|---:|---:|---:|---:|
| PWFS1 | 1 | 7.18 / 3.65 | 7.97 / 5.22 | 7.00 / 3.47 |
| PWFS1 | 4 | 6.65 / 2.78 | 7.37 / 3.46 | 6.69 / 2.69 |
| PWFS2 | 1 | 479.49 / 255.91 | 516.11 / 334.91 | 518.19 / 329.98 |
| PWFS2 | 4 | 448.50 / 207.06 | 462.60 / 199.35 | 458.49 / 199.95 |
| Science | 1 | 530.32 / 279.78 | 541.40 / 335.93 | 552.75 / 333.72 |
| Science | 4 | 443.71 / 185.94 | 452.37 / 193.32 | 443.81 / 193.31 |

The staged comparison used the pre-extension shared library with a local runner that allowed PIXELL. Both versions timed the public encode and decode calls. All nine measured staged round trips verified. These speedups compare fixed PIXELL with fixed PIXELL, one worker on both sides.

| Cube | Staged encode / decode ms | Fused encode / decode ms | Encode speedup | Decode speedup |
|---|---:|---:|---:|---:|
| PWFS1 | 40.18 / 65.09 | 7.97 / 5.22 | 5.04× | 12.46× |
| PWFS2 | 1809.55 / 4205.97 | 516.11 / 334.91 | 3.51× | 12.56× |
| Science | 4434.89 / 6069.32 | 541.40 / 335.93 | 8.19× | 18.07× |

Payload lengths in bytes follow. The one- and four-worker Zstd cases agreed. Six additional single-worker full-cube checks verified the auto LZ4 and zlib results against the selected fixed predictor's earlier lengths. Stock Rice lengths come from the AC suite.

| Cube | Auto choice | PREVIOUS Zstd | PIXELL Zstd | Auto LZ4 | Auto zlib | Stock Rice |
|---|---|---:|---:|---:|---:|---:|
| PWFS1 | PREVIOUS | 8,158,941 | 8,573,622 | 8,278,266 | 7,695,361 | 8,089,500 |
| PWFS2 | PIXELL | 442,178,854 | 436,381,034 | 446,086,977 | 400,799,228 | 404,633,760 |
| Science | PIXELL | 564,293,219 | 564,333,126 | 575,996,523 | 538,648,746 | 550,890,846 |

On PWFS2, PIXELL reduces Zstd by 1.31% and zlib by 1.71% relative to PREVIOUS (407,790,316 bytes for zlib). Zlib goes from larger than Rice to 0.95% smaller. Zstd still exceeds Rice. On science the PIXELL choice costs 39,907 bytes (0.007%) with Zstd and saves space with LZ4 and zlib.

## Validation

- All 23 Release CTest cases passed. [Packing tests](../../../tests/xrif_test_packed_parallel.c) compare staged padded bytes and LZ4 payloads with one, two and four workers, both storage modes, signed and unsigned samples, every 16-bit delta, row boundaries, odd planes and a 4096-byte stride. They exercise predictor changes, ties, invalid inputs, failure restoration and fresh header readers. [Registry tests](../../../tests/xrif_test_registry.c) check conflicting access. [CLI tests](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/tests/cli.cmake) cover both output labels and invalid combinations.
- Five focused tests passed in each of the GCC portable build with XRIF_NO_AVX2 and the Clang 21 build without OpenMP. GCC ASan and UBSan passed packing, registry, capacities and decoder bounds with leak detection off. The separate size test was excluded from the sanitizer run due to the [known FastLZ alignment issue](2026-12-25-native-bitpack.md). No big-endian host was available.
- C11 and C++17 consumers round-tripped through the static and shared libraries. The shared library retained all 230 previous exported symbols and added xrif_encode_auto. A reader compiled against the previous headers and shared library decoded both automatic choices from new headers and LZ4 payloads byte for byte.
