# Tracking gradual changes in the mean image

## Question

Can the signed 16-bit science cube benefit from tracking changes in the PSF with an exponential moving average? A fixed reference samples 100 frames across the cube. The [camera comparison](2026-12-28-full-camera-benchmarks.md) put MEAN-100 with Hybrid 2,247,128 bytes above QT26 on science. Compare complete lossless payloads including the reference and metadata. Use the two wavefront cubes as controls. The available cubes alone cannot establish why the signal varies.

## Design

- Add a benchmark-only INT16 BITPACK predictor. Seed each pixel from the rounded mean of the first 100 frames, using all frames for shorter cubes. Encode those frames against the seed and store one PIXELL-differenced seed after the residuals. The decoder restores the seed before any temporal prediction.
- Predict subsequent images from the current state. Update it with 1% of the difference between the true image and the state, using the reconstructed image on decode. Keep 15 fractional bits to accumulate small changes. Use nearest rounding with ties away from zero and modulo-65536 residuals. Preserve the original seed.
- Keep only a spatial tile of state per worker. Frames for one pixel are sequential. No changes to the library, AUTO, headers, defaults or archived results.
- Verify a hand-computed sequence, signed extremes, short inputs, worker determinism, full-cube round trips and a matched Hybrid comparison. Check the original library as well as the in-progress Hybrid changes. Avoid interpreting elapsed time under load.

## Implementation

Use [mean-ema](../../../benchmarks/mean.c) with the existing staged BITPACK path and a second handle for the reference. A single image uses native PIXELL. For two to 100 frames the residuals and seed match a fixed full-cube mean. Frame 101 still uses the initial seed. The observation at frame 101 first influences the prediction of frame 102. This exponential average has no abrupt eviction of the oldest sample. Its half-life is about 69 updates.

With scale 32768, the largest possible signed 16-bit difference times the scale is 2,147,450,880. Adding the rounding bias of 50 fits in int32_t. Each update stays between the state and the sample. A 4096-pixel tile requires 16 KiB of state per worker. Keep the staged pass separate from packing while evaluating compression. The benchmark inverse is required to read the result.

```sh
runner=build-bench/benchmarks/xrif_benchmark
for mode in mean-100 mean-ema mean-0
do
    "$runner" --input fits --file benchmarks/data/camsci1_20191114183721143816929.fits \
        --codec hybrid --difference "$mode" --reorder bitpack --workers 4 --warmup 0 --repeat 1
done
```

## Full camera payloads

Use the same camera cubes as the [full run](2026-12-28-full-camera-benchmarks.md). The first comparison uses its original Hybrid library at 9b2a154 with the new benchmark runner. MEAN-100 is the archived fixed predictor sampled across the entire cube. MEAN-0 uses every frame. All entries count payload bytes including the reference and Hybrid directory, excluding the common XRIF header. The last column is the change in bytes relative to MEAN-100.

| Camera | Frames | MEAN-100 | EMA | MEAN-0 | EMA change |
| --- | ---: | ---: | ---: | ---: | ---: |
| PWFS1 | 512 | 7,248,396 | 7,245,256 | 7,243,182 | −0.043% |
| PWFS2 | 30,000 | 383,934,012 | 382,579,300 | 383,429,926 | −0.353% |
| Science | 512 | 508,770,264 | 508,571,742 | 508,246,440 | −0.039% |

On science the EMA saved 198,522 bytes, closing 8.83% of the 2,247,128-byte gap to QT26. The all-frame mean saved 523,824 bytes, closing 23.31%. QT26 at 506,523,136 bytes still wins. On PWFS2, EMA beat even the all-frame mean by 850,626 bytes. The different sequence lengths confound direct comparisons of detector behavior.

### Science controls

A temporary driver changed the update weight while holding the seed at 100 frames. All variants used the original Hybrid library. The reported byte counts include all 512 frames.

| Prediction after the first 100 frames | Bytes |
| --- | ---: |
| Keep the initial seed fixed | 508,726,612 |
| EMA with weight 0.04 | 509,135,964 |
| EMA with weight 0.02 | 508,745,918 |
| EMA with weight 0.01 | 508,571,742 |
| EMA with weight 0.005 | 508,517,466 |
| Weight 0.01, start updates immediately after the first image | 508,652,486 |

Updating at 0.01 saves 154,870 bytes compared with freezing the same seed. Faster tracking gave larger results. This experiment cannot separate reference noise, drift, jitter and changes in AO performance.

### PSF and background

Find the brightest pixel of the science mean at zero-based (x, y) = (517, 558). Extract all 512 frames in square windows centered there and at (261, 558) for a background comparison. For side 2r take [x−r, x+r) and [y−r, y+r). Compress each crop independently with the original Hybrid library and one worker. Negative differences mean smaller EMA payloads.

| Side | PSF EMA minus MEAN-100 | PSF EMA minus MEAN-0 | Background EMA minus MEAN-100 | Background EMA minus MEAN-0 |
| ---: | ---: | ---: | ---: | ---: |
| 16 | −300 | −138 | −29 | +58 |
| 32 | −293 | −3 | −140 | +371 |
| 64 | −1,264 | +250 | −616 | +1,489 |
| 128 | −4,411 | +3,866 | −2,841 | +5,314 |

