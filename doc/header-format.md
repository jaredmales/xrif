# XRIF header formats {#xrif_header_formats}

The current writer emits **version 1**. The reader accepts version 0 and version 1. Both retain four unsigned 32-bit axes: width, height, depth, and frames. Their products and byte sizes are checked against `UINT64_MAX` and the host's `SIZE_MAX` before use.

The compressed-length field describes the **entire payload across all frames**, in bytes, excluding the header. Its maximum representable value is `UINT32_MAX` (4,294,967,295) in version 0 and `UINT64_MAX` (18,446,744,073,709,551,615) in version 1. This is a format limit, not a promise that a host can allocate that amount of memory or a particular codec can process it.

## Byte layouts

Offsets are zero-based and inclusive. These are byte layouts, not C structs; readers and writers must not rely on struct padding or buffer alignment.

| Field | Type | Version 0 bytes | Version 1 bytes |
| --- | --- | --- | --- |
| Magic | Four ASCII bytes `xrif` | 0–3 | 0–3 |
| Protocol version | `uint32_t`, 0 or 1 | 4–7 | 4–7 |
| Total header length / payload offset | `uint32_t` | 8–11, at least 48 | 8–11, at least 56 |
| Width, pixels per row | `uint32_t` | 12–15 | 12–15 |
| Height, rows per plane | `uint32_t` | 16–19 | 16–19 |
| Depth, planes per frame | `uint32_t` | 20–23 | 20–23 |
| Frames | `uint32_t` | 24–27 | 24–27 |
| Element type code | `uint16_t` | 28–29 | 28–29 |
| Difference method | `int16_t` | 30–31 | 30–31 |
| Reorder method | `int16_t` | 32–33 | 32–33 |
| Compression method | `int16_t` | 34–35 | 34–35 |
| Compressed payload length | `uint32_t` in v0; `uint64_t` in v1 | 36–39 | 40–47 |
| MEAN sample limit when present | `uint32_t` | — | 36–39 |
| Codec options | Up to four active bytes | 40–47 | 48–51 |
| Encoder flags | `uint8_t` | — | 52 |
| Reserved | Three zero bytes | — | 53–55 |

Version 0 used the writer's **native byte order** for multi-byte fields and had no endianness marker. Legacy files must therefore be read with the same byte order as their writer. Version 1 defines **little-endian** header integers, with signed fields encoded in two's complement. Its encoder writes reserved and unused option bytes as zero; readers ignore them. This header convention does not convert the image payload's element byte order or make existing reorder algorithms endian-independent.

The version-1 writer emits exactly 56 bytes (`XRIF_HEADER_SIZE`); `XRIF_HEADER_SIZE_V0` is 48. If a header declares an extension, its total length includes that extension, and payload data begins at the declared offset. Readers skip unknown extension bytes after the fixed fields. Header length remains a 32-bit value and is separate from the 64-bit payload length. A caller computing a combined allocation or file offset must also check **header length + payload length** for overflow.

## Codec options

Offsets here are relative to the beginning of the codec options area: byte 40 in version 0 or byte 48 in version 1. Multi-byte options follow the corresponding version's byte order.

| Compression method | Option offset | Type | Meaning |
| --- | --- | --- | --- |
| NONE (-1) | — | — | All option bytes unused |
| LZ4 (100) | 0–1 | `uint16_t` | Acceleration |
| LZ4HC (102) | 0–1 | `uint16_t` | Compression level |
| FastLZ (110) | 0–1 | `uint16_t` | Compression level, 1 or 2 |
| Zstandard (120) | 0–3 | `int32_t` | Compression level, which may be negative |
| zlib (130) | 0 | `uint8_t` | Compression level |
| zlib (130) | 1 | `uint8_t` | Compression strategy |
| HYBRID (140) | — | — | Fixed BITPACK plane mapping, all option bytes unused |
| RICE (150) | — | — | Independent 65,536-sample chunks, all option bytes unused |
| XZ (160) | — | — | One XZ stream, preset 1 and CRC64, all option bytes unused |

Unused option bytes are zero. Write the header after encoding and before changing the settings.

## Version 1 encoder flags

| Bit mask | Meaning |
| --- | --- |
| 1 | AUTO selected the concrete method at bytes 30–31. Query with `xrif_auto_selected` and repeat selection with `xrif_encode_auto`. |
| 2 | Adaptive zlib requested. The decoder still uses ordinary inflate. |
| 4 | Bytes 36–39 hold the MEAN limit. Zero uses all frames. Other values use the smaller of the limit and frame count. |
| 8 | MEAN requested for one image. The concrete predictor is PIXELL or PAETH. |

