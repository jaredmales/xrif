# Private XRIF handles and a fixed-capacity registry

**Implemented on `jrmales/generational-handles`.** The starting point was the public pointer API on `dev` at `b3f45a9`. The reviewed plan was committed separately as `346dc83`.

## Decision and scope

Use a fixed-capacity registry with a build-time default of **256 simultaneous handles per library instance**. The limit applies to live handles. Keep the registry private. Permit simultaneous readers of one handle. Give each modifying call exclusive access to that handle. Reject conflicting calls, including deletion, immediately with `XRIF_ERROR_BUSY` where the return type permits. Do not queue or defer deletion.

Cache the compression bound supplied by the linked zlib during configuration. Use a temporary local deflater for a standalone zlib size query without a matching cached bound. All size queries take shared access and leave the handle unchanged.

### Migration decisions

- Replace the public pointer API in one migration. Keep the familiar create, use, reset and delete calls. Retire caller-allocated handle structures and the public initializer. Consumers must rebuild.
- Represent each ID as a 64-bit value. Use the same layout in every build, regardless of registry capacity. A copied ID is an alias and does not extend the object's lifetime.
- Keep getter signatures. Calls with no separate error channel return a sentinel when rejected. Applications needing precise errors from such getters would need a follow-up API.
- Keep existing buffer and codec pointer getters as borrowed views. Their use after return requires caller coordination.

## Problem and rationale

An address can be reused after deletion. A generation stored in both the caller's ID and the registry lets the library reject an earlier ID even after slot reuse. A fixed table retains generation history without allocating or growing the registry. Handle objects and image buffers can still be allocated on demand.

## Public API and migration

| Current use | Proposed replacement or behavior |
| --- | --- |
| Pointer-valued `xrif_t` and comparisons with `NULL` | Integer `xrif_t` and `XRIF_NULL_HANDLE` (zero). Treat its contents as opaque. |
| `xrif_new(&h)` | Same call. Pass writable output storage. Do not overwrite the only copy of a live ID. |
| Stack or embedded `xrif_handle` and `xrif_initialize_handle()` | Store an ID, obtain it with `xrif_new()` and release it with `xrif_delete()`. Move initialization into the private implementation. |
| Direct field access | Use the public accessors. For example, use `xrif_raw_buffer(h)` to obtain the buffer and `xrif_compression_ratio(h)` to read the cached ratio. |
| `xrif_reset(h)` | Release owned resources and restore defaults under exclusive access. Keep the ID and generation valid. |
| `xrif_delete(h)` | Keep the by-value signature. On success all copies become stale. The caller may clear its own variable. On busy rejection the ID stays live. |

IDs belong to one loaded library instance. Separate statically linked copies and reloaded libraries can issue identical numbers. Do not persist IDs or exchange them across instances. An ID is not an authorization credential. Existing pointer-based binaries must not load the replacement as a drop-in library. Document the ABI break in the release and distinguish the new shared library at packaging time. Keep `XRIF_VERSION` and both header formats unchanged.

## Registry lifecycle

1. Make `xrif_handle` private. Use a 64-bit `xrif_t` with a 16-bit slot index and a 48-bit generation. Reserve zero as the null ID, start generations at one and retire exhausted slots instead of wrapping. Validate the index against the configured capacity before indexing.
2. Add a CMake setting `XRIF_MAX_HANDLES` defaulting to 256, with a range of 1 through 65536. Statically initialize the table and its lock. Use a POSIX mutex on Linux and macOS and an SRW lock on Windows. No public startup call is required.
3. Reserve an unused slot under the registry lock. Initialize its resources outside the lock, then publish the live slot under the lock. Roll back the reservation on failure. Report capacity exhaustion separately from allocation failure and leave the output ID zero on failure.
4. Resolve each ID once at the public entry point. Internal routines use the private pointer for the duration of that call. Avoid registry locking in processing loops and release the reference on every exit, including errors, after all workers finish.
5. On deletion, mark the slot as closing under the lock. Release resources outside the lock. Advance the generation before making the slot available again, or retire it after the last generation. Once invalidated, an ID stays stale even if backend cleanup reports an error. Never wrap to an earlier generation.

Only live slots accept calls. Reserved, closing and retired slots count against available capacity. A bounded scan for a free slot during creation keeps allocation simple. Normal calls index directly into the table. The registry owns no per-handle resources after the last successful cleanup and retains its generation history.

## Access and deletion contract

