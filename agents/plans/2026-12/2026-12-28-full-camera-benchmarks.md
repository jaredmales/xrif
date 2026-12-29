# Full camera benchmarks on 2026-12-28

## Questions

How much time does XZ take relative to Zstd on MEAN-100 residuals? Does a fixed 9×9 predictor improve on MEAN-100 when the entire cube amortizes the reference cost? Where does QT26 finish on these same images?

## Measurement design

Use the Release runner at `9b2a154` with GCC 15.2, OpenMP, CFITSIO, JPEG XL, Zstandard, zlib and XZ. Run the timed cases sequentially on AC in the performance profile, with passive OpenMP waiting and close binding to CPU 2 or CPUs 2, 4, 6 and 8. The [sweep](../../../benchmarks/sweep.py) checks the power profile, worker count, lossless reconstruction and payload agreement. Use the medians of the measured iterations. Include prediction, packing and compression in XRIF elapsed time. Exclude input loading, verification and the XRIF header. Use the single-worker CFITSIO Rice time for each camera and direction as the relative-time denominator.

| Camera | Image | Frames | Raw bytes | FNV-1a 64 |
| --- | --- | ---: | ---: | --- |
| PWFS1 | 120 × 120 | 512 | 14,745,600 | `27e36a9049d3447d` |
| PWFS2 | 120 × 120 | 30,000 | 864,000,000 | `1fc329b160fbbe15` |
| Science | 1024 × 1024 | 512 | 1,073,741,824 | `ac1af64fe7399434` |

