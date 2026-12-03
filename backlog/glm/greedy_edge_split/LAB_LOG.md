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
