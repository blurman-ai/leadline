# ROADMAP

Leadline roadmap. Describes **scope and current focus**, not checkboxes of what's done
(done — in `git` + `TIMELOG.md`). Full stage description — [BRIEF.md §6](../BRIEF.md).

---

## Current focus (2026-12-21): Product v1 completion

**Where we stand.**
- **Stages 1–4 are closed** (Stage 4 closed 2026-12-14, #172).
- `leadline densify` runs the promoted `tension` surface by default (#170 hold-out gate), emits per-segment
  confidence in `ISO2` (#171/#208), and writes C++ source-evidence channel axes to `<out>.iso.channels`
  (#238, 2026-12-21).
- The compute service worker + Node gateway (#175) and plan-first 2D/3D web workspace (#178/#179) exist in
  `src/service/` and `web/`, awaiting post-Stage-4 payload parity and Stage-5 routing integration.

**Strategic shift (author, 2026-12-21): stop Stage-4 micro-tuning; finish the product.**
Experimental Stage-4 surface and area-classifier R&D (#218, #224, #226, #228–#235, #240) is **parked in
`backlog/future/`**. The product surface (`tension` + `#238` `.iso.channels`) is frozen while execution
completes the missing product layers in [backlog/QUEUE.md](../backlog/QUEUE.md):

1. **Product hygiene & performance (#239, #241)** — purge ~60 unpromoted CLI flags so `leadline` exposes
   only real user controls, add an end-to-end product `ctest` gate, bring channel-axis RSS down (`312 → ≤160 MB`),
   and benchmark whole-chart processing against the **≤ 5 s** Release budget.
2. **Stage 5: Advisory passability & TIN routing (#173, #242)** — UKC clearance (`Go`/`Caution`/`NoGo` with
   `ConfidenceField`), wall-respecting face-dual route planner, `leadline route` CLI, and BRIEF's three-mode
   headline gate (`raw` conservative block vs `naive` jagged passability vs `advisory` route + confidence +
   channel axes).
3. **GIS & 3D interoperability (#243)** — preserve chart `GEOREF` in `SparseChart` and ship zero-dependency
   `leadline export` (`GeoJSON` WGS84 isobaths & channel axes, `FlatGeobuf`, and 3D `GLB` mesh with
   `confidence` and advisory metadata).
4. **Stage 6 & Live Web Demo (#174, #244, #245, #246)** —
   - *CLI & Article finish:* `leadline report` reproducible validation/metrics CLI (#174) and `docs/article/`
     asset bundle + `regen_gates.sh` + `TIMELOG`/`JOURNEY` digest (#244).
   - *Interactive Web Product:* `leadline_service_worker` parity (`_CONFIDENCE`, `GEOREF`, `channels/axes`),
     single-server `web/gateway` (#245), and interactive WGS84 + channel + Stage-5 route appraisal in
     `web/client` (#246).

Current measured state: [STATUS.md](../STATUS.md); product milestone view: [PRODUCT_ROADMAP.md](PRODUCT_ROADMAP.md);
active execution waves: [backlog/QUEUE.md](../backlog/QUEUE.md).

*Why the synthetic seabed stays:* BRIEF §4 — an analytic seabed is the offline failsafe for deterministic
testing (same parameters → byte-identical result, known answer for invariants). Pipeline modules are
source-agnostic; real data is input plus held-out truth for validation, not a training sample.

---

## Stages (scope)

Each stage closes **only** with its gate image in `gates/` (`AGENTS.md`).

- **Stage 1 — Ingest + sparse-source (one chart, no intersections).** *(Closed)*
  From dense truth or S-57 ENC build sparse input on integer grid. *Gate:* input over hillshade of truth.
- **Stage 2 — CDT + break-edges + walls.** *(Closed)*
  Exact integer predicates, typed coastlines (0 m) and quays (`drySideHeightM`). *Gate:* raw TIN, walls
  highlighted, nothing leaks across a wall.
- **Stage 3 — Basic interpolation + contouring ("naive" baseline).** *(Closed)*
  *Gate:* sparse input vs naive P1 densified isobaths next to truth (terraces/angular artifacts visible).
- **Stage 4 — Geomorphology-aware advisory surface + confidence + channel axes.** *(Closed — #170/#171/#172/#208/#238)*
  Promoted `tension` surface, per-cell/per-segment `ConfidenceField`, C++ source-evidence channel axes.
  *Gate:* `gates/stage4_headline.png` + `gates/238_channel_axes_*.png`.
- **Stage 5 — Routing & passability demo (three modes).** *(Next — #173, #242)*
  `RawChart` / `Naive` / `Advisory` on a `DEPARE 10–20 m` corridor at `12.5 m` draft, with visible
  uncertainty and advisory disclaimer. *Gate:* `gates/stage5_three_modes.png`.
- **Stage 6 — Reproducible validation + article assets.** *(Queued — #174, #244)*
  `leadline report` metrics CSV/Markdown, per-stage `TIMELOG` digest, regenerable `docs/article/` bundle.

## Out of scope v1 (designed-around, don't start)

Multi-chart overlay/clipping & snap-rounding (BRIEF §8.1–8.2); ECDIS/S-102 authoritative navigation;
production cartographic finishing / label placement (BRIEF §8.3); multi-tenant external SaaS auth/billing
(#181–#187, parked in `backlog/future/` until v1 ships).

---

## Document contract

ROADMAP = scope + current focus. Concrete done items — `git`/`TIMELOG.md`.
Snapshot "where we are now" — [STATUS.md](../STATUS.md). Task queue — [backlog/QUEUE.md](../backlog/QUEUE.md).
Divergence between this file and reality is warned about in CI by `scripts/doc_staleness.sh` when the file
lags the newest `src/` commit by more than seven days.
