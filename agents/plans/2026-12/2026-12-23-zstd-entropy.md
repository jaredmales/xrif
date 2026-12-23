# Reusing Zstandard entropy tables on XRIF camera data

## Plan

The [dictionary experiment](2026-12-23-zstd-dictionaries.md) found that reusing a full dictionary slowed single-image encoding. Test whether just the Huffman table for literals and the finite state entropy (FSE) tables for sequence codes can save work without adding dictionary match searches.

1. Establish how often ordinary Zstandard repeats tables within a message. Count the modes in the emitted blocks.
2. Train on earlier XRIF-transformed images only. Use the public Zstandard dictionary finalizer with empty match content. Measure its table header and padding, prepare the objects once and test the ordinary encoder with that small dictionary.
3. Isolate table initialization from dictionary matching in a disposable Zstandard 1.5.7 build. Test its ordinary selection policy, early Huffman reuse, FSE reuse and their combination. Also test whether preferring tables from earlier blocks helps without any external dictionary.
4. Benchmark paired whole XRIF calls for individual images and cubes, account for storage and decode time, and check held-out pixels with an unmodified decoder. Compare to an unmodified encoder and test multiple settings. Keep the library and installed dependencies unchanged.

Only a successful round trip with the required decoder counts. A table may lack symbols or stop representing the source well. Keep validity checks, measure payload penalties and distinguish an ordinary library feature from results requiring an experimental encoder. No production format change is proposed.

## Results

**At XRIF's default level, reusing sequence tables helped independent camera images most.** For 256 separate `camwfs` images the experimental encoder cut time by 8.18% and the unchanged decoder cut time by 6.57%. The 145-byte file paid for itself after about six images at the observed average saving. For a single 256-image cube, the same policy saved 3.21% encode time at a 0.20% storage cost, with essentially unchanged decode time.

The following results use previous-frame differencing and bytepack. All batch times cover 256 held-out images. Each row compares two paths through the same experimental binary at level `-1`. Positive time changes mean slower. Storage change includes a single saved file and all frame IDs.

| Camera | Images per message | Saved bytes | Encode ms, ordinary → fast FSE | Paired change (middle 50%) | Decode change | Net bytes |
|---|---:|---:|---:|---:|---:|---:|
| camwfs | 1 | 145 | 9.86 → 9.05 | -8.18% (-8.63 to -8.05%) | -6.57% | -6,851 |
| camwfs | 16 | 147 | 7.14 → 6.81 | -4.88% (-5.77 to -4.14%) | -2.57% | +8,402 |
| camwfs | 256 | 142 | 7.55 → 7.31 | -3.21% (-4.10 to -2.10%) | +0.02% | +8,429 |
| aol0 | 1 | 187 | 5.04 → 4.52 | -10.75% (-11.25 to -10.26%) | -6.20% | -7,713 |
| aol0 | 16 | 184 | 4.59 → 4.39 | -3.92% (-4.67 to -2.92%) | -2.71% | +335 |
| aol0 | 256 | 166 | 5.21 → 5.09 | -3.39% (-3.51 to -2.17%) | -1.01% | +978 |

### Where the gain came from

On individual `camwfs` images, ordinary level `-1` wrote 256 new tables for each of the three sequence code types. It used no Huffman-coded literal sections. In the experimental path, all 768 sequence tables used the repeat encoding. The first block of each independent message references the saved tables.

| Level −1, 256 single images | Encode ms | Paired time change | Payload bytes |
|---|---:|---:|---:|
| Ordinary | 9.862 | — | 4,501,220 |
| Tiny dictionary via normal API | 11.249 | +13.87% | 4,505,409 |
| Initialize just the tables, ordinary choices | 9.919 | +0.21% | 4,502,244 |
| Prefer repeating valid sequence tables | 9.345 | −5.17% | 4,494,224 |
| Also skip recounting valid length symbols | 9.048 | −8.18% | 4,494,224 |

