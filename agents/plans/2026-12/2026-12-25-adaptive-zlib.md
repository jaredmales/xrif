# Adaptive zlib compression

## Goal and decisions

Reduce the time spent compressing noisy BITPACK planes without changing XRIF's zlib identifier, header or decoder. The camera experiments with Z_FILTERED produced larger payloads and slower encodes. A preset dictionary gave no useful matches with Z_RLE. Keep the current default until broader measurements justify a change.

- Enable the [public preference](../../../src/xrif.h) with `xrif_set_zlib_adaptive(handle, 1)`. The getter reports the preference. Initialization and reset disable it. Changing direction or reading a header leaves it alone. The preference adds no public struct field, header option, codec dependency or decode requirement. A build without zlib rejects the setter and reports zero from the getter on a valid handle.
- Apply it in [zlib compression](../../../src/xrif_compress_zlib.c) after normal validation. Nonzero levels using Z_RLE are eligible with any reorder method. Smaller inputs, level zero and other strategies retain the ordinary path. This works with fixed prediction and [automatic prediction](2026-12-25-pixell-auto.md).
- In the [block encoder](../../../src/xrif_zlib_adaptive.c), divide the actual codec input including padding into 256 KiB chunks. Fixed offsets avoid coupling compression to any one image geometry. Chunks can cross plane boundaries. Sample 256 spans of 16 bytes using staggered offsets. For 4096 independent uniform bytes the expected number of equal pairs is 32,760. Prefer stored blocks if the count is within 2% above that expectation or lower and no sampled run reaches four bytes. Use RLE otherwise, including tails below 8 KiB. The run check catches locally repetitive data even when its byte histogram looks uniform. Sampling can miss structure, so this is a speed heuristic with no guarantee of smaller output.
- Workers use private raw deflaters, created on first use for stored or RLE data and reset between chunks. Each worker has one 288 KiB output buffer plus at most two zlib contexts. The parallel flag follows XRIF's existing OpenMP runtime settings. Cap the team at the number of chunks. Only the ordered copy and Adler-32 combination share output state. No scratch buffer scales with the full input length at a fixed worker count.
- Finish each nonfinal fragment with Z_SYNC_FLUSH and the last with Z_FINISH. Prepend one RFC 1950 header and append the combined Adler-32 in network order. Z_RLE only needs adjacent bytes and no dictionary is required. An ordinary reader receives a single [zlib stream](../../../doc/header-format.md). Chunk boundaries can change the encoded bytes compared with ordinary compression.
- Keep the existing minimum compressed size and allocation rules. Extra flushes can exceed an ordinary deflateBound. Reserve trailer space and check every copy. If workspace allocation, fragment encoding or the output budget fails, discard partial output and retry ordinary compression from the unchanged reordered buffer. This requires the existing disjoint buffers. A retry can cost extra time.

## Measurements

Use the [benchmark runner](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/README.md#adaptive-zlib-compression) with GCC 15.2 C11 Release, OpenMP, zlib 1.3.1 level 6 and Z_RLE on an i9-12900HK on battery. Pin one worker to CPU 2 and four to CPUs 2, 4, 6 and 8, with OMP_WAIT_POLICY=PASSIVE. Use BITPACK throughout. PWFS1 uses PREVIOUS on 256 frames starting at frame 256. PWFS2 uses PIXELL on 1024 frames starting at 1024. Science uses PIXELL on 16 frames starting at 16. All indices are zero-based.

Times are median public encode / decode milliseconds, including transforms, for one warm-up and three measured iterations. Compare the same input, predictor and worker count within each row. All 36 measured round trips verified. Payload sizes agreed across worker counts within each mode.

| Camera | Workers | Ordinary ms | Adaptive ms | Encode speedup | Ordinary bytes | Adaptive bytes |
|---|---:|---:|---:|---:|---:|---:|
| PWFS1 | 1 | 29.21 / 12.98 | 27.28 / 14.73 | 1.07× | 3,848,686 | 3,848,263 |
| PWFS1 | 4 | 30.39 / 13.29 | 8.89 / 13.64 | 3.42× | 3,848,686 | 3,848,263 |
| PWFS2 | 1 | 123.29 / 59.01 | 103.63 / 59.55 | 1.19× | 13,644,985 | 13,644,803 |
| PWFS2 | 4 | 121.96 / 55.91 | 31.57 / 57.68 | 3.86× | 13,644,985 | 13,644,803 |
| Science | 1 | 137.84 / 60.41 | 103.99 / 61.22 | 1.33× | 16,839,319 | 16,837,597 |
| Science | 4 | 137.67 / 58.22 | 33.27 / 59.87 | 4.14× | 16,839,319 | 16,837,597 |

One additional four-worker adaptive round trip per full cube verified with automatic prediction. Compare sizes with the earlier [ordinary auto measurements](2026-12-25-pixell-auto.md) on the same input fingerprints. These single runs check sizes and correctness only.

| Camera | Selected predictor | Ordinary bytes | Adaptive bytes | Change |
|---|---|---:|---:|---:|
| PWFS1 | PREVIOUS | 7,695,361 | 7,693,911 | −0.019% |
| PWFS2 | PIXELL | 400,799,228 | 400,843,029 | +0.011% |
| Science | PIXELL | 538,648,746 | 538,720,943 | +0.013% |

## Validation and follow-up

- All 24 Release CTest cases passed. [Adaptive tests](../../../tests/xrif_test_zlib_adaptive.c) exercise exact-size borrowed buffers, short budgets, both storage modes, repeated calls, fallback settings, partial chunks, stock inflate and fresh XRIF header readers. One, two and four workers produce byte-identical streams. Registry tests cover shared and exclusive access. CLI tests check the new codec option with zlib enabled and disabled.
- Adaptive compression, configuration, capacities and decoder bounds passed with Clang 21 without OpenMP and with GCC ASan and UBSan with leak detection disabled. Three focused tests passed without zlib. C11 and C++17 consumers linked and round-tripped with both static and shared XRIF. Only the new setter and getter were added to the shared exports. The prior XRIF library read both PREVIOUS and PIXELL adaptive streams.
- Decode still uses stock inflate. Its time increased in these samples. The [AC camera comparison](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/agents/plans/2026-12/2026-12-25-adaptive-camera-plots.md) adds full-cube adaptive timings with PREVIOUS and preserves the earlier baseline. Interleave ordinary and adaptive runs before considering a default change. Check more cameras, other packing methods and inputs beyond 4 GiB. Evaluate a faster decoder separately.
