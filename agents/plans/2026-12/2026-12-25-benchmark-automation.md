# Benchmark automation and integrated Rice comparisons

## Portability, checks and follow-up

- Big-endian QEMU s390x exposed six BITPACK failures with one and ten frames. The encoder used the first byte of a native 16-bit value as its least significant byte. The decoder reads planes by significance. Select low and high bytes with a mask and shift in [the encoder](../../../src/xrif_reorder_bitpack.c). This preserves little-endian output. Packed words remain native order. This correction makes no new guarantee of cross-endian file interchange.
