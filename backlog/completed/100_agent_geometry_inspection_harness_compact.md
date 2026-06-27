# 100 — Agent geometry inspection harness

- Stage: 4 / validate
- Module: VALIDATE / GEOMORPH / PROBE
- Complexity: medium
- Status: completed v1 (2026-06-25) — harness end-to-end; 6c→#103, PNG (Stage 8) deferred
- Opened: 2026-06-24
- Start date: 2026-06-25
- Completed: 2026-06-25
- Spec: compact + PATCH P1–P6 (applied 2026-06-25; plan and as-built — at end of file)
- Depends on: 085 (probe viewer), 095 (honest sparse input), 096 (quality budgets), 089 (feature facade)
- Blocks: 089, 090, 098

## Task

Build a harness that, after each small geomorph-algorithm change, exports a diagnostic package for the modified geometry so the agent can find garbage before opening the viewer.

The harness should NOT be a final oracle.  
It should give the agent enough data to detect obvious errors:

- `Bank` on an artificial scene boundary;
- `Channel` on the channel wall instead of `Slope/Unknown`;
- spike after vertex insertion;
- wrinkles from a normal jump;
- tiny / one-face label component;
- label on a wall, pier, frame, or fan triangulation artifact;
- label that mirrors an input-data artifact rather than the seabed shape.

## Agent work cycle

The agent must work in small steps.

```text
small geomorph step
        ↓
export inspection package
        ↓
agent reads package
        ↓
agent writes findings
        ↓
if finding is bad: fix code
        ↓
repeat
        ↓
viewer only after inspection
```

One step = one local change:

- one vertex insertion or one class of insertions;
- one rebuild fan strategy;
- one normal-smoothing change;
- one filter for `Bank`;
- one filter for `Channel`;
- one `Slope/Channel` classification change;
- one post-process for connected components;
- one threshold/heuristic change.

Do not batch multiple unrelated changes before inspection.

## What to implement

Add:

```text
src/validate/geometry_inspection_export.{h,cpp}
src/validate/geometry_inspection_case.{h,cpp}
tools/geometry_inspection_export.cpp
tests/geometry_inspection_export_test.cpp
```

Command:

```text
./build/geometry_inspection_export --run-id <run_id> --hypothesis current_089 --max-cases 30
```

`--emit-png` defaults to **false** — PNG is not part of the normal inspection package (see "## PNG (on request)").

## Inspection case selection

Do not export the entire scene. Select top-N locations where garbage is likely:

- changed labels;
- new labels;
- inserted vertices;
- changed faces;
- small label components;
- labels near scene boundary;
- labels near wall / pier / dry area;
- large normal jump;
- local z spike candidate;
- `Channel` component covering side wall;
- `Bank` component near frame;
- labels on fan triangulation near wall;
- components with unusual shape or elongation.

## Artifacts

For each case, create:

```text
build/audit/<run_id>/inspection/case_0001.md
build/audit/<run_id>/inspection/case_0001_profile_across.csv
build/audit/<run_id>/inspection/case_0001_profile_along.csv
build/audit/<run_id>/inspection/case_0001_component.json
build/audit/<run_id>/inspection/case_0001_diff.json
build/audit/<run_id>/inspection/case_0001_topdown.png   # optional
```

Common index:

```text
build/audit/<run_id>/inspection/inspection_cases.jsonl
```

## inspection_cases.jsonl format

```json
{
  "case_id": "case_0001",
  "reason_for_selection": ["new_label", "near_domain_frame", "small_component"],
  "entity": "face:18291",
  "predicted_label": "Bank",
  "centroid": [123.4, 456.7, -8.2],
  "bbox": [120.0, 450.0, 130.0, 460.0],
  "artifacts": {
    "markdown": "case_0001.md",
    "profile_across_csv": "case_0001_profile_across.csv",
    "profile_along_csv": "case_0001_profile_along.csv",
    "component_json": "case_0001_component.json",
    "diff_json": "case_0001_diff.json",
    "topdown_png": "case_0001_topdown.png"
  }
}
```

## Markdown case

Each `case_XXXX.md` must be short and readable.

Minimum content:

