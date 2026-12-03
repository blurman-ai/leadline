# Evolutionary Lab Log — Greedy Free-Edge Split + Immediate Local Relaxation (No `/ d_e`)

_Branch:_ `ds/greedy-edge-split`  
_Workspace:_ `/home/localadm/projects/leadline`  
_Started:_ 2026-12-03

Log EVERY cycle below: hypothesis → text-eye observation → blind spot & eye upgrade → 5-patch metrics (`E`, `u45m`, stitched `meanTurn`/`maxTurn`, `slivers`, `flat_faces`, `#151`, truth fidelity) → lesson & next mutation.

---

## Starting Baseline (`ceaff15`, after #151 + `kink_audit` + `patch_lab`)

- Key diagnosis from `elastic_kinks`: `tau = |dz| * phi / d_e` is mathematically invariant to splitting a `60°` kink into two `30°` kinks (`2 * 30² / (d/2) == 60² / d`), which starved insertion and `(x, y)` moves.
- New mechanism: drop `/ d_e` (`tau = |dz| * max(0, phi - phi_allow)`), split kinked/sliver FREE edges starting from exact P1 height (zero confetti), and immediately run local 1–2 ring relaxation (`z` + flips + optional `xy`) after EVERY single insertion via priority queue.

---

## Cycles

### Cycle 0 — baseline + theory pre-check (2026-12-03)

Baseline suite (`bash backlog/glm/elastic_kinks/suite.sh`, 2.5 s, byte-stable):

| patch | tris | E(/d) | EU(=E·d) | u45m (L=5) | ISO meanTurn L=5 | slivers | flat | truth |
|---|---:|---:|---:|---:|---:|---:|---:|---|
| P1 curvy | 86 | 0.0314845 | — | 0 | 9.89° | 4 | 3/86 | grid rmse 0.2091 |
| P2 JP44MONC | 339 | 0.507158 | — | 0 | — (L=10 17.57°) | 71 | 217/339 | orig 0.0000 |
| P3 GR4APP12 | 1960 | 34.3669 | — | 16 | 39.32° | 185 | 784/1960 | soundg 4.3133 |
| P4 NO5D1211 | 931 | 244.528 | — | 13 | 46.33° | 386 | 547/931 | orig 0.0000 |
| P5 trench_80 | 1090 | 0.345181 | — | 0 | — | 559 | 612/1090 | grid rmse 0.9762 |

**Theory pre-check before coding (the decisive point):** splitting a free edge AB at W with
`z_W = 0.5(z_A+z_B)` and W exactly on AB leaves the P1 surface **pointwise identical** — every
sub-triangle of T1 is coplanar with T1, so gradients (and the extracted isobaths) do not change,
and the new interior sub-edges W–C/W–D carry phi=0. Split-only is therefore expected to be a
**no-op on E and on all ISO/KINK cards**; the only real DOF are the subsequent z relaxation
(four sub-faces tilt), flips (change the diagonal → change the surface) and xy. The `/d` formula
was not the *only* reason the old insertion stalled; the placement contributes too. The cycle
will measure this honestly rather than assume the diagnosis.

Also note: the chart grid is fine (GR ~2785 units/m ⇒ 1 grid cell ≈ 0.36 mm; trench 1 cm), so a
`±1`-cell xy nudge is physically negligible — "inert xy" in the previous study may have been a
step-scale artifact, not a formula artifact. A meaningful rubber-band test needs a coarse step.

### Cycle 1 — solver skeleton, EU eye, and two real bugs (2026-12-03)

**Built:** `EU` (unnormalised `Σ|dz|φ`) alongside the historical `E`; `--gs N` greedy free-edge
split with `--gs-order tau|len|sliver`, `--gs-mu`, `--gs-no-z`, `--gs-no-flip`, `--gs-xy
[--gs-xy-steps]`, `--gs-tether`, `--gs-zfrac`, `--gs-batch`, `--gs-place mid|hinge`, and an
`inverted_tris` validity eye. Undo is a journal of triangle/vertex writes, O(local) per attempt.

