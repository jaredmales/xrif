# XRIF follow-up work as of 2026-12-29

The [December 27 list](To-dos_as_of_2026-12-27.md) is complete. Prioritize single-worker RTC encoding. Track payload bytes, decode time and four-worker scaling separately. Keep the [December 28 measurements](2026-12-28-full-camera-benchmarks.md) at `9b2a154` as the baseline.

## Prepare while the reduction runs

- [x] **1. Prepare a repeatable Hybrid profile.** See the [profiler and first results](2026-12-29-hybrid-profile.md). The [first profile](2026-12-28-hybrid-throughput.md) attributed about 98% of time *inside the plane encoders* to seven zlib calls. Capture representative BITPACK planes from each camera. Record bytes saved per plane and separate zlib initialization, transfer and teardown. Within transfer, distinguish RLE scanning, Huffman coding, checksums and output work. Profile inflate separately. Account for prediction, packing, sampling, copies and serial compaction in the full pipeline. Keep profiling instrumentation out of published timings.
- [ ] **2. Check the Hybrid sampler against a full compression attempt.** Log literal decisions and actual recoverable bytes by plane, predictor and chunk size. On science the sampler discarded 978,454 bytes of potential savings on the EMA sign plane, reversing the comparison with MEAN-100. Try always attempting plane 0 as a control. Evaluate plane 4 independently. Include short, padded and spatially nonuniform inputs.
- [ ] **3. Test sign coding on the faint-star data.** Measure sign bias versus residual magnitude, inside and outside the pupils. Try a reversible sign remapping conditioned on magnitude in the benchmark. Count the complete payload and check zero and signed extremes. Use the [BITPACK figure](2026-12-28-bitpack-figure.md) to guide checks of planes 6–8. Keep this experiment separate from sampler changes.
- [ ] **4. Optimize the [leaky mean](2026-12-28-leaky-mean.md) in the benchmark.** First add runtime AVX2 selection with a portable fallback. Then fuse prediction with BITPACK in both directions. Require byte agreement with the staged 1/100 implementation across worker counts. Test 1/128 separately since it changes the predictor. Retain the 100-image seed so the comparison isolates update weight.

## Measure on an idle machine, on AC

- [ ] **5. Establish the Hybrid baseline and run the profile from item 1 first.** Interleave original and candidate builds on PWFS1, PWFS2 and science. Isolate sampler and scheduling changes. Start with one worker, then four. Investigate the conflicting science timings. Use the profile to choose between stream reuse, changes to the zlib work per plane and reducing copies. Recheck each candidate with uninstrumented builds.
- [ ] **6. Measure the recorder workload.** Sweep actual acquisition chunk sizes with persistent handles. Include reference overhead, padding, the 256 KiB plane threshold and the cost of restarting prediction. On the RTC, report median, high-percentile and worst observed encode latency against the recording deadline. Check decode throughput separately.
- [ ] **7. Decide whether EMA warrants library support.** Compare fixed MEAN-100, all-frame MEAN, staged EMA and optimized EMA. Check more long MagAO-X WFS recordings, independent SCExAO data and longer science sequences as available. Compare matched lengths, actual recorder chunks and shuffled controls. On science, separate the PSF and background contributions and track the full-frame gap to QT26. Require a repeatable benefit before changing the format, AUTO or defaults.
- [ ] **8. Refresh the report after selecting candidates.** Save verified trials and settings, regenerate the full camera plots relative to CFITSIO Rice, and retain the earlier archive. Keep QT26 process timings labeled separately. Check full Release tests, optional builds, sanitizers, coverage and old/new Hybrid cross-decoding before merging library changes.

## Separate follow-up

- [ ] Validate timestamp compression on real MagAO-X recorder records against raw bytes and PREVIOUS. The [10.4% result](2026-12-27-xrif-development.md#timestamp-records) used synthetic jitter. Plan the v1 writer and reader migration with v0 readback.
- [ ] Revisit floating-point transforms after the integer version is complete.

Leave the [moving mean and median](2026-12-29-moving-predictors.md) as benchmark controls. The exact moving mean lost to EMA on all three cubes. The median's PWFS2 gain alone does not justify a production implementation.