```md
# Inspection case 0001

## Why selected

- new label
- near domain frame
- small component

## Entity

face 18291

## Local context

Centroid: x=123.4, y=456.7, z=-8.2
Distance to scene boundary: 0.12 m
Distance to chart wall: 18.4 m
Distance to source contour: 0.8 m
Component size: 4 faces
Component touches boundary: yes
Component alignment: rectangular_frame
Changed by last operation: yes
New local maximum: yes
Max normal angle jump in 2-ring: 41 deg

## Cross-section summary

z profile:

-9.8, -9.6, -8.2, -9.5, -9.8

shape: isolated_spike
center_role: local_maximum
continuity: one_face_wide

## Question

What seabed shape is this? Classify using the vocabulary: Bank / Channel / Slope / Wall / Unknown.

## Reveal — open ONLY after judgment (P6.2)

Predicted label (geomorph): Bank
Hypothesis: current_089
```

**Audit-first:** every summary token (`shape`, `center_role`, `spike`) must be printed **next to the raw
numbers** from which it was derived (z-profile is already in CSV). A token without its supporting data
is invisible mis-summarisation of the profile.

## Cross-section CSV

At least two profiles:

- across local gradient / contour;
- along local feature direction / contour.

Columns:

```text
sample_index,x,y,z_before,z_after,distance_from_center,label,slope,curvature_approx
```

If direction is unknown, explicitly indicate `direction=unknown`.

## Component summary

```json
{
  "component_id": 17,
  "label": "Bank",
  "faces": 4,
  "bbox": [120.0, 450.0, 130.0, 460.0],
  "touches_domain_frame": true,
  "touches_wall": false,
  "elongation": 6.2,
  "one_face_wide": true,
  "alignment": "rectangular_frame",
  "appeared_after_operation": true
}
```

## Diff summary

```json
{
  "operation": "insert_vertex",
  "source_entity": "edge:12091",
  "created_vertices": ["vertex:99120"],
  "changed_faces": ["face:18291", "face:18292"],
  "changed_labels": ["face:18291"],
  "max_z_delta": 1.22,
  "max_normal_angle_delta_deg": 41.0,
  "outside_expected_locality": false
}
```

## PNG (on request, not by default)

PNG is generated only when the numeric package gave an ambiguous answer for a specific case.
Cycle: agent reads numbers → if cannot resolve → triggers PNG **for one case_id** →
looks at it → decides.

```text
./build/geometry_inspection_export --run-id <run_id> --case case_0007 --emit-png true
```

PNG is never generated for the whole batch at once. Numbers are the primary carrier; PNG is a
targeted context supplement for `unclear` cases. The content (height/shaded surface, label overlay,
highlighted entity + component, source contours, wall/pier/frame overlay, cross-section line) is drawn
by a Python script from C++-dumped data (logic in C++, drawing in Python — CLAUDE.md).

## Findings

After reading the inspection package, the agent creates:

```text
build/audit/<run_id>/inspection/findings.md
build/audit/<run_id>/inspection/findings.jsonl
```

JSONL format:

```json
{
  "case_id": "case_0001",
  "entity": "face:18291",
  "severity": "bad",
  "summary": "Bank label follows the artificial scene boundary.",
  "evidence": [
    "component touches domain frame",
    "component is 4 faces, one-face-wide",
    "cross-section is one-sided spike, not a relief shoulder"
  ]
}
```

Valid `severity` values:

```text
bad
suspicious
unclear
ok
```

`summary` and `evidence` are free text. `finding_type` (enum), `suggested_fix`,
`future_deterministic_check_candidate` — **not carried here**: a recurring mature finding becomes a
separate task after #100, not payload here.

`findings` is neither a gate nor proof. It is the agent's working report of what it observed.

## Review context isolation (P6)

If the package is read by the same agent that wrote the geomorph code and built the hypothesis,
it views the case knowing "I inserted a point there, I expected `Bank`" — this is confirmation, not review:
the generation context contaminates the review. The reviewer must read the package as if it were someone
else's — only geometry, no history, no expected answer before judgment.

**6.1 Findings are written by a fresh reviewer agent, not the main one.** A separate sub-task with
clean context. Input — ONLY: `inspection_cases.jsonl`, selected `case_XXXX.md`, class vocabulary
(`Bank/Channel/Slope/Wall/Unknown` with definitions). No geomorph-step history, hypothesis, or code diff.
In Claude Code — a separate sub-agent / Task: it does not see the parent context by construction.

> Workflow: inspection package is written by the main agent; findings are written by a fresh reviewer
> agent that is NOT given the generation context.

