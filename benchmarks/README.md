# XRIF benchmarks

`xrif_benchmark` runs one case, verifies every round trip and writes one CSV row per measured iteration. It uses the public XRIF shared library. Bundled LZ4 is sufficient. The target is disabled by default and excluded from installation.

## Build and run

From the repository root with a single-configuration generator, run

```sh
cmake -S . -B build-bench -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DXRIF_BUILD_BENCHMARKS=ON
cmake --build build-bench --target xrif_benchmark
build-bench/benchmarks/xrif_benchmark --list
build-bench/benchmarks/xrif_benchmark
```

With CMake 3.12, create and enter `build-bench` first and configure with `cmake ..` and the same `-D` flags. With a multi-configuration generator, pass `--config Release` to the build and use the executable in the corresponding configuration directory.

| CMake option | Default | Purpose |
|---|---|---|
| `XRIF_BUILD_BENCHMARKS` | `OFF` | Set to `ON` to build the runner. |
| `XRIF_BENCHMARK_HYBRID_PROFILE` | `OFF` | Build the separate [Hybrid CPU profiler](#hybrid-cpu-profile) on Linux with zlib and Zstd. |
| `XRIF_PROFILE_ZLIB_ARCHIVE` | empty | Optional path to a matching static `libz.a` for GNU gprof sampling in the profiler on glibc. |
| `XRIF_ENABLE_XZ` | `AUTO` | Enable the XRIF XZ backend and `--codec xz` when liblzma is found. Use `ON` to require it or `OFF` to skip it. |
| `XRIF_BENCHMARK_CFITSIO` | `AUTO` | Enable FITS input when CFITSIO is found. Use `ON` to require it or `OFF` to skip discovery. Applies only to benchmarks. |
| `XRIF_BENCHMARK_RICE` | `ON` | Build the [vendored Rice codec](cfitsio/README.md). Set to `OFF` to omit the CFITSIO Rice reference. XRIF chunked Rice remains available. |
| `XRIF_BENCHMARK_JXL` | `AUTO` | Enable lossless JPEG XL when libjxl is detected. Use `ON` to require the encoder and decoder or `OFF` to skip discovery. |
| `XRIF_BENCHMARK_BLOSC2` | `AUTO` | Enable Blosc2 when its C context API is found. Use `ON` to require it or `OFF` to skip discovery. The comparison requires Zstd support in Blosc2. |

The default case uses the small, uneven cube from the [parallel packing regression](../agents/plans/2026-12/2026-12-23-parallel-packing.md). It checks the pipeline quickly. Use larger inputs to compare throughput. To compare a single worker with four OpenMP workers, keep every other option fixed.

```sh
build-bench/benchmarks/xrif_benchmark --width 120 --height 120 --frames 512 \
    --codec lz4 --difference previous --reorder renibble --workers 1 > serial.csv
build-bench/benchmarks/xrif_benchmark --width 120 --height 120 --frames 512 \
    --codec lz4 --difference previous --reorder renibble --workers 4 > parallel.csv
```

For a serial control with transforms disabled, run

```sh
build-bench/benchmarks/xrif_benchmark --pattern noise-v1 --difference none --reorder none
```

This control still includes XRIF's public API and buffer copies.

## Automated sweeps

[Run a matrix](sweep.py) with Python 3.9 or newer and the standard library. Run from the repository root. Each command creates a new output directory. A failed case stops the sweep without publishing partial results.

```sh
runner=build-bench/benchmarks/xrif_benchmark
python3 benchmarks/sweep.py --runner "$runner" --out benchmarks/results/smoke
python3 benchmarks/sweep.py --runner "$runner" --against build-base/benchmarks/xrif_benchmark \
    --matrix cases.json --out benchmarks/results/paired
OMP_WAIT_POLICY=PASSIVE python3 benchmarks/sweep.py --runner "$runner" --suite auto \
    --cpus 2,4,6,8 --require-ac --out benchmarks/results/auto
python3 benchmarks/plot.py --run benchmarks/results/auto --out benchmarks/results/auto-plots
python3 benchmarks/plot.py --out benchmarks/results/stored-plots
```

| Suite | Cases per build | Inputs and methods |
|---|---:|---|
| `smoke` (default) | 20 | Two small synthetic patterns, MEAN-100 with three packing methods and LZ4, LZ4HC and FastLZ, plus XRIF Rice. Serial only. |
| `rice` | 9 | Three full camera cubes, one-worker CFITSIO Rice and one- and four-worker XRIF Rice. |
| `jxl` | 21 | Rice suite plus JPEG XL lossless effort 1 and automatic BITPACK with LZ4 at both worker counts. Requires libjxl. |
| `mean` | 36 | PREVIOUS, PIXELL and full MEAN (`mean-0`) with BITPACK, LZ4 and Zstd at one and four workers. |
| `mean-optimization` | 72 | Mean suite plus the staged, fused and immediately packed tiled implementations at the same codec and worker settings. |
| `auto` | 39 | Rice suite plus automatic BITPACK with LZ4, LZ4HC, Zstd, adaptive zlib and hybrid at both worker counts. |
| `bitpack` | 69 | Auto suite plus BITPACK with the 100-frame sampled mean for LZ4, Zstd, adaptive zlib and hybrid, and lossless JPEG XL effort 1. Requires libjxl. |
| `cameras` | 195 | Auto suite plus PREVIOUS and PIXELL with three packing methods, LZ4, Zstd, zlib and adaptive zlib at both worker counts, and four shared serial controls per cube. |

Camera suites use the [three local files](../agents/plans/2026-12/2026-12-25-bitpack-auto-benchmarks.md#method) in `benchmarks/data`. Use `--data DIR` to change the directory. They require CFITSIO and OpenMP. Both mean suites require Zstd. The optimization suite requires a little-endian host and two XRIF handle slots. The other camera suites require CFITSIO Rice. The auto, bitpack and cameras suites also require zlib and Zstd. Check availability with `"$runner" --list`. No suite downloads data.

For a custom matrix, save a file such as `cases.json`. Each input runs every case group. Within a group, the script takes every combination of values. Unspecified fields follow the runner defaults. Input fields use the CLI option names without leading dashes. A `file` selects FITS, with paths relative to the current directory. Specify comparison backends in their own groups with just `backend` and optionally `workers`. CFITSIO Rice and Blosc2 require one worker. JPEG XL supports multiple workers across independent planes.

```json
{
  "inputs": {"noise": {"pattern": "noise-v1", "width": 120, "height": 120, "frames": 10}},
  "cases": [
    {"codec": ["lz4", "zstd"], "difference": "auto", "reorder": "bitpack", "workers": [1, 4]},
    {"codec": "rice", "workers": [1, 4]},
    {"backend": "rice"}
  ]
}
```

Add `"handles": ["single", "persistent"]` to an XRIF group to measure both modes. The default uses a single handle. Persistent mode requires at least two handle slots. One encoder and one decoder retain their own codec state. They use the same pixel and scratch buffers sequentially. The runner passes the compressed length and selected predictor to the decoder outside the timers.

| Option | Behavior |
|---|---|
| `--against PATH` | Compare the runner with a separately built baseline. Alternate which build runs first on successive cases. Both must support the requested cases and CSV v1. |
| `--cpus LIST` | On Linux, pin a case with N workers to the first N CPUs in this ordered list with `taskset`, explicit OpenMP places and close binding. Choose available CPUs on your host. |
| `--require-ac` | Require a Linux mains supply reporting online. The script samples power and platform profile around cases and every three seconds during long runs. A detected change stops the sweep. |
| `--warmup N` | Verified warm-ups per case, default 1. |
| `--repeat N` | Measured round trips per case, default 6. |

The script checks settings, input identity, effective worker counts, iteration numbers, positive durations and verification. Worker counts and handle modes for a given build and method must agree on predictor and payload size. Paired builds must agree on input, settings, timing mode and reported codec version. Compare like build configurations and inspect the runtime libraries, especially Zstd with Blosc2.

| Output | Contents |
|---|---|
| `samples.csv` | Every CSV v1 row with dataset, case number and build label prepended. |
| `summary.csv` | Payload fraction, median nanoseconds, inclusive interquartile range and raw MiB/s at the median for encode, decode and paired round trip. One sample has zero reported spread. |
| `comparison.csv` | With `--against`, candidate median time divided by baseline median time and percentage change in bytes relative to baseline. |
| `run.json` | Matrix, commands, timestamps, platform, CPU, affinity, power, OpenMP environment, capabilities and binary hashes. Includes Linux shared library paths and hashes when available through `ldd`, plus compiler and CMake metadata when available beside the binary. Configure with `-DCMAKE_EXPORT_COMPILE_COMMANDS=ON` for exact compilation commands on supported generators. |

[Render figures](plot.py) with Matplotlib and the non-interactive Agg backend. The renderer writes PNG and PDF files to a new directory. Only the source CSVs and plotting code are tracked. Without `--run`, the script uses the checked-in CSVs. With `--run`, it accepts the complete little-endian camera presets at one warm-up and six repeats, checks the raw samples and recomputes medians. Use `--build baseline` for the other build of a pair. The rice suite produces only `rice.csv`. The mean suite generates `mean.csv` and a timing and size comparison. The mean-optimization suite adds `mean_optimization.csv` and a relative timing figure. The jxl suite produces a separate comparison CSV and figure with its own Rice timings. The auto suite adds three figures. The bitpack suite expands those figures with sampled MEAN and JPEG XL and keeps its Rice controls in the same CSV. The cameras suite also generates the six fixed-predictor and two adaptive zlib figures. The separate plane experiment is available only from the checked-in data.

## Camera inputs

Check that `--list` shows `inputs=synthetic,fits`. Supply a local FITS path explicitly. For example, to run the full pwfs1 cube and then just frames 32 through 95, use

```sh
cube=benchmarks/data/camwfs_20210924221723911938000.fits
build-bench/benchmarks/xrif_benchmark --input fits --file "$cube" --codec lz4 --reorder bytepack
build-bench/benchmarks/xrif_benchmark --input fits --file "$cube" --first-frame 32 --frames 64
```

The primary image must have three axes (width, height, frames), `BITPIX=16`, `BSCALE=1` and `BZERO=0` or `32768`. Missing scaling keywords use the FITS defaults of 1 and 0 respectively. XRIF depth is one. The runner reads physical values in file order and rejects undefined pixels or values outside −32768 through 32767 in the selection. Omit `--frames` to read from the first selected frame to the end. A range extending past the last frame fails. Generator options apply only to synthetic inputs.

The [original camera cases](../agents/plans/2026-12/2026-12-23-benchmark-framework.md) use the full local cubes. The files are not distributed with XRIF. Run one combination per invocation. For each codec on pwfs1 and pwfs2, the control uses `--difference none --reorder none --workers 1`. Packed cases use `--difference previous`.

| Cube | XRIF codecs | Packed cases | Total including controls |
|---|---|---|---|
| pwfs1, 120 × 120 × 512 | LZ4, Zstd, zlib | Bytepack, renibble and bitpack with one and four workers | 21 |
| pwfs2, 120 × 120 × 30,000 | LZ4, Zstd, zlib | Bytepack, renibble and bitpack with one worker | 12 |
| Science, 1024 × 1024 × 512 | LZ4, zlib | LZ4 renibble with four workers and zlib bitpack with one worker, no controls | 2 |

## Choosing a predictor

Use the same input, codec, reorder method and worker count when comparing spatial and temporal prediction. For example, to reproduce the [predictor comparison](../agents/plans/2026-12/2026-12-25-pixell-auto.md) on PWFS2 with Zstd enabled, run

```sh
cube=benchmarks/data/aol0_wfsim.11_20_27.099960459.fits
for method in previous pixell auto
do
    build-bench/benchmarks/xrif_benchmark --input fits --file "$cube" --codec zstd \
        --difference "$method" --reorder bitpack --workers 1 --warmup 1 --repeat 3 > "pwfs2-$method.csv"
done
```

`previous` uses spatial prediction on the first frame and temporal prediction thereafter. `pixell` predicts from the left, from above at row starts and from zero at each image origin. `auto` calls `xrif_encode_auto()` on every iteration, including selection in the encode time. For BITPACK cubes with at least 16 frames and enough reference storage, AUTO compares PREVIOUS, PIXELL and MEAN at eight times across the series. Otherwise it compares the two original predictors on up to four frames after the first. This estimate can miss the smallest payload, especially when the scene changes. The CSV records `auto-previous`, `auto-pixell` or `auto-mean`. XRIF headers store the concrete predictor.

<a id="experimental-mean-image"></a>

Use `--difference paeth` for two-dimensional Paeth prediction or `--difference mean-paeth` to apply it only to the MEAN-100 reference. Both use the [integer Paeth rule](../doc/header-format.md#paeth-prediction). Specify `--reorder bitpack` for direct comparisons with PIXELL and MEAN.

### Mean image

The runner and sweep default to `--difference mean`, the native XRIF predictor with a 100-frame limit, except for Rice and external backends. Specify `mean-N` to change the limit, for example `mean-17` or `mean-0` for the full stack. Shorter stacks use every frame. A single image uses PIXELL and reports `pixell`. The runner defaults to BITPACK for all MEAN modes. To match the library defaults exactly, use `--reorder bytepack`.

Each sampled index is the center of an equal time interval over the selected range. XRIF computes the mean per pixel and depth plane, rounding ties away from zero. It encodes every frame relative to this image modulo 65536, appends the PIXELL-differenced reference and compresses the sequence as one stream. Sampling, prediction, reference storage, packing and compression are included in the measurements. The decoded reference suffices for exact reconstruction. The original dimensions and byte count exclude the extra frame. Native MEAN needs one handle in single mode or two in persistent mode.

See the [sampling experiment](../agents/plans/2026-12/2026-12-27-sampled-mean.md), [individual timings](../experiments/mean/sampled.csv) and [native implementation and crossover results](../agents/plans/2026-12/2026-12-27-native-mean.md).

The runner exposes four implementations of the full mean predictor. The comparison uses BITPACK for all four. The implementation comparison (`mean_interleaved.png`) shows elapsed time relative to the original staged implementation at matching worker counts. The [measurements](plots/mean_interleaved.csv) include 12 interleaved rounds per case on the frame ranges shown.

| `--difference` | Mean calculation | Residual processing |
|---|---|---|
| `mean-staged` | 64-bit sums | Separate subtraction and addition passes around the normal XRIF pipeline. |
| `mean-fused` | 64-bit sums | Subtract while packing and add while unpacking. |
| `mean-tiled` | SIMD where available | Pack each spatial tile across all frames immediately after computing its mean. |
| `mean-0` | SIMD where available | Native full reference in tiles, then frame-order packing. The archived comparison calls this `mean`. |

The last three implementations share the fused decoder. It unpacks the final reference first, reverses PIXELL and reconstructs the original frames independently. The two optimized mean calculations use 4,096-pixel tiles of signed 32-bit sums through 65,536 frames, widening before rounding. Longer sequences use 2,048-pixel tiles of signed 64-bit sums. Scalar accumulation is available without AVX2.

The fast paths require little-endian frames with a multiple of eight samples across all depth planes so each frame starts on a byte boundary in every bit plane. On other inputs native MEAN separates differencing from reordering. The three experimental controls require an extra handle for the reference. Explicit `mean-fused` and `mean-tiled` requests fail on those inputs. Use `--suite mean-optimization` in place of `--suite mean` below to generate both comparisons on full cubes with six consecutive measurements per case. The separate interleaved figure is available from the archive. See the [optimization notes](../agents/plans/2026-12/2026-12-27-mean-bitpack-optimization.md) for the timing boundaries and choice of default.

The original full-cube figure (`mean.png`) and [individual runs](plots/mean.csv) predate these optimizations. Their `mean` rows correspond to today’s `mean-staged`. The [experiment notes](../agents/plans/2026-12/2026-12-27-mean-prediction.md) cover residual entropy, the cost of computing and storing the mean, and the crossover on short sequences.

```sh
runner=build-bench/benchmarks/xrif_benchmark
"$runner" --difference mean --codec lz4 --width 120 --height 120 --frames 512 --workers 4
"$runner" --difference mean-0 --codec lz4 --width 120 --height 120 --frames 512 --workers 4
OMP_WAIT_POLICY=PASSIVE python3 benchmarks/sweep.py --runner "$runner" --suite mean \
    --cpus 2,4,6,8 --require-ac --out benchmarks/results/mean
python3 benchmarks/plot.py --run benchmarks/results/mean --out benchmarks/results/mean-plots
```

### Exponential moving average

Use `--difference mean-ema --reorder bitpack` to test a [leaky mean](../agents/plans/2026-12/2026-12-28-leaky-mean.md) on signed 16-bit cubes. This benchmark-only predictor stores one PIXELL-differenced reference. It averages the first 100 frames and predicts them with that fixed seed. Starting with frame 101, it predicts each image from the current state, then moves the state 1% toward the observed image. The decoder uses the reconstructed image for the same update. The state keeps 15 fractional bits. A cube of 2–100 frames uses the full mean. One image uses PIXELL.

Each worker processes a spatial tile in time order. Measured times include the separate prediction pass. The experiment needs an extra XRIF handle for the reference and the benchmark inverse to recover the pixels. It leaves the library and AUTO selection unchanged.

### Moving average and median

Use `--difference mean-moving` or `--difference median-moving` with `--reorder bitpack` to test a 100-frame trailing window on signed 16-bit cubes. Both store one PIXELL-differenced reference computed from the first 100 images and use it to predict those images. From frame 101 onward, the predictor uses exactly the preceding 100 images. The median averages the two central samples for even counts. Both predictors round ties away from zero.

For 2–100 images the reference uses the whole cube. One image uses PIXELL. Like `mean-ema`, these benchmark controls include the prediction pass in the timings and require the benchmark inverse. See the [camera comparison and validation](../agents/plans/2026-12/2026-12-29-moving-predictors.md).

## Adaptive zlib compression

Use `--codec zlib-adaptive` to enable `xrif_set_zlib_adaptive(handle, 1)`. The default `--codec zlib` case keeps ordinary compression. Both use level 6 and the RLE strategy. The CSV codec name distinguishes the two requests. They use the same zlib header identifier and decoder.

The adaptive encoder samples 256 KiB blocks of the reordered bytes. It stores blocks that look like noise and applies RLE to the rest. With multiple workers, XRIF compresses independent blocks in parallel and assembles a single zlib stream. Reordered inputs smaller than 256 KiB still use the ordinary encoder. See the [implementation and measurements](../agents/plans/2026-12/2026-12-25-adaptive-zlib.md).

Compare the same PWFS2 range, predictor and worker count in a build with FITS input, zlib and OpenMP enabled.

```sh
cube=benchmarks/data/aol0_wfsim.11_20_27.099960459.fits
for codec in zlib zlib-adaptive
do
    build-bench/benchmarks/xrif_benchmark --input fits --file "$cube" --first-frame 1024 --frames 1024 \
        --codec "$codec" --difference pixell --reorder bitpack --workers 4 --warmup 1 --repeat 3 > "pwfs2-$codec.csv"
done
```

## Chunked Rice compression

Use `--codec rice` for [XRIF method 150](../doc/header-format.md#chunked-rice-payload). Both transforms default to `none` for this codec. The encoder predicts adjacent pixels within each 65,536-sample chunk. The payload includes a four-byte length per chunk. The runner times the public XRIF calls with compression on raw, including compaction and the copy back to raw pixels during decode. The CSV reports `xrif-rice-150` as the codec version.

```sh
build-bench/benchmarks/xrif_benchmark --input fits --file "$cube" --codec rice --workers 4 --warmup 1 --repeat 6
build-bench/benchmarks/xrif_benchmark --input fits --file "$cube" --backend rice --warmup 1 --repeat 6
```

The second invocation measures the independent single-worker CFITSIO Rice reference. See the [chunk-size comparison](../agents/plans/2026-12/2026-12-25-chunked-rice.md) and [individual measurements](../experiments/rice/chunks.csv).

## Hybrid BITPACK compression

Use `--codec hybrid --reorder bitpack` with both zlib and Zstd enabled. This opt-in [XRIF method](../doc/header-format.md#hybrid-bitpack-payload) uses zlib on planes 0 and 4–9, stores planes 1–3 literally and uses Zstd on planes 10–15. A plane that fails to shrink stays literal. For large planes with little padding, Hybrid [samples eight regions](../agents/plans/2026-12/2026-12-28-hybrid-throughput.md) and skips zlib when all eight look noisy. This can increase payload size slightly.

With multiple workers, OpenMP distributes independent planes for both encoding and decoding. Each zlib or Zstd call uses one worker. The encoder assembles the results in plane order.

```sh
build-bench/benchmarks/xrif_benchmark --input fits --file benchmarks/data/aol0_wfsim.11_20_27.099960459.fits \
    --codec hybrid --difference pixell --reorder bitpack --workers 4 --warmup 1 --repeat 6
```

Payload bytes include the 128-byte directory. The CSV `codec_version` field identifies both libraries. The single-codec level and strategy fields are empty. See the [implementation and measurements](../agents/plans/2026-12/2026-12-25-hybrid-bitpack.md).

### Hybrid CPU profile

Use this single-worker diagnostic to locate expensive planes. The normal runner and installed libraries have no profiling hooks at runtime. Keep using `xrif_benchmark` for elapsed-time comparisons.

```sh
cmake -S . -B build-profile -DCMAKE_BUILD_TYPE=Release -DXRIF_BUILD_BENCHMARKS=ON \
    -DXRIF_BENCHMARK_HYBRID_PROFILE=ON -DXRIF_BENCHMARK_CFITSIO=ON
cmake --build build-profile --target xrif_hybrid_profile
profile=$PWD/build-profile/benchmarks/xrif_hybrid_profile
cube=$PWD/benchmarks/data/aol0_wfsim.11_20_27.099960459.fits
out=$(mktemp -d)
"$profile" --input fits --file "$cube" --difference mean-100 --warmup 1 --repeat 3 > "$out/planes.csv"
```

The profiler accepts the runner's synthetic and FITS inputs, predictor and handle options. Each verified iteration emits 16 plane rows plus `assembly` and `other` per direction. Sum `cpu_ns` across those 18 rows for total thread CPU time. Assembly covers ordered compaction and copies of the prefix and tail. Other includes prediction, BITPACK, validation and remaining overhead. The sampler, zlib initialization, bounded transfer (including reset) and teardown columns are **subsets** of each plane time. Literal planes have zero saved bytes. A zlib attempt with zero savings still incurs encode work. The corresponding decode copies literal bytes.

Set `XRIF_PROFILE_CAPTURE` to a new file path to save the first warm-up's 16 consecutive uncompressed planes. Each occupies `stride_bytes` including its padding. The capture excludes any verbatim prefix and trailing bytes outside the planes. Allow roughly one raw cube of disk space. Keep these data local.

For function samples, add `-DXRIF_PROFILE_ZLIB_ARCHIVE="$(cc -print-file-name=libz.a)"` to the configuration above on Linux with glibc and GNU gprof. Rebuild the profiler. Run each direction in a separate directory because the profiling runtime writes `gmon.out` in the current directory.

```sh
for direction in encode decode
do
    mkdir "$out/$direction"
    (
        cd "$out/$direction" || exit 1
        XRIF_PROFILE_SAMPLE="$direction" "$profile" --input fits --file "$cube" \
            --difference mean-100 --warmup 1 --repeat 1 > planes.csv &&
        gprof -bp "$profile" gmon.out > functions.txt
    )
done
```

The sampling window covers the selected Hybrid direction, including warm-ups. The flat profile sees code linked into the executable. Shared-library work such as libc copies and dynamic Zstd calls can be absent. Use the CSV for whole-pipeline fractions. See the [profile results and limitations](../agents/plans/2026-12/2026-12-29-hybrid-profile.md).

## Lossless JPEG XL

Use `--backend jxl` to measure **JPEG XL lossless effort 1** with the [libjxl C encoder](https://libjxl.readthedocs.io/en/latest/api_encoder.html) and [decoder](https://libjxl.readthedocs.io/en/latest/api_decoder.html). This is a standalone comparison. It does not add a compression method to the XRIF file format. Install the libjxl development headers and library before configuring. For example, from the repository root, run

```sh
cmake -S . -B build-jxl -DCMAKE_BUILD_TYPE=Release -DXRIF_BUILD_BENCHMARKS=ON -DXRIF_BENCHMARK_JXL=ON
cmake --build build-jxl --target xrif_benchmark
runner=build-jxl/benchmarks/xrif_benchmark
"$runner" --list
"$runner" --backend jxl --width 120 --height 120 --frames 512 --pattern noise-v1 --repeat 6
```

Each width × height plane is one independent grayscale image. A selection with depth D and F frames produces D × F images in memory. The encoder reads the native 16-bit patterns as unsigned grayscale, so negative INT16 samples retain their exact bits without shifting or clipping. It explicitly enables lossless mode, preserves the original profile and sets effort 1. The CSV records `backend=jxl`, `codec=jxl`, `level=1` and `timing_mode=jxl_planes`. The two XRIF transform fields are `none`. JPEG XL supplies its own prediction.

Workers process different planes. Each owns a serial libjxl encoder and decoder. Multiple workers require OpenMP and at least one plane per worker. The timers cover all planes, including per-image state reset, configuration, headers, output growth when needed and worker dispatch. The runner creates contexts and allocates initial buffers before timing. It counts all JPEG XL bytes including each image header, excluding filesystem overhead and in-memory pointers. The decoder must return the expected geometry, grayscale depth, output size and a complete image for each plane. The common runner compares all decoded bytes.

### JPEG XL camera comparison

The figure (`jxl.png`) and [measurements](plots/jxl.csv) include JPEG XL e1, XRIF Rice and XRIF LZ4 with automatic BITPACK at one and four workers. The star is single-worker CFITSIO Rice. The horizontal axes show median **elapsed time divided by the matching CFITSIO Rice median** for that camera and operation. Smaller payloads appear lower. The table gives throughput in raw MiB/s. See the [measurement notes](../agents/plans/2026-12/2026-12-27-jpeg-xl-benchmarks.md) for the comparison and limitations.

With FITS input, the vendored CFITSIO Rice codec, OpenMP and the three local camera cubes available, run the following commands. Choose CPU IDs appropriate for your host. Omit the Linux affinity and mains checks on hosts without those facilities.

```sh
OMP_WAIT_POLICY=PASSIVE python3 benchmarks/sweep.py --suite jxl --runner "$runner" \
    --cpus 2,4,6,8 --require-ac --out benchmarks/results/jxl
python3 benchmarks/plot.py --run benchmarks/results/jxl --out benchmarks/results/jxl-plots
```

## Rice and Blosc2 comparisons

Run the two historical pwfs1 comparisons with the same cube and frame range as XRIF. Check `backends` in `--list` for availability. Both comparisons also accept synthetic inputs without CFITSIO. Blosc2 uses its own Zstd support independently of XRIF's codec selection.

```sh
cube=benchmarks/data/camwfs_20210924221723911938000.fits
build-bench/benchmarks/xrif_benchmark --backend rice --input fits --file "$cube"
build-bench/benchmarks/xrif_benchmark --backend blosc2 --input fits --file "$cube"
```

Both comparisons use one worker and fixed settings. Omit `--codec`, `--difference`, `--reorder` and `--handles`. A disabled backend or an incompatible option fails the case.

| Backend | Timing mode | Settings and payload accounting |
|---|---|---|
| `xrif` | `single_handle_switch` | One handle switches direction between public calls. The payload excludes the XRIF header and uses the raw buffer for compressed output. |
| `xrif` | `persistent_handles` | Separate encoder and decoder handles keep their direction and share storage. Payload accounting is identical to single-handle mode. |
| `jxl` | `jxl_planes` | One complete lossless JPEG XL grayscale image per plane, effort 1. Payload is the sum of all file lengths. |
| `rice` | `rice_stream` | Vendored CFITSIO 4.8.0 Rice coding with adjacent-pixel differencing and blocks of 32 samples. One stream spans the selection, including its initial pixel, block selectors and final padding bits. |
| `blosc2` | `blosc2_context` | One reusable encoder and decoder pair. Zstd level 9, byte shuffle, two-byte elements and automatic block size. The payload includes the complete Blosc2 chunk and its header. The CSV reports the Blosc2 version. |

## Camera comparison plots

Legends, table rows and payload bars use a common order. Each chart skips absent codecs. CFITSIO Rice, JPEG XL, QT26, JPEG-LS, JPEG 2000 and bzip2 come first. XRIF follows in the order Rice, LZ4, LZ4HC, Zstd, zlib, adaptive zlib, hybrid and XZ. Within a codec, AUTO precedes MEAN-100 and the one-worker value precedes the four-worker value. This display order is independent of the sweep schedule and CSV row order.

### Automatic prediction with BITPACK

The BITPACK timing comparison (`bitpack_auto.png`) shows median encode and decode times and payload size on each full camera cube with one and four workers. The five AUTO rows use `xrif_encode_auto()` with LZ4, LZ4HC (level 9), Zstd, adaptive zlib and hybrid. Each row identifies the selected predictor. Each camera has separate linear scales for encode and decode.

The four **MEAN 100** rows use [sampled mean prediction](#mean-image) with LZ4, Zstd, adaptive zlib (zlib-A) and hybrid. Computing the reference and encoding it with PIXELL count toward encode time. The payload includes the reference. **JPEG XL e1** compresses each original image independently at lossless effort 1 without XRIF prediction or packing.

The [combined CSV](plots/bitpack_auto.csv) includes all six encode and decode samples in nanoseconds and the medians for each of 69 cases. It preserves the [original two-way AUTO baseline](../agents/plans/2026-12/2026-12-27-bitpack-comparison.md) alongside the [sampled results](../agents/plans/2026-12/2026-12-27-native-mean.md). These timings predate the native integration. Fresh sweeps use three-way AUTO, which can select the same predictor as the explicit MEAN rows. To run the current comparison from the repository root, use

```sh
OMP_WAIT_POLICY=PASSIVE python3 benchmarks/sweep.py --runner build-bench/benchmarks/xrif_benchmark \
    --suite bitpack --cpus 2,4,6,8 --require-ac --out benchmarks/results/bitpack
python3 benchmarks/plot.py --run benchmarks/results/bitpack --out benchmarks/results/bitpack-plots
```

The encode (`bitpack_auto_rice_encode.png`) and decode (`bitpack_auto_rice_decode.png`) plots compare these same cases with CFITSIO Rice and XRIF Rice on each cube. The horizontal axis and worker columns show **relative time**, the case median divided by the single-worker CFITSIO Rice median for that operation. A value of 0.25× means the codec took one quarter of the CFITSIO Rice time. Faster results appear farther left and smaller payloads appear lower. The last column reports the percentage change in bytes from the Rice payload.

The star marks CFITSIO Rice at 1×. The filled and open diamonds show XRIF Rice with one and four workers. Both sizes include the length directory and all independently coded chunks. Red shapes distinguish XRIF codecs. Other external codecs use colored circles. Each table row shows the same symbols as the plotted points. Where AUTO and MEAN-100 are both present, paired panels share scales and repeat the CFITSIO Rice, XRIF Rice and JPEG XL controls to keep overlapping results visible. The LZ4HC encoder runs serially at both worker counts. XRIF can parallelize the transforms.

The combined figures use the CFITSIO Rice and XRIF Rice rows in the combined CSV. The fixed-predictor figures retain their [original Rice controls](plots/rice.csv). A fresh `auto` or `cameras` sweep produces the five-codec comparison with its own separate Rice CSV.

### Fixed predictors with Rice as the reference

The PREVIOUS and PIXELL figures use the same full INT16 cubes and the same CFITSIO Rice reference. PREVIOUS predicts later frames from the preceding frame. PIXELL predicts within each image, from the left or from above at a row start.

Each Rice comparison shows **31 cases**. LZ4, Zstd, ordinary zlib and adaptive zlib each have a one-worker control without transforms, plus bytepack, renibble and bitpack at one and four workers with the indicated predictor. CFITSIO Rice uses one worker. XRIF Rice uses one and four workers.

| Full cube | PREVIOUS | PIXELL |
|---|---|---|
| PWFS1 | [CSV](plots/pwfs1_rice.csv) | [CSV](plots/pwfs1_rice_pixell.csv) |
| PWFS2 | [CSV](plots/pwfs2_rice.csv) | [CSV](plots/pwfs2_rice_pixell.csv) |
| Science | [CSV](plots/science_rice.csv) | [CSV](plots/science_rice_pixell.csv) |
| Adaptive zlib summary | `zlib_adaptive.png` | `zlib_adaptive_pixell.png` |

The adaptive zlib summaries compare adaptive and ordinary zlib at matching worker counts. The speedup is ordinary encode time divided by adaptive encode time, so values above 1× are faster. The table gives four-worker times and the percentage change in payload bytes relative to ordinary zlib.

In the fixed-predictor Rice comparisons, the horizontal axis and the two worker columns give median encode time divided by the CFITSIO Rice median for that cube. A value of 0.1× means the method took one tenth as long as CFITSIO Rice. The vertical axis and Fraction column give payload bytes divided by raw bytes. Lower is better on both axes. Packed XRIF markers are filled for one worker and open for four. Worker pairs share a fraction because their payload sizes agree. The lower panel expands the packed XRIF and Rice cases. Its limits vary by cube.

Each CSV row gives a case, input fingerprint and byte counts, followed by the encode median and six individual encode times, then the decode median and six individual decode times. All times are in nanoseconds. The [adaptive measurements](../agents/plans/2026-12/2026-12-25-adaptive-camera-plots.md) extend the [earlier AC suite](../agents/plans/2026-12/2026-12-25-ac-camera-benchmarks.md). The [PIXELL measurements](../agents/plans/2026-12/2026-12-25-pixell-camera-plots.md) rerun every packed case with `--difference pixell` and reuse the four no-transform controls per cube. Both sets omit Blosc2. These fixed-predictor measurements predate the new Rice sweep. The original automatic BITPACK and Rice measurements were collected together. LZ4HC was measured separately on the same machine.

The PWFS2 bit-plane comparison (`pwfs2_bitplanes_pixell.png`) shows the size of each PIXELL + BITPACK plane compressed independently with all four codecs. The [CSV](plots/pwfs2_bitplanes_pixell.csv) gives exact byte counts. The [experiment notes](../agents/plans/2026-12/2026-12-25-pwfs2-bitplanes.md) explain padding and the difference from whole-buffer compression.

### Regenerating the figures

Run this command from the repository root with Matplotlib installed. The output directory must be new. The [renderer](figures.py) reads the archived measurements without opening the FITS inputs.

```sh
python3 benchmarks/plot.py --out benchmarks/results/figures
```

## Case options

Use `--help` or `--list` on its own. For a benchmark run, supply each option at most once, with its value as a separate argument. Dimensions must fit the host, memory and codec limits.

| Option | Default | Description and accepted values |
|---|---|---|
| `--help` | — | Show command syntax and defaults, then exit. |
| `--list` | — | Show inputs, backends, XRIF codecs and transforms, OpenMP availability and comparison settings, then exit. |
| `--backend` | `xrif` | Choose `xrif`, `rice`, `blosc2` or `jxl` when available. |
| `--input` | `synthetic` | Choose `synthetic` or `fits` when available. |
| `--file` | — | Local path, required for `fits` only. |
| `--first-frame` | `0` | Zero-based frame index for `fits` only. |
| `--pattern` | `ramp-v1` | Sample generator. Choose `ramp-v1` or `noise-v1`. |
| `--seed` | `7919` | Generator seed. Unsigned 32-bit decimal integer. |
| `--width` | `17` | Pixels per row. Positive 32-bit integer. |
| `--height` | `13` | Rows per plane. Positive 32-bit integer. |
| `--depth` | `1` | Planes per frame. Positive 32-bit integer. |
| `--frames` | `3` for synthetic, all remaining for FITS | Number of consecutive frames. Positive 32-bit integer. |
| `--codec` | `lz4` | XRIF only. Choose `lz4` (acceleration 1), `lz4hc` (level 9), `fastlz` (level 1) or `rice`, plus `zlib`, `zlib-adaptive`, `zstd` and `xz` (liblzma preset 1) when enabled. `hybrid` requires zlib, Zstandard and bitpack. Only `zlib-adaptive` opts into adaptive blocks. |
| `--difference` | `mean` | XRIF only. Use [`mean` or `mean-N`](#mean-image), `previous`, `pixell`, `paeth`, `mean-paeth` or `auto` for packed cases, experimental mean controls for BITPACK or `none` with `--reorder none` for the serial control or Rice. Rice defaults to `none`. |
| `--reorder` | `bitpack` for MEAN, otherwise `bytepack` | XRIF only. Choose `bytepack`, `renibble` or `bitpack` with native MEAN, PREVIOUS, PIXELL or AUTO, or `none` with `--difference none`. Rice defaults to `none`. |
| `--handles` | `single` | XRIF only. Choose `single` for direction switching or `persistent` for a fixed encoder and decoder pair. |
| `--workers` | `1` | Positive integer. Multiple workers require OpenMP and XRIF Rice, a transformed XRIF case or independent JPEG XL planes. |
| `--warmup` | `1` | Verified iterations excluded from the CSV. Unsigned 32-bit integer, including zero. |
| `--repeat` | `5` | Measured iterations reported in the CSV. Positive 32-bit integer. |

`ramp-v1` sets sample `i` to `(173 * i + seed) % 16384`, starting at linear index zero. It compresses unusually well with previous-frame differencing. For less compressible data, `noise-v1` starts with the seed and updates `state = (1664525 * state + 1013904223) mod 2^32` before each sample. Its upper 16 bits supply the sample's native bit pattern. Neither pattern predicts a particular camera's compression ratio.

The runner disables XRIF parallelism for one worker. For parallel cases it disables dynamic teams, requests the given team size and checks an OpenMP region before measuring. A mismatch fails the case. The probe measures the runtime team size, not thread utilization inside every transform or codec. Record CPU, affinity, OpenMP environment and build flags separately for reproducible comparisons.

## Measurement and CSV v1

The runner generates or reads the input once, before warm-ups. Each iteration starts with an independent copy of those bytes. The monotonic timers cover each backend's encode and decode work separately. For XRIF these include public handle access. The full encode and decode calls include internal performance collection. The fused MEAN paths time the transforms and standalone codec calls together, without the full pipeline’s internal stage timings. Initial setup, input restoration, direction changes, byte comparison, cleanup and CSV I/O are outside the timers. The JPEG XL section details per-image work inside the timers.

Every iteration, including warm-ups, checks the payload length against capacity, positive elapsed times and byte-for-byte reconstruction. The runner also checks XRIF status and compression ratio, Rice decoder status, JPEG XL image metadata and completion, or the exact Blosc2 decoded length. A failure during setup, measurement, verification or cleanup produces no CSV. Diagnostics go to stderr. Always check the exit status before consuming results because an output error can leave a partial file.

| Fields | Interpretation |
|---|---|
| `schema_version`, `revision`, `build_type`, `codec_version`, `timing_mode` | Version 1, Git HEAD at CMake configuration when available, build configuration, codec version and backend timing mode. Reconfigure after switching revisions. The revision does not identify uncommitted edits. |
| `input`, `pattern`, `seed`, `width`, `height`, `depth`, `frames`, `type`, `byte_order`, `input_fnv1a64` | The 16-digit hexadecimal FNV-1a fingerprint covers the selected native-order pixel bytes. For `input=fits`, pattern and seed are empty. Keep the command with the results to retain the file path and starting frame. |
| `backend`, `codec`, `difference`, `reorder`, `acceleration`, `level`, `strategy`, `workers_requested`, `workers_observed` | Effective case settings. Inapplicable values are empty. |
| `warmup`, `repeat`, `iteration`, `raw_bytes`, `payload_bytes`, `encode_ns`, `decode_ns`, `verified` | One-based measured index, byte counts, elapsed integer nanoseconds and `verified=1`. The header and measured rows are the only output for a successful case. |

Compute the payload fraction as `payload_bytes / raw_bytes`. Lower is smaller and values above one indicate expansion. The numerator counts the backend payload described above and excludes the FITS container. The denominator excludes reorder padding. Throughput in raw MiB/s is `raw_bytes * 1e9 / (1048576 * elapsed_ns)` for either direction. Add `encode_ns + decode_ns` within a row for round-trip time. Compare matching inputs, codec settings and worker counts across revisions.

## Verification

Configure with both `XRIF_BUILD_BENCHMARKS=ON` and `BUILD_TESTING=ON`, build all targets, then run `ctest -R '^benchmark_' --output-on-failure` from the build directory. These tests need neither Check nor Subunit. They check CLI failures, deterministic input fingerprints, CSV rows, available codecs, worker handling, deliberate reconstruction failures and cleanup. With CFITSIO enabled, the tests generate small FITS files to check frame ranges, scaling, nulls, overflow and truncated data. When Python 3.9 or newer is available, CTest also checks matrix expansion, statistics, invalid data and paired comparisons. There are no performance thresholds.

### Fixed spatial experiments

With BITPACK, select `--difference fixed2` or `fixed9` for the uniform causal predictors from the [astronomy compression paper](https://doi.org/10.1088/1538-3873/ae54ca). Average left, above and upper left for 2×2. For 9×9 use eight prior rows centered on the column and four prior samples in the current row. These XRIF experiments truncate the average, omit out-of-plane neighbors and predict zero at the origin. They use signed samples and modular residuals. The `mean-fixed2` and `mean-fixed9` variants apply the predictor only to the staged MEAN reference (up to 100 frames). Wall time includes these benchmark-only transforms. Internal XRIF timers exclude them. These payloads require the benchmark inverse.

### External astronomy codecs

The plots show Astronomy-Compressor as **QT26** with a green circle. The CLI and CSV files use `astronomy`. Red tones are reserved for XRIF.

Run one zero-based FITS frame at a time with Astropy and NumPy. Build the [reference compressor](https://github.com/xavifeme00/Astronomy-Compressor) at revision `294d117` with `make CC=gcc` in a separate checkout. The other comparisons require FFmpeg with JPEG-LS and libopenjpeg, and bzip2. Select a subset with repeated `--codec` options.

```sh
python3 benchmarks/external.py benchmarks/data/camwfs_20210924221723911938000.fits \
    --compressor /path/to/Astronomy-Compressor/bin/compressor \
    --weights experiments/astronomy/pwfs1-weights.txt --frame 0
```

These process times include startup, native threading and file I/O. Keep them separate from in-memory CSV v1. Each trial checks every decoded byte. Sizes include the codec container and exclude the shared model. Inputs are physical signed 16-bit samples in FITS row order interpreted as unsigned little-endian words by the codecs. No offset or flip is applied. The camera samples are nonnegative. The upstream compressor uses context model 4 and fixed 10 MiB bitplane buffers. The runner conservatively bounds image size.

The archived weights were trained on PWFS1 frame 1 only. Write that plane as `train-u16le-1x120x120.raw` with `external.read_plane(path, 1)[1]`, put its absolute path on one line in `dataset.txt` and run `bin/trainer dataset.txt 4 0.001 0.001 60 weights.txt`. The [measurements](../experiments/astronomy/planes.csv) use frame 0 and archive the input and model digests.
