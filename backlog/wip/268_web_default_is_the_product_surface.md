# 268 — The web client and the gateway start with the product surface

- Stage: 4
- Module: web client / gateway / service
- Complexity: quick_win
- Filed: 2026-12-25 (found while checking #257 in a browser)
- Started: 2026-12-25
- Relates: #257, #258 (channel bed), #245 (service parity), #247 (time budget)

## Why

`leadline densify` writes the `tension` surface. The web client and the gateway asked for `canonical` when nobody chose a method, so the browser showed none of the
work on the product surface: no channel bed (#258), no closed bays of the last months. Done means on by default in the product, and the browser is part of it.

## Work

1. `tension` when no method is named: client, gateway, worker. The other methods stay in the list. A link that names its method keeps it.
2. The service has to give the same depths and isobaths as `leadline densify` with the same parameters, on charts with channels too.
3. Response time before and after.

## Result (2026-12-25, awaiting review)

- Client (`web/client/src/methods.ts`) and gateway start with `tension`. The worker took the product default already. Old links with `method=canonical` open as `canonical`.
- **Service and `/recompute` against `leadline densify` and `export`**, with the isobaths of #261 and #266, on AU5HIN01, AU5HAS01, US5BALAF, 8T62BD06, RU5NTL01, US5VA1WE and US5HPWCM: same nodes, depths equal
  within the rounding of the GLB (1e-6 m), the same isobath segments with ends equal within 5e-9 m (up to 5e-8 m where coordinates reach 30 km: the scene has 12 digits), the same `params_hash`.
- **`/recompute` of the old viewer had drifted** in two ways: isobaths with a step of 2 m of its own, and their ends cut to whole grid units (review). It now slices by the function of the product,
  `sliceBuiltSurface`, and keeps the fraction.
- **A solve with another parameter of the mesh** (`channelBeds`, `densityFactor` and the like) used the mesh of the session and reported the new `params_hash` (review). Now the surface is built anew. The list of these
  parameters stands once, in `tensionMeshKey`. A second prepare on a cached mesh lost its other parameters when the solve did not repeat them; it keeps them now. The gateway sends the parameters with
  both steps, so the browser met neither.
- Tests compare depths and the coordinates of every isobath: worker, `/recompute`, and the gateway without a method against the file `densify` writes. Each fails on a broken copy.
- **Time**, release build, prepare + solve + export of the service, without drawing in the browser; the machine was shared, so only the order of size counts:

| Chart | canonical | tension |
|---|---|---|
| GR3CFQQK, 5 km window offered in the client | 0.3-0.6 s | 0.2 s |
| GR4APP12, 5 km window offered in the client | 0.9-1.1 s | 0.3-0.5 s |
| US5NY1CM, offered in the client | 0.3 s | under 0.1 s |
| GR4APP12 whole | 23.5 s | 15.9 s |
| GR3CFQQK whole | 100 s | 27 s |

- **Open: the largest whole charts do not fit the 30 s limit of one worker step** (AU439145, NO3B1208). The client offers none of them today. The work is #247.
