# GR3 canonical budget ablation

Fixed analysis window: exact headline profile `s=3.9–4.45 km`, validation only. Mean naive deficit there is 11.409 m.

| surface / budget | runtime wall s | profile RMSE m | deficit recovery | detail |
|---|---:|---:|---:|---|
| canonical / 1024 | 24.29 | 5.0760 | 0.018 | inserted 1024: coarse 957, ears 56, pockets 11; clamps 102/1 |
| canonical / 4096 | 21.08 | 4.6790 | 0.207 | inserted 4096: coarse 4029, ears 56, pockets 11; clamps 218/1 |
| canonical / 8192 | 25.00 | 4.6671 | 0.207 | inserted 8192: coarse 8125, ears 56, pockets 11; clamps 396/1 |
| canonicalp1 / 8192 | 21.52 | 5.1063 | -0.0002 | same topology, coplanar/P1 heights |

Causal separation: topology budget is a real limiting factor (1.8%→20.7% from 1024 to 4096), but not sufficient (no meaningful improvement 4096→8192); height evidence is necessary because the same 8192 topology with P1 heights recovers nothing. The remaining gap to tension (40.0% on this profile) is therefore allocation/candidate placement or a missing evidence-bearing-depression mechanism, not budget size alone. Spatial allocation instrumentation is still missing and remains the next required measurement.
