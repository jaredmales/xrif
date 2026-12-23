# Before and after the XRIF handle migration

## Question and approach

Measure the cost of generation checks, shared and exclusive admission, and zlib sizing on the same machine. Compare an isolated build of `b3f45a9` with an isolated snapshot of the implementation on `jrmales/generational-handles`. Use the same optimized build configuration, dependencies and public-API driver. Keep the local FITS data, previous results and library sources untouched.

- Use the existing camera cube and the previous-frame differencing, reorder and codec combinations from the local benchmarks. Measure elapsed time around the public encode and decode calls so registry costs are included. Exclude file I/O, allocation and direction switches from these timings.
- Measure small frames, handle operations and separate concurrent handles to expose overhead that bulk throughput can hide. Measure configured zlib bounds separately from standalone queries.
- Warm up before timing, alternate the order of the two builds and pin workers to the same cores. Compare medians and paired variation. Require successful return codes, byte-for-byte round trips and matching compressed outputs. Treat small differences within run-to-run variation cautiously.

## Measurements

The median paired change in round-trip time across the 18 camera configurations ranged from −0.85% to +0.97%. Single-worker LZ4 with bytepack took 14.69 ms before and 14.82 ms after. All ten pairs with four callers on independent 16×16 images showed lower throughput after migration. Median wall time per completed operation increased 9.33% (middle half +5.79% to +10.18%). With 120×120 images the same comparison was −0.41% (−0.74% to +1.32%).

### How to read the results

- Each arrow shows the median before and after. For each pair, add encode and decode times and calculate the percentage change from the old total to the new total. The last columns give the median and interquartile range of those changes. Positive means slower. Because the paired changes are calculated before taking the median, they can differ from the ratio of the two displayed medians.
- Workers apply to a single handle. The library can use OpenMP in parallel stages. The reorder labels `byte`, `renibble` and `bit` mean bytepack, bytepack with renibble and bitpack.
- There were ten pairs per camera configuration and eight per larger cube. One original-build encode of the 1 GiB cube took 3.50 s. We retained it and added four more pairs for both larger inputs. These measurements characterize one machine and workload. Small differences do not establish a general speedup or slowdown.

### Camera cube

| Input | Workers | Codec | Reorder | Encode ms | Decode ms | Round trip ms | Change | Middle 50% (%) |
|---|---:|---|---|---:|---:|---:|---:|---:|
| camwfs | 1 | lz4 | bit | 33.32 → 33.41 | 72.60 → 72.43 | 105.94 → 106.01 | +0.13% | +0.03 to +0.19 |
| camwfs | 1 | lz4 | byte | 8.74 → 8.80 | 5.97 → 6.00 | 14.69 → 14.82 | +0.78% | -1.06 to +1.39 |
| camwfs | 1 | lz4 | renibble | 14.43 → 14.45 | 12.10 → 12.02 | 26.49 → 26.45 | 0.00% | -0.64 to +0.85 |
| camwfs | 1 | zlib | bit | 89.88 → 89.70 | 96.56 → 96.06 | 186.52 → 185.81 | -0.17% | -0.44 to +0.14 |
| camwfs | 1 | zlib | byte | 80.60 → 80.47 | 46.57 → 46.31 | 127.25 → 126.91 | -0.03% | -0.31 to +0.20 |
| camwfs | 1 | zlib | renibble | 83.48 → 83.55 | 53.33 → 53.41 | 136.80 → 137.08 | -0.17% | -0.31 to +0.05 |
| camwfs | 1 | zstd | bit | 35.24 → 35.20 | 73.14 → 73.29 | 108.47 → 108.78 | +0.12% | -0.16 to +0.47 |
| camwfs | 1 | zstd | byte | 15.71 → 15.74 | 9.43 → 9.45 | 25.08 → 25.10 | -0.69% | -0.91 to +0.17 |
| camwfs | 1 | zstd | renibble | 18.68 → 18.64 | 13.79 → 13.73 | 32.49 → 32.39 | 0.00% | -1.60 to +1.19 |
| camwfs | 4 | lz4 | bit | 14.44 → 14.54 | 24.71 → 24.78 | 39.21 → 39.37 | +0.97% | -0.07 to +1.86 |
| camwfs | 4 | lz4 | byte | 10.22 → 10.23 | 8.38 → 8.21 | 18.65 → 18.53 | -0.85% | -3.32 to +0.88 |
| camwfs | 4 | lz4 | renibble | 10.49 → 10.55 | 8.59 → 8.58 | 19.06 → 19.15 | +0.18% | -0.79 to +1.13 |
| camwfs | 4 | zlib | bit | 71.44 → 71.32 | 47.56 → 47.86 | 119.20 → 119.20 | -0.04% | -0.29 to +0.23 |
| camwfs | 4 | zlib | byte | 81.94 → 82.17 | 49.12 → 49.19 | 131.10 → 131.35 | +0.01% | -0.11 to +0.40 |
| camwfs | 4 | zlib | renibble | 79.74 → 80.11 | 50.45 → 50.31 | 130.26 → 130.61 | -0.06% | -0.36 to +0.32 |
| camwfs | 4 | zstd | bit | 16.40 → 16.32 | 25.30 → 25.20 | 41.80 → 41.65 | -0.31% | -0.63 to -0.10 |
| camwfs | 4 | zstd | byte | 17.23 → 17.23 | 11.64 → 11.71 | 28.89 → 29.11 | +0.36% | -0.59 to +1.49 |
| camwfs | 4 | zstd | renibble | 14.89 → 14.89 | 10.23 → 10.20 | 25.10 → 25.14 | -0.26% | -0.93 to +0.85 |