**6.2 The package is self-contained and intent-free.** The case header is neutral: geometry (profile,
distances, component) + question "what shape is this?". `predicted_label` / `hypothesis` /
"label appeared after insertion" — in the Reveal section AT THE END of the md, after judgment, not in the header.
Geometric facts (distance to frame, component size, profile shape) remain — these are clues, not intent.

**6.3 Blind mode (optional).** Flag `--blind`: reviewer first sees only geometry +
question, without `predicted_label`; classifies blind; then the geomorph prediction is shown —
**divergence = finding**. More expensive; enable only if the agent keeps deferring to the prediction.

## Always-exported set

Fixed set (all cheap — computed without request, no per-case `requested_exports`):

- cross-section across + along (CSV);
- normals in k-ring (before/after);
- distances to frame / wall / pier / source-contour;
- component summary;
- before/after diff.

If something is systematically missing — add the field to the exporter once by hand
(Claude Code works in the repo and just appends it), not as a per-case LLM request.

## Smoke checks (mandatory pre-gate)

Hard checks before package generation — **not optional**. Cheap; must fail BEFORE the package:

- NaN / Inf coordinates;
- degenerate triangles (exact `orient2d`, not float-epsilon);
- missing vertex references;
- source vertex moved (clean-room §2 violation — originals are immutable).

If a smoke check fails, the package is not generated — the agent fixes first, then inspects.

Subject-matter errors like `Bank on frame` or `Channel on side slope` remain findings, not pre-defined hard rules.

## Descriptor calibration (mandatory, before trusting the package)

`shape` / `center_role` / `spike` are verified against scenes with analytically known truth
**BEFORE** the package goes to the agent. Descriptor divergence from truth (outside tol) = hard fail
of the exporter; the run fails before the agent. (The most common project failure — "the metric decides",
doubly wrong metric → wrong conclusion; calibration closes this.)

Minimum calibration set:

- `CALIB_CHANNEL` — synthetic channel with known axis. The face on the axis must give
  `center_role=local_minimum`, `shape(across)=trough`; face ~7 m from axis —
  `center_role=side_slope`, `shape=monotonic_slope`.
- `CALIB_BANK_FRAME` — synthetic spike on a rectangular frame. Must give
  `shape ∈ {isolated_spike, one_sided_edge}`, `touches_frame=true`.

These tables are asserts in tests. Descriptor ≠ truth → exporter is broken.

## Tests

Add `tests/geometry_inspection_export_test.cpp`.

Cover:

- stable case id generation;
- top-N case selection;
- markdown case export (summary tokens next to raw data);
- `inspection_cases.jsonl` export;
- cross-section CSV export;
- component JSON export;
- diff JSON export;
- descriptor calibration `CALIB_CHANNEL` / `CALIB_BANK_FRAME` passes (otherwise hard fail);
- smoke pre-gate catches NaN / degenerate / missing-ref / moved-source;
- single-case PNG path registration via `--case <id> --emit-png`.

Do not test “agent output correctness” with a unit test.  
Only the generation of the diagnostic package is tested.

## Acceptance / DoD

- `./build/geometry_inspection_export --run-id <run_id> --hypothesis current_089 --max-cases 30` creates a diagnostic package.

- Smoke pre-gate passes (NaN / degenerate / missing-ref / moved-source), otherwise package is not generated.

- Descriptor calibration `CALIB_CHANNEL` / `CALIB_BANK_FRAME` passes, otherwise hard fail of the exporter.

- For each case:
  - `case_XXXX.md` (summary tokens next to raw data);
  - entry in `inspection_cases.jsonl`;
  - component summary;
  - before/after diff;
  - cross-section across + along (CSV);
  - PNG — only via `--case <id> --emit-png` (off by default).

- Agent creates `findings.md` + `findings.jsonl`.

- Findings contain: case id, entity id, severity (`bad/suspicious/unclear/ok`), summary, evidence.
  (No `finding_type` / `suggested_fix` / `future_check`.)

- Workflow requires:
  - no viewer-first debugging;
  - after each small geomorph step, generate inspection package;
  - inspection package is written by the main agent; **findings are written by a fresh reviewer agent** without generation context (sub-agent / Task) — P6.1;
  - case header is neutral: `predicted_label` / `hypothesis` — in Reveal after judgment, not before (P6.2); optional `--blind` (P6.3);
  - agent must inspect top-N cases and write findings before opening viewer as final sanity-check;
  - if findings contain `bad`, agent fixes code before continuing.

