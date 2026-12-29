# Hybrid throughput on the RTC

## Goal

Reduce single-worker time for MEAN-100 and BITPACK on 16-bit camera sequences. Keep method 140 readable by existing decoders, track payload changes and check four workers separately. The [original split](2026-12-25-hybrid-bitpack.md) assigns independent planes to an OpenMP team. zlib and Zstd each process one stream at a time per worker. Encode compacts the results serially. Decode reads the directory before distributing planes.

## Evidence and design

A temporary instrumented Release build of 9b2a154 measured per-thread CPU time around each plane call on the three [full camera cubes](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/agents/plans/2026-12/2026-12-28-full-camera-benchmarks.md). The seven zlib calls accounted for about 98% of the time inside the plane encoders. Plane 4 saved 0.16%, 0.53% and 0.22% of its stride on PWFS1, PWFS2 and science. The sign plane saved 0.08%, 3.10% and 1.44% respectively. A single global histogram missed local variation on science.

1. Share the [adaptive zlib byte sampler](../../../src/xrif_zlib_adaptive.c). Keep its 2% excess equal-pair threshold for adaptive blocks. For [Hybrid](../../../src/xrif_compress_hybrid.c), sample 4096 bytes in each of eight evenly spaced 32 KiB windows. Store the plane literally only if every sample has at most 18% more equal pairs than expected for uniform bytes and no sampled four-byte run. The initial 16% limit missed a noisy PWFS2 plane 4 window. The threshold is empirical and does not bound size changes on other inputs. Like existing literal planes, skipped planes have no checksum.
2. Preserve the full compression attempt for strides below 256 KiB and when padding exceeds 1/128 of a stride. Keep the original codec and literal fallback when any sample suggests useful compression. The stride still includes every padding byte.
3. Schedule planes 6, 7, 5 and 0 first in parallel so that a costly sign plane can start immediately. Keep the directory and payload in original plane order. Use the same encoder decisions at every worker count.
4. Check independent decoding, worker determinism, short and padded inputs and optional builds. Compare one and four workers against the unchanged runner on the same data, including prediction, reorder, assembly and decode. Treat times measured under competing load as exploratory.

## Payload and compatibility

The final Release runner verified each full cube with MEAN-100, BITPACK and Hybrid at one and four workers. Both counts produced the same payload lengths. The percentages below are increases relative to the previous Hybrid payload on the same cube. The XRIF header is excluded.

| Full cube | 9b2a154 bytes | Updated bytes | Increase | Additional literal planes |
| --- | ---: | ---: | ---: | --- |
| PWFS1 | 7,248,396 | 7,250,607 | 0.031% | 0, 4 |
| PWFS2 | 383,934,012 | 384,222,209 | 0.075% | 4 |
| Science | 508,770,264 | 508,918,931 | 0.029% | 4 |

A temporary C11 consumer encoded and decoded PWFS1 through the public API. The previous and updated shared libraries each decoded the other's serialized Hybrid stream exactly. The same input produced byte-identical adaptive zlib files with both libraries. The [wire format](../../../doc/header-format.md#hybrid-bitpack-payload), public API and dependencies are unchanged.

## Timing under load

Other work occupied about three quarters of the host. The initial paired full-cube sweep used one warm-up and three timed round trips with each build. All 36 measurements verified. The unchanged one-worker science encoder ranged from 3.37 to 6.35 seconds. No wall-time or parallel speedup estimate from that sweep is reliable.

For the final implementation, a temporary copy of the Release benchmark runner used CLOCK_THREAD_CPUTIME_ID in place of CLOCK_MONOTONIC. Run one worker on CPU 2 (performance core with a sibling) and separately on CPU 12 (efficiency core without a sibling) on the i9-12900HK. The timer excludes descheduling but remains sensitive to frequency changes, memory traffic and other work on the same physical core. Use the first 512 frames of each wavefront cube and the first 128 science frames. For each input and core run four baseline/candidate pairs, reversing the order each time, with two verified calls per invocation and no warm-up. Report the median of the four paired percentage changes in total CPU time. Negative values mean less CPU time.

| Input | CPU 2 encode | CPU 2 decode | CPU 12 encode | CPU 12 decode |
| --- | ---: | ---: | ---: | ---: |
| PWFS1, 512 frames | −24.6% | −23.6% | −26.7% | −19.1% |
| PWFS2, 512 frames | −11.3% | −15.3% | −14.0% | −9.4% |
| Science, 128 frames | +19.5% | +10.8% | −32.5% | −32.7% |

All 96 round trips verified. Every wavefront pair used less CPU time for both operations. For these shorter selections, PWFS2 grew from 6,535,212 to 6,542,503 bytes (+0.112%) and science grew from 127,825,451 to 127,982,624 bytes (+0.123%). The science results disagree across cores. A regression on the performance core remains possible. Repeat on an idle machine before drawing conclusions for science or multi-worker scaling. For deployment, measure worst-case latency on the RTC with its actual recorder chunk sizes. Short chunks with substantial padding retain the previous compression path.

## Checks

- Twelve focused Release tests passed, including Hybrid, adaptive zlib, codec failure paths, decode bounds, parallel packing, MEAN, configuration, capacities, CLI and sweep checks.
- The [Hybrid tests](../../../tests/xrif_test_hybrid.c) exercise a noisy plane, a late compressible region and substantial padding. They check byte-identical payloads at one, two and four workers and full reconstruction including padding.
- Hybrid, adaptive zlib and codec failure tests passed under ASan and UBSan with leak detection disabled, in a build without OpenMP and in a build without Zstd.
- clang-format 21 checked the changed regions. The full unrelated test suite and coverage target were not run.
