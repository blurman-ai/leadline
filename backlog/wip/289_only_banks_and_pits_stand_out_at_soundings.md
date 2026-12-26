# 289 — Classification as a stage before the surface, and a test that only banks and pits stand out

- Stage: 4
- Module: GEOMORPH / VALIDATE
- Complexity: medium
- Depends on: #251 (classifier)
- Blocks: #252, #288
- Rules: S1, S2, S3, S7, J1, J2 of `docs/SURFACE_RULES.md`

## Why

Soundings stand out as narrow points. Nothing caught it, because no test said they must not. Measured on 2026-12-26 with one script on versions of the
engine: ordinary soundings with a narrow part above 0.5 m (chart extrema and soundings in closed rings counted apart; soundings in open bends are not told apart yet).

| Version | US5AK1NB, of 634 | US5VDZGF, of 722 | NO5D1211, of 329 |
|---|---:|---:|---:|
| bbfb7a09 (12-14) to 1606a8ce (#262) | 57 | 195 | 98 |
| 3f8aacf2 (#267) | 94 | 268 | 99 |
| b16d36e1 (#280) | 71 | 184 | 101 |

Mesh nodes far from soundings, same test: 0.1 % / 0.8 % / 1.4 %. #267 made it worse, #280 took most of that back, and the base is older: the spline holds one point and does not bring its neighbours to it.

## Steps, one commit or more each, no change of the surface

0. **The stage.** One call after the base triangulation returns the forms of the chart: channels (`isobath_channels.*`), axes (`channel_axes.*`), banks and pits (`landform_objects.*`). `densify`, the
   tension surface, lines, exports, confidence, router and service take it as input and call no detector themselves. Moving code only: output byte-identical, detectors run once. Where the two channel
   detectors disagree, list the places per chart; do not merge them here. A check fails when a detector is called outside the stage.

1. Classifier: a sounding that an isobath goes round at least partly is a bank or a pit (S3). In `landform_partial_bend_with_sounding_is_not_a_bank` the 12 m sounding inside the open 10 m bend becomes a pit. A winding isobath on a slope still gives no objects.
2. Small scenes with a known answer: closed ring, open bend, bend cut by the edge of the chart, ordinary sounding on a slope, at the foot of a slope, on a flat floor, in a channel.
3. The test of spikes in C++ (`src/validate/`): the narrow part of the surface at a sounding in all directions, against mesh nodes without soundings on the same chart. Lengths and limits follow the chart. It asks the classifier for the class.
4. A list of breaches per chart, kept in the repository. A change may only shorten it. The target is empty.
5. A check in `scripts/lint.sh` that every test named in `SURFACE_RULES.md` exists.

## Not here

No change of depths, mesh or limiter. Bringing the bottom to the soundings is the next ticket, then #288.

## Acceptance

- [ ] The test fails on 3f8aacf2 against the list of 1606a8ce.
- [ ] Surface byte-identical to master on the chart set.
- [ ] `scripts/check.sh` green, review by another model.

## Cost of the stage (step 0, 2026-12-26)

US3EC08M, each detector alone, on a busy machine: channel pairs 30 to 32 s (over 200 s of processor time), axes 4 to 5 s, banks and pits 0.26 s,
lifts 0.03 s. The pairs and the axes were searched before the stage too; new are only the last two. An earlier reading,
"60 s to 88 s because of banks and pits", was wrong: runs of the same binary differ by more than that with the load of the machine.
If the build is to be faster, the place is `findWaterReaches` under `findIsobathPairs`: 23 of 26 stack samples of the pair search lie there.

Canonical and Clough-Tocher surfaces now run the stage as well: their memory rises from 58 to 252 MB on a small chart,
which is the analysis grid of the axes. Accepted.