Keep a reader count and a writer flag in each live slot. Under the same registry lock, check the index, live state and generation, then test and acquire the requested access before exposing the private pointer. Never read a handle field to decide whether access is allowed. Check for reader count overflow. Release the registry lock before doing codec work. Different handles may run concurrently.

| Current access on this handle | New reader | New writer | Delete |
| --- | --- | --- | --- |
| Idle | Admit | Admit | Invalidate and destroy |
| One or more readers | Admit | Reject | Reject |
| Writer | Reject | Reject | Reject |

- Rejection leaves the handle, generation, buffers, codec contexts and output arguments unchanged. The caller can retry after coordinating with the active user. The short registry lock can contend, but a conflicting call never waits for an operation to finish.
- Release decrements the reader count or clears the writer flag under the registry lock, including on errors. Access lasts until all worker threads and measurement updates are done. Private calls within an admitted operation reuse its access. Calling a public wrapper recursively would reject the operation against itself.
- Deletion requires an idle slot. Invalidate it under the lock before freeing resources. Reject the old ID as stale from that point onward. Perform destruction outside the registry lock and make the slot reusable only after cleanup. A successful delete is synchronous.

## Classifying calls

Classify by effects on the handle, its buffers and codec state, including effects of callees.

- **Shared** access covers field getters, cached and live measurements, all size queries and both header writers. Header writers only read the handle. The caller must supply independent output storage.
- **Exclusive** access covers reset, setters, configuration, allocation, buffer replacement, header readers, codec setup and shutdown, encode, decode and all direct transform and codec calls. Header readers update handle metadata.
- **Lifecycle** operations create and delete slots under the registry protocol. Functions without a handle need no slot access.

## Cached zlib bound

