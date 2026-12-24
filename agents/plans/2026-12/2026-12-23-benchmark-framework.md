# A common benchmark runner for XRIF

2026-12-23 · Analysis and proposed work · XRIF `ab96ba0`

**Build one optional C11 executable that runs one fully specified case per invocation.** Share input, timing, verification and reporting across XRIF and the external comparisons. Leave case sweeps, cross-build comparisons and plots to later scripts. The first release should work with bundled LZ4 and generated data alone.

**Correctness comes first.** All camera cases tested here round-tripped, but both parallel bitpack and parallel renibble silently changed pixels on smaller inputs. The [parallel packing fix](2026-12-23-parallel-packing.md) addresses both failures and records the compatibility checks. A successful return code alone cannot qualify a sample.

This review adds only the plan. The local `benchmarks/` and `experiments/` trees are untracked. The observations below preserve the relevant cases even in a clean checkout. No old programs, results or data need to be overwritten or imported wholesale.

## What the old results measure

| Local source under `benchmarks/` | Workload and output | Problem to address |
|---|---|---|
| `xrif_benchmark_zstd.cpp` | LZ4, Zstandard and zlib on two cubes. For each codec, previous-frame differencing with bytepack, renibble or bitpack, plus a no-difference/no-reorder control. | Despite the filename this runs all three codecs. It averages internal encode seconds over 10 iterations, reduced to 5 for the second cube's renibble and bitpack. It reports the last ratio. |
| `xrif_benchmark_zstd_mt.cpp` | Same helper, nine transformed cases on the first cube, 10 iterations each. The second cube is compiled out. | Only the parallel flag is set. The worker count is unknown. |
| `xrif_benchmark_lz4.cpp`, `xrif_benchmark_zlib.cpp` | One encode each on the science cube, respectively previous/renibble/parallel and previous/bitpack/serial. Print to stdout. | No decode or repetitions. Neither produces the files labeled “only”. |
| `xrif_benchmark_rcomp.cpp` | One CFITSIO Rice encode of the entire first cube, block size 32. | Includes a machine-specific absolute path to `ricecomp.c`. No size/error check or decode. The output size counts only the Rice stream. |
| `cblosc_pwfs_cube.cpp` | One Blosc2 encode with Zstandard, shuffle, two-byte elements, automatic block size and level **9** despite a comment saying 5. | Writes results before decompression and comparison. Check compressor selection and exact output length. Preserve attribution if adapting this example. |

The four XRIF sources dereference `xrif_t`, now an integer ID. They overwrite unchecked status codes and omit `xrif_delete`. The repeated loops copy input once and depend on the preceding unchecked decode for the next encode. A failed setup, damaged input or exhausted handle registry could invalidate later rows. Hard-coded paths, unchecked output streams and truncating filenames also make unattended runs unreliable.

- The old XRIF time covers differencing through compression. It excludes decode, direction changes, I/O and setup. The “only” controls still call XRIF, including the copy in `xrif_impl_reorder_none`. Label them **XRIF with transforms disabled**. A direct codec API call would be a different benchmark.
- The reported ratio is **payload bytes / original pixel bytes**. Lower is smaller. Values above one are valid expansion. This excludes any XRIF header or FITS container. The denominator stays the original size even for padded reorders. The Blosc console suffix “x” is misleading for this convention.
- `plots/xrif_benchmarks_pwfs1.gp` divides by a literal 0.191171 seconds, matching the saved Rice time. It shows 17 of 23 first-cube rows, omitting all six parallel bytepack and renibble cases. The startup and shutdown files it loads are absent from the tree. Future plots should select a measured baseline from the same run, identify the subset and label the ratio direction. Omit relative time if the baseline is missing or invalid.
- The standalone Zstandard example under `data/Source/` reads an already reordered file and uses level −5. Keep it out of this matrix. Likewise keep dictionary training, instrumented codecs and registry microbenchmarks separate from whole-cube measurements.

## Independent result check

