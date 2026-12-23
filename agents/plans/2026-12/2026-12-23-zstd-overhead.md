# Counting storage overhead in ordinary XRIF and Zstandard streams

## Question and approach

Measure the bytes actually serialized for entropy tables and framing without a saved dictionary. Use ordinary XRIF at `ab96ba0`, previous-frame differencing, bytepack and Zstandard level −1. Include levels 1 and 3 for comparison. Keep the library, external dependencies and original FITS files unchanged.

1. Encode the benchmark cubes and group the same camera images into different numbers of independent messages. Write and read one version-1 XRIF header per message. Validate every round trip and compare full-cube payload sizes with the earlier benchmarks.
2. Inspect each ordinary Zstandard frame and block. Use the matching Zstandard table readers to measure serialized Huffman and FSE descriptions. Count frame and block headers, literals and sequence headers, jump tables and any other control bytes separately. Include raw blocks, repeat tables, one-symbol codes and zero-sequence cases. Verify all bytes reconcile to the serialized length.
3. Report both the entropy-only fraction and the total explicit metadata fraction of the saved records. Distinguish repetitions of headers and tables from changes in compressed data due to message boundaries. Avoid treating the measured overhead as recoverable savings. Exclude filesystem allocation, other containers and in-memory workspace.

## Results

**Explicit metadata was under 0.05% of every full cube** with ordinary Zstandard at XRIF's default Zstandard level. XRIF defaults to LZ4 when no codec is selected. All measurements here explicitly select Zstandard, use no external dictionary and include one 56-byte XRIF version-1 header per independent record. No filesystem or container costs are included.

| Complete input, one record | Saved bytes | Entropy tables | Zstd framing | XRIF | Total metadata | % saved |
|---|---:|---:|---:|---:|---:|---:|
| camwfs, 120×120×512 | 8,443,806 | 2,818 | 635 | 56 | 3,509 | 0.0416% |
| aol0, 120×120×30,000 | 460,893,190 | 180,487 | 36,272 | 56 | 216,815 | 0.0470% |
| camsci1, 1024×1024×512 | 584,057,910 | 207,656 | 45,112 | 56 | 252,824 | 0.0433% |

### Where the camwfs bytes went

The full 512-image cube started at 14,745,600 bytes. At level −1 the compressed payload was 8,443,750 bytes. Its entropy tables occupied 0.0334% of the saved record. No Huffman descriptions or dictionary ID were present.

| Component | Bytes |
|---|---:|
| XRIF header | 56 |
| Zstandard frame header | 10 |
| 113 block headers | 339 |
| Literal section headers | 115 |
| Sequence counts and mode descriptors | 171 |
| FSE literal length tables | 260 |
| FSE offset tables | 741 |
| FSE match length tables | 1,817 |
| **Metadata subtotal** | **3,509** |
| Verbatim block data | 7,340,032 |
| Literals inside compressed blocks | 210,715 |
| Sequence bitstreams | 889,550 |
| **Saved bytes** | **8,443,806** |

Including the 272 stop and padding bits inside the coded streams adds 34 byte-equivalents to the overhead estimate, bringing it to 0.0420%. Those bits are already in the file size. The encoded sequence values carry the information needed to reconstruct matches, so they count as data. The estimates do not measure distance from a theoretical compression limit.

The first 56 blocks stored 7,340,032 bytes verbatim. The probe compared those bytes to the start of the reordered buffer. On this little-endian host, [XRIF bytepack](../../../src/xrif_reorder_bytepack.c) places the low byte of each differenced sample first. This prefix accounts for **86.93% of the saved file** and covers 99.56% of the low-byte plane. The corresponding prefix shares were 93.71% for aol0 and 91.92% for camsci1. Verbatim data is not overhead. Whether another predictor could compress it better is a separate question.

### Record size

The same 512 camwfs images were serialized in every row, resetting the previous-frame transform at each record boundary.

| Images per record | Records | Saved bytes | Table bytes | All metadata bytes | % saved |
|---:|---:|---:|---:|---:|---:|
| 1 | 512 | 9,031,330 | 23,271 | 60,135 | 0.6658% |
| 2 | 256 | 8,744,675 | 12,599 | 31,031 | 0.3549% |
| 4 | 128 | 8,658,738 | 6,500 | 15,972 | 0.1845% |
| 8 | 64 | 8,571,985 | 5,943 | 11,191 | 0.1306% |
| 16 | 32 | 8,492,163 | 4,830 | 7,806 | 0.0919% |
| 32 | 16 | 8,469,085 | 3,796 | 5,652 | 0.0667% |
| 64 | 8 | 8,452,757 | 3,108 | 4,324 | 0.0512% |
| 128 | 4 | 8,447,665 | 2,956 | 3,872 | 0.0458% |
| 256 | 2 | 8,445,223 | 2,864 | 3,630 | 0.0430% |
| 512 | 1 | 8,443,806 | 2,818 | 3,509 | 0.0416% |

