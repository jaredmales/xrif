# Independent Rice chunks in XRIF

## Decision

Add `XRIF_COMPRESS_RICE` (150) as an opt-in built-in codec for INT16 and UINT16. Keep LZ4 as the default. Use [independent streams](../../../doc/header-format.md#chunked-rice-payload) of up to 65,536 samples. This gives parallel readers all required information in the payload and preserves exactly the same bytes across worker counts. Older XRIF readers need support for 150. The version-1 header layout, existing method identifiers and public function signatures stay unchanged.

The [single-stream experiment](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/agents/plans/2026-12/2026-12-25-bitpack-auto-benchmarks.md#parallel-rice-experiment) joined bit fragments and retained three bit offsets and predictor samples outside the stream for four-worker decode. Independent streams cost a few extra bytes per chunk. They need neither bit shifting across chunk boundaries nor a side index. The benchmark reference remains the vendored CFITSIO 4.8.0 implementation.

## Chunk-size experiment

The [measurements](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/experiments/rice/chunks.csv) use the three [full camera inputs](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/agents/plans/2026-12/2026-12-25-bitpack-auto-benchmarks.md#method), GCC 15.2 with -O3 and OpenMP on the i9-12900HK on AC with the performance profile. The process used CPUs 2, 4, 6 and 8 with close binding, dynamic teams disabled and passive waiting. One warm-up preceded six timed runs. Results are medians. All times below are milliseconds.

A temporary four-worker harness rotated the starting case each iteration. It compared the byte-compatible indexed implementation against independent chunks of 16,384, 65,536, 262,144 and 1,048,576 samples. It used separate input and output and preallocated scratch. Timings included joining or compacting output, directory construction and parsing. The indexed stream excluded 30 bytes of external restart state. Each decode had to reproduce the full input. Indexed output matched the single-stream encoder and each chunk size produced identical bytes with one and four workers during warm-up.

| Cube | Indexed encode | 65,536 encode | Indexed decode | 65,536 decode | Added bytes | Change |
|---|---:|---:|---:|---:|---:|---:|
| PWFS1 | 5.093 | 4.725 | 6.172 | 6.216 | 705 | +0.00872% |
| PWFS2 | 301.719 | 280.446 | 380.751 | 387.951 | 41,434 | +0.01024% |
| Science | 346.261 | 321.904 | 453.112 | 454.948 | 50,963 | +0.00925% |

65,536 gave the shortest PWFS1 encode and decode times among the chunk sizes tested. Larger chunks saved a little space but increased PWFS1 decode time by 12–14% relative to the indexed baseline. The selected size reduced encode time about 7% on all three cubes with less than 2% longer decode time. These observations describe this machine and workload.

## Implementation

- Move the [optimized stream codec](../../../src/optimized_ricecomp.c) into the library. The [compatibility experiment](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/experiments/rice/README.md) builds the same code. Use native 16-bit loads and stores through memcpy for unaligned data, unsigned wrapped differences, portable fallbacks for leading-zero operations and exact input consumption checks.
- Require NONE for both transforms. Reject automatic prediction before changing the pixels or predictor. Keep size configuration independent of codec selection. Check sample type and transforms again at processing time, including for loaded headers.
- The [adapter](../../../src/xrif_compress_rice.c) derives the number of chunks from checked geometry. Four little-endian bytes per chunk give the stream lengths. Each stream begins with a native sample value serialized most significant byte first. Reset the predictor only at chunk boundaries. Check the bound against PTRDIFF_MAX and narrow only per-chunk lengths.
- With compression on raw, encode into reordered scratch and compact into raw storage after all workers finish reading input. Decode into scratch and copy back after all streams succeed. With separate storage, full operations access raw pixels directly. Staged calls preserve the reordered-buffer contract. Compaction within the same storage runs in ascending order. The scratch bound includes expansion and the directory. Both transform times are zero.
- Parallel work uses the handle's parallel flag and the OpenMP runtime, capped at the chunk count. The decoder validates all lengths and their sum before unpacking. A stream error can leave partial output. There is no checksum.

## Public API measurements

Run the [XRIF benchmark](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/README.md#chunked-rice-compression) with `--codec rice`, one warm-up and six repetitions. For each full cube, measure four workers followed by one worker. The runner uses compression on raw and verifies all decoded pixels. The measurements include scratch handling, allocation of offsets for large cubes and output copies. The standalone comparison and these public calls ran separately.

| Cube | Payload bytes | Encode, 1 | Encode, 4 | Decode, 1 | Decode, 4 |
|---|---:|---:|---:|---:|---:|
| PWFS1 | 8,090,205 | 15.556 | 4.603 | 22.210 | 6.548 |
| PWFS2 | 404,675,194 | 939.823 | 271.636 | 1,352.940 | 388.556 |
| Science | 550,941,809 | 1,056.056 | 313.768 | 1,618.451 | 481.607 |

## Validation and follow-up

All 36 timed XRIF round trips verified. Matched the input fingerprints and raw sizes to the previous camera CSVs and payload sizes to the chosen prototype. The [Rice tests](../../../tests/xrif_test_rice.c) cover wire examples, malformed lengths, truncated or padded streams, unaligned storage, one, two and four workers, both storage modes, staged operations, a fresh decoder using the serialized header, and bounds above 4 GiB without allocating those cubes.

All 26 Release tests, five targeted serial tests without external codecs or the vendored reference, and both standalone Rice tests passed. The Rice tests passed ASan, UBSan and leak checks. A temporary ASan/UBSan harness also exercised 50,000 generated stream inputs. C11 and C++17 consumers linked and round-tripped a two-chunk image with both static and shared libraries. Additional architectures, very large allocations and performance on other cameras remain untested. The [updated BITPACK comparison plots](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/agents/plans/2026-12/2026-12-25-benchmark-automation.md#camera-run) now use XRIF Rice.
