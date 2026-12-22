# Remaining audit fixes and optional external codecs

Status: Implemented and verified, 2026-10-17; committed in the 2026-10-18 audit checkpoint.

The user deferred development-only 32-/64-bit work (F08 and F12) and requested fixes for the remaining findings, with non-vendored codecs optional. Implementation preserved the existing F02–F05 work and unrelated `benchmarks/`. On 2026-10-18, the user authorized committing the completed work on `jrmales/audit-and-sizing-plan`. The unrelated `benchmarks/` directory remains excluded; no push was requested.

## Scope and approach

- **F09:** zlib level/strategy setters must apply to the next stream, including after encoding and with default fallback for invalid arguments. Prepare a fresh compression context before replacing an active one; allocation/initialization failure retains prior options/context. Decompression contexts retain their state when compression options change. XRIF encodes whole independent streams, so reconfiguration is between calls; external manipulation of returned native contexts is not transactional.
- **F10:** discover zlib/Zstandard at library configuration time. `XRIF_ENABLE_ZLIB` and `XRIF_ENABLE_ZSTD` accept `AUTO` (default, enable when headers and libraries exist), `ON` (require), or `OFF`. Vendored LZ4/LZ4HC/FastLZ remain available. A generated installed configuration header exposes availability. Preserve all codec identifiers, exported entry points, and public pointer fields/layout, using opaque forward declarations and unavailable-codec implementations when disabled. Selecting a disabled codec returns NOTIMPL without altering the handle. Attach include/link requirements to static/shared library targets and installed CMake targets, with tests consuming those targets instead of hiding dependencies.
- **F11:** register actual executable targets with CTest, including previous0, PIXEL0, PIXELL, and ASCII; give ASCII a valid fixture/working directory. Gate zlib-window variants on zlib availability and register only enabled-codec boundary cases. Check/Subunit are test-only optional dependencies.
- **F13/F15:** reject null handles before dereferencing in configuration APIs; validate compression method/direction and codec availability before changing live contexts. Invalid arguments return BADARG and preserve prior state (explicitly replace the old documented fallback policy for these setters); unavailable methods return NOTIMPL. Stage replacement contexts before releasing the old configuration. Retain established transform capacity/null validation.
- **F17:** correct difference/reorder timestamp pairs and test accessors, derived rates, and encode's cached metrics against independent timestamp differences.

## Compatibility and limits

No public layout or wire format changes. Consumers must use the generated/installed `xrif_config.h` for their build. Disabled codecs can still be identified in header metadata but cannot encode/decode payloads. Library codec support is separate from the declared file codec. Existing full-range wide-integer arithmetic and 32-bit bytepack remain deferred; do not change them or claim clean sanitizers for legacy tests exercising those limitations. Renibble concurrency and FastLZ word-alignment leads remain separate from the numbered fixes in scope.

## Validation

Use fresh builds for both codecs enabled, each enabled alone, both OFF, and default AUTO with missing dependencies. Explicit ON with missing dependencies must fail clearly. Run full CTest in these configurations and verify disabled builds have no external codec symbols/link dependencies. Compile/link/run C11 and C++17 static/shared consumers with propagated CMake dependencies, including installed-package consumers and a tests-disabled library build. Add focused regressions for zlib option changes, invalid configuration preservation, null configuration calls, unavailable codec entry points, and deterministic performance timestamps. Run focused ASan/UBSan/leak checks. Validate documentation, changed-region/new-file formatting, and whitespace. Record exact results and limitations below.

## Results

### Implementation

- `src/xrif.c`: null direction guard, validation before mutation, staged native-context replacement, and corrected difference/reorder timing pairs.
- `src/xrif_compress_zlib.c`: prepare fresh initialized streams before replacing existing ones; apply level/strategy changes to active compressors; free the stream wrapper on initialization failure. Option changes on a decompressor update metadata without replacing its context. Invalid options retain the established default-fallback/BADARG policy; failed replacement preserves the old configuration.
- `CMakeLists.txt`, `src/CMakeLists.txt`, `cmake/FindZSTD.cmake`, and `cmake/xrifConfig.cmake.in`: optional external dependency discovery, target include/link requirements, optional OpenMP, tests-disabled library builds, and installed CMake exports. The core project enables C only, with C11 on its implementation target. C++-only parents/consumers retain their own language requirements. The minimum CMake version is 3.12 because object-library link usage requirements are used.
- `src/xrif_config.h.in`, `src/xrif_compress_optional.c`, and `src/xrif.h`: generated availability macros, opaque native-context types when disabled, stable exported codec functions, and documented unsupported-codec behavior. No public layout or serialized-format changes.
- `tests/CMakeLists.txt`: target-based CTest registration, all intended existing suites, configuration regressions, and zlib-only variants when available. `xrif_test_ascii.c` checks file opening and encode/decode status and closes its fixture; its working directory is set explicitly. Initialization tests exercise codec header metadata independently of backend availability; increment, size, and decoder tests select only available codecs.
- `tests/xrif_test_configuration.c`: invalid/null configuration, disabled backends, live zlib options, initialization/allocation failures, context retention, and performance timings/rates. A separate fault-injection target substitutes only the zlib adapter to fail its next context-wrapper allocation.
- `README.md`, `src/xrif.h`, `doc/header-format.md`, and the audit status document build options, dependency propagation, API error/failure contracts, and codec metadata versus availability. The header guide distinguishes named default constants from the dispatchers' legacy zero-as-default behavior; configuration setters report BADARG for numeric zero.

