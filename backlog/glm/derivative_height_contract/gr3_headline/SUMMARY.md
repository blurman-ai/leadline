# GR3CFQQK exact headline comparison after closed-pocket bootstrap

Commands: the binding #193 command form, once with `--surface canonical` and once with `--surface tension`; both include source, naive, product, truth and one profile. Rows and figure are in this directory.

| surface | wall/user CPU s | product nodes/segments | product detail | profile RMSE m | 3.9–4.45 km deficit recovery |
|---|---:|---:|---|---:|---:|
| canonical | 24.29/23.98 | 71189/16449 | `inserted 1024: coarse-topo 957, hormann-topo 56, pocket-topo 11, tension-heights nonP1 1010/1024, coplanar-p1 14, closedct 2/11, clamps 102/1, wall zero-datum 15535/15535` | 5.0760 | 0.018 (n=14, mean remaining 11.207 m of mean naive deficit 11.409 m) |
| tension | 24.88/24.67 | 102005/17623 | `free 31840, pcg 250, evidence nonP1 31556/31840, coplanar-p1 284, closedct 1/1, clamps 335/9, wall zero-datum 15535/15535` | 4.0933 | 0.400 (n=14, mean remaining 6.844 m of mean naive deficit 11.409 m) |

Naive profile RMSE on the same rows: 5.1344 m. Canonical product RMSE is only marginally better (5.0760 m); tension is better on this single profile (4.0933 m) but this is not promotion evidence.

Interpretation: in the deep-truth window the mean naive deficit is 11.409 m. Canonical reduces only 0.018 of that deficit; at the maximum-truth sample (s=4078.6 m, truth 34.198 m) canonical is 20.761 m versus naive 20.000 m, while tension is 25.533 m. The broad GR3 depression therefore remains essentially unshaped in canonical. This agrees with the ring diagnostic: that feature is evidence-bearing/broad rather than a blind single-rung closed pocket, so the bootstrap correctly does not treat it as the synthetic blind-pit case.

Figure: `GR3CFQQK_headline.png`. The plotting script labels the blue product series generically as “product (canonical)” in the shared legend; row labels and META surface fields distinguish the canonical and tension cases.
