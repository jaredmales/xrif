# Bypassing low-byte compression in XRIF bytepack

## Question and plan

The [overhead measurement](2026-12-23-zstd-overhead.md) found that ordinary Zstandard emitted nearly all of the low-byte plane verbatim on the full camera cubes. Measure how much encoding time could be saved if XRIF skipped Zstandard's analysis of that plane. Include data movement, framing, decode time and payload cost.

1. Use a benchmark-only wrapper around the stock Zstandard call in the static XRIF library. Leave XRIF and Zstandard sources unchanged. Restrict the experiment to previous-frame differencing and 16-bit bytepack without a dictionary or checksum.
2. Compare normal compression with directly writing the entire low plane as standard raw blocks, compressing the high plane normally. Also try skipping only complete 128 KiB blocks so the remaining low bytes stay with the first high bytes. Emit a single Zstandard frame and verify the existing output capacity suffices.
3. Rotate execution order on one pinned core using the same buffers, warm up and measure paired XRIF encode, codec and decode times. Compare the complete benchmark cubes and smaller groups of camera images at the default Zstandard level. Check sensitivity to levels 1 and 3.
4. Confirm frame extent, declared size, byte-for-byte decoding with the existing reader and baseline payload sizes. Separate the time to write raw blocks from the time spent compressing the remainder. State the limits of this implementation and when bypassing could lose compression.

## Measurements

On the 120×120×512 camwfs cube, bypassing the **56 complete blocks** that Zstandard previously stored verbatim saved **0.75 ms (4.8%)** at level −1 and added one byte. Bypassing the **whole low plane** saved **0.78 ms (5.0%)** and removed 23 bytes. Most of the work at this level remains in compressing the high plane and performing the XRIF transforms.

Each row below bypasses the whole low plane, 7,372,800 bytes. The 56 complete blocks cover 7,340,032 bytes. The final 32,768 low bytes otherwise share a block with high bytes. Time columns are milliseconds per cube. Saved time and percentage are paired medians. Each baseline uses the same level and first-stage splitter setting as its bypass.

| Level | First splitter | Ordinary encode | Bypass encode | Saved | Time reduction | Ordinary decode | Bypass decode | Payload change |
|---:|---|---:|---:|---:|---:|---:|---:|---:|
| −1 | Auto | 15.55 | 14.77 | 0.78 | 5.0% | 9.35 | 9.21 | −23 B |
| 1 | Auto | 19.01 | 15.64 | 3.17 | 17.3% | 9.71 | 9.10 | +6,795 B |
| 3 | Auto | 22.52 | 15.81 | 6.74 | 29.7% | 9.78 | 8.88 | +14,764 B |
| 3 | Off | 17.97 | 14.73 | 3.26 | 18.0% | 9.04 | 8.59 | +5,258 B |

- At −1 the Zstandard call took 1.22 ms less. Writing the raw blocks and updating the header cost 0.47 ms. The overall reduction was 4.0–5.8% across the middle half of the paired runs. The gross difference includes changes to Zstandard's copy work, input size, match history and block boundaries. It cannot isolate analysis alone.
- Level 3 with the first splitter off and the whole plane bypassed used 8,279,332 bytes (56.15% of input), compared with 8,443,750 (57.26%) at ordinary −1. The separate runs suggest about 5% less encode time and 1.95% less space relative to ordinary −1. The gains overlap with turning off the splitter. The 29.7% and 18.0% figures use different baselines.
- For 512 separate camwfs records at −1, the total saving was 0.63 ms, about 1.23 µs per image. With 16 images per record, encoding was 3.0% quicker but decoding took 8.0% longer. In one full record each, aol0 saved 58.5 ms (8.9%) and camsci1 saved 70.5 ms (7.0%) at −1. Their payload changes were −562 B and 0 B. The large-cube results have fewer repetitions and more timing variation.
- Unconditional bypass can be expensive. In a separate control with all camwfs samples set to zero before encoding, the −1 payload grew from 471 to 7,373,218 bytes. A production experiment should test an opt-in setting or a cheap compressibility check on varied data, including quiet frames, and count its cost.

## Method and validation

[measure.c](../../../experiments/zstd-dictionaries/measure.c) uses [low_bytes.h](../../../experiments/zstd-dictionaries/low_bytes.h) only in this build. The linker wraps the XRIF call to `ZSTD_compress2`. The probe compresses the suffix into its final location, moves the frame header to the start, updates its content size and fills the gap with raw blocks. The suffix has no matches against the skipped bytes. There is one ordinary frame, one unchanged 56-byte XRIF header and no dictionary. The probe requires disjoint buffers, a large enough output allocation, sufficient block size and a content size field wide enough for the whole input. It rejects unsupported layouts and checksums. The control sets `ZSTD_c_blockSplitterLevel` to 1 in Zstandard 1.5.7, disabling the first splitter only.