1. Run the 69-case [BITPACK preset](../../../benchmarks/README.md#automated-sweeps) with one verified warm-up and six measurements. Retain CFITSIO Rice, XRIF Rice and JPEG XL effort 1. Compare AUTO using LZ4, LZ4HC, Zstd, adaptive zlib and hybrid against explicit MEAN-100 using the same codecs except LZ4HC.
2. Repeat the MEAN-100 and BITPACK measurements with XZ preset 1 and CRC64, once with each worker count. The codec uses one liblzma stream. Additional workers can accelerate XRIF transforms.
3. Run PIXELL, Paeth, fixed 2×2 and fixed 9×9 on every image with Zstd and adaptive zlib, BITPACK and both worker counts. Also apply Paeth and both fixed predictors to the MEAN-100 reference alone. Use one verified warm-up and three measurements per case. The experimental fixed references use staged prediction. Timing differences from native MEAN include staging.
4. Compare independent image encoders by summing all complete encoded image streams. Verify every image and distinguish process totals from in-memory medians on the timing comparison. QT26 denotes the unmodified [Astronomy-Compressor implementation](https://github.com/xavifeme00/Astronomy-Compressor/tree/294d117) with context model 4 and the [archived weights](../../../experiments/astronomy/pwfs1-weights.txt) shared across the three cameras. The model was trained on PWFS1 frame 1, so the full PWFS1 result includes one training image. Exclude model distribution. Keep FITS sample order and the physical pixel values used by XRIF. Compare lossless JPEG-LS, reversible JPEG 2000 and bzip2 on the same planes.

## Standard run

All 69 cases passed, including 414 measured round trips. AUTO selected MEAN for all five codecs on every camera at both worker counts. For the four codecs with a direct control, payload sizes matched explicit MEAN-100 in all 24 pairs. Hybrid produced the smallest standard payload on all three cameras.

## XZ

The six XZ cases passed all 36 measured round trips. Each ratio below divides the median XZ elapsed time by the matching Zstd time, with both using the native MEAN-100 and BITPACK pipeline. XZ level 1 used liblzma 5.8.3. Zstd used the XRIF default level −1.

| Camera | Workers | XZ bytes | XZ encode (ms) | XZ decode (ms) | Encode / Zstd | Decode / Zstd |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| PWFS1 | 1 | 7,372,272 | 1,060.15 | 77.51 | 139.2× | 20.4× |
| PWFS1 | 4 | 7,372,272 | 1,026.44 | 76.79 | 151.7× | 28.8× |
| PWFS2 | 1 | 392,658,528 | 59,739.40 | 4,765.24 | 114.4× | 18.7× |
| PWFS2 | 4 | 392,658,528 | 55,938.21 | 4,621.82 | 120.4× | 25.2× |
| Science | 1 | 516,266,836 | 76,954.43 | 3,857.00 | 167.0× | 14.7× |
| Science | 4 | 516,266,836 | 74,851.74 | 3,817.41 | 202.5× | 23.3× |

XZ saved 4.2–4.9% over Zstd, but used 1.5–2.3% more bytes than hybrid. At one worker XZ took 24–28 times as long to encode as hybrid and 2.7–3.3 times as long to decode. Four workers gave XZ modest gains. The largest XZ encode interquartile range was 16.1% of the median on PWFS1, so small differences between worker counts deserve caution.

## Spatial prediction

Every case reconstructed all input bytes. Percent changes below use each camera's explicit MEAN-100 result with the same codec. Negative numbers indicate fewer bytes.

| Camera | Codec | PIXELL | Paeth | Fixed 2×2 | Fixed 9×9 | MEAN with 9×9 reference |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| PWFS1 | Zstd | +11.43% | +10.80% | +8.85% | +14.91% | −0.0312% |
| PWFS1 | Adaptive zlib | +11.48% | +10.46% | +8.57% | +14.74% | +0.0296% |
| PWFS2 | Zstd | +5.69% | +7.97% | +3.16% | +1.04% | +0.0002% |
| PWFS2 | Adaptive zlib | +4.30% | +6.93% | +2.58% | +0.81% | +0.0001% |
| Science | Zstd | +4.19% | +5.24% | +1.28% | −0.27% | −0.0089% |
| Science | Adaptive zlib | +5.87% | +7.34% | +2.65% | −0.15% | −0.0095% |

The [eight-frame science result](2026-12-27-xrif-development.md#fixed-spatial-predictors) had suggested a larger benefit from 9×9. The reference overhead falls from one extra frame per eight to one per 512. Fixed 9×9 retained a slight advantage on the full science cube with both codecs.

Fixed 9×9 with adaptive zlib took 508,051,546 bytes on science. That saved 718,718 bytes (0.14%) over MEAN-100 with hybrid. Encoding and decoding took 15.11 and 13.14 seconds with one worker, compared with 2.74 and 1.43 seconds for hybrid. With four workers those times were 4.54 and 5.04 seconds versus 1.05 and 0.48 seconds. Applying 9×9 to just the adaptive zlib MEAN reference saved 48,475 bytes compared with the ordinary PIXELL reference. None of the reference substitutions changed total bytes by as much as 0.032% on any cube.

## Independent images and whole cubes

Percentages are total encoded bytes divided by raw cube bytes. The smallest payload for each camera is in bold. JPEG XL and the four external codecs below it compress each image independently.

| Pipeline | PWFS1 | PWFS2 | Science |
| --- | ---: | ---: | ---: |
| CFITSIO Rice | 54.860% | 46.833% | 51.306% |
| JPEG XL effort 1 | 61.979% | 51.363% | 51.610% |
| QT26 | 54.542% | 44.852% | **47.174%** |
| JPEG-LS | 54.267% | 47.494% | 48.700% |
| JPEG 2000 | 54.769% | 47.165% | 49.182% |
| bzip2 | 61.669% | 48.711% | 48.229% |
| MEAN-100 + Zstd | 52.178% | 47.788% | 50.443% |
| MEAN-100 + adaptive zlib | 49.166% | 44.483% | 47.388% |
| Fixed 9×9 + adaptive zlib | 56.415% | 44.844% | 47.316% |
| MEAN-100 + hybrid | **49.156%** | **44.437%** | 47.383% |
| MEAN-100 + XZ | 49.996% | 45.447% | 48.081% |

QT26 produced 506,523,136 science bytes, 0.44% below MEAN-100 with hybrid and 0.30% below fixed 9×9 with adaptive zlib. On PWFS2, fixed 9×9 with adaptive zlib and QT26 differed by only 69,772 bytes across 30,000 frames. The two pipelines differ in predictor weights, residual mapping, entropy coding and framing. Their size difference cannot be attributed to learning alone.

Use the ordinary MEAN reference for long cubes. Measure camera-specific training on separate data before drawing conclusions about the potential of the learned predictor. For throughput-sensitive archival work, hybrid merits consideration ahead of XZ on these data.

## QT26 timings

The [timing comparison](../../../experiments/2026-12-28-full/astronomy_timing.py) plots payload fraction against time relative to CFITSIO Rice and lists the full-cube times in seconds. Green circles represent QT26 on our camera data. The other points represent CFITSIO Rice, fixed 9×9 with adaptive zlib and MEAN-100 with hybrid.

| Camera | Encode (s) | Decode (s) | Encode (ms/frame) | Decode (ms/frame) | Encode / Rice | Decode / Rice |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| PWFS1 | 1.054 | 1.470 | 2.06 | 2.87 | 20.4× | 38.3× |
| PWFS2 | 65.289 | 88.282 | 2.18 | 2.94 | 20.4× | 36.3× |
| Science | 29.026 | 62.970 | 56.69 | 122.99 | 8.2× | 23.6× |

For each direction, sum wall time around one command per image in one pass. Include process startup, model loading, the program's own threading, file reads and file writes. Exclude training, FITS extraction, input staging and byte verification. Divide by the frame count for the mean time per frame. CFITSIO Rice and XRIF measure in-memory operations and report medians over repeated full cubes. Each ratio uses CFITSIO Rice on the same camera and operation. Process and I/O overhead cannot be isolated from these measurements.

Recomputed the six totals from 152 saved batches and checked contiguous frame ranges, fingerprints, verified counts and sizes for all 31,024 frames. Recreate the figure from the two archived CSV summaries with the following command from the repository root.

```sh
python3 experiments/2026-12-28-full/astronomy_timing.py --out benchmarks/results/2026-12-28-full/plots
```

## Reading the legends

The payload bar chart, legends and comparison tables follow one codec order, skipping absent methods. Group the non-XRIF results first, followed by XRIF Rice and the other XRIF codecs. Keep variants of each codec together and show one worker before four. The [shared renderer](../../../benchmarks/figures.py) sets the order independently of the measurement sequence. Relative times always use the CFITSIO Rice row identified by codec and predictor.

The timing plots use a navy star for CFITSIO Rice, red shapes for XRIF and a common circle in a distinct color for each other external codec. The tables show the plotted symbols next to the method names. Filled and open points distinguish one and four workers. The green circle represents QT26 using its own threading. Red tones are reserved for XRIF, so the other external codecs use blue, cyan, indigo and gray. The CLI and CSV identifier remains `astronomy`. In the payload chart the symbols identify codecs, since payload size agrees across worker counts.

## Report layout

Open with encode and decode time relative to CFITSIO Rice, then show the payload bars and QT26 timings. Keep absolute logarithmic timings, spatial predictors and reference prediction in that order. Omit BITPACK from report headings. The saved measurements and figure filenames retain their identifiers.

AUTO selected MEAN on every camera. Give each camera one wider plot and keep the measured AUTO times, including predictor selection. Suppress the fixed MEAN-100 rows where the same codec has an AUTO MEAN result. Keep XZ in the main plot because it was measured only with fixed MEAN-100. The payload chart, QT26 comparison and predictor studies retain their explicit controls. The shared renderer still supports separate panels for sweeps comparing both modes.

Recreate the figures and combined PDF from the [plotting script](../../../experiments/2026-12-28-full/camera_figures.py), archived summaries and Poppler's `pdfunite`.

```sh
out=benchmarks/results/2026-12-28-full
python3 experiments/2026-12-28-full/camera_figures.py --out "$out/plots" --pdf "$out/full-camera-results.pdf"
```

## Verification and data

The [summary](../../../experiments/2026-12-28-full/summary.csv) covers 159 in-memory cases. The [individual observations](../../../experiments/2026-12-28-full/trials.csv) contain all 702 measured round trips, excluding 159 warm-ups. Each run used the same executable, libraries and performance profile. Rechecked the expected full-cube fingerprints, settings, counts, positive times, worker agreement and byte verification. The relative-time figures use elapsed time divided by CFITSIO Rice time, so lower is faster. Regenerated the ten full-run figures and fifteen archive figures from the saved measurements, checked the PDF labels and visually inspected the marker keys. Reversing both input tables reproduced all ten full-run PNGs byte for byte. All ten sweep tests passed.

The [external totals](../../../experiments/2026-12-28-full/external.csv) cover 124,096 image round trips across four codecs. Each input matched the XRIF cube fingerprint, and every first image matched the archived input hash and compressed size for that codec. Every decoded plane matched byte for byte. The QT26 CLI ran once per plane per direction. FFmpeg batched independent JPEG-LS and reversible OpenJPEG codestreams into groups of up to 256 PWFS or 16 science images per process. Python's bzip2 binding used level 9 per image. External totals reflect a single traversal with different process, threading and I/O costs. Interpret the QT26 process timings as the observed cost of this command-line workflow.

Local figures, the seven-page PDF, raw sweep records and run metadata are under `benchmarks/results/2026-12-28-full/`. The `plots/` subdirectory contains the PNG and PDF figures. The raw inputs and generated figures stay outside Git.
