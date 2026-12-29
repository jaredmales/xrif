# Native temporal MEAN and automatic predictor selection

## Motivation and experiment

A stationary pixel's sampled mean can predict its next value more accurately than its previous noisy measurement. The [sampling experiment](2026-12-27-sampled-mean.md) retained 97.8–99.0% of the full mean's savings with 100 samples. Check the remaining adaptive codecs, determine how long it takes to recover the cost of the reference, and make the predictor available through the C API.

Run [the same full cubes](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/agents/plans/2026-12/2026-12-27-bitpack-comparison.md) with the benchmark implementation of `mean-100`, BITPACK and one or four workers. Use AC, balanced profile, GCC Release, passive OpenMP, close binding to CPU 2 or CPUs 2,4,6,8, one verified warm-up and six measured round trips per case. Both worker counts give identical lengths. The [combined archive](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/plots/bitpack_auto.csv) includes the [12 additional cases](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/experiments/mean/adaptive.csv) alongside the prior two-way AUTO and Rice controls. The measurements span separate sessions. The explicit predictor timings include averaging, the reference, all residuals and compression. They exclude automatic selection and predate promotion into the library.

| Camera | Codec | Bytes vs previous AUTO | Bytes vs stock Rice | Encode time / stock Rice, 1 worker | 4 workers |
|---|---|---:|---:|---:|---:|
| PWFS1 | Adaptive zlib | −5.77% | −10.38% | 0.899× | 0.321× |
| PWFS1 | Hybrid | −5.79% | −10.40% | 0.789× | 0.295× |
| PWFS2 | Adaptive zlib | −4.12% | −5.02% | 0.920× | 0.293× |
| PWFS2 | Hybrid | −4.13% | −5.12% | 0.800× | 0.299× |
| Science | Adaptive zlib | −5.55% | −7.64% | 0.962× | 0.297× |
| Science | Hybrid | −5.55% | −7.65% | 0.786× | 0.315× |

