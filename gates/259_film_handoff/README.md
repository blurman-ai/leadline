# Film #259 — paused production handoff

The author paused production on 2026-12-28 and requested this archive in master.
No further rendering or research is scheduled. This is not an accepted visual gate.

## Saved material

[materials.tar.gz](materials.tar.gz) contains 142 files (about 25 MiB):
- The full status handoff and preproduction script, storyboard and literature plan.
- The existing visual-method catalogue.
- V3 stills, source/export data, provenance and rendering helpers.
- V4 real-geometry pilot, contact sheet, camera path, diagnostics and review report.

Extract into `data/demo259/` to restore the original relative layout:

```sh
mkdir -p data/demo259
tar -xzf gates/259_film_handoff/materials.tar.gz -C data/demo259
```

Existing matching files will be replaced; use an empty directory for inspection.
Build directories, Python caches and intermediate frame sequences are excluded.
Earlier v1/v2 packages remain local; v3/v4 preserve the current review baseline.
SHA-256: `3fdd4c9d4a2d33fe72b235b665ff6f7296c78c9c0b22d32f9a91466753b93bdd`.

## Findings and next step

The v4 pilot is 28 seconds, silent, 960x540 at 10 fps, with an actual camera pass.
It compares naive / beds-off / beds-on, with a locator, profile and evidence.
It uses engine revision 4517ace7, including the DEPARE fix 1873449b.
The execution agent reported 1,003 passing tests on that build.
No engine or ingestion changes were made for v4.

The limited scan did not establish channel-bed ridge removal; some profiles worsen.
The selected axis has assumed evidence throughout; confidence is not a probability.
Twenty-five conflicting source coordinates remain documented: six contour-level
conflicts and nineteen contour/coastline conflicts. Exact chart reproduction is not claimed.
Tides and verified vessel clearance are not demonstrated.

Root reviewed the contact sheet and report, not the complete temporal video.
The framing is too close, labels are small, and channel shape is hard to read.
On resumption, redesign static compositions before spending on another render.
Channel-method behavior needs separate investigation, not a manufactured film claim.

Execution thread: `thr_icttetdykm` (Codex GPT-6-Luna), completed.
Worktree: `.worktrees/luna-259-v3`. Full details are in the archived status and report.
