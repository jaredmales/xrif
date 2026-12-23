# Saved Zstandard dictionaries for XRIF camera data

## Question and plan

How much of each existing compressed cube pays for a dictionary? Can a dictionary learned once and reused across later images improve compression speed or storage? Test the current XRIF library at `ab96ba0` without changing its API, file format or the original local benchmarks.

1. Measure the ordinary Zstandard payload, dictionary ID and working context size for the three benchmark FITS cubes. Distinguish a saved dictionary from the encoder's working memory and any tables inside ordinary compressed blocks.
2. Train on an early, disjoint prefix of each recording. Feed the trainer the bytes Zstandard sees after XRIF differencing and reordering. Test a few dictionary capacities, save and reload the results, and measure the actual saved bytes, ID overhead and prepared encoder and decoder object sizes.
3. Compare the same later data with and without dictionaries at XRIF's default level. Include independent short messages and large cubes, test alternate reorders and check sensitivity to compression level. Time both the codec and the whole XRIF pipeline with prepared dictionaries. Keep training and preparation costs separate.
4. Alternate the test order, use one pinned core, warm up the handles and verify byte-for-byte decoding. Check frame IDs and the failure mode for an unavailable dictionary. Account for one saved copy when assessing net storage. Record variability, limits of same-recording tests and any follow-up before proposing library changes.

The input files are local. Keep derived binary dictionaries and raw timing logs outside version control. A dictionary may contain fragments of the source images and a dependent frame needs the matching dictionary at decode time.

## Findings

**Reusing a dictionary did not speed up encoding on these data.** For `camwfs` the most effective change was grouping images. The same 256 held-out images took 9.83 ms to encode individually and 7.81 ms as a cube without a dictionary. Grouping also reduced the payload from 4,501,220 to 4,222,556 bytes. This changes latency and allows previous-frame differencing across images, so it is only an option where buffering is acceptable.

### What occupies space

The ordinary full-cube runs used previous-frame differencing and bytepack at level `-1`, the value of `XRIF_ZSTD_LEVEL_DEFAULT` in this revision. One comment describes the default as `1`. The driver checked the actual handle level.

| FITS cube | Dimensions | Raw bytes | Zstandard payload bytes | Dictionary ID bytes |
|---|---|---:|---:|---:|
| camwfs | 120×120×512 | 14,745,600 | 8,443,750 | 0 |
| aol0 | 120×120×30,000 | 864,000,000 | 460,893,134 | 0 |
| camsci1 | 1024×1024×512 | 1,073,741,824 | 584,057,854 | 0 |

XRIF supplies no dictionary in ordinary use. These frames needed **zero bytes of saved dictionary**. The compressed blocks include their own coding information. In memory, Zstandard reported 549,920 bytes for each full-cube encoding context and 95,992 bytes for each decoding context. The context sizes include workspace. They are separate from stored bytes.

With a trained dictionary, every tested Zstandard frame carried a four-byte ID, already counted in the payload. The dictionary file is saved once and may serve many messages. These are the actual sizes for the single-image `camwfs` dictionaries at level `-1`. Each prepared object includes its own copy. The original file buffer was freed before encoding.

| Capacity | Saved bytes | Header within file | Prepared encoder bytes | Prepared decoder bytes |
|---|---:|---:|---:|---:|
| 8 KiB | 8,192 | 104 | 55,872 | 35,544 |
| 32 KiB | 32,768 | 141 | 64,064 | 60,120 |
| 64 KiB | 65,536 | 133 | 96,832 | 92,888 |

A requested capacity is an upper bound. The 32 KiB setting produced a 25,297-byte file for the long science cube. Across all cases the trainer took 0.23–0.64 s per dictionary. The 32 KiB single-image `camwfs` example took 0.277 s to train, then about 60 µs and 16 µs to construct the encoder and decoder objects from memory. These are single setup observations. None were charged to the measured encode or decode times.

### Repeated use on held-out data

Each row compares identical data with and without a prepared dictionary, using a 32 KiB cap at level `-1`. Positive time changes mean slower. Payload change is the marginal storage cost once the dictionary is available. Net storage change includes one copy of the file. An image is one camera exposure. A message is one separately encoded XRIF buffer.

