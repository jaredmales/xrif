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
| `XRIF_BENCHMARK_CFITSIO` | `AUTO` | Enable FITS input when CFITSIO is found. Use `ON` to require it or `OFF` to skip discovery. Applies only to benchmarks. |
| `XRIF_BENCHMARK_RICE` | `ON` | Build the [vendored Rice codec](cfitsio/README.md). Set to `OFF` to omit the stock reference. XRIF chunked Rice remains available. |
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
| `smoke` (default) | 20 | Two small synthetic patterns, three packing methods with LZ4, LZ4HC and FastLZ, plus XRIF Rice. Serial only. |
| `rice` | 9 | Three full camera cubes, one-worker stock Rice and one- and four-worker XRIF Rice. |
| `auto` | 39 | Rice suite plus automatic BITPACK with LZ4, LZ4HC, Zstd, adaptive zlib and hybrid at both worker counts. |
| `cameras` | 195 | Auto suite plus PREVIOUS and PIXELL with three packing methods, LZ4, Zstd, zlib and adaptive zlib at both worker counts, and four shared serial controls per cube. |

Camera suites use the [three local files](../agents/plans/2026-12/2026-12-25-bitpack-auto-benchmarks.md#method) in `benchmarks/data`. Use `--data DIR` to change the directory. They require CFITSIO, stock Rice and OpenMP. The auto and cameras suites also require zlib and Zstd. Check availability with `"$runner" --list`. No suite downloads data.

For a custom matrix, save a file such as `cases.json`. Each input runs every case group. Within a group, the script takes every combination of values. Unspecified fields follow the runner defaults. Input fields use the CLI option names without leading dashes. A `file` selects FITS, with paths relative to the current directory. Specify comparison backends in their own groups with just `backend` and optionally `workers` set to 1.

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

[Render figures](plot.py) with Gnuplot, Poppler's `pdftoppm` and the Lato and DejaVu Sans fonts. Without `--run`, the script uses the checked-in CSVs. With `--run`, it accepts the complete little-endian camera presets at one warm-up and six repeats, checks the raw samples and recomputes medians. Use `--build baseline` for the other build of a pair. The rice suite produces only `rice.csv`. The auto suite adds three figures. The cameras suite also generates the six fixed-predictor and two adaptive zlib figures. The separate plane experiment is available only from the checked-in data. Review axis limits if Gnuplot flags a point outside a figure.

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

`previous` uses spatial prediction on the first frame and temporal prediction thereafter. `pixell` predicts from the left, from above at row starts and from zero at each image origin. `auto` calls `xrif_encode_auto()` on every iteration, including selection in the encode time. It samples up to four frames after the first and estimates how many bit planes vary. The estimate targets bitpack and can miss the smaller payload, especially for other reorder methods or when the scene changes. The CSV `difference` field records `auto-previous` or `auto-pixell` so the selected predictor and the cost of selection remain identifiable. XRIF headers still store the concrete predictor.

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

The second invocation measures the independent single-worker stock reference. See the [chunk-size comparison](../agents/plans/2026-12/2026-12-25-chunked-rice.md) and [individual measurements](../experiments/rice/chunks.csv).

## Hybrid BITPACK compression

Use `--codec hybrid --reorder bitpack` with both zlib and Zstd enabled. This opt-in [XRIF method](../doc/header-format.md#hybrid-bitpack-payload) uses zlib on planes 0 and 4–9, stores planes 1–3 literally and uses Zstd on planes 10–15. A plane that fails to shrink stays literal. Workers can encode and decode independent planes in parallel. The encoder uses this fixed split with all three benchmark predictors.

```sh
build-bench/benchmarks/xrif_benchmark --input fits --file benchmarks/data/aol0_wfsim.11_20_27.099960459.fits \
    --codec hybrid --difference pixell --reorder bitpack --workers 4 --warmup 1 --repeat 6
```

Payload bytes include the 128-byte directory. The CSV `codec_version` field identifies both libraries. The single-codec level and strategy fields are empty. See the [implementation and measurements](../agents/plans/2026-12/2026-12-25-hybrid-bitpack.md).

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
| `rice` | `rice_stream` | Vendored CFITSIO 4.8.0 Rice coding with adjacent-pixel differencing and blocks of 32 samples. One stream spans the selection, including its initial pixel, block selectors and final padding bits. |
| `blosc2` | `blosc2_context` | One reusable encoder and decoder pair. Zstd level 9, byte shuffle, two-byte elements and automatic block size. The payload includes the complete Blosc2 chunk and its header. The CSV reports the Blosc2 version. |

## Camera comparison plots

### Automatic prediction with BITPACK

The [automatic BITPACK comparison](plots/bitpack_auto.png) measures LZ4, LZ4HC (level 9), Zstd, adaptive zlib and hybrid on each full camera cube with one and four workers. Each timed encode calls `xrif_encode_auto()`. The figure shows the selected predictor, median encode and decode times, and payload size. Compare bar lengths within one camera and one operation. Each camera has separate linear scales for encode and decode.

The [CSV](plots/bitpack_auto.csv) records the predictor as `auto-previous` or `auto-pixell` and includes all six encode and decode samples per case in nanoseconds. The [LZ4HC measurements](../agents/plans/2026-12/2026-12-26-lz4hc-camera-benchmarks.md) extend the [original sweep](../agents/plans/2026-12/2026-12-25-benchmark-automation.md#camera-run) with the same runner, inputs and worker placement. To regenerate the figure from the CSV, run the [plot script](plots/bitpack_auto.gp) from `benchmarks/plots`.

```sh
gnuplot bitpack_auto.gp
pdftoppm -singlefile -scale-to 2400 -png bitpack_auto.pdf bitpack_auto
```

The [encode](plots/bitpack_auto_rice_encode.png) and [decode](plots/bitpack_auto_rice_decode.png) plots compare these same cases with stock and XRIF Rice on each cube. The horizontal axis and worker columns show **relative time**, the case median divided by the single-worker stock Rice median for that operation. A value of 0.25× means the codec took one quarter of the stock Rice time. Faster results appear farther left and smaller payloads appear lower. The last column reports the percentage change in bytes from the Rice payload.

The star marks stock Rice at 1×. The filled and open diamonds show XRIF Rice with one and four workers. Both sizes include the length directory and all independently coded chunks. Downward triangles mark LZ4HC. Its encoder runs serially at both worker counts. XRIF can parallelize the transforms.

The [Rice comparison script](plots/bitpack_auto_rice.gp) and the timing figure share the [automatic measurements](plots/bitpack_auto_data.gp). All Rice figures use the same [nine stock and XRIF measurements](plots/rice.csv). To regenerate both comparisons in `benchmarks/plots`, run

```sh
gnuplot bitpack_auto_rice.gp
for plot in bitpack_auto_rice_encode bitpack_auto_rice_decode; do
    pdftoppm -singlefile -scale-to 2400 -png "$plot.pdf" "$plot"
done
```

### Fixed predictors with Rice as the reference

The PREVIOUS and PIXELL figures use the same full INT16 cubes and the same stock Rice reference. PREVIOUS predicts later frames from the preceding frame. PIXELL predicts within each image, from the left or from above at a row start.

Each Rice comparison shows **31 cases**. LZ4, Zstd, ordinary zlib and adaptive zlib each have a one-worker control without transforms, plus bytepack, renibble and bitpack at one and four workers with the indicated predictor. Stock Rice uses one worker. XRIF Rice uses one and four workers. The header compares four-worker Bitpack with adaptive and ordinary zlib.

| Full cube | PREVIOUS | PIXELL | Gnuplot entry point |
|---|---|---|---|
| PWFS1 | [PNG](plots/pwfs1_rice.png) · [CSV](plots/pwfs1_rice.csv) | [PNG](plots/pwfs1_rice_pixell.png) · [CSV](plots/pwfs1_rice_pixell.csv) | [pwfs1_rice.gp](plots/pwfs1_rice.gp) |
| PWFS2 | [PNG](plots/pwfs2_rice.png) · [CSV](plots/pwfs2_rice.csv) | [PNG](plots/pwfs2_rice_pixell.png) · [CSV](plots/pwfs2_rice_pixell.csv) | [pwfs2_rice.gp](plots/pwfs2_rice.gp) |
| Science | [PNG](plots/science_rice.png) · [CSV](plots/science_rice.csv) | [PNG](plots/science_rice_pixell.png) · [CSV](plots/science_rice_pixell.csv) | [science_rice.gp](plots/science_rice.gp) |
| Adaptive zlib summary | [PNG](plots/zlib_adaptive.png) | [PNG](plots/zlib_adaptive_pixell.png) | [zlib_adaptive.gp](plots/zlib_adaptive.gp) |

The adaptive zlib summaries compare adaptive and ordinary zlib at matching worker counts. The speedup is ordinary encode time divided by adaptive encode time, so values above 1× are faster. The table gives four-worker times and the percentage change in payload bytes relative to ordinary zlib.

In the fixed-predictor Rice comparisons, the horizontal axis and the two worker columns give median encode time divided by the stock Rice median for that cube. A value of 0.1× means the method took one tenth as long as stock Rice. The vertical axis and Fraction column give payload bytes divided by raw bytes. Lower is better on both axes. Packed XRIF markers are filled for one worker and open for four. Worker pairs share a fraction because their payload sizes agree. The lower panel expands the packed XRIF and Rice cases. Its limits vary by cube.

Each CSV row gives a case, input fingerprint and byte counts, followed by the encode median and six individual encode times, then the decode median and six individual decode times. All times are in nanoseconds. The [adaptive measurements](../agents/plans/2026-12/2026-12-25-adaptive-camera-plots.md) extend the [earlier AC suite](../agents/plans/2026-12/2026-12-25-ac-camera-benchmarks.md). The [PIXELL measurements](../agents/plans/2026-12/2026-12-25-pixell-camera-plots.md) rerun every packed case with `--difference pixell` and reuse the four no-transform controls per cube. Both sets omit Blosc2. These fixed-predictor measurements predate the new Rice sweep. The original automatic BITPACK and Rice measurements were collected together. LZ4HC was measured separately on the same machine.

The [shared Gnuplot layout](plots/rice_comparison.gp) reads the measurements directly. To rebuild the PDFs and PNGs from the repository root with Gnuplot and Poppler, run

```sh
cd benchmarks/plots
for plot in pwfs1_rice pwfs2_rice science_rice zlib_adaptive; do
    gnuplot "$plot.gp" && pdftoppm -singlefile -scale-to 2400 -png "$plot.pdf" "$plot"
    gnuplot -e 'pixell=1' "$plot.gp" && pdftoppm -singlefile -scale-to 2400 -png "$plot"_pixell.pdf "$plot"_pixell
done
```

The [PWFS2 bit-plane comparison](plots/pwfs2_bitplanes_pixell.png) shows the size of each PIXELL + BITPACK plane compressed independently with all four codecs. The [CSV](plots/pwfs2_bitplanes_pixell.csv) gives exact byte counts. The [experiment notes](../agents/plans/2026-12/2026-12-25-pwfs2-bitplanes.md) explain padding and the difference from whole-buffer compression. Rebuild from `benchmarks/plots` with

```sh
gnuplot pwfs2_bitplanes_pixell.gp
pdftoppm -singlefile -scale-to 2400 -png pwfs2_bitplanes_pixell.pdf pwfs2_bitplanes_pixell
```

## Case options

Use `--help` or `--list` on its own. For a benchmark run, supply each option at most once, with its value as a separate argument. Dimensions must fit the host, memory and codec limits.

| Option | Default | Description and accepted values |
|---|---|---|
| `--help` | — | Show command syntax and defaults, then exit. |
| `--list` | — | Show inputs, backends, XRIF codecs and transforms, OpenMP availability and comparison settings, then exit. |
| `--backend` | `xrif` | Choose `xrif`, `rice` or `blosc2` when available. |
| `--input` | `synthetic` | Choose `synthetic` or `fits` when available. |
| `--file` | — | Local path, required for `fits` only. |
| `--first-frame` | `0` | Zero-based frame index for `fits` only. |
| `--pattern` | `ramp-v1` | Sample generator. Choose `ramp-v1` or `noise-v1`. |
| `--seed` | `7919` | Generator seed. Unsigned 32-bit decimal integer. |
| `--width` | `17` | Pixels per row. Positive 32-bit integer. |
| `--height` | `13` | Rows per plane. Positive 32-bit integer. |
| `--depth` | `1` | Planes per frame. Positive 32-bit integer. |
| `--frames` | `3` for synthetic, all remaining for FITS | Number of consecutive frames. Positive 32-bit integer. |
| `--codec` | `lz4` | XRIF only. Choose `lz4` (acceleration 1), `lz4hc` (level 9), `fastlz` (level 1) or `rice`, plus `zlib`, `zlib-adaptive` and `zstd` when enabled. `hybrid` requires both libraries and bitpack. Only `zlib-adaptive` opts into adaptive blocks. |
| `--difference` | `previous` | XRIF only. Use `previous`, `pixell` or `auto` for packed cases or `none` with `--reorder none` for the serial control or Rice. Rice defaults to `none`. |
| `--reorder` | `bytepack` | XRIF only. Choose `bytepack`, `renibble` or `bitpack` with any packed predictor, or `none` with `--difference none`. Rice defaults to `none`. |
| `--handles` | `single` | XRIF only. Choose `single` for direction switching or `persistent` for a fixed encoder and decoder pair. |
| `--workers` | `1` | Positive integer. Multiple workers require OpenMP and either XRIF Rice or a transformed XRIF case. |
| `--warmup` | `1` | Verified iterations excluded from the CSV. Unsigned 32-bit integer, including zero. |
| `--repeat` | `5` | Measured iterations reported in the CSV. Positive 32-bit integer. |

`ramp-v1` sets sample `i` to `(173 * i + seed) % 16384`, starting at linear index zero. It compresses unusually well with previous-frame differencing. For less compressible data, `noise-v1` starts with the seed and updates `state = (1664525 * state + 1013904223) mod 2^32` before each sample. Its upper 16 bits supply the sample's native bit pattern. Neither pattern predicts a particular camera's compression ratio.

The runner disables XRIF parallelism for one worker. For parallel cases it disables dynamic teams, requests the given team size and checks an OpenMP region before measuring. A mismatch fails the case. The probe measures the runtime team size, not thread utilization inside every transform or codec. Record CPU, affinity, OpenMP environment and build flags separately for reproducible comparisons.

## Measurement and CSV v1

The runner generates or reads the input once, before warm-ups. Each iteration starts with an independent copy of those bytes. The monotonic timers enclose only the backend's encode and decode calls. For XRIF these include public handle access and internal performance collection. Setup, copies, direction changes including codec context replacement, validation, cleanup and CSV I/O are outside the timers.

Every iteration, including warm-ups, checks the payload length against capacity, positive elapsed times and byte-for-byte reconstruction. The runner also checks XRIF status and compression ratio, Rice decoder status or the exact Blosc2 decoded length. A failure during setup, measurement, verification or cleanup produces no CSV. Diagnostics go to stderr. Always check the exit status before consuming results because an output error can leave a partial file.

| Fields | Interpretation |
|---|---|
| `schema_version`, `revision`, `build_type`, `codec_version`, `timing_mode` | Version 1, Git HEAD at CMake configuration when available, build configuration, codec version and backend timing mode. Reconfigure after switching revisions. The revision does not identify uncommitted edits. |
| `input`, `pattern`, `seed`, `width`, `height`, `depth`, `frames`, `type`, `byte_order`, `input_fnv1a64` | The 16-digit hexadecimal FNV-1a fingerprint covers the selected native-order pixel bytes. For `input=fits`, pattern and seed are empty. Keep the command with the results to retain the file path and starting frame. |
| `backend`, `codec`, `difference`, `reorder`, `acceleration`, `level`, `strategy`, `workers_requested`, `workers_observed` | Effective case settings. Inapplicable values are empty. |
| `warmup`, `repeat`, `iteration`, `raw_bytes`, `payload_bytes`, `encode_ns`, `decode_ns`, `verified` | One-based measured index, byte counts, elapsed integer nanoseconds and `verified=1`. The header and measured rows are the only output for a successful case. |

Compute the payload fraction as `payload_bytes / raw_bytes`. Lower is smaller and values above one indicate expansion. The numerator counts the backend payload described above and excludes the FITS container. The denominator excludes reorder padding. Throughput in raw MiB/s is `raw_bytes * 1e9 / (1048576 * elapsed_ns)` for either direction. Add `encode_ns + decode_ns` within a row for round-trip time. Compare matching inputs, codec settings and worker counts across revisions.

## Verification

Configure with both `XRIF_BUILD_BENCHMARKS=ON` and `BUILD_TESTING=ON`, build all targets, then run `ctest -R '^benchmark_' --output-on-failure` from the build directory. These tests need neither Check nor Subunit. They check CLI failures, deterministic input fingerprints, CSV rows, available codecs, worker handling, deliberate reconstruction failures and cleanup. With CFITSIO enabled, the tests generate small FITS files to check frame ranges, scaling, nulls, overflow and truncated data. When Python 3.9 or newer is available, CTest also checks matrix expansion, statistics, invalid data and paired comparisons. There are no performance thresholds.
