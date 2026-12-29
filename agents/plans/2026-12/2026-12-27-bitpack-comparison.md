# Sampled MEAN and JPEG XL on the BITPACK camera plots

## Goal and scope

Compare the new predictors and codecs on the existing [timing](https://github.com/jaredmales/xrif/blob/b376733/benchmarks/plots/bitpack_auto.png), [relative encode](https://github.com/jaredmales/xrif/blob/b376733/benchmarks/plots/bitpack_auto_rice_encode.png) and [relative decode](https://github.com/jaredmales/xrif/blob/b376733/benchmarks/plots/bitpack_auto_rice_decode.png) plots. Retain all five AUTO codecs, the stock Rice star and the XRIF Rice diamonds. Use the 100-frame sampled reference with LZ4 and Zstd because it retained 97.8–99.0% of the full mean's savings on these cubes. Keep JPEG XL lossless at effort 1 on the original grayscale planes. Neither addition changes XRIF's automatic predictor choice.

## Implementation

1. Add a [bitpack preset](../../../benchmarks/sweep.py) covering 19 cases per camera. Each includes single-worker stock Rice, then one and four workers for XRIF Rice, AUTO with five codecs, sampled MEAN with two codecs and JPEG XL. Preserve the existing presets for builds without libjxl or a second handle.
2. Have the [converter](../../../benchmarks/plot.py) retain all 57 cases in [one CSV](../../../benchmarks/plots/bitpack_auto.csv). The [shared loader](https://github.com/jaredmales/xrif/blob/b376733/benchmarks/plots/bitpack_auto_data.gp) keys on camera, codec, predictor, reorder and worker count. LZ4 and Zstd each appear under two predictors. Only the AUTO rows need to agree on the selected predictor. Check fingerprints, raw counts, positive measurements and equal payload sizes across worker counts.
3. Use the combined file's Rice controls when rendering the new plots. The original AUTO-only format still reads 30 cases plus a separate Rice CSV. The fixed-predictor plots and full mean experiment keep their own inputs. Expand the PWFS1 payload axis for JPEG XL and use separate encode and decode ranges for relative time.
4. The relative-time denominator is the median single-worker stock Rice time for that camera and operation. Both worker counts share this denominator. The vertical axis gives payload divided by original input bytes. The final column gives the percentage change in payload bytes from stock Rice.

## Measurements

The older AUTO plots used the performance profile. Use only balanced-profile results here. Run on AC on the i9-12900HK, GCC 15.2 Release, with passive OpenMP waiting and close binding on CPU 2 or CPUs 2, 4, 6 and 8. Use the full 512-frame PWFS1, 30,000-frame PWFS2 and 512-frame science cubes. Each case has one verified warm-up and six verified measured round trips.

- Reuse the 21 [JPEG XL comparison cases](../../../benchmarks/plots/jxl.csv), including stock and XRIF Rice and AUTO LZ4.
- Use the 12 `mean-100` cases from the [interleaved sampling experiment](../../../experiments/mean/sampled.csv). Compute medians of the six absolute times for each operation and worker count. Include sampling, the PIXELL reference and all residuals. The earlier [sampling comparison](2026-12-27-sampled-mean.md) used paired time ratios for a different question.
- Remeasure the 24 AUTO cases for LZ4HC, Zstd, adaptive zlib and hybrid with the Release runner and the sweep's per-case checks. Compare payloads and selected predictors against the previous AUTO archive.

These measurements span several sessions. Small timing differences can reflect load and run order. Use the [reproduction commands](../../../benchmarks/README.md#automatic-prediction-with-bitpack) for a single new sweep. No public method, header or format changes are needed.

## Validation

- All 24 remeasured AUTO cases passed verification and reproduced the original predictor choices and byte counts. The 57 archived cases contain 342 measured round trips. Recomputed every median from the six source observations.
- Checked all 24 rows of elapsed times and all 60 rows of Rice-relative times, payload fractions and byte changes against the CSV. Confirmed all symbols fit inside the axes.
- The sweep tests passed in the Release and single-handle serial builds. A temporary conversion fixture with the archived observations reproduced the combined CSV and all three images. The converter rejected altered predictors, JPEG XL packing and effort, verification status, sizes and fingerprints.
- Rendering the archive reproduced all 15 PNGs byte for byte. Rendering the older AUTO-only CSV with separate Rice controls reproduced the original timing, encode and decode images. The standalone full-mean image also stayed unchanged.
