# A byte-compatible Rice experiment

Can we code the [same 16-bit stream](../../benchmarks/cfitsio/rice.md) faster on one core? The [optimized implementation](../../src/optimized_ricecomp.c) uses integer arithmetic and a 64-bit bit buffer. The reference remains the vendored CFITSIO 4.8.0 code used by `xrif_benchmark --backend rice`. The normal XRIF build never enters this directory.

See the [investigation and measurements](../../agents/plans/2026-12/2026-12-24-rice.md) and [paired timings](pairs.csv).

## Reproduce the comparison

From the repository root, use a C11 compiler. GCC and Clang use leading-zero builtins. CFITSIO is optional for generated inputs. Use a Release build for timing.

```sh
cmake -S experiments/rice -B build-rice -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_STANDARD=11 -DCMAKE_C_EXTENSIONS=OFF
cmake --build build-rice
(cd build-rice && ctest --output-on-failure)
build-rice/rice_compare noise-v1
```

The arguments are `ramp-v1`, `noise-v1` or a path to a [supported FITS cube](../../benchmarks/README.md#camera-inputs). Generated inputs use 120 × 120 × 512 samples and seed 7919. To require camera support, configure with `-DXRIF_BENCHMARK_CFITSIO=ON`. For example, on Linux with the local pwfs1 data and CPU 2 available, run

```sh
taskset -c 2 build-rice/rice_compare benchmarks/data/camwfs_20210924221723911938000.fits \
    > trial.csv 2> reference.csv
```

Check the exit status before reading either file. On success, stdout has the experimental rows in [benchmark CSV v1](../../benchmarks/README.md#measurement-and-csv-v1). Stderr has the paired reference durations in nanoseconds. On failure stderr holds diagnostics. Join the two outputs by `iteration` within the same invocation. Divide each reference duration by its paired trial duration, then take the median separately for encode and decode.

## What is measured

[The paired adapter](compare.c) reuses the benchmark loader, reference adapter, clock, input restoration and verification loop. Each invocation runs one warm-up pair and six measured pairs. The reference runs first on odd measured iterations. Both codecs use the same input and output addresses. The first decode must equal the input before the second encoder sees it. The runner checks the second decode against its original input. Each pair must also have the same stream length and identical compressed bytes. Copies, comparisons and output are outside the timers. The extra comparison buffer can bring memory use to roughly four times the raw image size.

[The compatibility check](check.c) exercises the documented byte example, block selector thresholds, long unary prefixes, truncated streams, signed extrema and lengths 1 through 1,024. It compares the streams and runs each decoder on the other encoder's bytes. The library and experiment share the 16-bit stream implementation with 32-pixel blocks. The experiment checks a single stream. The library wraps independent streams in a [chunk directory](../../doc/header-format.md#chunked-rice-payload).

## Chunk size experiment

[Measurements](chunks.csv) contain six encode and decode times per case in nanoseconds. The `indexed` rows use one stream and three external restart points. The `prototype` rows vary the independent chunk size with separate input and output buffers. The `xrif` rows time full XRIF operations including copies with compression on raw. See the [experiment and integration notes](../../agents/plans/2026-12/2026-12-25-chunked-rice.md) for conditions and reproduction instructions.
