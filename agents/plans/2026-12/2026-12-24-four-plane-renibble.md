# Splitting both bytes in 16-bit renibble

## Question and recommendation

Does separating bits 0–3 from bits 4–7 give the compressor a more useful distribution after previous-frame differencing? Compare the current transform with four nibble planes while keeping the sign mapping, predictor, padding capacity, codecs and worker count fixed.

Keep the current on-disk layout. Splitting the low byte gave no LZ4 or Zstd size benefit on the three full camera cubes. It helped LZ4 and Zstd substantially when mapped differences fit in four bits. Full-cube zlib decoding also improved on PWFS2 and science. The most useful follow-up is a recording with small temporal differences, compared against both current renibble and bitpack.

## Layout and compatibility

The [current implementation](../../../src/xrif_reorder_bytepack_renibble.c) maps a difference to twice its magnitude plus a negative sign bit. Code 1 represents −32768. It stores a low-byte plane and two packed nibble planes. The [experimental patch](../../../experiments/renibble/four-planes.patch) changes the pair writer and its inverse. It leaves the fused PREVIOUS and separate reorder loops in place. One worker owns each whole pair.

For consecutive **mapped** codes 0x1234 and 0xABCD, current renibble emits `34 CD 2B 1A` for a two-sample input before padding. The trial emits `4D 3C 2B 1A`. For longer inputs, each column of the latter sequence is a separate plane, in order from bits 0–3 to bits 12–15. The even sample occupies the high half of each byte.

- Keep the verbatim reference frame for FIRST and PREVIOUS0. For the remaining N samples, each plane has `ceil(N/2)` bytes. Fill the missing partner with zero for odd N and ignore its four low nibbles on decode.
- The four planes use 2N bytes for even N and 2N + 2 for odd N. The current extra frame provides at least two bytes, even with one 16-bit pixel per frame. Zero any unused padding.
- **Keep the trial isolated.** The test build reuses reorder ID 200 for in-memory comparisons. A decoder cannot infer the layout from the length. A public implementation needs a distinct ID, dispatch, header round-trip tests, size checks, CLI support and fixed vectors for both formats. Never install the patched build or use it on XRIF files.

## Full camera cubes

