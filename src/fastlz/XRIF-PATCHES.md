# XRIF's FastLZ copy

The imported `fastlz.c` and `fastlz.h` match upstream commit
[`9e9a5be2b6bfa899f48d1e7998971d580b1cd5b3`](https://github.com/ariya/FastLZ/commit/9e9a5be2b6bfa899f48d1e7998971d580b1cd5b3)
(2020-06-02), identifying themselves as version 0.5.0.

## Local decoder bounds patch — 2026-10-13

- Check that an offset byte remains before reading it in both match decoders.
  Use `ip < ip_limit`: one remaining byte suffices, including a terminal match.
- Reject input lengths below two and output capacities below one before reading
  the level byte or forming the decoder's end pointers. Every valid nonempty
  block starts with a literal control and at least one literal byte.

The same overread remains in upstream tag 0.5.0 and master at
[`b1342dabcf5257ab303743c9332fe75e9147a011`](https://github.com/ariya/FastLZ/commit/b1342dabcf5257ab303743c9332fe75e9147a011).
[Upstream PR #12](https://github.com/ariya/FastLZ/pull/12) addresses these reads,
but its proposed `ip <= ip_bound` offset checks reject the complete terminal-match
input `20 41 20 00`. Our regression requires that input to continue decoding to
`AAAA`, while rejecting the truncated input `20 41 20`.

The patch preserves the API and encoded format. Keep it or an equivalent tested
upstream repair when refreshing this dependency. The existing unsafe-decoder
build option and unrelated optimized word-access alignment issues are unchanged.
Details and validation are in the [F04 record](../../agents/plans/2026-10/2026-10-12-f04-decoder-source-bounds.md).
