# XRIF development after the benchmark merge

The [work list](To-dos_as_of_2026-12-27.md) is the integration sequence on `jrmales/todo-2026-12-27`. Keep changes in reviewable commits. Leave MagAO-X migration and floating point to later work. Prefer integer transforms with portable byte layouts, structured timestamp sequences, reproducible plots from CSV, and explicit performance comparisons before promoting experimental predictors. Keep Git history intact. Include C++17 in the coverage work and preserve XRIF error codes.

## Version 1 metadata

The deployed local MagAO-X writer links to a v0 library. Keep v0 readable. Use available v1 space so that the byte offsets, allocation sizes and effective method remain compatible with earlier development builds. Record the AUTO decision separately from its result. Preserve the configured MEAN limit even when capped or zero and record the single-image fallback for subsequent reuse. Restore adaptive zlib independently of whether the particular input was large enough for it. A header describes the current settings, so write it before reconfiguration. Thread counts, ownership, directions, timing and working buffers remain caller policy. An older v1 lacks provenance and reads as fixed prediction, a 100-frame limit and ordinary zlib.

Verify exact little-endian fields, legacy headers, failed reads without mutation, reset and reuse, AUTO and fixed modes, adaptive stream compatibility and header-only decoding. Test the public interface with C11 and C++17 and both linkage modes.

Validation passed for all 28 Release tests, the static and shared C11 and C++17 probes, and generated Doxygen access and configuration groups.
