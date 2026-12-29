# Exact trailing mean and median for camera sequences

## Question

Does replacing the [leaky mean](2026-12-28-leaky-mean.md) with an exact 100-frame window improve Hybrid compression? Compare a mean and a median on the same frames. The median may help where occasional large positive signals pull the mean above a typical observation. A compression result alone cannot identify the source of that asymmetry.

## Implementation

- Add `mean-moving` and `median-moving` to the signed 16-bit BITPACK [benchmark](../../../benchmarks/mean.c) and custom sweeps. Keep both experimental. No XRIF library, format, AUTO or default changes.
- Predict the first 100 frames with their per-pixel mean or median. Store that single seed after PIXELL differencing, as for EMA. For 2–100 frames use all available images. For one image use native PIXELL.
- Starting with frame 101, predict each pixel from the preceding 100 actual samples. Frame 101 still uses frames 1–100. Frame 102 uses frames 2–101. The inverse restores the seed and rebuilds the window from reconstructed samples. Round the mean or the midpoint of the two central values to nearest, with ties away from zero. Residual arithmetic wraps modulo 65536.
- Assign spatial tiles of 64 pixels to workers. Keep a ring of 100 samples per pixel and update 32-bit sums by subtracting the outgoing sample and adding the incoming one. The maximum absolute sum is 3,276,800. For the median, maintain a sorted copy per pixel by finding the two ranks and shifting the intervening samples. Equal incoming and outgoing values require no work. Together the ring and sorted scratch occupy 25 KiB per worker, plus 256 bytes for sums.

Run the following for each input from the [full camera run](2026-12-28-full-camera-benchmarks.md).

```sh
runner=build-bench/benchmarks/xrif_benchmark
cube=benchmarks/data/aol0_wfsim.11_20_27.099960459.fits
for mode in mean-100 mean-ema mean-moving median-moving
do
    "$runner" --input fits --file "$cube" --codec hybrid --difference "$mode" \
        --reorder bitpack --workers 4 --warmup 0 --repeat 1
done
```

## Full-cube payload bytes

Count the reference and Hybrid directory, excluding the common XRIF header. Use the fixed and EMA controls from the [previous comparison](2026-12-28-leaky-mean.md). The new trials use four workers and verify every decoded sample. The first table uses the archived Hybrid library at 9b2a154.

| Camera | Frames | MEAN-100 | EMA | Moving mean | Moving median |
| --- | ---: | ---: | ---: | ---: | ---: |
| PWFS1 | 512 | 7,248,396 | 7,245,256 | 7,247,017 | 7,249,721 |
| PWFS2 | 30,000 | 383,934,012 | 382,579,300 | 382,809,106 | 381,364,481 |
| Science | 512 | 508,770,264 | 508,571,742 | 508,753,307 | 509,043,182 |

Repeat with the [working Hybrid sampler](2026-12-28-hybrid-throughput.md). Compare predictors within each build because the sampler can switch entire planes between literal storage and compression.

| Camera | MEAN-100 | EMA | Moving mean | Moving median |
| --- | ---: | ---: | ---: | ---: |
| PWFS1 | 7,250,607 | 7,247,497 | 7,249,257 | 7,252,026 |
| PWFS2 | 384,222,209 | 382,886,707 | 383,118,440 | 381,565,623 |
| Science | 508,918,931 | 509,700,846 | 509,884,228 | 510,153,938 |

The moving mean loses to EMA on every cube in both builds. With archived Hybrid, the moving median saves 1,214,819 bytes over EMA on PWFS2 (0.318%) and 2,569,531 bytes over MEAN-100 (0.669%). Its science result exceeds QT26's 506,523,136 bytes by 2,520,046 bytes. Neither trailing predictor closes that gap as much as EMA.

## Is the PWFS2 advantage temporal?

Repeat the [frame-order control](2026-12-28-leaky-mean.md#frame-order-control) with archived Hybrid. Preserve the first 100 frames and apply the same permutation to the rest. The shuffled input fingerprint matched the earlier run (`4b20692578213db1`).

| Frame order | MEAN-0 | EMA | Moving mean | Moving median |
| --- | ---: | ---: | ---: | ---: |
| Original | 383,429,926 | 382,579,300 | 382,809,106 | 381,364,481 |
| Shuffled after 100 | 383,437,829 | 383,714,930 | 383,985,068 | 382,403,579 |

Shuffling adds 1,039,098 bytes to the moving median. Its advantage over the moving mean persists, growing from 1,444,625 to 1,581,489 bytes. Temporal structure helps both windows. It cannot explain the median's entire advantage.

As a separate control, a temporary driver computed one median per pixel over the same 100 uniformly spaced frames as MEAN-100 using `sample_frame`, then used that fixed image for the whole cube. This control uses the same rounding and PIXELL reference conventions. It has no permanent CLI option.

| Fixed sampled median | PWFS1 | PWFS2 | Science |
| --- | ---: | ---: | ---: |
| Archived Hybrid | 7,251,143 | 382,367,454 | 509,061,384 |
| Working Hybrid | 7,253,467 | 382,626,744 | 509,197,074 |

The fixed median captures 61.0% of the moving median's saving over MEAN-100 on PWFS2 with archived Hybrid. It also beats EMA there by 211,846 bytes. It loses to MEAN-100 on the other two recordings. Test a fixed sampled median on additional long WFS streams before considering a production change. A fixed reference allows the existing independent-frame decoder.

## Cost and validation

One worker on PWFS1 with archived Hybrid, one warmup and three measured round trips. These are median milliseconds per 512-frame cube, including prediction and compression. Other jobs were running. Use these observations only to gauge the cost of the staged implementations and repeat on an idle host before comparing throughput.

| Predictor | Encode ms | Decode ms |
| --- | ---: | ---: |
| MEAN-100 | 58.63 | 36.69 |
| EMA | 117.38 | 69.38 |
| Moving mean | 137.60 | 82.90 |
| Moving median | 680.91 | 636.61 |

- Verified the seed and every residual against a separate calculation using direct summation or a fresh sort of each window, followed by exact inverse checks. Covered 3, 100 and 217 frames, signed extremes, ties, duplicates, tile boundaries and ring wraparound with one and four workers.
- The four benchmark CTests passed in Release with OpenMP, Release without OpenMP and ASan plus UBSan with OpenMP (leak detection disabled). A 16-case Hybrid sweep verified single and persistent handles, one and four workers, 97×47×217 inputs and single-image fallback. PWFS1 payload sizes matched between one and four workers. All full-cube, shuffled and fixed-median control runs verified reconstruction.
- Checked changed benchmark C regions with clang-format 21 and whitespace with `git diff --check`.
