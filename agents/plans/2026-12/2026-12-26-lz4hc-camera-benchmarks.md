# LZ4HC in the automatic BITPACK camera comparisons

## Scope

The runner already supports LZ4HC, but the automatic BITPACK figures omit it. Measure the size reduction and the encode and decode costs of level 9 LZ4HC against LZ4 at the same worker count. Keep stock Rice at 1× for each camera and operation. Leave the fixed PREVIOUS and PIXELL comparisons unchanged.

## Implementation

- Add LZ4HC immediately after LZ4 in the [automatic preset](../../../benchmarks/sweep.py). The `auto` and `cameras` suites now contain 39 and 195 cases respectively. The latter includes the same six extra automatic cases. The smoke and Rice suites are unchanged.
- Let the [converter](../../../benchmarks/plot.py) derive case counts from the expanded presets. Validate each requested setting, input fingerprint, selected predictor, worker count and payload as before. Missing cases should fail rather than produce incomplete plots. To regenerate a 33- or 189-case historical run, use the scripts at `794d2bc`.
- Load all 30 automatic cases by camera, codec and team size. Use separate linear time scales for encode and decode on each camera in the [timing table](https://github.com/jaredmales/xrif/blob/b376733/benchmarks/plots/bitpack_auto.png). The much longer LZ4HC encodes would otherwise obscure the decode bars.
- Use downward triangles for LZ4HC, filled for one worker and open for four. Keep a common logarithmic time scale across cameras for each of the [encode](https://github.com/jaredmales/xrif/blob/b376733/benchmarks/plots/bitpack_auto_rice_encode.png) and [decode](https://github.com/jaredmales/xrif/blob/b376733/benchmarks/plots/bitpack_auto_rice_decode.png) figures. Expand the upper bound to accommodate the slowest measurement. The original stock star and XRIF Rice diamonds are unchanged.

## Measurement protocol

Extend the [December 25 sweep](2026-12-25-benchmark-automation.md#camera-run) with six new cases on December 26. Use the same Release executable, LZ4 1.8.3, single switching handle, i9-12900HK on AC with the performance profile, passive OpenMP waiting, close binding and dynamic teams disabled. Pin one worker to CPU 2 and four workers to CPUs 2, 4, 6 and 8. Each case uses a full INT16 cube, a verified warm-up and six measured round trips. Encode includes automatic prediction. The encoder calls [LZ4_compress_HC](../../../src/xrif_compress_lz4hc.c) once per reordered buffer. The decoder uses the ordinary LZ4 path. Worker count affects the XRIF transforms.

The first PWFS1 trial overlapped high system load. The four-worker encode time fell from 591 ms to 348 ms over the trial. Repeat both worker counts after the large cubes and use the complete repeat for PWFS1. Keep all six samples in each reported median.

To rerun all 39 cases together from the repository root, use the [benchmark build and plot prerequisites](../../../benchmarks/README.md#automated-sweeps) and adjust the CPU IDs for the host.

```sh
OMP_WAIT_POLICY=PASSIVE python3 benchmarks/sweep.py --runner build-bench/benchmarks/xrif_benchmark \
    --suite auto --cpus 2,4,6,8 --require-ac --out benchmarks/results/auto-hc
python3 benchmarks/plot.py --run benchmarks/results/auto-hc --out benchmarks/results/auto-hc-plots
```

## Results

Median milliseconds from the [six individual samples per case](../../../benchmarks/plots/bitpack_auto.csv). The last column is the change in payload bytes relative to ordinary LZ4 on the same cube. Both worker counts gave the same payload size.

| Camera | Predictor | Encode 1 | Encode 4 | Decode 1 | Decode 4 | Payload bytes | vs. LZ4 |
|---|---|---:|---:|---:|---:|---:|---:|
| PWFS1 | PREVIOUS | 314.44 | 314.57 | 3.22 | 2.30 | 8,013,143 | −3.20% |
| PWFS2 | PIXELL | 23,724.62 | 23,820.98 | 294.50 | 146.83 | 426,039,125 | −4.49% |
| Science | PIXELL | 22,284.72 | 22,311.63 | 284.53 | 149.06 | 564,886,341 | −1.93% |

LZ4HC took 60–80 times as long to encode as ordinary LZ4 at matching worker counts. Four workers changed median encode time by less than 0.5% on every cube. They cut LZ4HC decode time by 29% on PWFS1 and about half on the larger cubes. Compared with LZ4 at matching worker counts, LZ4HC decode took 14–15% longer on PWFS1 and was within 6% on the larger cubes.

Compared with Zstd level −1, LZ4HC saved 1.79% on PWFS1 and 2.37% on PWFS2. It used 0.10% more space on science. Its main attraction here is a smaller PWFS payload with fast decoding when encode latency matters little. These timings come from separate sessions on one laptop. Small differences can reflect load and clock variation.

## Validation

- Checked the runner SHA-256, CPU, AC state, performance profile, OpenMP settings and affinity against the original runs. The first science invocation was interrupted and published no samples. After the system became idle, both worker counts completed separately. The PWFS1 repeat had an encode interquartile range of about 0.2% of the median at both worker counts.
- All 36 reported LZ4HC round trips and six warm-ups verified. Combined those samples with the original 198 measured round trips by matching dataset, backend, codec and worker count to the expanded preset. Checked the fingerprints, predictor, level, number of samples, positive times and observed workers. Recomputed all 60 automatic medians. The existing 24 automatic rows and nine Rice rows are unchanged.
- All three benchmark CTests passed. The automatic plots regenerated from the combined sweep and from the repository CSVs matched byte for byte as PNGs. Inspected the three figures and checked the LZ4HC labels and relative times. The data loader rejected a table missing the new cases.
