# Pixel versus previous-frame differencing with renibble and Zstd

## Question and setup

How does using [PIXELL](../../../src/xrif_difference_pixelL.c) on every frame compare with [PREVIOUS](../../../src/xrif_difference_previous.c) on the [three camera cubes](../../../benchmarks/README.md#camera-comparison-plots)? Both use the left pixel on the first frame, predicting row starts from above and the first sample of a plane from zero. PREVIOUS switches to the same location in the preceding frame for later frames. Each test compresses the entire cube as one record.

- XRIF `054e8e3`, GCC 15.2 Release, standard renibble, Zstd 1.5.7 level −1, one worker on CPU 2 of an i9-12900HK. The laptop was on battery. Compare timings within this run.
- A temporary copy of the [benchmark adapter](../../../benchmarks/xrif_backend.c) accepted `pixelL` for renibble and passed `XRIF_DIFFERENCE_PIXELL` to `xrif_configure`. It checked the active method and recorded stage times after each round trip. Both methods used the same unmodified XRIF shared library and benchmark verification loop. The checked-in CLI remains unchanged.
- For each cube run PREVIOUS, PIXELL, PIXELL, PREVIOUS. Each invocation uses one warm-up and three measured iterations. Report medians of six measured public encode and decode calls per method, excluding file I/O, setup and verification. Payloads exclude headers. Changes are relative to PREVIOUS.

## Results

| Cube | Method | Payload bytes | % of raw | Encode ms | Decode ms |
|---|---|---:|---:|---:|---:|
| PWFS1 | PREVIOUS | 8,249,140 | 55.943 | 11.181 | 6.393 |
| PWFS1 | PIXELL | 8,792,710 | 59.629 | 13.615 | 7.316 |
| PWFS2 | PREVIOUS | 456,738,801 | 52.863 | 564.655 | 334.642 |
| PWFS2 | PIXELL | 453,817,379 | 52.525 | 580.622 | 413.520 |
| Science | PREVIOUS | 576,167,115 | 53.660 | 790.290 | 481.944 |
| Science | PIXELL | 575,693,498 | 53.616 | 854.861 | 550.589 |

Keep PREVIOUS as the baseline. PIXELL increased payload by 6.59% on PWFS1 and saved 0.64% on PWFS2 and 0.08% on science. It took longer to encode and decode all three cubes. The small PWFS2 encode difference (+2.83%) is particularly sensitive to timing variation.

## Stage times and interpretation

The [encoder](../../../src/xrif.c) fuses PREVIOUS with renibble when compressing into the raw buffer. PIXELL makes two passes. The first timing column combines differencing and packing per iteration. Each column is a separate median in milliseconds, so columns need not sum to the median total.

| Cube | Method | Difference + pack | Zstd encode | Zstd decode | Unpack | Undo difference |
|---|---|---:|---:|---:|---:|---:|
| PWFS1 | PREVIOUS | 2.119 | 9.112 | 4.046 | 1.677 | 0.688 |
| PWFS1 | PIXELL | 2.993 | 10.588 | 3.349 | 1.656 | 2.321 |
| PWFS2 | PREVIOUS | 131.439 | 433.301 | 191.056 | 91.546 | 51.967 |
| PWFS2 | PIXELL | 182.952 | 397.302 | 170.309 | 94.230 | 147.291 |
| Science | PREVIOUS | 170.472 | 619.743 | 292.936 | 116.575 | 72.385 |
| Science | PIXELL | 235.412 | 616.919 | 286.785 | 118.988 | 145.317 |

Zstd decompressed the PIXELL payloads faster on every cube. Rebuilding spatial differences row by row on every frame more than consumed those savings. If spatial prediction is worth pursuing, benchmark a fused PIXELL encoder and a faster row prefix sum before attributing the timing difference to the predictor alone.

All 36 measured round trips passed. Both methods saw matching input fingerprints and stable payload lengths. PREVIOUS reproduced the three published renibble/Zstd lengths. Six additional first-frame-only checks decoded exactly and gave matching payload lengths between methods on each cube.

## Separating the predictor from the Rice coding step

The [Rice comparison](../../../benchmarks/cfitsio/rice.md) uses the previous 16-bit sample in memory, even at row and frame boundaries. XRIF's PIXEL0 restarts at each plane. PIXELL predicts row starts from above and restarts at each plane. The [optimized Rice encoder](../../../benchmarks/cfitsio/optimized_ricecomp.c) preserves the stock stream exactly.

To separate these effects, a temporary probe crossed three predictors with two coding methods on the same full cubes at `054e8e3`. The table reports payload bytes and the reduction relative to renibble with Zstd level −1 on the same predictor. The experimental combinations measure size only.

| Cube | Predictor | Renibble + Zstd | Rice | Reduction |
|---|---|---:|---:|---:|
| PWFS1 | Adjacent | 8,790,564 | 8,089,500 | 7.98% |
| PWFS1 | PIXELL | 8,792,710 | 8,090,559 | 7.99% |
| PWFS1 | PREVIOUS | 8,249,140 | 7,709,144 | 6.55% |
| PWFS2 | Adjacent | 453,674,970 | 404,633,760 | 10.81% |
| PWFS2 | PIXELL | 453,817,379 | 404,620,256 | 10.84% |
| PWFS2 | PREVIOUS | 456,738,801 | 407,583,225 | 10.76% |
| Science | Adjacent | 575,752,776 | 550,890,846 | 4.32% |
| Science | PIXELL | 575,693,498 | 550,848,102 | 4.32% |
| Science | PREVIOUS | 576,167,115 | 549,652,239 | 4.60% |

### Method and checks

1. Retain the first sample and compute signed 16-bit residuals with XRIF's difference functions or direct adjacent subtraction over the entire cube. Use modulo 65536 arithmetic. Run the standard renibble and Zstd stages on this array.
2. To feed the same residuals into the unmodified Rice encoder, start with the first sample and cumulatively add the remaining residuals modulo 65536. Its internal adjacent subtraction recovers the desired residuals. Rice stores the first sample as a literal and codes a zero first difference. Renibble packs the first sample with the others. Each coder keeps its usual sign mapping.
3. Decode both payloads, reverse the cumulative transformation for Rice and compare all residuals. Undo prediction and check every original byte. All nine pairs passed. Adjacent Rice and both standard XRIF predictors reproduced the earlier lengths. The experimental Rice combinations require an external predictor choice for reconstruction. They cannot be read as ordinary Rice images without that extra step.

### Why the sizes differ

The [Zstd block inspection](../../../experiments/zstd-dictionaries/overhead.h) approach verified the consecutive raw blocks against the beginning of each reordered buffer. All three predictors gave the same raw prefix length on each cube. The prefix covered 99.56% of the low-byte plane on PWFS1, 99.97% on PWFS2 and 100% on science. For PWFS2, the 431,882,240 bytes stored verbatim already exceed the entire 404,633,760-byte adjacent Rice stream. This is specific to the measured settings.

Rice can spend fewer than eight bits on small residuals. To check the importance of local adaptation, count the exact lengths for each constant split k from 0 to 13 on the adjacent residuals. Charge 16 bits for the first literal, four bits for a single selector, then `k + 1 + (u >> k)` bits per folded value including the first zero, and round up once. The best single split in hindsight gives 8,124,174 bytes (k = 7), 406,026,320 (k = 5) and 543,095,424 (k = 6), respectively. Relative to this hypothetical stream, CFITSIO's block selection saves 0.43% and 0.34% on the two PWFS cubes and costs 1.44% on science. This is a bit count for a different format without per-block selectors. The best split requires knowledge of the data.

Prioritize PIXELL fusion for speed. For compression, test coding the residuals directly or splitting the low bits at a data-dependent position. PREVIOUS with Rice coding is particularly promising for PWFS1, where it saved 4.70% over adjacent Rice. Benchmark any direct implementation separately, since the cumulative sum above is only a way to isolate sizes.
