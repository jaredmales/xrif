# XRIF Zstandard investigations

**Paused 2026-12-23 at XRIF `ab96ba0`.** These are standalone experiments. The production codec, public API, file format and build are unchanged. The most promising result for fast camera recording was to write noisy low bytes as raw blocks inside a single standard Zstandard frame. The remaining question is [how to decide when that is worthwhile](../../agents/plans/2026-12/2026-12-23-zstd-low-bytes.md#deferred-work-on-automatic-passthrough).

| Investigation and reproduction steps | Main finding | Data |
|---|---|---|
| [Saved dictionaries](../../agents/plans/2026-12/2026-12-23-zstd-dictionaries.md) | Ordinary frames store no trained dictionary. A prepared 32 KiB dictionary slowed single-image camwfs encoding by 14.7%. Two different dictionaries shared an ID and silently decoded the wrong pixels when swapped. | [Comparisons](results.csv) |
| [Entropy table reuse](../../agents/plans/2026-12/2026-12-23-zstd-entropy.md) | Repeating sequence tables cut single-image encode time by 8.2% with a modified encoder. On cubes, the first block splitter explained much of the apparent gain at level 3. | [Modes and controls](entropy.csv) |
| [Storage overhead](../../agents/plans/2026-12/2026-12-23-zstd-overhead.md) | The full camwfs record at level −1 used 3,509 bytes of explicit metadata (0.042%). The first 7,340,032 verbatim bytes were image data. | [Byte counts](overhead.csv) |
| [Low-byte passthrough](../../agents/plans/2026-12/2026-12-23-zstd-low-bytes.md) | Bypassing the entire low plane saved 5.0% of encode time at −1 on camwfs. The same choice expanded an all-zero cube from 471 to 7,373,218 payload bytes. | [Paired timings](low_bytes.csv) |
| [Compression levels](../../agents/plans/2026-12/2026-12-23-zstd-low-bytes.md#full-cube-results) | With passthrough and the first splitter off, level 6 used 1.3% less space and decoded about 25% faster than level 3, but took 4.2 times as long to encode. | [Sweep](levels.csv) · [Chart](levels.svg) |

## Reading the results

The dictionary and entropy studies compare held-out images. The overhead and passthrough studies use complete recordings. Compare timings within each run and check the number of images per record. Timings exclude file I/O. The default level **when selecting Zstandard** was −1. XRIF's default codec was LZ4.

Each report gives build and run commands for [measure.c](measure.c) and its Python scripts. The [input inventory](../../agents/plans/2026-12/2026-12-22-handle-benchmarks.md#method-and-validation) describes the local FITS files. The CSVs contain aggregates. Camera data, trained dictionaries, captured frames, raw timing logs and disposable builds stay outside version control. Apply [entropy.patch](entropy.patch) only to a disposable Zstandard 1.5.7 source tree for the entropy experiment.