## Non-goals

- Do not build `self_review.jsonl`.
- Do not build `review_gate`.
- Do not build quarantine / approved layers.
- Do not make deterministic domain checks the primary mechanism.
- Do not build confidence.
- Do not build automatic law-mining.
- Do not prove the correctness of all geometry.
- Do not fully replace the human viewer.
- Do not build a full Geomorphons classifier.
- Do not tune final 089 thresholds.
- Do not pull validate/probe code into the production geomorph path.

## After this task

If the same finding recurs multiple times, it can later be turned into a deterministic check.

Example:

```text
finding:
  Bank follows domain frame

future check:
  no Bank within 1m of domain frame unless source-supported
```

This is not part of `#100`.

`#100` ends at:

```text
inspection package + agent findings report
```

---

# Execution plan (agent-friendly, checkpoint 2026-06-25)

> For the next Claude Code session: read `BRIEF.md` §6–§8 and this file in full,
> then proceed through stages top to bottom. Decisions below are **fixed — do not re-decide**.
> Commit only on explicit author command; each stage is a separate commit with review between.

## Progress (checkpoint 2026-06-25)

**Done (tested — 263 tests green, clean build):**
- Stage 1 — `label_components` ✓ `061fe7b` (connected components by `BathyFeature` + frame/wall/one-face flags; 8 tests).
- Stage 2 — `geometry_check` smoke pre-gate ✓ `5b43d1b` (NaN/Inf, degenerate via exact
  `orient2d`, non-manifold twin, missing-ref → `Violation` + flat writer; 7 tests).
- Stage 3 — `geometry_snapshot` + diff ✓ `c5b966b` (moved-source §2-guard, created/changed
  faces, `max_z_delta`, outside-locality, insertion-spike; 6 tests).
- Validation on real ENC up to 72k tris ✓ `fe3bd00`, `7755bbf` (JOURNEY: findings + sliver-gap).
- Fixed: `feature_audit` removed; `feature_label` (089 facade) — live, do not touch.

**Next:** Stage 4 — opt-in `InspectionHook` (before/after op, `nullptr` by default),
then 5 (case types + top-N), 6 (export + calibration blocker), 7 (CLI), 8 (PNG on request), 9 (docs).

## Fixed decisions

- Spec = this compact doc **+ PATCH P1–P6** (already merged above).
- `feature_audit` **removed** (089 audit on ground-truth, synthetic-only). `feature_label` (089 facade)
  — live, **do not touch**: `src/export/viewer_data.cpp` and `tools/sliver_harm.cpp` depend on it.
- Checker #100 — **ground-truth-free**, new module(s) in `src/validate/`, **separate** from feature_audit.
- Launch: **CLI + opt-in hook** in pipeline (off by default).
- Diff: **snapshot before→after** around one geomorph operation.
- Smoke checks — **mandatory hard pre-gate**. Descriptor calibration (`CALIB_*`) — **acceptance blocker**.
- PNG — **on request for one case**, drawn by Python.
- Review isolation (P6): findings written by **fresh reviewer-sub-agent** (clean context), not the main agent;
  case header is neutral (`predicted_label`/`hypothesis` — in Reveal after judgment); optional `--blind`.

## Hard constraints (CLAUDE.md / BRIEF.md)

- Clean-room §2: original vertices are **immutable** — moving them is a violation, not a "change".
- Predicates §3: degenerate / non-manifold via **exact `orient2d`**, no float-epsilon.
- Non-goal: **zero probe/validate code in production geomorph path** — only `validate/` + CLI + nullptr-hook.
- Determinism: `run_id` is an argument (not clock time); case-ids are stable; DCEL traversal without hash-order.
- Commit limit: ≤50 lines (excluding tests), ≤2 new files, ≤1 class, 0 new abstractions without explicit request.

## Module map (what = where = what it reads)

