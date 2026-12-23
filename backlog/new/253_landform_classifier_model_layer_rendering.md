# 253 — Landform classifier contract and model-layer rendering: show observed vs expected axes, banks and pits

- Stage: 4 product surface / Stage 5 presentation boundary
- Module: GEOMORPH / EXPORT / VIEWER
- Complexity: hard (split below)
- Depends on: #118 (expected axes), #251 (bank/pit objects)
- Touches: `src/export/classifier_scene.cpp`, `src/export/channel_axes_writer.*` or successor export, `src/debug/probe.*`, `tools/plot_insert_demo.py`/viewer exporter, web contract documentation
- Relates: #238 (`<out>.iso.channels`), #245/#246 (single-server web and client channel/routing UI), `src/export/classifier_scene.cpp`, `src/debug/probe.*`, `tools/plot_insert_demo.py`
- Author steer, 2026-12-23: put this into the classifier and show where thalwegs should be; draw the thalwegs on the model layer so their existence is visible.

## Question

How should landform objects become one explicit classifier/export contract, and how should the model layer distinguish a source-supported channel axis from a geometry-expected thalweg, plus banks/pits and their evidence strength?

Currently the product has two incomplete representations:

- `.iso.channels` / `.channels.geojson` carry #238 source-evidence axes, with supported/weak/absent/insufficient and flags such as `extended`/`bridged`;
- `classifier_scene.cpp` emits fixed face classes (`Channel`, `Ridge`, `Bank`, `Pit`, `Slope`, `Flat`, plus uncertain variants) from older persistent-network machinery;
- the static insert viewer has a `thalweg/scaffold` layer, but it is not a product object contract and does not express observed-vs-expected provenance.

These must not evolve into three incompatible definitions of the same thing.

## Scope

Define and implement a single C++ landform scene/object contract that can feed both the classifier scene and model-layer rendering. Conceptually it must carry:

- object kind: channel-axis section, bank, pit/deep (and non-feature background where needed);
- evidence class: source-supported, geometry-expected, weak/uncertain, insufficient/rejected;
- geometry: polyline plus width/stations for axes; ring/region/extremum anchor for banks/pits;
- provenance: source sounding/contour/compartment/loop ids where available;
- confidence and relation ids;
- deterministic ordering and versioned export schema.

The exact schema is part of the ticket, but per-section provenance is not optional.

## Work split

1. **Contract first.** Choose whether #238 `ChannelAxis` is extended or wrapped. Preserve v1 `.iso.channels` compatibility unless a versioned successor is explicitly documented. Do not silently reinterpret `extended` as the new expected-axis concept before comparing their semantics.
2. **Classifier unification.** Feed bank/pit objects and expected/observed axis sections into `classifier_scene` or its successor. Remove or quarantine contradictory per-face labels where object-level evidence disagrees; do not simply overwrite one classifier with another.
3. **Static model layer.** Extend the existing probe/viewer export so a 3D model render shows: source-supported axis sections, geometry-expected sections, weak/uncertain sections, bank/pit rings or regions, extremum anchors. Different line style/color/opacity must be visible in the legend.
4. **Export for product/web.** Emit deterministic GeoJSON/JSON or an internal binary contract consumable by the gateway/client. Geometry remains C++; JavaScript/Python only renders. Coordinate with #246 rather than duplicating its UI.
5. **Gates.** Produce at least one synthetic gate with a confirmed channel plus an evidence-empty bay expected axis, one bank and one pit; produce one real-chart qualitative gate.

## Definition of Done

- [ ] One versioned C++ object/export contract represents observed/source-supported and geometry-expected axis sections plus bank/pit objects with evidence/provenance/confidence.
- [ ] Classifier output consumes that contract; conflicting legacy per-face classifications are either reconciled or explicitly marked legacy/rejected.
- [ ] Static model-layer render visually distinguishes observed vs expected axes and shows bank/pit objects, with a legend understandable without reading code.
- [ ] Existing `.iso.channels` consumers either keep working unchanged or a documented versioned migration is provided.
- [ ] Web/client integration requirements are written into #246 or implemented there; this ticket at least supplies the deterministic C++ export contract.
- [ ] Golden/unit tests pin schema ordering, evidence classes and key geometry; render gates are listed in `gates/MANIFEST.md`.
- [ ] `ctest` green; `scripts/lint.sh` clean for touched C++ files.

## Do NOT

No depth or surface changes in this ticket. No JavaScript geometry reconstruction. Do not render a geometry-expected thalweg with the same visual authority as a measured/source-supported axis. Do not collapse weak/uncertain evidence into “present”.
