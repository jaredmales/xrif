# PWFS2 compression by bit plane

## Question

Where does zlib gain space over Zstd and LZ4 on PWFS2, and how much more could selecting a codec per plane save? Compare the four encoders used in the [PIXELL camera plots](2026-12-25-pixell-camera-plots.md). The [figure](https://github.com/jaredmales/xrif/blob/b376733/benchmarks/plots/pwfs2_bitplanes_pixell.png) and [byte counts](../../../benchmarks/plots/pwfs2_bitplanes_pixell.csv) describe a size experiment. The XRIF format and benchmark runner are unchanged.

## Method

1. Use the same Release build and full 120 × 120 × 30,000 INT16 cube as the camera plots. Read `aol0_wfsim.11_20_27.099960459.fits` with the benchmark FITS reader. Apply PIXELL and BITPACK once using `xrif_difference` and `xrif_reorder`. Plane 0 is the sign of the residual. Planes 1 through 15 contain successive magnitude bits.
2. In a standalone probe, divide the reordered buffer into 16 contiguous strides of 54,001,800 bytes, including 1,800 padding bytes per plane. PIXELL has no verbatim prefix. Use the entire stride as the denominator for each percentage. Values above 100% indicate expansion.
3. For each codec, configure an XRIF handle for 27,000,900 INT16 samples without further transforms. Copy one stride into its reordered buffer and call `xrif_compress`. Use Zstd 1.5.7 level −1, bundled LZ4 1.8.3 acceleration 1, and ordinary and adaptive zlib 1.3.1 level 6 with Z_RLE. Adaptive zlib makes its normal 256 KiB block decisions within each plane. Record the compressed length, clear the reordered buffer, call `xrif_decompress` and compare all decoded bytes with the input stride.
4. Sum 16 independent payloads per method. These include each codec's native overhead and exclude any XRIF headers or index for locating planes. The [full-buffer measurements](../../../benchmarks/plots/pwfs2_rice_pixell.csv) use one compression operation across all planes, so the totals can differ slightly. Use the [plot instructions](../../../benchmarks/README.md#camera-comparison-plots) to re-render the CSV.

## Results and checks

All 64 plane round trips verified. The LZ4 and Zstd sums matched the earlier independent-plane experiment exactly. Plane 9 appears in both panels to connect the linear and logarithmic views.

Ordinary zlib saves 35,576,670 bytes over Zstd. Planes 6–8 explain 30,376,543 bytes of the difference. Plane 0 and plane 5 each save over 2 MB, so bypassing all six low planes would discard useful compression.

Taking the smallest measured size or the raw length independently on each plane gives 400,454,262 bytes before selection metadata. This picks ordinary zlib on planes 0 and 4–9, raw storage on 1–3, and Zstd on 10–15. The saving over ordinary zlib is 343,747 bytes (0.086%). This estimate assumes perfect choices on this cube. A speed experiment would need to include classification, output assembly and decode costs.