**Bugs found and fixed (both would have corrupted every later measurement):**
1. **Bracket-array misalignment (pre-existing, latent):** `vLo/vHi` were pushed only for inserted
   vertices but indexed by the global vertex id, so every read was out of bounds by `origCount`.
   Fixed by pre-sizing `vLo/vHi/vPrior` to the cropped vertex count (originals = zero-width
   bracket = pinned). This is why the old `--insert`/`--insert-kink` paths "worked" but were
   reading adjacent memory.
2. **Undo journal replayed forward:** repeated writes to the same face leave the oldest value
   unreachable; a rejected attempt could leave a triangle containing the reused vertex index of
   the next insertion. The `inverted_tris` eye caught exactly one such face on P5, and the failing
   split's W index matched the stale triangle. Replaying the journal in reverse fixes it
   (`inverted_tris=0` now; keep-all `--gs-mu -1e300` was already clean, which isolated the undo).

**Text-eye observation 1 — split-only is surface-invariant (the pre-check confirmed):**
P1, 20 splits, `--gs-no-z --gs-no-flip`: `EU 8.96238 → 8.96226`, `TRUTH grid 0.2091` (identical),
`ISO L=5 9.89/15.31` and `ISO L=10 25.12/58.71` (identical). The whole mechanism's pay-off is in
the relaxation, not the split. Slivers even rose 4→5 (splitting a long edge does not fix the two
sharp apex angles). So "split breaks slivers into healthier triangles" is **false** as stated.

**Text-eye observation 2 — relaxation has a strong gradient but is fidelity-blind:**
P1 `--gs 20` (z+flips): `EU 8.96 → 2.27 (−75%)`, KINK L=5 max 55.27°→12.79°, but `TRUTH grid
0.2091 → 0.2775 (+33%)`. Flips alone: `EU 6.17`, truth `0.2161 (+3.3%)` — already over the 2%
guardrail. z alone with a stiff prior tether (100 per m²): `EU 8.37`, truth **0.2077 (−0.7%,
better)**, KINK L=10 max 36.56→30.27°, mean 18.10→8.72°.

**Text-eye observation 3 — the gain transfers to real charts:** P3 (100 splits, tether 10):
`EU 2046.7 → 1478 (−28%)`, stitched `ISO L=5 meanTurn 39.32° → 31.31°`, `kink45 60 → 48`,
`u45m 16 → 8`; Band-5 SOUNDG `4.3133 → 4.3040 (−0.2%, better)`; tether 0 reaches EU −41% and
ISO 30.42° but SOUNDG `+3.0%` (veto fail), tether 1 `+0.35%`, tether 100 `+0.6%` — the trade-off
curve is monotone in the tether. P5 (100 splits, tether 10): `EU 333.4 → 139.7`, grid
`0.9762 → 0.9729 (−0.3%, better)`, slivers 559→532.

**Lesson:** the unnormalised objective is now a real descent direction (huge EU drops), but it is a
*smoothness* objective, not a fidelity one; the tether is what keeps it honest. The dimensional
tether (per m²) does not transfer between charts (P1 needs ~100, P3 ~10, P5 ~10). Next cycle:
replace it with a dimensionless bracket-fraction bound and sweep; then run the full 5-patch
ablation matrix and greedy-vs-batch.

### Cycle 2 — dimensionless prior, the holdout eye bug, sliver-only flips (2026-12-03)

**Dimensionless prior:** replaced the per-m² tether with `w_v = 1/(σ·span_v)²`, where `span_v` is
the vertex's own depth bracket (the depth difference of the split edge) and `σ` is a dimensionless
fraction: the prior std is σ of the bracket. The penalty is `w_v (z-z_P1)²`, so at σ=0.05 a vertex
would have to move 5% of its bracket to pay 1 EU unit. This transfers across P1/P3/P5 where the
absolute tether did not. Hard `--gs-zfrac` remains as a safety bound.

