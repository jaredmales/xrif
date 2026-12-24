# Benchmark impact of the parallel packing fix

2026-12-24 · [Correctness change](2026-12-23-parallel-packing.md) · [Workload definitions](2026-12-23-benchmark-framework.md)

The fix cut renibble packing time by more than half on the 120 × 120 × 512 camera cube. With four workers, renibble plus LZ4 went from 10.49 to 9.04 ms per encode. For comparison, ordinary bytepack plus LZ4 took 10.31 ms in both builds. After the fix, renibble beat bytepack on encode time in all 12 four-worker passes and produced 5.9% fewer bytes (8,732,555 versus 9,282,377). With one worker, bytepack still encoded faster.

Bitpack took slightly longer on that cube. The median paired increase in full encode time ranged from 0.7% to 3.4% across codecs and worker counts. Both methods produced **identical compressed bytes before and after** for every camera case tested. The correctness issue remains relevant for uneven partitions where the old implementation could corrupt data.

## Full camera pipeline

Each arrow gives the median before and after in milliseconds per cube. Changes are medians of the paired percentage differences in time, with negative values meaning less time. They can differ from the ratio of the two medians. The middle 50% spans the 25th to 75th percentiles of the paired changes. Round-trip time is the sum of the two timed calls within each sample.

| Reorder | Workers | Codec | Encode ms | Encode change | Middle 50% (%) | Decode ms | Round-trip change |
|---|---:|---|---:|---:|---:|---:|---:|
| Renibble | 1 | LZ4 | 14.44 → 10.16 | −30.0% | −30.5 to −29.2 | 11.92 → 12.04 | −16.2% |
| Renibble | 1 | Zstd | 18.71 → 14.42 | −22.9% | −23.7 to −22.4 | 13.69 → 13.75 | −12.8% |
| Renibble | 1 | zlib | 83.41 → 79.17 | −5.1% | −5.3 to −5.0 | 53.49 → 53.38 | −3.1% |
| Renibble | 4 | LZ4 | 10.49 → 9.04 | −14.3% | −14.9 to −13.2 | 8.60 → 8.51 | −8.1% |
| Renibble | 4 | Zstd | 15.07 → 13.67 | −9.7% | −10.2 to −8.6 | 10.26 → 10.19 | −5.7% |
| Renibble | 4 | zlib | 79.89 → 78.52 | −1.8% | −2.3 to −0.9 | 50.42 → 50.53 | −1.0% |
| Bitpack | 1 | LZ4 | 33.35 → 34.42 | +3.4% | +2.6 to +4.0 | 72.21 → 72.70 | +1.3% |
| Bitpack | 1 | Zstd | 35.20 → 36.10 | +2.6% | +2.4 to +3.6 | 72.81 → 73.20 | +1.4% |
| Bitpack | 1 | zlib | 89.63 → 90.67 | +1.2% | +0.8 to +1.3 | 96.02 → 96.49 | +0.8% |
| Bitpack | 4 | LZ4 | 14.50 → 14.82 | +2.7% | +1.3 to +3.1 | 24.34 → 24.70 | +1.5% |
| Bitpack | 4 | Zstd | 16.36 → 16.67 | +2.3% | +0.7 to +2.5 | 24.75 → 25.11 | +1.1% |
| Bitpack | 4 | zlib | 71.34 → 71.76 | +0.7% | +0.4 to +1.0 | 47.51 → 47.98 | +0.7% |
| Bytepack | 1 | LZ4 | 9.14 → 9.08 | −0.5% | −0.8 to −0.3 | 6.01 → 5.97 | −0.4% |
| Bytepack | 4 | LZ4 | 10.31 → 10.31 | −0.8% | −1.4 to +0.6 | 8.24 → 8.26 | +0.2% |

The biggest savings occur when packing accounts for much of the encode. For example, one-worker renibble saved roughly 4 ms with both LZ4 and zlib. That amounts to 30% of LZ4 encode time and 5% of zlib encode time. The inverse loops did not change. Median paired decode changes ranged from −1.2% to +1.5% on the packed methods. These small shifts describe this run and do not establish a general decoder change.

## Forward reorder time

The first four rows pool the three codecs’ internal reorder timings from the runs above. The next 12 rows use standalone calls on previously differenced data for all three cubes. Compare before and after within a row. The timing boundaries and cache state differ across the two experiments.

| Input | Reorder | Workers | Reorder ms | Change | Middle 50% (%) | Pairs taking less time after |
|---|---|---:|---:|---:|---:|---:|
| camwfs | Renibble | 1 | 7.62 → 3.43 | −55.0% | −55.7 to −54.0 | 36/36 |
| camwfs | Renibble | 4 | 2.23 → 0.94 | −57.8% | −59.0 to −55.9 | 36/36 |
| camwfs | Bitpack | 1 | 28.26 → 29.18 | +3.6% | +2.9 to +4.1 | 0/36 |
| camwfs | Bitpack | 4 | 7.66 → 7.87 | +3.0% | +2.0 to +4.1 | 1/36 |
| camwfs direct | Renibble | 1 | 7.52 → 3.64 | −51.8% | −52.1 to −51.3 | 6/6 |
| camwfs direct | Renibble | 4 | 2.37 → 1.16 | −50.6% | −55.3 to −48.1 | 6/6 |
| camwfs direct | Bitpack | 1 | 29.33 → 30.13 | +2.8% | +1.9 to +3.5 | 0/6 |
| camwfs direct | Bitpack | 4 | 8.26 → 8.45 | +2.5% | +1.1 to +3.1 | 0/6 |
| aol0 | Renibble | 1 | 456.50 → 213.52 | −53.2% | −53.3 to −53.1 | 6/6 |
| aol0 | Renibble | 4 | 139.81 → 60.74 | −56.4% | −56.5 to −56.1 | 6/6 |
| aol0 | Bitpack | 1 | 1423.19 → 1410.80 | −1.0% | −1.3 to −0.8 | 6/6 |
| aol0 | Bitpack | 4 | 414.67 → 413.66 | −0.3% | −0.6 to +0.3 | 4/6 |
| camsci1 | Renibble | 1 | 636.75 → 268.14 | −57.9% | −58.1 to −57.8 | 6/6 |
| camsci1 | Renibble | 4 | 203.11 → 76.53 | −62.3% | −63.1 to −60.9 | 6/6 |
| camsci1 | Bitpack | 1 | 3106.52 → 3059.02 | −1.5% | −1.6 to −1.4 | 6/6 |
| camsci1 | Bitpack | 4 | 867.08 → 863.37 | −0.6% | −0.6 to −0.2 | 5/6 |

