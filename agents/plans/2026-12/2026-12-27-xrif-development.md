# XRIF development after the benchmark merge

The [work list](To-dos_as_of_2026-12-27.md) is the integration sequence on `jrmales/todo-2026-12-27`. Keep changes in reviewable commits. Leave MagAO-X migration and floating point to later work. Prefer integer transforms with portable byte layouts, structured timestamp sequences, reproducible plots from CSV, and explicit performance comparisons before promoting experimental predictors. Keep Git history intact. Include C++17 in the coverage work and preserve XRIF error codes.

## Version 1 metadata

The deployed local MagAO-X writer links to a v0 library. Keep v0 readable. Use available v1 space so that the byte offsets, allocation sizes and effective method remain compatible with earlier development builds. Record the AUTO decision separately from its result. Preserve the configured MEAN limit even when capped or zero and record the single-image fallback for subsequent reuse. Restore adaptive zlib independently of whether the particular input was large enough for it. A header describes the current settings, so write it before reconfiguration. Thread counts, ownership, directions, timing and working buffers remain caller policy. An older v1 lacks provenance and reads as fixed prediction, a 100-frame limit and ordinary zlib.

Verify exact little-endian fields, legacy headers, failed reads without mutation, reset and reuse, AUTO and fixed modes, adaptive stream compatibility and header-only decoding. Test the public interface with C11 and C++17 and both linkage modes.

Validation passed for all 28 Release tests, the static and shared C11 and C++17 probes, and generated Doxygen access and configuration groups.

## Wide integers

The previous 32-bit BYTEPACK encoder read overlapping two-byte strides and had no matching inverse. Replace it with a common implementation for the wide integer types. Preserve 16-bit wire layouts. Fold modulo residuals before packing byte, nibble or bit planes in low-to-high order. Assign whole groups to workers and zero the bounded tail. Retain the initial PREVIOUS choice for wider samples. Explicit MEAN works before or after setting geometry. Keep the existing 16-bit-only Rice and hybrid formats.

Use unsigned arithmetic for all wide legacy differences. Calculate exact signed and unsigned means by translating to offset binary and summing the two halves of each word separately. Divide with remainder before rounding ties away from zero. This avoids extended integer and floating-point dependencies. AUTO scores sampled residuals at up to eight times and considers the extra reference cost when storage allows.

Verify signed and unsigned extremes, carries between halves, odd plane lengths, depth, serial and parallel operation, all predictors and packing choices, header-based decoding and small-buffer rejection under sanitizers.

All 12 selected Release suites passed. The wide and MEAN suites also passed under ASan and UBSan with optional codecs disabled.

## Timestamp records

Use method 400 with one UINT64 frame per record, optional leading counter and any number of adjacent seconds and nanoseconds pairs. Column accessors convert native timespec vectors without serializing host padding. Validate the entire column before copying. Predict interval changes with base-billion carries and modular seconds. Center fractional residuals and pack columns consecutively so counter and clock jitter stay separate. This is an XRIF facility. MagAO-X integration remains separate.

A first implementation left negative jitter close to a billion and interleaved the fields. On 100,000 synthetic 1 kHz records it expanded the five-word BYTEPACK/LZ4 result from 755,831 bytes with PREVIOUS to 1,192,415. Centering the residuals and grouping columns reduced that to 415,947 bytes (10.4% of raw). A standalone clock used 206,391 bytes versus 318,811 for PREVIOUS. Inputs used a counter from zero, epoch 1700000000, clocks separated by 30 µs, and 0–2047 ns jitter per clock from the top 11 bits of a 32-bit LCG seeded at 1 (1664525, 1013904223). These are synthetic measurements.

Release and ASan/UBSan tests passed for clock reversals, counter wrap, carries, malformed records, output preservation, header restoration and compression of uniform sequences. C11/C++17 static and shared probes passed with BITPACK and LZ4. Verified both accessors in Doxygen.

## Camera plots

Use the non-interactive Matplotlib backend and keep Python sweep execution independent of plotting dependencies. Read archived or verified sweep CSVs, pair workers and check camera fingerprints and payloads, distinguish the combined BITPACK Rice controls from the original fixed-predictor controls and compute the median of paired ratios for interleaved MEAN trials. Keep the stock star, filled/open diamonds, logarithmic relative-time axes, and raw throughput table for JPEG XL. The renderer writes PDF and PNG into a new ignored results directory before publishing it. Historical engineering links target the previous revision. Remove generated figures and retired Gnuplot templates from the current tree only. Keep the measurement CSV files and Git history.