I built the current shared library in isolated Release directories with GCC 15.2 and OpenMP. Automatic detection found zlib 1.3.1 but missed Zstandard. A second configuration used a local 1.5.7 header and the matching system library. Temporary C11 probes used the public API, CFITSIO 4.6.3 and a locally unpacked Blosc2 2.23.0. I did not run the old binaries. Their exact build, dependencies, runtime settings and individual timings are unknown.

The FITS files in `benchmarks/data/` all have three axes, `BITPIX=16`, `BZERO=32768` and `BSCALE=1`. I read physical unsigned samples with `TUSHORT`, then used their bytes as `XRIF_TYPECODE_INT16` with depth 1 and axis 3 as frames. All observed values fit signed 16 bits. This follows the [handle comparison](2026-12-22-handle-benchmarks.md).

| Case | Local FITS filename | Width × height × frames | Raw bytes | Observed range |
|---|---|---:|---:|---:|
| pwfs1 | `camwfs_20210924221723911938000.fits` | 120 × 120 × 512 | 14,745,600 | 331–3,075 |
| pwfs2 | `aol0_wfsim.11_20_27.099960459.fits` | 120 × 120 × 30,000 | 864,000,000 | 301–16,383 |
| science | `camsci1_20191114183721143816929.fits` | 1024 × 1024 × 512 | 1,073,741,824 | 319–25,324 |

I checked configured defaults (LZ4 acceleration 1, Zstandard level −1, zlib level 6 and strategy 3), API status, payload bounds, the saved XRIF ratio against integer byte counts, positive internal and monotonic call times and every decoded byte. I used one handle per case and changed direction outside the timers. Parallel runs requested four workers with dynamic teams disabled and checked a four-worker OpenMP region. The historical “mt” team size cannot be inferred.

| Check | Outcome |
|---|---|
| All 35 local result files | Expected labels and finite positive times and ratios. **33 of 35** ratios reproduced to six significant digits. |
| pwfs1 XRIF | All 21 ratios matched. Three round trips per case. The compressed bytes matched across repetitions and all nine serial/parallel pairs. For example, LZ4 without transforms produced 14,799,946 bytes (1.00369), versus 9,282,377 (0.629501) with previous/bytepack. |
| pwfs2 XRIF | One round trip per case. 11 of 12 ratios matched. Previous/bitpack/Zstandard gave 442,178,854 bytes (0.511781), versus 0.511782 saved. Five more round trips reusing decoded input gave the same byte count. |
| Science | Both one-off configurations round-tripped once. LZ4 gave 606,963,236 bytes (0.565279) and zlib 543,038,658 (0.505744). No corresponding archived files. |
| Rice and Blosc2 on pwfs1 | Both decoded exactly. Rice gave 8,089,500 bytes (0.548604), matching the file. Two Blosc2 runs with one worker gave 8,576,657 bytes (0.581642), versus 0.581709 saved. The old executable references `libblosc2.so.2`. The new run used `libblosc2.so.7`. |

Rounding the new byte ratios to six significant digits does not explain either difference. The files lack exact payloads and sufficient metadata to assign a cause. Retain them as historical observations. Do not make them golden values. The old elapsed-time rankings cannot be validated from these files. They mix single calls and means, use different timer boundaries and give no dispersion, warm-up policy or machine configuration.

## Reproduced parallel correctness issue

A separate public-API check exposed errors the camera cases missed. To reproduce on this build, use width 17, height 13, depth 1, signed 16-bit samples `(173 * i + 7919) % 16384` for zero-based linear index `i`, previous differencing, LZ4 and the indicated reorder. Disable dynamic teams. For each case restore the original input before each of 2,000 encode/decode pairs, switch directions explicitly and compare every byte. All calls returned success. Counts varied across runs.

| Frames | Reorder | Four-worker mismatches in three runs, each out of 2,000 |
|---:|---|---:|
| 3 | bitpack | 117, 78, 161 |
| 2 | renibble | 5, 10, 9 |
| 2 | bitpack | 139, 574, 145 |

