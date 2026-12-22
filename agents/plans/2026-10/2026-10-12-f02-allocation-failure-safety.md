# F02 — Allocation failure and ownership safety

Status: implemented and verified locally; committed in the 2026-10-18 audit checkpoint.

Started from `843a3b7`; implementation remains on `jrmales/audit-and-sizing-plan`.

## Problem and starting state

The [F02 audit finding](2026-10-11-xrif-bug-audit.md#f02--allocation-failure-makes-normal-cleanup-double-free) describes an allocator freeing an owned buffer before validating its replacement. An error left a dangling pointer and ownership flag, so normal reset, deletion, or retry could double-free it.

The [F01 implementation](2026-10-12-f01-checked-size-arithmetic.md), committed in `58e4200`, already repaired this ordering in all three buffer allocators in [src/xrif.c](../../../src/xrif.c). They validate the required size, allocate replacement storage, and only then release the previous owned buffer. Setters validate before releasing storage and preserve ownership when passed their existing pointer. `xrif_allocate` preflights all required bounds before starting its sequence of buffer allocations.

This implementation closes the following gaps found during review:

- `storage_rejection` in [tests/xrif_test_sizes.c](../../../tests/xrif_test_sizes.c) covered validation errors, but used the default `m_compress_on_raw=1`. Its compressed-buffer pointer was therefore null; it did not reproduce the original failure with an already-owned separate compressed buffer.
- Existing tests did not deterministically force `malloc` failures. The F01 verification record explicitly left allocation-fault injection unverified.
- `xrif_new` evaluated `XRIF_ERROR_MALLOC;` without returning it. A failed handle allocation fell through to `xrif_initialize_handle(NULL)` and returned `XRIF_ERROR_NULLPTR`, contrary to its documented contract.
- `set_raw_errors` in [tests/xrif_test_init.c](../../../tests/xrif_test_init.c) was unregistered: the suite registered `set_raw_noerrors` twice. Its assertions also assumed mutation on failure, contained assignment instead of comparison, and used a null buffer in cases intended to test insufficient capacity.

## Scope and contracts

Retain the F01 implementation strategy. Add focused regressions, fix constructor error propagation, and repair the directly relevant raw-setter test. Preserve C11 compatibility, public signatures, struct layout, error constants, and both serialized header formats. No public allocator customization API is needed.

For each of `xrif_allocate_raw`, `xrif_allocate_reordered`, and `xrif_allocate_compressed`:

- A validation or allocation failure preserves that buffer's pointer, byte capacity, ownership flag, and existing contents.
- Successful replacement releases the previous allocation exactly once if XRIF owned it, leaves borrowed storage for the caller to release, and owns the new allocation.
- Failure does not undo configuration changes made by the caller before the allocation attempt. Preserved storage can still be too small for the new geometry; restore a valid configuration or successfully reallocate before processing data.

For `xrif_allocate`, invalid bounds preserve all buffer storage. A later `malloc` failure may leave earlier buffers successfully replaced; full rollback is not part of the existing contract. The failing buffer and buffers not yet visited retain their storage, and the whole handle remains safely resettable, deletable, and retryable.

For buffer setters, rejected attachments preserve existing storage. Successful attachment of a different pointer releases only previously owned storage and records the new pointer as borrowed. Self-assignment preserves ownership and must not release the buffer; the supplied capacity must describe its actual allocation.

`xrif_new` must return `XRIF_ERROR_MALLOC` with a null output pointer when handle allocation fails. Passing a null output argument continues to return `XRIF_ERROR_NULLPTR`.

These are buffer-storage guarantees, not promises that every codec context or every byte of the public handle remains unchanged. Some codec bound queries initialize context state. Codec-internal allocation failures, cross-buffer aliases, caller-corrupted ownership fields, and broader configuration-state fixes are outside this plan.

## Implementation

1. **Original F02 regression against the production library.** `compressed_allocation_rejection` in `xrif_test_sizes.c` allocates a small LZ4 handle with owned separate compressed storage, changes its geometry to `1073741824 × 1 × 1 × 1` INT16, and checks rejection and storage preservation. Three fresh fixtures cover immediate deletion, repeated rejection followed by two resets, and a successful retry after restoring small geometry. They run in a separate Check case named `allocation_rejection`, selectable for focused sanitizer verification without exercising unrelated codecs. The misleading comment in `storage_rejection` was corrected.

2. **Test-only instrumentation.** [tests/xrif_test_allocations.c](../../../tests/xrif_test_allocations.c) includes the prerequisites, defines private allocation wrappers, and includes `xrif.c` with `malloc`/`free` substitution scoped to that inclusion. Linking against `xrif-static` supplies the remaining objects without another core object. No production source hooks or installed test headers were added. The wrappers use real allocations, inject a chosen failure, assert that it was reached, and track allocation identities separately from reusable addresses. The harness rejects untracked/duplicate frees and releases of borrowed memory, checks sentinel contents, and requires every tracked allocation to be released exactly once. Fixtures work with and without Check's process forking.

3. **Individual and aggregate failures.** The new target has 86 checks: 27 individual allocator cases (three buffers × three initial storage states × three cleanup paths), 45 aggregate cases (five allocation positions across both compression-buffer modes × three storage states × three cleanup paths), six setter lifetime cases, six validation/preflight cases, and constructor/null-argument checks. Individual OOM failures repeat before cleanup or retry. Aggregate cases verify permitted partial progress, and preserve separate compressed storage when compression is on raw. The preflight matrix also tests LZ4's rejected 2 GiB bound over existing storage and asserts that no core allocation or release occurs. All tracked allocations in this target are capped at 4 KiB.

4. **Constructor error propagation.** `xrif_new` now returns `XRIF_ERROR_MALLOC` immediately when allocation fails. Its declaration documents the null output. A test starts with a non-null output slot, checks null-argument rejection without consuming the armed fault, forces OOM, verifies a null output, and successfully retries construction/deletion.

5. **Setter coverage and registration.** `set_raw_errors` now uses small real buffers, tests both compression-buffer modes, and verifies retained owned storage after each rejected attachment. Its duplicate success-test registration was replaced with the error test. The instrumented suite covers rejected attachments, self-assignment, and successful replacement with borrowed storage for all three setters. Broader F11 registration defects remain separate.

6. **Build wiring and documentation.** [tests/CMakeLists.txt](../../../tests/CMakeLists.txt) adds the allocation executable using the existing focused-test dependency pattern; the root [CMakeLists.txt](../../../CMakeLists.txt) registers it with CTest. Public signatures, struct layout, format values, codec implementations, and the F01 buffer replacement strategy are unchanged. This record and the audit's F02 follow-up distinguish the earlier fix from the new coverage.

## Regression matrix

| Case | Required observation |
| --- | --- |
| Original LZ4 size rejection over owned compressed storage | Invalid-size error; safe deletion; no large allocation attempted |
| Repeated validation or allocation failure | Same retained storage; no premature release or ownership loss |
| Individual allocation failure with empty/owned/borrowed storage | Correct error; pointer, capacity, ownership, and sentinel contents preserved |
| Successful retry or replacement | New storage owned by XRIF; previous owned allocation released once; borrowed storage remains caller-owned |
| Rejected setters and owned/borrowed self-assignment | Correct error or success; no unexpected release or ownership transfer |
| Aggregate failure at each allocation position | Earlier successful replacements valid; failing and later buffers preserved |
| Reset after failure, second reset, then delete | No duplicate release; reset restores initialized buffer state |
| Delete immediately after failure | Each remaining owned allocation released once; no access to the deleted handle afterward |
| Constructor allocation failure | `XRIF_ERROR_MALLOC`, null output, no live core allocation |

Each cleanup scenario uses a fresh fixture. Borrowed allocations are released by the test only after XRIF has finished using them. Repeated reset is valid; repeated deletion of the same handle is not.

## Verification

Validation used Linux x86-64, GCC 15.2, C11, and clang-format 21, with fresh normal and ASan/UBSan CMake builds under `/tmp/xrif-f02-build` and `/tmp/xrif-f02-asan`. As in F01, the missing Zstandard development header came from `/tmp/xrif-audit-deps/usr/include`, with the installed runtime library supplied explicitly. No system packages were changed.

- The normal build of the libraries and all test executables succeeded. Existing warnings in unrelated legacy tests, Bayer code, and bundled FastLZ remain; no new allocation-test warnings were emitted.
- CTest lists and executes the new allocation target. The four focused targets pass: initialization (12 setup checks and six header checks), both size suites (14 checks each), and allocation failures (86 checks). The existing increment and white-noise round-trip targets also pass. The unrelated stale F11 target was not selected; this is not a claim that the full CTest suite is clean.
- With `CK_FORK=no`, `ASAN_OPTIONS=detect_leaks=0:halt_on_error=1`, and `UBSAN_OPTIONS=halt_on_error=1`, the allocation suite (86), initialization (18), and production-library `allocation_rejection` cases in both size executables (three each) pass with no ASan/UBSan diagnostics. This scoped run does not claim a clean sanitizer result for the other codecs in the full boundary suite.
- LeakSanitizer is installed, but the agent's sandbox run cannot complete its scan. Verbose diagnostics report `Could not attach to thread ... (errno 1)` and `Failed suspending threads`, followed by the generic ptrace hint. This identifies a thread-attachment permission failure; the earlier description of running under tracing was too specific. The user subsequently ran the allocation suite from a normal terminal with leak detection enabled; see the result below.
- A negative-control executable under `/tmp/xrif-f02-negative` combined the new failure tests with the pre-change `xrif.c` from `843a3b7`. It failed exactly the constructor OOM test, returning `XRIF_ERROR_NULLPTR` instead of `XRIF_ERROR_MALLOC`; the other 85 checks passed. No working-tree source was reverted for this check.
- Strict C11 and C++17 consumers compiled with `-Wall -Wextra -Werror -pedantic`, linked, and completed a small NONE-codec allocation/round trip/deletion against both static and shared production libraries. Existing F10 still requires explicit codec/OpenMP dependency linkage. Symbol inspection confirms neither production library contains the test allocation wrappers.
- New C code passes clang-format 21's dry-run check; only changed legacy regions were formatted. Local Markdown links and `git diff --check` pass.

The initial validation tests expected invalid-size errors for an unset dimension. Review confirmed the existing documented allocator result is `XRIF_ERROR_NOT_SETUP`; those assertions were corrected without changing the library's error precedence. Final results above are from the corrected tests.

### User terminal leak check — 2026-10-12

The user ran the existing sanitizer executable outside the agent's sandbox:

```bash
CK_FORK=no ASAN_OPTIONS=detect_leaks=1 \
  /tmp/xrif-f02-asan/tests/xrif_test_allocations
```

The supplied terminal output reports `100%: Checks: 86, Failures: 0, Errors: 0`, with no leak report or LeakSanitizer failure. This records a successful leak-check run for the allocation suite, supplied by the user rather than independently executed by the agent. The preceding `xrif_new` and `xrif_allocate` error messages are expected diagnostics from deliberate null-argument and allocation-failure cases. This result does not extend leak-check coverage to other test executables or unexercised codec paths.

## Limits and follow-up

F02's unsafe release ordering was repaired by F01; this change supplies the missing production regression and deterministic ownership/OOM coverage, and fixes constructor error reporting. No multi-gigabyte allocation or deliberate host-memory exhaustion was needed. Actual 32-bit execution, codec-internal allocation failures, and leak checking of other test executables remain outside these F02 results.

Preserving old storage until replacement succeeds temporarily requires both allocations to coexist. This memory cost is already inherent in F01's preservation guarantee; there is no destructive fallback during OOM. Aggregate allocation still permits safe partial progress. Other audit findings retain their separate scope.
