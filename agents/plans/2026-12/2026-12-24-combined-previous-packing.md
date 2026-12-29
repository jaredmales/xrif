# Combine previous-frame differencing and 16-bit packing

## Motivation and approach

The [bytepack experiment](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/agents/plans/2026-12/2026-12-24-parallel-packing-benchmarks.md) saved about 9% of serial and 23% of four-worker LZ4 encode time on camwfs. Test a production implementation for bytepack and renibble against the repaired two-stage library. Avoid the intermediate write of every difference and the parallel region per frame by reading immutable samples, subtracting the previous frame and writing the final packed layout directly.

1. Select this optimization only inside encode for multi-frame INT16 and UINT16 PREVIOUS with compression on raw. Keep standalone transforms, decode, separate compressed storage, other methods and single frames on their existing paths. Preserve the spatial prediction rule at each depth plane of frame zero, wrap differences modulo 65536, keep renibble pairs intact across boundaries and preserve padding.
2. Validate the transform buffers before access. Keep the original codec, payload bounds and error propagation. Leave the raw input untouched until the codec starts. Stage failures still do not guarantee rollback.
3. Give the combined operation one measurement. Set the two start timestamps equal, so difference time and rate are zero and reorder includes both transforms. Document the change to stage accounting. Keep saved measurements unchanged on failure or when disabled.
4. Compare the optimized output with explicit staged operations and the unmodified decoder for serial and parallel teams, odd sizes, multiple planes, both integer types and full-range samples. Check fallbacks, short buffers and timing. Run optimized and sanitizer tests with and without OpenMP as appropriate. Measure against the same pre-optimization camera cases with byte-for-byte validation.

## Implementation and compatibility

Implemented in the encode dispatch and the two packing sources. Each combined encoder uses a single OpenMP region. The first work-sharing loop predicts each row of frame zero from the original samples. The first sample of each plane is literal. Other row starts use the sample above, and the rest of the row uses the sample to the left. The second loop reads two frames a fixed distance apart over the entire remaining cube. The loops write disjoint destinations and need no intervening barrier. Separate compressed storage still leaves the differenced samples in raw. No public symbols, buffer sizes, serialized values or decoder code changed.

- Bytepack splits the 16-bit difference in native byte order with shifts, then applies the same signed-byte correction as standalone bytepack. Taking the address of a local difference for each sample inhibited GCC vectorization in an early version.
- Renibble assigns pairs to the row where they end. A pair can cross a row or depth-plane boundary. When the first frame has an odd pixel count, one pair uses both predictors and is handled separately. Only the last sample of an odd cube needs a partial pair. The unused nibbles and remaining padding are zero.
- Both renibble paths now compute the sign and magnitude directly. Unsigned arithmetic produces the original 16-bit code, including 1 for −32768. This removed the table reads and allowed vectorization of complete pairs. The generator and table remain available for comparison. The measured renibble improvement includes both combining the passes and replacing the table.
- For a combined encode, use reorder time for the entire forward transform before compression. A zero difference time and rate are expected. Compare difference plus reorder across revisions. The encoder still records codec time separately. Direct staged calls remain available for measuring individual transforms.

## Camera measurements

The control is the [parallel correctness repair](2026-12-23-parallel-packing.md) with separate passes, including its original lookup-based renibble loop. Both builds used GCC 15.2 Release with `-O3`, OpenMP, zlib 1.3.1 and Zstandard 1.5.7 on the same Core i9-12900HK. The 120 × 120 × 512 camwfs cube used physical unsigned FITS samples with the same bytes passed as XRIF INT16, depth one, PREVIOUS, compression on raw and default codec settings. The serial case disabled XRIF parallelism. The parallel case used four workers in **both** builds. Bound to CPU 4 or CPUs 4, 6, 8 and 10 with close binding, passive waiting and dynamic teams disabled. Checked the actual team size.

Each of ten passes shuffled all 12 cases and alternated which build ran first. Each fresh process ran one warm-up and averaged two measured repetitions. Monotonic timing covered the public calls, excluding setup, input copies, direction switches and verification. The transform column sums internal difference and reorder times. Values are medians in ms per cube. The percentage is the median of paired encode time changes, which can differ from the ratio of the medians. Negative means less time.

