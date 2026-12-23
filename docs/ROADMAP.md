# ROADMAP

Leadline roadmap. Describes **scope and current focus**, not checkboxes of what's done
(done — in `git` + `TIMELOG.md`). Full stage description — [BRIEF.md §6](../BRIEF.md).

---

## Current focus (updated 2026-12-23): Product v1 completion plus reopened landform-object track

**Where we stand.**
- **Stages 1–4 are closed** (Stage 4 closed 2026-12-14, #172).
- `leadline densify` runs the promoted `tension` surface by default (#170 hold-out gate), emits per-segment
  confidence in `ISO2` (#171/#208), and writes C++ source-evidence channel axes to `<out>.iso.channels`
  (#238, 2026-12-21).
- The compute service worker + Node gateway (#175) and plan-first 2D/3D web workspace (#178/#179) exist in
  `src/service/` and `web/`, awaiting post-Stage-4 payload parity and Stage-5 routing integration.

**Strategic shift (author, 2026-12-21): stop Stage-4 micro-tuning; finish the product.**
Experimental Stage-4 surface and area-classifier R&D (#218, #224, #226, #228–#235, #240) is **parked in
`backlog/future/`**. The product surface (`tension` + `#238` `.iso.channels`) is frozen except for the scoped 2026-12-23
landform reopening; the remaining Product v1 layers are tracked in [backlog/QUEUE.md](../backlog/QUEUE.md):

The completed foundation includes the CLI flag audit (#239), product E2E/RSS gate (#241), Stage-5 routing
core and CLI (#173/#242), and `GEOREF` + zero-dependency GIS/3D export (#243). What remains for Product v1 is:

1. **Performance (#247)** — bring whole-chart processing, dense isobaths + confidence + channel axes included,
   inside the **≤ 5 s** Release budget.
2. **Author Stage-5 visual acceptance** — `leadline route` and both three-mode gate figures exist; the gates
   still need the author's review.
3. **Stage 6 & Live Web Demo (#244, #245, #246)** —
   - *Article/package finish:* `docs/article/` asset bundle + `regen_gates.sh` + `TIMELOG`/`JOURNEY` digest (#244).
   - *Interactive Web Product:* `leadline_service_worker` parity (`_CONFIDENCE`, `GEOREF`, `channels/axes`),
     single-server `web/gateway` (#245), and interactive WGS84 + channel + Stage-5 route appraisal in
     `web/client` (#246).

Current measured state: [STATUS.md](../STATUS.md); product milestone view: [PRODUCT_ROADMAP.md](PRODUCT_ROADMAP.md);
active execution waves: [backlog/QUEUE.md](../backlog/QUEUE.md).

**2026-12-23 exception (author): the landform-object line is reopened.** Alongside Product v1, tickets
#119/#118/#251–#253 now define and use banks, pits/deeps and geometry-expected thalwegs, especially in
evidence-empty bays, and show them in the classifier/model layer. This is not a general resumption of all
Stage-4 micro-tuning: #226, #228–#235 and the other parked surface-R&D tickets remain in `backlog/future/`
unless separately reactivated.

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
- **Stage 5 — Routing & passability demo (three modes).** *(Implemented — #173/#242; awaiting author visual acceptance)*
  `RawChart` / `Naive` / `Advisory` on a `DEPARE 10–20 m` corridor at `12.5 m` draft, with visible
  uncertainty and advisory disclaimer. *Gate:* `gates/stage5_three_modes.png`.
- **Stage 6 — Reproducible validation + article assets.** *(Active — #174 done, #244 open)*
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