Serial controls and bytepack at one, two and four workers passed. Some two-worker runs also failed for the packed methods. To isolate the stage I differenced once serially, saved the result and compared repeated reorders against a serial reference, then unreordered without a codec. With four workers, 62 of 2,000 three-frame bitpack results and 11 of 2,000 two-frame renibble results differed already at reorder and failed inversion.

In `src/xrif_reorder_bitpack.c` the parallel pixel loop adds into words shared by groups of 16 pixels. In `src/xrif_reorder_bytepack_renibble.c` pairs of pixels add into shared bytes. Splitting a group between workers allows conflicting updates. The latter concern was noted in the [October audit](../2026-10/2026-10-11-xrif-bug-audit.md). This evidence concerns parallel packing and does not explain the serial pwfs2 discrepancy.

**Update after the review.** The [parallel packing fix](2026-12-23-parallel-packing.md) assigns complete groups to workers. The repaired runs matched the old serial payloads on pwfs1. Include both parallel methods on builds with the fix and continue verifying every iteration. Report an invalid bitpack layout as a failed case. Older builds with the races should remain diagnostic only.

## Proposed implementation

### 1. Make the build opt-in

Add this to the root `CMakeLists.txt` after `add_subdirectory(src)`, independently of `BUILD_TESTING` and Check discovery.

```cmake
option(XRIF_BUILD_BENCHMARKS "Build the XRIF benchmark runner" OFF)
if(XRIF_BUILD_BENCHMARKS)
    add_subdirectory(benchmarks)
endif()
```

- In a new `benchmarks/CMakeLists.txt`, explicitly list sources for `xrif_benchmark`, require `c_std_11` privately and link `xrif::xrif-shared` privately. Use `<xrif.h>` and the target's generated configuration. Keep the existing CMake 3.12 baseline, C-only project and install/export rules. No benchmark code or dependencies in the library, no automatic runs or data downloads.
- Use `XRIF_HAVE_ZLIB`, `XRIF_HAVE_ZSTD` and the existing OpenMP configuration. Never infer availability from a declared symbol or parallel flag. Start with LZ4 and the two enabled external XRIF codecs. Add LZ4HC and FastLZ later through the same case table.
- Inside the option, discover CFITSIO and Blosc2 independently and quietly using imported targets, with pkg-config where available. FITS input and Rice are separate capabilities. Compile/link probe `fitsio2.h` and both Rice functions before enabling Rice. Never include an external implementation file. Blosc2 can use generated data without CFITSIO. Report capabilities at configure time and from `--list`. Fail an explicit unavailable request without substituting another case.
- Add targeted ignore entries for local data, objects, old executables, results and generated plots. Track the new sources and instructions explicitly. Preserve the existing untracked work. Do not glob sources or require mxlib, Eigen, C++, Python or plotting tools.

### 2. Share the workflow and keep backend-specific work small

Use a private case structure, immutable input buffer and result structure. Put argument handling, the repeat loop and output in a common runner, deterministic input generation and optional FITS loading in an input module, and setup/encode/decode/cleanup for each backend in adapters. Reuse the public-API timing and comparison pattern in the local `experiments/zstd-dictionaries/measure.c`. Keep the new target self-contained and free of experiment-specific context access.

