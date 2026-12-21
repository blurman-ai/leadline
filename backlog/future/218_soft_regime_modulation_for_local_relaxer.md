# 218 — Soft local regime modulation for `LocalRelaxer` (#216) + L2 wiring plan for #142/#143

> **Parked 2026-12-21 (product push): Stage-4 local-relaxer R&D paused while shipping v1 product (`tension` default frozen).**

- Stage: 4 product surface
- Module: INTERPOLATE / GEOMORPH
- Size: one agent-day for the `#216` field wiring + unit/zone checks; L2 fusion wiring is a
  separate follow-up ticket after its calibration preconditions (below) are met.
- Depends on: `#216` (LocalRelaxer fields), `#217` audit (`backlog/glm/217/LEDGER.md`,
  `tables.md`), `#142`, `#143`
- Opt-in flag only; product default stays frozen per `#161`.
- Filed: 2026-12-15 (from #217)

## Goal

Give `#216`'s local biharmonic QP relaxer four seamless, source-chart-only local regime fields
(`m_shelf`, `m_slope_linear`, `m_basin_curved`, `m_channel` ∈ [0,1], sum = 1) and map them to
its local coefficients: tension length `L_t(x)`, contour slope-target weight, P1 pull, and
directional curvature anisotropy. The fields come only from the source chart + product P1 mesh,
never from held-out truth. Do not change `src/interpolate/local_relax.*` before `#216` lands;
coordinate with its owner.

## 1. Source-chart feature fields (from #217 measurements)

Precompute once per chart in a new GEOMORPH module `src/geomorph/regime_field.{h,cpp}` (product
boundary decision follows #192; it must not depend on lab-only `profile_chain` unless moved):

- **Bracket strip:** unique chart rungs; for point `x`, take local P1 depth `z(x)`, bracket rung
  pair `(lo, hi)`, nearest segment on each rung in world metres → `w(x)` (nearest-point gap),
  `steep(x) = (hi-lo)/w`, `p1ChordDev(x) = |z - z_chord|` where `z_chord` linearly interpolates
  between the two nearest contour points.
- **Contour shape:** smooth axial tangent on each bounding rung with a Gaussian window of radius
  `R_b = clamp(2w, 300, 3000 m)` (soft weights, **no hard radius cutoff**, so the field is
  continuous when nearest segments switch); `bendLo/bendHi` = axial spread; `parallel` = angle
  between the two mean tangents. Contour strike axis `t_c(x)` = doubled-angle mean tangent.
- **Interior soundings:** cartographic `SOUNDG` in R = 1 km: count/density, nearest distance,
  plane-fit RMS residual. (Keep soundings out of contour-vertex geometry; `SOUNDG` are chart
  originals.)
- **Channel + barriers:** `m_chain`, `m_network`, `m_corridor` from #142/#143 witnesses at the
  face; channel axis `t_ch(x)` = Gaussian-weighted axial mean of nearby #142 chain point
  directions (fallback `t_c` when zero); `d_bar(x)` = distance to nearest wall/coast/land segment.

All features are sampled at faces and area-averaged to vertices; all membership functions are
`C1` smoothsteps `r(x;a,b)` and therefore continuous along the mesh.

## 2. Exact continuous regime memberships

Fixed geometric scales (from #217 §3; no truth fitted):

```
r(x; a,b) = 0 for x<=a, 1 for x>=b, 3t^2-2t^3 with t=(x-a)/(b-a) otherwise
wide      = r(w; 800, 3000)
lowSlope  = 1 - r(steep; 0.004, 0.02)
densR     = r(smoothSoundingDensity; 0.5, 2.0)      // per km^2 in R=1 km
flatSnd   = 0.5 if n<3 else 1 - r(planeRms; 1.0, 6.0)
relief    = r(steep; 0.0015, 0.01)
parallelR = r(parallel; 3, 9)
shape     = r(p1ChordDev; 0.8, 3.0)
comb      = max(shape, 0.8 * parallelR)

mc = clamp(0.7*m_chain + 0.6*m_network + 0.15*m_corridor, 0, 1)
nonCh = 1 - mc
shelfRaw  = nonCh * wide * lowSlope * (0.2 + 0.8*densR) * flatSnd
curvedRaw = nonCh * comb * relief * max(0, 1 - wide*lowSlope)
linearRaw = nonCh * (1 - comb) * relief * max(0, 1 - 0.8*shelfRaw) + 0.01*nonCh

S = shelfRaw + linearRaw + curvedRaw + mc      // >0 because of the 0.01*nonCh floor
m_shelf = shelfRaw/S; m_slope_linear = linearRaw/S;
m_basin_curved = curvedRaw/S; m_channel = mc/S
```

The `0.01*nonCh` floor keeps `S` bounded away from zero and the map `C1`-continuous on dead-flat
charts. On real charts the #143 corridor witness alone fires widely (e.g. 3 548/35 426 faces on
JP44, 47 626/559 293 on AU; #217 §1), so do **not** saturate corridor-only membership in the
regime map. `m_chain`/`m_network` dominate; corridor is a weak supporting witness only until the
L2 calibration below lands.

## 3. Mapping to #216 energy coefficients

For each regime r, fixed coefficient vector (start values for ablation, not promotion defaults):

| regime | `t_r` (L_t multiplier) | `s_r` (slope target multiplier) | `p_r` (P1 pull) | `γ_r` (directional curvature) |
|---|---:|---:|---:|---:|
| `shelf` | 1.60 | 0.35 | 0.85 | 0.25 |
| `slope_linear` | 0.50 | 1.00 | 0.90 | 0.30 |
| `basin_curved` | 1.00 | 1.00 | 0.25 | 0.35 |
| `channel` | 0.75 | 0.50 | 0.50 | 1.00 |

All fields are weighted sums, hence continuous:

```
T(x) = Σ_r m_r(x) t_r
S(x) = Σ_r m_r(x) s_r
P(x) = Σ_r m_r(x) p_r
q_barrier(x) = exp(-(d_bar(x) / R_bar)^2), R_bar = clamp(0.5*w(x), 100, 1000 m)

L_t(x) = L_t^base(x) * T(x) * (1 - 0.5*q_barrier(x))
w_slope(x) = w_slope_0 * S(x)                       // in gamma_cj = w_slope(x_c)*w_cj
```

`L_t^base` keeps #216's `#213` strip formula + `#204` flat-sounding attenuation to 0. Kink
hinges and wall/coast/free boundaries stay as #216 specifies (`γ_cj = 0` there).

**P1 pull** (diagonal rank-1 term, added around the #212 half-bracket / chart box):

```
diagL_i = Σ_j w_ij
μ_i = λ_P1 * P(x_i) * (1 + q_barrier(x_i)) * diagL_i
E_P1 = 1/2 Σ_{i∈I} μ_i (z_i - z_P1,i)^2
```

It is zero on an affine P1 surface (`z_i = z_P1,i`), so #216's affine linear-precision invariant
(`<=1e-13 m`) is preserved; it only damps deviations from the naive P1 surface where the regime
has no shaping evidence (linear slope/shelf).

**Directional curvature anisotropy** (preserves linear precision and SPD by sum-of-squares):

For each regime axis `t_r(x)` (`t_c` for shelf/linear/curved, `t_ch` for channel) and
`h_i = clamp(L_t(x_i), 0.5*medianEdge, 2*medianEdge)`, sample P1 depths at
`x_i ± h_i t_r(x_i)` (inside the barrier-guarded local ball; if a sample falls outside, that
term is zero—smoothly). Define

```
D²_{t_r} z_i = (z(x_i + h_i t_r) - 2 z_i + z(x_i - h_i t_r)) / h_i^2
E_aniso = 1/2 Σ_{i∈I} (1/M_ii) Σ_r m_r(x_i) γ_r ( L_t(x_i)^2 * D²_{t_r} z_i )^2
```

`D² z` is exactly 0 on any affine surface, so `E_aniso` preserves affine reproduction; it adds a
positive semidefinite term to `Q`. Along contour strike it smooths isobaths along their length
(shelf/linear/curved); along the #142 channel axis it enforces the #119 no-transverse-dam bed
smoothness. Total energy = #216 energy + `E_P1` + `E_aniso`; box constraints, PDAS and CG remain
unchanged.

## 4. L2 production wiring plan for #142/#143 (separate follow-up, gated)

Do not wire fusion into the product until these measured preconditions from #217 are met:

1. **Expose per-path persistence** from `persistentNetwork` (add field/return vector) and grade
   network membership instead of the flat 1.0 fallback (#143 L2 note; #217 confirms binary
   `classifyAll` Channel == network marks on every chart).
2. **Calibrate the corridor witness on real charts.** At #143 v2 weights it produces 4–9 % Channel
   faces on coarse real charts (27 111 AU, 31 141 NO3B, 4 787 GR4 at `theta=1.0`); real-chart
   membership normalization must cap/grade corridor-only votes below `theta` or weight it below
   chain/network (as in §2).
3. **Fix #142 seeding scale on coarse charts.** Current #142 catches 0 chains on trench_80 and
   6 chains / 14 faces on US3E (1 431 pockets; 1 760 network Channel faces), and < 1 % crossed
   faces on most real charts. Before wiring, replace the flood-flat pocket-only seed dependency
   with a scale-adaptive seed/chain rule (or accept network as a first-class witness) and prove
   real-chart coverage.
4. **L2 identity промер must name ONE population** (line-crossing OR centroid-category, per
   #143 §6a row 16), z-outputs byte-identical (labels are a classification layer, never depth),
   one witness = one file + one registration line, `/view` weight layer, real-chart eyeball.
5. Move `profile_chain` (and the new witnesses) out of `leadline_lab` into the product boundary
   per #192 inventory, with tests; product default remains frozen (#161) until a blind hold-out
   report and dated `DECISIONS.md` entry exist.

## 5. Check soundings (Промер)

1. **Affine/continuity unit tests (`tests/regime_field_test.cpp` + `tests/local_relax_test.cpp`):**
   affine plane drift `<=1e-13 m` with all four regimes active; sweeping each feature across its
   ramp thresholds changes `m_r`, `L_t`, `w_slope`, `μ`, `γ` with no jump > `1e-6`; `D²_{t_r} z`
   exactly 0 on affine P1 triangles; barrier/near-wall field finite and zero smoothing across
   walls.
2. **Control zones (#217 populations):**
   - JP44MONC shelf zone → `m_shelf >= 0.8` median, 0 fake closed 10 m loops (`#216` check 3);
   - trench_80 → `m_slope_linear >= 0.7` median and RMSE ≤ naive 0.97 m on the #172 windows,
     no +2 m overshoot cells > naive (#212 target);
   - GR4APP12 hidden-100 bend + GR3 depression → `m_basin_curved` dominant, GR4 crop `refMax`
     ≤ 500 m and `unexc50 <= 1` (with `#216`), GR3 source-visible depression interior not
     flat-at-rung;
   - v1/v2 channel-positive → `m_channel >= 0.5`, v2 axis faces covered, US3EC08M no
     corridor-only Channel flood.
3. **Determinism:** repeat run byte-identical; `bash scripts/check.sh` green.
4. **Product default untouched** (#161); all new fields behind an opt-in flag on `#216`.

## Done when

- `regime_field` module implements §1–§2 with unit tests and the real-chart zone check.
- `#216`'s LocalRelaxer accepts the §3 coefficient fields behind an opt-in flag and passes §5
  checks (or records a measured shortfall in `backlog/glm/218/LEDGER.md`).
- L2 preconditions listed in §4 are either met or explicitly split into follow-up tickets;
  `#217` remains the reference audit.
