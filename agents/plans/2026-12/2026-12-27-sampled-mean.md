# Sampling the temporal mean for BITPACK

## Question and model

The [optimized mean predictor](2026-12-27-mean-bitpack-optimization.md) reads the whole cube once for averaging and again for packing. Can we keep most of its compression gain while reading only 64 or 100 frames in the first pass?

For independent stationary noise with variance σ², the unrounded mean of K frames has variance σ²/K. A residual has variance (1 − 1/K)σ² for a sampled frame and (1 + 1/K)σ² for the others. Over all N frames that averages to (1 + 1/K − 2/N)σ². Compared with the full mean, the excess is just (1/K − 1/N)σ². The codec also sees rounding, correlations, drift and the extra reference, so measure the complete payload.

## Implementation

1. Add benchmark-only `mean-64` and `mean-100` choices. Keep `mean` as the exact full-cube control. The [runner](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/README.md#mean-image) and custom sweep matrices default these choices to BITPACK. Check payload stability separately for each sample count. The public XRIF API, format and automatic selection stay unchanged.
2. Within the requested range choose K = min(N, limit) and zero-based frame indices floor((i + 0.5) N/K) for i from 0 to K − 1. Each interval contributes a distinct frame near its center. This covers the full exposure without a random seed or a prefix bias. Use a 64-bit product and return the original index when K = N.
3. Apply that selection only to the [averaging loops](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/experiments/mean/predictors.c), including the staged fallback. Size the accumulators and round using K. Keep N residual frames, the PIXELL-differenced reference, and the same decoder. Sample selection is timed. No index list needs to be stored. For short cubes the packed bytes must match the full mean.

## Full-cube comparison

Use PWFS1 (512 frames), PWFS2 (30,000) and science (512) with LZ4 acceleration 1 and Zstd level −1. A temporary driver reused the Release benchmark adapter and one session per camera, codec and worker count. Run on AC with the balanced profile, passive OpenMP waiting, close binding and CPUs 2 or 2,4,6,8. Restore the input before every round trip and verify each decoded byte afterward, both outside the timers. Warm up each mode once, then run each of the six permutations of the three modes once. The [216 measurements](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/experiments/mean/sampled.csv) include the round and position.

Each entry compares against optimized full MEAN on the same camera, codec and worker count. Time saved is 100 × (1 − median(sampled time / full time)) over six paired rounds. Payload growth is 100 × (sampled bytes / full bytes − 1), including the stored reference. Each pair lists **64 / 100 frames**.

| Cube | Codec | Encode time saved, 1 worker | Encode time saved, 4 workers | Payload growth |
|---|---|---:|---:|---:|
| PWFS1 | LZ4 | 10.3% / 10.0% | 4.6% / 4.8% | 0.112% / 0.063% |
| PWFS1 | Zstd | 10.9% / 9.2% | 4.5% / 2.1% | 0.114% / 0.064% |
| PWFS2 | LZ4 | 12.2% / 12.0% | 4.3% / 6.0% | 0.155% / 0.109% |
| PWFS2 | Zstd | 9.3% / 9.7% | 5.1% / 5.2% | 0.194% / 0.130% |
| Science | LZ4 | 13.9% / 11.8% | 9.6% / 6.4% | 0.143% / 0.099% |
| Science | Zstd | 9.6% / 9.8% | 4.2% / 6.2% | 0.127% / 0.090% |

Across the six camera and codec pairs, the median one-worker time savings were 10.6% for 64 and 9.9% for 100. With four workers they were 4.5% and 5.6%. For 100 frames the median decode time changed by less than 0.2% at either worker count. The decoder does the same work with either sampling strategy apart from differences in compressed content.

Use 100 as the first candidate for further experiments. It produced the smaller payload in every pair and took about the same time as 64. It kept 97.8–99.0% of the full mean's savings. For that calculation, B is the smaller of the [PREVIOUS and PIXELL payloads](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/plots/mean.csv) for the same cube and codec. The retained fraction is (B − sampled bytes) / (B − full mean bytes). Timing comparisons use only the new paired run.

## Verification and follow-up

- All 27 Release tests and three serial one-handle benchmark tests passed. Tests check the reference directly on 257 alternating and periodic frames, including nonintegral strides, odd frame widths, signed rounding and one and four workers. Short inputs and the two exact limits match the staged full-mean bytes.
- Benchmark verification and packed parallel tests passed under AddressSanitizer, LeakSanitizer and UndefinedBehaviorSanitizer with native AVX2 and scalar builds. Persistent one- and four-worker runs also passed for both sampled modes on multi-plane inputs.
- All interleaved trials round-tripped exactly. Payload sizes agreed across repetitions and workers. Full means matched the archived sizes. Separate CLI runs reproduced all 12 sampled payload sizes and the three expected FITS fingerprints.
- Fixed strides can repeatedly sample the same phase of a periodic signal. The alternating-frame test demonstrates this. Before adopting a default, compare against a deterministic jittered sample within each interval on data with known periodic structure and on shorter stacks.
