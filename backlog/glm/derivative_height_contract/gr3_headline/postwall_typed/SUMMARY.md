# Post-#192 typed-wall validation on TYPED inputs — the authoritative rerun

Branch at post-#192 master `d3418b7`. Unlike `../postwall/` (legacy-input backward-compatibility check),
this directory runs the exact GR3 controls on charts regenerated from the raw `.000` cells with the current
typed `tools/enc_to_chart.py` — the only inputs that actually exercise #192 typed-wall ingest. Conversion
environment: venv with pyogrio 0.13.0 + geopandas (not in repo; the command is
`OGR_S57_OPTIONS="SPLIT_MULTIPOINT=ON,ADD_SOUNDG_DEPTH=ON" python3 tools/enc_to_chart.py <.000> <out.chart>`).

## Typed-input verification

`data-local/crossband_typed/` (gitignored data, regenerable):

| chart | WALL records | types |
|---|---:|---|
| GR3CFQQK (pipeline input) | 366 | 366 x `COASTLINE 0`, **zero SLCONS quays** |
| GR5QQK01 (truth, scoring only) | 145 | 140 x `COASTLINE 0` + 5 x `QUAY 3` |

The typed conversion proves the GR3 coarse chart has no quay walls at all: every wall is a coastline whose
correct typed depth is datum 0 — the same value the pre-wall evidence forced through the stub protocol.
Conversion is injective (`collapsed=0`, 71564 distinct source vertices), so geometry matches the legacy
conversion, which already used the native-int transfer.

## Exact GR3 controls on typed inputs — byte-identical to the accepted evidence

| row | RMSE m | 3.9–4.45 km deficit recovery | at max-truth sample | PROFILE rows vs pre-wall accepted |
|---|---:|---:|---|---|
| canonical final | 4.2372 | 47.9% (n=14, remaining 5.939 of 11.409) | 20.00 / 29.11 / 34.20 | **byte-identical** |
| canonical resolution-only | 4.6790 | 20.7% (remaining 9.050) | 20.00 / 23.82 / 34.20 | **byte-identical** |
| dense tension reference | 4.0933 | 40.0% (remaining 6.844) | 20.00 / 25.53 / 34.20 | **byte-identical** |

Causal ordering unchanged: strip allocation + tension solve (47.9%) > dense tension (40.0%) > resolution-only
topology (20.7%). The causal figure `../budget_ablation/GR3CFQQK_causal_separation.png` still represents the
current evidence and is not regenerated. Truth depths are byte-identical although GR5QQK01 carries 5 typed
quays at dry height 3: the profile corridor does not intersect their influence — and quays only ever raised
the old zero stub to a correct positive dry height, never the reverse.

Audit lines on typed input (identical census to legacy run):

```
canonical-final: inserted 4096: coarse-topo 4061, hormann-topo 31, pocket-topo 4, tension-heights nonP1
  4077/4096, coplanar-p1 19, closedct 1/4, clamps 43/1, wall-nodes 16000,
  height-src dean 4061/coarse-p1 0/hormann 31/closed-pocket 4
tension:         free 31840, pcg 250, evidence nonP1 31556/31840, coplanar-p1 284, closedct 1/1,
  clamps 335/9, wall-nodes 16000
```

## What the post-wall audit proves

Pre-wall `wall zero-datum 15535/15535` counted nodes stuck on the forced zero placeholder of the leaky
stub-depth protocol — a symptom that the protocol, not correctness, was being measured. Post-#192 input
assembly owns wall depth at ingest (`src/cdt_input.cpp addWalls`: typed coastline → 0, typed quay → source
dry height, shared vertices take the highest dry side deterministically). There is no placeholder population
left to count, so the audit carries only the `wall-nodes` census. Zero on a coastline node is now the correct
typed value by construction. The census delta (15535 → 16000) is accounting — ingest now flags wall vertices
consistently at shared nodes — not geometry, as the byte-identical profiles confirm.

## Relationship to the legacy-input rerun

`../postwall/` reran the same controls on the legacy untyped charts (new reader interprets legacy `WALL <n>`
as coastline-at-0). Those rows are also byte-identical, which closes the backward-compatibility question but
says nothing about typed ingest by itself; the typed-input rows in this directory are the authoritative
post-wall evidence. The resolution-only control on legacy input showed product-depth differences only in the
5th–6th decimal (max ~7e-5 m, fp noise from input-assembly reordering); on typed input even that noise is
absent — rows are byte-identical.

## Validation on this head

- Debug `ctest --output-on-failure`: 2/2 suites passed (leadline_tests 256.8 s), 0 failures.
- Synthetic blind-pit probe unaffected by typed walls (analytic fixture, no ENC walls): metrics
  byte-identical, canonical shelf 0/31 recovery 0.368.
- No broad corpus rerun: #170 owns it.