The [runner](../../../experiments/zstd-dictionaries/run_low_bytes.py) used the [same recordings](2026-12-22-handle-benchmarks.md#method-and-validation) on CPU 4 with single-threaded handles at XRIF `ab96ba0`. Each configuration reused the same handles and buffers across modes. One warmup per mode preceded 24 timed rounds for camwfs and six for the larger cubes. Order rotated and reversed. The aligned mode was omitted when it duplicated another mode. Times cover the whole recording, summing calls across independent records. Encode and decode include the XRIF transforms. File I/O, setup, external buffer transfers, XRIF header checks and equality checks were outside those timers.

The [summary](../../../experiments/zstd-dictionaries/summarize_low_bytes.py) produces [low_bytes.csv](../../../experiments/zstd-dictionaries/low_bytes.csv). Payload excludes XRIF headers. The timing columns report medians, paired savings in milliseconds, and paired percentage changes at the 25th, 50th and 75th percentiles. Negative percentages indicate less time. Medians of paired differences can differ from differences of medians. The compression timer includes writing raw blocks. The Zstandard timer covers the underlying call alone.

All 86,735 records including warmups passed frame extent, declared size, dictionary ID, XRIF header and byte-for-byte XRIF round-trip checks. All 17 ordinary auto configurations reproduced the prior payload sizes. Separate captures of the plane bypass at −1 decoded with the standalone Zstandard 1.5.7 CLI to the exact reordered bytes for single images, the full cube and the zero control. Focused ASan and UBSan driver runs passed for 1, 16 and 512 images per record at −1 and 3. Linked libraries were uninstrumented and leak detection was disabled. The original dictionary driver still compiled with its normal shared linkage.

## Reproduction

Use the [Release XRIF build](2026-12-23-zstd-dictionaries.md#method-and-reproduction) and matching unmodified Zstandard 1.5.7 headers and static archive. Set `build` to the XRIF build directory and `zstd` to the Zstandard source directory. This experiment uses GNU linker wrapping on Linux.

```bash
out=$(mktemp -d)
exp=experiments/zstd-dictionaries
make -C "$zstd/lib" -j6 libzstd.a
cc -std=c11 -O3 -Wall -Wextra -Werror -DXRIF_LOW_BYTES -DZSTD_STATIC_LINKING_ONLY \
    -Isrc -I"$build/include/xrif" -I"$zstd/lib" "$exp/measure.c" "$build/src/libxrif.a" \
    -Wl,--wrap=ZSTD_compress2 "$zstd/lib/libzstd.a" -lcfitsio -fopenmp -lz -lm -o "$out/measure"
taskset -c 4 python3 "$exp/run_low_bytes.py" "$out/measure" benchmarks/data "$out/runs"
python3 "$exp/summarize_low_bytes.py" "$out/runs" > "$out/low_bytes.csv"
```

## Higher-level follow-up plan

Extend the full camwfs comparison through Zstandard level 22. Repeat level −1 and level 3 as references, and measure all positive levels for context. Compare ordinary encoding against bypassing the entire low plane, alternating the two modes after warmup. Omit the partial-plane variant for this sweep. Check automatic and disabled first-stage splitting, with fewer repetitions for the expensive levels. Keep all record validation and report paired time savings, absolute times and payload sizes. Check for levels that cost more time without reducing the file. Keep the changes confined to the experiment.

### Sweep method

The separate [level sweep](../../../experiments/zstd-dictionaries/levels.csv) uses the same FITS recording, CPU, single-threaded Release build and Zstandard 1.5.7 as above. Each run encodes all 14,745,600 bytes as one record. The new `plane` argument limits the benchmark to two modes and alternates which goes first. Each pair shares a level and first-stage splitter configuration. One warmup pair precedes 12 timed pairs through level 6, six pairs at levels 7–16 and four at levels 17–22. Times are medians. Treat small timing differences between separate runs cautiously, especially with four pairs.

- `ordinary` with `auto` is stock Zstandard. `plane` with `off` combines the bypass and disabling the first splitter. The chart compares these two. The CSV includes the two intermediate configurations, so `encode_pct` isolates the bypass under each splitter setting.
- `raw_pct` is payload divided by raw bytes, in percent. Smaller is better. The constant 56-byte XRIF header is excluded. `peak_cctx_bytes` is the largest reported `ZSTD_sizeof_CCtx` after an encode within the shared pair of modes, including warmup. It measures retained encoder context memory, excluding XRIF buffers and any transient allocations.
- To repeat the sweep with the benchmark build above, use a fresh output directory. The optional chart uses Matplotlib.

```bash
taskset -c 4 python3 "$exp/run_low_bytes.py" "$out/measure" benchmarks/data "$out/sweep" levels
python3 "$exp/summarize_low_bytes.py" "$out/sweep" levels > "$out/levels.csv"
python3 "$exp/plot_levels.py" "$out/levels.csv" "$out/levels.svg"
```

### Full-cube results

![Encode time, payload fraction and decode time across Zstandard levels](../../../experiments/zstd-dictionaries/levels.svg)

The combined configuration writes raw low bytes and turns off the first splitter. The last column isolates the paired encode time reduction from bypassing the low plane when the first splitter is already off. All times are milliseconds. The context size is in MiB. The [plot script](../../../experiments/zstd-dictionaries/plot_levels.py) reads the same CSV.

| Level | Stock encode | Combined encode | Stock decode | Combined decode | Stock bytes | Combined bytes | Context MiB | Bypass alone, splitter off |
|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| −1 | 15.33 | 14.37 | 9.31 | 9.08 | 8,443,750 | 8,443,727 | 0.52 | 5.5% |
| 1 | 17.43 | 14.32 | 9.24 | 8.98 | 8,280,405 | 8,287,200 | 0.56 | 17.4% |
| 2 | 18.12 | 15.35 | 9.78 | 9.44 | 8,292,864 | 8,299,659 | 0.74 | 15.5% |
| 3 | 22.00 | 15.12 | 9.62 | 9.04 | 8,264,568 | 8,279,332 | 1.24 | 17.3% |
| 4 | 23.10 | 15.48 | 9.84 | 9.00 | 8,265,240 | 8,280,086 | 2.49 | 17.0% |
| 5 | 47.59 | 39.96 | 9.42 | 8.31 | 8,229,242 | 8,236,037 | 2.99 | 8.4% |
| 6 | 68.41 | 63.32 | 7.33 | 6.77 | 8,164,909 | 8,171,704 | 2.99 | 6.0% |
| 7 | 82.49 | 76.91 | 6.95 | 6.43 | 8,149,474 | 8,156,269 | 5.49 | 5.2% |
| 8 | 106.67 | 99.86 | 6.77 | 6.25 | 8,132,190 | 8,138,985 | 5.49 | 3.7% |
| 9 | 107.10 | 99.85 | 6.80 | 6.32 | 8,132,398 | 8,139,193 | 10.49 | 4.3% |
| 10 | 155.04 | 147.88 | 6.45 | 5.96 | 8,119,923 | 8,126,718 | 20.49 | 3.3% |
| 11 | 225.38 | 216.73 | 6.11 | 5.66 | 8,107,623 | 8,114,418 | 20.49 | 2.5% |
| 12 | 225.95 | 217.52 | 6.16 | 5.80 | 8,107,623 | 8,114,418 | 40.49 | 2.8% |
| 13 | 358.31 | 301.75 | 6.01 | 5.51 | 8,105,705 | 8,112,500 | 32.49 | 15.2% |
| 14 | 659.92 | 518.85 | 5.56 | 4.95 | 8,052,710 | 8,059,505 | 48.49 | 10.0% |
| 15 | 905.85 | 843.64 | 5.30 | 4.78 | 8,037,344 | 8,044,138 | 64.49 | 3.5% |
| 16 | 1,738.69 | 1,323.25 | 4.72 | 4.20 | 7,997,971 | 8,000,012 | 32.64 | 27.3% |
| 17 | 2,236.16 | 1,635.04 | 4.94 | 4.53 | 7,984,723 | 7,988,469 | 48.64 | 24.4% |
| 18 | 2,775.90 | 2,290.70 | 5.85 | 4.40 | 7,969,794 | 7,983,988 | 49.25 | 18.3% |
| 19 | 3,732.17 | 3,029.93 | 6.08 | 4.65 | 7,935,112 | 7,968,915 | 81.25 | 17.2% |
| 20 | 3,566.82 | 2,853.42 | 5.52 | 4.30 | 7,935,111 | 7,968,915 | 161.25 | 14.5% |
| 21 | 3,273.96 | 2,927.91 | 5.56 | 4.27 | 7,936,235 | 7,968,728 | 193.25 | 13.3% |
| 22 | 3,562.40 | 3,091.47 | 5.31 | 4.27 | 7,932,141 | 7,965,811 | 257.25 | 9.1% |

### Interpretation and checks

- For low latency, levels 1 and 3 with the combined configuration took 14.32 and 15.12 ms respectively. Level 3 saved 7,868 bytes over level 1. Level 4 produced a slightly larger payload than level 3 and took longer.
- For repeated reads, moving from combined level 3 to combined level 6 saved 107,628 bytes (1.30%) and 2.27 ms per decode. The extra 48.20 ms of encoding pays back after roughly 22 decodes, using these medians and excluding I/O. The fastest measured decode was 4.16 ms at level 16 with the bypass and automatic first splitting. Small differences among the fastest decodes may reflect timing noise.
- The combined level 22 setting took 204 times the encode time of combined level 3 to save 3.79% of the payload. Stock level 22 gave the smallest payload at 7,932,141 bytes, only 2,971 bytes below stock level 19. At level 22 the bypass alone with automatic splitting saved 11.8% of encode time but added 33,670 bytes (0.42%). For this cube the two splitter settings gave identical payload lengths with the bypass at every level.
- The [frame inspector](2026-12-23-zstd-overhead.md#reproduction) independently reproduced all 23 stock payload sizes with the updated driver. Run it as `measure benchmarks/data/camwfs_*.fits 100 LEVEL 512 overhead` for each level. The initial consecutive raw blocks covered 7,340,032 bytes at −1, 4,456,448 at 1–17, 84,403 at 18 and 78,468 at 19–22. Raw blocks also occur later. For example, at 22 the whole frame still contained 6,301,437 raw or RLE data bytes. A shorter raw prefix alone does not measure the space saved.
- All 764 records including warmups passed the header, frame and lossless decode checks. The original three-mode invocation reproduced its previous −1 sizes, the earlier summary regenerated byte-for-byte, and the new driver rejected level 23. Both ordinary and wrapped drivers compiled as C11 with warnings as errors. The diagram and document links were checked. The experiment leaves library code unchanged.

## Deferred work on automatic passthrough

**Paused on 2026-12-23.** The probe forces each path to measure the tradeoff. XRIF has no automatic selector, and no selector timings or thresholds have been validated. The [investigation index](../../../experiments/zstd-dictionaries/README.md) links the reports, aggregate results and reproduction steps. Preserve the chart with the results and trim trailing whitespace in generated SVG paths for clean diffs.

The decision would come after previous-frame differencing and 16-bit bytepack, before compression overwrites the input. The goal is to avoid scanning noisy low bytes while retaining the large savings on compressible data. Use ordinary compression for unsupported layouts or when the detector would cost more than it could save. The all-zero control above shows why unconditional passthrough is unsuitable as a general default.

### Candidates to compare

1. **Trial compression.** Start with 16 disjoint 8 KiB windows distributed over the low plane. On the full camwfs cube this samples 128 KiB of 7,372,800 bytes (1.78%). Gather them into reusable scratch space and compress once with a separate, reusable fast Zstandard context. Compare the result to the size of the same sample stored as raw blocks with equivalent framing. Try passthrough when the trial saves less than 0.1%, 0.25%, 0.5% or 1%. These are candidate thresholds. Check how joining disjoint windows and testing at a different level affect the prediction.
2. **Byte histogram.** Estimate Shannon entropy from the same samples using 256 counts. Measure the cost and sampling bias. A repeated ramp through 0–255 has uniform frequencies yet compresses well, so include it as a failure case for this test.
3. **History across cubes.** Consider this only after measuring the per-cube tests. A stream with stable noise might need fewer full trials. Recheck periodically, retain a cheap per-cube guard for dropouts or abrupt changes, and reset history on stream or configuration changes.

### How to evaluate a selector

- Encode each input both ways offline at the requested level and splitter setting. Compare the selected size to the smaller payload and report the worst expansion in bytes and percent. Count missed speedups separately. Measure total encode time against ordinary XRIF, including sampling, scratch copies, trial compression and the decision itself. The initial target is under 100 µs for the decision on the full camwfs cube at level −1, where bypass saved about 780 µs. Reassess that budget for smaller records.
- Test the three recordings, independent nights and settings, dark or low-noise exposures, synthetic noise at several amplitudes, constants, repeating patterns, and mixtures of quiet and noisy regions. Include short records and changes confined to unsampled regions. Keep tuning and evaluation inputs separate.
- Require lossless round trips with the existing decoder for both choices. Check output capacity and frame header limits before bypassing. A production design would also need a fallback for unsupported content sizes, dictionaries, checksums and buffer layouts.
