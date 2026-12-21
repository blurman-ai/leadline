# Parameter flag audit (#239)

Inventory and disposition of every flag the product CLI exposed before #239. Generated on
2026-12-21 against `master` (`278931b`) from `leadline params --json`, the
`src/cli/densify.cpp` switch parser and `git grep` over `src/ tests/ tools/ scripts/ web/`.

## Result

- Before: **75 flags** = 67 `ParamSpec` rows + 8 ad-hoc `densify` switches.
- After: **31 flags** = 29 `ParamSpec` rows + `--surface` and `--uniform`.
- Dispositions: 6 product-parameter, 23 default-on, 46 delete (38 schema rows, 8 ad-hoc).
- `uiVisible` is emitted (`"ui"` in `leadline params --json`) only on the six densify product
  parameters: `interval`, `maxDepth`, `denseEdgeM`, `sparseEdgeM`, `maxStride`, `adaptive`.

The rule behind the purge: no opt-in flag has an active owner (`backlog/wip/` is empty), so every
experimental row is deleted from the product CLI and schema. The C++ struct fields stay: lab tools
and unit tests set them directly, and that is the documented `leadline_lab` path.

## Dispositions

- **product-parameter** — a genuine user-facing knob. The row stays and is `uiVisible`.
- **default-on** — part of the promoted `tension` default (#170). The row stays addressable as a
  lab override, `uiVisible = false`.
- **delete** — the CLI/schema row is removed. `DensifyParams`, `SchedulerParams`,
  `TensionSurfaceParams` and `C1Params` keep the field for direct C++ callers.

Callers column: files that read the struct field outside the schema (product / lab / tests) and
files that spell the CLI flag. Reproduce any cell with, for example,
`git grep -n '\.localRelaxQp\b' -- src tests tools`.

## Schema rows (67 before, 29 after)

| Flag | Default | Group | Introduced | Callers before change | Disposition | Verdict |
|---|---|---|---|---|---|---|
| `--densify-interval` (`interval`) | `1` | densify | project:082 | product 2 file(s); lab 1; tests 2; cli 0 | **product-parameter** | product knob (base depth step) |
| `--densify-max-depth` (`maxDepth`) | `50` | densify | project:082 | product 1 file(s); lab 1; tests 3; cli 0 | **product-parameter** | product knob (depth cap) |
| `--densify-dense-edge` (`denseEdgeM`) | `50` | densify | project:082 | product 1 file(s); lab 0; tests 0; cli 0 | **product-parameter** | product knob (density proxy) |
| `--densify-sparse-edge` (`sparseEdgeM`) | `500` | densify | project:082 | product 1 file(s); lab 0; tests 0; cli 0 | **product-parameter** | product knob (density proxy) |
| `--densify-max-stride` (`maxStride`) | `8` | densify | project:082 | product 1 file(s); lab 0; tests 0; cli 0 | **product-parameter** | product knob (thinning cap) |
| `--densify-adaptive` (`adaptive`) | `true` | densify | project:082 | product 3 file(s); lab 1; tests 1; cli 0 | **product-parameter** | product knob (adaptive slicing; `--uniform`) |
| `--curved-source-isobaths` (`curvedSourceIsobaths`) | `false` | densify | project:231 | product 2 file(s); lab 3; tests 0; cli 0 | **delete** | opt-in #231, parked (`future/`), not promoted |
| `--c1-exact-halo` (`c1ExactHaloDepth`) | `0` | densify | project:229 | product 2 file(s); lab 2; tests 0; cli 0 | **delete** | opt-in #229, parked (`future/`), not promoted |
| `--sched-budget` (`budget`) | `4096` | scheduler | project:153 | product 2 file(s); lab 4; tests 4; cli 0 | **default-on** | promoted default (#170); lab overrides it |
| `--sched-link` (`targetLinkFactor`) | `1` | scheduler | project:153 | product 2 file(s); lab 1; tests 1; cli 0 | **default-on** | promoted default (#170); lab overrides it |
| `--sched-width` (`targetWidthFactor`) | `0.1` | scheduler | project:153 | product 1 file(s); lab 1; tests 1; cli 0 | **default-on** | promoted default (#170); lab overrides it |
| `--sched-spacing-width` (`spacingWidthFactor`) | `0.15` | scheduler | project:153 | product 1 file(s); lab 1; tests 1; cli 0 | **default-on** | promoted default (#170); lab overrides it |
| `--sched-spacing-link` (`spacingLinkFactor`) | `0.4` | scheduler | project:153 | product 2 file(s); lab 0; tests 1; cli 0 | **default-on** | promoted default (#170) |
| `--sched-guard` (`soundingGuardTheta`) | `0.25` | scheduler | project:153 | product 1 file(s); lab 1; tests 0; cli 0 | **default-on** | promoted default (#170); lab overrides it |
| `--sched-local-scale` (`localSourceScale`) | `false` | scheduler | project:231 | product 1 file(s); lab 0; tests 0; cli 0 | **delete** | opt-in #231, parked (`future/`), not promoted |
| `--sched-ears-only` (`earsOnly`) | `false` | scheduler | project:153 | product 2 file(s); lab 1; tests 1; cli 0 | **delete** | ablation control (#153), never a product default |
| `--sched-coarse-only` (`coarseOnly`) | `false` | scheduler | project:153 | product 2 file(s); lab 1; tests 1; cli 0 | **delete** | ablation control (#153), never a product default |
| `--sched-profile` (`profileSpanning`) | `true` | scheduler | dean-1991 | product 1 file(s); lab 2; tests 2; cli 0 | **default-on** | promoted default (#170); lab overrides it |
| `--sched-profile-warp` (`profileWarp`) | `false` | scheduler | project:195 | product 1 file(s); lab 0; tests 1; cli 0 | **delete** | opt-in #195, not promoted |
| `--sched-profile-warp-radius` (`profileWarpRadiusFactor`) | `1` | scheduler | project:195 | product 1 file(s); lab 0; tests 0; cli 0 | **delete** | only meaningful with `profileWarp` (#195), not promoted |
| `--sched-local-relax` (`localRelax`) | `false` | scheduler | project:200 | product 3 file(s); lab 2; tests 2; cli 0 | **delete** | opt-in #200, not promoted |
| `--sched-local-relax-radius` (`localRelaxRadiusM`) | `250` | scheduler | project:200 | product 1 file(s); lab 0; tests 0; cli 0 | **delete** | only meaningful with `localRelax` (#200) |
| `--sched-local-relax-sweeps` (`localRelaxSweeps`) | `4` | scheduler | project:200 | product 1 file(s); lab 0; tests 0; cli 0 | **delete** | only meaningful with `localRelax` (#200) |
| `--sched-local-relax-tension` (`localRelaxTension`) | `0` | scheduler | project:203 | product 1 file(s); lab 0; tests 0; cli 0 | **delete** | opt-in #203, not promoted |
| `--sched-local-relax-biharmonic` (`localRelaxBiharmonic`) | `false` | scheduler | project:215 | product 1 file(s); lab 0; tests 0; cli 0 | **delete** | opt-in #215, not promoted |
| `--sched-local-relax-chart-bracket` (`localRelaxChartBracket`) | `false` | scheduler | project:215 | product 1 file(s); lab 1; tests 1; cli 0 | **delete** | opt-in #215, not promoted |
| `--sched-local-relax-qp` (`localRelaxQp`) | `false` | scheduler | project:216 | product 1 file(s); lab 1; tests 1; cli 0 | **delete** | opt-in #216, not promoted (#224 parked) |
| `--sched-post-loop-height` (`postLoopHeightSolve`) | `false` | scheduler | project:228 | product 1 file(s); lab 0; tests 1; cli 0 | **delete** | opt-in #228, parked (`future/`) |
| `--sched-need-gain` (`needGain`) | `0` | scheduler | project:204 | product 1 file(s); lab 0; tests 1; cli 0 | **delete** | #204 default 0 (defect-only order kept) |
| `--sched-placement-law` (`placementLaw`) | `0` | scheduler | project:228 | product 2 file(s); lab 0; tests 1; cli 0 | **delete** | opt-in #228, parked (`future/`) |
| `--sched-placement-angle` (`placementAngleDeg`) | `140` | scheduler | project:228 | product 1 file(s); lab 0; tests 0; cli 0 | **delete** | only meaningful with `placementLaw` (#228) |
| `--sched-placement-aspect` (`placementAspect`) | `4` | scheduler | project:228 | product 1 file(s); lab 0; tests 0; cli 0 | **delete** | only meaningful with `placementLaw` (#228) |
| `--sched-placement-grade` (`placementGrade`) | `0.5` | scheduler | project:228 | product 1 file(s); lab 0; tests 0; cli 0 | **delete** | only meaningful with `placementLaw` (#228) |
| `--sched-slope-weight` (`slopeWeight`) | `2` | scheduler | project:232 | product 2 file(s); lab 0; tests 2; cli 0 | **delete** | #232 lab sensitivity, parked (`future/`) |
| `--sched-slope-target-mode` (`slopeTargetMode`) | `0` | scheduler | project:232 | product 2 file(s); lab 0; tests 1; cli 0 | **delete** | #232 lab sensitivity, parked (`future/`) |
| `--sched-post-loop-odt-iters` (`postLoopOdtIters`) | `0` | scheduler | project:232 | product 1 file(s); lab 0; tests 1; cli 0 | **delete** | #232 lab move, parked (`future/`) |
| `--sched-correction-loop` (`correctionLoopMode`) | `0` | scheduler | project:232 | product 1 file(s); lab 0; tests 1; cli 0 | **delete** | #232 lab loop, parked (`future/`) |
| `--sched-slope-corridor-cap` (`slopeCorridorCap`) | `false` | scheduler | P1 | product 1 file(s); lab 0; tests 1; cli 0 | **delete** | opt-in #227, not promoted (consolidated in #235) |
| `--tension-power` (`depthPower`) | `1` | tension | P2 | product 1 file(s); lab 2; tests 1; cli 0 | **default-on** | promoted default (#170); lab overrides it |
| `--tension-adaptive-power` (`adaptiveDepthPower`) | `true` | tension | P10 | product 1 file(s); lab 2; tests 1; cli 0 | **default-on** | promoted default (#170); lab overrides it |
| `--tension-fc-normal` (`fcNormalWeight`) | `4` | tension | P1 | product 1 file(s); lab 2; tests 2; cli 0 | **default-on** | promoted default (#170); lab overrides it |
| `--tension-corridor-cap` (`normalCorridorCap`) | `false` | tension | P1 | product 0 file(s); lab 0; tests 1; cli 0 | **delete** | opt-in #227, not promoted (consolidated in #235) |
| `--tension-closed-contour` (`closedContourWeight`) | `4` | tension | project:191 | product 1 file(s); lab 0; tests 1; cli 0 | **default-on** | promoted default (#170) |
| `--tension-empty-pocket-flat` (`emptyPocketFlat`) | `false` | tension | P1 | product 1 file(s); lab 0; tests 1; cli 0 | **delete** | opt-in #227, not promoted (consolidated in #235) |
| `--tension-ref-originals` (`referenceFromOriginals`) | `false` | tension | project:195 | product 1 file(s); lab 0; tests 2; cli 0 | **delete** | opt-in #195, not promoted |
| `--tension-navier-contours` (`navierContours`) | `true` | tension | P1 | product 1 file(s); lab 2; tests 2; cli 0 | **default-on** | promoted default (#170); lab overrides it |
| `--tension-contour-kink-hinges` (`contourKinkHinges`) | `false` | tension | project:195 | product 1 file(s); lab 0; tests 1; cli 0 | **delete** | opt-in #195, not promoted |
| `--tension-contour-kink-ratio` (`contourHingeKinkRatio`) | `0.5` | tension | project:195 | product 1 file(s); lab 0; tests 0; cli 0 | **delete** | only meaningful with `contourKinkHinges` (#195) |
| `--tension-aniso` (`anisoGain`) | `1` | tension | P8 | product 1 file(s); lab 2; tests 1; cli 0 | **default-on** | promoted default (#170); lab overrides it |
| `--tension-curv-gain` (`planCurvGain`) | `-0.5` | tension | P3/P9 | product 0 file(s); lab 2; tests 1; cli 0 | **default-on** | promoted default (#170); lab overrides it |
| `--tension-scale` (`tensionScale`) | `2.5` | tension | smith-wessel-1990 | product 1 file(s); lab 2; tests 2; cli 0 | **default-on** | promoted default (#170); lab overrides it |
| `--tension-bank` (`bankWeight`) | `0` | tension | P5 | product 0 file(s); lab 2; tests 1; cli 0 | **delete** | opt-in P5, not promoted |
| `--tension-thalweg` (`thalwegWeight`) | `0` | tension | P6+P7 | product 1 file(s); lab 2; tests 1; cli 0 | **delete** | opt-in #238 guidance; measured negative (#238) |
| `--tension-density` (`densityFactor`) | `2` | tension | project:158 | product 3 file(s); lab 1; tests 1; cli 0 | **default-on** | promoted default (#170); lab overrides it |
| `--tension-min-spacing` (`minSpacingM`) | `50` | tension | project:158 | product 3 file(s); lab 1; tests 5; cli 0 | **default-on** | promoted default (#170); lab overrides it |
| `--tension-max-spacing` (`maxSpacingM`) | `350` | tension | project:158 | product 3 file(s); lab 0; tests 5; cli 0 | **default-on** | promoted default (#170) |
| `--tension-max-free` (`maxFreeNodes`) | `40000` | tension | project:158 | product 4 file(s); lab 1; tests 6; cli 0 | **default-on** | promoted default (#170); lab overrides it |
| `--tension-odt` (`odtIters`) | `3` | tension | project:158 | product 3 file(s); lab 1; tests 6; cli 0 | **default-on** | promoted default (#170); lab overrides it |
| `--tension-warm` (`harmonicWarmIters`) | `150` | tension | smith-wessel-1990 | product 1 file(s); lab 1; tests 6; cli 0 | **default-on** | promoted default (#170); lab overrides it |
| `--tension-pcg` (`pcgIters`) | `250` | tension | smith-wessel-1990 | product 1 file(s); lab 1; tests 7; cli 0 | **default-on** | promoted default (#170); lab overrides it |
| `--tension-depare-clamp` (`depareClamp`) | `true` | tension | iho-s57 | product 4 file(s); lab 3; tests 1; cli 0 | **default-on** | promoted default (#170) |
| `--tension-amle` (`amleIters`) | `0` | tension | oberman-2005 | product 1 file(s); lab 1; tests 1; cli 0 | **delete** | opt-in P12 diagnostic (Oberman 2005), not promoted |
| `--tension-thalweg-max-width` (`thalwegMaxCorridorM`) | `0` | tension | thibault-gold-2000 | product 0 file(s); lab 2; tests 0; cli 0 | **delete** | companion gate of `thalwegWeight` (#238) |
| `--tension-flat-sounding-tension` (`flatSoundingTension`) | `0` | tension | smith-wessel-1990 | product 1 file(s); lab 0; tests 1; cli 0 | **delete** | opt-in #204, not promoted |
| `--tension-scale-field` (`tensionScaleField`) | `false` | tension | project:213 | product 1 file(s); lab 0; tests 1; cli 0 | **delete** | opt-in #213, not promoted |
| `--tension-field-c` (`tensionFieldC`) | `0.07` | tension | project:213 | product 3 file(s); lab 0; tests 1; cli 0 | **delete** | only meaningful with `tensionScaleField` (#213) |
| `--tension-bracket-deviation` (`bracketDeviation`) | `false` | tension | fritsch-carlson-1980 | product 1 file(s); lab 0; tests 1; cli 0 | **delete** | opt-in #212, not promoted |

## Ad-hoc `densify` switches (8 before, 2 after)

| Switch | Effect | Introduced | Callers before change | Disposition | Verdict |
|---|---|---|---|---|---|
| `--surface <name>` | select a registered surface method | #161 | `src/cli/densify.cpp`, `product_registry.cpp`, `viewer_export.cpp`, `tests/viewer_json_test.cpp`, `tools/headline_stage4.cpp`, `isobath_curve_probe.cpp`, `surface_smoothness.h` | **product-parameter** | the product method selector |
| `--uniform` | `adaptive = false` | project:082 | `src/cli/densify.cpp`, `product_registry.cpp`, `scripts/regen_gates.sh`, `scripts/smoke_gate_commands.sh` | **product-parameter** | uniform slicing switch |
| `--naive` | alias for `--surface naive` | #161 (deprecated) | `src/cli/densify.cpp`, `scripts/regen_gates.sh`, `scripts/smoke_gate_commands.sh` | **delete** | deprecated alias; scripts now spell `--surface naive` |
| `--strip` | alias for `--surface strip` | #161 (deprecated) | `src/cli/densify.cpp` | **delete** | deprecated alias; `--surface strip` stays |
| `--c1-variant <n>` | C1 variant | #229 | `src/cli/densify.cpp`, `tools/crossband_bench.cpp` | **delete** | C1 lab control; the bench keeps its own parser |
| `--c1-exact-opposite-cubic` | C1 option | #229 | `src/cli/densify.cpp`, `tools/crossband_bench.cpp` | **delete** | C1 lab control; the bench keeps its own parser |
| `--c1-micro-pair-fix` | C1 option | #229 | `src/cli/densify.cpp`, `tools/crossband_bench.cpp` | **delete** | C1 lab control; the bench keeps its own parser |
| `--c1-bridge-constrained` | C1 option | #229 | `src/cli/densify.cpp`, `tools/crossband_bench.cpp` | **delete** | C1 lab control; the bench keeps its own parser |

## Fields kept for `leadline_lab` and tests

Every removed schema row leaves its struct field in place. Direct callers include
`tools/naive_worst_probe.cpp`, `tools/section_profile.cpp`, `tools/crossband_bench.cpp`,
`tools/wrinkle_lab.cpp`, `tools/insert_lab.cpp`, `tools/headline_stage4.cpp` and the unit
tests listed in the table. `C1Params` (`variant`, `exactOppositeCubic`, `microPairFix`,
`bridgeConstrained`) is reachable from `tools/crossband_bench.cpp` and from code that builds
`SurfaceParams` directly.

## Verification

- `leadline params --json`: 29 rows; `ui` present only on the six densify rows.
- Removed flags are rejected: `leadline densify <chart> <out> --tension-thalweg 1` fails with
  `unknown densify flag`; `--naive` / `--strip` / `--c1-*` are gone while
  `--surface naive|canonical|strip|tension|clough-tocher` still selects every registered method.
- Default `leadline densify tests/fixtures/real/enc_us5ny1cm_sub.chart` output: the isobath and
  channel-axis bodies are byte-identical before/after the purge (773 segments, 14 levels). The
  `META` line necessarily differs: `params_hash` is a hash of the declared parameter set, and
  `git_describe` names the commit.
