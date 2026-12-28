# How CFITSIO encodes a 16-bit Rice stream

The XRIF benchmark measures the 16-bit codec in [CFITSIO 4.8.0's ricecomp.c](ricecomp.c). This note describes how to reproduce its bytes. The [benchmark adapter](../comparisons.c) passes the entire selection as one stream of signed 16-bit samples, with **32 samples per block**. Each sample is predicted from the preceding sample in memory. Only the coding parameter changes at a block boundary.

Rice coding gives small differences short codes. A block of smooth background might need only a few bits per pixel. A block crossing a bright feature can spend more bits on each pixel to avoid a long run of zeros for a large difference. Both blocks use the same predictor. Neither needs a histogram or a codebook.

## What the decoder needs

The caller supplies the compressed byte count, the number of output pixels `N > 0`, the sample width and the block size. The stream contains no dimensions, restart index, end marker or checksum. In the [FITS tiled image convention, section 6.1](https://fits.gsfc.nasa.gov/registry/tilecompression/tilecompression2.3.pdf#page=8), `RICE_1` applies to a tile and the header describes the coding parameters. Our benchmark counts only the stream. A FITS file with separately compressed tiles can therefore give a different byte count for the same image.

Read bits most significant first, starting with the high bit of byte zero. Multi-bit fields put the most significant bit first too.

```text
[ first pixel, 16 bits ][ selector, 4 bits ][ block data ][ selector ][ block data ] ... [ pad ]
```

1. Read the first pixel as a 16-bit literal. Use its bit pattern to initialize the predictor.
2. Process exactly `N` differences in blocks of up to 32. **The first difference is zero and counts as one of the 32.** The literal initializes the decoder and produces no output by itself.
3. Start each selector immediately after the preceding block's last bit. Only the final byte is padded, with zero bits on the right.

In this benchmark the last pixel of one row predicts the first pixel of the next. The same rule applies across frames. A new invocation on a frame range starts a new stream at the first selected pixel. This differs from XRIF's previous-frame predictor, which uses the corresponding position in the preceding frame.

## From pixels to unsigned differences

Let `p` be the preceding pixel, initially the literal, and `x` the current pixel. Subtract modulo 65536 and interpret the result as a signed 16-bit difference `d`. Update `p` to `x`. Fold the signed difference into an unsigned integer `u` so both signs near zero get small codes.

```text
d = ((x - p + 32768) mod 65536) - 32768
u = 2*d             if d >= 0
u = -2*d - 1        if d < 0
```

| Difference d | 0 | −1 | +1 | −2 | +2 | … | +32767 | −32768 |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Folded value u | 0 | 1 | 2 | 3 | 4 | … | 65534 | 65535 |

For example, going from 32767 to −32768 gives `d = +1` and `u = 2`. Use unsigned modular arithmetic or sufficiently wide intermediates. Shifting a negative signed value in C is undefined.

## How the encoder selects a block code

For a block with `m` actual samples, let `S` be the sum of its folded values. In [fits_rcomp_short](ricecomp.c#L321), the implementation computes an adjusted mean, clamps it to zero, discards the fractional part, shifts right one bit and counts the remaining significant bits. The equivalent integer rule is

```text
t = floor(max(0, S - floor(m/2) - 1) / (2*m))
k = bit_length(t)       where bit_length(0) = 0
```

For a full block, `t = max(0, S - 17) >> 6`. For the final partial block, use its actual length in both places. The subtraction and rounding matter at the thresholds. At `m = 32`, sums 1 through 80 give `k = 0`, 81 through 144 give `k = 1`, and 145 gives `k = 2`. This is a fast estimate of a useful split. The encoder does not try all possible lengths.

| Condition | Four-bit selector | Following bits |
|---|---|---|
| `S = 0` | 0 | None. Repeat the previous pixel `m` times. The pixels can be any constant value. |
| `S > 0` and `0 ≤ k ≤ 13` | `k + 1` | One Rice code per folded difference. Selector 1 is a valid unary-only block. |
| `k ≥ 14` | 15 | Exactly 16 bits per **folded difference**, including the first zero when this is the first block. |

For ordinary Rice codes, divide `u` by `2^k`. The quotient `q = u >> k` is written as **q zero bits followed by one**. Append the low `k` bits of `u` as the remainder, retaining leading zeros. For `k = 0` there is no remainder. The complete code has `q + 1 + k` bits. Each quotient is immediately followed by its own remainder.

## Decoding

The decoder reads the selector directly. It never estimates the split. The following pseudocode mirrors [fits_rdecomp_short](ricecomp.c#L1061), with `read(0) = 0`. All reads must stay within the supplied byte count.

```text
p = read(16)
while pixels remain
    m = min(32, pixels remaining)
    selector = read(4)
    repeat m times
        if selector == 0
            u = 0
        else if selector == 15
            u = read(16)
        else
            k = selector - 1
            q = count zeros up to and consume the next one bit
            u = (q << k) + read(k)
        d = floor(u/2) if u is even, otherwise -floor(u/2) - 1
        p = (p + d) mod 65536
        emit the 16-bit pattern p
```

A decoder for untrusted data should reject truncated fields, missing unary terminators and quotients above `65535 >> k` before shifting. The benchmark decodes only streams it just encoded, checks the decoder status and compares every output byte with the original. A successful status alone cannot detect all wrong sample counts or corrupted bits.

## Worked example

Take four pixels `[100, 101, 99, 102]`. The literal is `0x0064`. Here `m = 4`, `S = 11`, `t = floor((11 - 2 - 1) / 8) = 1`, so `k = 1` and the selector is `0010`.

| Pixel | Difference | Folded value | Quotient | Remainder bit | Code |
|---:|---:|---:|---:|---:|---|
| 100 | 0 | 0 | 0 | 0 | `10` |
| 101 | +1 | 2 | 1 | 0 | `010` |
| 99 | −2 | 3 | 1 | 1 | `011` |
| 102 | +3 | 6 | 3 | 0 | `00010` |

```text
literal             tag    codes                   pad
00000000 01100100   0010   10 010 011 00010        0000000
00000000 01100100 00101001 00110001 00000000
   00       64       29       31       00
```

The stream has 33 meaningful bits and occupies five bytes. Even the last `00` byte matters. Its high bit is the last remainder bit.

### Additional byte vectors

These use the same block size and include final padding. Each input is a separate stream.

| Signed samples | Bytes in hexadecimal | What to check |
|---|---|---|
| `[7]` | `00 07 00` | Literal, selector zero and four pad bits |
| 33 copies of 7 | `00 07 00` | Two zero selectors share one byte. The caller supplies the output count. |
| `[0, -1]` | `00 00 1a` | Selector 1, no remainder bits |
| `[32767, -32768]` | `7f ff 19` | Signed wraparound |
| `[0, -32768]` | `00 00 f0 00 0f ff f0` | Direct mode writes 0 and 65535 |
| 32 zeros followed by 1 | `00 00 01 20` | The partial block uses the previous block's predictor |

## Exact length and safe allocation

For a normal block, the data length is `m*(1+k) + sum(u >> k)` bits. A constant block needs zero data bits and a direct block needs `16*m`. Add 16 bits once, four bits per block and all block data lengths, then round up to whole bytes once.

For this encoder the following capacity in bytes is sufficient for every positive input length.

```text
2 + 2*N + ceil(N/64)
```

The three terms cover the literal, at most 16 data bits per pixel on average within each block, and two selectors per byte. To see the data bound, the split rule implies `S ≤ 2*m*2^k + floor(m/2)`. The sum of quotients is at most `floor(S / 2^k)`. For `k ≤ 12` that is at most `2.5*m`, giving at most `15.5*m` data bits. For `k = 13`, `m ≤ 32` makes the quotient sum at most `2*m`, giving at most `16*m`. Higher splits use direct mode. **Individual codes can exceed 16 bits.** The bound applies to a whole block.

Check the byte count against the codec's signed `int` limit before encoding. The source's percentage-based allocation advice can miss the fixed overhead for short inputs, and some output checks follow the writes. For example, 32 noisy pixels can require 67 bytes for 64 raw bytes.

## Scope and references

The other entry points in the same file use different constants. The table gives the selector width and the first split that switches to direct coding. The examples and bound above apply specifically to the 16-bit path with 32-pixel blocks.

| Sample bits | Selector bits | First direct split | Direct selector |
|---:|---:|---:|---:|
| 8 | 3 | 6 | 7 |
| 16 | 4 | 14 | 15 |
| 32 | 5 | 25 | 26 |

Robert F. Rice's [JPL Publication 79-22](https://ntrs.nasa.gov/citations/19790014634) develops the adaptive coding approach. Pence, Seaman and White discuss the effect of image noise and compare astronomical codecs in [Lossless Astronomical Image Compression and the Effects of Noise](https://arxiv.org/abs/0903.2140). The selector arithmetic, byte vectors and size bound here come from the [vendored implementation](ricecomp.c) and its [local changes](README.md).
