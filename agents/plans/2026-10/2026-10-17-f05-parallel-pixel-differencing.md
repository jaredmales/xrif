# F05 — Preserve PIXEL0 dependencies under OpenMP

Status: Completed and verified on 2026-10-17; committed in the 2026-10-18 audit checkpoint.

Branch: `jrmales/audit-and-sizing-plan`, HEAD `843a3b7`. Preserve the existing uncommitted F02–F04 work and unrelated `benchmarks/` files. Basis: [F05 in the audit](2026-10-11-xrif-bug-audit.md#f05--parallel-pixel0-is-not-lossless).

## Problem and reproduction

All four typed PIXEL0 forward functions and all four inverse functions parallelize the inner pixel loop. Forward differencing walks backward so that each subtraction reads the original previous pixel. Splitting that chain across workers lets another worker overwrite the reference. Inverse differencing is a prefix sum and requires the preceding reconstructed pixel. A work-sharing loop cannot preserve that dependence.

Rechecked the current source on 2026-10-17 with four actual OpenMP workers, a 4096-by-1 INT16 plane containing 0..4095, and 100 repetitions. Serial mode had zero forward mismatches, inverse mismatches, or failed round trips. Parallel mode had **100/100 mismatches in each category**, despite successful API return codes. Forward and inverse were compared independently with known expected data, so this is not merely an encode/decode pair masking a shared error. Probe source: `/tmp/xrif-f05-probe.c`; baseline log: `/tmp/xrif-f05-before/reproduction.log`.

PIXELL is different: it parallelizes independent rows and completes the first-column dependency chain outside that region. Its existing barriers separate dependent phases. Leave that algorithm unchanged and include it as a comparison in tests. The separately documented renibble shared-byte concern and F12 signed-overflow arithmetic are not part of F05.

## Solution and compatibility

Move PIXEL0 work sharing to a flat loop over independent width-by-height planes across all frames and depth. Derive the plane count from checked geometry (`total_pixels / plane_pixels`), retaining `size_t` traversal and preflight validation. Each worker owns an entire plane; its forward backward-subtraction loop and inverse forward-accumulation loop remain serial. Parallel execution is enabled only when requested and more than one plane exists.

This keeps the serial representation, first pixel of each plane, row-crossing behavior, exported symbols, public layout, and wire method identifiers unchanged. One plane runs serially even when OpenMP is requested. Multiple planes retain useful parallelism without scratch allocations, block-boundary snapshots, or a new parallel prefix-scan algorithm. Thread count continues to come from the OpenMP runtime; this fix does not add semantics to the currently unused `m_omp_numthreads` field. `XRIF_NO_OMP` builds retain the same serial loops.

## Implementation steps

1. Repair the eight typed forward/inverse functions in [src/xrif_difference_pixel0.c](../../../src/xrif_difference_pixel0.c). Preserve validation and arithmetic expressions; move only the independent traversal and OpenMP work-sharing boundary.
2. Add a production-library Check target for pixel parallelism. Test all integer widths and signed/unsigned type codes through typed functions, method dispatchers, and general dispatchers. Compare each direction independently with a reference computed from immutable input, then exercise mixed serial/parallel round trips. Include PIXELL comparisons, independent plane boundary values, exact storage and guard bytes, single-pixel/row/column shapes, odd dimensions, single/multiple depth and frames, fewer planes than workers, and uneven plane counts.
3. Exercise full encode/decode with NONE/LZ4 compression and NONE reordering, both compressed-storage modes, all supported integer types, and mixed serial/parallel encoding/decoding. Use small bounded sample values to isolate F05 from F12 and the unrelated 32-bit bytepack limitation. Confirm the requested 1/2/4-worker teams actually exist in OpenMP builds. Run the same tests in a true OpenMP-disabled build.
4. Update the public PIXEL0 contract and test links in [src/xrif.h](../../../src/xrif.h), and the audit status. Format only changed legacy regions and the new test file. Keep this plan current with exact commands, results, and limitations.

## Validation and acceptance

- Run the new regression against the original source before relying on its passing result; it must detect the corruption with multiple workers. Preserve the baseline outside the working tree.
- Fresh normal OpenMP build: run new regressions, F01–F04 focused targets, and the existing PIXEL0/PIXELL tests explicitly. Do not claim the unrelated stale full-CTest registration is fixed.
- Fresh build with `CMAKE_DISABLE_FIND_PACKAGE_OpenMP=TRUE` and `XRIF_NO_OMP`: verify no OpenMP compiler flag or runtime link dependency and run the pixel regression. Disabled builds must clearly report that workers were not exercised.
- ASan/UBSan on the new regression with bounded arithmetic; test short/null buffers before the new parallel region and exact raw extents. Use meaningful repeated multiworker comparisons; sanitizer success alone is not proof of race freedom. Attempt a focused race-detector run if the available runtime supports it, and report tool/runtime limitations without suppressing races.
- Verify C11/C++17 static/shared consumers, Doxygen links, Markdown targets, changed-region formatting, and whitespace. No commit or push is requested.

## Implementation and results

All four forward and four inverse typed PIXEL0 routines now distribute complete planes using `omp parallel for ... schedule(static)`, retaining serial pixel chains and checked geometry. No scratch allocation or codec/header change was introduced. The previous nested frame/depth traversal and the new flat plane traversal have identical plane boundaries. All eight preflight paths remain ahead of the parallel region. PIXELL code is unchanged.

Added [tests/xrif_test_pixel_parallel.c](../../../tests/xrif_test_pixel_parallel.c), registered in both [root CMake](../../../CMakeLists.txt) and [test CMake](../../../tests/CMakeLists.txt), linking the production static archive. Its 74 Check cases comprise:

| Cases | Coverage |
| --- | --- |
| 48 | PIXEL0/PIXELL × eight signed/unsigned integer type codes × typed/method/general entry points; each tests 12 shapes, three patterns, 1/2/4 workers, and both parallel flags. Each direction is compared with a reference computed from immutable samples, plus mixed-mode round trips. Half the shapes use exact raw allocations; half add canary tails beyond the declared raw extent. |
| 16 | Eight integer types × two compressed-source modes; NONE and LZ4 compression with NONE reordering, all serial/parallel encode/decode combinations, for 128 pipeline round trips. Parallel and serial encoded payload bytes match; NONE payloads also match the independent reference. |
| 8 | All integer types reject short, null, and missing-handle inputs through typed/method/general forward/inverse paths while parallel execution is enabled. |
| 2 | 100 repeated forward/inverse/round-trip checks each for one plane and six planes, with four actual workers available. |

The public header documents independent plane boundaries, row-crossing behavior, and the single-plane serial fallback. Existing PIXEL0 test links now resolve to the actual `diff_pixel0_*` anchors, and the new reference test is linked explicitly. Typed implementation functions remain test-local declarations rather than new public-header APIs. Only comments/whitespace changed in the public header in this step.

### Builds and tests

Fresh normal build `/tmp/xrif-f05-build` used `-DCMAKE_BUILD_TYPE=Debug`, `-DCMAKE_C_FLAGS='-g -Wall -Wextra -I/tmp/xrif-audit-deps/usr/include'`, and `-DLIBZSTD=/usr/lib/x86_64-linux-gnu/libzstd.so.1`. All targets compiled after adding the test-local prototypes for typed implementation symbols. The nine focused CTest targets passed **617 Check cases**: the previous 543 checks plus the new 74. The existing PIXEL0 and PIXELL white-noise executables each passed six checks when run explicitly, for another **12 checks**. Logs: `/tmp/xrif-f05-focused.log`, `/tmp/xrif-f05-pixel0-legacy.log`, and `/tmp/xrif-f05-pixelL-legacy.log`. The unrelated stale full-CTest registration and existing legacy/Bayer/vendor warnings remain separate.

The original probe linked against the repaired production archive reports four actual workers, with **zero forward mismatches, inverse mismatches, or corrupt round trips in 100 repetitions of either mode**. Log: `/tmp/xrif-f05-fixed.log`. The new 74-case regression linked with the original PIXEL0 source produced **42 failures, zero Check errors**. All 24 PIXEL0 direction cases, 16 pipeline cases, and two repeated-plane cases failed; PIXELL comparisons and preflight checks passed. The negative control is under `/tmp/xrif-f05-before`, outside the working tree, and the production source was not reverted.

Fresh OpenMP-disabled build `/tmp/xrif-f05-noomp` additionally used `-DCMAKE_DISABLE_FIND_PACKAGE_OpenMP=TRUE` and `-DXRIF_NO_OMP`. All **74 checks passed** while explicitly reporting serial-only coverage. Compile/link files have no OpenMP flag, and the executable's dynamic dependencies contain no OpenMP runtime. Log: `/tmp/xrif-f05-noomp-tests.log`.

Fresh sanitizer build `/tmp/xrif-f05-asan` added `-fsanitize=address,undefined -fno-omit-frame-pointer` and executable linker flags `-fsanitize=address,undefined -no-pie`. All **74 checks passed cleanly under ASan/UBSan**, with `CK_FORK=no ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1`. The same suite passed outside the sandbox with `detect_leaks=1`, with no leak diagnostics. Logs: `/tmp/xrif-f05-asan-tests.log` and `/tmp/xrif-f05-lsan.log`. These tests deliberately avoid wide signed overflow and the unrelated FastLZ compression alignment paths.

### Race-detector limitation

A focused GCC ThreadSanitizer build of the new repeated-plane tests and PIXEL0 implementation stopped with a reported race in the test helper's legal OpenMP `reduction(max:actual)` used to verify team size, before any XRIF transform ran. A standalone program with only repeated OpenMP reductions, no XRIF, and an implicit end-of-region barrier reproduced the same report with exit status 66. This installed GCC/libgomp combination does not provide usable synchronization evidence for this run. No suppression or manual synchronization annotation was added, and **no clean ThreadSanitizer result is claimed**. Logs and sources are under `/tmp/xrif-f05-tsan`, including `openmp-only.c` and `openmp-only.log`.

The concurrency argument is structural: checked geometry gives disjoint `[plane * npix, (plane + 1) * npix)` regions; each worker reads and writes only its own region; backward subtraction and forward accumulation execute serially within that region; the parallel region completes before return. Independent-reference and repeated multiworker comparisons validate those boundaries and output behavior. A supported OpenMP-aware race-detector setup remains useful additional coverage, not a claim made by this change.

### Compatibility and final checks

C11 and C++17 consumers compiled with `-Wall -Wextra -Werror -pedantic`, linked against both static/shared libraries, and passed four-worker PIXEL0 reference and round-trip checks. Existing codec/OpenMP dependencies were linked explicitly. Doxygen resolved the new PIXEL0 API/test references; existing unrelated documentation warnings remain. Clang-format 21 checked the new test and changed legacy regions, public-header tokens remained unchanged, local Markdown links resolve, and `git diff --check` passed.

No ABI or wire-format change, real 32-bit execution, broad performance claim, or F12 full-range arithmetic repair is claimed. One-plane PIXEL0 necessarily runs serially with this implementation; a future parallel scan would be a separate optimization. The optional `m_omp_numthreads` field remains unused, as before. The renibble concurrency concern, remaining audit findings, and existing full-CTest registration issue remain separate. F02–F04 work and unrelated `benchmarks/` files are preserved. No commit or push was performed during the implementation step. The user authorized the commit checkpoint on 2026-10-18; no push was requested.