The ordinary API path still processes a dictionary. The unmodified shared library independently measured +18.63% for one image and +0.27% for a cube. Just seeding the experimental encoder was also insufficient. On the [fast Zstandard path](https://github.com/facebook/zstd/blob/v1.5.7/lib/compress/zstd_compress_sequences.c), the usual repeat heuristic has a sequence-count cutoff. Lifting it for valid tables gave the first improvement. Skipping two histograms when all symbols were covered saved more time. All 15 primary cases produced byte-identical frames with and without the histogram shortcut when the same repeat policy was selected.

### Level 3 and the block splitter

For a 256-image `camwfs` cube at level 3, the combination of early Huffman and fast FSE reuse cut encoding time by 25.63% (12.33 → 9.14 ms) and decoding time by 12.69%, adding 17,317 bytes including the saved tables. The block count also dropped from 305 to 57. A [Zstandard block splitting decision](https://github.com/facebook/zstd/blob/v1.5.7/lib/compress/zstd_compress.c) depends on how much earlier blocks saved. Two controls separate these effects.

- With the first splitter disabled for both paths, the custom encoder saved **4.31%** (8.95 → 8.56 ms), adding 6,049 bytes. Both outputs had 57 blocks.
- On unmodified, statically linked Zstandard 1.5.7, changing only `ZSTD_c_blockSplitterLevel` from automatic to 1 saved **26.33%** (12.34 → 9.11 ms) and cut decode time by 7.03%. Payload increased from 4,127,536 to 4,138,804 bytes (+0.27%). No dictionary was required. At level −1 this setting left output unchanged and the timing difference was within variation. The setting is part of the [experimental static API](https://github.com/facebook/zstd/blob/v1.5.7/lib/zstd.h).

The level 3 result depends strongly on this data layout. For the same 256 held-out camwfs images, the unmodified static encoder at level −1 took 7.84 ms to encode and 4.72 ms to decode, with a payload of 4,222,556 bytes (57.27% of input). Level 3 with the first splitter off took 9.11 ms and 4.41 ms respectively, with 4,138,804 bytes (56.14%). Comparing those separate medians, encoding took 16.2% longer, decoding took 6.5% less time and the payload was 1.98% smaller. At level 1 the combined shortcut cut single-image encoding time by 23.19% but increased decoding time by 14.16%. An application with frequent reads should consider both costs.

## Method and validation

- Linux, i9-12900HK, CPU 4, GCC 15.2, C11 Release XRIF at `ab96ba0`, Zstandard 1.5.7. No internal XRIF parallelism. Use the first 256 images for training and last 256 for testing from the two 120×120 FITS recordings in the [benchmark data inventory](2026-12-22-handle-benchmarks.md). Each camera, transform, level and group size has a separate table set. No images overlap. This tests a single recording per camera, not stability across nights or detector settings.
- Run XRIF differencing and reordering on training messages, split at 128 KiB boundaries and call `ZDICT_finalizeDictionary` with empty custom content and an explicit, distinct ID per configuration. The files contain magic, ID, entropy tables, standard offsets 1, 4 and 8, and eight padding bytes. Verify the offsets and padding. Prepare the encoder and decoder objects once. The pure table path gives the encoder no match history. The unmodified decoder receives the exact saved dictionary. A frame using it needs that dictionary later.
- Rotate and reverse mode order across 18 paired rounds on the same two handles. Exclude one warm-up per mode, training, file I/O, object preparation, input copies, reference changes and verification. Timing includes initializing encoder state on each message. Calculate quartiles of per-round percentage changes relative to the same round's ordinary path. Times are separate medians.
- All 360,373 message round trips including warm-ups matched the original pixels across 187 result rows. The installed `zstd` CLI decoded all captured warm-up batches to the same transformed bytes as their ordinary controls. The parser counts [Zstandard block and symbol modes](https://github.com/facebook/zstd/blob/v1.5.7/doc/zstd_compression_format.md). Repeat counts include reuse within the frame and from the dictionary. Basic and RLE codes are excluded from the new/repeat columns.
- Ordinary and minimal-dictionary frames in the four shared-library controls matched their experimental-build counterparts byte-for-byte. The two splitter settings in the unmodified static build matched their respective ordinary experimental controls. The experimental encoder and driver passed focused AddressSanitizer and UndefinedBehaviorSanitizer runs for 1 and 256 images per message at levels −1 and 3. XRIF itself used its existing Release build. The regular dictionary driver also compiled and reproduced the original 8,443,750-byte full `camwfs` payload.

## Experiment files and limitations

[All 187 results](../../../experiments/zstd-dictionaries/entropy.csv) include elapsed and codec-only times, paired quartiles, storage deltas and block counts. Reorder 100 is bytepack and 200 is bytepack with renibble. `images` counts images per message. `delta` is the payload change and `net` adds one file. Runs are `final` (main), `fixed` (first splitter off), `stock` (unmodified shared library) and `splitter` (unmodified static library).

| Mode | Behavior |
|---|---|
| plain | Ordinary encoder |
| minimal | Prepared small dictionary through the public API |
| seed | Initialize only entropy state and ID, use normal table selection |
| huf | Seed, then prefer a valid previous Huffman table early |
| fse | Seed, then prefer repeating valid sequence tables even for long sequence lists |
| both | Combine huf and fse |
| within | Prefer earlier Huffman tables within the message, no external file |
| fast_fse, fast_both | Corresponding FSE policies with counting skipped for fully valid literal-length and match-length tables |
| unsplit | Disable the first splitter without any table changes |

The [encoder patch](../../../experiments/zstd-dictionaries/entropy.patch) is a single-threaded research instrument with process-global switches. It is unsuitable for a production library. The driver checks full round trips, and the shortcut leaves offset counting and the normal fallbacks for tables with incomplete coverage intact. Avoid maintaining a fork for cube compression based on this result. For single-image throughput, repeat with independent recordings and test distribution drift before considering a supported encoder option. Any stored-table scheme also needs to address the [dictionary identity issue](2026-12-23-zstd-dictionaries.md#dictionary-identity-and-validation).

## Reproduction

Use the same Release XRIF build as the [dictionary experiment](2026-12-23-zstd-dictionaries.md#method-and-reproduction). The commands assume Bash, CFITSIO, the Zstandard 1.5.7 CLI, headers and static archive, Python 3 and the two local FITS files. Set `build` to the CMake binary directory. Set `archive` to the [upstream 1.5.7 source tarball](https://codeload.github.com/facebook/zstd/tar.gz/refs/tags/v1.5.7). Use a fresh directory and a CPU available on the test host.

```bash
set -e
work=$(mktemp -d)
exp=experiments/zstd-dictionaries
tar -xf "$archive" --strip-components=1 -C "$work"
patch -p1 -d "$work" < "$exp/entropy.patch"
make -C "$work/lib" -j6 libzstd.a
compile=(cc -O3 -std=c11 -DXRIF_ENTROPY -Isrc -I"$build/include/xrif" -I"$work/lib"
         "$exp/measure.c" "$build/src/libxrif.a")
deps=(-lcfitsio -fopenmp -lz -lm)
"${compile[@]}" "$work/lib/libzstd.a" "${deps[@]}" -o "$work/probe"
"${compile[@]}" -DZSTD_STATIC_LINKING_ONLY -DXRIF_FIXED_BLOCKS "$work/lib/libzstd.a" "${deps[@]}" -o "$work/fixed-probe"
"${compile[@]}" -DXRIF_STOCK -lzstd "${deps[@]}" -o "$work/stock-probe"
"${compile[@]}" -DXRIF_STOCK -DZSTD_STATIC_LINKING_ONLY "$(cc -print-file-name=libzstd.a)" "${deps[@]}" -o "$work/splitter-probe"
taskset -c 4 python3 "$exp/run_entropy.py" "$work/probe" benchmarks/data "$work/final"
for mode in fixed stock splitter
do
    taskset -c 4 python3 "$exp/run_entropy.py" "$work/$mode-probe" benchmarks/data "$work/$mode" control
done
python3 "$exp/summarize_entropy.py" "$work"/{final,fixed,stock,splitter} > "$work/entropy.csv"
```

The benchmark-only additions are in [measure.c](../../../experiments/zstd-dictionaries/measure.c), [entropy.h](../../../experiments/zstd-dictionaries/entropy.h), [run_entropy.py](../../../experiments/zstd-dictionaries/run_entropy.py) and [summarize_entropy.py](../../../experiments/zstd-dictionaries/summarize_entropy.py). The stored CSV contains aggregates. Captured frames, timing batches, table files and disposable builds remain outside version control.