**Eye bug found (important beyond this lab):** the HOLD card samples `from = reconstructed`, `to =
reference`, restarting the step at every segment, so **subdividing an identical polyline changes the
number**. Split-only (a provably surface-invariant refinement) moved P2 HOLD 50.981 → 46.230 with
no geometric change. Added `HOLDREF` = `deviationStats(reference, reconstructed)`: fixed reference
points, nearest distance to a polyline, subdivision-invariant. Split-only then reads exactly
143.696 = baseline, and all variants are 143.44–144.09 (−0.18%/+0.28%). The production strip benchmark uses
the same recon→ref direction; this is reported to the owner in REPORT.md, not silently changed.

**Flip policy:** plain energy flips fail the P1 grid guard (+3.3%); a gain threshold does not fix it
(0.2137–0.2264 at gains 0.005–0.2). Replaced with **sliver-repair flips**: a flip is accepted only
when the worse incident face is below 20° and the flip strictly raises the minimum angle. This is a
mesh-quality rule, not an energy rule. Result on P1: grid **0.2091 → 0.2041 (−2.4%, better)**,
EU 8.96 → 6.86; on P5 sliver fraction 51.3% → 41.2%; P3 SOUNDG 4.3133 → 4.3114. The P1 truth
*improved* precisely because the flips fix geometry rather than chase the energy objective.

**Matrix:** `matrix.sh` + `summarize.py` (raw logs in `logs/`); this cycle started with 12 variants
× 5 patches in 38 s, the final runner has 15.
Highlights (σ=0.05, 100 splits; P1 budget 20):
- P2 plain flips HOLDREF 143.946 (+0.17%) but FID was the old artifact; plain flips also gave
  u45 5→2 and max 76.76→66.71.
- xy: `--gs-xy-steps 1` is inert (0.36 mm on GR); at 1000 cells it finally moves (P3 300+ moves),
  EU P3 1431 vs 1484, P4 439 vs 584 — the old "xy inert" was a step-scale artifact, as suspected.
- hinge placement: initially reported as P1 truth 0.2218 (+6.1%, veto). **Correction (cycle 4):
  the `--gs-place hinge` arithmetic implemented a 50% shift, not the stated 20%** (0.5·mid +
  0.125·Σcorners instead of 0.8·mid + 0.05·Σcorners). With the stated 20%: P1 grid 0.2041 (−2.4%),
  P3 EU 1382 / SOUNDG 4.3313 / ISO 32.28, P5 EU 117 / grid 0.9812 — slightly better than midpoint
  on P3/P5 and neutral on P1. Still purged for parameter economy and because only midpoint keeps
  the exact split-surface invariance; the corrected number is recorded so the ablation is honest.
- allowance (`--allow 1.0`): no fidelity gain over the σ prior, one more parameter — not selected.

**Winner after cycle 2: split + z (σ=0.05) + sliver-repair flips, midpoint, no xy.**
Guardrail: P1 grid −2.4%, P2 HOLDREF +0.2%, P3 SOUNDG +0.2%, P5 grid +0.6% — all inside 2%.
All runs: `bracket_violations=0`, `originals_moved=0`, `inverted_tris=0`.

### Cycle 4 — self-audit of the purged variants (2026-12-03)

**Hinge arithmetic error caught by re-reading the code, not by a metric.** The ablation had used
`0.5·mid + 0.125·(A+B+C1+C2)`, which is a 50% shift toward the quad centroid, while the flag's
contract says 20%. After fixing it, hinge no longer fails P1 (0.2041, −2.4%) and slightly beats
midpoint on P3/P5. It remains purged (extra placement DOF; midpoint retains the exact split
invariance), but the recorded ablation is the corrected one.

