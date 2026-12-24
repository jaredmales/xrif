# Speed up 16-bit renibble and PREVIOUS decoding

## Problem and approach

After [combining the forward passes](2026-12-24-combined-previous-packing.md), serial renibble decoding was still about twice as expensive as bytepack on camwfs. A stage profile showed two independent costs. The inverse renibble loop selected one nibble per pixel and reloaded shared bytes. The 16-bit PREVIOUS inverse started a new OpenMP region for each plane in each frame.

1. Unpack whole renibble pairs and handle the odd tail separately. Preserve FIRST and PREVIOUS0 reference frames, the −32768 sentinel, per-plane padding, capacities and direct unreorder behavior.
2. Test reconstructing PREVIOUS with one persistent team. Keep time order for each position, complete the first frame before processing dependent samples and preserve independent spatial predictors across depth planes. Check both bytepack and renibble. Keep the public calls, format and separate decode stage timings.
3. Compare against the library with the optimized encoder and original decoder using identical payloads. Verify exact decoded values for both signed and unsigned inputs, odd boundaries, full range, single frames and different team sizes. Run Release, serial and sanitizer tests. Measure each change before deciding what to keep.

## Implementation and constraints

The renibble inverse reads both packed bytes once per pair. The high nibbles supply the even pixel and the low nibbles supply the odd pixel. A final even pixel ignores the unused low nibbles. Code 1 decodes to −32768. The reference-frame prefix is copied once, including when it is the whole input. GCC 15.2 reported vectorizing the pair loop. In an initial LZ4 check with only this change, the serial unpack stage fell from 7.77 to 1.71 ms and four-worker reconstruction still took over 3 ms.

The 16-bit PREVIOUS inverse reconstructs the first column within each plane and then distributes complete rows of the first frame across a single team. The barrier after the rows is required because later work is divided by pixel position. Every subsequent frame uses the same number of iterations and the same static schedule in the same parallel region. A worker therefore owns the same positions at each time step and can advance without a barrier between frames. Keep that ownership invariant if changing the schedule or loop bounds. Unsigned 16-bit addition implements wraparound for both signed and unsigned samples. Other integer widths are unchanged.

The two transforms remain separate. All users of 16-bit PREVIOUS benefit from the team reuse, including ordinary bytepack and the standalone operation. All supported renibble difference modes use the pair decoder. The public API, file layout, codec selection and stage timing boundaries are unchanged.

## Paired camera results

Compared the working tree immediately after the forward optimization with both decoder changes. A fresh pre-change Release build matched the previous experiment's shared library byte for byte. Both builds used GCC 15.2, C11, `-O3`, OpenMP, zlib 1.3.1 and Zstandard 1.5.7 on an Intel Core i9-12900HK. The camwfs cube was 120 × 120 × 512, using the physical unsigned FITS values as XRIF INT16 bytes, depth one, PREVIOUS, compression on raw and default codec settings.

Each of 12 passes shuffled the 12 cases and alternated the build order. Serial cases disabled XRIF parallelism. The four-worker cases used four workers in both builds. Checked team sizes with dynamic teams disabled, passive waiting and close binding on CPUs 4, 6, 8 and 10. Each fresh process ran one warm-up, then averaged two measured repetitions. A monotonic clock around each public call excluded I/O, setup, input restoration, direction switches and verification. The unpack and reconstruction columns use internal stage times. The round trip sums the two external timings for each sample.

Values are medians in ms per cube. Decode change is the median of the 12 paired percentage changes in elapsed time. It can differ from the ratio of the displayed medians. The interval covers the middle 50% of paired changes.

