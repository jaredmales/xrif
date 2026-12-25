# K-bit packing experiment

Which bit groups compress well after 16-bit previous-frame differencing? [The sweep](sweep.c) measures **payload size** for LZ4 and Zstd on full camera cubes. The experiment builds separately and does not define an XRIF file format.

![Compressed fraction by camera, codec and packing width](sweep.png)

[Measurements](results.csv) · [Findings, controls and validation](../../agents/plans/2026-12/2026-12-24-k-bit-packing.md)

## Optimized two-bit comparison

The [two-bit prototype](two_bit.h) combines PREVIOUS with uniform packing at k = 2 and combines unpacking with pixel reconstruction. It selects AVX2 on supported x86-64 systems with GCC or Clang and otherwise uses portable C. The [layout test](two_bit_check.c) compares both implementations against XRIF differences and an independent per-field packer.

![Single-worker encode and decode throughput](two_bit.png)

[Individual measurements](two_bit.csv) · [Method, results and limitations](../../agents/plans/2026-12/2026-12-24-two-bit-packing.md)

## Optimized native bitpack

The [one-bit prototype](bitpack.h) uses the [same PREVIOUS predictor](previous.h) as two-bit. It preserves XRIF's little-endian bitpack order, word stride and zero padding. The [compatibility test](bitpack_check.c) checks every reordered byte against stock XRIF and decodes in both directions. The saved comparison used XRIF `054e8e3` as its stock baseline. The `bitpack` mode calls the linked library, so rebuilding against [accelerated XRIF](../../agents/plans/2026-12/2026-12-25-native-bitpack.md) measures its fused implementation. Use the earlier core revision to reproduce the stock timings.

![Single-worker encode and decode throughput including optimized native bitpack](bitpack.png)

[Individual measurements](bitpack.csv) · [Method, results and limitations](../../agents/plans/2026-12/2026-12-25-optimized-bitpack.md)

## Compare throughput

Build as described below. To compare on PWFS1, run the following from the repository root.

```sh
cube=benchmarks/data/camwfs_20210924221723911938000.fits
for method in renibble two-bit bitpack-fast bitpack; do
    build-kpack/two_bit_compare zstd "$method" "$cube" \
        > "build-kpack/$method.csv" 2> "build-kpack/$method-stages.csv" || exit 1
done
```

Use `lz4` in place of `zstd` for the LZ4 comparison, or `noise-v1` in place of the file path for a small synthetic check. Each invocation uses a single worker, one warm-up and three measured iterations. Use `portable` for scalar two-bit and `bitpack-portable` for scalar bitpack. The `two-bit` and `bitpack-fast` methods select AVX2 when available. The CSV backend records which kernel ran. Both bitpack trials require a little-endian host. The two-bit comparison requires a total sample count divisible by four so the packed data exactly fills the handle's raw-sized buffer.

On success, stdout uses [benchmark CSV v1](../../benchmarks/README.md#measurement-and-csv-v1). Stderr gives the forward and inverse transform times in nanoseconds, including the initial warm-up. Discard the first stage row before pairing with stdout. On failure, stderr contains diagnostics. For the saved bitpack measurements, repeat the four methods in reverse order and retain both batches. The earlier two-bit comparison omits `bitpack-fast`.

To assemble `bitpack.csv`, label each measured row with the cube (`pwfs1`, `pwfs2` or `science`), command-line method and batch (1 or 2). Keep the input fingerprint, raw and payload byte counts, codec, iteration, encode and decode times from stdout and the matching pack and unpack times from stderr. Check `verified=1` on every row and confirm the `bitpack-fast` backend is `bitpack_avx2` when reproducing the AVX2 results. The plot divides raw bytes by median elapsed nanoseconds to give decimal GB/s.

## Sweep layouts

Start with XRIF's PREVIOUS residuals and the same sign mapping as renibble. A nonnegative residual maps to twice its value. A negative residual maps to twice its magnitude plus one, modulo 65536. This reserves code 1 for −32768.

Each plane holds one bit field from every sample, in input order. The least significant field forms the first plane. Write fields most significant bit first within each plane. Zero-fill unused low bits at the end of a partial byte. Test every width k from 1 through 8.

| Layout | Example at k = 5, low to high | Codec input |
|---|---|---|
| Uniform | 5 + 5 + 5 + 1 | Compress all planes together. |
| Split | 5 + 11 | Copy the first plane verbatim. Compress all upper values as one dense plane. |
| Aligned control | 5 + 8 + 3 | Copy the first plane verbatim. Compress the next byte plane and any remaining bits together. |

The two split layouts coincide at k = 8. The dense split borrows the quotient and remainder idea from Rice. Its quotient has a fixed width and goes to a general-purpose compressor. Rice uses variable-length unary quotients.

The CSV gives byte counts for one cube per layout and width. The last two columns include the verbatim prefix where applicable. Divide either by `raw_bytes` for the plotted fraction. `packed_bytes` counts all planes before compression. Neither the XRIF header nor a new layout identifier is included. The sweep omits XRIF's extra frame of padding. Sample bit order differs from native bitpack, and the signed mapping at k = 8 differs from native bytepack.

## Reproduce

Use CMake, CFITSIO and Zstd development files, and the bundled LZ4. From the repository root, run the following with the [local camera files](../../benchmarks/README.md#camera-inputs). The experiment needs roughly six times the largest cube's raw size in memory.

```sh
cmake -S experiments/kpack -B build-kpack -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_STANDARD=11 -DCMAKE_C_EXTENSIONS=OFF
cmake --build build-kpack
(cd build-kpack && ctest --output-on-failure)
build-kpack/kpack_sweep \
    benchmarks/data/camwfs_20210924221723911938000.fits \
    benchmarks/data/aol0_wfsim.11_20_27.099960459.fits \
    benchmarks/data/camsci1_20191114183721143816929.fits > build-kpack/results.csv
```

Use the output only after successful exit. The program checks both decoded packed buffers before unpacking their common contents and verifying every original pixel. It processes one cube at a time and identifies the three inputs by dimensions. The plot expects the three full cubes in the order above with k increasing for each layout.

On little-endian hosts, pass FITS paths to run the optional full-cube compatibility checks after the synthetic checks. The file tests use LZ4 and verify the pre-compression bytes for both portable and automatically selected bitpack.

```sh
build-kpack/bitpack_check \
    benchmarks/data/camwfs_20210924221723911938000.fits \
    benchmarks/data/aol0_wfsim.11_20_27.099960459.fits \
    benchmarks/data/camsci1_20191114183721143816929.fits
```

To render the committed data with Gnuplot and Poppler, run from the repository root.

```sh
cd experiments/kpack
gnuplot sweep.gp
pdftoppm -singlefile -scale-to 2400 -png sweep.pdf sweep
gnuplot two_bit.gp
pdftoppm -singlefile -scale-to 2400 -png two_bit.pdf two_bit
gnuplot -e 'optimized=1' two_bit.gp
pdftoppm -singlefile -scale-to 2400 -png bitpack.pdf bitpack
```