Use [zlib's deflateBound()](https://zlib.net/manual.html#Advanced) with a freshly initialized deflater using XRIF's actual settings. This lets the linked library determine the required capacity as zlib evolves. Keep checked arithmetic and representability checks for the input and result. The existing conservative arithmetic serves only as an overflow guard.

- Store the bound privately with the reordered byte count and effective compression settings that produced it. Reuse a matching result across frames. No cache contents enter a serialized header.
- Refresh under exclusive access once both geometry and zlib configuration are available, in either order. Account for changes to dimensions, type, reorder method, level, strategy, codec setup and direction. Use the newly initialized compressor when available. If a decoder needs a new bound, use a temporary deflater during configuration and release it promptly. Never pass an inflate stream to `deflateBound()`.
- Commit the bound with the effective settings. Preserve the old result on rollback, refresh for setters that apply defaults even on error, and clear invalid entries on reset or metadata replacement. Header parsing must not alter a shared codec context in a staged copy.
- On a cache hit, `xrif_min_compressed_size_zlib()`, `xrif_min_compressed_size()` and `xrif_min_raw_size()` need no stream allocation or cache update. Use the same bound for buffer validation and compression.
- A caller can request a zlib bound before selecting zlib, including on a handle configured for another codec. For an uncached query with valid metadata, use a temporary local deflater and release it on every path after successful initialization. Repeated uncached queries can allocate on each call. Return zero for unavailable zlib, invalid sizes, overflow or failed temporary initialization. Never attach a stream or fill the cache under shared access.

## Error reporting and ownership

For a well-formed call, check for a stale or out-of-range ID before testing contention. A stale ID must never report the access state of a replacement object. Reject a conflicting request before reading or modifying private data.

| Condition | Status |
| --- | --- |
| Null pointer argument such as `xrif_new(NULL)` | Existing `XRIF_ERROR_NULLPTR`, subject to the existing buffer setter contracts |
| Zero, malformed, stale or out-of-range ID | New `XRIF_ERROR_INVALID_HANDLE` |
| Conflicting access or reader count exhausted | New `XRIF_ERROR_BUSY` |
| No slot available on creation | New `XRIF_ERROR_HANDLE_LIMIT` |
| Allocation fails after reserving a slot | Existing `XRIF_ERROR_MALLOC` |

Keep existing error numbers. Assign distinct unused values to the new statuses. For calls returning a value directly, use the following conventions for rejection.

| Result type | Invalid ID or conflict result |
| --- | --- |
| Status or getter that already reports signed error codes | `XRIF_ERROR_INVALID_HANDLE` or `XRIF_ERROR_BUSY`, respectively |
| Value-only numeric getter or size query | Zero |
| Pointer getter | `NULL` |
| Timestamp getter | Zero seconds and nanoseconds |

Preserve existing getter return types. Some values are ambiguous, including zero measurements and signed codec levels that can overlap error codes. If callers need unambiguous error reporting for a particular getter, a follow-up can add a status-returning form with an output parameter. Do not store a last error on the busy handle or rely on a separate availability check that would race with the next call.

A pointer getter protects only the act of obtaining the pointer. Callers must coordinate its subsequent use with any operation that can modify or free the storage. The registry cannot protect direct writes, shared external buffers used by separate handles or memory freed by its owner.

## Implementation sequence

1. Inventory the public declarations and exported symbols. Record each call's access class, rejection result and corresponding test. Separate public API functions from the existing type-specific transform helpers. Keep helpers that take private pointers internal.
2. Add the private handle definition, registry and platform lock implementation under `src/`. Keep synchronization state outside the handle so internal metadata copies never duplicate locks or reader counts. Configure capacity and thread dependencies in the root and source CMake files and propagate any required dependency through `cmake/xrifConfig.cmake.in`. Keep private headers out of the install.
3. Move the current implementation in `src/xrif.c`, codec and transform files and `src/xrif_size_internal.h` to private pointer-based functions. Add checked public entry points for the new `src/xrif.h` contract. Include disabled codec stubs. Switch the public API and its consumers together so no intermediate release mixes pointers and IDs.
4. Migrate tests in `tests/` and their CMake targets. Use public operations for consumer tests. Isolate deliberate corruption, allocation fault injection and internal geometry checks in private fixtures. Preserve the existing failure paths and Doxygen test links. Update `README.md`, `doc/overview.h` and API comments with lifetime rules, error results and build instructions.
5. Run the validation below and record actual results, unavailable platforms and follow-up work here before considering the migration complete.

## Test plan for implementation

Add a Check suite using test-only synchronization points immediately after admission and after invalidation, outside the registry lock. Let the test thread hold and release the worker at each point. Use a timeout to detect deadlock and explicit handshakes to establish ordering. Keep the hooks out of production binaries.

| Scenario | Required outcome |
| --- | --- |
| Hold two readers on one ID, then release them in turn | Both readers enter. Modification and deletion stay busy until the final reader leaves. Exercise reader count overflow without allowing wraparound. |
| Pause an encode or decode and try every access class | Same-handle readers, setters, reset, allocation, direct transform and codec calls, a second encode or decode and deletion are rejected. A second handle completes work while the first is paused. |
| Release a writer after success and after an injected failure | Subsequent accesses and deletion succeed. Nested calls never reacquire the slot. All workers have finished before release. |
| Attempt deletion during use, then retry | Rejection leaves the ID usable and cleanup unstarted. A later successful deletion cleans up exactly once. |
| Pause deletion immediately after invalidation | New acquisitions and repeated deletion reject the old ID. The slot remains unavailable until cleanup finishes. Reuse changes the generation. |
| Pass invalid IDs and fill the registry | Reject zero, out-of-range indices and stale generations, including against a busy replacement. Check capacities 1 and 256, exhaustion, recovery after failed initialization and retirement at generation exhaustion. |
| Race two creators for the final slot | Exactly one obtains the slot. On capacity or allocation failure the caller receives a zero ID. No partially initialized slot is visible. |
| Reset a handle and delete through a copied ID | Reset preserves the ID and restores defaults. Successful deletion invalidates every alias. Cleanup failure after invalidation cannot restore the ID. |
| Check shared size queries and header access | Header writers and all three zlib-related size queries can run with another reader. Header readers require exclusive access. Verify repeated cached queries allocate nothing and leave the handle and codec state unchanged. |
| Verify the zlib cache through configuration changes | Compare with a fresh matching deflater from the linked zlib. Cover both setup orders, changes to geometry and options, default-on-error setters, direction switches, header replacement, rollback and reset. Round-trip with exactly the reported capacity. |
| Query without a matching zlib cache | Test standalone queries on a different codec, metadata-only handles, disabled zlib, overflow and temporary allocation failure. Check that no stream is installed, replaced or leaked. |
| Check rejection results | Assert the exact status or sentinel for each return family. Compare caller output buffers and header lengths against saved values. Check private state only after the worker is quiescent. |

Run C11 and C++17 static and shared consumers, the existing codec round trips and configurations with optional codecs and OpenMP enabled and disabled. Exercise Linux, macOS and Windows lock implementations. Run ThreadSanitizer where supported and separate AddressSanitizer and UndefinedBehaviorSanitizer builds. Review every public handle entry point against its declared access class, including optional codec stubs.

Use fresh CMake builds. Check the default, minimum and maximum capacities, reject invalid configuration values and limit the one-slot build to compatible tests. Compile installed-package examples, verify no private headers are required, compare exported symbols and confirm existing version-0 reads and version-1 wire fixtures. Rebuild Doxygen, compare warnings with the baseline and check changed regions with clang-format 21.

## Implementation record

- `src/xrif_registry.c` owns reservation, publication, admission, release, invalidation and retirement. `src/xrif_operations.h` lists the access mode and rejection result for each wrapped call. The private declarations and the public wrappers expand this same list. Creation and deletion manage their own transitions.
- `src/xrif_internal.h` holds the private context. Codecs, transforms, geometry validation and nested pipeline stages take context pointers. The ABI-specific shared library name is `xrif-2`. The CMake target names and wire format are unchanged. Rebuild consumers, including static consumers.
- `src/xrif_compress_zlib.c` caches the bound for a reordered input length, compression level and strategy. The window and memory levels are fixed at build time. A zero bound permits a later standalone retry. The header reader invalidates the old cache without changing codec state.
- During validation Clang reported an existing missing return for unsupported Bayer pixel types. The private dispatch now returns the documented `XRIF_ERROR_NOTIMPL`. The registry test verifies that the caller can reset the handle after that failure.

## Verification results

- The [before-and-after benchmarks](https://github.com/jaredmales/xrif-benchmarks/blob/a4ef6756ebfa6b943865469de7584b74acfa68b0/agents/plans/2026-12/2026-12-22-handle-benchmarks.md) found median paired round-trip times within 1% of the baseline for all 20 cube configurations. The report also covers contention on small frames and the cost of standalone zlib sizing.
- Fresh Linux C11 builds passed 20/20 CTest targets with zlib, Zstandard and OpenMP enabled and 17/17 with all three disabled. The enabled build used temporary Zstandard development headers and the system runtime. The suites include the wire fixtures, lossless round trips, multiple OpenMP workers and optional codec failure paths.
- Registry, configuration and size tests passed at capacities 1 and 65536. The default test fills the registry with real IDs. Very large test builds simulate reservations up to the final slot. Configuration rejected zero, negative, fractional, nonnumeric, leading-zero and over-limit values.
- C11 and C++17 installed-package consumers passed with static and shared linkage in both configurations. They exercised the README example and stale IDs at all 159 entry points taking an ID by value. Both shared libraries exported the expected 165 XRIF symbols.
- ThreadSanitizer passed all eight registry checks. A separate stress run against the production static library completed 256,016 concurrent calls during 10,000 creation and deletion cycles. AddressSanitizer, UndefinedBehaviorSanitizer and LeakSanitizer passed the registry, allocation and configuration targets, including injected zlib failures. The three focused null size and header tests also passed ASan and UBSan.
- MinGW cross-compiled Windows static and shared libraries with optional dependencies disabled and linked both C11 consumers. The DLL exposed 165 XRIF functions. Windows execution, native MSVC and macOS builds remain unverified.
- Changed-region clang-format 21 checks and whitespace checks passed. Doxygen built with the same 69 warnings as the baseline.

## Affected files

- **Build and documentation**  `CMakeLists.txt`, `README.md`, `agents/plans/2026-12/2026-12-22-generational-handles.md`, `cmake/xrifConfig.cmake.in`, `doc/overview.h`.
- **C library in `src/`**  `CMakeLists.txt`, `xrif.c`, `xrif.h`, `xrif_compress_fastlz.c`, `xrif_compress_lz4.c`, `xrif_compress_lz4hc.c`, `xrif_compress_optional.c`, `xrif_compress_zlib.c`, `xrif_compress_zstd.c`, `xrif_config.h.in`, `xrif_difference_bayer.c`, `xrif_difference_first.c`, `xrif_difference_pixel0.c`, `xrif_difference_pixelL.c`, `xrif_difference_previous.c`, `xrif_difference_previous0.c`, `xrif_internal.h`, `xrif_operations.h`, `xrif_registry.c`, `xrif_reorder_bitpack.c`, `xrif_reorder_bytepack.c`, `xrif_reorder_bytepack_renibble.c`, `xrif_size_internal.h`.
- **Tests in `tests/`**  `CMakeLists.txt`, `testloop.c`, `xrif_test_allocations.c`, `xrif_test_ascii.c`, `xrif_test_capacities.c`, `xrif_test_configuration.c`, `xrif_test_decoder_bounds.c`, `xrif_test_difference_first_whitenoise.c`, `xrif_test_fastlz_bounds.c`, `xrif_test_increment.c`, `xrif_test_init.c`, `xrif_test_pixel_parallel.c`, `xrif_test_registry.c`, `xrif_test_sizes.c`.
