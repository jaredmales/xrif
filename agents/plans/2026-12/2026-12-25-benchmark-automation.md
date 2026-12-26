# Benchmark automation and integrated Rice comparisons

## Scope and rationale

The [benchmark framework](2026-12-23-benchmark-framework.md) standardized a single verified case. Sweeps still required local shell loops, timing summaries and manual joins. The camera figures compared stock Rice with a prototype whose four-worker decoder needed a separate restart index. The [production codec](2026-12-25-chunked-rice.md) now carries everything needed for independent decoding.

Keep the opt-in C11 runner as the measurement boundary. Put case selection, revision pairing, summaries and plotting in optional Python scripts. Retain stock CFITSIO Rice as the single-worker denominator. Retire the indexed series and use the public XRIF encoder and decoder at both worker counts. Keep the shared optimized stream code used by method 150 and the separate byte-compatibility experiment. The historical measurements through commit `1b22fdf` describe that earlier comparison.

## Implementation

1. [The runner](../../../benchmarks/xrif_backend.c) exposes the bundled LZ4HC level 9 and FastLZ level 1 methods. Check settings through public accessors and report the versions and levels in the existing CSV v1 fields.
2. Keep `--handles single` as the default. With `--handles persistent`, configure a second XRIF handle for decoding. The handles run sequentially, so the decoder borrows the encoder's raw and reorder buffers. Transfer length and the concrete automatic predictor outside the timers. Release the borrower first even on errors. Report `persistent_handles` separately from `single_handle_switch`. A single available handle still supports the default. Comparison backends reject this option.
## Portability, checks and follow-up

- Big-endian QEMU s390x exposed six BITPACK failures with one and ten frames. The encoder used the first byte of a native 16-bit value as its least significant byte. The decoder reads planes by significance. Select low and high bytes with a mask and shift in [the encoder](../../../src/xrif_reorder_bitpack.c). This preserves little-endian output. Packed words remain native order. This correction makes no new guarantee of cross-endian file interchange.
- All 16 transform checks passed on s390x after the fix. On both s390x and MinGW-w64 under Wine, 18 measured serial round trips each covered the two handle modes for LZ4, LZ4HC, FastLZ and XRIF Rice, plus stock Rice. Both modes produced matching sizes within each platform. The regression uses 120 × 120 × 10 noise with native fingerprints `23ec3db4c453d208` (big) and `12cad76b7a652786` (little). Native Windows timing and physical big-endian performance remain unverified.
