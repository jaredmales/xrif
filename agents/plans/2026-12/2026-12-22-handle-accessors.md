# Complete the xrif_handle accessors

## Problem and scope

Callers should be able to inspect every field and configure supported inputs without writing into the public struct. The original 51-field audit found eleven missing getter declarations, nine missing definitions and nine performance names that calculated values from live inputs. Adding eight decode measurements brings the total to 59 fields.

## Field audit and decisions

Use `xrif_<field>` and `xrif_set_<field>` after removing `m_`. Keep grouped operations where they enforce consistency. Preserve existing field offsets, function signatures, codec behavior and wire format.

| Members (without m_) | Read access | Write path |
| --- | --- | --- |
| width, height, depth, frames, type_code | Existing | Keep xrif_set_size |
| data_size, raw_size | Existing | Derived by size or header setup |
| compressed_size | Existing | Add xrif_set_compressed_size for headerless decode. Encoding and header parsing also set it |
| difference_method, reorder_method, compress_method, compress_direction | Add direction getter | Existing method and direction setters |
| lz4_acceleration, lz4hc_level, fastlz_level, zlib_level, zlib_strategy, zstd_level | Existing | Existing codec setters |
| zlib_stream, zstd_cctx, zstd_dctx | Existing | Managed by codec setup and shutdown |
| omp_parallel, omp_numthreads | Existing | Add setters. The current loops use the parallel flag and leave team size to the runtime |
| compress_on_raw, calc_performance | Add getters | Add setters |
| own_raw, raw_buffer, raw_buffer_size, own_reordered, reordered_buffer, reordered_buffer_size, own_compressed, compressed_buffer, compressed_buffer_size | Implement the nine declared getters | Keep xrif_set_raw, xrif_set_reordered, xrif_set_compressed and allocation APIs responsible for pointer, capacity and ownership together |
| compression_ratio, encode_time, encode_rate, difference_time, difference_rate, reorder_time, reorder_rate, compress_time, compress_rate | Read the stored value with `xrif_<field>` and calculate the live value with `xrif_calc_<field>` | Outputs only |
| ts_difference_start, ts_reorder_start, ts_compress_start, ts_compress_done, ts_decompress_start, ts_unreorder_start, ts_undifference_start, ts_undifference_done | Add getters returning timespec copies | Outputs only |
| decode_time, decode_rate, decompress_time, decompress_rate, unreorder_time, unreorder_rate, undifference_time, undifference_rate | Use the same stored and live accessors as encoding | Outputs only |

## Implementation and edge cases

1. Complete the public C declarations, contracts and definitions. Return zero, NULL or a zero timestamp for null handles according to the result type. Use XRIF_ERROR_NULLPTR for direction and setters. Initialize timestamps to zero on initialization and reset so all getters are safe before processing.
2. Store flags as 0 or 1, following the existing positive OpenMP test and nonzero byte flags. Reject nonpositive thread counts without mutation. Keep configuration independent of build options and avoid changing OpenMP scheduling.
3. Treat payload length as metadata like header parsing. Allow zero to clear it. Decode still checks length and capacity. Switching storage does not allocate, move data or change ownership. The compressed buffer getter always exposes the separate buffer.
4. Extend the configuration Check suite with null, default, reset, invalid input, storage, timestamp and performance cases. Verify stored results can differ from live calculations.
5. LeakSanitizer found that the existing raw allocation test exits with its buffer still owned. Exercise the raw pointer, ownership and capacity accessors around `xrif_reset` in that test and release the allocation.

## Performance naming revision

Use the same getter convention for all fields. Replace the initial, uncommitted `xrif_cached_*` names with the existing plain names for saved measurements. Move live calculations to `xrif_calc_*`. Both pipelines must call the live calculations when saving results, and live rates must use live durations.

The plain names retain their signatures. They return zero before the first measurement or after reset, and retain the last measured value across disabled updates, header reads and changes to sizes or timestamps. Callers needing a fresh calculation must use the corresponding `xrif_calc_*` function.

## Decode caching and ABI change

The user accepted a development ABI change. Append eight doubles after the existing timestamps. This changes `sizeof(xrif_handle)` and requires clients that allocate or embed handles to rebuild. Existing members stay in place. No measurements are serialized.

1. Zero the new fields during initialization and reset. Return them from the plain decode getters, with zero for NULL.
2. Save all eight results at the shared success exit of `xrif_decode` when `m_calc_performance` is enabled. Include the all-NONE shortcut. Errors and disabled updates preserve previous results even if timestamps have changed. Keep encoding and decoding results independent.
3. Two clock readings can coincide, especially on the shortcut. Use a shared rate helper for both pipelines to return zero for a zero duration and preserve the existing bytes-per-second formula for positive durations.
4. Test synthetic timestamps, measured and unmeasured decodes, errors, reset, null handles, independent caches and lossless round trips. Compare the new layout to the original and recheck C11 and C++17 consumers with both libraries.
5. A probe at 1760000000 seconds and 123456789 nanoseconds reported about −72 ns for both identical timestamps and a 10 ns interval. The previous calculation added the fractional end time to the epoch before subtraction. Subtract seconds and nanoseconds separately in `xrif_ts_difference` to preserve short stage durations before calculating and caching rates. Cover equal timestamps, short intervals and a second boundary.

## Live calculation input checks

Return 0.0 on invalid input, matching the saved double getters. This result can also be a valid measurement. Keep all 17 live calculations read-only and independent of the performance flag.

- Reject NULL before accessing a field. Guard the ratio against zero raw bytes. A payload larger than its raw input remains valid.
- Return zero for elapsed times and rates when timestamps coincide or run backwards, including a real-time clock adjustment. Rates with zero raw bytes are also zero. Do not assume a zero timestamp is missing since the epoch is a valid starting point.
- Check both pointers and nanosecond fields in `xrif_ts_difference`. Accept nanoseconds from 0 through 999999999 and preserve signed differences for valid inputs. Clamp negative results only for elapsed measurements.
- Test all live functions on NULL and initialized handles, zero denominators, reversed timestamps, invalid nanoseconds and valid boundary inputs. Verify the saved values stay unchanged. Repeat the normal suite, sanitizer checks and C11/C++17 static and shared consumer checks.

## Validation

- After the input checks, all 19 suites passed again. The configuration and initialization suites also passed with the sanitizers below. C11 and C++17 clients using each library called all 17 live calculations with NULL and a fresh handle, checked signed and invalid timestamps and completed a lossless round trip.
- Compared the original field order to HEAD and measured offsets before and after appending the decode results. All 51 original offsets were unchanged. The handle grew from 400 to 464 bytes on this platform. Verified public declarations and static and shared exports for 59 getters and 17 live calculations.
- All 19 CTest tests passed in a fresh C11 build with zlib, OpenMP and four requested workers. The Zstandard development files were unavailable, so only the disabled Zstandard API was exercised.
- C11 and C++17 consumers compiled with warnings treated as errors against the installed header. Both ran against each library, exercised all 59 getters and five new setters, verified a lossless LZ4 round trip and compared saved decode measurements to the live results.
- Initialization and configuration suites passed under AddressSanitizer, UndefinedBehaviorSanitizer, floating-point division-by-zero checks and LeakSanitizer with OpenMP, zlib and Zstandard disabled. The timing probe reported 0 ns and 10 ns after the precision fix.
- Changed regions passed clang-format 21 and the diff passed whitespace checks. Doxygen generated the accessor documentation. Existing configuration, group and test-reference warnings remain outside this change.