One record per image averaged 117.45 bytes of metadata. Combining 512 records into one saved 587,524 bytes. Of that, 56,626 bytes (9.64%) came from reduced metadata and 530,898 from the change in encoded data. This includes changes to differencing, reordering and compression at message boundaries. The contributions of those three effects were not isolated. Grouping did not always reduce file size. The science cube was 190,728 bytes smaller in separate single-image records despite their extra headers.

At levels 1 and 3, the full camwfs cube had 4,214 and 5,777 bytes of metadata respectively (0.051% and 0.070%). At level −1, renibble and bitpack brought metadata down to 2,082 and 1,755 bytes. The [complete CSV](../../../experiments/zstd-dictionaries/overhead.csv) includes all 38 configurations.

### Interpretation

Even eliminating every table description without affecting the coded data would save only 2,818 bytes on the ordinary camwfs cube. Actual table reuse can change the encoded lengths or require additional metadata. Its [measured CPU effects](2026-12-23-zstd-entropy.md) are more significant. For further size improvements, investigate the sample distribution and predictability of the low-byte plane first.

## Method and checks

- Use the complete [local recordings](2026-12-22-handle-benchmarks.md#method-and-validation), with the same FITS scaling, 16-bit samples and previous-frame differencing. No training or held-out subset is needed. The experiment uses stock Zstandard 1.5.7. Reorder codes 100, 200 and 300 denote bytepack, renibble and bitpack.
- [measure.c](../../../experiments/zstd-dictionaries/measure.c) and [overhead.h](../../../experiments/zstd-dictionaries/overhead.h) write and parse the XRIF header, verify the Zstandard frame extent, and count each block's fields using the [Zstandard frame format](https://github.com/facebook/zstd/blob/v1.5.7/doc/zstd_compression_format.md). The implementation uses `HUF_readStats` for Huffman descriptions and `FSE_readNCount` for the sequence tables. RLE sequence codes use one explicit symbol. Repeated and predefined tables consume zero table bytes. Mode selectors count as framing. Frame checksums, if present, and jump tables are also framing.
- [overhead.py](../../../experiments/zstd-dictionaries/overhead.py) aggregates per record. All size columns use bytes except `end_bits`, which counts stop bits and high-bit padding in the Huffman literal and FSE sequence streams. This subset is included only once in the file total. `raw_prefix` is a subset of `raw_blocks`. The latter also counts the single stored value of an RLE block. Percentage columns use the entire saved size as denominator.
- All 35,492 records decoded byte-for-byte. Counts reconciled to each record and all three full-cube payload sizes matched the earlier no-dictionary measurements. A separate local build used GNU linker wrappers to tally the bytes consumed by `FSE_readNCount` and `HUF_readStats_wksp` only during `xrif_decode`. Both totals agreed with the parser in every configuration. Focused ASan and UBSan driver runs passed for single images and full camwfs cubes at all three levels and for the full bitpack cube. The linked libraries were uninstrumented.

## Reproduction

Use the same Release XRIF build as the [dictionary experiments](2026-12-23-zstd-dictionaries.md#method-and-reproduction). Set `build` to that CMake binary directory and `zstd` to the unmodified Zstandard 1.5.7 source root. The table readers require matching internal headers and a static Zstandard library. No experimental encoder patch is involved.

```bash
out=$(mktemp -d)
exp=experiments/zstd-dictionaries
make -C "$zstd/lib" -j6 libzstd.a
cc -std=c11 -O3 -Wall -Wextra -Werror -DZSTD_STATIC_LINKING_ONLY -DXRIF_OVERHEAD \
    -I"$zstd/lib" -Isrc -I"$build/include/xrif" "$exp/measure.c" \
    "$build/src/libxrif.a" "$zstd/lib/libzstd.a" -lcfitsio -lz -fopenmp -lm -o "$out/measure"
python3 "$exp/overhead.py" "$out/measure" benchmarks/data > "$out/overhead.csv"
```
