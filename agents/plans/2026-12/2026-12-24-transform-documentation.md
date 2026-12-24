# Restore 16-bit transform documentation

## Problem and repair

The packing and decoding edits replaced four detailed Doxygen blocks with brief summaries. The earlier bitpack and forward renibble blocks also placed those functions in the bytepack group. Restore the operation names, return contracts and method groups for forward bitpack, bytepack and renibble, and inverse renibble. Document the two combined PREVIOUS packers at their declarations and the 16-bit PREVIOUS inverse at its definition using the same conventions.

The private functions take context pointers. A null pointer yields XRIF_ERROR_NULLPTR. Public handle validation happens separately. The other return values follow the raw and reorder validators in src/xrif_size_internal.h. Forward bitpack also rejects overlapping planes with XRIF_ERROR_INVALID_SIZE before writing. The combined packers assume that the caller selected a multi-frame input.

## Validation

Regenerated Doxygen and checked the seven function entries in the bitpack, bytepack, renibble and previous differencing groups. Each has a buffer requirements link and six linked return codes. No new warnings appeared. Checked the edited regions with clang-format 21 and ran git diff --check. The five source and header files changed only in comments and whitespace during this pass, so no runtime tests were repeated.

Existing file-level group warnings and author-tag cleanup remain separate from this repair.

## Function briefs

Restored operation names and sample types in the seven transform briefs and revised the new packing helpers to describe their purpose. Both INT16 and UINT16 dispatch to the same typed implementations, so the briefs name both. Algorithm steps, layout, preconditions and special cases belong in the details block. Section 6 of AGENTS.md and its bitpack example now show this distinction. Verified the seven briefs in Doxygen's function lists and checked that each detailed entry still links to the six return codes and buffer requirements.

## Preventing recurrence

Sections 6 and 12 of `AGENTS.md` now require preserving Doxygen contracts during rewrites and checking the rendered groups, return conditions and links when those entries change. The C-specific example uses the private 16-bit bitpack definition. Checked the example against the source and the group definition in `doc/groups.h`.
