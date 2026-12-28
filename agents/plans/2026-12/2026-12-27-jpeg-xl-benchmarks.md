# Lossless JPEG XL effort 1 camera benchmark

## Question

How quickly can JPEG XL encode and decode our camera data at its throughput-oriented effort 1 setting? What fraction of the raw bytes does it retain? Use the JPEG XL lossless encoder. Classic lossless JPEG and JPEG-LS are separate codecs outside this comparison.

## Design

1. Add `XRIF_BENCHMARK_JXL=AUTO|ON|OFF` to the existing opt-in [benchmark build](../../../benchmarks/CMakeLists.txt). Probe the libjxl C API through pkg-config or the header and library paths. Keep the optional dependency private to the benchmark executable and its tests. The XRIF library, file format and other presets stay unchanged.
2. Add a [comparison adapter](../../../benchmarks/jxl_backend.c) selected by `--backend jxl`. Use the [libjxl encoder](https://libjxl.readthedocs.io/en/latest/api_encoder.html) with original profile, one 16-bit grayscale channel, explicit lossless mode and effort 1. Supply native-order unsigned samples with the same bits as the runner's INT16 pixels. No normalization, clipping, XRIF transforms, JPEG reconstruction or color conversion. This representation has a discontinuity at zero for signed data.
3. Preserve width and height. Encode depth × frames independent images to avoid predicting across frame boundaries or constructing an oversized image. Restrict each image to level 5 dimensions, at most 262,144 on each axis and 268,435,456 pixels. A worker owns its encoder and decoder. Use the same OpenMP team probe as XRIF, static scheduling across images and no nested codec pool. Reject requests for more workers than planes. A single image uses one worker.
4. Measure elapsed time for the entire selection in each direction. Include per-image resets, encoder settings, file headers, codec calls, decoder metadata, any necessary output growth and parallel loop overhead. Reuse buffers across iterations. Exclude initial allocations, input restoration, byte checks, summation and final cleanup. Sum complete JPEG XL files including headers. The caller already knows the image boundaries. No additional archive or file-system metadata is counted.
5. Invalidate the original pixels before decoding. Require the [decoder](https://libjxl.readthedocs.io/en/latest/api_decoder.html) to report a single complete grayscale image, matching dimensions, bit depth, buffer length, success and no unconsumed input. Compare every byte after each warm-up and measured round trip. Abort a failed case without publishing samples.
6. Use CSV v1 with timing mode `jxl_planes`, level 1, codec `jxl`, runtime library version and both XRIF transforms set to `none`. Add a separate 21-case `jxl` sweep and a [comparison figure](https://github.com/jaredmales/xrif/blob/b376733/benchmarks/plots/jxl.png) with [all samples](../../../benchmarks/plots/jxl.csv). Validate the camera fingerprints, workers, codec settings and lengths using the same scripts as the [other sweeps](2026-12-25-benchmark-automation.md).

## Conditions

Follow the [reproduction commands](../../../benchmarks/README.md#jpeg-xl-camera-comparison). Use the full PWFS1, PWFS2 and science cubes. At each camera measure stock Rice with one worker, then XRIF Rice, JPEG XL and XRIF LZ4 with automatic BITPACK at one and four workers. The random-access unit for JPEG XL is one image. Stock Rice uses one continuous stream, XRIF Rice uses independent 65,536-sample chunks, and LZ4 compresses the reordered cube. These differences affect both size and throughput.

Linux x86-64, Intel Core i9-12900HK on AC with the balanced profile. GCC 15.2 Release, OpenMP, libjxl 0.11.1, LZ4 1.8.3, vendored CFITSIO Rice 4.8.0. Base revision `02a21fc` with the new adapter. Use CPU 2 or CPUs 2, 4, 6 and 8, close binding and passive waiting. One warm-up and six measured iterations per case. Compare to stock Rice from the same sweep. Earlier performance-profile results are separate measurements.

## Results

Throughput is raw MiB divided by median elapsed seconds. Each pair lists one worker followed by four workers. Payload is the percentage of raw bytes retained. The final column gives the relative increase in bytes compared with stock Rice.

| Camera | JPEG XL encode (MiB/s) | JPEG XL decode (MiB/s) | JPEG XL payload | Stock Rice payload | Extra bytes vs stock |
|---|---:|---:|---:|---:|---:|
| PWFS1 | 166.7 / 532.2 | 141.1 / 447.6 | 61.98% | 54.86% | 12.98% |
| PWFS2 | 160.9 / 500.9 | 135.9 / 427.8 | 51.36% | 46.83% | 9.67% |
| Science | 514.8 / 1714.2 | 180.5 / 582.1 | 51.61% | 51.31% | 0.59% |

JPEG XL scaled by 3.11–3.33× for encode and 3.15–3.23× for decode going from one worker to four. It produced identical payload lengths across worker counts. On science data its single-worker encode took 55% of stock Rice time, while decode took 206%. On the two PWFS cubes, single-worker encode took 158–161% and decode took 249–254% of stock Rice time. XRIF Rice was faster in both directions at matched worker counts and produced smaller payloads on every cube.

The 120 × 120 PWFS planes require many more codec resets and headers per MiB than the 1024 × 1024 science planes. The data distributions also differ. A useful follow-up is to vary tile size on the same pixels to isolate per-image overhead. Another is to measure a reversible signed-to-unsigned bias on data crossing zero. Keep the independent-plane result as the baseline and count any additional transforms in the timing.

## Validation

- All 27 Release tests passed. The benchmark tests cover capability reporting, fixed settings, multiple planes, signed FITS samples, worker limits, buffer growth and failure paths. A separate four-plane FITS input containing every INT16 value round-tripped exactly at both worker counts with a 67,872-byte payload each.
- Confirmed default builds skip discovery, AUTO detects available headers or omits JPEG XL when absent, and ON rejects an incompatible library. All three benchmark tests passed in a minimal serial C11 build with JPEG XL disabled and in a serial JPEG XL build with AddressSanitizer, leak detection and UndefinedBehaviorSanitizer. The latter suppressed the existing alignment report in bundled FastLZ only.
- Verified 21 warm-ups and 126 measured round trips across all three cameras, including 36 timed JPEG XL samples. Checked input fingerprints, worker counts, payload sizes, medians and plotted throughput against the sample data. The plot converter rejected altered verification, effort, payload, fingerprint, worker, timing mode and codec fields. Regenerating the archive reproduced all 13 PNG files byte for byte.