| Cube | Images per message × messages | Encode ms, plain → trained | Encode change | Decode change | Payload change, bytes | Net change, bytes |
|---|---|---:|---:|---:|---:|---:|
| camwfs | 1 × 256 | 9.83 → 11.30 | +14.74% | +6.10% | −16,540 | +16,228 |
| camwfs | 16 × 16 | 7.57 → 8.30 | +9.82% | +1.29% | −1,378 | +31,390 |
| camwfs | 256 × 1 | 7.81 → 7.83 | +0.17% | +3.25% | +4 | +32,772 |
| aol0 | 1 × 256 | 5.04 → 5.64 | +12.05% | −3.88% | +4,774 | +37,542 |
| aol0 | 29,744 × 1 | 632.80 → 635.42 | +0.17% | −0.46% | +39 | +32,807 |
| camsci1 | 508 × 1 | 978.30 → 952.44 | −2.67% | −0.47% | +4 | +25,301 |

- The apparent science-cube speedup did not persist when both paths used the same handles and buffers. Encoding changed by −0.23% (middle half −0.33% to +0.28%). The analogous `camwfs` cube control changed by +0.21% (−1.35% to +1.31%). For both cubes, removing the ID and restoring its two descriptor bits gave identical compressed bytes.
- With 256 individual `camwfs` images the 32 KiB dictionary saved 0.37% of payload. At that average saving it takes about 508 images to recover the file size. The 8 KiB dictionary saved 19,859 payload bytes and 11,667 net bytes, at +18.77% encode time. Whole-image training instead of roughly 8 KiB samples gave similar results.
- At level `1` the 32 KiB single-image control reduced decoding time by 19.64% and increased encoding time by 14.70%. Decoding took 6.02 ms with the dictionary, close to the 5.89 ms ordinary level `-1` result. The 20-pair repeat, whole-image training and shared-context checks showed the same tradeoff.

### Why preparation did not eliminate the overhead

Ordinary Zstandard builds match information as it scans the input. There is no offline training step in the baseline. A prepared dictionary supplies additional candidate matches and initial entropy tables. Each independent message still needs fresh compression state. The first `camwfs` comparison spent 8.90 → 10.36 ms in the compression stage alone, accounting for essentially the entire increase in encode time.