| File | Responsibility | Reads |
|---|---|---|
| `src/validate/label_components.{h,cpp}` | connected components by `BathyFeature` + flags | `Dcel`, `TinField`, `classifyFace` |
| `src/validate/geometry_check.{h,cpp}` | smoke pre-gate + subject-matter → `vector<Violation>` | mesh, DCEL wall-flags, `GridSpec` frame, components |
| `src/validate/geometry_snapshot.{h,cpp}` | `MeshSnapshot` + `diff(before,after)` | two versions of `TinField` |
| `src/validate/geometry_inspection_case.{h,cpp}` | case types, stable `caseId`, top-N selection | components + diff + checks |
| `src/validate/geometry_inspection_export.{h,cpp}` | package assembly + descriptors + calibration | all of the above |
| `tools/geometry_inspection_export.cpp` | CLI `--run-id/--hypothesis/--max-cases/--case/--emit-png` | pipeline via snapshot+hook |
| `tools/render_inspection.py` | top-down PNG from C++ dump (on request) | case dump |

## Stages (order: "90% of value" first, then full package)

### Stage 1 — `label_components` ✓ DONE `061fe7b`  ⟶ needed by 2, 5, 6
- [x] Files: `src/validate/label_components.{h,cpp}`.
- [x] Core: connected face components with identical `BathyFeature` via DCEL; per component —
      `faces, bbox, touches_domain_frame, touches_wall, elongation, one_face_wide, alignment`.
- [x] Test: synthetic → component count, `one_face_wide`, `touches_domain_frame`.
- [x] Gate: component table on a real tile, by eye (single-face Bank near frame visible).

### Stage 2 — `geometry_check` smoke = hard pre-gate ✓ DONE `5b43d1b`  ⟶ 90% of value
- [x] Files: `src/validate/geometry_check.{h,cpp}`.
- [x] Core: NaN/Inf; degenerate (exact `orient2d`); non-manifold (DCEL); missing vertex ref;
      `Violation{kind,face,x,y,detail}` + flat writer (id + coordinates). Subject-matter
      (label-on-frame/wall/pier, single-face) — here too, but as findings-level, not hard.
- [x] Test: mesh with each defect → its violation.
- [x] Gate: violation list on real tile.

### Stage 3 — `geometry_snapshot` + diff ✓ DONE `c5b966b`
- [x] Files: `src/validate/geometry_snapshot.{h,cpp}`.
- [x] Core: `MeshSnapshot` (vertices/triangles/labels); `diff`: moved-source-vertex (**§2-violation**),
      created/changed faces, changed labels, `max_z_delta`, `max_normal_angle_delta`,
      `outside_locality`, insertion-spike.
- [x] Test: before/after fixtures → diff fields; origin shift caught.
- [x] Gate: diff on a known operation, by eye.

### Stage 4 — opt-in hook
- [ ] Files: thin `InspectionHook` (before/after op) + 1 call site in driver, field `nullptr` by default.
- [ ] Test: hook fires in debug; with `nullptr` pipeline behaviour unchanged.

### Stage 5 — `geometry_inspection_case` (types + selection)
- [ ] Files: `src/validate/geometry_inspection_case.{h,cpp}`.
- [ ] Core: `SelectionReason`, `InspectionCase`, stable `caseId(i)→"case_0001"`, top-N selection
      (changed/new labels, small/one-face, near-frame/wall, normal-jump, z-spike, channel-on-sidewall, bank-near-frame).
- [ ] Test: stable id; top-N selection.

### Stage 6 — `geometry_inspection_export` + descriptors + calibration (blocker)
- [ ] Files: `src/validate/geometry_inspection_export.{h,cpp}`.
- [ ] Core: always-set; descriptors `shape/center_role/spike`; **CALIB_CHANNEL + CALIB_BANK_FRAME**
      → hard fail on divergence; writers `case_XXXX.md` (neutral header, tokens next to raw data,
      `predicted_label`/`hypothesis` in Reveal section at end — P6.2),
      `inspection_cases.jsonl`, `component.json`, `diff.json`, CSV profiles.
- [ ] Test: calibration passes (otherwise fail); export formats; rerun updates artifacts.
- [ ] Gate: package on real tile + one operation, review cases.

### Stage 7 — CLI
- [ ] Files: `tools/geometry_inspection_export.cpp` + entry in `CMakeLists.txt`.
- [ ] Core: flags; `--emit-png` default false; `--case <id> --emit-png true` — single-case; optional `--blind` (P6.3).
- [ ] Gate: DoD command creates package under `build/audit/<run_id>/inspection/`.

### Stage 8 — PNG on request, Python
- [ ] Files: `tools/render_inspection.py` (+ C++ dump of top-down data for one case). Low priority.
- [ ] Gate: one PNG, by eye.