Older headers without these flags restore fixed selection, ordinary zlib and a limit of 100. Ignore unknown flag bits. Runtime settings such as thread count, compression direction and buffer ownership stay local.

MEAN stores one residual per input sample followed by a spatially differenced reference image. The frame count excludes this reference. The decoder reconstructs it from the payload without computing a mean. A single image has no reference.

Codec identifiers and header layouts are independent of build-time codec availability. LZ4/LZ4HC, FastLZ and Rice are bundled. zlib, Zstandard and XZ are optional. The generated `xrif_config.h` reports support through `XRIF_HAVE_ZLIB`, `XRIF_HAVE_ZSTD` and `XRIF_HAVE_XZ`. Header parsing can read metadata for a disabled codec, but selecting that codec or processing its payload returns `XRIF_ERROR_NOTIMPL`; compression-bound queries return zero. Do not substitute a different codec for the identifier stored in a file.

## Type and method identifiers

| Type code | Element type | Bytes per element |
| --- | --- | --- |
| 1 / 2 | Unsigned / signed 8-bit integer | 1 |
| 3 / 4 | Unsigned / signed 16-bit integer | 2 |
| 5 / 6 | Unsigned / signed 32-bit integer | 4 |
| 7 / 8 | Unsigned / signed 64-bit integer | 8 |
| 9 | Float | 4 |
| 10 | Double | 8 |
| 11 | Complex float | 8 |
| 12 | Complex double | 16 |
| 13 | Half | 2 |

These are size/type identifiers; not every transform supports every element type. Signed and unsigned 16-, 32- and 64-bit integers support temporal and spatial prediction, MEAN and the three packing methods. Rice and hybrid remain 16-bit only.

For 32- and 64-bit packing, preserve frame zero verbatim for FIRST and PREVIOUS0. Interpret the remaining words as two’s-complement residuals and fold them into unsigned integers (0, −1, +1, −2, +2 maps to 0, 1, 2, 3, 4). Split each word from least to most significant into fields of 8, 4 or 1 bits for BYTEPACK, RENIBBLE or BITPACK. Each field occupies a consecutive plane of ceil(samples × field bits / 8) bytes, with earlier samples in the lower bits. Zero unused bits and pad the full working image by 0, 1 or 7 words respectively, including any partial group in that allowance. This replaces an incomplete 32-bit byte encoder which lacked an inverse.

| Difference value | Meaning |
| --- | --- |
| -1 | NONE |
| 100 | PREVIOUS0: previous-frame reference, first frame left unchanged (deprecated) |
| 101 | PREVIOUS: previous-frame reference with first-frame pixelL differencing |
| 200 | FIRST: first-frame reference |
| 210 | MEAN with a stored PIXELL reference |
| 211 | MEAN with a stored PAETH reference |
| 300 | PIXEL0: preceding-pixel differencing |
| 310 | PIXELL: row/column differencing |
| 320 | PAETH within each integer plane |
| 400 | TIMESPEC: changes in timestamp intervals |

### Paeth prediction

Predict each pixel using whichever of left, above and upper left is closest to left + above − upper left in the declared sample domain, resolving ties in that order. Use zero at the origin and the only available neighbor along either edge. Residuals wrap modulo the sample width. Reset at each depth plane and frame. Method 211 uses this rule only on the mean image. Distinct method IDs prevent readers limited to method 210 from interpreting Paeth residuals as PIXELL.

### Timestamp records

Method 400 uses UINT64 with height and depth one. Each frame holds one record. An odd width indicates a leading modulo-2⁶⁴ counter. Remaining words are pairs of two’s-complement seconds and normalized nanoseconds in [0, 10⁹). Width two represents a timestamp vector. Width five represents a frame counter and acquisition and write timestamps.

Leave record zero intact. Subtract the previous record from each subsequent record, then subtract the previous interval from each interval after the first. Use modulo-2⁶⁴ seconds with base-10⁹ carry and borrow. In records after zero, move fractional parts of at least 500,000,000 ns into [−500,000,000, 500,000,000) by incrementing the seconds field and subtracting a billion nanoseconds. When packing, visit all frames of one field before the next field. NONE keeps record order. Reverse these steps for decoding.

### Reordering

| Reorder value | Meaning |
| --- | --- |
| -1 | NONE |
| 100 | BYTEPACK |
| 200 | BYTEPACK_RENIBBLE |
| 300 | BITPACK (16-bit integer planes) |

Use the named `XRIF_*_DEFAULT` constants for default methods; they alias actual method identifiers. Configuration setters report `XRIF_ERROR_BADARG` for numeric `0`. Processing dispatchers retain the legacy interpretation of `0` as a default method; **it does not mean NONE**. Writers should serialize the configured method identifiers shown above.

