# Coverage measurement and Doxygen integration

## Problem and approach

XRIF has CTest suites and a standalone Doxygen configuration, but no coverage
workflow or embedded report. Adapt the GCC/gcov, LCOV, and Doxygen workflow in
`~/Source/mxlib`: isolated instrumentation, an initial zero-count baseline,
project-only filtering, counter verification, a themed embedded report, and a
placeholder when documentation is built without coverage.

Keep the C11 core, normal optimization policy, public API, and CMake 3.12 minimum
unchanged. Coverage is opt-in and requires native GCC, matching gcov, LCOV/genhtml,
and Check/Subunit. Doxygen and Graphviz remain optional for ordinary builds.

## Implementation

1. Add `docs`, `coverage`, `coverage_clean`, and `docs_clean` targets with all
   generated output in the build tree. Reuse `doc/xrif.dox` through a small CMake
   Doxygen wrapper so direct Doxygen invocation continues to work.
2. Add `XRIF_BUILD_COVERAGE` instrumentation to the C objects and tests, including
   test-local codec adapters. Use `-O0`, debug information, and atomic profile
   updates for OpenMP. Propagate the coverage runtime for static consumers and
   link the shared library explicitly.
3. Recreate a private coverage build on every run, carrying the parent build's
   resolved codec and OpenMP choices and dependency locations. Require actual
   tests rather than silently reporting zero when test dependencies are missing.
4. Reset counters, capture a baseline, run all CTest suites, capture execution,
   merge and filter records, and verify compiled project sources before HTML
   generation. Derive the expected-source inventory from the library source
   list. Omit the optional-backend stub translation unit only when both backends
   are enabled and it contains no compiled functions.
5. Exclude vendored codec implementations, generated lookup tables, and test
   harnesses from the report. Keep emitted internal-header counters and never
   invent coverage for preprocessed-out code or uncompiled tools.
6. Add a coverage group and navigation link, iframe with a direct report link,
   mxlib-derived styling, convenience scripts, and README instructions.

## Edge cases and rationale

- A baseline keeps compiled but unexecuted functions in the denominator.
- A fresh child build avoids stale counters when codec/compiler choices change.
- Coverage-only builds fail clearly for unsupported compilers, cross compilation,
  disabled tests, or unavailable Check/Subunit. Ordinary library builds retain
  their existing optional-dependency behavior.
- Instrumentation does not require C++ or a C++ runtime.
- Coverage cleanup restores the placeholder; documentation rebuilds preserve a
  real report. Documentation and coverage output stay together for publishing.
- Use a 900-second per-suite timeout: XRIF's large white-noise suite approaches
  mxlib's 300-second limit under unoptimized atomic instrumentation.
- Forward OpenMP's library paths along with its flags/library names, and verify
  that the child build retains the parent's availability. Forwarding only the
  flags/names can make CMake silently omit OpenMP in the child.
- Scope layout compatibility fixes to the coverage group. New Doxygen versions
  add a container and page-navigation column that conflict with the old bundled
  sidebar theme; keep bundled dependencies unchanged.
- Existing legacy Doxygen/compiler warnings and unrelated source documentation
  remain outside this patch.

## Validation

Use fresh build trees for the full coverage workflow and a bundled-codec,
OpenMP-disabled configuration. Inspect compile/link commands, tracefile source
inventory, baseline counts, generated navigation/iframe/styles, report preservation,
cleanup, and missing-dependency failures. Verify C11 and C++17 consumers against
instrumented static/shared libraries because coverage changes their link flags.
Check normal builds remain uninstrumented. Run `git diff --check` and shell syntax
checks. Record actual results and limitations below.

## Results and follow-up

### Affected files

- `CMakeLists.txt`, `src/CMakeLists.txt`, `tests/CMakeLists.txt`: opt-in
  instrumentation, dependency requirements, shared/static runtime linkage, and
  source inventory.
- `cmake/documentation.cmake`, `doc/xrif_cmake.dox.in`: build-tree Doxygen targets
  layered over the existing standalone configuration.
- `cmake/coverage.cmake`, `cmake/coverage_cache.cmake.in`,
  `cmake/run_coverage.cmake.in`: isolated build, capture/filter/validation, report
  publication, and cleanup.
- `cmake/verify_coverage_records.cmake`,
  `cmake/ensure_coverage_placeholder.cmake`: mxlib-derived record verification and
  placeholder generation, adapted to CMake 3.12.
- `doc/xrif.dox`, `doc/xrifDoxygenLayout.xml`, `doc/coverage_report.dox`: the
  coverage group, navigation, and embedded report.
- `tests/coverage/gcov.css`, `tests/coverage/make_coverage`,
  `tests/coverage/update_coverage`: theme and convenience scripts.
- `README.md` and this plan: workflow, prerequisites, measurement scope, options,
  engineering decisions, and validation.

### Validation results

Fresh Linux builds use GCC/gcov 15.2, CMake 4.2.3, LCOV/genhtml 2.0, and Doxygen
1.15. Zstandard uses existing headers at `/tmp/xrif-audit-deps/usr/include` and
`/usr/lib/x86_64-linux-gnu/libzstd.so.1`; no system packages were installed.

