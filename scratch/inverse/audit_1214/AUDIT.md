# One node and two different failures of contour coverage

14 December 2026, Moscow. Stage 4, exploratory #195. Worktree codex/195-inverse, HEAD
118d4d017019838bda1eac2076d67d2964377b61 plus the existing uncommitted changes. Only the audit
directory and the figure were added. No promotion. Chart holdouts measure agreement with a chart,
not accuracy against an independent survey. All depth examples are advisory only.

## What the evidence supports

[Figure](../../../gates/195_inverse_one_node.png) · [fixed-reach replay](reach.txt) ·
[raw comparisons](checks.txt) · [brief for a new experiment](RESEARCH_PROMPT.md)

The handoff starts with a local question about attainable shape **and** position. Later runs compare
whole-surface changes with a shape screen on one population and a distance on another. A missing
branch can improve both headline scores. The strongest follow-up is to predict when a branch
appears or disappears, before selecting another fairing method.

### 1. Budget discontinuity on JP44MONC, 10 m withheld

A is the visible 10 m sounding at (11136.1504, 11839.2716). The fixed reference sample is
(11239.92, 11741.07). At budgets 4093, 4094, 4095, 4096 and 4097 the distances in metres were
1181.26, 142.867, 142.867, 142.867 and 142.867. [Prefix check](prefix.txt) found an identical
18,528-node input XYZ prefix between 4093 and 4094. The added node (10824.8907, 12627.0053)
started at 10.066667 m and settled at 9.853470 m. Both solves took 112 iterations, with relative
residuals 5.05e-11 and 5.10e-11. The [fixed mesh test](crossing.txt) changed just this inserted
height. At 9.99 m there were two raw segments in A's incident faces. At 10.00, 10.01 and the
initial height there were none. See src/contour_tin.cpp lines 44–75 and 137. Raw crossings have
a tie offset, so the test counts face incidence rather than raw floating-point coordinate equality.

The middle image still has an angular diagonal over a flat triangle. It recovers the neighborhood
of the tip, not the shape of the entire turn. The position change is a nearest-segment change,
not a kilometre of physical displacement of the same vertex.

With a 4096 budget and split fraction 0.4 the first pass gets 2458 slots (src/densify.cpp lines
676–688). A is already missing at 2458 and stays missing. The horizontal section through A is
flat at 10 m at x=10500, 10800 and 11000 in all three runs. The adjacent faces expose the cause
that this section alone misses. [Star data](star.txt) list trial 0 control, 1 first pass and 2 split.
The columns are insertion count, level, face, insertion index (-1 for original), x, y and depth.

B, (1472.7947, 27164.4734), is a useful opposite case. Its 10.5 m neighbor remains after pass one.
The new star after splitting has only shallower neighbors, including inserted depths 9.460 and
8.246 m. At reference station (1473.61, 27139), outside the bracket mask, distance changes from
7.30 to 89.82 m. The exact-edge diagnostic restores the distance at A but leaves B at 89.82 m.
It draws a different second edge at A, confirming the warning in #156 (3f95be3). Do not adopt it
as a repair. Of 20 printed equal-depth soundings, 17 touch segments in both exports, two lose
contact and one touches neither. This counts printed endpoints. Exact contact is not a universal
cartographic requirement. The other three cases have only 2, 0 and 2 such soundings.

### 2. Is the Japanese p95 gain an artifact?

Only partly. Since 56a7f9e the automatic reach uses reconstructed samples (src/validate/strip_bench.cpp
lines 785–810 and 866–868). The threshold changes even for fixed reference samples. Of 10,586
paired reference rows, including repeated endpoints, 1,688 drop out. On the 5,930 retained rows
the mean error grows by 10.65 m. The experiment below crosses both thresholds with both surfaces.
All numbers are metres, using 25 m nominal spacing and a cap of 2500.

| Fixed reach | Control → split p95 from reconstruction | Control → split p95 from reference | Reference rows |
|---|---:|---:|---:|
| 14556.83 | 467.61 → 402.55 | 370.67 → 406.04 | 7618 |
| 14307.35 | 499.51 → 429.13 | 381.50 → 407.12 | 5930 |

The directions still disagree at 10 m spacing (472.96 → 407.36 and 370.27 → 394.89 at the wider
reach). Reconstruction samples necessarily move. The reference worst at 25 m spacing rises from
807.78 to 1181.26 m. The solver transient from c1c609a and 118d4d0 was worth testing, but it
does not explain this result. All four split cases reproduced their stored 250-cap exports, then
had byte-identical 2500 and 5000 exports. [Residuals](repeats.txt) refer to the final holdout solve.

### 3. Test the instrument before optimizing it

- [Order test](order.txt), NO5D1211 at 20 m. Fixed REF and identical undirected segments, 100
  permutations with seeds 1–100. The control passed 13 times and failed 87 times. Split passed
  100 times at both caps. Its advantage merits investigation. The reported 67.53° is order-dependent.
  Stitching seeds the chain and resampling starts at one end (scratch/inverse/iso_quality.cpp
  lines 158–228). A bbox-filtered empty result also passes (lines 371–389 and 526–541). The bbox
  depends on REF and cannot classify water coverage. Preserve exclusions and their lengths.
- The JP Powell–Sabin export passes the wiggle threshold only in the quoted comparison. Overall
  RECON is FAIL with 35 spike samples, maximum turn 129.93° and stick turn 132.12°. Full plots
  skip distance evaluation and write initialized zeros (ps_c1_probe.cpp lines 1215–1242).
- H4's 79.9% retrospective gain fraction reproduces. Removing the four discovery windows 50–53
  takes it to 57.0%. On 55 defined windows H4 averages 119.44 m against 120.52 for a strip-width
  cut at the recorded median. Both use locations selected from REF (h4_hinge.cpp lines 461–497,
  306–342). This is a sensitivity check, not a validation of deployment without REF.
- The experimental lift in src/interpolate/tension_surface.cpp checks a DEPARE upper bound and
  unconstrained non-wall status. The function itself does not establish isolation or the enclosing
  shoal contour described in DECISIONS. The replays retain the existing 0.1 m flag for comparability.
  The JP pins studied here remained at 10 m. No general relaxation of BRIEF is assumed.

## Replay from this worktree root

Use the preserved Release binaries and lab library for parity. The crossband harness points both
chart arguments at the same file. Ignore its independent-truth fields. The figure is a diagnostic,
not a stage gate. Check [the input hashes](inputs.sha256) first.

```bash
a=scratch/inverse/audit_1214
sha256sum -c "$a/inputs.sha256"
bash "$a/replay.sh"           # compile probes, repeat controls, use cached chart exports
sha256sum -c "$a/result.sha256"
# To regenerate the audit's own chart exports as well, use bash "$a/replay.sh" --full
```

The counterfactual and permutations are lab controls only. For test design see
[Chen et al. on metamorphic testing](https://i.cs.hku.hk/~tse/Papers/2010s/hlmtCSUR.html).
The experiments reuse the project's existing TIN, marching and distance routines.
