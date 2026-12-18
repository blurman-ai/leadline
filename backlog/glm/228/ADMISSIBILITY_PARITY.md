# ADMISSIBILITY_PARITY — #228 admissibility-parity arm (mode 8)

> Hidden-isobath numbers are **with answer** (the hidden isobath is visible to the scorer), BRIEF §7.
> Base commit `efb4963`; implementation commit `13af62a`; product default stays `--sched-placement-law 0`;
> no product surface, #151 invariant or existing mode changed.
> Frozen data: `/home/localadm/projects/leadline/data-local/crossband_typed_194/`.
> Raw outputs, diagnostics and temporary tools are under `/tmp/opencode/adm/` (not committed).

## Commands

Build:

```
cmake -B build/debug -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug && cmake --build build/debug
cmake -B build/release -S . -G Ninja -DCMAKE_BUILD_TYPE=Release -DLEADLINE_BUILD_LABS=ON
cmake --build build/release
```

Product x-ray (4096 points; `N = 0, 7, 8`):

```
build/release/leadline densify $DATA/<chart>.chart out.iso 1.0 50 --surface canonical \
  --sched-budget 4096 --sched-local-relax --sched-local-relax-chart-bracket \
  --sched-local-relax-qp --sched-placement-law N
build/release/iso_quality --iso out.iso --chart $DATA/<chart>.chart --worst 0
```