- Bundled codecs, OpenMP disabled, parent `BUILD_TESTING=OFF`: the private build
  runs all **16/16** suites. The filtered report contains **15 source records**
  (14 translation units plus the internal size-checking header), **1796/2210
  lines (81.3%)**, and **148/177 functions (83.6%)**.
- Both optional codecs and OpenMP enabled: **19/19** suites pass, including the
  1/2/4-worker checks and zlib fault/window variants. The filtered report contains
  **16 source records** (15 translation units plus the internal header),
  **1836/2300 lines (79.8%)**, and **150/179 functions (83.8%)**. The two external
  adapters are included; the empty disabled-backend stub source is absent.
- All baseline line counters are zero. The inventory verifier accepts legitimate
  zero-hit records but rejects a missing source or missing line counters.
- All **eight** installed consumer combinations pass: C11/C++17 × static/shared
  × bundled/no-OpenMP or both optional codecs/OpenMP enabled. Consumers round-trip
  all enabled codecs. Their counters are redirected with `GCOV_PREFIX` so they do
  not contaminate the CTest report.
- A normal build compiles without coverage flags/counter files and retains `-O3`.
- Invalid job counts, disabled testing during instrumentation, missing
  Check/Subunit, and cross-compilation fail configuration. A normal library-only
  build configures with documentation/coverage tools unavailable.
- Paths containing spaces work for configuration and coverage failure/cleanup.
  Missing test dependencies abort coverage while preserving an existing report.
- Docs-only builds generate a placeholder; rebuilding docs preserves an existing
  report; `coverage_clean` restores the placeholder without deleting the rest of
  the documentation; `docs_clean` removes generated documentation.
- Initial full-codec validation at the inherited 300-second timeout times out in
  the white-noise suite and correctly refuses report publication. The default is
  raised to 900 seconds rather than reducing test iterations.
- Headless Chrome verifies the placeholder, embedded report at full available
  width, and light/dark report/source styling. Local link/asset checks pass across
  the report HTML. Rebuilding docs preserves the real report byte-for-byte.
- Fresh configuration confirms the final 900-second default in the generated
  coverage driver. Shell syntax checks and `git diff --check` pass. No project
  C/C++ source edits require clang-format.

### Limits

CMake 3.12 compatibility is retained in the implementation but execution is
validated with CMake 4.2.3. Existing Doxygen warnings about legacy group/reference
and layout entries remain outside scope. With both optional codecs enabled,
LCOV warns that the intentionally empty `xrif_compress_optional.c` has no data;
that file is deliberately absent from the expected executable-source inventory.
GCC/LCOV also emits an unexecuted-block warning for bundled LZ4 during raw capture;
the vendor source is excluded from the final report. No coverage threshold or
branch-coverage claim is introduced. The measured source sets differ between
configurations and should not be compared as if they had the same denominator.

## Coverage checkpoint review, 2026-12-22

Keep the coverage checkpoint independent of the later handle-accessor work and
local benchmarks. Validate a copy of HEAD with only the coverage files overlaid.

- Limit `docs_clean` to generated HTML. An in-source build otherwise points the
  cleanup command at the tracked `doc` directory. Exercise the target on a
  disposable source tree and compare the documentation inputs before and after.
- Render the command as code. Doxygen replaces double hyphens in ordinary
  inline HTML with typographic dashes that break pasted command lines.
- Enable the report link and iframe only in the CMake Doxygen wrapper. A
  standalone Doxygen run has no target to generate the placeholder or report.
- Check the isolated coverage workflow, source inventory, embedded report,
  cleanup, shell scripts, and normal and instrumented library consumers.

The disposable in-source test preserved all ten documentation inputs byte for
byte after `docs_clean`. Both standalone and CMake-generated pages rendered the
literal command. The standalone page shows the report path and the CMake page
provides the navigation link, direct link and iframe. A build path with spaces
passed placeholder generation, preservation on a forced dependency failure,
`coverage_clean` and `docs_clean`.

All eight C11 and C++17 static and shared consumer combinations passed against
the installed normal and instrumented libraries with zlib and OpenMP. The
normal build retained `-O3` without coverage flags. Consumer counters went to a
separate directory. Configuration rejected invalid jobs and timeouts, disabled
tests, missing Check/Subunit and a Clang coverage build. Both shell scripts
passed `bash -n`. The verifier accepted a zero-hit baseline and rejected
missing source records and missing or zero line and function totals.

The isolated `coverage` target passed 19/19 CTest suites in 380 seconds with
zlib and OpenMP enabled and parent testing disabled. Zstandard development
files were unavailable for this rerun. LCOV reported 1777/2202 lines (80.7%)
and 150/179 functions (83.8%). The filtered inventory matched all 15 expected
C sources and the internal header. The raw capture warning in vendored
LZ4HC concerned a file excluded from the report. All 1026 local report
references resolved. Regenerating documentation with the reviewed wrapper
preserved all 60 report files byte for byte.