Stock Rice is always single-worker. The older AUTO selected PREVIOUS on PWFS1 and PIXELL on PWFS2 and science. The [encode](https://github.com/jaredmales/xrif/blob/b376733/benchmarks/plots/bitpack_auto_rice_encode.png), [decode](https://github.com/jaredmales/xrif/blob/b376733/benchmarks/plots/bitpack_auto_rice_decode.png) and [elapsed time](https://github.com/jaredmales/xrif/blob/b376733/benchmarks/plots/bitpack_auto.png) figures preserve this baseline. A new `--suite bitpack` sweep also includes the extra codecs but runs the current three-way AUTO.

## Short stacks

[Measure prefixes](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/experiments/mean/adaptive-prefix.csv) starting at frame zero with one worker, no warm-up and one verified round trip per case. Check lengths for 1–20, 24, 32, 64, 100 and 128 frames. Use PIXELL for all single-image columns. Compare with [LZ4 and Zstd](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/experiments/mean/prefix.csv), which used the full mean through 128 frames. The crossing is the first measured stack where MEAN beats both PREVIOUS and PIXELL in bytes.

| Camera | LZ4 | Zstd | Adaptive zlib | Hybrid | First MEAN chosen by native AUTO |
|---|---:|---:|---:|---:|---:|
| PWFS1 | 16 | 14 | 14 | 14 | 16 |
| PWFS2 | 15 | 14 | 17 | 16 | 17 |
| Science | 14 | 17 | 13 | 13 | 17 |

At eight frames the adaptive codecs pay 3.1–4.6% extra relative to the smaller fixed alternative. At 32 frames they save 2.4–3.8%. Use 16 as the minimum for considering MEAN automatically. The [native AUTO check](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/experiments/mean/auto-prefix.csv) used BITPACK and LZ4. The predictor estimate is independent of the codec apart from the capacity checks. Explicit MEAN bypasses the threshold.

## Library design and compatibility

1. Add `XRIF_DIFFERENCE_MEAN` (210) to the [public interface](../../../src/xrif.h), with `xrif_set_mean_size` and `xrif_mean_size` following the existing registry access rules. New and reset handles default to 100 samples. Zero means all N frames. Otherwise take K = min(limit,N). Select frame floor((i + 0.5) N/K) for i from 0 through K − 1 using widened integer arithmetic. A single frame reports and serializes PIXELL and has no reference. A fixed MEAN handle can be resized back to a series. The [default predictor update](2026-12-27-default-mean.md) makes MEAN the fixed default for 16-bit integers and retains PREVIOUS for other types.
2. Average signed INT16 or unsigned UINT16 values independently per pixel and depth plane. Round ties away from zero. Use 32-bit sums through 65,536 signed or 32,768 unsigned samples, then 64-bit sums. Subtract modulo 65536. [Store](../../../src/xrif_difference_mean.c) all N residuals followed by one reference differenced with PIXELL per plane. The decoder inverts PIXELL and adds the reference to each residual. The sampling limit is encoder state only.
3. Retain the original dimensions and raw byte count in the handle, header and rate calculations. The standard difference field at offset 30 carries the concrete method. Existing method IDs and layouts are unchanged. Readers require support for 210 to decode MEAN series. Callers requiring old readers should use a supported fixed predictor. No new header fields, public struct layout or handle slots are required.
4. [Check working extents](../../../src/xrif_size_internal.h) before using N+1 frames for raw scratch, reordering, codec bounds and hybrid plane layout. Preserve the usual reorder padding. For MEAN alone, extend tiny BITPACK buffers to at least 32 bytes per group of up to 16 pixels. Use [shared averaging and packing kernels](../../../src/xrif_mean_kernels.h) on little-endian frame boundaries divisible by eight samples. Separate encoding output, unaligned frames, big-endian platforms and other reorderers support staged operations. Separate output retains the differenced raw pixels.
5. [Automatic selection](../../../src/xrif_bitpack_predict.c) compares mixed residual planes in up to 128 groups of eight pixels at eight positions across eligible stacks. Add one spatial frame's estimated cost to MEAN and require a strict win. Cap only the estimate at 100 samples. The actual mean honors the configured limit. For short stacks, other reorderers or insufficient reference space, retain the old two-way selection. Single images always select PIXELL. Selection is a heuristic. Test periodic structure and strong temporal drift before generalizing these thresholds.
6. `xrif_allocate` reserves MEAN capacity for eligible BITPACK stacks if the codec supports it. Size queries and individual allocation calls continue to describe the configured method. Configure MEAN before sizing borrowed buffers for three-way AUTO. No encode-time replacement of borrowed buffers is permitted. Reused handles expose the selected predictor for header writing and decoding. Automatic errors restore the original method.
7. The [benchmark runner](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/README.md#mean-image) uses native MEAN for `mean` and `mean-N`. The older full-mean suites now request `mean-0` explicitly. Keep the experimental variants as byte-comparison controls. The sample limit remains visible in the CLI case label, and the new AUTO result is `auto-mean`.

## Validation

- [MEAN tests](../../../tests/xrif_test_mean.c) cover signed ties, sample counts and reset, unsigned accumulation limits, single-image fallback, capacity failures, both output modes, each reorderer, odd and tiny frames, fresh header decoding and AUTO reselection. Benchmark tests compare staged and native bytes and explicitly check sampled reference values. Serial single-handle tests cover native operation without a spare slot.
- Checked full-cube native LZ4 AUTO, fixed Zstd, adaptive zlib AUTO and fixed hybrid with persistent decoders on all three cameras. All 12 round trips reproduced the archived sampled payload sizes. Verified all 48 short AUTO round trips.
- Native and scalar builds passed the MEAN, packed parallel and benchmark verification tests with AddressSanitizer, LeakSanitizer and UndefinedBehaviorSanitizer. C11 and C++17 consumers exercised static and shared linkage. Big-endian hardware was unavailable.
- Recomputed six-observation medians and checked all 30 timing rows and 72 Rice-relative rows against the archived measurements.
- All 28 Release tests and all four targeted serial single-handle tests passed. Re-rendering the archive reproduced all 15 PNGs byte for byte. The changed C regions passed clang-format 21 checks.
