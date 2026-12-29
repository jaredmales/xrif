# Default to MEAN-100 for 16-bit series

## Decision

The [native MEAN measurements](2026-12-27-native-mean.md) motivated making the sampled predictor the fixed default. The camera comparisons used BITPACK. Results depend on the data, stack length, packing method and codec. Short series can cost more bytes because MEAN stores an extra image.

## Implementation and compatibility

- Resolve the default on initialization, reset, predictor configuration and successful resizing. For INT16 and UINT16 average up to 100 evenly spaced frames. Zero selects the full stack. A single image uses PIXELL. Other sample types keep PREVIOUS.
- Keep the library's BYTEPACK and LZ4 defaults. The benchmark runner and sweep use their existing BITPACK convention for MEAN. Keep explicit comparison cases and Rice settings independent of the default.
- Track default selection privately so changing type can restore MEAN without overriding an explicit PREVIOUS, an AUTO result or a method read from a file.
- Keep existing method numbers and the legacy zero-method interpretation. Existing data remains readable. Writers targeting pre-MEAN readers must choose PREVIOUS explicitly. New multi-frame MEAN payloads use method 210 and need a reader that supports it.
- Size buffers after selecting the method and dimensions. Use the minimum capacity APIs or xrif_allocate because MEAN needs workspace beyond the original image bytes.

## Verification

Test fresh and reset handles, midpoint sampling, single images, changes in type, explicit overrides, header round trips and old-reader compatibility. Exercise default benchmark runs, worker counts, C11 and C++17 consumers and sanitizer builds.

### Results

- All 28 Release tests passed. All 20 smoke sweep cases passed. The serial C11 build with a single handle passed all four selected benchmark and MEAN tests. Native and scalar ASan/UBSan builds each passed the three selected suites and additional one- and four-worker round trips with leak detection enabled.
- C11 and C++17 callers linked against both static and shared libraries and round-tripped an unconfigured UINT16 stream after setting only its geometry and allocating storage.
- Built the pre-MEAN revision `02a21fc` separately. For a 16 × 1 × 211 UINT16 series, its default file decoded correctly with the new library. The new library with PREVIOUS explicitly selected produced a byte-identical file that the older reader decoded correctly. The old decoder failed on the new default MEAN file.

### Camera check with the library defaults

[Individual runs](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/experiments/mean/default-bytepack.csv) use the Release working tree based on `02a21fc`. Each case used a single handle, one worker, BYTEPACK, LZ4, one warmup and three measured round trips. The runner checked every decoded image and the input fingerprints matched the full camera cubes. Run with `--input fits --file "$cube" --codec lz4 --reorder bytepack --workers 1 --warmup 1 --repeat 3`, first with `--difference previous` and then with the default predictor.

Each change is relative to explicit PREVIOUS in the same build. Times are medians. These measurements cover the three full cubes and do not establish a general speedup for shorter series.

| Cube | Payload change | Encode time change | Decode time change |
|---|---:|---:|---:|
| PWFS1 | −9.2% | −21.9% | −21.7% |
| PWFS2 | −5.2% | −15.2% | −25.0% |
| Science | −11.4% | −43.0% | −43.8% |
