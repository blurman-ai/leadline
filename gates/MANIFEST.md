# Gate manifest — visual acceptance trail

This is the committed provenance trail for the gitignored gate PNGs. The images themselves are
published as the GitHub release asset
[`leadline-gate-images-2026-12-08.tar.gz`](https://github.com/blurman-ai/leadline/releases/tag/gate-images-2026-12-08).
Regenerate one row with `scripts/regen_gates.sh <ticket>` or everything with:

```sh
scripts/regen_gates.sh all
```

**Provenance caveat.** The June 2026 PNGs were local-only files and were never recoverable from git
(the June commit messages sometimes say the PNGs were committed, but those commits contain no PNGs).
The hashes below therefore identify the canonical regenerated artifact set of 2026-12-08, not the lost
original bytes. Acceptance metadata comes from the completed tickets, their commit messages, and the
recorded author verdicts. PNG bytes are byte-reproducible in the same toolchain; across plotting-library
versions the requirement is visual identity, not byte identity.

## Accepted stage gates

| Stage / ticket | File | sha256 of release artifact | Acceptance commit | Exact regeneration command | Date | Author verdict |
|---|---|---|---|---|---|---|
| Stage 1 / #010 | `gates/stage1_sparse_over_truth.png` | `5c1e6b716ee02fca76a66e6dca07b21dad77085b68b02e120adc3546deb64b3b` | `44aff16` | `scripts/regen_gates.sh 010` | 2026-06-19 | M1 achieved: plausible sparse chart over the hidden-truth hillshade; Stage 2 may start. |
| Stage 1 real / #013 | `gates/stage1_real_sparse_over_truth.png` | `60a854b9ae1c5351ff711a3af026000fc190b7db119dbdb1d1e21ad196d64e3d` | `9a470d4` | `scripts/regen_gates.sh 013` | 2026-06-19 | M2 achieved: real EMODnet trench and slope remain readable under the extracted sparse chart. |
| Stage 2 / #018 | `gates/stage2_cdt_analytic.png` | `c7e25f1e349a9a32bb13acc3cf5f882321f562ffdbdda437cd68de8b37500af9` | `abface8` | `scripts/regen_gates.sh 018-analytic` | 2026-06-20 | Accepted: chart contours are mesh edges; the wall is a continuous break-edge barrier with no leak. |
| Stage 2 real / #018 | `gates/stage2_cdt_enc_us5ny1cm.png` | `6c7d9b8746ad44db4a7046c06b1bb91a45912be4b003135721861c952974c933` | `abface8` | `scripts/regen_gates.sh 018-enc` | 2026-06-20 | Accepted with #018 as the real-ENC companion gate: the committed US5NY1CM fixture triangulates with every chart constraint as a mesh edge. |
| Stage 3 / #022 | `gates/stage3_naive_isobaths.png` | `e5f8f33a5d0667a431009bcec1a73b61829e8d88d1dd18010f7589cac204d196` | `342653b` | `scripts/regen_gates.sh 022` | 2026-06-20 | Accepted: naive isobaths are visibly angular/terraced against smooth truth, with no wall bullseye; Stage 4 may start. |

## Historical Stage-4 headline artifact — not a closed-stage gate

Stage 4 is still open (`STATUS.md`: the headline was reformulated). This row is included because the
ticket scope names the Stage-4 headline artifact and #172 will replace it with the closure headline.
It is **not** evidence that Stage 4 was accepted.

| Stage / ticket | File | sha256 of release artifact | Source commit | Exact regeneration command | Date | Author verdict / current status |
|---|---|---|---|---|---|---|
| Stage 4 headline / #033 | `gates/headline_analytic.png` | `2e70ce7e16e23e94f553fc42a5e5cc7e5d61a3dc561ef384e8b608ca0da63b60` | `ba3d675` | `scripts/regen_gates.sh 033` | 2026-06-23 | Then: channel +24.96%, bank +43.45%, global +1.65%. Now: superseded; current regeneration is globally negative (−8.54%), so this is a historical/diagnostic artifact and #172 owns the new closure gate. |

`backlog/completed/033_stage4_gate_geomorph_vs_truth.md` quotes `c840090`, but that commit is not in
`master` ancestry; `ba3d675` is the visible `master` commit that introduced the headline measurement.

## Expanded commands

The table's command column is the canonical entrypoint. These are the commands that entrypoint runs
after the Debug build (`cmake --build build/debug -- -j4`); `<rasterio-python>` is the selected Python
with `rasterio` (system Python or the local `data/gate_trail/venv-rasterio`).

```sh
# 010 — Stage 1 analytic
./build/debug/leadline stage1 data/gate_trail/stage1
python3 tools/render_stage1.py data/gate_trail/stage1/truth.grid \
  data/gate_trail/stage1/sparse.chart gates/stage1_sparse_over_truth.png

# 013 — Stage 1 real EMODnet
curl -L --fail --retry 2 -sS -o data/gate_trail/downloads/emodnet_norwegian_trench.tif \
  'https://ows.emodnet-bathymetry.eu/wcs?service=WCS&version=2.0.1&request=GetCoverage&coverageId=emodnet__mean&subset=Lat(58.0,58.35)&subset=Long(4.0,4.45)&format=image/tiff'
<rasterio-python> tools/ingest_dtm.py data/gate_trail/downloads/emodnet_norwegian_trench.tif \
  data/gate_trail/stage1_real/truth.grid
./build/debug/leadline stage1-grid data/gate_trail/stage1_real/truth.grid \
  data/gate_trail/stage1_real/sparse.chart
python3 tools/render_stage1.py data/gate_trail/stage1_real/truth.grid \
  data/gate_trail/stage1_real/sparse.chart gates/stage1_real_sparse_over_truth.png \
  'Stage 1 — real EMODnet sparse chart over truth hillshade' \
  'EMODnet Bathymetry Consortium data (Norwegian Trench), advisory illustration — not for navigation.'

# 018 — Stage 2 analytic
./build/debug/leadline stage1 data/gate_trail/stage1
./build/debug/leadline cdt data/gate_trail/stage1/sparse.chart data/gate_trail/stage1/analytic.tin
python3 tools/render_tin.py data/gate_trail/stage1/analytic.tin gates/stage2_cdt_analytic.png \
  'Stage 2 — analytic CDT with chart constraints and wall'

# 018 — Stage 2 real ENC fixture
./build/debug/leadline cdt tests/fixtures/real/enc_us5ny1cm_sub.chart \
  data/gate_trail/stage2/enc_us5ny1cm.tin
python3 tools/render_tin.py data/gate_trail/stage2/enc_us5ny1cm.tin \
  gates/stage2_cdt_enc_us5ny1cm.png 'Stage 2 — US5NY1CM CDT with chart constraints'

# 022 — Stage 3 naive isobaths
./build/debug/leadline stage1 data/gate_trail/stage1
./build/debug/leadline cdt data/gate_trail/stage1/sparse.chart data/gate_trail/stage1/analytic.tin
./build/debug/leadline densify data/gate_trail/stage1/sparse.chart \
  data/gate_trail/stage1/analytic.iso 1.0 --surface naive --uniform
python3 tools/render_stage3.py data/gate_trail/stage1/sparse.chart \
  data/gate_trail/stage1/analytic.iso data/gate_trail/stage1/truth.grid \
  data/gate_trail/stage1/analytic.tin gates/stage3_naive_isobaths.png

# 033 — historical Stage 4 headline artifact
./build/debug/headline_gate > data/gate_trail/stage4/headline_analytic.txt \
  2> data/gate_trail/stage4/headline_analytic.stderr
python3 tools/plot_headline.py data/gate_trail/stage4/headline_analytic.txt gates/headline_analytic.png
```

## Inputs and determinism notes

- Analytic rows are offline: `leadline stage1` deterministically writes `truth.grid` and
  `sparse.chart` under `data/gate_trail/stage1/`.
- The real Stage-1 row downloads EMODnet WCS `emodnet__mean`, bbox
  `Lat(58.0,58.35) Long(4.0,4.45)` (Norwegian Trench). The 2026-12-08 downloaded GeoTIFF has sha256
  `1864b45f5b563ca10125dbb86fd5111a9c53d206ac5947da5072bcd5e6152f09`; the script warns if the upstream
  coverage changes. EMODnet Bathymetry Consortium attribution is required and is shown on the image.
- The real Stage-2 row intentionally uses the committed fixture `tests/fixtures/real/enc_us5ny1cm_sub.chart`
  (sha256 `15d6f0d54b0c5ec332a76651fe8d37ebc1ba938ca8ef4663022e5206d8f1bf6d`). This is not a fallback:
  the #018 commit recorded 97 constrained edges, exactly the fixture's CDT constraint count.
- `scripts/regen_gates.sh` builds Debug with at most four Ninja jobs by default. Override with
  `BUILD_DIR`, `BUILD_TYPE`, `JOBS`, or `PYTHON` when needed.
- The EMODnet conversion needs `rasterio`. If the selected Python does not have it, the script creates
  the ignored local virtualenv `data/gate_trail/venv-rasterio`; it never installs packages globally.

## Stage-4 closure headline (#172) — ACCEPTED 2026-12-14

This row is the Stage-4 closure figure required by BRIEF §6: four panels per scene (source chart,
naive P1 isobaths, product isobaths with confidence hatching, truth isobaths) with one cross-section
strip under each panel, on one synthetic-from-DTM scene (trench_80) and two real ENC crossband pairs.
**Accepted 2026-12-14**: the author closed the ticket on the validator record (smoothness by the #198/#199
measurer, structure invariants, confidence-vs-data-density census, depth against held-out truth), so Stage 4
is closed and `headline_analytic.png` stays a historical diagnostic artifact.

| Stage / ticket | File | sha256 of artifact | Source commit | Exact regeneration command | Date | Author verdict / current status |
|---|---|---|---|---|---|---|
| Stage 4 closure / #172 | `gates/stage4_headline.png` | `e88eb3ff013f934cd8c78fc8582e0cc0f0942106b7f1fbd80e9a934a13254db8` | `1fc4cce` | see "172 — Stage-4 closure headline" in Expanded commands | 2026-12-14 | **ACCEPTED (author, 2026-12-14)** on the validator record. **Regenerated 2026-12-14 on the promoted product default `tension` (#159 defaults)** after #170's post-#196 hold-out gate (shape geomean 0.9207 CI [0.8347, 0.9876], guard geomean 0.9643, guard worst 1.0022, rule=MET; author promotion recorded in DECISIONS 2026-12-14). The registry default was flipped in `f46ad9e`; rows were exported at `1fc4cce`. Inputs are the fresh typed corpus `data-local/crossband_typed_194` (regenerated by #196 with the #194 `CATSLC 4` linear-pier filter, 0 crossing constraint pairs on all 7 coarse charts); no converter rerun was needed for this figure. Caption quotes the promoting gate numbers; legend and panel title read the surface name from the rows. Re-rendered once more after fixing a plot-parser defect found while preparing review zooms: `PLAN SND` rows carry 6 fields and were dropped by the 7-field segment filter, so the source panel had no soundings and the display crop fell back to the window centre instead of the median exported sounding. Earlier history, kept for the record: the 2026-12-08/09 renders used the then-default `canonical` on `data-local/crossband_typed`; typed-wall ingest did not measurably move the product surface on those scenes (GR4APP12 rows byte-identical, GR3CFQQK truth planimetry only). |
| Stage 4 closure / #172 | `gates/stage4_headline_diag.png` | `4a1ea64ea463ad58813777affbb6fac61926962448753cd80a05b45e14654a97` | `1fc4cce` | same three commands plus `--diag-out` (see "172 — Stage-4 closure headline") | 2026-12-14 | Supporting diagnostic, not a gate, shipped with the accepted row. naive−truth, product−truth and the confidence field over the identical windows; the numbers behind it are the `STATS` audit lines in the rows. |


### 172 — Stage-4 closure headline (expanded commands)

`scripts/regen_gates.sh` does not own this row yet (the script is outside #172's Touches); the exact
commands are:

```sh
cmake -B build/release -S . -G Ninja -DCMAKE_BUILD_TYPE=Release -DLEADLINE_BUILD_LABS=ON
cmake --build build/release --target headline_stage4 -- -j4   # rows are identical to the Debug build, only wall time differs
W=data-local/stage4_closure_172   # scratch rows directory (gitignored)
mkdir -p "$W"
T=/home/localadm/projects/leadline/data-local/crossband_typed_194   # #196 typed corpus (gitignored, outside the repo)
./build/release/headline_stage4 --chart data/enc/crossband/trench_80.chart --truth-grid tests/fixtures/real/trench_80.grid \
  --out $W/trench_80.rows --label trench_80 --surface tension --interval 1 --max-depth 300
./build/release/headline_stage4 --chart $T/GR3CFQQK.chart --truth-chart $T/GR5QQK01.chart \
  --out $W/GR3CFQQK.rows --label GR3CFQQK --surface tension
./build/release/headline_stage4 --chart $T/GR4APP12.chart --truth-chart $T/GR5V6K02.chart \
  --out $W/GR4APP12.rows --label GR4APP12 --surface tension
python3 tools/plot_headline_stage4.py \
  --case trench_80=$W/trench_80.rows --case GR3CFQQK=$W/GR3CFQQK.rows \
  --case GR4APP12=$W/GR4APP12.rows \
  --crop-m 0,4000,3500 --level-step 1,3,3 \
  --out gates/stage4_headline.png --diag-out gates/stage4_headline_diag.png
```

The rows also carry the self-audit grid the diagnostics are drawn from (`GRID` lines) and the audit
`STATS`: invariants, charted-contour/wall crossings, the slope-ratio censuses, the error split by
confidence and the sounding-density/confidence census.

`--surface tension` is written out on every line even though it is now the default: the figure must
not silently change if the default is promoted again. Row export is deterministic for fixed input
charts and parameters (the rows carry the params hash and git describe in their META line); the same
three exports rendered twice gave the same PNG sha256 above.

Determinism notes: row export is deterministic for fixed input charts and parameters (the rows carry
the params hash and git describe in their META line). After #193/#191 the real-scene export tail is
seconds-to-minutes rather than the pre-fix tens of CPU-minutes; exact wall time remains machine-dependent.
The final crop/level-step display constants are recorded here once the author accepts a layout; they are
drawing-only choices over the exported rows.

## Stage-5 three-mode routing gate (#242) — PENDING author review

The Stage-5b headline: one synthetic 10–20 m channel scene and one real ENC fixture, each routed in
all three appraisal modes (`raw` DEPARE bound / `naive` P1 / `advisory` product surface with confidence).
The exports are deterministic; the PNG bytes depend on the plotting library, so the requirement is
visual identity. `scripts/regen_gates.sh` does not own these rows yet (#244).

| Stage / ticket | File | sha256 of artifact | Source commit | Exact regeneration command | Date | Author verdict / current status |
|---|---|---|---|---|---|---|
| Stage 5b / #242 | `gates/stage5_three_modes_synth.png` | pending | pending | see "242 — three-mode routing" | 2026-12-21 | **PENDING author review.** RawChart blocks on the DEPARE band; naive and advisory route the 15 m channel. |
| Stage 5b / #242 | `gates/stage5_three_modes.png` | pending | pending | see "242 — three-mode routing" | 2026-12-21 | **PENDING author review.** On the real ENC fixture only the advisory surface routes; channel axes and low-confidence hatching are drawn. |

### 242 — three-mode routing (expanded commands)

```sh
# synthetic 10-20 m channel scene
./build/debug/leadline route tests/fixtures/synthetic/route_channel.chart data/gate_trail/stage5_synth \
  --from 100 500 --to 900 500
python3 tools/plot_routing.py --route-dir data/gate_trail/stage5_synth \
  --chart tests/fixtures/synthetic/route_channel.chart --out gates/stage5_three_modes_synth.png

# real ENC fixture
./build/debug/leadline route tests/fixtures/real/enc_us5ny1cm_sub.chart data/gate_trail/stage5_real \
  --from 3900.7 7168.6 --to 4472.3 7736.0
python3 tools/plot_routing.py --route-dir data/gate_trail/stage5_real \
  --chart tests/fixtures/real/enc_us5ny1cm_sub.chart --out gates/stage5_three_modes.png
```

## Tidal window gate (#309) — accepted

| Stage / ticket | File | sha256 of artifact | Date | Author verdict / current status |
|---|---|---|---|---|
| Stage 5 / #309 | `gates/309_tide_window.png` | `b2d1ca512ddb0330266c86c83d9c64d32d150e87fb432717fdd6e52a2f285a01` | 2026-12-29 | Accepted by the author 2026-12-29, as the place of the tide scene of #259. Cooper River: the chart band has no route at high water; the surface has none at datum and one, in Caution, at +1.36 m. Confidence and the tide curve beside it. |

Commands: `backlog/completed/309_tide_window_appraisal.md`.
