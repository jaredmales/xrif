# Hybrid BITPACK codec

## Goal and scope

Test whether the [PWFS2 plane split](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/agents/plans/2026-12/2026-12-25-pwfs2-bitplanes.md) saves encode or decode time while preserving zlib's compression advantage. The split is a fixed policy measured on one cube. It makes no claim to be optimal for other cameras or noise levels.

## Design

- Introduce opt-in compression method 140, HYBRID, for 16-bit integer BITPACK. Require both optional libraries. Keep all earlier methods, header versions and defaults unchanged. Earlier readers cannot decode this new payload. Use the existing generic public API.
- Use independent zlib level 6 Z_RLE streams for planes 0 and 4–9, literal bytes for 1–3 and Zstd level −1 frames for 10–15. Store a plane literally when it does not shrink. Keep the plane length table in the payload to make each plane independently addressable. Preserve all existing BITPACK padding and any verbatim first frame.
- Use separate plane jobs with the handle's parallel setting. Bound compressed storage by the reordered extent plus the directory. Compact results in plane order. Validate all lengths before starting parallel decode.
- Add a benchmark CLI option and verify the complete public pipeline at one and four workers against new adaptive zlib runs on all three camera cubes. Include assembly and direction-independent decode costs. Verify malformed inputs, tiny and odd sizes, worker determinism, header-driven reading, optional builds and sanitizers.

## Implementation

The [codec](../../../src/xrif_compress_hybrid.c) shares the transform's checked layout, the header's little-endian integer helpers and the ordinary zlib adapter's bounded stream transfer. Each parallel encoding job writes only to its own slot in the destination. Ordered compaction moves compressed data left, copying literal planes directly from the source. No additional whole-cube scratch space is needed. Each decode job owns its output plane. Validation precedes decoding and checks that the directory, optional first frame, all slices and the tail exactly fill the payload. Literal regions have no checksum.

The [wire format](../../../doc/header-format.md#hybrid-bitpack-payload) specifies the mapping and stride. Configure BITPACK before selecting HYBRID or choose both in xrif_configure. Call xrif_set_compress_direction before decoding. The [benchmark runner](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/README.md#hybrid-bitpack-compression) exposes the method only with both dependencies.

## Measurements

Used the same i9-12900HK, GCC 15.2 Release build with OpenMP, zlib 1.3.1 and Zstd 1.5.7 for both codecs. The base revision was ea9bf35 plus the adaptive and hybrid changes. Ran full INT16 cubes on AC with the performance profile, using CPU 2 or CPUs 2, 4, 6 and 8. Ran one case at a time, four workers before one and hybrid before adaptive at each count. Used one warm-up and six timed public encode/decode calls per case. The medians are in milliseconds and include transforms. Direction switching, FITS input and verification are outside timing.

Delta is hybrid bytes minus adaptive zlib bytes, excluding the XRIF header and including the hybrid directory. Speedup divides adaptive time by hybrid time with the same worker count.

| Cube | Predictor | Workers | Hybrid bytes | Delta bytes | Hybrid encode | Adaptive encode | Speedup | Hybrid decode | Adaptive decode | Speedup |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|
| PWFS1 | PREVIOUS | 1 | 7,693,965 | +54 | 43.79 | 48.13 | 1.10× | 26.22 | 25.53 | 0.97× |
| PWFS1 | PREVIOUS | 4 | 7,693,965 | +54 | 15.15 | 16.68 | 1.10× | 9.95 | 25.87 | 2.60× |
| PWFS2 | PIXELL | 1 | 400,454,390 | -388,639 | 2546.75 | 3061.73 | 1.20× | 1616.54 | 1848.69 | 1.14× |
| PWFS2 | PIXELL | 4 | 400,454,390 | -388,639 | 954.10 | 977.99 | 1.03× | 564.03 | 1791.30 | 3.18× |
| Science | PIXELL | 1 | 538,668,119 | -52,824 | 3000.35 | 3334.11 | 1.11× | 1750.30 | 2004.06 | 1.14× |
| Science | PIXELL | 4 | 538,668,119 | -52,824 | 1136.09 | 1105.59 | 0.97× | 658.31 | 1961.22 | 2.98× |

The PWFS2 result matches the independent-plane estimate plus 128 bytes. Four-worker decode benefits most because adaptive zlib still uses serial inflate. Four-worker science encode took 2.8% longer and one-worker PWFS1 decode took 2.7% longer. These are sequential measurements on one machine. Repeat with interleaved runs before drawing conclusions from small timing differences. Retain the existing defaults.

## Validation

- All 72 measured round trips verified. Input fingerprints and adaptive payload sizes matched the earlier camera CSVs. Payload sizes agreed between worker counts for every case.
- All 25 Release CTest cases passed. The [hybrid tests](../../../tests/xrif_test_hybrid.c) cover independent stock decoding, literal fallback, preserved padding and prefixes, exact-size borrowed storage, malformed payloads, fresh header readers and byte-identical results across one, two and four workers.
- Focused CLI, decoder bounds, adaptive and hybrid tests passed with zlib disabled, Zstd disabled, and both disabled without OpenMP.
- GCC 15 with OpenMP passed the hybrid and CLI tests under ASan, UBSan and leak detection. Clang 21 without OpenMP also passed those tests plus decoder bounds and adaptive tests. Leak detection ran outside the sandbox because process tracing interferes with LeakSanitizer.
- C11 and C++17 consumers encoded with automatic prediction and decoded through both shared and static libraries. No new public functions or handle fields were needed.
