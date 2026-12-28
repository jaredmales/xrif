# XRIF development after the benchmark merge

The [work list](To-dos_as_of_2026-12-27.md) is the integration sequence on `jrmales/todo-2026-12-27`. Keep changes in reviewable commits. Leave MagAO-X migration and floating point to later work. Prefer integer transforms with portable byte layouts, structured timestamp sequences, reproducible plots from CSV, and explicit performance comparisons before promoting experimental predictors. Keep Git history intact. Include C++17 in the coverage work and preserve XRIF error codes.

## Version 1 metadata

The deployed local MagAO-X writer links to a v0 library. Keep v0 readable. Use available v1 space so that the byte offsets, allocation sizes and effective method remain compatible with earlier development builds. Record the AUTO decision separately from its result. Preserve the configured MEAN limit even when capped or zero and record the single-image fallback for subsequent reuse. Restore adaptive zlib independently of whether the particular input was large enough for it. A header describes the current settings, so write it before reconfiguration. Thread counts, ownership, directions, timing and working buffers remain caller policy. An older v1 lacks provenance and reads as fixed prediction, a 100-frame limit and ordinary zlib.

Verify exact little-endian fields, legacy headers, failed reads without mutation, reset and reuse, AUTO and fixed modes, adaptive stream compatibility and header-only decoding. Test the public interface with C11 and C++17 and both linkage modes.

Validation passed for all 28 Release tests, the static and shared C11 and C++17 probes, and generated Doxygen access and configuration groups.

## Wide integers

The previous 32-bit BYTEPACK encoder read overlapping two-byte strides and had no matching inverse. Replace it with a common implementation for the wide integer types. Preserve 16-bit wire layouts. Fold modulo residuals before packing byte, nibble or bit planes in low-to-high order. Assign whole groups to workers and zero the bounded tail. Retain the initial PREVIOUS choice for wider samples. Explicit MEAN works before or after setting geometry. Keep the existing 16-bit-only Rice and hybrid formats.

Use unsigned arithmetic for all wide legacy differences. Calculate exact signed and unsigned means by translating to offset binary and summing the two halves of each word separately. Divide with remainder before rounding ties away from zero. This avoids extended integer and floating-point dependencies. AUTO scores sampled residuals at up to eight times and considers the extra reference cost when storage allows.

Verify signed and unsigned extremes, carries between halves, odd plane lengths, depth, serial and parallel operation, all predictors and packing choices, header-based decoding and small-buffer rejection under sanitizers.

All 12 selected Release suites passed. The wide and MEAN suites also passed under ASan and UBSan with optional codecs disabled.
