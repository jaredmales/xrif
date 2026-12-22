# XRIF null-pointer audit

## Scope and rationale

Check the project-owned C library after the handle accessor and measurement changes. Inspect every public function accepting a pointer, including the handle typedef, direct codec and transform calls, and header and timestamp arguments. Include the externally linked, type-specific transform helpers and shared private size validators. Leave bundled code, generated tables, benchmarks and standalone generators unchanged.

## Approach

1. Compare declarations in `src/xrif.h` with exported XRIF symbols. Exercise each pointer position independently with valid companion arguments. Check the existing return convention for that API. A null buffer passed to a storage setter is a size/pointer mismatch when its length is nonzero. Preserve that contract.
2. Inspect paths through shared validators before dereferences, pointer arithmetic and library calls. Retain checks at the owning boundary. Private file-local helpers may rely on already validated arguments and addresses of local objects. Do not add duplicate checks in pixel loops.
3. Harden shared size and geometry helpers that dereference result or geometry pointers without checking them. Use the existing failure results of false, zero bytes or `XRIF_ERROR_NULLPTR`. Check missing buffers, contexts and output arguments without changing valid inputs, ownership, external signatures, handle layout or the serialized format.
4. Add regression coverage for gaps in the Check suites. Test the public API with optional backends enabled and disabled. Use C11 and C++17 consumers, static and shared libraries, sanitizers and changed-region formatting checks.
5. Correct two misleading null-handle diagnostics observed in the API probe. Name the calling functions in the messages from `xrif_reset` and `xrif_zlib_strategy` and preserve their existing error codes.

## Limits

Null checks cannot validate a dangling pointer, a reported capacity or a non-null handle whose contents were never initialized. Preserve the existing setup requirements and error ordering for invalid configurations.

## Results

- A temporary probe generated from `src/xrif.h` and the shared library exports exercised 172 pointer positions across 162 public functions and 42 additional type-specific transform functions. All returned their expected null results before the patch. The other four public functions take only scalar arguments.
- In `src/xrif_size_internal.h`, checked arithmetic now rejects a missing result, geometry construction and lookup reject a missing output, and reorder sizing returns zero for missing geometry. Current production callers pass local objects. The new checks protect future callers and propagate through the raw and reorder validators.
- Corrected the function names printed by `src/xrif.c` and `src/xrif_compress_zlib.c` on the two null-handle paths. No public signature, layout, format or return code changed.
- Added permanent cases in `tests/xrif_test_sizes.c` and `tests/xrif_test_configuration.c` for the helper contracts, individual header arguments and unchanged outputs, size queries, accessors, pipeline calls, absent buffers and released codec contexts.

## Validation

- C11 builds passed 19/19 CTest tests with OpenMP, zlib and Zstandard enabled and 16/16 with all three disabled. The enabled build used temporary Zstandard development headers with the system runtime.
- C11 and C++17 consumers ran the probe against both static and shared libraries in both configurations. Checked the corrected diagnostic names in the enabled build.
- AddressSanitizer and UndefinedBehaviorSanitizer passed the three null-argument size and header cases, all 26 configuration checks and both static consumer probes with optional codecs enabled. Leak detection was disabled for these focused runs.
- Changed regions passed clang-format 21 and `git diff --check`. Doxygen built successfully. Its 69 warnings matched the baseline at `5a655f4` after normalizing source paths and generated test-list line numbers. Existing documentation warnings remain separate follow-up work.
