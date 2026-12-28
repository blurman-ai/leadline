# Film and surface handoff — 2026-12-28 integration

The author requested integration of the local repair, scenario and remaining work into master.
Merge `90cf6883` brings commits `37c4d442`, `b21eab5f`, `9154691e`, `edd1efa5` into master.
The repair removes the measured bed-adjacent sliver. It does not close the remaining surface defects:
[task #303](../../backlog/new/303_channel_surface_remaining_folds.md) stays queued for a stronger model, not Luna.
No final film or global smoothness approval is implied by this integration.

## Saved packages

- [Initial package](materials.tar.gz): scenario, storyboard, bibliography, source chart, v3/v4 exports and pilot.
- [Later review package](review_followup.tar.gz): 216 files; updated planning copies, v5/v6, relief experiments,
  profile fact-check, channel comparisons, highlight/camera scripts, matched surface correction and diagnostic helpers.
- [Ticket evidence](../303_channel_surface/evidence.zip): compact marked ROI, geometry and diagnosis snapshot.

The later package is 23,278,018 bytes. SHA-256:
`cc98111e1dbba0d525f4e41e816e04a9fb6a915bf4cadd2719b1de3ae5b28c27`.
Every archived member was compared byte-for-byte to its source after creation.
Intermediate frame sequences, build directories, executables and caches are excluded.
Older failed previews are evidence of review history, not accepted film shots.

Extract the initial package, then the later package, into an empty directory to inspect them:

```sh
mkdir -p /tmp/film259-review
tar -xzf gates/259_film_handoff/materials.tar.gz -C /tmp/film259-review
tar -xzf gates/259_film_handoff/review_followup.tar.gz -C /tmp/film259-review
```

The scenario is `preproduction_astra_v1/SCRIPT.md`; accompanying files are `STORYBOARD.md`,
`LITERATURE.md`, `MATERIALS.md` and `PRODUCTION_PLAN.md`. They remain planning documents;
older proposed shots and revision references must be reconciled with the measured results before filming.
Latest geometry review: `luna_surface_diagnosis_v1/SURFACE_FIX_REPORT.md` and `matched_0p6_9/`.
Preferred review composition and highlight scripts: `channel_front_view_v1/`.

The original README describes the earlier pause at v4. This document supersedes its current-status section.
The next work is #303 surface diagnosis and repair, followed by visual review before further film rendering.

## Integration checks

Full-tree lint, architecture checks and surface-rule checks passed on the merged source.
Debug suite: 1,006 tests, zero failures; all three CTest targets passed in both the integration run
and the mandatory push hook (390.20 s and 402.58 s total respectively).
The optional all-source clang-tidy scan was stopped after about one minute; no complete result is claimed.
No new frozen corpus hold-out was run; its outstanding status remains explicit in DECISIONS and #303.