| Workers | Packing | Codec | Transform ms | Encode ms | Change | Middle 50% of changes | Decode ms |
|---:|---|---|---:|---:|---:|---:|---:|
| 1 | Bytepack | LZ4 | 2.12 → 1.18 | 9.45 → 8.47 | −9.5% | −10.8 to −8.6% | 6.29 → 6.04 |
| 1 | Renibble | LZ4 | 4.64 → 2.30 | 10.38 → 7.92 | −23.8% | −24.6 to −23.4% | 12.12 → 12.16 |
| 4 | Bytepack | LZ4 | 3.12 → 0.65 | 10.66 → 8.24 | −23.6% | −28.1 to −21.7% | 8.36 → 8.39 |
| 4 | Renibble | LZ4 | 3.40 → 0.70 | 9.09 → 6.57 | −27.6% | −28.4 to −26.6% | 8.51 → 8.52 |
| 1 | Bytepack | Zstd | 2.10 → 1.16 | 16.55 → 15.51 | −5.8% | −6.3 to −5.4% | 9.47 → 9.47 |
| 1 | Renibble | Zstd | 4.54 → 2.30 | 14.63 → 12.51 | −14.9% | −15.8 to −14.5% | 13.90 → 14.21 |
| 4 | Bytepack | Zstd | 3.02 → 0.66 | 17.66 → 15.36 | −13.6% | −14.4 to −12.9% | 11.83 → 12.22 |
| 4 | Renibble | Zstd | 3.52 → 0.78 | 13.83 → 11.24 | −19.5% | −19.7 to −18.6% | 10.29 → 10.48 |
| 1 | Bytepack | zlib | 2.07 → 1.16 | 81.83 → 80.98 | −1.4% | −2.0 to −0.5% | 47.72 → 47.48 |
| 1 | Renibble | zlib | 4.53 → 2.26 | 80.40 → 77.77 | −3.4% | −3.8 to −2.6% | 54.24 → 54.29 |
| 4 | Bytepack | zlib | 3.07 → 0.68 | 83.98 → 81.39 | −3.0% | −3.5 to −2.7% | 50.75 → 50.58 |
| 4 | Renibble | zlib | 3.53 → 0.80 | 79.86 → 76.88 | −3.9% | −4.1 to −3.0% | 51.51 → 51.30 |

Renibble encoded faster with LZ4 in all ten passes at each worker count and retained the smaller payload (8,732,555 versus 9,282,377 bytes). For serial use, bytepack still had the shorter encode-plus-decode time (14.53 versus 20.07 ms). With four workers renibble led on that measure too (15.11 versus 16.58 ms). All 720 round trips including warm-ups matched the input. Every compressed payload matched the shared reference for its codec and packing method. Each compression ratio agreed with the byte counts.

## Validation and next steps

- Additional LZ4 spot checks covered aol0 (120 × 120 × 30,000) and camsci1 (1024 × 1024 × 512), both methods and both worker counts. All 32 round trips including warm-ups passed with identical payloads across builds and worker counts. Each case had only one measured pass per build. Four-worker encode on aol0 went from 461 to 287 ms for bytepack and 433 to 266 ms for renibble. On camsci1 it went from 476 to 446 ms and 487 to 385 ms respectively. Treat these as spot checks.
- Ten paired four-worker trials on synthetic 17 × 13 × 3, 120 × 120 × 2, 1024 × 1024 × 2 and 1024 × 1024 × 8 cubes favored the combined path for both methods. The smallest median LZ4 time reduction was 5% for bytepack on the eight-frame cube. Short parallel calls can be sensitive to worker scheduling.
- A separate deterministic sweep compared the repaired serial library with the new four-worker library for widths 1–17, heights 1–7, depths 1–4, frames 1–5, both integer types and both methods. All 9,520 LZ4 payloads and sizes matched, and both libraries decoded every input exactly. The renibble arithmetic agreed with the original table for all 65,536 input patterns in both pair positions. The 21-configuration camwfs review also reproduced the earlier payload sizes and ratios across 63 round trips.
- The Check suite compares separate and on-raw output with explicit serial difference, reorder and compression calls. It checks packed bytes including padding, compressed bytes, decode, timing and an undersized destination. All 21 Release CTest targets passed with OpenMP and both optional codecs enabled. All 18 passed with OpenMP and the optional codecs disabled. Packing and capacity suites passed ASan, UBSan and leak detection with OpenMP. LeakSanitizer required a run outside the sandbox because of ptrace.
- C11 and C++17 consumers ran against static and shared builds. The shared library's exported names matched the control. Checked changed regions with clang-format 21 and generated Doxygen with the new test link. Existing unrelated Doxygen warnings remain.
- Measurements are local to this CPU, compiler and runtime. No big-endian machine or race detector was used. The next performance target for serial round trips is the renibble inverse loop. Measure it independently before changing the decoder or any defaults.
