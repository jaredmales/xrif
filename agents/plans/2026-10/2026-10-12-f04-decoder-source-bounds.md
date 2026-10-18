# F04 — Decoder source bounds and truncated FastLZ input

Status: Completed and verified on 2026-10-13; committed in the 2026-10-18 audit checkpoint. FastLZ repair, all-codec decoder regressions, and decoder contracts are complete.

Branch: `jrmales/audit-and-sizing-plan`, HEAD `843a3b7`, with the uncommitted F02/F03 work preserved. Basis: [F04 in the audit](2026-10-11-xrif-bug-audit.md#f04--decoder-passes-an-unchecked-source-length-to-compression-libraries).

## Findings before this repair

The original F04 bug passed `m_compressed_size` to a decoder without checking the selected source buffer's capacity. F01 added the shared check in [src/xrif_size_internal.h](../../../src/xrif_size_internal.h). The original reproduction now returns `XRIF_ERROR_INSUFFICIENT_SIZE` (`-25`): a 24-byte LZ4 source allocation filled with `0xff`, with an advertised payload length of 1,000 bytes, is rejected by `xrif_decode` without an ASan finding.

All six codec paths reach the shared validator before consuming compressed bytes. LZ4HC delegates to LZ4; NONE also requires the exact expected representation length. The all-NONE pipeline shortcut has separate checks and bypasses the codec dispatcher.

| Decoder | Source checks and relevant limits |
| --- | --- |
| NONE | Selected source capacity and reordered destination capacity; nonzero payload length must equal the expected reordered extent |
| LZ4 / LZ4HC | Input and decoded extent must fit `int`; then source/destination capacity checks |
| FastLZ | Input and decoded extent must fit `int`; then source/destination capacity checks |
| zlib | Valid decompression direction/context; source/destination capacity checks before stream reset or input-window traversal; wide totals with bounded `uInt` windows |
| Zstandard | Valid decompression direction/context; input/output extents at most `PTRDIFF_MAX`; then source/destination capacity checks |

The existing `decoder_capacities` case in [tests/xrif_test_sizes.c](../../../tests/xrif_test_sizes.c) covers all six codecs and both storage modes through `xrif_decompress`, with a length one byte beyond capacity. It does not directly cover each adapter, exact source boundaries, zero-length inputs across codecs, source-buffer selection isolation, or malformed payloads that fit within their declared capacity. F03 concentrates on raw/reordered storage and leaves compressed-input validation to this work.

### Newly reproduced defect: truncated FastLZ level-2 match

There is a separate **P1 out-of-bounds read** in the bundled [src/fastlz/fastlz.c](../../../src/fastlz/fastlz.c), `fastlz2_decompress`, currently line 501. After consuming a match control byte at the end of input, the decoder reads the missing offset byte with `code = *ip++`. This read has no preceding bound check for an ordinary short match.

Reproduction configuration: four UINT8 pixels, difference NONE, reorder NONE, compression FastLZ, separate compressed storage. Raw and reordered buffers each have four bytes. The compressed source is an actual three-byte allocation containing:

```text
20 41 20
```

Both `m_compressed_size` and `m_compressed_buffer_size` equal 3. The XRIF source-capacity guard correctly accepts those lengths, but both `xrif_decompress_fastlz` and `xrif_decode` produce an ASan heap-buffer-overflow: a one-byte read immediately beyond that source allocation. A complete four-byte control, `20 41 20 00`, successfully decodes to `AAAA`.

This is not a falsely inflated capacity or the original oversized-length case. It needs a parser boundary repair; checking `m_compressed_size <= capacity` cannot establish that the encoded tokens are complete. A blanket minimum-length restriction would also be wrong because valid tiny FastLZ streams remain supported.

## Upstream comparison and reporting

Checked the official `ariya/FastLZ` repository on 2026-10-12. Our two vendored source files exactly match upstream commit [`9e9a5be2b6bfa899f48d1e7998971d580b1cd5b3`](https://github.com/ariya/FastLZ/commit/9e9a5be2b6bfa899f48d1e7998971d580b1cd5b3), dated 2020-06-02, and identify as 0.5.0. The latest tag is still [0.5.0](https://github.com/ariya/FastLZ/tags); latest master is [`b1342dabcf5257ab303743c9332fe75e9147a011`](https://github.com/ariya/FastLZ/commit/b1342dabcf5257ab303743c9332fe75e9147a011), dated 2024-08-02. Both still reproduce the exact truncated-input overread under ASan, including in a FastLZ-only probe without XRIF. Updating the dependency alone would not fix it.

There is already an open [upstream PR #12](https://github.com/ariya/FastLZ/pull/12), head `d29d1abeb1d503db15586788249011ea8a753b70`, submitted 2026-09-07, addressing these input reads. The repository has issues disabled. Its three added checks were applied unchanged in a temporary directory and tested: the truncated three-byte input is safely rejected, but the complete four-byte `AAAA` control also returns failure. The offset check `ip <= ip_bound` requires two remaining bytes, while the ordinary match offset consumes only one. Our patch uses `ip < ip_limit` and retains a regression for terminal matches in both levels, including extended-length matches.

An independent reproduction and this compatibility concern would be useful feedback on the existing PR. No upstream issue, comment, or pull request has been posted from this session.

## Scope and contracts

Define `L = m_compressed_size`, `C` as the selected compressed-source capacity, and `E` as the checked reordered extent including method padding:

| Storage mode | Selected source | Capacity |
| --- | --- | --- |
| Compression on raw | `m_raw_buffer` | `m_raw_buffer_size` |
| Separate compressed storage | `m_compressed_buffer` | `m_compressed_buffer_size` |

With otherwise valid geometry, configuration, destination, and representable codec lengths, require `0 < L <= C` before backend input access. `L > C` returns `XRIF_ERROR_INSUFFICIENT_SIZE`; zero length returns `XRIF_ERROR_INVALID_SIZE`; a missing required source/destination returns `XRIF_ERROR_NOT_SETUP`. Preserve existing codec-specific error precedence rather than introducing an unrelated API normalization. In particular, signed-range and context checks can precede capacity checks, and the all-NONE shortcut rejects a mismatched payload length as invalid size before checking separate source capacity.

Direct decompression writes the reordered buffer and only needs raw storage when that storage is the compressed source. Full `xrif_decode` additionally requires valid raw destination storage for later stages. Tests must distinguish these requirements so an earlier raw check does not conceal a source-capacity bug.

Capacity/length preflight rejection must not change payload bytes, destination bytes, buffer pointers, capacities, or ownership, and must occur before invoking a backend. Once parsing starts, a malformed payload may leave partial output or changed codec state; no rollback is promised. Bounds and safe cleanup are required even on those errors. Do not compare whole handles or require unchanged timing fields.

Capacity means accessible storage, not bytes successfully obtained from a file or socket. Header loading only validates metadata and does not establish payload availability. Callers must verify that the complete declared payload was actually read before decoding; a large enough allocation alone cannot prove this. Keep the existing API and header formats, including uint64_t version-1 payload lengths and host/codec limits.

## Broader F04 plan

The user first requested the FastLZ patch specifically, then authorized finishing the remaining F04 work on 2026-10-13. All steps below are complete; implementation and verification records follow.

1. **Add focused decoder regressions.** Add `tests/xrif_test_decoder_bounds.c` following the existing production-library Check target pattern and register it in both CMake files. Cover all six direct adapters, `xrif_decompress`, and `xrif_decode`, in both source modes. Include the original LZ4 reproduction and the new FastLZ truncated-match reproduction. Use real small allocations, aligned where typed access requires it, with independent source/destination boundaries and explicit Doxygen references.

2. **Repair the FastLZ parser read (completed below).** Add the missing input-availability check before consuming the level-2 match offset. Review adjacent literal, extended-length, and far-distance reads in both levels and add targeted cases at their input boundaries. This is a directly necessary vendor correction, not incidental dependency cleanup: preserve bundled style and licensing, do not run the project formatter over bundled code, and do not upgrade or rewrite the codec. Return the backend's existing failure value so XRIF reports `XRIF_ERROR_LIBERR`. Keep valid payloads, both FastLZ levels, tiny literal encodings, and wire format unchanged. Do not mask the read by padding or copying input into a larger allocation.

3. **Complete the source/length matrix.** Exercise exact and oversized valid storage, `L = C + 1`, a physically short source with truthful capacity, non-null zero capacity, zero payload length, missing selected storage, and independent destination shortages. Set the unused source pointer to NULL or give it a conflicting capacity to prove that only the selected source is checked. Positive direct separate-buffer decompression may omit raw storage; pipeline positives must provide it. Use valid contexts/directions for zlib and Zstandard so setup errors do not mask the intended case.

4. **Cover limits, headers, and malformed data.** Check source lengths at and just above `INT_MAX` for LZ4/LZ4HC/FastLZ and `PTRDIFF_MAX` for Zstandard, conditional on host representability. Use honest small allocations: at the representable limit expect a capacity error; above the codec limit expect invalid size before narrowing. Exercise zlib's existing forced-small-window pattern with valid streams and truncated trailers, without restoring a global 32-bit limit. Add header-driven oversized-length rejection for both header versions and a version-1 length above `UINT32_MAX` on capable hosts; parsing a representable header must not imply its payload is available. Use selected truncations of valid streams and explicit malformed FastLZ tokens, alongside exact-source successful controls. Do not assume arbitrary bit flips are detectable corruption in codecs without integrity checks, or change trailing-data acceptance as part of this fix.

5. **Document and record the result.** Update the decoder contracts and affected buffer/length field comments in [src/xrif.h](../../../src/xrif.h). Document source selection, capacity versus readable payload, destination padding, relevant errors and context prerequisites, and partial output after backend failure. Correct the stale LZ4/LZ4HC claim that errors include a backend code offset; the current adapters return `XRIF_ERROR_LIBERR`. Clarify payload-read responsibility in [doc/header-format.md](../../../doc/header-format.md). Update this plan and the audit with exact coverage, any guard changes beyond the confirmed FastLZ fix, and sanitizer limitations.

### Regression matrix

| Case | Required result |
| --- | --- |
| Original 24-byte LZ4 source, declared length 1,000 | Insufficient-size rejection before backend access |
| Each direct/dispatch/pipeline path, `L = C + 1` | Selected source guard rejects with valid other prerequisites |
| Valid payload in an exact allocation and in a larger allocation | Successful expected output, intact destination guards |
| Unused source absent or too small | Does not prevent a valid selected-source decode |
| Selected source absent; non-null zero capacity; zero length | Correct isolated setup/capacity/length error |
| Reordered destination one byte short | Rejection independent of source validity; retain padded extent requirements |
| Codec integer limit and limit + 1 | Capacity error versus invalid size, with no narrowing or large allocation |
| Version-0/version-1 length exceeds actual source | Header read does not legitimize an unavailable payload; decoding rejects |
| FastLZ `20 41 20`, exact three-byte source | Safe backend failure through direct, dispatch, and pipeline paths |
| FastLZ `20 41 20 00`, exact four-byte source | Decode `AAAA` successfully |
| FastLZ level-1/2 literal, match, extended-length, and far-distance boundaries | Safe bounded behavior; complete controls remain compatible |
| Selected valid-stream truncations, including zlib window/trailer boundaries | Bounded failure where truncation removes required data; no demand for output rollback |
| All-NONE shortcut | Exact complete payload succeeds without reordered storage; existing size/error precedence retained |

## Validation and acceptance

- Use a fresh normal build and run the new decoder target with initialization, size, allocation, and capacity suites. Confirm CTest registration. If a zlib window variant is added, run it explicitly as well.
- Run the new cases with ASan/UBSan. Actual exact-size input allocations are necessary to expose input overreads; byte canaries alone cannot detect reads. Use small benign image values and serial transforms to avoid unrelated arithmetic/race findings. Existing FastLZ word-access alignment warnings must be reported separately, not described as a clean UBSan run or globally suppressed.
- Link bundled codec code with sanitizer instrumentation. Installed zlib/Zstandard binaries may be uninstrumented; clean wrapper tests do not establish exhaustive backend memory safety. Add guard-page probes or an instrumented dependency build if observations require checking an external backend's reads.
- Run LeakSanitizer outside the sandbox if thread attachment is denied, as successfully done for F03. Require safe cleanup after non-crashing failure cases.
- Keep a temporary negative control outside the working tree: omit the shared source-capacity rejection and require the original regression to fail. Restore the old FastLZ parser in a second temporary control and require the three-byte reproduction to fail under ASan. Neither altered copy belongs in production.
- Because bundled decoding changes, run focused valid FastLZ level-1/2 round trips at tiny and larger sizes, with match-heavy and literal-heavy data. Preserve small-input byte compatibility. Run the existing small all-codec round trips and header/payload controls. Any production/header changes also get C11/C++17 static/shared consumer checks.
- Format new project C files and changed project-owned regions with clang-format 21; leave bundled style intact. Validate Doxygen, Markdown links, and `git diff --check`.

Acceptance requires safe rejection of both the original inflated-length input and the newly confirmed truncated FastLZ token, complete coverage of selected-source bounds at all public decoder entry paths, passing positive controls, and accurate documentation. No multi-gigabyte allocation, actual 32-bit execution, full codec fuzzing campaign, or repair of independent audit findings is implied.

## Review-pass evidence

Reviewed shared preflight, all six adapters, decode dispatch and the all-NONE shortcut, current decoder tests, header loading contracts, and the relevant bundled FastLZ parser. Ran a temporary probe at `/tmp/xrif-f04-review.c` against the current instrumented production archive `/tmp/xrif-f03-asan/src/libxrif.a`:

```sh
cc -std=c11 -g -Wall -Wextra -fsanitize=address,undefined \
  -fno-omit-frame-pointer -no-pie -fopenmp \
  -Isrc -I/tmp/xrif-audit-deps/usr/include /tmp/xrif-f04-review.c \
  /tmp/xrif-f03-asan/src/libxrif.a -lz \
  /usr/lib/x86_64-linux-gnu/libzstd.so.1 -o /tmp/xrif-f04-review
```

With `ASAN_OPTIONS=detect_leaks=0:halt_on_error=1` and `UBSAN_OPTIONS=halt_on_error=1`:

| Probe mode | Observed result |
| --- | --- |
| `oversized` | Exit 0; original LZ4 reproduction returned `-25`, no sanitizer diagnostic |
| `valid` | Exit 0; four-byte FastLZ control decoded to `AAAA`, no sanitizer diagnostic |
| `direct` | Exit 1; one-byte heap-buffer-overflow read at `fastlz.c:501`, called by `xrif_decompress_fastlz` |
| `truncated` | Exit 1; same read reached through `xrif_decode` |

Logs are `/tmp/xrif-f04-{oversized,valid,direct,truncated}.log`. Leak detection was disabled for these intentionally aborting probes. These observations predate the repair; the implementation and subsequent tests are recorded below.

### Standalone truncated-input reproduction

Save the following as a separate C probe and link with the same instrumented archive and flags. No argument uses the truncated input; any argument selects the complete control. Replace `xrif_decode(h)` with `xrif_decompress_fastlz(h)` to exercise the direct path.

```c
#include "xrif.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
    (void)argv;
    const unsigned char payload[] = {0x20, 0x41, 0x20, 0x00};
    size_t length = argc > 1 ? 4 : 3;
    xrif_t h;
    if(xrif_new(&h)) return 2;
    h->m_compress_on_raw = 0;
    if(xrif_set_size(h, 4, 1, 1, 1, XRIF_TYPECODE_UINT8) ||
       xrif_configure(h, XRIF_DIFFERENCE_NONE, XRIF_REORDER_NONE, XRIF_COMPRESS_FASTLZ) ||
       xrif_allocate_raw(h) || xrif_allocate_reordered(h))
    {
        xrif_delete(h);
        return 2;
    }
    char *source = malloc(length);
    if(!source) { xrif_delete(h); return 2; }
    memcpy(source, payload, length);
    h->m_compressed_buffer = source; /* Borrowed, exactly length bytes. */
    h->m_compressed_buffer_size = length;
    h->m_compressed_size = length;
    int result = xrif_decode(h);
    fprintf(stderr, "result=%d\n", result);
    int ok = argc > 1 ? result == XRIF_NOERROR && !memcmp(h->m_raw_buffer, "AAAA", 4)
                      : result != XRIF_NOERROR;
    xrif_delete(h);
    free(source);
    return ok ? 0 : 1;
}
```

## FastLZ implementation — 2026-10-13

The user authorized patching vendored FastLZ and/or adding defensive checks in XRIF's calls. The fix is in the parser, where token completeness can be checked without allocating padded input or duplicating the format parser in XRIF:

- [src/fastlz/fastlz.c](../../../src/fastlz/fastlz.c) checks `ip < ip_limit` before reading match offsets in both levels. The public decoder rejects input shorter than two bytes and output capacity below one before reading the level or forming `ip_limit - 2`. The initial literal run requires at least a control byte and one literal. A null pointer with a positive declared length is still outside the backend caller contract.
- [src/fastlz/XRIF-PATCHES.md](../../../src/fastlz/XRIF-PATCHES.md) records the exact imported revision, local changes, upstream PR, and compatibility requirement for a future dependency update. Bundled formatting, license, and version identifier are preserved.
- Existing XRIF preflight already rejects null selected storage, zero advertised length, source/destination shortages, and lengths beyond `INT_MAX`. No additional wrapper guard or public ABI change was needed. Backend parse failures continue to map to `XRIF_ERROR_LIBERR`; length mismatches remain `XRIF_ERROR_INVALID_SIZE`. Parsing can leave partial reordered output.
- [tests/xrif_test_fastlz_bounds.c](../../../tests/xrif_test_fastlz_bounds.c) links to production code and is registered in both CMake files. It contains 48 Check cases: 44 boundary cases and four parameterized round-trip cases. Nineteen explicit streams cover both levels, tiny literals, terminal short/long matches, extended-length tokens, missing offsets, malformed far distances, bad backreferences, and unknown levels. They exercise the backend plus XRIF direct, dispatch, and full-decode entry points in both source modes. Separate source allocations are exact; full decode on raw storage also reserves the raw output extent, so the raw preflight does not mask codec behavior.
- The boundary tests check preflight preservation of bytes and storage ownership, lengths above capacity/`INT_MAX`, zero length, and a short reordered destination. Every prefix of a valid 8,454-byte level-2 stream exercises literal and far-distance parsing with exact allocations. Some prefixes are complete shorter streams, so tests require safe bounded results rather than rejecting every prefix indiscriminately. Existing level-1 acceptance of a single trailing byte is retained; XRIF rejects a decoded size mismatch.
- The four round-trip cases cover both levels and storage modes over nine lengths (1–70,000 bytes) and three patterns, for 108 round trips. Tiny-stream byte encodings are checked explicitly. [src/xrif.h](../../../src/xrif.h) now documents FastLZ source selection, preflight and parse errors, and partial output. [doc/header-format.md](../../../doc/header-format.md) clarifies that a caller must verify bytes actually read, independently of allocation capacity and header metadata.

### Verification

A fresh normal build in `/tmp/xrif-f04-build` compiled all targets, using the same extracted zstd headers and installed library as F03. All six focused CTest targets passed: initialization/header (18 checks), size boundaries (14), zlib window boundaries (14), allocation failures (86), transform capacities (249), and FastLZ boundaries/compatibility (48), totaling 429 Check cases. Existing Bayer, bundled FastLZ fallthrough, and legacy test warnings remain. The unrelated stale full-CTest registration remains outside this run.

A fresh `/tmp/xrif-f04-asan` build uses `-fsanitize=address,undefined -fno-omit-frame-pointer` and executable linker flags `-fsanitize=address,undefined -no-pie`. With `CK_FORK=no CK_RUN_CASE=bounds ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1`, all 44 boundary checks passed with no ASan/UBSan diagnostics. The same 44 checks passed outside the sandbox with `detect_leaks=1`, no leak diagnostics, and exit status zero.

The four round-trip cases also passed under ASan/UBSan with `UBSAN_OPTIONS=halt_on_error=0:print_stacktrace=1`. No ASan error occurred. UBSan reported the previously documented misaligned word loads/stores in the unchanged FastLZ compression helpers; this compatibility run is **not** a clean UBSan run. These portability issues are separate from the decoder bounds repair and were not suppressed.

A temporary negative control under `/tmp/xrif-f04-negative` removed only the new level-2 offset check. The new `backend_streams` test then failed with an ASan one-byte heap-buffer-overflow at the original missing-offset read. Production files were not modified for this control.

C11 and C++17 consumers compiled, linked, and ran against both static and shared libraries with strict warnings, explicitly linking the existing codec/OpenMP dependencies. New project test formatting, changed header regions, Doxygen references, Markdown links, and whitespace were checked. No real 32-bit execution, exhaustive codec fuzzing, or broad dependency upgrade is claimed. F02/F03 work and unrelated `benchmarks/` files remain intact.


## All-codec completion — 2026-10-13

The original source-capacity guard from F01 passes the completed matrix without further production changes. The only F04 executable-code repair remains the five-line vendored FastLZ change above. There are no new ABI, header format, codec limits, or trailing-data policy changes.

### Implementation

- Added [tests/xrif_test_decoder_bounds.c](../../../tests/xrif_test_decoder_bounds.c), registered in both CMake files as `xrif_test_decoder_bounds` and `xrif_test_decoder_bounds_zlib_windows`. Both link the production static archive; the second substitutes only the zlib adapter compiled with `XRIF_ZLIB_WINDOW_SIZE=17`.
- Each target runs 57 Check cases: 36 codec/storage/entry-point matrix cases, four codec-limit cases, six truncation cases, the original LZ4 reproduction, six header-length cases, two all-NONE shortcut cases, and two zlib trailer cases. Cases contain additional independent fault/control loops.
- The matrix covers all six direct adapters, the dispatcher, and full decoding in both storage modes. A real encoded INT16 image uses eight raw bytes and twelve reordered bytes, testing padding independently of raw output size. Exact and oversized source/destination capacities succeed. Actual short allocations, non-null zero capacity, zero payload length, missing selected storage, one-byte-short and missing reordered destinations, and `L = C + 1` reject without changing buffer contents, capacities, pointers, length, or ownership. Separate-buffer direct/dispatcher positives omit raw storage. Unused-source pointers with conflicting capacities do not affect decoding; full decoding separately checks missing/short raw output. On-raw full decoding still needs the raw extent, so zero raw capacity is necessarily rejected by its earlier raw check.
- Source lengths at `INT_MAX` (LZ4/LZ4HC/FastLZ) and `PTRDIFF_MAX` (Zstandard) reject for insufficient real capacity; limit + 1 rejects as invalid size before narrowing. Both header versions load a declared 1,000-byte payload into a handle whose actual selected source is small, then decoding rejects it. Version 1 additionally retains a length of `UINT32_MAX + 1` on this 64-bit host; NONE/zlib/Zstandard reject the unavailable capacity, while int-limited codecs reject the length. Header parsing does not allocate or validate payload availability.
- Selected one-byte, midpoint, and final-byte truncations of valid streams fail safely. Source allocations are exact for direct/dispatcher calls and for separate-buffer full decoding; on-raw full decoding also reserves its raw output extent. The dedicated FastLZ suite retains exact malformed-token reproductions and valid terminal-match controls.
- zlib tests use an incompressible 256-byte image, exact input/output controls, each of the last five bytes removed, and 17-/18-byte input prefixes. The normal and forced-window variants exercise complete output followed by trailer processing and truncated streams. FastLZ fixtures use its existing tiny literal encoder (twelve bytes), so this decoder-focused sanitizer run does not execute the separately known unaligned compression helpers.
- [src/xrif.h](../../../src/xrif.h) now has a shared `xrif_decoder_buffers` documentation page, links from all direct decoders and the pipeline/dispatcher, accurate capacity/length field descriptions, context prerequisites, codec limits, and partial-output/error contracts. It corrects the stale LZ4/LZ4HC backend-code-offset claim and fills in zlib/Zstandard decoder documentation. Only comments and whitespace changed in the public header during this completion step. [doc/header-format.md](../../../doc/header-format.md) retains the payload-read responsibility clarification added with the FastLZ repair.

### Verification

Fresh normal build: `/tmp/xrif-f04-finish-build`, configured with `-DCMAKE_BUILD_TYPE=Debug`, `-DCMAKE_C_FLAGS='-g -Wall -Wextra -I/tmp/xrif-audit-deps/usr/include'`, and `-DLIBZSTD=/usr/lib/x86_64-linux-gnu/libzstd.so.1`. All targets compiled. The eight focused CTest targets passed, totaling **543 Check cases**: initialization/header 18, size boundaries 14, forced zlib size windows 14, allocation failures 86, transform capacities 249, FastLZ boundaries/compatibility 48, decoder bounds 57, and forced zlib decoder windows 57. Log: `/tmp/xrif-f04-finish-focused.log`. Existing legacy test/Bayer/vendor warnings and the unrelated stale full-CTest registration remain outside this fix.

Fresh sanitizer build: `/tmp/xrif-f04-finish-asan`, adding `-fsanitize=address,undefined -fno-omit-frame-pointer` and executable linker flags `-fsanitize=address,undefined -no-pie`. Both new decoder suites passed with `CK_FORK=no ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1`. Both also passed outside the sandbox with `detect_leaks=1`: **114 new checks clean under ASan/UBSan/LeakSanitizer**, with no leak diagnostics. Logs: `/tmp/xrif-f04-finish-asan-tests.log` and `/tmp/xrif-f04-finish-lsan.log`. The earlier 44 FastLZ boundary checks and their clean sanitizer/leak runs remain recorded above; the separate FastLZ compression alignment warnings were not suppressed or claimed fixed.

A temporary negative control in `/tmp/xrif-f04-finish-negative` compiled the LZ4 adapter with only the decoder source-capacity comparison removed from its private validator copy. Running the new `original_lz4` case against the instrumented production archive then failed with an ASan one-byte heap-buffer-overflow immediately beyond the 24-byte source, reached through `xrif_decode`. The production tree was unchanged. Together with the earlier FastLZ parser negative control, this verifies that regressions detect both F04 defects.

C11 and C++17 consumers compiled with `-Wall -Wextra -Werror -pedantic`, linked and ran against static and shared libraries. They check safe rejection of the truncated FastLZ match and successful full decoding of its complete control. Existing codec/OpenMP dependencies were linked explicitly. The new test passed clang-format 21; only changed public-header regions were formatted. Doxygen generated the decoder page and resolved the new API/test references; existing documentation warnings remain. Local Markdown targets, public-header token stability, and `git diff --check` were checked.

Validation limits: these tests ran on a 64-bit host, with small honest allocations and installed zlib/Zstandard binaries that are not sanitizer-instrumented. This is not a multi-gigabyte allocation test, real 32-bit run, exhaustive codec fuzzing, or proof of all external backend memory safety. No remaining F04 implementation item is open. Known FastLZ compression alignment/portability warnings are separate follow-up; optional feedback on upstream PR #12 has not been posted. F02/F03 changes and unrelated `benchmarks/` files remain preserved, and no commit or push was requested for this completion step.
