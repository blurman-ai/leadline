# 164 — Reproducible gate trail: committed manifest + regenerate script for gitignored gate images

- Stage: 0
- Module: GATES / DOCS
- Complexity: quick_win — .gitignore (/gates/*.png), gates/ (only .gitkeep on GitHub), tools/*_gate + plot_*.py
- Depends on: —
- Blocks: #172
- Wave: 1 (start when every "Depends on" ticket is merged)
- Touches: gates/MANIFEST.md (new), scripts/regen_gates.sh (new)
- Executor: agent
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)
- Start date: 2026-12-08
- Completed: 2026-12-08

## Goal
Anyone with a clone can see which gate image accepted which stage, from which commit and command, and regenerate it; the images themselves can live outside git (release assets / LFS) but the trail is in git.

## Why (evidence)
BRIEF §6 makes gate images the acceptance criterion and §5 puts them in `gates/`, yet on GitHub `gates/` contains only `.gitkeep` — the 2026-06 convention change made all images local to the author's machine. The public repo therefore cannot show that any stage was accepted, and the article's figures are not reproducible by a reader (BRIEF §7).

## Scope
- `gates/MANIFEST.md`: one row per accepted gate — stage/ticket, file name, sha256, commit, exact command, date, author verdict.
- `scripts/regen_gates.sh <ticket|all>` re-runs the commands.
- Upload the accepted set (Stages 1–3 + Stage 4 headline) as a GitHub release asset or LFS.

## Definition of Done
- [x] Manifest covers every closed stage gate; regen script reproduces at least Stage 2 and Stage 3 images byte- or visually-identical.
- [ ] README links to the gallery. **Integration dependency, not forgotten:** root `README.md` is explicitly #166's `Touches`; #164 intentionally does not create or edit it. #166 must link to `gates/MANIFEST.md` as the gallery when the orchestrator integrates the wave.

## Rules
Work in branch `t/164-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.

---

## Result

`gates/MANIFEST.md` is the committed acceptance trail: one row for each closed Stage-1/2/3 gate, with file name, sha256, acceptance commit, regeneration command, date, and author verdict. It also carries a clearly separated historical Stage-4 headline row, marked **not a closed-stage gate**, because the current regeneration is globally negative and #172 owns the replacement closure gate.

`scripts/regen_gates.sh <ticket|all>` regenerates every manifest row. The canonical regenerated PNG set was packaged as `leadline-gate-images-2026-12-08.tar.gz` and uploaded to GitHub release `gate-images-2026-12-08` (EMODnet attribution in the image and release notes).

Important honesty limit: the original June PNG bytes were never in git and are not recoverable; even the June commit messages that say a PNG was committed describe commits containing no PNG. The manifest sha256 values identify the canonical regenerated release artifacts of 2026-12-08, not the lost original files. This is stated at the top of the manifest rather than implied.

## How it works

- The script builds Debug with `cmake --build build/debug -- -j4` by default, then runs the same C++ pipeline commands and Python plotters listed in the manifest's expanded-command section.
- `010`, `018-analytic`, and `022` are offline deterministic analytic rows. `018-enc` uses the committed `tests/fixtures/real/enc_us5ny1cm_sub.chart` fixture; the 97-constraint CDT count matches the count recorded in the #018 acceptance commit, so this is evidence for the original input rather than a substitute.
- `013` downloads the exact public EMODnet WCS bbox used by the original real-data gate, converts it at the ingest boundary with `rasterio`, and warns if the upstream tile sha256 differs from the 2026-12-08 download.
- If `rasterio` is absent, the script creates `data/gate_trail/venv-rasterio` inside the ignored data area. It does not install anything globally.
- The script prints sha256 for every produced PNG. Python remains plotting/ingest-only; all surface geometry is produced by C++ binaries.

## What controls it

- Target selection: `scripts/regen_gates.sh 010|013|018|018-analytic|018-enc|022|033|all`.
- Build/runtime overrides: `BUILD_DIR`, `BUILD_TYPE`, `JOBS`, `PYTHON`.
- Input provenance and current canonical hashes: `gates/MANIFEST.md`.
- The Stage-4 row is diagnostic only. #172 must append/replace the eventual closure headline rather than treating #033 as Stage-4 acceptance.

## What it connects to

- #172 consumes this manifest and should append the real Stage-4 closure row after the author's eyeball verdict.
- #166 owns the root `README.md`; its README gallery link should point to `gates/MANIFEST.md` and/or the release page.
- `tools/render_tin.py` and `tools/render_stage3.py` can now be used without installing Plotly because the interactive-only import in `tools/view_triangulation.py` is lazy.
- `tools/render_stage1.py` accepts an optional caption override so the EMODnet gate does not call real data synthetic.
- `tools/plot_headline.py` now titles the measured sign truthfully instead of hard-coding “geomorph wins” when the current metrics are negative.

## Diagnostics

Validation performed on this branch:

```sh
scripts/regen_gates.sh all
# rc=0; every manifest row regenerated and printed the manifest sha256

sha256sum gates/stage2_cdt_analytic.png gates/stage2_cdt_enc_us5ny1cm.png gates/stage3_naive_isobaths.png \
  > data/gate_trail/repro_before.txt
scripts/regen_gates.sh 018
scripts/regen_gates.sh 022
sha256sum gates/stage2_cdt_analytic.png gates/stage2_cdt_enc_us5ny1cm.png gates/stage3_naive_isobaths.png \
  > data/gate_trail/repro_after.txt
cmp data/gate_trail/repro_before.txt data/gate_trail/repro_after.txt
# byte-identical for both Stage-2 images and the Stage-3 image

(cd build/debug && ctest --output-on-failure)
# 2/2 passed (leadline_tests, gallery_profile_parity)

scripts/lint.sh tools/plot_headline.py tools/render_stage1.py tools/view_triangulation.py scripts/regen_gates.sh
# green; no C++ files in the changed set, so clang-format/cppcheck/lizard had no input

bash -n scripts/regen_gates.sh
shellcheck scripts/regen_gates.sh
python3 -m py_compile tools/view_triangulation.py tools/render_stage1.py tools/plot_headline.py
# all green
```

Skeptic notes:

- The Stage-2/Stage-3 byte check is meaningful only in this toolchain. Across matplotlib/numpy versions the correct bar is visual identity; the manifest says so.
- The current Stage-4 artifact is negative (global −8.54%). It is retained only as a historical/diagnostic artifact and is not evidence of a closed stage.
- The real EMODnet row depends on an upstream WCS object. The script detects drift through the input sha256 warning, but exact byte reproduction is guaranteed only for the committed/offline inputs.

## Deviations from Touches

Small plotting-tool fixes outside the declared `Touches` were necessary to produce honest runnable gates in this environment:

- `tools/view_triangulation.py` — lazy Plotly import; otherwise the static Stage-2/3 renderers fail on a machine without the interactive-only dependency.
- `tools/render_stage1.py` — optional caption override; otherwise the real EMODnet image falsely says “Synthetic data” and lacks the required attribution.
- `tools/plot_headline.py` — data-driven neutral titles; otherwise the regenerated negative Stage-4 measurement falsely claims that geomorph wins.

No pipeline geometry, C++ code, tests, or shared data were changed.
