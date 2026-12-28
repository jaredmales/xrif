# Rice codecs

The standard benchmark uses [ricecomp.c](ricecomp.c). XRIF's [optimized implementation](../../src/optimized_ricecomp.c) and its [private header](../../src/optimized_ricecomp.h) are shared by XRIF and the [paired experiment](../../experiments/rice/README.md). The experiment checks identical single-stream output. XRIF [method 150](../../doc/header-format.md#chunked-rice-payload) writes a length directory and one stream per chunk.

See [How CFITSIO encodes a 16-bit Rice stream](rice.md) for the predictor, block selection, bit layout, worked examples and buffer bound.

## Vendored reference

`ricecomp.c` comes from CFITSIO 4.8.0. Keep [License.txt](License.txt) with the source. Richard White's attribution is in the original file.

The original file's SHA-256 is `6cdfc0c73ab12a547af9b42bf59d2733fc6760119e502e29df8432bb1f7d4623`.

### Local changes to the reference

- Include [the private benchmark header](../rice_codec.h) in place of CFITSIO's internal `fitsio2.h`. It prefixes all six entry points to avoid collisions when linking CFITSIO for FITS input and sends diagnostics to stderr.
- Use unsigned shifts for the 16-bit difference mapping, the 16-bit encoder's local bit buffer and the shared bit writer. The original signed shifts triggered undefined behavior on negative differences and overflowing bit buffers.

The [benchmark adapter](../comparisons.c) calls only the 16-bit routines, with 32 samples per block. It allocates space for the initial sample, all block selectors and the worst-case data bits before encoding. The upstream encoder checks some writes only after emitting them. Recheck this bound and compare encoded bytes and cross-decoding against the unmodified source when updating the codec.