GR4APP12 hidden 30 m / 100 m (32768 points, frozen #216 command; holdout only changes):

```
build/release/crossband_bench --coarse $DATA/GR4APP12.chart --truth $DATA/GR4APP12.chart \
  --holdout 30 --sample-step 25 --densify-max-depth 0 --variant canonical --sched-budget 32768 \
  --sched-width 0.025 --sched-spacing-width 0.02 --no-sched-profile --sched-local-relax \
  --sched-local-relax-chart-bracket --sched-local-relax-qp --plot-center 29788.2 35392.4 \
  --holdout-plot plot --holdout-records rec --sched-placement-law N
```

GR4 hidden 100 m uses `--holdout 100 --plot-center 30807.4357 36365.4212`. JP44MONC hidden 10 m
(16384 points, frozen #216/#223 command):

```
build/release/crossband_bench --coarse $DATA/JP44MONC.chart --truth $DATA/JP54MONC.chart \
  --holdout 10 --sample-step 25 --densify-max-depth 0 --plot-center 11136.15 11839.27 \
  --sched-budget 16384 --sched-need-gain 10 --variant canonical --sched-local-relax \
  --sched-local-relax-chart-bracket --sched-local-relax-qp --holdout-plot plot \
  --holdout-records rec --sched-placement-law N
```

Full instrument (crop + larger box + full plot, recon_br, surface probes, raw unrounded
`contourLevel` segments, slivers<30, #151 invariants) used the same frozen options:

```
c++ -std=c++20 -O3 -DNDEBUG -Isrc /tmp/opencode/crit/mech_lab_new.cpp \
  build/release/libleadline_lab.a build/release/libleadline_product.a \
  -o /tmp/opencode/crit/mech_lab_adm
/tmp/opencode/crit/mech_lab_adm hidden <gr4_h30|gr4_h100|jp44_h10> N prefix
/tmp/opencode/crit/mech_lab_adm xray <JP44MONC|GR3CFQQK|GR4APP12> N prefix
/tmp/opencode/crit/mech_lab_adm compare prefix_N0 prefix_N
```

Admissibility counts and audit/mesh comparison (temporary tool, not committed):

```
c++ -std=c++20 -O3 -DNDEBUG -Isrc /tmp/opencode/adm/adm_diag.cpp \
  build/release/libleadline_lab.a build/release/libleadline_product.a \
  -o /tmp/opencode/adm/adm_diag
/tmp/opencode/adm/adm_diag hidden <gr4_h30|gr4_h100|jp44_h10>
/tmp/opencode/adm/adm_diag xray <JP44MONC|GR3CFQQK|GR4APP12>
```

The diagnostic runs each site with a wrapped mode-7 coarse source. For every proposal it builds
the exact mode-0 centroid candidate through a second `ChartEvidence` with `placementLaw = 0`
(same chart, TIN and centroid-held payload) and passes both candidates through the scheduler-bound
`CandidateGate`, which calls `InsertScheduler::validate` unchanged. It counts proposals where the
mode-7 point differs from the centroid and the centroid gate rejects, whether the law point passes
the gate, how many of those candidates reach the `Generated` audit rows, and how many are actually
`Inserted` (matched by inserted node identity). The same tool compares the mode-0/7/8 canonical
surfaces (inserted point coordinates, triangle keys, first differing inserted row).

## 1. Admissibility difference

### 1.1 Exact gate semantics and counts

Mode 8 adds no second validation rule: `InsertScheduler` constructs `gate_` as
`[this](const InsertCandidate &cand) { return validate(cand); }` and passes that gate to the
coarse source. `validate` still checks owner/version, strictly interior geometry, `taken_`
duplicate, `land_` index, `spacing_` grid (`grid_.tooClose(p, spacingM)`) and bracket
(`z in [bracketLo, bracketHi]`) in that order. The generator checks `gate_(base)` only for the
mode-0 centroid candidate `base` (`finishCoarse(ctx, baseNeed, nullptr): centroid position and
centroid-held payload/bracket`); if it rejects for any reason, mode 8 returns `base` unchanged,
otherwise it uses the mode-7 guarded cavity point.

| site | centroid gate rejects (all proposals, land / spacing / geometry / bracket) | centroid rejects where law point differs (land / spacing) | law point passes gate, centroid rejects | of those, `Generated` rows | of those, `Inserted` rows |
|---|---|---:|---:|---:|---:|
| GR4 h30 | 1 / 11 980 / 0 / 0 | 0 / 0 | 0 | 0 | 0 |
| GR4 h100 | 1 / 12 828 / 0 / 0 | 0 / 3 | 1 (spacing) | 1 | 0 |
| JP44 h10 | 4 410 / 72 934 / 0 / 0 | 52 / 0 | 1 (land) | 1 | 1 |
| x-ray JP44MONC | 2 062 / 22 704 / 0 / 0 | 13 / 0 | 1 (land) | 1 | 0 |
| x-ray GR3CFQQK | 196 / 42 449 / 0 / 0 | 3 / 2 | 0 | 0 | 0 |
| x-ray GR4APP12 | 0 / 26 882 / 0 / 0 | 0 / 1 | 1 (spacing) | 1 | 0 |

- **Land** is the only reason that produces an inserted parity-differing face: one JP44 hidden 10 m
  insertion. In every other site the single admitted law-point candidate was invalidated before
  insertion (GR4 h100, JP44/GR4 x-ray) or no law point passed the remaining checks.
- **Spacing** rejects the centroid on many proposals, but in the mode-7 guarded search the chosen
  point equals the centroid on all of them except 3 (GR4 h100), 2 (GR3 x-ray), 1 (GR4 x-ray); none
  of those 6 admitted law points was inserted. The 11 980 / 12 828 / 72 934 spacing rejects not
  listed as "differs" therefore are cases where the mode-7 proposal is already the centroid (the
  guard kept it), so they are not parity violations.
- **Geometry** and **bracket** are 0 in every run. In the current coarse-face path `proposeCoarse`
  calls `measureNeed` on the centroid before either hybrid is entered, and that helper already
  requires `strictlyInsideTriangle`; a centroid failing strict interior therefore never reaches
  `validate` as a candidate. Likewise `finishCoarse` clamps `point.z` into `[bracketLo, bracketHi]`
  and the strip-profile branch clamps its height into the same/updated bracket, so a proposed
  centroid candidate cannot fail the bracket check. Mode 8 still honours geometry/bracket reasons
  if the gate returns them (test in §2.2). Duplicate and stale-owner were also 0 at proposal time.

### 1.2 Impact on mesh and points

Mode 7 versus mode 8 surface comparison (same chart, equal budget, constraint vertices fixed):

| site | inserted / equal point keys | common triangle keys | first point diff from mode 0 (step, owner) | first owner diff | probe change (>1e-6) | raw iso common / total | slivers<30 mode 0 → 7 → 8 |
|---|---:|---:|---|---:|---|---|---|
| GR4 h30 | 32 768 / 32 768 | 150 069 / 150 069 | 363, owner 22 843 | 398 | 0 probes differ | 11 112 / 11 112 | 68 826 → 69 496 → 69 496 |
| GR4 h100 | 32 768 / 32 768 | 147 193 / 147 193 | 162, owner 21 760 | 194 | 0 probes differ | 4 431 / 4 431 | 63 402 → 64 076 → 64 076 |
| JP44 h10 | 16 384 / 16 157 | 61 035 / 61 641 | 75, owner 6 113 | 124 | 198 / 9 660, max 0.0124 m | 810 / 940 | 22 265 → 22 683 → 22 691 |
| x-ray JP44MONC | 4 096 / 4 096 | 43 618 / 43 618 | 6, owner 25 211 | 77 | 0 probes differ | 24 581 / 24 581 | 29 070 → 29 067 → 29 067 |
| x-ray GR3CFQQK | 4 096 / 4 096 | 148 396 / 148 396 | 3, owner 80 316 | 52 | 0 probes differ | 584 484 / 584 484 | 112 712 → 112 709 → 112 709 |
| x-ray GR4APP12 | 4 096 / 4 096 | 101 082 / 101 082 | 0, owner 24 274 | 39 | 0 probes differ | 360 088 / 360 088 | 72 311 → 72 370 → 72 370 |

Mode 7 and mode 8 are identical on five of six sites. On JP44 hidden 10 m the single flagged
candidate is inserted at step 1690: mode 7 inserts on owner 9 242 at step 1690, mode 8 on owner
30 055, and the first mode-0/7 and mode-0/8 point divergence remains earlier at step 75 (owner
6 113). The change is still 227 inserted coordinates, 606 triangle keys, 198 probes >1e-6
(max 0.0124 m at `(933.56, 16919.18)`), raw iso 810/940 exact segments, and +8 slivers
(22 683 → 22 691); all rounded headline metrics are unchanged (see §3.3).

## 2. Implementation and proofs

### 2.1 Mode 8

`--sched-placement-law 8` leaves modes 0–7 untouched and routes the coarse hybrid through the same
height gate, centroid-held payload, plateau guard, fallback and mode-7 guarded cavity point
(`chooseCavityPointGuarded`), with one added condition in `proposeCoarseHybrid`:

```
const InsertCandidate base = finishCoarse(ctx, baseNeed, nullptr);
if (exactLevelPlateauFace(...)) return proposalOf(base);
if (ctx.s.params.placementLaw == 8 && !centroidPassesGate(base, gate)) return proposalOf(base);
...
if ((law == 7 || law == 8) && *lawPoint == centroid(ctx.tri)) return proposalOf(base);
```

`centroidPassesGate` is `gate(base) == RejectReason::None`. The evidence-source callback signature
now receives the scheduler's `CandidateGate`; the scheduler binds it to `validate` once in its
constructor, so all scheduler state (`taken_`, `grid_`, `landIndex_`, `mesh_` versions, brackets)
is exactly the live admission state and `validate` itself is unmodified. Parameter schema text for
`--sched-placement-law` documents mode 8; the default remains 0.

### 2.2 Tests

Added in `tests/insert_scheduler_test.cpp`:

- `insert_scheduler_mode8_admissibility_parity_land`: synthetic coarse triangle
  `(0,0)-(100,0)-(20,100)` where the mode-7 point is `(37,30)` and the centroid `(40,33)`; a land
  rectangle covers only the centroid. Mode 0 inserts 0 and rejects land at `(40,33)`; mode 7
  inserts 1 at `(37,30)`; mode 8 inserts 0 and its audit is identical to mode 0.
- `insert_scheduler_mode8_admissibility_parity_spacing`: same face with an external node
  `(68,56)` across the constrained edge and `spacingWidthFactor = 0.20` (spacing 40 m); the
  centroid is 36.2 m from the node (rejected), the mode-7 point is 40.5 m away (accepted). Mode 0
  inserts 0 with spacing rejections; mode 7 inserts 1 at `(37,30)`; mode 8 inserts 0 and its audit
  is identical to mode 0.
- `insert_scheduler_mode8_gate_reasons_geometry_and_bracket_keep_centroid`: custom gate returns
  `Geometry` and `Bracket` for the centroid candidate only. Mode 8 returns the exact mode-0 centroid
  candidate (same point, height, priority, target, spacing, benefit and bracket), while mode 7
  still moves. This covers the generic gate-reason branch although geometry/bracket are unreachable
  for a proposed centroid in the product coarse path (§1.1).
- `insert_scheduler_placement_laws_deterministic_and_invariant` now runs modes 1–8 (two runs
  each): catches audit/mesh equality, originals exact, brackets, topology, `dangling_interior_ends
  == 0` and `isobath_on_land == 0` on the real ENC fixture, and still checks the mode-0 default
  path.

`scripts/lint.sh` on all changed C++ files passes (clang-format, cppcheck, lizard). Debug `ctest`
and Release `leadline_tests` both pass with **586 test(s), 0 failed, 0 check failure(s)**.

### 2.3 Mode 0 bit-identical and invariants

The new gate plumbing does not change any mode-0 branch. Comparing the new mode-0 surfaces against
the previous `CRITERION_FIX` outputs (`/tmp/opencode/crit/fullmeas/`) gives zero probe difference,
zero raw-iso difference and identical raw-iso SHA-256 on all three hidden sites, and zero
probe/raw-iso difference on all three product x-rays. Hidden mode-0 `recon_br` values also reproduce
the base numbers exactly (`GR4 h30 21792 / 130.635 / 628.749`, `GR4 h100 10652 / 93.264 / 242.251`,
`JP44 h10 3953 / 144.375 / 520.758`). Existing modes 0–7 remain unchanged in the test suite.

## 3. Full re-measurement (mode 0 vs 7 vs 8)

All arms insert exactly the budget with identical constraint vertices and surface flags. In the
hidden tables `local` is 25 m arc-length sampling of REF segments in the view to nearest RECON
segment; `slivers<30` is the final whole-surface count, shown on the crop row of each arm.
`RECON segs`, `unexc50`, `maxUnexc10 (worst coord)` and `loops` are from the bench crop/box/full
or full reconstruction; `recon_br` is the hidden bench bracketed deviation.

### 3.1 GR4APP12 hidden 30 m (`--sched-budget 32768`)

Inserted counts: all arms 32 768 (coarse 32 397 / ears 369 / pockets 2). #151 invariants:
`dangling_interior_ends=0 isobath_on_land=0` in all three arms.

| view (bbox) | arm | RECON segs | unexc50 | maxUnexc10 (worst coord) | loops | local n / mean / p95 / max (m) | slivers<30 |
|---|---|---:|---:|---|---:|---|---:|
| crop `28988.20,34592.40,30588.20,36192.40` | 0 | 214 | 1 | 62.90° (29177.6,36008.6) | 0 | 322 / 15.698 / 34.274 / 132.506 | 68 826 |
| crop | 7 | 214 | 1 | 62.90° (29177.6,36008.6) | 0 | 322 / 15.698 / 34.274 / 132.506 | 69 496 |
| crop | 8 | 214 | 1 | 62.90° (29177.6,36008.6) | 0 | 322 / 15.698 / 34.274 / 132.506 | 69 496 |
| larger `25788.20,31392.40,33788.20,39392.40` | 0 | 1 253 | 30 | 103.50° (31126.1,33548.0) | 2 | 1 337 / 16.433 / 46.072 / 93.948 | — |
| larger | 7 | 1 255 | 33 | 103.30° (25987.9,35571.6) | 2 | 1 337 / 16.422 / 46.072 / 93.948 | — |
| larger | 8 | 1 255 | 33 | 103.30° (25987.9,35571.6) | 2 | 1 337 / 16.422 / 46.072 / 93.948 | — |
| full | 0 | 11 104 | 289 | 146.30° (17341.8,26253.1) | 27 | 13 382 / 22.569 / 72.042 / 286.378 | — |
| full | 7 | 11 112 | 308 | 131.24° (16863.9,7608.1) | 27 | 13 382 / 22.488 / 71.735 / 277.907 | — |
| full | 8 | 11 112 | 308 | 131.24° (16863.9,7608.1) | 27 | 13 382 / 22.488 / 71.735 / 277.907 | — |

`recon_br` mode 0 `21792 / 130.635 / 628.749`; mode 7 `21788 / 130.687 / 628.749`; mode 8
`21788 / 130.687 / 628.749`. Mode 7 and mode 8 are bit-identical here (see §1.2).

### 3.2 GR4APP12 hidden 100 m (`--sched-budget 32768`)

Inserted counts: all arms 32 768 (coarse 32 609 / ears 157 / pockets 2). #151 invariants:
`dangling_interior_ends=0 isobath_on_land=0` in all three arms.

| view (bbox) | arm | RECON segs | unexc50 | maxUnexc10 (worst coord) | loops | local n / mean / p95 / max (m) | slivers<30 |
|---|---|---:|---:|---|---:|---|---:|
| crop `26807.44,32365.42,34807.44,40365.42` | 0 | 563 | 2 | 62.35° (28765.4,35853.9) | 0 | 2 313 / 75.725 / 204.083 / 285.454 | 63 402 |
| crop | 7 | 569 | 3 | 85.80° (27582.0,34789.0) | 0 | 2 313 / 77.846 / 208.036 / 351.981 | 64 076 |
| crop | 8 | 569 | 3 | 85.80° (27582.0,34789.0) | 0 | 2 313 / 77.846 / 208.036 / 351.981 | 64 076 |
| larger `22807.44,28365.42,38807.44,44365.42` | 0 | 1 060 | 7 | 119.29° (26134.0,36221.0) | 0 | 4 559 / 88.397 / 225.454 / 359.894 | — |
| larger | 7 | 1 070 | 8 | 133.47° (26133.5,36219.3) | 1 | 4 559 / 89.271 / 229.560 / 361.502 | — |
| larger | 8 | 1 070 | 8 | 133.47° (26133.5,36219.3) | 1 | 4 559 / 89.271 / 229.560 / 361.502 | — |
| full | 0 | 4 429 | 34 | 153.85° (10988.2,23596.2) | 11 | 18 410 / 99.835 / 269.808 / 523.764 | — |
| full | 7 | 4 429 | 44 | 154.32° (32557.4,53676.2) | 12 | 18 410 / 101.410 / 272.335 / 523.248 | — |
| full | 8 | 4 429 | 44 | 154.32° (32557.4,53676.2) | 12 | 18 410 / 101.410 / 272.335 / 523.248 | — |

`recon_br` mode 0 `10652 / 93.264 / 242.251`; mode 7 `10658 / 93.305 / 244.927`; mode 8
`10658 / 93.305 / 244.927`. Mode 7 and mode 8 are bit-identical here.

### 3.3 JP44MONC hidden 10 m (`--sched-budget 16384`, need-gain 10)

Inserted counts: mode 0 16 384 (coarse 16 329 / ears 25 / pockets 30); modes 7 and 8 16 384
(coarse 16 330 / ears 24 / pockets 30). #151 invariants: all arms `dangling_interior_ends=0`,
`isobath_on_land=7` (the baseline 7 is present before any law point; mode 8 keeps 7, no rule
weakened).

| view (bbox) | arm | RECON segs | unexc50 | maxUnexc10 (worst coord) | loops | local n / mean / p95 / max (m) | slivers<30 |
|---|---|---:|---:|---|---:|---|---:|
| crop `7136.15,7839.27,15136.15,15839.27` | 0 | 13 | 1 | 76.54° (9023.0,10066.7) | 0 | 819 / 201.472 / 416.993 / 513.315 | 22 265 |
| crop | 7 | 13 | 1 | 78.80° (9022.8,10067.0) | 0 | 819 / 201.362 / 416.993 / 513.315 | 22 683 |
| crop | 8 | 13 | 1 | 78.80° (9022.8,10067.0) | 0 | 819 / 201.362 / 416.993 / 513.315 | 22 691 |
| larger `3136.15,3839.27,19136.15,19839.27` | 0 | 164 | 39 | 142.16° (4156.3,6159.6) | 9 | 3 478 / 171.731 / 416.738 / 1899.316 | — |
| larger | 7 | 163 | 39 | 142.16° (4156.3,6159.6) | 9 | 3 478 / 171.715 / 416.738 / 1899.316 | — |
| larger | 8 | 163 | 39 | 142.16° (4156.3,6159.6) | 9 | 3 478 / 171.715 / 416.738 / 1899.316 | — |
| full | 0 | 911 | 106 | 160.69° (1645.7,4789.9) | 20 | 10 586 / 117.063 / 363.301 / 807.780 | — |
| full | 7 | 907 | 103 | 160.69° (1645.7,4789.9) | 20 | 10 586 / 116.633 / 363.227 / 807.780 | — |
| full | 8 | 907 | 103 | 160.69° (1645.7,4789.9) | 20 | 10 586 / 116.633 / 363.227 / 807.780 | — |

`recon_br` mode 0 `3953 / 144.375 / 520.758`; mode 7 `3981 / 145.619 / 519.584`; mode 8
`3981 / 145.619 / 519.584`. Mode 8's one parity change alters 227 inserted point coordinates,
606 triangle keys, 198 probes and slivers +8 but not any rounded headline metric.

### 3.4 Product x-rays (4096 points, canonical + QP relax)

| chart | arm | inserted | unexcused | loops | unsupported | level_mark | deg segs | max unexc turn | slivers<30 | #151 dangling/land |
|---|---|---:|---:|---:|---:|---:|---:|---:|---:|---|
| JP44MONC | 0 | 4096 | 1477 | 177 | 28 | 19 | 791 | 175.7° | 29 070 | 0 / 0 |
| JP44MONC | 7 | 4096 | 1456 | 175 | 26 | 19 | 773 | 170.8° | 29 067 | 0 / 0 |
| JP44MONC | 8 | 4096 | 1456 | 175 | 26 | 19 | 773 | 170.8° | 29 067 | 0 / 0 |
| GR3CFQQK | 0 | 4096 | 10 817 | 1034 | 47 | 3 | 3102 | 167.7° | 112 712 | 0 / 0 |
| GR3CFQQK | 7 | 4096 | 10 828 | 1027 | 48 | 3 | 3098 | 167.7° | 112 709 | 0 / 0 |
| GR3CFQQK | 8 | 4096 | 10 828 | 1027 | 48 | 3 | 3098 | 167.7° | 112 709 | 0 / 0 |
| GR4APP12 | 0 | 4096 | 9498 | 774 | 2 | 2 | 857 | 173.4° | 72 311 | 0 / 0 |
| GR4APP12 | 7 | 4096 | 9498 | 774 | 2 | 2 | 857 | 173.4° | 72 370 | 0 / 0 |
| GR4APP12 | 8 | 4096 | 9498 | 774 | 2 | 2 | 857 | 173.4° | 72 370 | 0 / 0 |

Mode 7 and mode 8 are bit-identical on all three product x-rays (equal inserted point keys, equal
triangle keys, zero probe/raw-iso difference). Against the #231 chord noise floor (−55 … +75
unexcused product breaks): mode 8/mode 7 are JP44 −21, GR3 +11, GR4 0 — all inside the floor.
First divergence from mode 0: JP44 step 6 owner 25 211; GR3 step 3 owner 80 316; GR4 step 0 owner
24 274. Inserted-kind splits: JP44 3964/32/100 (coarse/ear/pocket) for all arms; GR3 4069/23/4;
GR4 4087/9/0.

### 3.5 Surface probes and raw unrounded iso-segment diffs

Probes are the fixed 100×100 world grid per site; `common/total` is exact unrounded
`contourLevel` segment-set equality; worst is max sampled distance in either direction. Rows for
0→7 and 0→8 are identical on every site except JP44 hidden (0→8 has 5760 vs 5763 probes >1e-6 and
the same mean/p95/max); mode 7→8 is zero everywhere except JP44 hidden.

| site | comparison | probe n | Δz mean / p50 / p95 / max (m) | probes >1e-6 | max Δz coord (z0→zN) | raw iso common / total | worst raw iso (m; coord) |
|---|---|---:|---|---:|---|---:|---|
| GR4 h30 | 0→7 / 0→8 | 9 592 | 0.662229 / 0.134707 / 2.752970 / 43.7915 | 6 446 | (26469.19,48109.33): 286.45→242.66 | 8 809 / 11 104–11 112 | 71.615 (11066.3,14732.1); 88.137 reverse |
| GR4 h100 | 0→7 / 0→8 | 9 579 | 0.790373 / 0.148554 / 3.191748 / 68.4203 | 6 475 | (17015.91,34988.61): 750.68→819.10 | 73 / 4 429–4 431 | 356.808 (3496.7,12949.8); 440.084 reverse |
| JP44 h10 | 0→7 | 9 660 | 0.017539 / 0.000998 / 0.082149 / 2.0022 | 5 763 | (42943.56,25517.45): 13.62→15.62 | 495 / 945–940 | 152.722 (44602.1,27030.6); 276.775 reverse |
| JP44 h10 | 0→8 | 9 660 | 0.017540 / 0.000998 / 0.082149 / 2.0022 | 5 760 | (42943.56,25517.45): 13.62→15.62 | 495 / 945–940 | 152.722 (44602.1,27030.6); 276.775 reverse |
| JP44 h10 | 7→8 | 9 660 | 0.000002 / 0 / 0 / 0.0124 | 198 | (933.56,16919.18): 2.67→2.66 | 810 / 940–940 | 0.000 (25505.7,13975.8) |
| JP44 x-ray | 0→7 / 0→8 | 9 697 | 0.002588 / 0 / 0.007564 / 0.8664 | 1 611 | (21938.56,13590.82): 13.52→12.66 | 19 731 / 24 607–24 581 | 297.580 (2849.0,4761.6); 264.772 reverse |
| GR3 x-ray | 0→7 / 0→8 | 8 760 | 0.023814 / 0 / 0.014167 / 12.6917 | 686 | (11518.97,40480.00): 125.03→137.72 | 553 224 / 584 260–584 484 | 255.903 (39440.5,33511.5); 192.346 reverse |
| GR4 x-ray | 0→7 / 0→8 | 9 592 | 0.522068 / 0 / 2.409998 / 88.8620 | 2 929 | (26091.06,47562.64): 390.27→301.41 | 360 088 / 360 088–360 088 | 0.00; 0.00 reverse |

All 7→8 comparisons on GR4 h30, GR4 h100, JP44/GR3/GR4 x-rays have zero probe difference, zero
raw-iso difference (except the noted tiny JP44 hidden raw-iso key differences) and identical
triangle keys.

## 4. Verdict and next stage

**Parity is real but rare in the mode-7 guarded arm.** Only 1 of 16 384 inserted points on JP44
hidden 10 m comes from a face whose mode-0 centroid would fail the scheduler admission gate
(land); GR4 h30, GR4 h100, JP44MONC/GR3CFQQK/GR4APP12 x-rays have 0 parity-admitted insertions
(their few admitted law candidates are invalidated before insertion). Geometry and bracket gate
rejections are 0 in the product coarse path for the structural reasons in §1.1. The one JP44
hidden parity removal changes 227 inserted coordinates / 606 triangle keys and slivers +8, with
no rounded headline metric change; on every other site mode 8 is bit-identical to mode 7.

**Parity does not fix the remaining loss.** Mode 8 still loses to mode 0 on GR4 h100 (crop
`unexc50` 2→3, `maxUnexc10` 62.35°→85.80°, local crop mean/p95 75.725/204.083→77.846/208.036 m,
full unexc50 34→44, loops 11→12, `recon_br` mean/p95 93.264/242.251→93.305/244.927 m) and is
mixed on GR4 h30 (full unexc50 289→308 / larger 30→33, but max turn improves 146.30°→131.24° and
local full mean improves 22.569→22.488 m) and JP44 h10 (crop max turn 76.54°→78.80°, recon_br
mean 144.375→145.619 m vs p95 520.758→519.584 m; full unexc50 106→103, local full mean improves
117.063→116.633 m). Product x-rays stay inside the #231 noise floor (JP44 −21, GR3 +11, GR4 0)
with no product gain beyond noise.

**Next stage:** not admissibility parity. The remaining lever is the placement criterion inside
the already-admissible face (the mode-7 guarded cavity/shape point still moves 23–26 % of
gate-passing proposals on the three hidden sites and changes child geometry/surface), together
with a height-/relaxation-aware point objective and #232's forced-insertion trigger for
stress-driven wrinkles. No default change; mode 0 remains the product scheduler and mode 8 remains
opt-in experimental.
