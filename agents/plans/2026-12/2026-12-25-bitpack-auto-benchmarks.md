# BITPACK benchmarks with automatic prediction

The figures and CSVs now show the [new AC sweep with XRIF Rice](2026-12-25-benchmark-automation.md#camera-run). This record describes the original measurements available at `1b22fdf`.

## Goal

Compare LZ4, Zstd, adaptive zlib and [hybrid](2026-12-25-hybrid-bitpack.md) on the same full camera cubes. Include the cost of [selecting the predictor](2026-12-25-pixell-auto.md) on every encode. Keep the earlier fixed-predictor plots available separately. Exclude Blosc2 and all other codecs, controls and reorder methods.

## Method

Use the C11 Release runner built with GCC 15.2, OpenMP and CFITSIO on the i9-12900HK. The revision is `ea9bf35` plus the adaptive zlib and hybrid changes. Blosc2 was disabled at build time. Run one job at a time on AC with the performance profile, checking both settings before, during and after each job.

| Cube | Input under `benchmarks/data` | Width × height × frames |
|---|---|---|
| PWFS1 | `camwfs_20210924221723911938000.fits` | 120 × 120 × 512 |
| PWFS2 | `aol0_wfsim.11_20_27.099960459.fits` | 120 × 120 × 30,000 |
| Science | `camsci1_20191114183721143816929.fits` | 1,024 × 1,024 × 512 |

For each cube in the order shown, run one worker pinned to logical CPU 2, then four workers pinned to CPUs 2, 4, 6 and 8. At each count use LZ4 1.8.3 acceleration 1, Zstd 1.5.7 level −1, adaptive zlib 1.3.1 level 6 with Z_RLE, then hybrid. Use the same public calls and verification for each codec. The worker count applies to XRIF's parallel stages. The LZ4 and Zstd codec calls remain serial. Adaptive zlib uses serial inflate and hybrid parallelizes both compression and decompression across planes.

Example for the four-worker PWFS2 hybrid case, from the repository root with a build in `build-bench`

```sh
taskset -c 2,4,6,8 build-bench/benchmarks/xrif_benchmark \
    --input fits --file benchmarks/data/aol0_wfsim.11_20_27.099960459.fits \
    --difference auto --reorder bitpack --codec hybrid --workers 4 --warmup 1 --repeat 6
```

Measure the complete `xrif_encode_auto()` and `xrif_decode()` calls separately. Exclude input loading, setup, restoring the original pixels, direction changes and verification. The [CSV](../../../benchmarks/plots/bitpack_auto.csv) includes each sample and the two medians in nanoseconds. Sizes exclude the XRIF header and include the hybrid directory. The [figure](https://github.com/jaredmales/xrif/blob/b376733/benchmarks/plots/bitpack_auto.png) uses one linear time scale per camera for both operations. [Rebuild instructions](../../../benchmarks/README.md#automatic-prediction-with-bitpack) are in the benchmark README.

## Findings

All codecs selected PREVIOUS for PWFS1 and PIXELL for PWFS2 and science. LZ4 was fastest to encode and decode on all three cubes at both team sizes. Zstd reduced payload size relative to LZ4 on all three. Hybrid produced the smallest payload on PWFS2 and science. Adaptive zlib was 54 bytes smaller on PWFS1.

The table compares hybrid with adaptive zlib at the same worker count. A speedup is adaptive zlib time divided by hybrid time. Changes in bytes are hybrid minus adaptive zlib.

| Cube | Payload change (bytes) | Encode, 1 worker | Encode, 4 workers | Decode, 1 worker | Decode, 4 workers |
|---|---:|---:|---:|---:|---:|
| PWFS1 | +54 | 1.08× | 1.08× | 0.98× | 2.71× |
| PWFS2 | −388,639 | 1.19× | 0.98× | 1.13× | 3.13× |
| Science | −52,824 | 1.11× | 0.93× | 1.14× | 2.96× |

Hybrid's largest advantage over adaptive zlib was four-worker decode. On the science cube, hybrid took about 8% longer to encode with four workers. These are sequential runs on one host. Small timing differences can vary with load and clocks. The fixed-predictor measurements were made separately, so this comparison does not isolate predictor selection overhead.

## Validation

The benchmark CLI, benchmark verification and hybrid codec tests passed in the Release build. All 144 timed round trips across 24 cases verified on AC power from 13:55 to 13:59 MST on December 25. Checked the dimensions, input fingerprints, raw sizes, codec settings and versions, selected predictors, observed team sizes and six sample numbers per case. All payload sizes matched across repetitions, worker counts and the earlier fixed-predictor runs for each selected predictor.

Recomputed all 48 medians and checked them against the figure along with every displayed byte count, percentage and predictor. Reversing CSV row order reproduced the same figure. The plot rejected missing or duplicate cases, fixed or inconsistent predictor labels, mismatched worker payloads, incorrect input fingerprints, nonpositive timings and incompatible reordering.

## Time relative to stock Rice

The [encode](https://github.com/jaredmales/xrif/blob/b376733/benchmarks/plots/bitpack_auto_rice_encode.png) and [decode](https://github.com/jaredmales/xrif/blob/b376733/benchmarks/plots/bitpack_auto_rice_decode.png) figures use the same 24 automatic cases and the three single-worker stock Rice references from the [earlier AC suite](2026-12-25-ac-camera-benchmarks.md). The star marks stock Rice. The filled and open diamonds use the paired optimized Rice measurements archived at `1b22fdf:benchmarks/plots/optimized_rice_workers.csv` at one and four workers so that both timings come from the same experiment. Hybrid uses pentagons. Stock Rice, optimized Rice and XRIF were measured separately, so small differences can reflect clocks and load.

The [plot script](https://github.com/jaredmales/xrif/blob/b376733/benchmarks/plots/bitpack_auto_rice.gp) divides each case median by the stock Rice median separately for encode and decode. As in the fixed-predictor plots, stock Rice is 1× and shorter times appear to the left. The horizontal scale is logarithmic and shared across cameras. Vertical limits vary by camera. The ordinate is payload bytes as a percentage of raw input bytes. The table also gives the percentage change relative to stock Rice. Some adaptive zlib and hybrid points nearly coincide, so the table preserves their separate values.

| Cube | Hybrid encode, 4 workers | Hybrid decode, 4 workers | Hybrid bytes vs Rice |
|---|---:|---:|---:|
| PWFS1 | 0.312× | 0.246× | −4.889% |
| PWFS2 | 0.299× | 0.237× | −1.033% |
| Science | 0.316× | 0.251× | −2.219% |

### Parallel Rice experiment

The standalone C11 prototype compared [optimized Rice](../../../src/optimized_ricecomp.c) with four OpenMP workers on the full cubes above. It used GCC 15.2 with `-O3`, the performance profile on AC, CPUs 2, 4, 6 and 8, close binding, passive waiting and no dynamic team sizing. After one warm-up per worker count, six pairs alternated which worker count ran first. The CSV converts the logged wall times from milliseconds to nanoseconds at the original 10 ns precision.

The encoder divides the input at 32-pixel block boundaries. Workers use the preceding pixel to start each fragment. Timed encode includes joining the fragments into a single bitstream and recording three restart points. Each point needs a 64-bit bit offset and a 16-bit preceding pixel. The plotted size counts only the Rice stream. Four-worker decode requires those 30 bytes of information per cube, supplied in memory by the encoder. The timing excludes deriving an index from an existing stream. Scratch buffers were preallocated. This prototype is separate from the benchmark CLI.

Each optimized encode matched a fresh stock stream byte for byte and each decode reproduced the input pixels. The prototype logged pixel counts and stock stream lengths. Rechecked the input fingerprints with the benchmark FITS reader on the same files and matched both lengths to the stock measurements before adding the fingerprints to the CSV.

Recomputed both medians for all 33 cases from their six samples and verified all time ratios, sizes, deltas and reference times against the rendered PDFs. Reversing the CSVs preserved the figures. Negative checks rejected missing or duplicate rows, incorrect cube metadata, mismatched payload sizes, invalid worker counts, nonpositive times and incorrect transforms. The [shared data loader](https://github.com/jaredmales/xrif/blob/b376733/benchmarks/plots/bitpack_auto_data.gp) still reproduced the original timing figure byte for byte.