1. Resolve and validate one case before allocation. Require positive dimensions and repetitions, nonnegative warm-ups and checked products for samples, bytes, offsets, backend integer limits and buffer bounds. Reject incompatible options. Provide a small deterministic, versioned synthetic cube and seed by default. Accept an explicit FITS path with an optional frame range. Validate axes, scaling, nulls and representability. Reject unsupported conversions. Record the selected pixel bytes' checksum and byte order.
2. For XRIF use one ID per case, `xrif_new`, `xrif_set_size`, `xrif_configure`, codec settings, `xrif_set_omp_parallel` and `xrif_allocate`. Verify effective settings and storage through accessors. This matches the historical direction-switch workload, limits memory for GiB inputs and works with `XRIF_MAX_HANDLES=1`. Switching direction can recreate zlib/Zstandard contexts. Give persistent encoder/decoder pairs a separate mode if added later.
3. For serial runs disable XRIF parallelism. For parallel runs set the OpenMP runtime team size, disable dynamic adjustment, probe a team and record requested and observed counts. Reject a mismatch. `xrif_set_omp_numthreads` only stores a value. A probe does not prove that every stage uses that many workers. Keep XRIF transform workers, backend threads and concurrent callers distinct.
4. Use the same loop for warm-ups and samples. Restore original bytes, select compression, time encode, validate the payload length against actual capacity, select decompression, time decode, verify the expected length where returned and compare every original byte. Keep direction switches, copies, checks, setup and I/O outside both timers. Use the backend's safe output bound, including overhead for incompressible data. Reject errors and zero lengths. Check Rice's status separately from Blosc's returned byte count.
5. On any error identify the case, phase and iteration on stderr, release all owned resources and return nonzero. Check cleanup and output errors. Keep rows until the case passes, then emit them. Consumers must reject output from a failed process. Never publish a partial average.

### 3. Define a stable interface for later automation

After implementation, the following commands would build and run one case from the repository root with a single-configuration generator.

```sh
cmake -S . -B build-bench -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DXRIF_BUILD_BENCHMARKS=ON
cmake --build build-bench --target xrif_benchmark
build-bench/benchmarks/xrif_benchmark --list
build-bench/benchmarks/xrif_benchmark --input synthetic --backend xrif --codec lz4 \
    --difference previous --reorder bytepack --workers 1 --warmup 1 --repeat 5
```

- One measured iteration per CSV row on stdout, with a versioned header, consistent quoting and locale-independent numbers. Keep diagnostics on stderr. Default to one warm-up and five measured samples. Record iteration, case settings, input identity and geometry, raw and payload byte counts, encode and decode nanoseconds and verification status. Include build/revision when known, linked codec versions, effective levels/strategy, parallel settings and timing mode. Keep a stable case key independent of filenames and plot legends.
- Use a monotonic elapsed clock around each public call, including registry overhead. Keep XRIF performance collection enabled and cross-check `xrif_compression_ratio` against the byte counts. Optional internal stage times are diagnostics. XRIF uses `CLOCK_REALTIME` internally and excludes some call overhead. Do not mix those numbers with external timings. Flag unresolved timer intervals instead of dividing by zero.
- For [combined PREVIOUS packing](2026-12-24-combined-previous-packing.md), the zero difference interval is intentional. Compare the sum of difference and reorder times across staged and combined encoders.
- Derive `payload_bytes / raw_bytes`, throughput in raw MiB/s for each direction and paired round-trip time `encode_ns + decode_ns`. Retain individual samples. Later scripts can report medians and interquartile ranges, alternate revisions, pin workers and record CPU, affinity and build flags as in the handle comparison. Keep file I/O and setup latency separate. No scripts or performance thresholds in this step.

## Acceptance checks for implementation

- Configure fresh builds with benchmarks off and on, including tests off, optional codecs off, OpenMP off and no FITS or Blosc2. Check that the off build performs no benchmark discovery and that the minimal on build runs a synthetic LZ4 case. Repeat with all dependencies and verify capability reporting and unavailable-case errors.
- When testing is enabled, register small deterministic correctness checks without timing gates or private data. Exercise malformed inputs, overflow, incompressible data, forced decode mismatch, repeated cleanup and output failure. Run sanitizer checks on allocation and bounds paths. Verify row counts exclude warm-ups and recompute every reported metric from raw fields.
- Recheck the local matrix above using explicit paths, validated worker settings and identical input checksums. Compare serial and parallel results after the packing repair. Require exact decoded bytes, investigate unexpected same-build payload changes and allow documented codec-version differences. Use optimized, uninstrumented builds for performance measurements.
- Document build flags, case definitions, units, limitations and example invocations in `benchmarks/README.md` and link it from the root README. Revisit batch scripts and replacement plots only once the executable and schema are stable.