Renibble took less time in all 36 standalone pairs, with median reductions of 51–62%. The new loop combines two pixels in local variables, writes each packed byte once and clears only trailing padding. The measurements cover those changes together. They do not isolate the contribution of each change.

The standalone bitpack results reproduced the small increase on camwfs. On the two larger cubes the median differences were within 1.5%, in the opposite direction. Keep the race fix. If camwfs bitpack latency matters, profile the 16-pixel inner loop separately and retain the single-writer rule for every output word.

## Measurement and checks

- Compared the original shared library at `18351f7` with the repaired working tree. Only the bitpack and renibble object files differed across builds. Both used GCC 15.2, Release, C11, `-O3`, OpenMP, zlib 1.3.1 and Zstandard 1.5.7 on an Intel Core i9-12900HK. The temporary drivers used CFITSIO 4.6.3. No changes to benchmark programs or library sources were made for these measurements.
- Read the three local FITS inputs as physical unsigned 16-bit values, preserving their bytes with XRIF INT16, depth one, previous-frame differencing and default codec settings. Used CPU 4 for serial work and CPUs 4, 6, 8 and 10 for four-worker runs, close binding, passive waiting and dynamic teams disabled. Checked actual team sizes. Serial cases disabled XRIF parallelism.
- For camwfs, shuffled the 14 cases within each of 12 passes and alternated which build ran first. In a fresh process per sample, warmed up once and averaged two timed round trips. Timed the public encode and decode calls with a monotonic clock, excluding file access, allocation, input restoration, direction changes and verification. Left internal timing enabled. All 1,008 round trips including warm-ups decoded exactly. Compared each payload with a shared reference for that codec and reorder across both builds and worker counts. Verified the ratio against the byte counts.
- For the standalone runs on camwfs, aol0 (120 × 120 × 30,000) and camsci1 (1024 × 1024 × 512), loaded both libraries locally in the same process with independent handles and identical differenced inputs. Warmed each reorder once, then timed six alternating pairs per worker count with a monotonic clock. Compared the full padded output after every pair and verified inversion and reconstruction against the original cube at the end of each batch. These measurements cover only the forward reorder. They do not estimate full encode or decode time for the larger cubes.

## Follow-up experiment on 16-bit bytepack

For single-worker LZ4 on camwfs, the repaired renibble encoder still took 1.08 ms longer than bytepack (10.16 versus 9.08 ms) and its decoder took about twice as long (12.04 versus 5.97 ms). The 5.9% payload saving is independent of worker count.

Bytepack already writes each output byte once and skips clearing the buffer. GCC 15.2 vectorized its forward and inverse loops with 16-byte vectors in the default build. I tried replacing the sign correction with a mask, compiling the bytepack source with AVX2, and combining those changes. None clearly improved total encode time. Across those variants and worker counts the median paired changes were within 0.5%. The AVX2 build alone reduced the single-worker reorder stage by 3.3%.

**Combining previous-frame differencing with bytepack was more effective.** A temporary encoder computed each difference from unmodified adjacent input frames and wrote its two output bytes immediately. The first frame used the existing spatial prediction rule. This avoids writing and rereading the differenced cube and allows one OpenMP loop over all remaining samples instead of launching a parallel region for each frame.

| Workers | Difference + reorder ms | Encode ms | Paired encode change | Middle 50% (%) | Round-trip change |
|---:|---:|---:|---:|---:|---:|
| 1 | 2.07 → 1.17 | 9.09 → 8.27 | −9.2% | −10.1 to −8.5 | −5.1% |
| 4 | 3.08 → 0.65 | 10.51 → 8.20 | −22.8% | −24.1 to −21.6 | −13.2% |

These are separate runs with fresh controls, using the same pinned CPU settings, input, previous-frame prediction and LZ4 defaults as above. Each experiment used 24 passes per worker count, one warm-up and five timed round trips per sample. I rotated the four loop variants and balanced the order of the two builds in the combined-pass experiment. All 48 paired comparisons favored the combined pass for encode time. Across both experiments all 1,728 round trips reproduced the input and matched the same 9,282,377-byte reference payload.

The prototype ran only in a temporary build. It tested little-endian INT16, depth one and compression on the raw buffer. A production change would need a decision about separate stage timings (the experiment reports their sum), intermediate raw-buffer state on failure and fallback paths. Test additional geometries, codecs and processors before generalizing these results. Keep standalone transform APIs available.