Matplotlib 3.10.7 rendered all 15 archived figures in both formats. Inspected timing, Rice, JPEG XL, interleaved MEAN and fixed-predictor outputs. The three benchmark tests passed.

## Paeth

Use ID 320 for Paeth within each plane and 211 for MEAN with a Paeth reference. These are explicit opt-ins. Distinct IDs protect against decoding the wrong reference on older builds. Compute distances in the sample domain, avoid overflow for 64-bit extrema and traverse in reverse raster order for in-place prediction. Verify an independent signed calculation, single images, fresh headers, all integer packing methods, staged and fused MEAN, one and four workers and the benchmark command line.

The [one-worker measurements](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/experiments/spatial/paeth.csv) use BITPACK and Zstd on the first 100 PWFS frames or 8 science frames, one warmup and three verified repetitions. Compared with PIXELL, Paeth changed bytes by −0.5%, +2.2% and +1.0% for PWFS1, PWFS2 and science. It cost considerably more processing time. Changing only the MEAN reference affected the payload by less than 0.06% on each prefix. Keep the existing defaults.

## Fixed spatial predictors

Test the [published fixed windows](https://doi.org/10.1088/1538-3873/ae54ca) separately from the [authors’ learned compressor](https://github.com/xavifeme00/Astronomy-Compressor). Use uniform averages with clipped causal neighborhoods and XRIF signed residuals. Check inverse traversal with the benchmark round-trip verifier and include prediction in wall time. Also validate the single-image MEAN-Paeth configuration against the effective Paeth selector.

[Same setup as Paeth](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/experiments/spatial/fixed.csv). The 2×2 predictor reduced bytes versus PIXELL by 2.3%, 2.4% and 2.8% respectively. The 9×9 predictor changed bytes by +3.1%, −4.3% and −4.3%. Both scalar implementations cost considerably more time. On the staged reference alone the largest saving was 0.92% of the total science payload. Retain both as experiments. All three benchmark suites passed.

## Astronomy comparisons

Use the authors’ unmodified CLI (revision 294d117) and train 76 weights on a disjoint PWFS1 plane. Add JPEG-LS, reversible JPEG 2000 and bzip2. Run each outside the in-memory timing harness with the same samples and separate subprocess timing fields. Reject out-of-bounds inputs, absent outputs and byte mismatches. Preserve shared model and input hashes. Training and weights transmission are excluded.

All 36 measured trials and 12 warmups passed. Astronomy used 15,692 / 12,851 / 989,423 bytes on PWFS1 / PWFS2 / science. JPEG-LS used 15,619 / 13,623 / 1,021,292. This is a single-plane smoke comparison with a locally trained model. A broader training corpus and HCOMPRESS would be useful follow-ups.

## Optional XZ backend

liblzma is installed locally. Use method 160 with the same AUTO/ON/OFF discovery and installed-package behavior as the other external codecs. Choose preset 1 to favor encoding throughput and use a CRC64 stream. Limit decoder workspace to 64 MiB and reject corrupt data, truncation, trailing bytes or an incorrect output size. No new handle state is needed. Benchmarks expose `--codec xz` for single cases and custom sweep matrices, keeping historical presets stable.

Seven enabled Release tests and two disabled tests passed, including CLI and header-based round trips in both buffer modes. The XZ tests passed with ASan and UBSan. C11 and C++17 static/shared probes round-tripped an XZ stream. Verified the method in the generated Doxygen compression group.

## Coverage and reporting

Measure project sources with GCC and LCOV. In an isolated build with XZ, Zstandard, zlib and OpenMP enabled, all 28 C suites with one randomized trial per geometry reached 482/519 functions and 3,547/4,028 lines. The normal coverage target is also running with full repetition counts. Preserve the baseline and source inventory, including untouched error paths.

Add tests for stored versus recalculated rates, timing boundaries, both bytepack entry points, level clamping, Zstandard context replacement and long Rice quotients with every truncated prefix. Method-name checks exposed missing labels for PIXEL0, LZ4HC, FastLZ, zlib, Zstandard and hybrid. Return the names and document the existing unknown sentinel. The new suite passed with external codecs on and off and with sanitizers. C11/C++17 probes and the three Doxygen utility entries passed.

The full pre-XZ coverage target finished at 480/517 functions and 3,516/3,997 lines, the same 37 functions and 481 lines missed as in the short run. Add a second suite covering private null context rejection, invalid dispatch, unsupported samples, odd and even Bayer rows, narrow Paeth, restored single-frame MEAN metadata and centered negative timestamp jitter. All eight checks passed in Release and under ASan/UBSan. Keep guarded failure paths in the denominator, including redundant post-validation null checks, external library errors and process-fatal mutex failures.

The repeat measurement passed all 30 suites with a single trial per randomized geometry and reached 519/519 C functions and 3,873/4,040 lines (95.9%). The line goal remains open.

## Test documentation

Follow the mxlib and MagAO-X test grouping and reverse-reference conventions with XRIF’s Check runner. Use identifiers as briefs, group by suite, resolve duplicate names, preserve legacy anchors and replace test-list directives with direct references. Expose hidden production calls only in the Doxygen pass. Prevent the shared included loop from swallowing test documentation. Correct the duplicate increment anchor, pixel references and nested block comments.

Checked all 255 C cases in the generated HTML groups and representative reverse references for public handles, encode/decode, pixel differencing and wide input. No unresolved links or groups remain. Doxygen still reports 15 legacy configuration and layout warnings. All ten selected CTest suites passed after the case renames.

## C++17 interface

Use a move-only header-only `xrif` owner. The constructor records the return code of xrif_new. Other functions return the C result, including invalid-ID sentinels after failed construction, close or move. The destructor releases the ID. Require quiescence before moving or destroying an object. Use explicit close to observe cleanup errors. Preserve signatures without the handle, including the two header writers with trailing IDs, and offer the five stateless utilities as static methods. Keep the public header directly readable without preprocessing the internal operation list. Expand that list in tests to catch missing wrappers and verify the invalid-ID contract of all 168 handle operations. Keep C++ dependencies confined to interface targets and C++ tests.

Use standalone CTest with Release-active checks and C++17 type traits for ownership, exhausted registries, moved-from and failed objects, borrowed storage, timestamp data and header-based round trips. Both linkage modes passed with default capacity and with one slot under ASan/UBSan. All 36 normal Release suites passed. The installed package passed C11-only and C++17-only consumers with static and shared linkage, including XZ. The README example compiled and ran. Verified exported documentation for all 173 operations and utilities. The C library has no C++ runtime dependency.

## Follow-up coverage work

The first combined capture rejected stale counters because the source changed during the run. Rebuild from a stable tree for the final measurement. Remove 21 duplicate null checks reached only after successful shared validation. Check the same null inputs directly through private dispatch. Use the native object representation for the two bytepack bytes and leave the dedicated 16-bit Paeth loop as the only 16-bit implementation. Add coverage for missing payloads, malformed headers and clock residuals, unsupported packing and wide AUTO selecting MEAN with an unlimited setting. Six Release suites and four ASan/UBSan suites passed, including actual 1/2/4-thread transform checks.

## Codec fault injection

Test XRIF’s error propagation by building test-local adapters with selected native calls failing while retaining real allocation and cleanup. Verify ordinary retries after LZ4, LZ4HC, FastLZ, Zstandard and Rice errors. Cover large Rice directory allocation, live Zstandard parameters, zlib cleanup and replacement, exact decompressed lengths and adaptive fallback.

The Zstandard setter reported level 4 after an injected native error even though the live context retained −1. Publish the new setting only after acceptance. Document actual clamping and failure behavior. Five targeted suites passed with the external codecs enabled and five with them disabled. Verified C11/C++17 consumers and refreshed the setter documentation. The new successful FastLZ retry reproduced the existing bundled encoder’s alignment diagnostic in UBSan. Track the fix separately.

## FastLZ sanitizer regression

The new failure/retry test reached the known unaligned word accesses in the bundled FastLZ encoder. Make a separate, targeted vendor fix. Read words via byte copies, copy precisely the requested literal count and widen the high byte before shifting it on the portable path. The previous portable short-run loop copied eight times the requested length. The new offset-buffer regression exposed a further four-byte read with only three source bytes left after a final match. Skip the unused hash update at that terminal position in both compression levels.

The original and corrected native library produced identical bytes on 4,040 cases at levels 1 and 2, covering lengths 16–511 and selected larger boundaries through 131,072, constant, random, repeating and four-symbol inputs. The portable branch also round-tripped the matrix on this machine. All 50 FastLZ checks and all 31 fault, API, contract and XZ checks passed under ASan and UBSan without disabling alignment checks. Leak detection was disabled under the sandbox. The bundled code retains its own formatting.

## XZ camera check

Run one verified encode/decode per codec on each spatial-experiment prefix. Check the input fingerprints across codecs. Sizes exclude XRIF headers. XZ, Zstandard and LZ4 use MEAN-100 and BITPACK. XRIF Rice uses its own internal predictor. Timing was omitted because coverage and Release tests were running concurrently.

| Cube | Frames | Raw bytes | XZ | Zstandard | LZ4 | XRIF Rice |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| PWFS1 | 100 | 2,880,000 | 1,451,932 | 1,523,005 | 1,540,472 | 1,579,954 |
| PWFS2 | 100 | 2,880,000 | 1,311,884 | 1,389,967 | 1,420,602 | 1,345,254 |
| Science | 8 | 16,777,216 | 8,833,396 | 9,276,063 | 9,391,668 | 8,608,947 |

Preset 1 XZ saved 4.7–5.6% against Zstandard on these prefixes. Rice remained smaller on science. Added the availability switch and Paeth selectors to the usage guides.

## C++ link verification

The integrated coverage target with one randomized trial passed all 33 suites and measured 698/698 functions and 4,311/4,343 lines, including 179 functions and 371 lines in the C++ header. All 37 full Release suites passed. A stricter link check found six C++ method references resolving to same-named groups instead of functions. Disambiguate them with the C signature. Keep the included operation list out of Doxygen's ownership case to avoid attaching that test to the included file. Verified all 173 return links against their HTML anchors, all 263 C cases and both C++ cases, plus shared and static C++ tests.

## Rice symbol boundaries

Consume a group of 32 unary zero bits only when all 32 are available. Use one check for the terminating bit, including a partial final group. Preserve the quotient limit and on-wire representation. Exercise insufficient encoder space, missing block tags, truncated literal and remainder data and an out-of-range quotient alongside the existing long-prefix checks.

The API and Rice suites passed in the full Release build, with optional backends and OpenMP disabled, and under ASan and UBSan.

## Allocation, registry and codec boundaries

Exercise the allocation fallback when the cube fits LZ4 and a MEAN reference would exceed the input limit. Intercept allocation so no large buffers are needed. Verify the fatal POSIX mutex paths in an isolated registry copy with simulated failures. Add checks for short buffers, size overflow, invalid FastLZ levels, surplus Rice bytes, hybrid worker limits and recovery after a Zstandard plane error.

The first capture reached all 4,341 lines but missed one of 699 function records. The fault-injection build names its private copy of the wide folding helper differently to avoid a symbol collision. Feed the reference failure test actual packed 16-bit and 64-bit MEAN residuals. Confirm that a failed decode leaves both the reference and residuals unchanged, then retry and compare every original byte.

## Final validation

GCC 15 and LCOV reported **699/699 functions and 4,341/4,341 lines** across 31 project source files, including 179/179 functions and 371/371 lines in the C++17 header. The clean coverage build passed all 33 suites with OpenMP, zlib, Zstandard, XZ and C++ tests enabled. Reproduce with `OMP_NUM_THREADS=4 CFLAGS=-DXRIF_TEST_TRIALS=1 cmake --build <build-dir> --target coverage` after configuring those dependencies. This uses one randomized trial per geometry. The counts cover instrumented project sources for this configuration, including test-local copies. They exclude bundled libraries, generated tables and benchmarks. They do not measure branch coverage.

All 37 Release tests passed with normal repetition counts. Nine targeted suites passed with OpenMP and all three external codecs disabled. The installed C11 and C++17 consumers passed with shared and static libraries. Targeted ASan and UBSan runs passed for registry, allocation, codec failure, API, Rice, MEAN, wide integer, timestamp and both C++ linkage suites. Leak detection was disabled. Verified the generated groups for 270 C and two C++ cases and all 173 C++ links. The 15 existing Doxygen configuration and layout warnings remain.

Keep MagAO-X migration and floating-point transforms for separate work. The fixed predictors remain benchmark options. Revisit them with optimized implementations if their size benefit warrants it.
