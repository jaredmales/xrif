# F03 — Transform buffer byte capacities

Status: implemented and verified on 2026-10-12; committed in the 2026-10-18 audit checkpoint.

Implemented on `jrmales/audit-and-sizing-plan` at `843a3b7`, preserving the uncommitted [F02 implementation](2026-10-12-f02-allocation-failure-safety.md). F01's existing guards pass the new tests; F03 requires no additional production logic changes.

## Problem and starting state

The [F03 audit finding](2026-10-11-xrif-bug-audit.md#f03--runtime-capacity-checks-compare-pixels-to-bytes-or-are-absent) identified two related problems: differencing compared byte capacities against pixel counts, and inverse bytepack/renibble paths accessed buffers without adequate capacity checks. Valid metadata paired with stale storage after resizing could therefore cause out-of-bounds reads or writes.

The [F01 implementation](2026-10-12-f01-checked-size-arithmetic.md), committed in `58e4200`, already introduced the main repair:

- [src/xrif_size_internal.h](../../../src/xrif_size_internal.h) derives checked geometry and validates raw bytes through `xrif_validate_raw`. `xrif_validate_reorder` also validates the reordered extent, including method padding. Typed entry points supply their expected element width.
- Active difference and reorder implementations call these helpers before accessing buffers. Direct reorder functions supply their own method to the validator, independently of the handle's selected reorder method.
- [src/xrif.c](../../../src/xrif.c) checks raw storage at encode/decode entry and delegates subsequent checks to the individual stages. NONE copies and codec destination checks also have guards.

F03 therefore focuses on verification and directly related documentation, with code changes only if the new cases expose a missed or incorrect guard. It does not assume the original defect remains unfixed.

The existing `storage_rejection` test in [tests/xrif_test_sizes.c](../../../tests/xrif_test_sizes.c) enlarges an INT16 image while retaining both small buffers. Their capacities are then below even the pixel count. This verifies rejection of grossly insufficient raw storage, but does not distinguish a correct byte comparison from the original pixel comparison. The raw-buffer check also masks the independently short reordered-buffer path. The new suite covers generic reorder dispatchers, direct typed symbols, close capacity boundaries, and content preservation after transform rejection.

## Scope and contracts

Retain the shared F01 checks and existing format extents. Define `R = width × height × depth × frames × element_bytes` and `F = width × height × depth × element_bytes`, with products validated before use. Required reordered capacity `E` follows the existing method layout:

| Operation/method | Required capacities |
| --- | --- |
| Difference or undifference | Raw capacity at least `R` |
| NONE or BYTEPACK reorder/unreorder | Raw at least `R`; reordered at least `R` |
| BYTEPACK_RENIBBLE reorder/unreorder | Raw at least `R`; reordered at least `F × (frames + 1)` |
| BITPACK preflight | Raw at least `R`; reordered at least `max(F, 16) × (frames + 1)` |

These reordered sizes are the established allocation/format contract, not a proposed tighter bound based on how many bytes a particular input happens to touch. Preserve the extra-frame padding.

For otherwise valid geometry, methods, and types, a non-null required buffer with insufficient declared byte capacity must produce `XRIF_ERROR_INSUFFICIENT_SIZE` before that transform reads or writes either buffer. A missing required buffer returns `XRIF_ERROR_NOT_SETUP`; a null handle returns `XRIF_ERROR_NULLPTR`. Preserve existing geometry/type error precedence: unset geometry is not set up, inconsistent cached geometry is invalid size, and a typed entry point with the wrong element width returns invalid type. Isolate each condition in tests so another error cannot mask it.

Rejected direct difference/reorder calls must preserve buffer contents, pointers, capacities, and ownership. Do not introduce a whole-handle rollback promise. Encode/decode are staged operations: an earlier stage can modify valid storage before a later stage rejects another buffer, and timing/context fields can change. Pipeline tests must verify the returned error, memory bounds, and ownership without incorrectly requiring all-or-nothing data preservation.

The caller remains responsible for truthful capacities, alignment suitable for typed access, and the lifetime of supplied storage. XRIF cannot discover a backing allocation's real size from a pointer. No public API, struct layout, serialized format, payload representation, or buffer-ownership changes were made.

## Implementation

1. Inventoried compiled transform definitions against the production archive's symbols, excluding disabled `#if 0` code. All 65 active entry points appear in the new test table. Inspected their preflight checks and dispatcher delegation: required validation precedes pointer arithmetic, copies, zero-fill, and parallel work. No missing guard was found.
2. Added [tests/xrif_test_capacities.c](../../../tests/xrif_test_capacities.c), linked to the production static library and registered in [CMakeLists.txt](../../../CMakeLists.txt) and [tests/CMakeLists.txt](../../../tests/CMakeLists.txt). The table contains 77 configurations; typed symbols absent from the public header have test-local declarations and explicit Doxygen references.
3. Added the original four-byte-versus-eight-byte reproductions and independent short reordered storage, using both direct methods and generic dispatchers. Fixtures derive small expected extents independently of XRIF's helpers. Direct failures compare all allocated bytes and explicit buffer pointer/capacity/ownership fields. Physical short allocations expose reads and writes to ASan; aligned guarded allocations additionally enforce the advertised byte boundary. Short borrowed buffers are attached through public handle fields because normal buffer setters would reject them before the transform is reached.
4. Added independent raw/reordered boundaries, missing-buffer and invalid-geometry/type checks, exact/oversized successful controls, and encode/decode integration. Shapes include depth, multiple frames, odd/even widths, one frame, and one pixel. Reorder cases cover NONE/FIRST/PREVIOUS0 prefixes; direct padded methods are also invoked with NONE configured. Positive cases use serial execution and small representable samples. Guarded rejection cases enable parallel mode with four workers available; rejection must occur before parallel work.
5. Added the `xrif_transform_buffers` Doxygen page in [src/xrif.h](../../../src/xrif.h) and linked the public transform contracts to it. It specifies byte extents, padding, error precedence, caller responsibilities, direct preflight preservation, and possible partial progress in encode/decode. Corrected the all-NONE description for separate compressed storage. No additional guard changes were necessary; F02's constructor change remains separate.

### Entry-point coverage

Counts are unique compiled functions, not table rows. Configurations exercise both directions where an inverse exists.

| Entry-point family | Unique functions | Element widths/configurations |
| --- | ---: | --- |
| Generic difference/undifference | 2 | NONE: 1/2/4/8; PREVIOUS0/PREVIOUS/FIRST: 2/4/8; PIXEL0/PIXELL: 1/2/4/8 |
| PREVIOUS0/PREVIOUS/FIRST method and typed functions | 24 | 2/4/8 bytes |
| PIXEL0/PIXELL method and typed functions | 20 | 1/2/4/8 bytes |
| Bayer dispatcher and typed forward function | 2 | INT16 rejection only, even-width geometry |
| Generic reorder/unreorder | 2 | NONE: 1/2/4/8; BYTEPACK: 2/4; RENIBBLE/BITPACK: 2 |
| NONE reorder/unreorder | 2 | 1/2/4/8 bytes |
| BYTEPACK method and typed functions | 5 | INT16 positive/rejection; INT32 rejection only, no typed inverse exists |
| RENIBBLE method and typed functions | 4 | INT16 |
| BITPACK method and typed functions | 4 | INT16 rejection only |
| **Total** | **65** | **77 configurations, 69 with positive controls** |

### Test cases

The suite reports 249 Check cases; matrix cases contain additional shape, capacity, direction, prefix, and guard-mode loops.

| Check test | Cases | Purpose |
| --- | ---: | --- |
| `original_reproductions` | 6 | Four-byte INT16 storage after resize; direct/dispatched difference and inverse bytepack; independent reordered shortage |
| `rejection_matrix` | 77 | Zero, pixel-count, one-byte-short, one-element-short, and missing-padding capacities, independently for each required buffer |
| `invalid_prerequisites` | 77 | Null handle/storage, unset geometry, inconsistent cached size, typed-width mismatch |
| `exact_and_oversized` | 69 | Supported forward/inverse controls at exact capacity and 16 extra bytes, with intact external guards |
| `pipeline_capacities` | 16 | NONE/LZ4, encode/decode, both compressed-buffer modes, raw/reordered shortages |
| `none_shortcut` | 4 | All-NONE success without reordered storage and short-buffer rejection in both compressed-buffer modes |

Pipeline decode fixtures use a real encoded payload and a successful reference round trip before introducing a shortage in a fresh decoder. With LZ4 on raw storage, the payload is explicitly required to fit inside the short raw capacity, isolating the destination shortage. With NONE on raw storage, compressed source and raw destination are necessarily the same extent, so the raw-short case cannot isolate them. Pipeline failures check logical guards and storage identity without requiring rollback of earlier successful stages.

## Regression matrix

| Case | Required observation |
| --- | --- |
| Original four-byte buffer for four INT16 pixels | Insufficient-size error, unchanged direct-transform data, safe cleanup |
| Raw short; reordered valid | Rejection before either buffer is accessed |
| Raw valid; reordered short | Reordered validation is reached and rejects independently |
| Renibble padding one byte short | Rejection even when unpadded raw bytes fit |
| Direct method differs from configured method | Capacity checked for the function actually called |
| Typed width mismatch; buffers otherwise valid | Invalid-type error before typed access |
| Missing buffer or non-null zero-capacity buffer | Not-setup or insufficient-size respectively, with valid geometry |
| Exact/oversized storage for supported transforms | Successful output/round trip, intact guards outside capacity |
| Stale geometry after a successful resize | New byte requirement enforced against retained storage |
| Inconsistent cached geometry | Invalid-size error before buffer access |
| Pipeline shortage with valid payload and other storage | Correct error; no out-of-bounds access or ownership changes |
| All-NONE shortcut without reordered storage | Success when the buffers actually used are sufficient |

## Validation results

A fresh Debug build in `/tmp/xrif-f03-build` compiled all targets. This environment uses the already extracted zstd headers and installed versioned library; configuration was:

```sh
cmake -S . -B /tmp/xrif-f03-build -DCMAKE_BUILD_TYPE=Debug \
  '-DCMAKE_C_FLAGS=-g -Wall -Wextra -I/tmp/xrif-audit-deps/usr/include' \
  -DLIBZSTD=/usr/lib/x86_64-linux-gnu/libzstd.so.1
cmake --build /tmp/xrif-f03-build -j4
ctest --test-dir /tmp/xrif-f03-build --output-on-failure \
  -R '^xrif_test_(init|sizes|sizes_zlib_windows|allocations|capacities)$'
```

All five focused CTest targets passed: initialization/header (18 checks), normal size boundaries (14), forced zlib windows (14), allocation failures (86), and capacities (249), totaling 381 Check cases. CTest discovery confirms the new target is registered. Existing warnings in Bayer, bundled FastLZ, and legacy tests remain; no new capacity-test warnings were observed. This was a focused run, not a claim that the full CTest suite passes; F11's stale target remains out of scope.

A fresh `/tmp/xrif-f03-asan` build added `-fsanitize=address,undefined -fno-omit-frame-pointer` to C flags and `-fsanitize=address,undefined -no-pie` to executable linker flags. The capacity suite passed all 249 cases with `CK_FORK=no`, `ASAN_OPTIONS=detect_leaks=0:halt_on_error=1`, and `UBSAN_OPTIONS=halt_on_error=1`, with no sanitizer diagnostics.

LeakSanitizer is installed, but sandboxed thread attachment is denied. The following command was then run outside the sandbox and also passed all 249 capacity cases, exit status zero, with no ASan, UBSan, or leak diagnostics:

```sh
CK_FORK=no ASAN_OPTIONS=detect_leaks=1:halt_on_error=1 \
  UBSAN_OPTIONS=halt_on_error=1 \
  /tmp/xrif-f03-asan/tests/xrif_test_capacities
```

This establishes F03 leak coverage independently of the user's earlier clean 86-case F02 allocation-suite run. Expected `xrif_encode`/`xrif_decode` error messages come from intentional failure cases.

Two temporary negative controls under `/tmp/xrif-f03-negative` used copies of source/header files, leaving the working tree unchanged:

- Restoring the raw pixel-count comparison caused ASan to report a heap-buffer-overflow in `xrif_difference_previous_sint16` during an original reproduction (exit 1).
- Disabling the reordered-capacity rejection caused ASan to report a heap-buffer-overflow in `xrif_unreorder_bytepack_sint16` during the independently short reordered reproduction (exit 1).

Thus the new regressions distinguish the correct byte checks from both historical failure modes.

C11 and C++17 consumers compiled, linked, and ran against both static and shared libraries with `-Wall -Wextra -Werror -pedantic`. They explicitly linked zlib/zstd/OpenMP dependencies, consistent with the existing F10 limitation. Doxygen generated the new buffer-contract page; existing unrelated unresolved references remain, with none for the new page or capacity tests. Clang-format 21 was applied to the new test and changed legacy header regions. Formatting, Markdown link targets, and `git diff --check` were checked.

All F03 acceptance cases pass. No production algorithm, parallel loop, ABI, or format change was needed. The broader algorithm suites were not repeated because production logic is unchanged; the new suite supplies its own scoped round-trip controls.

## Limits and follow-up

This work does not resolve F05's races, F08's 32-bit BYTEPACK representation/inverse defects, F12's full-range signed arithmetic, or the already documented BITPACK problems. These paths may receive safe preflight-rejection tests without being advertised as working round trips. Bayer's disabled inverse and existing unsupported-type fallthrough also remain outside the positive-control claims; exercise its active INT16 rejection path with valid even-width geometry.

Codec corruption handling, allocation-failure injection, arbitrary overlapping buffers, falsely inflated capacities, new format layouts, and transactional encode/decode rollback are outside F03. Preserve the existing renibble padding and keep any independent findings separately documented.

## Follow-up status

F03 is complete within this scope. Preserve the separate F02 changes and unrelated untracked `benchmarks/` work when preparing commits. Real 32-bit execution and large physical allocations were not tested; these small-capacity regressions do not claim such coverage.
