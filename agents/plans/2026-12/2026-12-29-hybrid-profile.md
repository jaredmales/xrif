# Where Hybrid spends CPU time

## Question and scope

The [initial profile](2026-12-28-hybrid-throughput.md) attributed about 98% of the original Hybrid plane encoder time to zlib. Determine how much comes from starting independent streams, processing data and assembling the payload. Measure the current sampler and scheduling changes on top of 9b2a154. Keep the ordinary runner, installed libraries, public API and method 140 format unchanged.

## Implementation and reproduction

Build the opt-in Linux [Hybrid profiler](../../../benchmarks/README.md#hybrid-cpu-profile). The executable compiles the same Hybrid source with private trace calls, linking the remaining XRIF objects from the static library. The normal builds compile out these calls. Reuse the input loader, prediction and packing, real codec, inverse and byte comparison. Require one worker so all intervals share one thread CPU clock. Record the attempted method and actual stored length, including a failed compression attempt that falls back to a literal. Allow an exclusive, warm-up-only plane capture for independent replay.

Use the README commands with the same full FITS files as the [camera run](2026-12-28-full-camera-benchmarks.md). Use GCC 15.2 Release, zlib 1.3.1, Zstd 1.5.7, MEAN-100, BITPACK, single handle, CPU 2 and passive OpenMP waiting. Run once with GNU gprof sampling encode and once sampling decode, with one warm-up per invocation. Use 12 measured repetitions for PWFS1 and one for each larger cube per invocation. Both directions produce counters in each invocation. Store the local CSVs and flat profiles under `benchmarks/results/2026-12-29-hybrid-profile/`. Exclude the camera data and captures from version control.

The host was running a large reduction. These are diagnostic fractions. Use the ordinary uninstrumented runner on an idle machine for throughput and speedup estimates.

## Whole pipeline

Sum CPU nanoseconds over measured trials from both invocations, excluding warm-ups. Divide phase totals by the corresponding full encode or decode time. Zlib transfer includes stream reset. Setup and teardown are separate. Assembly includes ordered compaction and literal copies. The remainder includes fused prediction and packing, validation and trace overhead.

| Camera | Payload bytes | Zlib transfer / encode | Assembly / encode | Zlib transfer / decode | Encode init + end / zlib transfer |
| --- | ---: | ---: | ---: | ---: | ---: |
| PWFS1 | 7,250,607 | 91.5% | 0.96% | 84.2% | 0.078% |
| PWFS2 | 384,222,209 | 93.4% | 0.58% | 89.9% | 0.0023% |
| Science | 508,918,931 | 91.2% | 1.06% | 84.4% | 0.0023% |

Stream reuse has little potential on these full cubes. Check the ratio again on short recorder chunks. Reuse alone would still require resetting each independent stream.

## Where zlib works

The glibc histogram samples executable code at 100 Hz during the chosen Hybrid direction, including warm-ups. Link a matching static zlib to expose local symbols. Percentages below use samples in the executable, excluding shared libraries such as libc and Zstd. Use the previous table for the full cost. The PWFS1 sample count is especially small.

| Encode samples | PWFS1 (68) | PWFS2 (709) | Science (762) |
| --- | ---: | ---: | ---: |
| `deflate` including inlined RLE and symbol tally | 33.8% | 36.2% | 30.3% |
| `compress_block` Huffman symbol output | 32.4% | 35.1% | 31.0% |
| `fill_window` | 17.6% | 17.8% | 26.4% |
| Huffman tree construction, heap, scan and send | 10.3% | 7.1% | 7.7% |
| Adler-32 | 5.9% | 3.8% | 4.6% |

Match the histogram bins with the exact sampled executable using `objdump -d --disassemble=fill_window` and `--disassemble=deflate`. All 126 PWFS2 and 201 science samples in `fill_window` fell in the two position-table adjustment loops during a window slide. The first loop accounted for 89 and 129 samples respectively. Inside `deflate`, 159 of 257 PWFS2 samples and 161 of 231 science samples fell in the literal tally and position update path. This separates frequent literal handling from searching for runs. Sampling cannot resolve every instruction precisely.

Decode is concentrated in `inflate_fast` with 26/29, 583/634 and 328/363 samples respectively. Adler-32 accounts for 2, 42 and 29 samples. The remainder is in `inflate` and `inflate_table`.

## Plane tradeoffs

Each entry gives the percentage of zlib encode transfer time and the bytes saved over literal storage. Each plane includes its share of the reference and padding. The sampler skipped plane 4 on all three cameras and plane 0 on PWFS1.

| Plane | PWFS1 | PWFS2 | Science |
| --- | ---: | ---: | ---: |
| 0 | skipped | 19.2% / 1,676,581 | 16.4% / 973,168 |
| 5 | 21.5% / 14,491 | 19.8% / 2,933,479 | 18.5% / 879,428 |
| 6 | 24.2% / 88,249 | 23.0% / 14,830,470 | 19.9% / 4,361,288 |
| 7 | 26.8% / 314,067 | 21.8% / 35,819,404 | 28.5% / 27,685,585 |
| 8 | 21.0% / 676,232 | 11.0% / 47,191,539 | 9.9% / 63,734,450 |
| 9 | 6.6% / 908,852 | 5.3% / 53,380,000 | 6.8% / 67,259,674 |

Prioritize [item 2](To-dos_as_of_2026-12-29.md) on planes 0, 4 and 5. Compare actual savings against a full attempt before changing the threshold. For a separate codec experiment, test a smaller zlib memory level on captured streams. This changes position-table size and block frequency, so compare both CPU cost and payload size. Keep the existing format and verify stock inflate. No production tuning follows from these loaded-host measurements alone.

## Validation

- All 28 measured camera round trips and six warm-ups verified. All three sizes matched the ordinary runner's working Hybrid results. Independently replayed all 17 compressed zlib planes with Python zlib, matching their stored sizes and recovering every captured byte.
- The [diagnostic test](../../../benchmarks/tests/test_hybrid_profile.py) checks payload agreement with the ordinary runner, per-plane accounting, captured bytes, sampled skips, tiny fallback, rejected modes and capture overwrite prevention. All five benchmark CTests passed in Release with OpenMP, FITS and gprof and under ASan/UBSan without OpenMP or FITS, with leak detection disabled. Four benchmark tests passed with profiling and Zstd disabled.
- Release Hybrid and codec failure tests passed. Checked profiling symbols are absent from the normal static library, the separate help and capability output, GNU gprof function visibility, changed C regions with clang-format 21 and whitespace with Git.
