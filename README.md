# xrif

A fast, high performance, lossless compression system.

Code documentation is here: https://jaredmales.github.io/xrif-docs/modules.html

# Building

## Dependencies

Build the C11 library with CMake 3.12 or later and a C compiler. LZ4, LZ4HC, and FastLZ are vendored. [Chunked Rice](doc/header-format.md#chunked-rice-payload) is built in for INT16 and UINT16 with both transforms set to NONE. zlib, Zstandard and XZ (liblzma) are optional external codecs enabled when their development packages are available. OpenMP is also detected optionally. Check and Subunit are needed only for tests.

On Ubuntu, optional development dependencies can be installed with:

```sh
sudo apt-get install zlib1g-dev libzstd-dev liblzma-dev check libsubunit-dev
```

## Configure, build, and install

```sh
mkdir -p build
cd build
cmake ..
cmake --build .
ctest --output-on-failure
sudo cmake --build . --target install
sudo ldconfig
```

`XRIF_ENABLE_ZLIB`, `XRIF_ENABLE_ZSTD` and `XRIF_ENABLE_XZ` each accept `AUTO` (the default), `ON`, or `OFF`:

| Setting | Behavior |
| --- | --- |
| `AUTO` | Enable the codec when both its header and library are found |
| `ON` | Require the codec; configuration fails if its dependencies are missing |
| `OFF` | Build without that codec or its header/link dependencies |

For a library-only build using bundled codecs, start from the repository root:

```sh
mkdir -p build-bundled
cd build-bundled
cmake .. -DXRIF_ENABLE_ZLIB=OFF -DXRIF_ENABLE_ZSTD=OFF -DXRIF_ENABLE_XZ=OFF -DBUILD_TESTING=OFF
cmake --build .
```

Use `CMAKE_PREFIX_PATH` for dependencies installed outside system paths. Zstandard can also be specified with `ZSTD_INCLUDE_DIR` and `ZSTD_LIBRARY`. To disable OpenMP, pass `-DCMAKE_DISABLE_FIND_PACKAGE_OpenMP=TRUE`.

The generated and installed `xrif_config.h` defines `XRIF_HAVE_ZLIB`, `XRIF_HAVE_ZSTD` and `XRIF_HAVE_XZ` as 0 or 1. Include paths from the CMake targets provide this header automatically. Disabled codec entry points remain available but return `XRIF_ERROR_NOTIMPL` for payload operations/configuration; metadata can still identify their formats. Match the installed headers to the library build. Existing serialized method identifiers retain their values. See the handle migration notes below before upgrading.

CMake consumers can use the installed package:

```cmake
find_package(xrif CONFIG REQUIRED)
target_link_libraries(my_program PRIVATE xrif::xrif-shared)
# Or xrif::xrif-static; enabled codec/OpenMP dependencies propagate automatically.
```

These target names also work after `add_subdirectory` of this repository. Use `#include <xrif.h>` with their include paths. Standalone source compilation must include the configured build's `include/xrif` directory as well as `src`; optional headers must match that build's configuration.

## C++17 interface

Include `<xrif.hpp>` and link `xrif::xrif-cpp-shared` or `xrif::xrif-cpp-static`. The header-only class `xrif` owns one handle. It is movable and noncopyable. Check `status()` for construction failure. Other operations return their C results directly. Remove the `xrif_` prefix and omit the handle argument, including for header writers.

```cpp
#include <xrif.hpp>
#include <cstring>

// The caller supplies 32 samples. The encoded bytes remain in the owner's raw buffer.
xrif_error_t encode_cube(xrif &image, const uint16_t (&pixels)[32])
{
    xrif_error_t result = image.status();
    if (!result)
        result = image.set_size(4, 4, 1, 2, XRIF_TYPECODE_UINT16);
    if (!result)
        result = image.allocate();
    if (result)
        return result;
    std::memcpy(image.raw_buffer(), pixels, sizeof(pixels));
    return image.encode();
}
```

Use a new `xrif image;` for this example. On success, read `image.compressed_size()` bytes from `image.raw_buffer()`. The destructor releases owned buffers. Caller-supplied storage must outlive its attachment. Finish concurrent operations before moving, closing or destroying the object. Explicit `close()` reports cleanup errors. A failed or moved-from instance returns the C API's invalid-handle results on subsequent operations.

C++ tests run when testing is enabled and a C++ compiler is available. Disable them with `-DXRIF_BUILD_CPP_TESTS=OFF`. The C library requires only a C compiler and keeps its C linkage.

## Temporal mean prediction

New and reset handles default to **MEAN-100** for signed and unsigned 16-bit cubes. The encoder averages up to 100 evenly spaced frames. Change that limit with `xrif_set_mean_size(id, count)`. Zero averages all frames and larger limits use every available frame. `xrif_mean_size(id)` returns the configured limit. A single image uses PIXELL without an extra frame. Other sample types retain PREVIOUS. The library still defaults to BYTEPACK and LZ4. See the [comparison with PREVIOUS](agents/plans/2026-12/2026-12-27-default-mean.md#camera-check-with-the-library-defaults).

XRIF stores the rounded, PIXELL-differenced reference after the residuals. The header keeps the original dimensions and uses difference ID 210 for multi-frame MEAN. The decoder reads the stored reference and needs no sample setting. Existing PREVIOUS files remain readable. **For older readers** that lack method 210, call `xrif_set_difference_method(id, XRIF_DIFFERENCE_PREVIOUS)` before allocating buffers. The raw buffer includes workspace for the reference, so query the required capacities after configuration. Copy only `xrif_raw_size(id)` bytes of original or decoded pixels.

`xrif_encode_auto()` considers MEAN alongside PREVIOUS and PIXELL for BITPACK with at least 16 frames and sufficient storage. `xrif_allocate()` reserves the extra space when supported. For borrowed or individually allocated buffers, size them with MEAN configured to enable all three choices. Smaller buffers retain the two-way selection if they fit the original methods. See the [camera comparisons and format notes](agents/plans/2026-12/2026-12-27-native-mean.md).

## Paeth prediction

Select `XRIF_DIFFERENCE_PAETH` to predict each integer image independently from its left, upper and upper-left neighbors. Select `XRIF_DIFFERENCE_MEAN_PAETH` to use Paeth only on the stored MEAN reference. For one image, the latter uses Paeth directly. The ordinary MEAN default keeps PIXELL. See the [predictor definitions](doc/header-format.md#paeth-prediction).

## Wider integers

Signed and unsigned 32- and 64-bit series support PREVIOUS, FIRST, PIXEL0, PIXELL, PAETH, MEAN and AUTO with BYTEPACK, RENIBBLE and BITPACK. The initial predictor remains PREVIOUS for these widths. Select MEAN explicitly for a sampled reference. Rice and hybrid require 16-bit integers. See the [packing layout](doc/header-format.md#type-and-method-identifiers).

## Timestamp sequences

For N timestamps, set dimensions to `2 × 1 × 1 × N` with `XRIF_TYPECODE_UINT64`. Configure `XRIF_DIFFERENCE_TIMESPEC`, BYTEPACK and LZ4, then allocate. Call `xrif_set_timespecs(id, 0, input, N)` before encoding and `xrif_get_timespecs(id, 0, output, N)` after decoding. The arrays contain native `struct timespec` values. XRIF stores fixed-width seconds and nanoseconds independently of struct padding.

For MagAO-X records use width five. Put the counter at raw word `5*i` for record i and pass acquisition and write timestamps as columns 0 and 1. See [timestamp records](doc/header-format.md#timestamp-records) for additional columns, carry handling and interval prediction. Use fixed encoding to retain this predictor.

## Optional benchmarks

Configure with `-DXRIF_BUILD_BENCHMARKS=ON` to build the [benchmark runner](benchmarks/README.md).
It generates synthetic inputs by default and can read camera cubes or frame ranges when CFITSIO is available.
It times one XRIF, Rice, Blosc2 or JPEG XL case per invocation, checks every decoded byte and writes one CSV row per measured round trip.
Use `--codec rice` for XRIF chunked Rice and `--backend rice` for the vendored single-stream reference. Use `--backend jxl` for [lossless JPEG XL effort 1](benchmarks/README.md#lossless-jpeg-xl). The benchmarks detect Blosc2 and libjxl separately.
The optional [Python scripts](benchmarks/README.md#automated-sweeps) run sweeps, compare builds and regenerate plots.
The default build leaves benchmarks disabled. The runner works with bundled LZ4 and `BUILD_TESTING=OFF`.

# Handle migration and concurrency

This release changes the C API and ABI. Rebuild all consumers. The shared library is now named `xrif-2` to keep existing pointer-based binaries from loading it. The CMake target names and existing wire formats are unchanged.

- Store an opaque 64-bit `xrif_t` ID. Initialize it to `XRIF_NULL_HANDLE` and create it with `xrif_new(&id)`. Replace stack-allocated structures and `xrif_initialize_handle()` with this lifecycle. Use getters and setters in place of direct fields.
- Call `xrif_reset(id)` to release owned resources and restore defaults while keeping the ID. Call `xrif_delete(id)` to invalidate all copies. Copying an ID does not extend its lifetime. Never serialize it or pass it between independent library instances, including plugins with separate static copies.
- Each library instance supports 256 simultaneous handles by default. Configure with `-DXRIF_MAX_HANDLES=1024`, for example. The accepted range is 1 through 65536. Creation can return `XRIF_ERROR_HANDLE_LIMIT`. No startup or shutdown call is needed. The registry uses POSIX threads or Windows SRW locks independently of OpenMP.
- Readers can share one handle. This includes getters, size queries, live measurements and writing a header to separate storage. All other calls on that handle require exclusive access. Reading a header changes the handle. An overlapping operation returns `XRIF_ERROR_BUSY` on conflict. A busy deletion leaves the handle live. Coordinate with the active user before retrying. Different handles can process images concurrently.
- An invalid or stale ID returns `XRIF_ERROR_INVALID_HANDLE`. Getters without an error channel return zero, a zero timestamp or a null pointer for invalid or busy IDs. Some signed codec settings may coincide with error codes. A getter protects only retrieval of a borrowed pointer. Coordinate subsequent access with processing, buffer replacement, reset and deletion. Callers also synchronize externally shared storage.

# Basic Usage

This example compresses and decodes a contiguous cube of signed 16-bit images. The caller owns `pixels` and supplies enough storage for every frame.

```c
#include <xrif.h>
#include <string.h>

xrif_error_t round_trip(int16_t *pixels, uint32_t cols, uint32_t rows, uint32_t planes)
{
    xrif_t id = XRIF_NULL_HANDLE;
    xrif_error_t rv = xrif_new(&id);
    if (rv != XRIF_NOERROR)
        return rv;

    rv = xrif_set_size(id, cols, rows, 1, planes, XRIF_TYPECODE_INT16);
    if (rv == XRIF_NOERROR)
        rv = xrif_allocate(id);
    if (rv == XRIF_NOERROR)
    {
        memcpy(xrif_raw_buffer(id), pixels, xrif_raw_size(id));
        rv = xrif_encode(id);
    }
    if (rv == XRIF_NOERROR)
        rv = xrif_set_compress_direction(id, XRIF_DIRECTION_DECOMPRESS);
    if (rv == XRIF_NOERROR)
        rv = xrif_decode(id);
    if (rv == XRIF_NOERROR)
        memcpy(pixels, xrif_raw_buffer(id), xrif_raw_size(id));

    xrif_error_t cleanup = xrif_delete(id);
    return rv == XRIF_NOERROR ? cleanup : rv;
}
```

Callers can also attach their own storage using `xrif_set_raw()` with at least `xrif_min_raw_size()` bytes. Configuring zlib caches the compression bound. An explicit zlib size query without a matching cached configuration can allocate a temporary deflater and leaves the handle unchanged.

# Header Formats

The current writer emits **version 1**, with a **56-byte header** and an unsigned **64-bit compressed payload length** (up to `UINT64_MAX`). Width, height, depth, and frame count each remain unsigned 32-bit values; their products use checked arithmetic. The reader also accepts the legacy **version-0, 48-byte header** with its 32-bit payload length.

| Format | Header byte order | Payload-length field | Codec-options field |
| --- | --- | --- | --- |
| Version 0 | Writer's native byte order | Bytes 36–39, `uint32_t` | Bytes 40–47 |
| Version 1 | Little-endian | Bytes 40–47, `uint64_t` | Bytes 48–51 |

Version 1 stores the configured MEAN limit, AUTO selection flag, effective predictor, single-image fallback and adaptive zlib preference. Use `xrif_auto_selected(id)` to distinguish an automatic choice from a fixed predictor. See [the complete header specification](doc/header-format.md) for every field's byte offsets, signed method identifiers, codec options, size limits, and migration guidance. Payload lengths exclude the header. Host address-space and codec limits still apply.

Allocate new headers using `XRIF_HEADER_SIZE`, and prefer the capacity-checked `xrif_write_header_sized` / `xrif_read_header_sized` APIs. Recompile callers that used a hard-coded 48-byte writer buffer. Older libraries reject version 1; the new reader retains version-0 support.

# Code Documentation

The code documentation is here: [https://jaredmales.github.io/xrif/](https://jaredmales.github.io/xrif/) 

## Local documentation and coverage

The `docs` target requires Doxygen. Graphviz enables diagrams. To measure
coverage, install GCC with its matching gcov, LCOV (including `genhtml`),
pkg-config, Check, and Subunit. On Ubuntu, install these with

```sh
sudo apt-get install gcc lcov doxygen graphviz pkg-config check libsubunit-dev
```

Run these commands from the repository root.

```sh
cmake -B _build .
cmake --build _build --target docs      # Documentation with a coverage placeholder
cmake --build _build --target coverage  # Documentation, instrumented build, tests, and report
```

Open `_build/doc/html/index.html` and select **Coverage**, or open
`_build/doc/html/coverage/index.html` directly. With Doxygen installed, the
`coverage` target also builds the documentation and embeds the report under
**Development → Coverage Report**. Publish the whole `_build/doc/html` directory
to include it with the documentation. Rebuilding `docs` preserves an existing report.
The scripts `tests/coverage/make_coverage` and `tests/coverage/update_coverage`
configure/run and rerun this workflow using `_build`.

The `coverage` target creates a fresh `_build/coverage-build` with GCC coverage
instrumentation, `-O0`, debug information, and atomic counter updates for OpenMP.
It retains the parent build's enabled zlib, Zstandard and XZ backends and OpenMP setting.
When the C++ tests are enabled and G++ is available, the report also includes the C++17 wrapper.
The ordinary build remains optimized and uninstrumented. All registered CTest
suites must pass before a new report is published. Coverage builds require Check
and Subunit even if the parent build uses `BUILD_TESTING=OFF`.

LCOV merges a zero-count baseline with the test execution data, keeping compiled
but untested code in the totals. The report measures project library sources and
emitted internal-header code. Bundled codecs, generated lookup tables, tests, and
uncompiled tools are excluded. Disabled codec implementations and preprocessed-out
code are absent. Run separate configurations to measure enabled backends and their
disabled-backend stubs. The final filtered trace is `_build/coverage_filtered.info`.
Baseline, runtime, and intermediate traces are also retained for inspection.

Use `XRIF_COVERAGE_JOBS` (default `2`) to control compilation parallelism and
`XRIF_COVERAGE_TEST_TIMEOUT` (default `900` seconds per suite) for slower machines.
`XRIF_GCOV_EXECUTABLE` can select a gcov matching a nondefault GCC.
`XRIF_BUILD_COVERAGE=ON` instruments a manually configured test build. It requires
a native GCC compiler and `BUILD_TESTING=ON`. Doxygen and coverage tools are optional
for normal library builds. CMake reports when their targets are unavailable.

`cmake --build _build --target coverage_clean` removes counters, traces, and the
private build and restores the placeholder. `docs_clean` removes generated
documentation, including its embedded report. Replace `_build` in these commands
with your chosen build directory. Direct `(cd doc && doxygen xrif.dox)` remains
available, but the CMake targets manage coverage and placeholders in the build tree.
