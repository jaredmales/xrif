# Illustrating XRIF bit packing

## Purpose and data

Show how one 120 × 120 SCExAO PWFS2 image becomes 16 bit planes. Use the same 30,000-frame FITS cube as the [camera measurements](2026-12-28-full-camera-benchmarks.md). Pick frame index 15,000, displayed as frame 15,001. This is near the middle and outside the 100 images sampled for the reference. Keep the illustration independent of the benchmark report.

## Layout and interpretation

- At upper left show the rounded MEAN-100 reference, sampling indices 150, 450, …, 29,850. At upper right show the selected raw frame on the same detector-count scale.
- At lower left show the signed image minus that reference. Display limits apply only to the colors. Bit packing uses the actual residuals.
- At lower right show the sign followed by the 15 magnitude planes from low to high, laid out in four rows of four. Keep the original spatial orientation inside each plane. XRIF stores planes consecutively. The mosaic omits padding and the appended reference.
- Each image contributes 230,400 bits. Draw each bit as a 2 × 2 square to produce a 960 × 960 binary image. The other panels each retain 120 × 120 samples. Display all four panels at the same physical size.

## Reproduction and checks

Run `python3 experiments/mean/bitpack_figure.py` with Astropy, NumPy and Matplotlib. The [script](../../../experiments/mean/bitpack_figure.py) reads the selected planes from the FITS file and writes `benchmarks/results/pwfs2-bitpack.png` and `benchmarks/results/pwfs2-bitpack.pdf`. Use `--index` to select another zero-based frame.

A temporary C11 reader loaded the entire cube with CFITSIO, configured signed INT16 MEAN-100 and BITPACK, and called xrif_difference and xrif_reorder. The figure matched all 14,400 source pixels, references and residuals. Packing its bits with the first sample in the low bit reproduced all 28,800 bytes in the selected frame's 16 slices. Checked the tile order and 2 × 2 replication, inspected a PDF rendering and verified the four embedded image sizes and matching display extents with pdfimages. No encoder changes or timing runs were needed.

## Interpreting the planes

The camera has a 14-bit range. Raw unsigned intensities fit in 14 bits. In XRIF's folded INT16 residual, plane 0 carries the sign and plane 14 carries the 8192-count magnitude bit. Only plane 15 is guaranteed clear for differences between 14-bit values. The illustrated image has no set bits in planes 10–15. Over all 30,000 images, excluding the reference and padding, the counts of set bits in those planes are 938, 10, 10, 9, 5 and 0 respectively. The five plane-14 bits occur in one image.

For each frame, subtract the same rounded MEAN-100 image and count nonzero values of `abs(residual) & (1 << (plane - 1))` in the approximate [PWFS2 pupil and background masks](2026-12-28-leaky-mean.md#spatial-and-temporal-checks). Normalize by the number of pixels in each mask. Every frame has higher bit occupancy in the pupil annuli for each of planes 6–8.

| Plane | Magnitude bit | Pupil annuli | Background |
| --- | ---: | ---: | ---: |
| 6 | 32 counts | 32.898% | 4.402% |
| 7 | 64 counts | 8.568% | 0.987% |
| 8 | 128 counts | 1.989% | 0.123% |

These are bit frequencies, not threshold exceedances. They show spatial variation in the residual distribution. Spatially varying noise can produce this pattern even if the mean image is stable.

## Science companion

Run `python3 experiments/mean/bitpack_figure.py --camera science` to produce `benchmarks/results/science-bitpack.pdf` and its PNG preview. The default remains PWFS2. Both cases use the camera filenames and dimensions from the benchmark sweep. Accumulate the reference one image at a time in signed 32-bit sums to avoid copying 100 megapixel images. Add the FITS offset before rounding.

Use the full 1024 × 1024 camSCI1 field at zero-based index 256 (frame 257 of 512). The neighboring MEAN-100 sample indices are 253 and 258. The upper panels share a linear 500–800 count scale and the signed difference uses ±150 counts. This shows structure in the background while saturating the bright PSF core for display. All calculations use the original counts. The PDF embeds each bit once in a 4096 × 4096 indexed image. Each tile preserves the native detector resolution and FITS orientation. The four panels have the same physical dimensions as in the PWFS2 illustration.

A C11 reader verified all 1,048,576 image pixels and residuals, the inferred reference, and 2,097,152 packed bytes from the XRIF library. Checked every bit and the two palette colors in the embedded PDF image, its orientation and tile order. Planes 10 through 15 have 61, 29, 8, 0, 0 and 0 set bits in this frame. Rendered and inspected the complete PDF with Poppler. The default PWFS2 PNG remains byte-identical and its native XRIF comparison still passes.