## Hybrid BITPACK payload

Method 140 requires BITPACK with signed or unsigned 16-bit integers and a build with both zlib and Zstandard. It uses the existing version-1 header. Older readers need explicit support for method 140 to decode these files. The zlib, adaptive zlib and Zstandard settings on the handle do not affect this method.

The payload starts with 16 little-endian unsigned 64-bit lengths in plane order. A verbatim first frame follows the directory for FIRST and PREVIOUS0. All other predictors have an empty prefix. The next 16 slices contain the planes in ascending order. Literal trailing padding ends the payload.

Compute the plane stride in bytes by subtracting the prefix length from the padded BITPACK extent, dividing by 32 with integer truncation, then multiplying by two. The remaining bytes after 16 strides are the trailing padding. Each uncompressed plane includes its own padding. A length equal to the stride means literal storage. A shorter length identifies one complete stream of the codec assigned below. Zero is valid only for a zero stride.

| Plane | Encoding when shorter than the stride |
| --- | --- |
| 0 (sign), 4–9 | One zlib stream, written with level 6 and Z_RLE |
| 1–3 | Always literal |
| 10–15 | One Zstandard frame, written with level −1 |

The encoder may store a plane literally based on a sample of its bytes or after a compression attempt fails to shrink it. Decoders use only the stored length and plane index to select the decoding path.

The 128-byte directory, prefix, 16 stored lengths and trailing padding must exactly account for the compressed size. The maximum payload is the padded BITPACK extent plus 128 bytes and must fit in PTRDIFF_MAX. Decoders validate lengths before decoding any plane, require one stride of output per plane and reject trailing stream bytes. Literal bytes have no checksum.

## Chunked Rice payload

Method 150 uses signed or unsigned 16-bit integers with difference and reorder both set to NONE (−1). It uses the version-1 header. Readers need support for this method to decode the payload. The method requires no external library, direction setting or separate restart index.

Flatten the cube in sample order and split the N samples into C = ceil(N / 65536) chunks. Only the last chunk may be short. Chunk boundaries are independent of rows, frames and worker count.

1. Read C unsigned 32-bit little-endian byte lengths at offset zero of the payload.
2. Starting at byte 4 × C, read the C streams in order. Each length includes the stream's initial sample and final padding. There are no gaps or trailing bytes.
3. Decode each 16-bit Rice stream in blocks of up to 32 samples. Each stream starts with its own big-endian 16-bit predictor, followed by the blocks in most-significant-bit order. The first difference is zero. Differences wrap modulo 65,536 for both sample types. The final byte has zero to seven low zero padding bits.

The predictor initializes the stream without emitting a sample. Read a four-bit selector for each block. Selector 0 gives all zero differences without further bits. Selector 15 stores each folded difference as a 16-bit literal. Otherwise set `k = selector - 1`. For each difference count zeros up to and consume the next one bit to obtain the quotient `q`, then read `k` bits for the remainder. The folded value is `u = (q << k) + remainder`. An even value gives difference `u / 2` and an odd value gives `-(u + 1) / 2`. Add the difference to the predictor modulo 65,536, emit that sample and use it as the next predictor. The first zero difference counts toward the first block. Only the last block can contain fewer than 32 samples.

A chunk of M samples occupies at least 2 + ceil(M / 64) bytes and at most 2 + 2 × M + ceil(M / 64) bytes. Validate every length and the total before decoding. The decoder rejects truncated codes, differences outside the 16-bit folded range, nonzero initial differences, nonzero padding and extra bytes. There is no checksum. Each chunk is an independent CFITSIO-compatible Rice stream. The enclosing XRIF payload includes the directory even for one chunk.

For example, the samples 100, 101, 99, 102 produce the nine bytes `05 00 00 00 00 64 29 31 00`. The first four bytes give the length of the five-byte stream.

## Sizes, codec limits, and failure behavior

Uncompressed bytes are `width × height × depth × frames × xrif_typesize(typecode)`. Each axis must be nonzero. Products and padding calculations use checked arithmetic; `xrif_set_size` returns `XRIF_ERROR_INVALID_SIZE` instead of wrapping if a result exceeds `min(UINT64_MAX, SIZE_MAX)`. It preserves the handle on failure and does not allocate or resize buffers on success. A 32-bit host rejects sizes that need a wider address space.