**Second contract bug: `--gs-minlen` was not applied in τ mode.** It only stopped the `len`-ordered
queue, while the flag says "never split a free edge shorter than M". Implemented the floor in
`splitFreeEdge` and measured it: on P4 a 1 m / 2 m floor changes EU 542.9 → 538.9 / 536.3 and,
more tellingly, the historical `/d` energy 465 → 383 / 276 (fewer short edges created) with the
same sliver/micro counts; on P5 (edges ~800 m) a 20 m floor changes nothing. It is left **off** in
the selection: the benefit is one patch and the floor is dimensional. The micro-sliver eye
(107/1131 on P4 after 100 splits) stays clean without it.

**Same audit, other purged pieces:** xy's step is grid-cell-scaled and at ±1 cell is physically
0.36 mm on GR — the step parameter is doing the work, not the mechanism; with a 1000-cell step it
wins EU but costs P5 truth (+0.95%). `--allow` changes EU0 itself, so its ΔEU must be read against
the allowed baseline (P3 −47%, P5 −63%), and it adds a parameter without a fidelity gain. `len`
and `sliver` order are weaker than τ on every patch.

### Cycle 3 — point cost, greedy vs batch, xy, full charts (2026-12-03)

**Dimensionless point cost:** `--gs-mu-rel U` keeps an insertion iff `ΔEU > U · EU0 / freeEdges`.
At U=0.1 on P1 only 12 points are kept (vs 20) with EU 5.81 (vs 6.11) and grid 0.1998 (−4.4%):
the low-value insertions are pruned and the surface is *better*. On P2 it stops at 40 points with
EU 27.84 — the same smoothness win05 reaches with 100 (28.99). P3–P5 stay budget-bound (100).

**Greedy vs batch** (same budget, σ=0.05, sliver flips): greedy EU is lower on every patch at
equal points — P2 28.99 vs 41.84, P5 129.3 vs 163.3, P3 1484 vs 1611, P4 584 vs 684, P1 6.11 vs
6.99. Immediate local relaxation earns its keep; batch needs ~30–50% more points for the same EU
(P5: greedy 50 points → EU 146.4; batch needs >150 points; batch at 250 *raises* EU to 169.6).

**Final selection: split (midpoint) + z descent (σ=0.05) + sliver-repair flips + μ_rel=0.1, no
xy, no allowance, no hinge.** Budget 20/100 on the patches; full charts below.

**Full charts** (whole chart, budget 1000/1000/1000/500/100) and #151: `--inv` added; production
land masking (`contourLevelsMasked` + `landFaceMask`) is required — without it the card falsely
reads `isobath_on_land=531..20031` because land faces are contoured at all. With the prod mask all
five baselines and all five winners read `dangling_interior_ends=0 isobath_on_land=0`.

| chart | EU | fidelity | sliver fraction | u45 (levels) | wall |
|---|---|---|---|---|---|
| JP44MONC | −20.3% | HOLDREF +0.38% | 17.0→15.5% | L2 428→345, L10 240→222 | 132 s |
| GR4APP12 | −22.8% | SOUNDG +0.31%, HOLDREF +0.004% | 14.1→13.6% | L2 2644→2462, L10 2200→1924, L20 1295→1111 | 524 s |
| NO5D1211 | −35.9% | HOLDREF +0.74% | 19.2→18.4% | L0.5 206→168, L2 191→151, L10 137→97 | 96 s |
| US5BALAD | −30.1% | originals exact | 20.1→17.9% | L3.6 118→54, L1.8 10→5 | 35 s |
| trench_80 | −62.5% | grid +0.95% | 51.3→38.7% | L180 3→1, L200 2→0 | 0.5 s |

`u45` falls at every level; `u45m` is mixed at shallow levels (GR L=2 1227→1351, NO L=0.5 9→30,
L=2 81→91) while deep levels fall. ISO means fall on every level that moves. The full GR4APP12
run is the wall-time warning: 1000 insertions take 524 s because every mutation rebuilds the whole
135k-edge table. Results in REPORT.md.
