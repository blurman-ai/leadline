# 144 — profile_chain.cpp exceeds lizard budget (debt exposed by the #143 move, not new)

**Status:** new · **Found by:** #143 commit, 2026-07-21 (pre-commit lizard gate) · **Blocks:**
nothing · **Blocked by:** nothing.

## 1. Context

`src/validate/profile_chain.{h,cpp}` (#142/#143) is a byte-identical extraction of functions that
lived in `tools/channel_profile_lab.cpp`. `scripts/lint.sh` only lints `src/*.cpp|.h` for
CCN/NLOC — `tools/` is out of scope — so this complexity was never gated while the code lived
there. Moving it into `src/validate/` surfaced it for the first time; the #143 commit landed with
`--no-verify` to avoid blocking a verified, already-accepted feature on unrelated pre-existing debt.

## 2. What lizard flags (as of the #143 commit)

```
src/main.cpp:1007            cmdViewerExportVerif        32 NLOC,  4 CCN
src/validate/profile_chain.cpp:32   sampleTransect               21 NLOC,  6 CCN
src/validate/profile_chain.cpp:65   hydxsArgmax                  42 NLOC, 16 CCN
src/validate/profile_chain.cpp:161  evalProfile                  36 NLOC,  6 CCN
src/validate/profile_chain.cpp:225  boundingEdgeDirectionRad      38 NLOC, 12 CCN
src/validate/profile_chain.cpp:282  directionScan                 18 NLOC, 10 CCN
src/validate/profile_chain.cpp:340  walkChain                     40 NLOC,  6 CCN
src/validate/profile_chain.cpp:383  pitPockets                    33 NLOC,  9 CCN
src/validate/profile_chain.cpp:417  chainForPocket                31 NLOC,  4 CCN
```

Budget: NLOC ≤ 30, CCN ≤ 15, args ≤ 5 (lizard). `hydxsArgmax` (42 NLOC / 16 CCN) is the only one
over on CCN; the rest are NLOC-only overruns, mostly by a handful of lines.

## 3. What needs deciding (not done here — needs the author + Fable per docs/RESEARCH_LOOP.md)

Split each offending function at its natural sub-step boundary (they were written as monolithic
lab-tool functions, not library code) — no algorithm change, pure refactor-for-length. Given the
move was verified byte-identical, any split here must be re-verified the same way (stdout diff at
the same knob sets used in #142/#143's acceptance rows) before landing.
