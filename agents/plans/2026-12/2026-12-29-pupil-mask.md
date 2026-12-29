# Separating pupil and background pixels before BITPACK

## Question

The [PWFS2 BITPACK figure](2026-12-28-bitpack-figure.md) shows pupil structure in the sign and middle magnitude planes. Can independent bit planes for the illuminated and quieter pixels improve lossless compression? Compare using Hybrid throughout with switching the background to Zstd. Also measure one stream with the same pixels grouped together within each frame.

## Experiment

Use the [full camera cubes](2026-12-28-full-camera-benchmarks.md), the working [Hybrid sampler](2026-12-28-hybrid-throughput.md), zlib 1.3.1 and Zstd 1.5.7. The [driver](../../../experiments/mean/pupil_mask.py) uses the existing single-worker runner for Zstd at the XRIF default level −1 and the [profiler](../../../benchmarks/README.md#hybrid-cpu-profile) for Hybrid. Each stream uses signed 16-bit BITPACK with the same temporal predictor. Keep pixel order within each region and preserve all frame times. In the split case each region has its own PIXELL-differenced reference. Their pixel counts add up to one complete reference. Geometry and ordering can affect reference coding, plane padding and sampler decisions.

Select one mask for the entire cube.

- **Disk** uses radius <30 around each 60×60 quadrant center. This puts 3,088 of 14,400 pixels outside (21.44%).
- **Annulus** uses radii 6 through 27 inclusive. This simple geometric control puts 5,680 pixels outside (39.44%).
- **Sigma** computes a per-pixel population standard deviation from the same 100 evenly spaced images as MEAN-100. Floor at one count, then split log standard deviations into two clusters using 16 iterations of nearest-center assignment and centroid updates. The initial cut is the mean of the logs. Inside is the higher-variance class. PWFS2 splits at 27.28 counts with 5,624 quieter pixels (39.06%). PWFS1 splits at 40.11 counts with 5,481 quieter pixels (38.06%). This mask requires no pupil geometry. The leaky predictor uses the same mask and its usual first-100-frame seed.

Count the actual compressed regions, including reference, padding and any Hybrid directories. Exclude the common 56-byte XRIF header as in other comparisons. Add a 12-byte descriptor containing a tag, original dimensions and mask length, a little-bit-order bitmap compressed once with Zstd level 1 and another 56-byte header for the second stream. Grouped cases need just the descriptor and bitmap. These are experimental container costs. The driver tests the components separately and does not change the XRIF format or library.

## Reproduction

Build `xrif_benchmark` and `xrif_hybrid_profile` with FITS enabled per the [profiling instructions](../../../benchmarks/README.md#hybrid-cpu-profile). Install NumPy, Astropy and Python zstandard. Run from the project root with temporary space for one full cube.

```sh
for prediction in mean-100 mean-ema
do
    python3 experiments/mean/pupil_mask.py --bin-dir build-profile/benchmarks \
        --difference "$prediction" --out "benchmarks/results/pupil-$prediction.csv"
done
```

## Compression

Payload divided by original cube bytes, including all added metadata. The [measurements](../../../experiments/mean/pupil-mask.csv) also list the combined plane lengths for the Hybrid cases.

| Predictor and layout | PWFS1, 512 frames | PWFS2, 30,000 frames |
| --- | ---: | ---: |
| MEAN-100, ordinary Hybrid | 49.171% | 44.470% |
| MEAN-100, disk, two Hybrid streams | 48.666% | 44.106% |
| MEAN-100, annulus, two Hybrid streams | 48.681% | 43.918% |
| MEAN-100, sigma, one grouped Hybrid stream | 48.876% | 44.351% |
| MEAN-100, sigma, two Hybrid streams | 48.503% | 43.860% |
| MEAN-100, sigma, Hybrid inside and Zstd outside | 49.521% | 45.064% |
| MEAN-100, ordinary Zstd | 52.178% | 47.788% |
| MEAN-100, sigma, two Zstd streams | 51.066% | 46.990% |
| Leaky mean, ordinary Hybrid | 49.150% | 44.316% |
| Leaky mean, sigma, two Hybrid streams | 48.482% | 43.754% |

The PWFS2 sigma bitmap occupies 965 bytes, down from 1,800. Split overhead is 1,033 bytes including framing. The disk and annulus bitmaps use 258 and 276 bytes. With MEAN-100 and two Hybrid streams the sigma mask saves 5,275,006 bytes over the working Hybrid baseline (1.37% of the previous payload). Replacing just the background codec with Zstd costs 10,409,531 bytes. Region splitting also improves Zstd when compared with its own unsplit control.

Gathering pixels into contiguous regions within each frame while retaining a single Hybrid stream saves 1,026,536 bytes on PWFS2. Independent streams save another 4,248,470 bytes. The fixed annulus captures 90.4% of the sigma split's total savings. Pairing the sigma split with the leaky mean saves a further 914,111 bytes relative to the same split with MEAN-100. This last improvement shrinks to 2,996 bytes on PWFS1.

On PWFS2 the biggest individual saving is plane 6 (2,201,971 bytes), followed by planes 5 (1,103,120), 7 (923,129), 4 (487,903), 8 (400,547) and 0 (138,376). Hybrid compresses the quieter region's plane 6 to 36.0% of its stride and the noisier region's to 89.2%. The unsplit sampler skipped plane 4. Splitting restores compression on its quieter portion. On PWFS1 the largest saving is 43,295 bytes on plane 7.

## Checks and follow-up

Verify the full input fingerprints, the mask round trip, and each region against the original pixels selected by the recovered bitmap. Compare region fingerprints across codecs and verify exact reconstruction in every runner call. For one-stream grouping verify the inverse permutation. Check the real recorder chunk lengths next. Test a fixed calibrated mask across independent recordings to separate the value of a reusable mask from the cost of estimating one every chunk. Measure gathering and scattering, mask computation, codec startup and full pipeline latency when the host is idle. These size experiments establish no speedup.

## Science camera control

Use `--camera science` with the same driver, FITS fingerprint, 100 sample indices and log-standard-deviation clustering as the automatic PWFS experiment. The science cube contains 512 images of 1024 × 1024 pixels. Also test `--outliers`, a separate exploratory rule intended for a small variable source against a dominant background. This selects pixels with temporal standard deviation greater than twice the median across the image. Neither rule uses source coordinates. The second rule was chosen after examining the noise distribution on this cube.

```sh
for prediction in mean-100 mean-ema
do
    python3 experiments/mean/pupil_mask.py --bin-dir build-profile/benchmarks --camera science \
        --difference "$prediction" --out "benchmarks/results/science-$prediction.csv"
    python3 experiments/mean/pupil_mask.py --bin-dir build-profile/benchmarks --camera science \
        --difference "$prediction" --outliers --out "benchmarks/results/science-outliers-$prediction.csv"
done
```

Check stability on disjoint observations. Shift the 100 sample indices earlier by floor(frame count / 200), which is two frames on science. Recompute the mask and count changed assignments. With the original PWFS rule, 49.34% of science pixels change groups, compared with 3.77% on PWFS1 and 8.20% on PWFS2. For a second check, keep the original mask and measure the average per-pixel standard deviation in each group using the shifted samples.

| Science rule | Cut in counts | Selected pixels | Held-out means, selected / rest | Compressed bitmap |
| --- | ---: | ---: | ---: | ---: |
| Two clusters | 42.76 | 527,146 | 43.37 / 42.75 | 131,084 bytes |
| Twice the median | 85.56 | 724 | 409.21 / 42.81 | 168 bytes |

The first rule divides a broad population of similar background pixels. Its bitmap exceeds the raw 131,072 bytes by 12. The second identifies a real, localized difference. All 724 selected pixels lie within 20 pixels of the previously identified PSF peak at (517, 558). The shifted mask selects 646 pixels, with 640 in common. This source covers only 0.069% of the detector.

The [science results](../../../experiments/mean/science-mask.csv) include the compressed mask, descriptor and second header. Both regions use the working Hybrid codec in the table. Each percentage is payload divided by 1,073,741,824 raw bytes.

| Runtime rule | MEAN-100 bytes | MEAN-100 fraction | Leaky mean bytes | Leaky mean fraction |
| --- | ---: | ---: | ---: | ---: |
| No split | 508,918,931 | 47.39677% | 509,700,846 | 47.46959% |
| Two clusters | 510,439,179 | 47.53835% | 510,249,039 | 47.52064% |
| Twice the median | 508,862,749 | 47.39154% | 509,581,524 | 47.45848% |

With MEAN-100 the two-cluster split grows by 1,520,248 bytes. The sign plane loses 973,166 bytes when both regions store it literally, plane 5 grows by 431,816 and mask framing costs 131,152. The outlier mask saves 56,182 bytes net, including 236 bytes for mask and framing. It saves 40,095 bytes in plane 8 alone. At this scale the sign-plane decision matters more than isolating the PSF.

Combining the measured leaky PSF stream (477,360 bytes), fixed background (508,384,981) and 236 bytes of metadata gives 508,862,577 bytes. That is only 172 bytes smaller than using MEAN-100 for both regions. This is arithmetic on separately verified streams. No mixed-predictor container was written.

All four invocations verified input identity, the mask, the inverse mapping and seven XRIF round trips each. Repeated baselines matched. Checked payload arithmetic, plane sums with padding, the previous PWFS mask sizes, an odd-size bitmap and rejection of empty splits. Keep science unmasked by default on this evidence. If considering automatic selection, require convincing separation on independent samples and enough pixels to justify the work. Recheck on other sequences. The experiment makes no timing claim.
