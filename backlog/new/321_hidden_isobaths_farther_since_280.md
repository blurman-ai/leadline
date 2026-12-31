# 321 — Two hidden isobaths are rebuilt worse than at #280

- Stage: 4
- Module: INTERPOLATE
- Complexity: medium
- Filed: 2027-01-01
- Relates: #161, #280, #288, #316

## What is wrong

The hold-out gate #161 against the plain TIN was MET at #280 (shape 0.918) and is not at the master before #314 (0.923, interval to 1.016). Rebuilt
hidden isobath to the true one, #280 -> before #314, m:

| coarse chart | #280 | before #314 | |
|---|---:|---:|---|
| GR3CFQQK | 127.8 | 146.8 | 15 % worse |
| AU439145 | 149.1 | 159.8 | 7 % worse |
| US3EC08M | 193.2 | 198.5 | 3 % worse |
| JP34NC8G | 351.2 | 355.2 | 1 % worse |
| GR4APP12 | 99.4 | 100.3 | 1 % worse |
| NO3B1208 | 59.6 | 55.4 | 7 % better |
| JP44MONC | 118.8 | 112.3 | 5 % better |

The plain TIN moved too (GR3CFQQK 130.1 -> 131.3, US3EC08M 203.2 -> 214.4), so part of it lies in the bench or the chart input. The rebuilt lines turn less
than then. Neither #314 nor #316 is the cause.

## To do

- [ ] Find the change between #280 and #314 that moved GR3CFQQK (one cell, some minutes a build), and the place on the map.
- [ ] Repair the cause, or write down why the rebuilt line is right to lie there.