Payload bytes exclude the XRIF header. Current renibble reproduced the corresponding [camera plot](../../../benchmarks/README.md#camera-comparison-plots) byte count. Equal lengths do not imply identical streams.

| Cube | LZ4, both layouts | Zstd, both layouts | zlib current | zlib four planes | zlib change |
|---|---:|---:|---:|---:|---:|
| PWFS1 | 8,732,555 | 8,249,140 | 7,773,063 | 7,768,703 | −0.056% |
| PWFS2 | 475,552,185 | 456,738,801 | 409,605,987 | 409,895,490 | +0.071% |
| Science | 606,963,236 | 576,167,115 | 549,069,705 | 549,294,806 | +0.041% |

A separate probe counted each byte value in the original low plane and in each trial plane after differencing. The entries are empirical Shannon entropies in bits per stored byte, excluding padding. The two new low planes each contain half as many bytes as the original low plane.

| Cube | Original low byte | Bits 0–3 | Bits 4–7 | Bits 8–11 | Bits 12–15 |
|---|---:|---:|---:|---:|---:|
| PWFS1 | 7.7530 | 7.9979 | 7.5099 | 1.0801 | 0.0000 |
| PWFS2 | 7.2505 | 7.9891 | 6.5300 | 0.3931 | 0.0000 |
| Science | 7.7728 | 7.9983 | 7.5605 | 0.4762 | 0.0003 |

The lowest packed plane is almost uniform. Averaging the two new low planes gives nearly the original low-byte entropy. The high planes already capture most of the concentration near zero. Histograms omit runs and matches, so the measured payloads decide the comparison.

## Small-difference control

Generate 120 × 120 × 512 signed 16-bit samples per case. Restart the [noise-v1 generator](../../../benchmarks/synthetic.c) at seed 7919 and take the top b bits of each updated 32-bit state instead of the top 16. Feed the exact same values through FITS to all three transforms. The [range sweep](../../../experiments/renibble/range.csv) includes all payload sizes for b = 2 through 8. Each case had one verified round trip per layout and codec. These are synthetic distributions.

| Input values | LZ4 payload change | Zstd payload change | zlib payload change |
|---|---:|---:|---:|
| 0–3 | −24.99% | −27.41% | −2.45% |
| 0–7 | −48.74% | −50.00% | −0.63% |
| 0–15 | −22.91% | −34.65% | +3.78% |
| 0–31 | −2.07% | −0.36% | +1.06% |
| 0–63 | 0.00% | 0.00% | +0.32% |

With samples in 0–7 every difference is in −7…7, so every mapped code fits in four bits. Three entire planes are zero. Zstd used 3,686,950 bytes for four planes, 3,692,260 for bitpack and 7,373,196 for current renibble. For 0–15, bitpack regained the size advantage. What matters for a real camera is the distribution of the residuals, including occasional large differences.

## Timing and validation

The [camera measurements](../../../experiments/renibble/camera.csv) use XRIF at `054e8e3`, GCC 15.2 C11 Release, an i9-12900HK on AC, and one worker pinned to CPU 2. The trial used the same source with the isolated patch. Both used LZ4 1.8.3 acceleration 1, Zstd 1.5.7 level −1 and zlib 1.3.1 level 6 with Z_RLE. Measurements cover public encode and decode with previous-frame differencing, excluding file access, configuration, verification and input restoration.

- The `size` rows are single cold checks on the two large cubes. The full PWFS1 sizes come from the repeated measurements. All nine full-cube baselines match the committed input fingerprints and payload lengths.
- For `timing`, use all PWFS1, the first 512 PWFS2 frames and the first eight science frames. Run four rounds of both layouts per codec, reversing order every round. Each invocation has one warm-up and three measurements, giving 12 measured times per layout. Repeat full PWFS2 and science with zlib for two rounds, one warm-up and two measurements per invocation. The four measured times per full-cube layout are independent of the cold checks.
- Times below are medians in milliseconds. Each percentage is the change in the median from current to four planes. Small changes are sensitive to CPU frequency and load.

| Input, frames, codec | Encode current | Encode four | Change | Decode current | Decode four | Change |
|---|---:|---:|---:|---:|---:|---:|
| pwfs1 512 lz4 | 7.269 | 7.209 | -0.8% | 4.786 | 4.986 | +4.2% |
| pwfs1 512 zstd | 10.947 | 10.784 | -1.5% | 6.345 | 6.426 | +1.3% |
| pwfs1 512 zlib | 69.052 | 67.384 | -2.4% | 41.988 | 40.211 | -4.2% |
| pwfs2 512 lz4 | 5.541 | 5.358 | -3.3% | 4.530 | 4.649 | +2.6% |
| pwfs2 512 zstd | 8.743 | 8.467 | -3.2% | 5.147 | 5.307 | +3.1% |
| pwfs2 512 zlib | 65.680 | 63.056 | -4.0% | 42.415 | 38.159 | -10.0% |
| science 8 lz4 | 7.196 | 7.075 | -1.7% | 5.752 | 5.849 | +1.7% |
| science 8 zstd | 11.457 | 11.341 | -1.0% | 7.340 | 7.312 | -0.4% |
| science 8 zlib | 74.633 | 73.864 | -1.0% | 45.787 | 44.543 | -2.7% |
| pwfs2 30000 zlib | 4103.503 | 3656.282 | -10.9% | 2670.441 | 1782.320 | -33.3% |
| science 512 zlib | 4973.013 | 4616.457 | -7.2% | 2999.422 | 2345.558 | -21.8% |

## Why zlib merits another look

On full PWFS2 and science, four planes reduced median zlib decode time by 33.3% and 21.8% respectively, with less than 0.08% extra payload. The change was much smaller in the short records. Keep record length fixed in future comparisons.

To check the mechanism, a separate probe used `inflate` with `Z_BLOCK` and counted the uncompressed bytes covered by each DEFLATE block type. It reproduced all six reported zlib lengths and compared the inflated bytes to the reordered buffers. Current renibble used only dynamic Huffman blocks. Four planes let zlib copy much of the lowest plane directly in stored blocks.

| Cube | Bytes in bits 0–3 plane | Bytes from that plane in stored blocks | Share |
|---|---:|---:|---:|
| PWFS1 | 3,686,400 | 32,767 | 0.9% |
| PWFS2 | 216,000,000 | 207,611,648 | 96.1% |
| Science | 268,435,456 | 188,737,942 | 70.3% |

Only 100 additional bytes on PWFS2 fell in a stored block outside that plane. Skipping Huffman decoding for those bytes is consistent with the timing changes. The public operation timers include the transforms, so they cannot isolate the contribution of the codec. Before adding a format ID, measure zlib and the reorders separately over a range of record lengths on more recordings.

## Reproduction

From the repository root, use two disposable source trees. The patch only changes the trial tree. The same CLI option selects a different layout in each executable. The example requires CFITSIO, zlib, Zstd, Check and OpenMP.

```bash
work=$(mktemp -d)
for name in current four; do
    mkdir "$work/$name"
    git archive 054e8e3 | tar -x -C "$work/$name"
done
patch -d "$work/four" -p1 < experiments/renibble/four-planes.patch
for name in current four; do
    build="$work/$name-build"
    cmake -S "$work/$name" -B "$build" -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_C_STANDARD=11 -DCMAKE_C_EXTENSIONS=OFF -DBUILD_TESTING=ON \
        -DXRIF_BUILD_BENCHMARKS=ON -DXRIF_ENABLE_ZLIB=ON -DXRIF_ENABLE_ZSTD=ON \
        -DXRIF_BENCHMARK_CFITSIO=ON -DXRIF_BENCHMARK_RICE=OFF -DXRIF_BENCHMARK_BLOSC2=OFF
    cmake --build "$build" --target xrif_benchmark xrif_test_packed_parallel
    ctest --test-dir "$build" -R packed_parallel --output-on-failure
    taskset -c 2 "$build/benchmarks/xrif_benchmark" --input fits \
        --file benchmarks/data/camwfs_20210924221723911938000.fits \
        --difference previous --reorder renibble --codec lz4 --workers 1 --warmup 1 --repeat 3
done
```

The stock and modified packing suites passed. The trial's independent per-sample reference checks all 65,536 patterns in each pair position. Tests include odd tails, dirty unused nibbles, prefixes, exact padding, fused versus staged output and one, two and four workers. The trial passed ASan, UBSan and leak checks on the packing suite and nine synthetic cases, including 1 × 1 × 3. The full camera probe independently checked every nibble against the signed residual before computing histograms. Every reported benchmark row passed byte-for-byte verification.