### Larger cubes

| Input | Workers | Codec | Reorder | Encode ms | Decode ms | Round trip ms | Change | Middle 50% (%) |
|---|---:|---|---|---:|---:|---:|---:|---:|
| aol0 | 1 | lz4 | renibble | 742.09 → 743.94 | 740.85 → 741.13 | 1484.43 → 1485.50 | +0.46% | +0.05 to +0.70 |
| camsci1 | 1 | lz4 | renibble | 974.94 → 976.52 | 891.65 → 894.01 | 1866.38 → 1870.11 | +0.27% | -0.15 to +0.39 |

## Independent callers and handle operations

Each caller owns its own handle and runs with internal parallelism disabled. The four-caller numbers are elapsed wall time divided by total operations across all four cores. They measure aggregate throughput. A single call may take considerably longer. Each result summarizes ten paired batches.

| Operation | Callers | Unit | Before | After | Operations per caller |
|---|---:|---|---:|---:|---:|
| 120×120 round trip | 1 | µs | 30.52 | 30.31 | 1,200 |
| 120×120 round trip | 4 | µs | 8.27 | 8.19 | 2,000 |
| 16×16 round trip | 1 | ns | 2,189.11 | 2,174.93 | 20,000 |
| 16×16 round trip | 4 | ns | 583.40 | 634.93 | 2,000 |
| `xrif_width` | 1 | ns | 0.52 | 11.68 | 1,000,000 |
| `xrif_width` | 4 | ns | 0.15 | 104.69 | 100,000 |
| `xrif_new` + `xrif_delete` | 1 | ns | 15.67 | 34.86 | 100,000 |
| `xrif_new` + `xrif_delete` | 4 | ns | 4.39 | 280.49 | 10,000 |
| zlib bound, zlib configured | 1 | ns | 9.16 | 14.80 | 500,000 |
| zlib bound, LZ4 configured, repeated | 1 | ns | 7.89 | 18,224.30 | 3,000 |
| zlib bound, LZ4 configured, first call | 1 | µs | 15.76 | 30.69 | 2,000 |
| Create, configure LZ4, allocate, query zlib once, delete | 1 | µs | 18.40 | 35.92 | 2,000 |

The frame tests use LZ4 and bytepack on the first 120×120 image or its first 256 consecutive samples. They check the decoded bytes after each warm-up and timed batch. The getter loop checks the accumulated width. The upper limit on throughput in a tight getter loop matters mainly for callers that repeatedly fetch unchanged properties. The new shared registry mutex protects admission and release even when handles differ. It is released during codec work.

All zlib sizing rows use `xrif_min_compressed_size_zlib()` for one 120×120 image. With zlib configured, the new implementation reads a cached bound. With LZ4 configured, the old implementation retained a stream after the first query. The new fallback creates and releases a temporary deflater each time so a reader leaves the handle unchanged. Both versions returned 32,578 bytes in the fresh-handle test. The first-call row times only the query, with a new handle every iteration. The last row includes setup and cleanup. The different allocation patterns can affect these microsecond timings.

## Method and validation

- Linux on an Intel Core i9-12900HK, GCC 15.2.0, Release shared libraries, C11, `-O3`, OpenMP, zlib 1.3.1, Zstandard 1.5.7 and CFITSIO 4.6.3. The after snapshot matches the implementation committed with this report, built with 256 registry slots. Each revision used its own library visibility and linkage settings. This compares the full change, so it cannot isolate the mutex alone.
- Compile the same standalone C11 driver against each build's own headers and shared object. The older local C++ benchmarks access fields directly. The driver uses public functions on both revisions and measures elapsed time with `CLOCK_MONOTONIC`. Leave XRIF timing enabled. Pin the primary thread to CPU 4 and the four-worker team to CPUs 4, 6, 8 and 10. Use close binding, passive waiting and no dynamic teams. Shuffle cases within each pass and alternate which build runs first.
- Read physical unsigned 16-bit FITS samples and pass the bytes to XRIF as `XRIF_TYPECODE_INT16`. Use previous-frame differencing, default codec levels and compression on the raw buffer. Warm up each cube with one round trip. Average two timed round trips per camera sample and one per larger sample. For smaller operations, warm up with one eighth of the listed repetitions.
- All operations succeeded. Every cube decoded byte-for-byte to its original input. For each sample, the final compressed payload matched the reference for that input, codec and reorder across both revisions and worker counts. File reads, correctness checks and direction changes are outside the cube timers.

| Local input in `benchmarks/data/` | Dimensions | Raw bytes |
|---|---|---:|
| `camwfs_20210924221723911938000.fits` | 120×120×512 | 14,745,600 |
| `camsci1_20191114183721143816929.fits` | 1024×1024×512 | 1,073,741,824 |
| `aol0_wfsim.11_20_27.099960459.fits` | 120×120×30,000 | 864,000,000 |

## Follow-up

Keep the temporary-stream fallback for occasional cross-codec queries. Callers that need the same bound repeatedly can retain the result while the size, reorder and zlib settings remain fixed. For applications dominated by very small frames or repeated getters on independent handles, profile registry contention with the application's actual call mix before changing the locking scheme.
