# xrif

A fast, high performance, lossless compression system.

Code documentation is here: https://jaredmales.github.io/xrif-docs/modules.html

# Building

## Dependencies

Build the C11 library with CMake 3.12 or later and a C compiler. LZ4, LZ4HC, and FastLZ are vendored. zlib and Zstandard are optional external codecs; their development headers and libraries enable support when available. OpenMP is also detected optionally. Check and Subunit are needed only for tests.

On Ubuntu, optional development dependencies can be installed with:

```sh
sudo apt-get install zlib1g-dev libzstd-dev check libsubunit-dev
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

`XRIF_ENABLE_ZLIB` and `XRIF_ENABLE_ZSTD` each accept `AUTO` (the default), `ON`, or `OFF`:

| Setting | Behavior |
| --- | --- |
| `AUTO` | Enable the codec when both its header and library are found |
| `ON` | Require the codec; configuration fails if its dependencies are missing |
| `OFF` | Build without that codec or its header/link dependencies |

For a library-only build using bundled codecs, start from the repository root:

```sh
mkdir -p build-bundled
cd build-bundled
cmake .. -DXRIF_ENABLE_ZLIB=OFF -DXRIF_ENABLE_ZSTD=OFF -DBUILD_TESTING=OFF
cmake --build .
```

Use `CMAKE_PREFIX_PATH` for dependencies installed outside system paths. Zstandard can also be specified with `ZSTD_INCLUDE_DIR` and `ZSTD_LIBRARY`. To disable OpenMP, pass `-DCMAKE_DISABLE_FIND_PACKAGE_OpenMP=TRUE`.

The generated and installed `xrif_config.h` defines `XRIF_HAVE_ZLIB` and `XRIF_HAVE_ZSTD` as 0 or 1. Include paths from the CMake targets provide this header automatically. Disabled codec entry points remain available but return `XRIF_ERROR_NOTIMPL` for payload operations/configuration; metadata can still identify their formats. Match the installed headers to the library build. Public handle layout and serialized method identifiers are unchanged.

CMake consumers can use the installed package:

```cmake
find_package(xrif CONFIG REQUIRED)
target_link_libraries(my_program PRIVATE xrif::xrif-shared)
# Or xrif::xrif-static; enabled codec/OpenMP dependencies propagate automatically.
```

These target names also work after `add_subdirectory` of this repository. Use `#include <xrif.h>` with their include paths. Standalone source compilation must include the configured build's `include/xrif` directory as well as `src`; optional headers must match that build's configuration.

# Basic Usage
The below code shows the steps needed to initialize an xrif handle and use it to compress a cube of images.

```
int16_t * source_data;
// ... allocate and populate source_data with `planes` images of size `rows X cols`

xrif_t xrif;
xrif_error_t rv;
rv = xrif_new(&xrif);

rv = xrif_set_size(xrif, rows, cols, 1, planes, XRIF_TYPECODE_INT16); // For a cube with `planes` images of size `rows X cols` of type `int16_t`

rv = xrif_allocate(xrif);

memcpy( xrif->raw, source_data, rows*cols*planes*sizeof(int16_t));

rv = xrif_encode(xrif);

rv = xrif_decode(xrif);

memcpy(source_data, xrif->raw, rows*cols*planes*sizeof(int16_t));

```

The library provides ways to use `source_data` directly (avoiding the memcpy), and control over which algorithms are used at each step of the compression.

Note that only `int16` monochrome images are fully supported at this time.

# Header Formats

The current writer emits **version 1**, with a **56-byte header** and an unsigned **64-bit compressed payload length** (up to `UINT64_MAX`). Width, height, depth, and frame count each remain unsigned 32-bit values; their products use checked arithmetic. The reader also accepts the legacy **version-0, 48-byte header** with its 32-bit payload length.

| Format | Header byte order | Payload-length field | Codec-options field |
| --- | --- | --- | --- |
| Version 0 | Writer's native byte order | Bytes 36–39, `uint32_t` | Bytes 40–47 |
| Version 1 | Little-endian | Bytes 40–47, `uint64_t` | Bytes 48–55 |

See [the complete header specification](doc/header-format.md) for every field's byte offsets, signed method identifiers, codec options, size limits, and migration guidance. Payload lengths exclude the header. Host address-space and codec limits still apply.

Allocate new headers using `XRIF_HEADER_SIZE`, and prefer the capacity-checked `xrif_write_header_sized` / `xrif_read_header_sized` APIs. Recompile callers that used a hard-coded 48-byte writer buffer. Older libraries reject version 1; the new reader retains version-0 support.

# Code Documentation

The code documentation is here: [https://jaredmales.github.io/xrif/](https://jaredmales.github.io/xrif/) 