For the fast strategy, [Zstandard 1.5.7 chooses between referencing and copying prepared tables](https://github.com/facebook/zstd/blob/v1.5.7/lib/compress/zstd_compress.c#L2118-L2147) using an 8 KiB cutoff. The 28,800-byte single images fall on the [copy path](https://github.com/facebook/zstd/blob/v1.5.7/lib/compress/zstd_compress.c#L2245-L2267). [Larger inputs can reload dictionary content into the working context](https://github.com/facebook/zstd/blob/v1.5.7/lib/compress/zstd_compress.c#L4849-L4897). Reusing a prepared object avoids rebuilding that object but does not eliminate per-message work.

A separate 24-round static-link experiment used the same saved 32 KiB file and rotated the order of six modes. Each batch encoded 256 independent images on the same handles. The in-place option changes the match search too, so this experiment cannot assign the full time difference to copying alone.

| Mode | Dictionary handling | Median encode ms | Paired change | Total payload bytes |
|---|---|---:|---:|---:|
| 0 | None | 10.10 | — | 4,501,220 |
| 1 | Automatic | 11.45 | +14.31% | 4,484,680 |
| 2 | Force copy | 11.46 | +14.02% | 4,484,680 |
| 3 | Force in-place reference | 10.70 | +6.02% | 4,489,294 |
| 4 | Copy with plain input parameters | 11.50 | +14.04% | 4,484,680 |
| 5 | Reference with plain input parameters | 10.70 | +5.89% | 4,489,294 |

Modes 4 and 5 prepared the dictionary with `ZSTD_getCParams(-1, 28800, 0)`. The extra work remained even with matching parameters. These controls use experimental Zstandard APIs only in the static probe.

### Dictionary identity and validation

All matching-dictionary and ordinary round trips passed. Each configuration also rejected a direct attempt to decompress the first dictionary frame with no dictionary. **A matching numeric ID alone was insufficient.** Two distinct 8 KiB dictionaries trained on the same images with different sample boundaries received ID `1227026552`. Their dictionary headers occupied 104 and 127 bytes. Deliberately swapping them in both directions produced 512 successful `xrif_decode()` calls with incorrect pixels out of 512 attempts. A separate lower-level test with `ZSTD_decompress_usingDict` reported 86 errors and 426 incorrect successful decodes. The APIs used different forms of the decoder dictionary.

If dictionary support is pursued, preserve the exact immutable dictionary for the lifetime of every dependent file, verify its content independently of the Zstandard ID, and validate decoded data. The current XRIF wire format and library were left unchanged. The experiments attach dictionaries directly to privately held codec contexts. An ordinary XRIF reader has no way to obtain these dictionaries from the compressed payload alone.

## Method and reproduction

[The runner, driver and summary script](../../../experiments/zstd-dictionaries/) are independent of the library build. [The CSV](../../../experiments/zstd-dictionaries/results.csv) includes all 44 main rows (three full-cube baselines and 41 comparisons), eight training controls and four shared-context comparisons. Sizes are bytes unless marked otherwise. Times are totals per batch, excluding FITS I/O, copies, verification, dictionary preparation, training and handle setup. Percentages and quartiles use the paired ratios of trained to ordinary times minus one. The raw medians are calculated separately. The shorter `compress` and `decompress` timers come from XRIF. The outer `encode` and `decode` timers use the monotonic clock.

- Linux, i9-12900HK, CPU 4, GCC 15.2, C11 Release, CFITSIO 4.6.3 and Zstandard 1.5.7. XRIF OpenMP execution disabled. Input files are the same three [FITS cubes used for the earlier benchmarks](2026-12-22-handle-benchmarks.md). Read physical 16-bit unsigned samples and pass the bytes as XRIF INT16.
- Train on the first 256 images for each 120×120 camera or the first four 1024×1024 science images. Test the last 256 or 16 images respectively, plus the full remaining suffix for the two large recordings. Only the ordinary full-cube size check includes the training prefix. No dictionary comparison overlaps training and evaluation. A new recording would be needed to assess reuse across nights or changes to camera settings.
- Transform training data in groups of the tested message length, capped at the training prefix length. Split each transformed buffer into approximately equal parts of at most 8,192 bytes for `ZDICT_trainFromBuffer`. In the whole-image controls each 28,800-byte image is one sample. Each configuration reuses one prepared dictionary throughout. The main comparison uses previous-frame differencing and bytepack. The `raw` control skips both transforms.
- Use a warm-up batch and 10 pairs in alternating order, six pairs for the two largest cases and 20 for the sampling controls. Check the full decoded image and frame ID every time. Fresh encoder and decoder handles stay allocated per arm. The shared-context control switches dictionary references outside the timer on a single pair of handles. Focused ASan, UBSan and leak checks passed on the benchmark driver with split, whole-image and shared-context inputs. The linked Release library was uninstrumented.

From the repository root with Zstandard and CFITSIO development files installed, use a fresh output directory. The runner expects the three local FITS files. Adjust CPU affinity to the host. The two longest cases can use about 10 GiB of RAM.

```sh
out=$(mktemp -d)
exp=experiments/zstd-dictionaries
cmake -S . -B "$out/build" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF \
    -DCMAKE_C_STANDARD=11 -DCMAKE_C_EXTENSIONS=OFF -DXRIF_ENABLE_ZLIB=ON -DXRIF_ENABLE_ZSTD=ON
cmake --build "$out/build" -j 6
cc -std=c11 -O3 -Isrc -I"$out/build/include/xrif" "$exp/measure.c" \
    -L"$out/build/src" -Wl,-rpath,"$out/build/src" -lxrif-2 -lcfitsio -lzstd -o "$out/measure"
taskset -c 4 python3 "$exp/run.py" "$out/measure" benchmarks/data "$out/results"
taskset -c 4 python3 "$exp/run.py" "$out/measure" benchmarks/data "$out/control" control
taskset -c 4 python3 "$exp/run.py" "$out/measure" benchmarks/data "$out/shared" shared
python3 "$exp/summarize.py" "$out/results" "$out/control" "$out/shared" > "$out/results.csv"
"$out/measure" --swap benchmarks/data/camwfs_*.fits \
    "$out/control/camwfs_byte_-1_1_256_8/saved.zdict" "$out/control/camwfs_byte_-1_1_256_8_whole/saved.zdict"
cc -std=c11 -O3 -DZSTD_STATIC_LINKING_ONLY -Isrc -I"$out/build/include/xrif" "$exp/measure.c" \
    "$out/build/src/libxrif.a" "$(cc -print-file-name=libzstd.a)" -lcfitsio -fopenmp -lz -lm -o "$out/probe"
taskset -c 4 "$out/probe" --probe benchmarks/data/camwfs_*.fits \
    "$out/control/camwfs_byte_-1_1_256_32/saved.zdict" > "$out/probe.csv"
```

This host used staged Zstandard headers and a static archive with the installed shared library. The swap test intentionally requires two different 8,192-byte files with the same ID. The probe requires a 32,768-byte dictionary and the matching Zstandard static development library. Training output, IDs and timing may vary on other installations. Discard round zero when summarizing the probe.
