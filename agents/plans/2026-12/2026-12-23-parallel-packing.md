# Parallel renibble and bitpack correctness

## Problem and approach

At `18351f7`, the benchmark review's 17×13×2 LZ4 reproducer returned success but changed 2 of 2,000 renibble images and 172 of 2,000 bitpack images with four OpenMP workers. The failure count varies with scheduling. Both forward reorders distribute individual pixels that update a shared packed byte or word. The inverse loops already assign each output pixel to one worker.

1. Assign each renibble iteration a pair of pixels, writing one byte in each nibble plane. Leave the last low nibbles zero for an odd tail.
2. Assign each bitpack iteration up to 16 pixels at one word index across all bit planes. Keep the lookup tables, sign mapping, stride, first-frame prefix and padding. Use static scheduling over complete groups so workers cannot split a destination. No atomics, locks or new allocations.
3. Check that bitpack planes are disjoint before writing. With 9×1×2 INT16 and PREVIOUS, 18 pixels need two words per plane but the existing 54-byte extent yields a stride of one word. Ten of ten serial round trips were wrong. Return `XRIF_ERROR_INVALID_SIZE` on forward overlap instead of silently corrupting or defining a new layout. Retain existing decoder compatibility.
4. Add Check coverage for serial and parallel reorder bytes, exact inversion and LZ4 round trips. Exercise small groups, odd tails, frame prefixes, multiple planes, camera dimensions, repeated runs and actual OpenMP team sizes. Verify the new checks against the old implementation as well as the fix.

## Implementation and compatibility

Both forward loops use the same grouping with or without OpenMP. Renibble combines each pair in local bytes and writes each destination once. It clears only the trailing padding. The initial repair used lookup values. The committed loop includes the equivalent direct arithmetic developed during the [combined packing experiment](2026-12-24-combined-previous-packing.md). The measurements of the initial repair predate that optimization.

Bitpack retains the zeroed planes and uses disjoint word indices for the lookup masks. For an index below the number of groups, the stride check ensures that no other group's destination in any plane can equal that index. FIRST and PREVIOUS0 exclude the raw prefix before counting groups. Neither change needs a new public symbol, buffer size, header or transform identifier.

The additional forward error is intentional. A 16-bit word in each of 16 planes is needed for every group, including the final partial group. When the available stride is smaller than that group count, even serial output may be lossy. Direct reorder rejects this condition without touching the destination. In a full encode, differencing may already have modified the raw input. The inverse remains unchanged for existing streams. This fix does not retroactively validate old data. The older convention of deriving bitpack stride from the supplied reordered capacity remains in place. Use the library's exact allocation for the pipeline. Handling oversized custom buffers independently of the codec's logical extent warrants separate compatibility review.

## Results

- In isolated GCC 15.2 Release builds with OpenMP, zlib 1.3.1 and Zstandard 1.5.7, all 21 CTest targets passed. The new Check suite failed on the original shared library for both packing methods across repeated runs. It checks the packed layout independently of the lookup tables, including signed extremes, first-frame prefixes, partial groups and padding. It also compares individual LZ4 payloads with serial output and verifies every decoded byte.
- Repeated the original 17×13 public API reproducers with two and three frames, each packed method and verified teams of 1, 2 and 4. All 24,000 LZ4 round trips and 24,000 isolated reorder/inverse checks on these two methods passed. Counts exclude the bytepack controls, which also passed.
- Rechecked all 21 pwfs1 XRIF configurations, three round trips each. The payload sizes matched the earlier measurements and all nine serial/parallel pairs matched byte-for-byte. A separate comparison of the six renibble and bitpack combinations across LZ4, Zstandard and zlib matched all 48,887,326 compressed bytes between the original serial and repaired four-worker builds.
- C11 and C++17 consumers linked and ran against both static and shared libraries. Their four-worker reorders across 126 configurations (including depth 2 and the full 16-bit value range) matched 17,338,320 reference bytes from the original serial library for each consumer. Each inverse reproduced the input.
- With OpenMP and both optional codecs disabled, the packing, capacity and increment suites passed. With OpenMP enabled and optional codecs disabled, the packing and capacity suites passed AddressSanitizer and UndefinedBehaviorSanitizer with leak detection enabled and Check forking disabled. LeakSanitizer needed an outside-sandbox rerun because its process inspection was blocked in the sandbox. No race detector was used.
- Checked the new test and changed C/header regions with clang-format 21. Generated Doxygen and verified the new test links. Existing unrelated warnings about missing documentation groups remain. No edits to generated tables, bundled codecs or local benchmark files.