| Workers | Packing | Codec | Unpack | Reconstruct | Decode | Decode change | Middle 50% | Round trip |
|---:|---|---|---:|---:|---:|---:|---:|---:|
| 1 | Bytepack | LZ4 | 1.02 → 1.04 | 0.87 → 0.74 | 6.21 → 6.14 | −2.1% | −4.1 to −0.1% | 14.80 → 14.79 |
| 1 | Renibble | LZ4 | 8.57 → 1.76 | 0.98 → 0.76 | 12.45 → 5.37 | −56.5% | −57.0 to −56.0% | 20.58 → 13.39 |
| 4 | Bytepack | LZ4 | 0.44 → 0.58 | 3.71 → 0.38 | 8.65 → 5.33 | −38.8% | −39.9 to −37.2% | 17.14 → 13.68 |
| 4 | Renibble | LZ4 | 2.28 → 0.73 | 3.51 → 0.35 | 8.63 → 4.03 | −54.6% | −58.0 to −52.0% | 15.34 → 10.44 |
| 1 | Bytepack | Zstd | 1.04 → 1.01 | 0.92 → 0.69 | 9.58 → 9.30 | −2.8% | −4.7 to −0.9% | 25.14 → 24.95 |
| 1 | Renibble | Zstd | 8.82 → 1.89 | 0.99 → 0.72 | 14.37 → 7.04 | −50.3% | −51.3 to −49.5% | 27.13 → 19.79 |
| 4 | Bytepack | Zstd | 0.53 → 0.59 | 4.45 → 0.38 | 13.02 → 8.61 | −31.8% | −34.2 to −30.3% | 28.66 → 24.20 |
| 4 | Renibble | Zstd | 2.35 → 0.70 | 3.58 → 0.29 | 10.34 → 5.34 | −48.6% | −49.5 to −48.1% | 21.51 → 16.32 |
| 1 | Bytepack | zlib | 1.12 → 1.16 | 1.02 → 0.87 | 47.49 → 47.45 | +0.3% | −0.8 to +0.9% | 129.15 → 129.08 |
| 1 | Renibble | zlib | 8.61 → 1.79 | 1.12 → 0.84 | 54.81 → 47.61 | −13.4% | −13.9 to −12.7% | 133.31 → 126.70 |
| 4 | Bytepack | zlib | 0.67 → 0.64 | 4.32 → 0.43 | 50.62 → 46.06 | −8.0% | −12.7 to −6.7% | 132.88 → 128.07 |
| 4 | Renibble | zlib | 2.39 → 0.84 | 4.24 → 0.44 | 51.35 → 46.04 | −10.4% | −11.3 to −9.8% | 128.17 → 122.82 |

On camwfs the new renibble path beat the new bytepack path on round-trip time in all 12 passes for LZ4 and Zstd at each worker count. LZ4 renibble retained its 5.9% smaller payload (8,732,555 versus 9,282,377 bytes). The four-worker bytepack unpack stage increased by 0.14 ms in the LZ4 run despite unchanged unpack code. The much larger saving in reconstruction brought total decode time down. Serial bytepack with zlib was essentially unchanged.

## Larger LZ4 inputs

One warm-up and one measured round trip per build and case. These are spot checks in ms. No change to defaults is implied.

| Input | Workers | Bytepack decode | Renibble decode | New bytepack round trip | New renibble round trip |
|---|---:|---:|---:|---:|---:|
| aol0, 120 × 120 × 30,000 | 1 | 316.33 → 297.81 | 737.44 → 291.71 | 609.87 | 648.02 |
| aol0 | 4 | 432.72 → 252.38 | 536.80 → 221.03 | 541.34 | 486.48 |
| camsci1, 1024 × 1024 × 512 | 1 | 441.69 → 439.25 | 901.91 → 404.53 | 934.40 | 914.84 |
| camsci1 | 4 | 352.21 → 356.36 | 405.49 → 292.63 | 803.87 | 681.76 |

Renibble decoding took less time in all four spot checks. Serial bytepack still had the faster overall round trip on aol0 due to its encode time. Four-worker bytepack decode on camsci1 was 1.2% slower in this single comparison. Repeat on the intended CPU and workload before making a choice based on a small difference.

## Validation and follow-up

- All 864 camwfs and 32 larger-cube round trips, including warm-ups, decoded exactly. Compared each payload byte for byte with the reference for its input, codec and packing, across worker counts and builds. Verified compression ratios against byte counts. The 21-case camwfs review also matched the earlier sizes and ratios across 63 round trips.
- A separate four-worker sweep decoded 9,520 configurations exactly and matched the saved serial payloads and lengths for widths 1–17, heights 1–7, depths 1–4, frames 1–5, signed and unsigned samples, bytepack and renibble.
- Expanded the packed Check suite to cover all 65,536 sample patterns at both pair positions and to set nonzero unused tail nibbles. A direct PREVIOUS inverse test compares a known spatial ramp with independent per-pixel increments over 257 frames, three planes, signed and unsigned samples, repeated with one through four workers.
- Both Release suites passed, 21/21 with OpenMP and both optional codecs, 18/18 without OpenMP or either optional codec. ASan, UBSan and leak detection passed the packing and capacity suites and the 16-bit PREVIOUS white-noise cases with five trials per type. Checked changed regions with clang-format 21 and generated the test documentation. Existing unrelated Doxygen warnings remain. No race detector or big-endian machine was used.
- The broader PREVIOUS white-noise sanitizer run stopped at signed 32-bit overflow in the unchanged forward path. Reproduced at `src/xrif_difference_previous.c:252` in both the original and updated sources by calling `xrif_difference_previous` on a 1 × 2 × 1 × 1 INT32 image containing −1 and INT32_MAX. The second row start subtracts −1 from INT32_MAX. Handle the wider integer arithmetic in a separate correctness change with boundary tests.