### Validation

Fresh GCC 15.2 Linux x86-64 builds use CMake 4.2.3. Zlib is installed on the host; full Zstandard builds use the previously extracted headers at `/tmp/xrif-audit-deps/usr/include` and `/usr/lib/x86_64-linux-gnu/libzstd.so.1`. No system packages were installed. Build trees and logs have the `/tmp/xrif-finish-` prefix.

| Build suffix | zlib / Zstandard | OpenMP | Full CTest targets | Check cases |
| --- | --- | --- | --- | --- |
| `full` | ON / ON | Enabled | 19/19 | 758 |
| `zlib` | ON / OFF | Enabled | 19/19 | 726 |
| `zstd` | OFF / ON | Enabled | 16/16 | 652 |
| `none` | OFF / OFF | Enabled | 16/16 | 629 |
| `auto` | AUTO / AUTO, both searches disabled | Disabled | 16/16 | 628 |

The AUTO/no-OpenMP run has one fewer parallel test case because it does not test OpenMP team selection. The normal host AUTO library-only build detects zlib and omits Zstandard cleanly. Explicit ON with a disabled dependency search fails configuration for each codec, as required. Check/Subunit are not discovered for `BUILD_TESTING=OFF` builds.

Installed-package consumers compile with `-std=c11` or `-std=c++17`, `-Wall -Wextra -Werror -pedantic`, link only the selected XRIF CMake target, and round-trip every enabled codec. All 20 C/C++ static/shared combinations pass across the five configurations above, including separate C++-only projects. Build-tree C/C++ consumers also pass with both codecs/OpenMP disabled; a C++-only parent with both codecs and OpenMP enabled passes. Direct shared-library clients link with `-lxrif` alone in all four external-codec combinations.

`readelf` confirms each shared library records exactly its enabled codec dependencies; `nm` confirms disabled static archives have no corresponding unresolved codec symbols. All four combinations export the same 166 XRIF symbols. The handle is 400 bytes on this host, and native-context/OpenMP field offsets match the pre-change header (80/96/104/116). C11/C++17 headers compile with deliberately failing disabled-codec headers on the include path, and the opaque declarations coexist with real native headers included in either order.

The configuration and zlib allocation-failure targets pass **19 checks** under ASan/UBSan/LeakSanitizer with `CK_FORK=no`, `ASAN_OPTIONS=detect_leaks=1:halt_on_error=1`, and `UBSAN_OPTIONS=halt_on_error=1`. Leak detection runs outside the sandbox. Negative controls demonstrate the regressions: the pre-change core produces eight failures and one null-dereference error in the nine-case suite; the pre-change zlib adapter fails the live-options payload comparison.

Final rebuilds repeat the affected configuration, sizing, decoder, initialization, and ASCII targets and installed consumers after formatting/CMake refinements. Changed regions use clang-format 21; new C files pass whole-file formatting validation. Doxygen generates the optional-codec/API/header pages; existing layout, group, and legacy-test documentation warnings remain, with no warnings for the new configuration tests or optional-codec contracts. Markdown local links and `git diff --check` are checked.

### Limits and follow-up

F08/F12 remain explicitly deferred. Focused sanitizers avoid the existing FastLZ compression alignment path and full-range wide-integer arithmetic; the full legacy suite is not claimed sanitizer-clean. Real 32-bit/big-endian hardware and a different compiler/runtime were not tested. Renibble concurrency, vendor alignment, and existing unrelated compiler/Doxygen warnings remain separate follow-up work. This completes the six numbered findings in scope; the audit now has **15 fixed and two deferred** findings.
