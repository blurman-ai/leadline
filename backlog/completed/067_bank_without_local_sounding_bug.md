# 067 — BUG: flat face without LOCAL sounding counted as bank

- Type: bug (easy, specific)—fix
- Stage: 4 (banks)
- Opened: author's note (2026-06-22) after night audit
- Related: 042 (banks), 059 B4 (visibility), 064 (over-detection—partially treats)

## Symptom

Flat triangle with no nearby sounding still becomes bank/pit: `detectBankLifts` attaches DISTANT visible sounding. Violates principle 042 ("no soundings—nothing to lift, naive is right") and inflates bank count (audit: avg 298/tile).

## Cause

In 059 B4 I replaced distance-based binding with PURE visibility, removing distance boundary. On open seafloor (JOURNEY 23/30) almost entire isobath visible from flat face → `nearestVisible` takes nearest among ALL visible, if local absent—grabs distant. Comment promised "closeness doesn't snatch distant", but no boundary in code.

## Fix

Return distance boundary tied to face SCALE: sounding counted only if within `kLocalRadius × maxEdge` of face (centroidDist2 ≤ (kLocalRadius·maxEdge)²). No LOCAL visible sounding → not a bank. Visibility (B4) + locality together: sounding in one monotone band AND nearby.

`kLocalRadius`—scale-relative (not absolute magic threshold): multiple of face's own edge.

## Check

- Tests: fixtures (local sounding → bank; distant → no); blocked-visibility converted to local geometry.
- Real data: bank count per tile drops (expectation—order of magnitude), reflects real geomorphology.
- Invariants: no local sounding → == naive; originals-exact; bracket.

## Difference from 064 (spike)

064—overall choice of bank criterion (closure/multi-scale)—stands. This fix treats SPECIFIC regression B4 (loss of locality), partially reducing over-detection. Full criterion in 064.

## Plan (2026-06-23, agent 067)
Fix described above. IMPORTANT: 042 recently changed nearestVisible→shoalVisible (shoal-bias)—integrate with it. Add scale-relative locality boundary: sounding counted in shoalVisible ONLY if centroidDist2 ≤ (kLocalRadius·maxEdge)² of face. No LOCAL visible sounding → not a bank (nullopt, no-op). kLocalRadius—multiple of face edge (not absolute magic threshold). Test (bank_pit_test): flat face WITHOUT local sounding → NOT bank (used to grab distant); bank with local sounding still lifts; false bank count drops; determinism. Gate bank_render before/after (fewer false domes). Skeptic 2–3 faces. ALLOWED: src/geomorph/bank_pit.{h,cpp}, tests/bank_pit_test.cpp, tools/bank_render.cpp, gates/. FORBIDDEN: CMake/JOURNEY/DECISIONS/core, commit.


## ✅ Completed (2026-06-23)
Verified (fix already present, 9a04edb): kLocalRadius=3·maxEdge locality boundary. False banks −52% (298→142/tile, 100 ENC). Gate bank_local_cap_067.
