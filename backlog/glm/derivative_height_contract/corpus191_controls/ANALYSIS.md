backlog/glm/derivative_height_contract/corpus191_controls/ANALYSIS.md
1.py` from `corpus191_controls`. The authoritative full tables are the frozen summarizer outputs `summary_tune.md`, `summary_holdout.md`, and `summary_full.md` in the same directory.

Cells complete: 102/102; failed sentinel files: 0.

## Frozen split and independence labels

GR3CFQQK is a development/tuning chart. Both `GR3CFQQK__GR5QQK01` (tune) and `GR3CFQQK__GR5QQK08` (in the frozen holdout file) are development-overlap evidence, not independent holdout proof. The same caveat applies less strongly to alternate fine cells of the other tuned regions; only NO3B1208 and JP44MONC are region-separated in this local corpus. JP44MONC contributes no sounding-guard evidence because overlap is empty.

| pair | label |
|---|---|
| JP34NC8G__JP54NC8H | development/tune |
| GR3CFQQK__GR5QQK01 | development/tune |
| GR4APP12__GR5V6K02 | development/tune |
| AU439145__AU5CPT01 | development/tune |
| US3EC08M__US5BALAD | development/tune |
| NO3B1208__NO5D1211 | frozen-holdout file, region-separated |
| NO3B1208__NO5D1311 | frozen-holdout file, region-separated |
| NO3B1208__NO5E1209 | frozen-holdout file, region-separated |
| JP44MONC__JP54MONC | frozen-holdout file, region-separated |
| JP44MONC__JP54MOND | frozen-holdout file, region-separated |
| JP34NC8G__JP54NC8J | frozen-holdout file, tuned-region overlap |
| GR3CFQQK__GR5QQK08 | frozen-holdout file, GR3 development overlap |
| GR4APP12__GR5V6K03 | frozen-holdout file, tuned-region overlap |
| AU439145__AU5HAS01 | frozen-holdout file, tuned-region overlap |
| AU439145__AU5HIN01 | frozen-holdout file, tuned-region overlap |
| US3EC08M__US5BALAE | frozen-holdout file, tuned-region overlap |
| US3EC08M__US5BALAF | frozen-holdout file, tuned-region overlap |

## Shape ratio to naive, tune coarse charts

| chart | canonicalres | canonicaltopores | canonicaltopo | canonical | tension |
|---|---:|---:|---:|---:|---:|
| JP34NC8G | 1.0049 | 0.9849 | 0.9958 | 0.9832 | 0.8971 |
| GR3CFQQK | 1.0026 | 1.0085 | 1.0242 | 1.0142 | 0.9857 |
| GR4APP12 | 0.8301 | 0.9455 | 0.9256 | 0.8663 | 0.7112 |
| AU439145 | 1.0203 | 1.0138 | 1.0095 | 1.0105 | 1.0616 |
| US3EC08M | 0.9708 | 0.9647 | 0.9709 | 0.9399 | 0.9630 |

## Shape ratio to naive, frozen-holdout-file coarse charts

| chart | canonicalres | canonicaltopores | canonicaltopo | canonical | tension |
|---|---:|---:|---:|---:|---:|
| NO3B1208 | 0.9860 | 0.9888 | 1.0221 | 0.9776 | 0.9717 |
| JP44MONC | 0.9216 | 0.9745 | 0.9868 | 0.9325 | 1.0420 |
| JP34NC8G | 1.0049 | 0.9849 | 0.9958 | 0.9832 | 0.8971 |
| GR3CFQQK | 1.0026 | 1.0085 | 1.0242 | 1.0142 | 0.9857 |
| GR4APP12 | 0.8301 | 0.9455 | 0.9256 | 0.8663 | 0.7112 |
| AU439145 | 1.0203 | 1.0138 | 1.0095 | 1.0105 | 1.0616 |
| US3EC08M | 0.9708 | 0.9647 | 0.9709 | 0.9399 | 0.9630 |

## Depth-guard ratio to naive, frozen holdout file (tripwire only)

| pair | label | canonicalres | canonicaltopores | canonicaltopo | canonical | tension |
|---|---:|---:|---:|---:|---:|---:|
| NO3B1208__NO5D1211 | frozen-holdout file, region-separated | 1.0001 | 1.0000 | 1.0000 | 1.0000 | 0.9966 |
| NO3B1208__NO5D1311 | frozen-holdout file, region-separated | 1.0198 | 1.0104 | 1.0000 | 1.0000 | 0.9896 |
| NO3B1208__NO5E1209 | frozen-holdout file, region-separated | 0.9979 | 0.9971 | 0.9995 | 0.9982 | 0.9734 |
| JP44MONC__JP54MONC | frozen-holdout file, region-separated | - | - | - | - | - |
| JP44MONC__JP54MOND | frozen-holdout file, region-separated | - | - | - | - | - |
| JP34NC8G__JP54NC8J | frozen-holdout file, tuned-region overlap | 0.9954 | 1.0020 | 1.0002 | 1.0002 | 0.9740 |
| GR3CFQQK__GR5QQK08 | frozen-holdout file, GR3 development overlap | 0.9289 | 0.9783 | 0.9796 | 0.9527 | 0.8975 |
| GR4APP12__GR5V6K03 | frozen-holdout file, tuned-region overlap | 0.9729 | 0.9933 | 0.9835 | 0.9780 | 0.9056 |
| AU439145__AU5HAS01 | frozen-holdout file, tuned-region overlap | 0.9685 | 0.9623 | 0.9384 | 0.9397 | 0.9904 |
| AU439145__AU5HIN01 | frozen-holdout file, tuned-region overlap | 0.9929 | 1.0060 | 1.0000 | 0.9978 | 0.9946 |
| US3EC08M__US5BALAE | frozen-holdout file, tuned-region overlap | 0.9871 | 1.0554 | 1.1039 | 0.9862 | 0.9832 |
| US3EC08M__US5BALAF | frozen-holdout file, tuned-region overlap | 1.0007 | 0.9993 | 0.9985 | 0.9985 | 1.0022 |

## Worst final-canonical holdout guard ratios

| rank | pair | ratio | plot rows |
|---:|---|---:|---|
| 1 | JP34NC8G__JP54NC8J | 1.0002 | `corpus191_controls/JP34NC8G__JP54NC8J.canonical.plot.gz` |
| 2 | NO3B1208__NO5D1311 | 1.0000 | `corpus191_controls/NO3B1208__NO5D1311.canonical.plot.gz` |
| 3 | NO3B1208__NO5D1211 | 1.0000 | `corpus191_controls/NO3B1208__NO5D1211.canonical.plot.gz` |
| 4 | US3EC08M__US5BALAF | 0.9985 | `corpus191_controls/US3EC08M__US5BALAF.canonical.plot.gz` |
| 5 | NO3B1208__NO5E1209 | 0.9982 | `corpus191_controls/NO3B1208__NO5E1209.canonical.plot.gz` |

## Cost across completed cells

Wall seconds are whole bench processes; RSS is peak MiB.

| variant | max wall s | mean wall s | max peak RSS MiB |
|---|---:|---:|---:|
| naive | 37.22 | 9.47 | 353.04 |
| canonicalres | 154.97 | 50.07 | 559.23 |
| canonicaltopores | 142.85 | 36.67 | 535.21 |
| canonicaltopo | 120.29 | 38.16 | 536.34 |
| canonical | 176.90 | 56.27 | 562.21 |
| tension | 121.48 | 47.21 | 531.96 |

## Height-clamp audit totals across completed cells

These are clamp applications reported by the surface audit, not invariant violations. Originals immutability/exactness is enforced by the unit/regression tests; the bench does not treat clamp use itself as a violation.

| variant | bracket clamps | DEPARE clamps |
|---|---:|---:|
| canonicalres | 7729 | 2 |
| canonicaltopores | 0 | 0 |
| canonicaltopo | 0 | 0 |
| canonical | 2218 | 2 |
| tension | 18681 | 2304 |