The smallest source crop favors tracking while the background favors the full mean at all four sizes. The 16×16 crop covers just 0.024% of the detector. Each crop has its own streams and padding, so these deltas cannot be added to predict full-frame savings.

### Interaction with the in-progress Hybrid sampler

The [new encoder](2026-12-28-hybrid-throughput.md) changes which planes it stores literally. Compare the predictors again within this build.

| Camera | MEAN-100 | EMA | EMA change |
| --- | ---: | ---: | ---: |
| PWFS1 | 7,250,607 | 7,247,497 | −0.043% |
| PWFS2 | 384,222,209 | 382,886,707 | −0.348% |
| Science | 508,918,931 | 509,700,846 | +0.154% |

On science, the sampler keeps zlib for the fixed MEAN-100 sign plane but stores the EMA sign plane literally. The EMA sign slice grows from 66,392,554 to 67,371,008 bytes, costing 978,454 bytes. Plane 4 grows by 150,650 bytes. All remaining plane lengths agree between the two EMA encoders. MEAN-0 also triggers literal sign storage and grows to 509,460,049 bytes. Check sign-plane selection separately before recommending a change to Hybrid or AUTO.

## Validation and next steps

- All full-cube and crop measurements verified byte-exact reconstruction. For EMA with the in-progress Hybrid library, the full payload sizes matched between one and four workers for all three cameras. A separate eight-case sweep checked single and persistent handles, one and four workers, single-image fallback and an odd 97×47×173 cube.
- The four benchmark CTests passed in Release, in a serial build and under ASan and UBSan with leak detection disabled. Tests check the seed, signed wraparound, when an update takes effect, accumulation of a one-count step, short-cube packed bytes and the benchmark CLI. Checked the changed C regions with clang-format 21.
- Other jobs occupied the host. No speed conclusions follow from these size checks. Before optimizing the recurrence, test longer science sequences and independent PWFS2 recordings. Keep the default fixed mean and existing benchmark PDF unchanged.

## PWFS2 temporal variability

The user identified PWFS2 as SCExAO and PWFS1 as MagAO-X. Both inputs are 120×120. Their FITS headers give no cadence or observing conditions. Use frame counts for separations. The two recordings alone cannot establish an instrument difference.

### Frame-order control

Test whether the benefit of EMA depends on the order of the images. Use the original Hybrid library and compare EMA with MEAN-0 to keep the fixed reference independent of ordering. Leave the first 100 frames intact to preserve the EMA seed. Permute the remaining 29,900 whole images using NumPy 2.3.5 and zero-based indices `100 + np.random.default_rng(7919).permutation(29900)`. Verify the permutation and the reordered FITS samples before compression. The [recorded results](../../../experiments/mean/pwfs2-order.csv) use the full-cube counts above for the original order. All 118 additional encode/decode trials passed exact reconstruction with one worker.

| Frame order | MEAN-0 bytes | EMA bytes | EMA change |
| --- | ---: | ---: | ---: |
| Original | 383,429,926 | 382,579,300 | −0.222% |
| Shuffled after frame 100 | 383,437,829 | 383,714,930 | +0.072% |

The input histograms and both seed images are identical. Packing and compression can depend on order even with a fixed predictor. The fixed result changed by 7,903 bytes, compared with 1,135,630 for EMA. This implicates temporal structure in the EMA saving.

Split PWFS2 into 58 disjoint 512-frame cubes to match the length of the single PWFS1 recording. Exclude the 304-frame remainder and restart both predictors on each cube. EMA won in 12 of 58 windows. The aggregate was 379,521,209 bytes for EMA versus 379,503,589 for MEAN-0 (+0.0046%). PWFS1 also favored MEAN-0 by 0.029%. These comparisons change both the adaptation history and how local the fixed reference is.

### Spatial and temporal checks

Run `python3 experiments/mean/pwfs2_variability.py` with NumPy, Astropy and Matplotlib to regenerate `benchmarks/results/pwfs2-variability.png`. The [diagnostic](../../../experiments/mean/pwfs2_variability.py) uses all 300 non-overlapping 100-frame means. Subtract the temporal mean at each pixel. Average products over matching pixels and block pairs at each lag, then divide by the pooled zero-lag variance. Correlation falls from 0.643 at 100 frames to 0.238 at 500 and 0.113 at 1,000.

Adjacent-block covariance averages 73.83 counts² at radii 10–24 pixels from each quadrant center and 0.15 counts² beyond radius 30. The masks are approximate. Removing each block's least-squares fit to an offset and a scaled long-term mean image leaves 99.59% of adjacent-block covariance. The persistent changes follow structure within the pupils. These measurements cannot distinguish changing illumination, AO residuals, readout effects or other causes. Repeat with longer MagAO-X sequences and synchronized telemetry before attributing the effect to a particular system.