### Stage 9 — workflow doc + findings schema
- [ ] Doc only: no-viewer-first; inspect top-N; findings (minimum); bad→fix;
      **reviewer isolation (P6): findings written by fresh sub-agent without generation context.**
      Rewrite #100 in completed-style (how it works / what controls it / how to diagnose), point to gates and tests.

## Protocol for each stage
1. Read all files you are touching.
2. Core: function ≤30 lines, no new abstractions.
3. Test passes (`ctest -R <name>`).
4. Gate artifact on a **real** tile + skeptic pass (CLAUDE.md "Self-check") before declaring "done".
5. `/checkpoint`. Commit — **only on author's command**.

---

# How it works (as-built, 2026-06-25) — completed v1

The harness is built and works end-to-end. This section is living documentation for future sessions.

## Flow (CLI `geometry_inspection_export`)
build analytic mesh → **smoke pre-gate (P5)** → **CALIB pre-gate (P2)** → `classifyFace` per face →
`label_components` → suspicious-case selection → write package to `build/audit/<run-id>/inspection/`.
Any red pre-gate → package NOT generated.

## Modules (`src/validate/`)
- `label_components` — connected components by `BathyFeature` (adjacency `neighborFace` — stops at wall/boundary);
  `componentAt(face)` — component at a point. Fields: faces / bbox / touchesFrame / touchesWall / oneFaceWide / elongation.
- `geometry_check` — deterministic smoke: NaN/Inf, degenerate (**exact `orient2d`==0**), non-manifold (twin),
  missing-ref → flat violation list. Hard pre-gate.
- `geometry_snapshot` — `MeshSnapshot` + `diffSnapshots`: moved-source (**clean-room §2**), created, maxZDelta,
  outsideLocality. Vertex diff (face indices unstable on re-triangulation).
- `geometry_inspection_case` — `selectInspectionCases`: ranks components by suspiciousness
  (single-face / near-wall / near-frame / small / elongated), stable `caseId`.
- `geometry_inspection_export` — writers: `inspection_cases.jsonl`, `case_XXXX.md` (**neutral header P6.2** —
  predicted_label in Reveal AFTER the question), `case_XXXX_component.json`.
- `geometry_profile` — `classifyProfile` + `detrendProfile` + CALIB. This is a **hint**, not a judge;
  auto-classification of cross-section shape is revisited in **#103**.

## What controls it
CLI: `--run-id <id> --hypothesis <h> --max-cases <n>`. Output: `build/audit/<run-id>/inspection/`.
Two hard pre-gates: smoke (P5), descriptor CALIB (P2).

## Agent workflow (P6)
small geomorph step → package → **findings written by FRESH reviewer agent** without generation context (P6.1),
reads neutral cases (P6.2); findings format: `case_id / entity / severity (bad|suspicious|unclear|ok) /
summary / evidence` (P4); on `bad` — fix code; **viewer only as final check**, not first step.

## How to diagnose / gates
- `./build/debug/label_components_dump` — component table + `smoke:` + `selfdiff:` + top-cases on analytic.
- `./build/debug/geometry_inspection_export --run-id <id>` — writes package, prints pre-gate statuses.
- `./build/debug/inspect_at --at-world X Y` — measurement at a point (seed #103).
- Tests in `leadline_tests`: `label_components_test`, `geometry_check_test`, `geometry_snapshot_test`,
  `geometry_inspection_case_test`, `geometry_inspection_export_test`, `geometry_profile_test`. lizard/format/cppcheck green.

## What the harness found (validation: 27 exp. + 16-point cross-section)
089 classifier: ~45–58% of components single-face (salt-and-pepper noise); `Bank` on quay wall x=770.
These are **089** defects (not harness defects) — the harness honestly surfaced them before the viewer.

## Deferred
- **6c** (cross-section in each case of the package) → **#103** (same "give sections to agent").
- **Stage 8** (PNG on request, Python) — optional, not started.
- **finding A (sliver-gap):** degenerate-check catches only exact collinearity; thin slivers — not caught
  (none on analytic/available charts). Calibrated sliver-check — later (P2).

## Files / commits
S1 `061fe7b` · S2 `5b43d1b` · S3 `c5b966b` · S5 `b046d6e` · S6a `6471def` · S6b `9e8fd8c`+`6ef6f1f` ·
S7 `d17f588` · inspect_at `1b985b9`/`d045af6` · 3rd pit `ade67bc` · validation `fe3bd00`/`7755bbf`.
