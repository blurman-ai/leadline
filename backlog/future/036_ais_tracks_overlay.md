# 036 — Overlay of public AIS tracks (green/amber/red) over raw chart

> **Parked 2026-12-18: optional Stage-5 overlay; revisit after #173.**

- Stage: 5
- Module: ROUTING
- Complexity: medium — public AIS ingest/overlay + projection/dedup tests; re-estimated 2026-12-08 as an optional overlay after #173, independent of the surface method
- Depends on: 035
- Blocks: 037

## Goal
Optionally overlay real vessel AIS tracks on raw-chart and fairway of Stage 5, to clearly show: ships regularly pass where original chart by DEPARE says "impossible" (shallow), — this is motivation for advisory depth-reconstruction between isobaths. Color semantics green/amber/red encode consistency of real shipping with raw chart limitation.

## What to do
- **C++ — AIS preprocessing (logic, deterministic), new module `src/routing/ais_overlay.{h,cpp}`:**
  - Carrier structure `struct AisPoint { double lon; double lat; std::int64_t mmsi; std::int64_t epochSec; float sogKnots; float cogDeg; };` (passive data carrier, fields without underscore).
  - `loadAisCsv(path) -> std::vector<AisPoint>` — read fixture/crop CSV from data/ (Marine Cadastre schema: MMSI, BaseDateTime, LAT, LON, SOG, COG, …); parse time to epoch — deterministic, no wall-clock.
  - Noise filtering (this is preprocessing, NOT geometric core): MMSI+timestamp duplicates, coordinate jumps, SOG≈0 stalls, track breaks by time-gap → group points into tracks by MMSI with time-gap splits. Filter parameters — `constexpr`, document.
  - **Green/amber/red classification** via `classifySegment(...) -> TrackClass` (enum class TrackClass : std::uint8_t { Green, Amber, Red }): semantics "does passage match raw chart limitation". Exact threshold logic (e.g.: segment wholly over DEPARE-sufficient depth = green; crosses "shallow" raw-chart zone but vessel low speed = amber; crosses raw-forbidden depth at speed = red) **fix in task before code and agree** — this is product decision, not method from docs. Chart test for point-in-zone — via existing DCEL/locate-face (point location by TIN), not raster.
  - Export classified tracks to stable format (CSV/JSON with deterministic order: sort by mmsi, then epochSec) for Python-plotting. **Python doesn't compute geometry/classification — only draws already-computed.**
- **Python — plotting only:** extend Stage-5 gate-render (`tools/`), read exported CSV/JSON and draw track polylines in green/amber/red over raw-chart + fairway. No geometry computation in Python.
- **Data:** bulk AIS — in `data/` (gitignored), pull via deterministic URL (NOAA bulk by date) + sha256 in manifest `docs/DATA_SOURCES.md`; don't embed interactive download applets in script. Small **crop-fixture** in `tests/fixtures/ais/` (few MMSI, dozens of points, one region). Region — same as headline figure (Marine Cadastre AIS for US-region; don't mix with EMODnet/European geography).
- **If step large** (parser + filter + classifier + export + render) — cut to sub-tasks: (a) load+filter+fixture, (b) classification by DCEL-locate + export, (c) Python-overlay in gate. Commit limits small (≤~50 lines, ≤2 files).

## Acceptance (DoD)
- **Contribution to Stage 5 gate:** on gate-picture over raw-chart and fairway, real AIS tracks visible colored green/amber/red; visually readable at least one red/amber-passage through "raw-forbidden" zone — this is demonstrable thesis of task.
- **Invariant-test** (`tests/ais_overlay_test.cpp`, `LL_TEST`):
  - determinism — same CSV-input gives byte-identical export (mmsi→epochSec order stable);
  - classification — on committed-fixture with pre-marked expectations, each segment gets expected class (input→expected output for 2–3 specific segments, including at least one red);
  - zone membership determined via DCEL point-location (same exact-predicate locate), not raster.
- (project rule: stage doesn't exist without gate-picture AND invariant-test — this task gives contribution to Stage 5 gate + own invariant-test.)

## Public sources
- **Marine Cadastre (BOEM/NOAA/USCG) — AIS Vessel Traffic.** Daily `AIS_YYYY_MM_DD.zip` (CSV: MMSI, BaseDateTime, LAT, LON, SOG, COG, Heading, VesselType, Status, Draft, …); from 2024 — GeoParquet. coast.noaa.gov/htdata/CMSP/AISDataHandler/2024/index.html ; marinecadastre.gov/ais (verified — format confirmed). **License:** US Gov open data, no restrictions; "CC0" mark NOT verbatim claimed — cite current terms-text (see GEOMORPHOLOGY_METHODS.md §11.2 "Clarification").
- Fallbacks (if main region unavailable): **Danish Maritime Authority — AIS (PSI act)** web.ais.dk/aisdata (verified); **Kystverket / BarentsWatch — Access to AIS data (NLOD)** developer.barentswatch.no/docs/category/ais (verified). NLOD/PSI require attribution → fix in `THIRD_PARTY.md`.
- See `docs/GEOMORPHOLOGY_METHODS.md` §11.2 (AIS sources), §11.3 (primary region — narrow fairway East Coast / NCEI + NOAA ENC + Marine Cadastre AIS), §11.5 (clean-room on data).
- **RESOLVED 2026-06-27 (was needs-citation stop-point):** green/amber/red thresholds confirmed to be a **product design decision**, not a citable method — to be fixed in `DECISIONS.md` at implementation, agreed with author. Optional supporting language: Zhang/Kujala/Hirdaris 2022 (DOI 10.1016/j.ress.2022.108697), Sederlin & Flötteröd 2024 (DOI 10.1007/s13437-024-00338-5). AIS data CC0 is verbatim only in the NOAA OCM GitHub README; InPort says "For coastal and ocean planning" — cite the GitHub README for any CC0 claim. See DECISIONS 2026-06-27.

## Clean-room notes
- Method public: AIS — open public data (Marine Cadastre / DMA / BarentsWatch), formats documented; no closed knowledge. Preprocessing (dedup, stall-filtering, time-gap splitting) — well-known AIS hygiene, not proprietary technique; if nontrivial cleanup step needed without public reference — mark needs-citation and stop.
- TIN-only held: overlay **inserts nothing in TIN** and doesn't move nodes — AIS only drawn over. Point-in-zone membership determined via existing DCEL point-location with exact predicates, **not via raster**. No new vertices added to geometry at all (pure visual overlay), so invariant "new vertices only inside faces / on constrained edges" not affected.
- Advisory-framing: caption on gate must directly state AIS shows actual shipping and motivates advisory-reconstruction, but is NOT source of authoritative depths.
- Determinism: time parsing without wall-clock, export with stable sorting (mmsi→epochSec); one input → byte-identical output. Classification/filter logic — in C++; Python only draws.
