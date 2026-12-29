# A common benchmark runner for XRIF

Original review on 2026-12-23 at `ab96ba0` · Updated 2026-12-25 after the automation and portability follow-up

**Milestones 1 through 3 are implemented.** The [optional C11 runner](../../../benchmarks/README.md) runs one synthetic or FITS case per invocation with XRIF, vendored Rice or optional Blosc2. Synthetic XRIF cases work with bundled LZ4 alone. The [camera comparisons](../../../benchmarks/README.md#camera-comparison-plots) compare stock Rice with XRIF method 150. [Automation and validation](2026-12-25-benchmark-automation.md) cover sweeps, paired builds, plot generation, persistent handles, LZ4HC, FastLZ, portability and both historical size discrepancies.

**The parallel correctness prerequisite is complete.** The [packing repair](2026-12-23-parallel-packing.md), [combined encoder](2026-12-24-combined-previous-packing.md) and [decoder improvements](2026-12-24-previous-decode.md) are on `dev`. Use this revision as the new reference. The historical failure counts below explain why the runner must compare every decoded byte, including warm-ups.

The runner uses explicit source lists, excludes the legacy programs and reads local camera data only on request. The dictionary experiments under `experiments/zstd-dictionaries/` are tracked separately.

## Implementation order

| Milestone | Scope | Completion check |
|---|---|---|
| 1. Synthetic XRIF runner | Opt-in CMake target, one-case CLI, deterministic INT16 input, public XRIF adapter, monotonic timing, byte verification, CSV and CTest coverage. Include bundled LZ4 and expose zlib and Zstd when enabled in XRIF. | A clean build with tests, OpenMP and optional codecs disabled can run the LZ4 control and all three packing methods. A parallel build reproduces the same inputs and validates worker counts. |
| 2. Camera inputs | Add optional CFITSIO loading, explicit frame ranges and the historical XRIF cases below. Reuse the same adapter, timers and output. | Reproduce the 21 pwfs1 cases, 12 pwfs2 cases and two science cases. Check exact reconstruction, input identity, effective settings and payload lengths. |
| 3. External comparisons | Add independently selectable Rice and Blosc2 adapters. Document backend-specific settings and byte accounting. | Both adapters pass the same verification loop. Disabling either comparison leaves other cases usable. |
| 4. Automation | Drive the CLI from scripts for sweeps, paired revision comparisons and plots. | Consume the stable schema and reject failed or incompatible runs. Implemented separately from the C runner. |

### First milestone decisions

- Default to the synthetic `ramp-v1` smoke case, 17 × 13 × 1 × 3 in width, height, depth and frame order. Generate native INT16 samples as `(173 * i + seed) % 16384` with seed 7919 and zero-based linear index. This reproduces the uneven partitions from the original failure. Use explicit camera-sized cases for throughput comparisons. The ramp is unusually compressible after differencing.
- Support `none/none` as the XRIF control and `previous` with `bytepack`, `renibble` or `bitpack`. Start with default codec settings, compression on raw and one handle that switches direction. Do not change library defaults. Use one worker for the control. For transformed cases compare one and four workers on the same input and codec settings. Reject unsupported combinations explicitly.
- Expose `--width`, `--height`, `--depth`, `--frames` and `--seed` for generated data. Keep the [existing packing tests](../../../tests/xrif_test_packed_parallel.c) as the independent layout checks. Benchmark smoke tests should exercise CLI behavior and result integrity without duplicating the transform implementation.
- Keep benchmark smoke tests under `BUILD_TESTING` in `benchmarks/CMakeLists.txt`, independent of Check and Subunit discovery. The runner must also build with `BUILD_TESTING=OFF`. Introduce the FITS and Blosc2 discovery work only with the corresponding adapters.

### Milestone 1 implementation and verification

The root option adds `benchmarks/` independently of library test discovery. The executable parses one case in `main.c`. The common runner owns input restoration, verification, warm-ups, sample storage, cleanup and CSV reporting. The XRIF adapter uses the public shared target, checks the actual settings and bounds, and times both public calls with the shared monotonic clock. Adding `noise-v1` alongside the original ramp exercises expansion and less predictable differences. The README defines both generators and the v1 output contract.

- Configured a fresh default build and confirmed no benchmark targets or discovery. The minimal Release build ran with tests, OpenMP and optional codecs disabled and one handle. With testing enabled but Check and Subunit discovery disabled, both benchmark tests passed in a strict C11 serial build. A separate source tree without Git metadata, legacy files or camera data built and ran the documented examples. The install step excluded the runner.
- With OpenMP, zlib and Zstd, all 23 Release CTest entries passed. Both benchmark tests also passed ASan, UBSan and leak detection with one handle. The verification test corrupts a byte during the warm-up and each of two measured samples in separate runs. Every corrupted run failed without publishing rows, and a subsequent valid run succeeded. Checked malformed cases, overflows, worker mismatch, small overlapping bit planes and write failure via `/dev/full`.
- An independent CSV check covered 84 cases, each with one warm-up and two measured samples. For each input it ran three codecs with serial controls and all three transforms at one and four workers. Inputs were 17 × 13 ramp cubes with two and three frames, a 120 × 120 × 512 ramp and 120 × 120 × 32 noise. All 168 rows had the 32 planned columns, positive byte counts and times, and consistent input fingerprints. Payload sizes matched across repetitions and worker counts. The small LZ4 sizes matched the reference table below.
- Validation was on little-endian Linux with GCC 15.2. Subsequent checks covered Wine and emulated big-endian s390x. Native Windows timing is still untested. Synthetic workloads are useful for reproducibility, not camera performance estimates.

### Milestone 2 implementation and verification

The historical camera workloads need arbitrary local paths and reproducible frame selections. The [case table and examples](../../../benchmarks/README.md#camera-inputs) use the same CLI as synthetic cases. This keeps dataset names and paths out of the executable. The benchmark-only `XRIF_BENCHMARK_CFITSIO` setting defaults to `AUTO`, with `ON` to require support and `OFF` to skip discovery. CMake prefers the pkg-config target and otherwise imports the detected library and headers. The XRIF library has no CFITSIO dependency.

The reader accepts three-axis primary images with 16-bit integer storage, unit scale and zero point 0 or 32768. Axis 3 maps to frames at depth 1. The optional zero-based `--first-frame` and positive `--frames` select a contiguous range, defaulting to the whole cube. Check dimensions, offsets and the remaining frame count before allocation. CFITSIO converts selected physical pixels to signed shorts, reporting overflow and nulls. Read once in bounded chunks and close the file before warm-ups. Both input sources share the fingerprint, XRIF adapter, timers, verification and 32-column CSV v1. For FITS, leave pattern and seed empty and retain the command alongside results for path and offset provenance.

On little-endian Linux with GCC 15.2, CFITSIO 4.6.3, OpenMP, zlib and Zstd, all 35 full-cube cases reconstructed exactly. The requested and observed worker counts, effective codec settings, dimensions, raw sizes and payload lengths matched the independent review cases. Reading the big-endian storage bytes independently and applying the unsigned offset reproduced all three native pixel fingerprints.

| Cube | FNV-1a 64, little-endian | Cases | Verified iterations per case |
|---|---|---|---|
| pwfs1 | `27e36a9049d3447d` | 21 | One warm-up and two measured |
| pwfs2 | `1fc329b160fbbe15` | 12 | One measured |
| science | `ac1af64fe7399434` | 2 | One measured |

All nine pwfs1 serial/four-worker pairs had equal payload lengths. The pwfs2 previous/bitpack/Zstd case again produced 442,178,854 bytes, consistent with the review below. The [Zstd version comparison](2026-12-25-benchmark-automation.md#historical-ratios) reproduced the older rounded ratio. These checks establish correctness and byte counts only.

All 23 Release CTest entries passed. Strict C11 serial builds with one handle passed both benchmark tests with CFITSIO disabled and with the fallback CFITSIO discovery path under ASan, UBSan and leak detection. Generated fixtures cover signed extremes, unsigned scaling, selected and excluded nulls and overflows, invalid geometry and scaling, truncated reads, incompatible options and frame bounds. Verified automatic discovery with testing off, automatic omission and required-mode failure with CFITSIO hidden, and no benchmark discovery in the default build.

### Milestone 3 implementation and verification

The [comparison adapters](../../../benchmarks/comparisons.c) use the existing input, timers, warm-ups, verification, cleanup and 32-column CSV v1. Both accept a single worker and fixed settings. Reject explicit XRIF codec and transform options for these cases. Before decoding, invert the input bytes outside the timers so a missing write cannot leave a correct pixel behind. Check the positive encoded size against capacity and require either a zero Rice decoder status or the exact Blosc2 decoded byte count.

- The user supplied [CFITSIO 4.8.0 Rice](../../../benchmarks/cfitsio/README.md) with its license. This supersedes the proposed system `fitsio2.h` probe. Build the source separately under `XRIF_BENCHMARK_RICE=ON` by default. A small private header isolates the symbols and diagnostics from any system CFITSIO. UBSan found signed left shifts of negative differences and overflowing bit buffers in the original encoder. Use unsigned arithmetic for those shifts and preserve the upstream formatting.
- Rice encodes the selected samples as one stream with adjacent differences and 32-pixel blocks. The initial pixel needs two bytes and each block needs four selector bits. In a block of length `n` and normal split `f`, the encoder's split rule bounds the quotient sum by `2n + floor(floor(n/2) / 2^f)`. With `n <= 32` and `f <= 13`, the remainders and unary codes together require at most `16n` bits. Higher splits use 16-bit direct coding. Allocate `raw_bytes + 2 + ceil(pixels / 64)` bytes and reject values above `INT_MAX` before calling the encoder. Some upstream overflow checks follow the writes.
- `XRIF_BENCHMARK_BLOSC2=AUTO` uses pkg-config or an imported library and checks the C context API at compile and link time. The runner checks Zstd support and effective context settings at runtime. Use reusable single-threaded contexts with Zstd level 9, byte shuffle, element size 2 and automatic block size. Reserve `BLOSC2_MAX_OVERHEAD` beyond the raw bytes, enforce the library input limit and count the complete returned chunk. The new code uses the context API independently of the legacy example's global settings.

On the full pwfs1 cube, all three cases had the same fingerprint `27e36a9049d3447d`, one worker, one warm-up and five verified measured round trips each. The Release build reproduced the independent review's byte counts on every iteration.

| Case | Payload bytes | Payload / raw | Timing mode |
|---|---:|---:|---|
| XRIF LZ4 previous/bytepack | 9,282,377 | 0.629501 | `single_handle_switch` |
| Vendored Rice 4.8.0 | 8,089,500 | 0.548604 | `rice_stream` |
| Blosc2 2.23.0 shuffle/Zstd | 8,576,657 | 0.581642 | `blosc2_context` |

The historical Blosc2 result of 0.581709 still differs from the reproduced review value. The [follow-up](2026-12-25-benchmark-automation.md#historical-ratios) reproduced both results by changing Zstd versions. A separate probe compared the patched Rice encoder against the original source on 18,432 synthetic inputs of 1 through 1,024 samples and the full pwfs1 cube. Encoded bytes matched and both decoders reconstructed the other encoder's output exactly.

All 23 Release tests passed. Strict C11 serial builds passed the benchmark tests with both comparisons off, Rice alone and Blosc2 alone, each without CFITSIO or optional XRIF codecs. Both comparisons and FITS passed together with ASan, UBSan and leak detection. Coverage includes tiny and partial blocks, expansion, invalid sizes and options, FITS ranges, disabled features and deliberate decode corruption in each backend. Verified pkg-config and fallback discovery, required-mode failure with Blosc2 hidden, a tests-off build and absence of benchmark discovery in the default build.

### Historical PWFS example 1 plot with optimized Rice

The following plot notes describe the original runs. The [current figures](2026-12-25-benchmark-automation.md#camera-run) use a shared Rice table and the integrated XRIF codec.

The original figure divided timings by a fixed 0.191171 seconds. To compare the new implementation fairly, remeasure all 17 plotted cases and add optimized Rice in one Release build. Preserve the legacy plot and results. The [new Gnuplot file](https://github.com/jaredmales/xrif/blob/b376733/benchmarks/plots/pwfs1_rice.gp) reads the [six encode times and median for each case](../../../benchmarks/plots/pwfs1_rice.csv) and locates the stock Rice row by name. The full log-scale view and the detail view both use that median as 1×. Fractions use unrounded payload and raw byte counts.

The 2026-12-24 measurements used the full pwfs1 cube, the benchmark framework at `2dfd8d2` and the [Rice experiment](2026-12-24-rice.md) in the working tree. Built both targets from `experiments/rice` with GCC 15.2, C11 Release, OpenMP, LZ4 1.8.3, zlib 1.3.1, Zstd 1.5.7 and Blosc2 2.23.0. Each case had one verified warm-up and six measured iterations. Single-worker runs used logical CPU 2 on the i9-12900HK. The original parallel worker count was unknown. Use four workers on CPUs 2, 4, 6 and 8 for the three parallel bitpack cases. The figure retains the original subset, omitting parallel bytepack and renibble.

The paired experiment verified identical 8,089,500-byte Rice streams. Stock and optimized Rice medians were 51.093 ms and 15.564 ms. The 3.28× speedup is the ratio of those medians. All 108 measured round trips passed with the same input fingerprint and size. Checked the XRIF fractions against the original results, recomputed the medians, and inspected the rendered figure. See the [rebuild commands](../../../benchmarks/README.md#camera-comparison-plots).

### PWFS2 and science comparisons

The historical PWFS2 and science runs cover different subsets of XRIF. For a direct comparison, measure the same 18 cases as the PWFS1 plot on the full 120 × 120 × 30,000 and 1024 × 1024 × 512 cubes. Use the same Release binaries, one warm-up per invocation and six measured iterations per case. Normalize each figure to the median of its own paired stock Rice encodes. Keep the earlier PWFS1 data unchanged.

The [shared layout](https://github.com/jaredmales/xrif/blob/b376733/benchmarks/plots/rice_comparison.gp) uses per-cube dimensions, input fingerprint and axis limits. It checks the case list, input identity, payload fractions, stock Rice reference and plotted bounds. The PWFS1 PNG rendered identically after moving the common code into this file. Smaller symbols separate nearby PWFS2 Zstd and zlib cases in the detail panel.

XRIF and the paired Rice experiment ran in sequence using CPU 2 for serial cases and CPUs 2, 4, 6 and 8 for parallel bitpack. Single-worker Blosc2 level 9 runs started concurrently on separate physical cores, CPU 10 for PWFS2 and CPU 0 for science. The runs share memory bandwidth and the processor power budget. Use these results for within-cube comparisons and allow for system load when comparing absolute times with earlier runs.

The original sessions ended at 20 minutes. We discarded the incomplete science Blosc2 and zlib bitpack runs and reran both zlib bitpack cases with the original settings. For science Blosc2, we split the measurements into two concurrent batches of three encodes, one on CPU 0 and one on CPU 10, each with a warm-up. Use the median of all six individual times. The laptop was on battery during the final batches. Power state was not logged per trial, so repeat on AC with a fixed power profile for controlled timing comparisons.

The paired experiment verified byte-for-byte identical Rice streams on both cubes. Speedup is the stock median divided by the optimized median.

| Full cube | Stock Rice | Optimized Rice | Speedup | Payload bytes |
|---|---:|---:|---:|---:|
| [PWFS2](../../../benchmarks/plots/pwfs2_rice.csv) | 3314.408 ms | 991.760 ms | 3.34× | 404,633,760 |
| [Science](../../../benchmarks/plots/science_rice.csv) | 3879.470 ms | 1113.547 ms | 3.48× | 550,890,846 |

All 216 measured round trips passed. We checked fingerprints, observed worker counts, payload lengths and codec settings against the runner output. Serial and four-worker bitpack produced equal lengths for every codec on each cube. We recomputed the plotted medians and fractions, checked the PDF tables and inspected both figures. Reversing the CSV rows left each rendering unchanged. The plots rejected missing or duplicate Rice cases, a mismatched input fingerprint and unequal Rice payload lengths.

### Post-merge reference checks

Temporary C11 probes exercised the merged public API in two fresh Release builds with `BUILD_TESTING=OFF` and `XRIF_MAX_HANDLES=1`. These probes preceded the runner and provided independent reference values.

- With OpenMP, zlib and Zstd disabled, the two- and three-frame ramps passed six round trips each for the four LZ4 configurations, 48 total. A 9 × 1 × 1 × 2 PREVIOUS/bitpack case returned `XRIF_ERROR_INVALID_SIZE`. The runner should exit unsuccessfully and emit no result rows for that case.
- With OpenMP, zlib and Zstd enabled, all 63 pwfs1 XRIF round trips passed. Payload lengths matched the earlier review and compressed bytes matched across all nine serial/four-worker pairs. The Rice comparison also decoded exactly. Retain the older [packing measurements](2026-12-24-parallel-packing-benchmarks.md) as historical results with their stated baselines.

The table gives observed LZ4 payload bytes on this little-endian build. Use the input fingerprint and byte counts to diagnose mismatches. Codec versions can affect sizes. Always require exact decoded bytes.

| Input | Raw bytes | FNV-1a 64 of raw bytes | None/none | Previous/bytepack | Previous/renibble | Previous/bitpack |
|---|---:|---|---:|---:|---:|---:|
| 17 × 13 × 1 × 2 | 884 | `8637eea5f4579f5c` | 889 | 93 | 235 | 229 |
| 17 × 13 × 1 × 3 | 1,326 | `d7b6b3fb9f730729` | 1,333 | 102 | 275 | 277 |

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

## Independent result check before the merge

I built the shared library at `ab96ba0` in isolated Release directories with GCC 15.2 and OpenMP. Automatic detection found zlib 1.3.1 but missed Zstandard. A second configuration used a local 1.5.7 header and the matching system library. Temporary C11 probes used the public API, CFITSIO 4.6.3 and a locally unpacked Blosc2 2.23.0. I did not run the old binaries. Their exact build, dependencies, runtime settings and individual timings are unknown.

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

## Historical parallel correctness issue

A separate public-API check exposed errors the camera cases missed. To reproduce on this build, use width 17, height 13, depth 1, signed 16-bit samples `(173 * i + 7919) % 16384` for zero-based linear index `i`, previous differencing, LZ4 and the indicated reorder. Disable dynamic teams. For each case restore the original input before each of 2,000 encode/decode pairs, switch directions explicitly and compare every byte. All calls returned success. Counts varied across runs.

| Frames | Reorder | Four-worker mismatches in three runs, each out of 2,000 |
|---:|---|---:|
| 3 | bitpack | 117, 78, 161 |
| 2 | renibble | 5, 10, 9 |
| 2 | bitpack | 139, 574, 145 |

Serial controls and bytepack at one, two and four workers passed. Some two-worker runs also failed for the packed methods. To isolate the stage I differenced once serially, saved the result and compared repeated reorders against a serial reference, then unreordered without a codec. With four workers, 62 of 2,000 three-frame bitpack results and 11 of 2,000 two-frame renibble results differed already at reorder and failed inversion.

In the original `src/xrif_reorder_bitpack.c` the parallel pixel loop added into words shared by groups of 16 pixels. In `src/xrif_reorder_bytepack_renibble.c` pairs of pixels added into shared bytes. Splitting a group between workers allowed conflicting updates. The latter concern was noted in the [October audit](../2026-10/2026-10-11-xrif-bug-audit.md). This evidence concerns parallel packing and does not explain the serial pwfs2 discrepancy.

**Update after the review.** The [parallel packing fix](2026-12-23-parallel-packing.md) assigns complete groups to workers. The repaired runs matched the old serial payloads on pwfs1. Include both parallel methods on builds with the fix and continue verifying every iteration. Report an invalid bitpack layout as a failed case. Older builds with the races should remain diagnostic only.

## Original implementation design

### 1. Opt-in build

The root `CMakeLists.txt` contains the following block after `add_subdirectory(src)`, independently of `BUILD_TESTING` and Check discovery.

```cmake
option(XRIF_BUILD_BENCHMARKS "Build the XRIF benchmark runner" OFF)
if(XRIF_BUILD_BENCHMARKS)
    add_subdirectory(benchmarks)
endif()
```

- The benchmark CMake file lists the runner sources explicitly. The executable and verification test privately link a common C11 target that brings in `xrif::xrif-shared`. Use `<xrif.h>` and the target's generated configuration. Keep the existing CMake 3.12 baseline, C-only project and install/export rules. No benchmark code or dependencies in the library, no automatic runs or data downloads.
- Use `XRIF_HAVE_ZLIB`, `XRIF_HAVE_ZSTD` and the existing OpenMP configuration. Never infer availability from a declared symbol or parallel flag. Start with LZ4 and the two enabled external XRIF codecs. LZ4HC and FastLZ now use the same case table.
- Discover CFITSIO and Blosc2 independently and quietly using imported targets, with pkg-config where available. Build the vendored Rice source as a separate translation unit. Both comparisons can use generated data without CFITSIO. Report capabilities at configure time and from `--list`. Fail an explicit unavailable request without substituting another case.
- Add targeted ignore entries for local data, objects, old executables, results and generated plots. Track the new sources and instructions explicitly. Preserve the existing untracked work. Do not glob sources or require mxlib, Eigen, C++, Python or plotting tools.

### 2. Share the workflow and keep backend-specific work small

Use a private case structure, immutable input buffer and result structure. Put argument handling, the repeat loop and output in a common runner, deterministic input generation and optional FITS loading in an input module, and setup/encode/decode/cleanup for each backend in adapters. Reuse the public-API timing and comparison pattern in [measure.c](../../../experiments/zstd-dictionaries/measure.c). Keep the new target self-contained and free of experiment-specific context access.

1. Resolve and validate one case before allocation. Require positive dimensions and repetitions, nonnegative warm-ups and checked products for samples, bytes, offsets, backend integer limits and buffer bounds. Reject incompatible options. Provide a small deterministic, versioned synthetic cube and seed by default. Accept an explicit FITS path with an optional frame range. Validate axes, scaling, nulls and representability. Reject unsupported conversions. Record the selected pixel bytes' checksum and byte order.
2. For XRIF use one ID per case, `xrif_new`, `xrif_set_size`, `xrif_configure`, codec settings, `xrif_set_omp_parallel` and `xrif_allocate`. Verify effective settings and storage through accessors. This matches the historical direction-switch workload, limits memory for GiB inputs and works with `XRIF_MAX_HANDLES=1`. Switching direction can recreate zlib/Zstandard contexts. Give persistent encoder/decoder pairs a separate mode if added later.
3. For serial runs disable XRIF parallelism. For parallel runs set the OpenMP runtime team size, disable dynamic adjustment, probe a team and record requested and observed counts. Reject a mismatch. `xrif_set_omp_numthreads` only stores a value. A probe does not prove that every stage uses that many workers. Keep XRIF transform workers, backend threads and concurrent callers distinct.
4. Use the same loop for warm-ups and samples. Restore original bytes, select compression, time encode, validate the payload length against actual capacity, select decompression, time decode, verify the expected length where returned and compare every original byte. Keep direction switches, copies, checks, setup and I/O outside both timers. Use the backend's safe output bound, including overhead for incompressible data. Reject errors and zero lengths. Check Rice's status separately from Blosc's returned byte count.
5. On any error identify the case, phase and iteration on stderr, release all owned resources and return nonzero. Check cleanup and output errors. Keep rows until the case passes, then emit them. Consumers must reject output from a failed process. Never publish a partial average.

### 3. Define a stable interface for later automation

The following commands build and run one case from the repository root with a single-configuration generator.

```sh
cmake -S . -B build-bench -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DXRIF_BUILD_BENCHMARKS=ON
cmake --build build-bench --target xrif_benchmark
build-bench/benchmarks/xrif_benchmark --list
build-bench/benchmarks/xrif_benchmark --input synthetic --backend xrif --codec lz4 \
    --difference previous --reorder bytepack --workers 1 --warmup 1 --repeat 5
```

The example emits one CSV header and five verified samples, numbered 1 through 5. The warm-up produces no row. Use consistent quoting and locale-independent numbers. Keep diagnostics on stderr.

| CSV v1 fields | Meaning |
|---|---|
| `schema_version,revision,build_type,codec_version,timing_mode` | Use version 1 and timing mode `single_handle_switch` for XRIF. Leave unknown provenance empty. |
| `input,pattern,seed,width,height,depth,frames,type,byte_order,input_fnv1a64` | Identify the exact raw sample bytes. Format the fingerprint as 16 lowercase hex digits. |
| `backend,codec,difference,reorder,acceleration,level,strategy,workers_requested,workers_observed` | Report effective settings. Leave inapplicable codec settings empty. Observed workers describe the team probe. |
| `warmup,repeat,iteration,raw_bytes,payload_bytes,encode_ns,decode_ns,verified` | Keep counts and elapsed nanoseconds as integers. Emit only successful samples with `verified=1`. |

Match runs by input identity and effective case settings. Keep revision and build provenance available for paired comparisons. For a serial/parallel comparison, vary only the worker settings. Use the raw counts and times as the source of truth for derived metrics.
- Use a monotonic elapsed clock around each public call, including registry overhead. Keep XRIF performance collection enabled and cross-check `xrif_compression_ratio` against the byte counts. Optional internal stage times are diagnostics. XRIF uses `CLOCK_REALTIME` internally and excludes some call overhead. Do not mix those numbers with external timings. Flag unresolved timer intervals instead of dividing by zero.
- For [combined PREVIOUS packing](2026-12-24-combined-previous-packing.md), the zero difference interval is intentional. Compare the sum of difference and reorder times across staged and combined encoders.
- Derive `payload_bytes / raw_bytes`, throughput in raw MiB/s for each direction and paired round-trip time `encode_ns + decode_ns`. Retain individual samples. Later scripts can report medians and interquartile ranges, alternate revisions, pin workers and record CPU, affinity and build flags as in the handle comparison. Keep file I/O and setup latency separate. No scripts or performance thresholds in this step.

## Acceptance checks by milestone

- Configure fresh builds with benchmarks off and on, including tests off, optional codecs off, OpenMP off and no FITS or Blosc2. Check that the off build performs no benchmark discovery and that the minimal on build runs a synthetic LZ4 case. Repeat with all dependencies and verify capability reporting and unavailable-case errors.
- When testing is enabled, register small deterministic correctness checks without timing gates or private data. Exercise malformed inputs, overflow, incompressible data, forced decode mismatch, repeated cleanup and output failure. Run sanitizer checks on allocation and bounds paths. Verify row counts exclude warm-ups and recompute every reported metric from raw fields.
- Recheck the local matrix above using explicit paths, validated worker settings and identical input checksums. Compare serial and parallel results after the packing repair. Require exact decoded bytes, investigate unexpected same-build payload changes and allow documented codec-version differences. Use optimized, uninstrumented builds for performance measurements.
- Document build flags, case definitions, units, limitations and example invocations in `benchmarks/README.md` and link it from the root README. Revisit batch scripts and replacement plots only once the executable and schema are stable.
