# K-bit packing after PREVIOUS differencing

## Decision

Keep bitpack as the size baseline. **One-bit planes gave the smallest payload for all six camera and codec combinations.** Two-bit planes always placed second. A dedicated two-bit implementation is worth timing if it can move fewer bytes or execute fewer instructions than bitpack. The size sweep alone establishes no speed benefit.

## Question and method

The [four-plane test](2026-12-24-four-plane-renibble.md) and [Rice predictor comparison](2026-12-24-pixelL-renibble-zstd.md#separating-the-predictor-from-the-rice-coding-step) suggested testing intermediate widths. Can byte-oriented codecs exploit the more significant residual bits if we separate the noisy low bits first?

1. Use XRIF at `054e8e3` to read the same full signed 16-bit cubes as the [camera plots](../../../benchmarks/README.md#camera-comparison-plots) through the benchmark FITS loader. Apply PREVIOUS and the existing renibble sign mapping, with one worker per process.
2. Sweep k from 1 through 8. Compress all uniform k-bit planes in one call. Separately, store the first k bits verbatim and compress the other 16 − k bits densely. Add a control that aligns the low byte of each quotient and packs the remaining bits in a final plane. See the [layouts and build commands](../../../experiments/kpack/README.md).
3. Measure bytes with LZ4 1.8.3 acceleration 1 and Zstd 1.5.7 level −1. Include every verbatim byte. Hold the predictor fixed for all experimental cases. Compare with the previously measured stock Rice stream, which predicts from adjacent pixels. Compare sizes only.

## Results

[Full sweep](../../../experiments/kpack/results.csv) · [Figure](../../../experiments/kpack/sweep.png)

Payload as a percentage of raw bytes, lower is better. The two uniform columns and the dense split column show experimental layouts. Native renibble and bitpack include their original padding conventions.

| Cube | Codec | Renibble | Bitpack | Uniform k=1 | Uniform k=2 | Best dense split, k=8 | Rice |
|---|---|---:|---:|---:|---:|---:|---:|
| PWFS1 | LZ4 | 59.221 | 56.141 | 56.139 | 56.952 | 62.816 | 54.860 |
| PWFS1 | Zstd | 55.943 | 55.331 | 55.275 | 55.642 | 57.244 | 54.860 |
| PWFS2 | LZ4 | 55.041 | 52.323 | 52.317 | 53.227 | 55.927 | 46.833 |
| PWFS2 | Zstd | 52.863 | 51.178 | 51.177 | 51.658 | 53.367 | 46.833 |
| Science | LZ4 | 56.528 | 53.680 | 53.679 | 54.916 | 57.957 | 51.306 |
| Science | Zstd | 53.660 | 52.554 | 52.555 | 52.899 | 54.455 | 51.306 |

- The k=1 result is within 0.057 percentage points of native bitpack throughout. The small differences include bit order and padding. Two-bit planes cost 0.66–0.94% more payload with Zstd and 1.45–2.31% more with LZ4 relative to one-bit planes.
- Dense splitting worked best at k=8 in every case. At smaller widths, the same bit of successive quotients lands at different positions in a byte. On PWFS2 with Zstd at k=5, aligning the first quotient byte reduced the fraction from 64.54% to 59.34%. Uniform one-bit planes reached 51.18%. Alignment helps in this case but does not close the gap.
- Rice's attractive split positions do not transfer directly to these codecs. At k=5 on PWFS2, the 11-bit quotient plane is still fixed-width before compression. Rice writes short unary codes for small quotients. Even the best Zstd sweep result here is 9.28% larger than stock Rice on this cube.

## Verification and follow-up

Both codecs recovered the exact same packed bytes in all 72 layout, width and cube combinations. Each inverse reproduced the original pixels. Split and aligned payloads agreed at k=8. All three camera cubes have sample counts divisible by eight, so the packed sizes matched the raw byte counts. The separate C11 tests exercise partial bytes, extreme and odd lengths, fixed five-bit vectors, rejection of oversized dimensions and the complete signed 16-bit sign mapping. The standalone Release build reproduced every measured byte count on all three cubes. Release and ASan/UBSan checks passed, including the full PWFS1 sweep under sanitizers. Leak detection was disabled for the sanitizer run.

Time a specialized two-bit loop against native bitpack and renibble on identical data before deciding on any new format. A separate experiment could encode the upper values with variable-length codes to isolate the coding advantage observed with Rice. The current experiment is isolated from XRIF dispatch, header IDs and installed artifacts.
