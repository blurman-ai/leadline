# 256 — Re-check rejected ideas whose test, not the idea, may have failed

- Stage: process / research
- Module: VALIDATE
- Complexity: medium
- Relates: #254, #159, #237, #238, #161

## Question

Which ideas were rejected by a test that could not show their benefit, or that was wrong?

## Evidence (2026-12-24)

- #254: the bench hides a bay by removing an isobath segment only when both ends lie inside the bay polygon. Short pieces survive at the
  shore. On GR4APP12 14 of 31 valley lines run to such a piece instead of leaving the bay. Found by looking at one picture, after the ticket had been closed.
- 2026-12-03 greedy edge split: rejected on sounding RMSE alone, declared void as a shape verdict on 2026-12-14. It is a precedent.

## Candidates, from a first reading of DECISIONS.md (suspicion, not a finding)

1. #159 P6+P7 `thalwegWeight` and P5 `bankWeight`: kept off because wide flat bays became too deep. Judged before #118/#119/#251, so without correct bays, thalwegs and banks.
2. #237/#238 channel axes: scored mainly on dredged areas; no truth for natural channels. Followed up in #255.
3. #159 P11 slope conditions at soundings: judged partly by band-5 sounding errors; charted soundings are biased to the shallow side.
4. #252 and #254 parts 1 and 2: same hiding as above, to be checked.
5. #232 mode 12, forced plateau (DECISIONS 2026-12-19): repaired the place it was made for (JP44MONC hidden 10 m, corner 74.68 -> 47.73 degrees, no loops),
   but was left without promotion because the corpus average did not move. A local repair hardly shows in a corpus average.

## Already checked (2026-12-24)

- `holdOutLevel` (`src/validate/strip_bench.cpp`), used by the hidden-isobath tools, removes every contour of the level as a whole. The #254 defect
  is not in it. Benches with their own hiding (`tools/case1_cv.cpp` and others) are not checked yet.
- A trial with a free model (Beam) covered 8 of 130 entries, then 4 entries on request: quotes exact, verdicts not usable (missed that #170 was
  promoted on 2026-12-14, one record for all #228 modes). None of its verdicts are used here.
- On hold by the author until usage limits allow it.

## Work

1. For each rejection in DECISIONS.md: which data, what was hidden and how, which measure decided, was a picture of the place looked at.
2. Sort: sound / test wrong / test could not show the benefit. Rerun only the last two, conditions written first.
3. A guard for hiding benches: after hiding, no kept piece of a hidden object remains; plus a picture of the best and worst place before any verdict.

## Definition of Done

- [ ] Table of all rejections with the verdict on their test.
- [ ] Hiding guard with a test that fails on the #254 defect.
- [ ] Reruns for the doubtful ones, or a ticket for each.