`xrif_set_size` is codec-independent. Subsequent method-bound queries return zero for invalid or unsupported sizes; allocation/processing rejects them before a codec receives narrowed arguments. NONE/BYTEPACK reorder capacity is the raw size except for the Rice scratch space described below. RENIBBLE uses `frame_bytes × (frames + 1)`; BITPACK's existing capacity formula is `max(frame_bytes, 16) × (frames + 1)`. These padded lengths, not just the raw length, feed the codec bound.

- **LZ4/LZ4HC:** one block is limited to bundled `LZ4_MAX_INPUT_SIZE` (2,113,929,216 input bytes). The API uses signed `int` lengths. XRIF does not add a chunked LZ4 container.
- **FastLZ:** signed `int` input/output limits apply, including the worst-case output bound. For inputs below the bundled API's documented 16-byte minimum, XRIF writes the same literal-run encoding directly, preserving tiny-image support without calling the backend on an unsupported length. Output capacity is at least 66 bytes and at least input plus 5% rounded upward.
- **zlib:** XRIF uses a single zlib stream. The ordinary encoder and decoder use windows of at most `UINT_MAX` bytes and maintain wide totals between calls. The optional adaptive encoder assembles byte-aligned DEFLATE fragments under one zlib header and one Adler-32 trailer. Version 1 records the adaptive preference. Worker count remains local. The serialized level and strategy still describe the configured zlib compressor. The bound query must fit `uLong`, `size_t`, and the checked 64-bit bound arithmetic. On ordinary 64-bit Linux this permits streams larger than 4 GiB.
- **Zstandard:** uses its native `size_t` interface and checked `ZSTD_compressBound` result. Backend size/object limits still apply; data calls reject extents exceeding `PTRDIFF_MAX`.
- **XZ (160)** encodes the entire reordered buffer. Reserve `lzma_stream_buffer_bound` bytes for output. Decoders require exactly one complete stream consuming all input and reproducing the expected reordered byte count. The liblzma decoder memory limit is 64 MiB.
- **Rice (150)** requires a compressed bound of 2 × N + ceil(N / 64) + 6 × C bytes within PTRDIFF_MAX. Only per-chunk lengths use the codec's signed `int` interface. The reordered buffer reserves the same bound for scratch. Full encode/decode with separate compressed storage can omit this buffer. Staged compression and decompression require it and operate on the first 2 × N pixel bytes. For more than 64 chunks the codec allocates a temporary table of C + 1 offsets of type `size_t`.
- **NONE:** uses the checked representation size without a codec-imposed 32-bit limit.

Buffer capacities describe actual caller-provided allocations. They must be truthful even for metadata that is numerically representable. Insufficient buffer capacity returns `XRIF_ERROR_INSUFFICIENT_SIZE` before traversal/copying; allocation failure returns `XRIF_ERROR_MALLOC`. Individual failed buffer replacements retain the previous storage and ownership. A multi-buffer allocation that runs out of memory after making progress remains safely destructible but is not transactionally rolled back.

## API migration and compatibility

Recompile callers and allocate header storage with `XRIF_HEADER_SIZE`, replacing any hard-coded 48-byte buffers. The existing C struct layout and function signatures remain intact, but the default emitted wire format changes. Old libraries reject version 1 with `XRIF_ERROR_WRONGVERSION`. The current writer does not offer version-0 output.

Prefer `xrif_write_header_sized(header, capacity, handle)` and `xrif_read_header_sized(handle, &header_size, header, available)` for new code. They accept unaligned buffers and check capacity before reading/writing fields. The reader validates magic, version, declared length, type, geometry, and compressed-length host representability before updating state. It leaves both the handle and `header_size` unchanged on failure. The writer leaves its destination unchanged on validation failure. Neither function accesses the payload.

The original `xrif_write_header` requires `XRIF_HEADER_SIZE` writable bytes. The original `xrif_read_header` requires the entire declared header to be readable; its signature cannot check the allocation length. Code reading from a file can first read the common 12-byte prefix, validate version and declared header length, then read the rest of that header before calling the sized reader. Do not assume every header is 56 bytes when reading old files.

Reading metadata updates dimensions, type, derived raw size, methods, and codec options. It preserves existing buffers, ownership, codec contexts, and direction. Configure decompression with `xrif_set_compress_direction(handle, XRIF_DIRECTION_DECOMPRESS)` before decoding with zlib, Zstandard or HYBRID, and allocate/check buffers for the newly loaded sizes.

Before decoding, verify that the entire declared payload was actually read into the selected source buffer. Its allocation capacity and the header's payload length are separate from the number of bytes received; a successful header read or sufficient allocation does not detect a short file/socket read. XRIF checks the declared length against source capacity, then the codec parses those bytes. A malformed payload can leave partial decoded output even when decoding returns an error.
