# 034 — Passability at points: synthetic_depth − draft − UKC with confidence transfer

> **Closed 2026-12-21 as merged into #173 (Stage 5a TIN passability & face-dual route planner against the current `SurfaceBuild` and `ConfidenceField` product APIs).**

- Stage: 5
- Module: ROUTING
- Complexity: medium — passability classifier + deterministic export; re-estimated 2026-12-08 against the #161 Canonical surface API and #171 confidence carrier, execution folded into #173
- Depends on: 031
- Blocks: 035

## Goal
Give first routing layer: for arbitrary point (or TIN vertex/face) compute under-keel clearance `clearance = synthetic_depth − draft − UKC_margin` and render go/no-go decision, **with mandatory per-cell confidence transfer from Stage 4**: point with low reliability not classified silently as "safe" but marked with separate status and shown on gate. This is advisory assessment for simulation/appraisal, not navigational depth.

## What to do
- New module `src/routing/passability.{h,cpp}` — sole responsibility: point passability over ready TIN-surface and confidence field. Doesn't recompute geometry and doesn't build flow (other Stage-5 tasks).
- Input-parameters structure (data carrier, fields without underscore):
  ```
  struct PassabilityParams {
    double draft;          // draft, m (> 0)
    double ukcMargin;      // under-keel clearance margin, m (>= 0)
    double lowConfCutoff;  // confidence threshold for Caution status (0..1]
  };
  ```
- Status enumeration (explicit base type):
  ```
  enum class Passability : std::uint8_t { Go, NoGo, Caution };
  ```
  - `clearance < 0` → `NoGo`;
  - `clearance >= 0`, but `confidence < lowConfCutoff` → `Caution` (low reliability NOT rewritten to Go);
  - `clearance >= 0` and `confidence >= lowConfCutoff` → `Go`.
- Free function for point evaluation: `[[nodiscard]] PassabilityResult classify(double syntheticDepth, double confidence, const PassabilityParams&) noexcept;` where `PassabilityResult { double clearance; double confidence; Passability status; }`. Depth sign — by project convention (deeper = larger), fix with reference to `DECISIONS.md`, don't introduce new.
- Point access to `synthetic_depth` and `confidence` taken from already-built TIN-interpolation (per-face barycentric, section 9 of docs) and confidence field (section 8) — via interface of respective modules, no recalculation. No new vertices inserted: classification — reading surface at given point inside face / on constrained edge.
- Pass parameters `draft`/`ukcMargin`/`lowConfCutoff` via `routing`-section input (validation: `draft>0`, `ukcMargin>=0`, `0<lowConfCutoff<=1`); defaults — documented constants (`constexpr`, not magic numbers), not hardcoded in logic.
- Loud caveat: module and its public headers/any export carry explicit mark "advisory reconstruction, NOT authoritative navigational depth" (in doc-comment of type and in exported result metadata for rendering). Any text near go/no-go must repeat this.
- Export per-point/per-vertex result (clearance, status, confidence) to deterministic file for Python-plotter (`tools/`); Python only draws (Go/Caution/NoGo + hatching by confidence), doesn't compute geometry.
- Size: one responsibility ≤1 module. If parameter passing to CLI/ingest bloats diff — separate sub-task for CLI-flags.

## Acceptance (DoD)
- **Gate-contribution (visible):** on Stage-5 gate-picture (narrow fairway DEPARE 10–20) points/cells colored in three statuses — Go / NoGo / Caution — over synthetic depth; low-confidence zones visually distinct (hatching/transparency), NOT mixed with green Go; advisory-caveat visible in figure.
- **Invariant-test (`tests/passability_test.cpp`, `LL_TEST`):**
  - monotonicity: at fixed point, increasing `draft`+`ukcMargin` never changes status from NoGo to Go (only Go→Caution/NoGo);
  - **confidence-transfer (key):** point with `clearance>=0`, but `confidence < lowConfCutoff` gives `Caution`, NOT `Go` (clear case "low reliability not silently claimed safe");
  - boundary: `clearance == 0` — Go (or Caution by confidence), `clearance` slightly < 0 — NoGo (check 2–3 numeric cases by hand: input → expected status);
  - determinism: one TIN + same parameters → byte-identical export.
- Project rule: stage doesn't exist without gate-picture AND invariant-test — closing both.

## Public sources
- Confidence transfer to decision relies on already-cited uncertainty field: `Etherington 2020` (DOI:10.7717/peerj-cs.282), `Amante & Eakins 2016` (DOI:10.2112/SI76-011), `Calder & Mayer 2003` (CUBE, DOI:10.1029/2002GC000486) — domain language for per-cell uncertainty; see `docs/GEOMORPHOLOGY_METHODS.md` §8.
- Point surface reading — linear barycentric over TIN face, see `docs/GEOMORPHOLOGY_METHODS.md` §9 (`Farin 2002`; `Möbius` fundamental).
- AIS context of Stage 5 (for subsequent tasks, not this formula) — `docs/GEOMORPHOLOGY_METHODS.md` §11.2.
- **RESOLVED 2026-06-27 (was needs-citation stop-point):** UKC/passability `depth − draft − UKC_margin` and margin magnitude now cited to **PIANC Report n°121 (2014), *Harbour Approach Channels — Design Guidelines*, ISBN 978-2-87223-210-9** (gross/net UKC; normative min net UKC 0.5 m typical, up to 1.0 m rock/hazardous). See DECISIONS 2026-06-27. The default margin is a parameter to fix at implementation; framing stays advisory, not a normative nav standard. (IHO S-129 is a data-product spec, NOT cited for margins.)

## Clean-room notes
- Method public/trivial in essence (subtraction + threshold); normative part (UKC) cited 2026-06-27 to PIANC Report 121 (see DECISIONS). The remaining choice — the specific default margin value — is fixed at implementation, framed advisory, not a normative nav standard.
- TIN-only held: no raster; `synthetic_depth` and `confidence` read from existing TIN-surface (per-face), no chart resampling.
- No new vertices created: classification — reading value at point strictly inside face / on constrained edge. Building new exit/intersection points (BRIEF §8) not included.
- Predicates: point-in-face localization (edge side / containment) uses exact `orient2d`; depth/clearance/confidence themselves — float AFTER topology fixation, not in predicates.
- Determinism: fixed DCEL/point order, `constexpr`-defaults, no wall-clock and hash-order — byte-identical export.
- Advisory-framing built loudly: every go/no-go output carries mark "not navigational depth".
